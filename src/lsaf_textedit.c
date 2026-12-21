#include "sdl_driver.h"

/* LVGL selection offsets count characters. SDL clipboard strings use UTF-8
 * bytes. Keep the label as the only owner of the selection. */
typedef struct {
    uint32_t first;
    uint32_t end;
} selection_t;

static bool editable(lv_obj_t *field)
{
    return field && lv_obj_has_class(field, &lv_textarea_class) &&
           !lv_obj_has_state(field, LV_STATE_DISABLED);
}

static selection_t selection(lv_obj_t *field)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    uint32_t first = lv_label_get_text_selection_start(label);
    uint32_t end = lv_label_get_text_selection_end(label);
    if (first == LV_LABEL_TEXT_SELECTION_OFF || end == LV_LABEL_TEXT_SELECTION_OFF)
        return (selection_t){0};
    /* Dragging past the label can leave LV_TEXTAREA_CURSOR_LAST as the end. */
    uint32_t length = (uint32_t)SDL_utf8strlen(lv_textarea_get_text(field));
    if (end > length) end = length;
    if (first >= end) return (selection_t){0};
    return (selection_t){first, end};
}

static const char *advance(const char *s, uint32_t count)
{
    while (count-- && *s) SDL_StepUTF8(&s, NULL);
    return s;
}

static void clear_on_blur(lv_event_t *event)
{
    lv_textarea_clear_selection(lv_event_get_current_target(event));
}

void lsaf_textedit_enable(lv_obj_t *field)
{
    lv_textarea_set_text_selection(field, true);
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        if (lv_event_dsc_get_cb(lv_obj_get_event_dsc(field, i)) == clear_on_blur) return;
    }
    lv_obj_add_event_cb(field, clear_on_blur, LV_EVENT_DEFOCUSED, NULL);
}

void lsaf_textedit_select_all(lv_obj_t *field)
{
    if (!editable(field)) return;
    lsaf_textedit_enable(field);
    lv_textarea_set_cursor_pos(field, LV_TEXTAREA_CURSOR_LAST);
    uint32_t end = lv_textarea_get_cursor_pos(field);
    if (!end) {
        lv_textarea_clear_selection(field);
        return;
    }
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_label_set_text_selection_start(label, 0);
    lv_label_set_text_selection_end(label, end);
}

bool lsaf_textedit_copy(lv_obj_t *field)
{
    if (!editable(field) || lv_textarea_get_password_mode(field)) return false;
    selection_t range = selection(field);
    if (!range.end) return false;
    const char *start = advance(lv_textarea_get_text(field), range.first);
    const char *end = advance(start, range.end - range.first);
    char *text = SDL_strndup(start, (size_t)(end - start));
    if (!text) return false;
    bool ok = SDL_SetClipboardText(text);
    SDL_free(text);
    return ok;
}

static bool has_app_handlers(lv_obj_t *field)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        lv_event_cb_t cb = lv_event_dsc_get_cb(lv_obj_get_event_dsc(field, i));
        if (cb != clear_on_blur && cb != lsaf_history_event) return true;
    }
    return false;
}

static bool erase(lv_obj_t *field, selection_t range)
{
    /* Plain fields can delete a whole range in one layout pass. Keep the
     * normal LVGL editing path for app callbacks and constrained fields. */
    if (!lv_textarea_get_password_mode(field) && !lv_textarea_get_max_length(field) &&
        !lv_textarea_get_accepted_chars(field) && !has_app_handlers(field)) {
        const char *text = lv_textarea_get_text(field);
        const char *start = advance(text, range.first);
        const char *end = advance(start, range.end - range.first);
        size_t prefix = (size_t)(start - text);
        size_t suffix = SDL_strlen(end) + 1;
        char *remaining = SDL_malloc(prefix + suffix);
        if (!remaining) return false;
        SDL_memcpy(remaining, text, prefix);
        SDL_memcpy(remaining + prefix, end, suffix);
        lv_textarea_set_text(field, remaining);
        SDL_free(remaining);
        if (!lv_obj_is_in_widget_tree(field)) return false;
        lv_textarea_set_cursor_pos(field, range.first);
        return true;
    }

    /* Keep LVGL's password buffer and insert filters in sync. If a filter
     * rejects deletion, stop instead of deleting a different character. */
    lv_textarea_set_cursor_pos(field, range.end);
    for (uint32_t pos = range.end; pos > range.first; pos--) {
        lv_textarea_delete_char(field);
        if (!lv_obj_is_in_widget_tree(field) || !editable(field) ||
            lv_textarea_get_cursor_pos(field) != pos - 1) return false;
    }
    return true;
}

bool lsaf_textedit_cut(lv_obj_t *field)
{
    if (!lsaf_textedit_copy(field)) return false;
    selection_t range = selection(field);
    lsaf_history_t *h = lsaf_history_begin(field);
    bool ok = range.end && erase(field, range);
    lsaf_history_end(h, field, EDIT_SINGLE);
    return ok;
}

/* Collapse CRLF, drop line breaks in one-line fields, and reject an empty
 * replacement before touching the selection. LVGL enforces the length limit. */
static char *prepare(lv_obj_t *field, const char *text)
{
    const char *allowed = lv_textarea_get_accepted_chars(field);
    bool single = lv_textarea_get_one_line(field);
    char *buf = SDL_malloc(SDL_strlen(text) + 1);
    if (!buf) return NULL;
    char *out = buf;
    while (*text) {
        const char *start = text;
        Uint32 c = SDL_StepUTF8(&text, NULL);
        if (c == '\r') {
            if (*text == '\n') text++;
            c = '\n';
        }
        if (single && c == '\n') continue;
        if (allowed && *allowed) {
            const char *p = allowed;
            bool found = false;
            while (*p && !found) found = SDL_StepUTF8(&p, NULL) == c;
            if (!found) continue;
        }
        if (c == '\n') *out++ = '\n';
        else {
            SDL_memcpy(out, start, text - start);
            out += text - start;
        }
    }
    *out = 0;
    return buf;
}

static bool insert(lv_obj_t *field, const char *text)
{
    if (!editable(field) || !text || !*text) return false;
    selection_t range = selection(field);
    char *buf = prepare(field, text);
    if (!buf) return false;
    if (!*buf) {
        SDL_free(buf);
        return false;
    }

    /* LV_EVENT_INSERT can reject a replacement after accepting the delete.
     * Keep a transient snapshot only for selected fields with app handlers. */
    char *original = NULL;
    uint32_t cursor = lv_textarea_get_cursor_pos(field);
    if (range.end && has_app_handlers(field)) {
        original = SDL_strdup(lv_textarea_get_text(field));
        if (!original) {
            SDL_free(buf);
            return false;
        }
    }
    bool ok = !range.end || erase(field, range);
    if (ok) {
        uint32_t pos = lv_textarea_get_cursor_pos(field);
        lv_textarea_add_text(field, buf);
        ok = lv_obj_is_in_widget_tree(field) && lv_textarea_get_cursor_pos(field) != pos;
    }
    if (!ok && original && lv_obj_is_in_widget_tree(field) && editable(field)) {
        if (SDL_strcmp(original, lv_textarea_get_text(field))) lv_textarea_set_text(field, original);
        if (lv_obj_is_in_widget_tree(field)) {
            lv_textarea_set_cursor_pos(field, cursor);
            lv_obj_t *label = lv_textarea_get_label(field);
            lv_label_set_text_selection_start(label, range.first);
            lv_label_set_text_selection_end(label, range.end);
        }
    }
    SDL_free(original);
    SDL_free(buf);
    return ok;
}

bool lsaf_textedit_insert(lv_obj_t *field, const char *text, edit_kind_t kind)
{
    lsaf_history_t *h = lsaf_history_begin(field);
    bool ok = insert(field, text);
    lsaf_history_end(h, field, kind);
    return ok;
}

bool lsaf_textedit_paste(lv_obj_t *field)
{
    if (!editable(field)) return false;
    char *text = SDL_GetClipboardText();
    bool ok = lsaf_textedit_insert(field, text, EDIT_SINGLE);
    SDL_free(text);
    return ok;
}

static uint32_t anchor_at(selection_t range, uint32_t cursor)
{
    if (!range.end) return cursor;
    return cursor == range.first ? range.end : range.first;
}

static void select_to(lv_obj_t *field, uint32_t anchor, uint32_t cursor)
{
    /* Repositioning after a vertical move would discard LVGL's preferred x. */
    if (lv_textarea_get_cursor_pos(field) != cursor)
        lv_textarea_set_cursor_pos(field, cursor);
    if (anchor == cursor) {
        lv_textarea_clear_selection(field);
        return;
    }
    if (!lv_textarea_get_text_selection(field)) lsaf_textedit_enable(field);
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_label_set_text_selection_start(label, SDL_min(anchor, cursor));
    lv_label_set_text_selection_end(label, SDL_max(anchor, cursor));
}

enum token { SPACE, WORD, PUNCT };

static enum token classify(Uint32 c)
{
    if (c <= ' ' || c == 0xa0 || (c >= 0x2000 && c <= 0x200a) || c == 0x202f || c == 0x3000)
        return SPACE;
    if (c < 128) return SDL_isalnum((int)c) || c == '_' ? WORD : PUNCT;
    return (c >= 0x2010 && c <= 0x206f) ? PUNCT : WORD;
}

/* Expand over adjacent characters of one kind without indexing UTF-8 bytes
 * with a character offset. Passwords always behave as one opaque word. */
static selection_t token_at(lv_obj_t *field, uint32_t pos)
{
    const char *text = lv_textarea_get_text(field);
    uint32_t length = (uint32_t)SDL_utf8strlen(text);
    if (!length || lv_textarea_get_password_mode(field)) return (selection_t){0, length};
    if (pos >= length) pos = length - 1;
    const char *left = advance(text, pos);
    const char *right = left;
    enum token kind = classify(SDL_StepUTF8(&right, NULL));
    selection_t range = {pos, pos + 1};
    while (left > text && classify(SDL_StepBackUTF8(text, &left)) == kind) range.first--;
    while (*right && classify(SDL_StepUTF8(&right, NULL)) == kind) range.end++;
    return range;
}

static uint32_t word_edge(lv_obj_t *field, uint32_t pos, bool forward)
{
    const char *text = lv_textarea_get_text(field);
    uint32_t length = (uint32_t)SDL_utf8strlen(text);
    if (lv_textarea_get_password_mode(field)) return forward ? length : 0;
    if (!forward) {
        const char *p = advance(text, pos);
        while (pos && classify(SDL_StepBackUTF8(text, &p)) == SPACE) pos--;
        return pos ? token_at(field, pos - 1).first : 0;
    }
#ifdef SDL_PLATFORM_MACOS
    const char *p = advance(text, pos);
    while (*p && classify(SDL_StepUTF8(&p, NULL)) == SPACE) pos++;
    return pos < length ? token_at(field, pos).end : length;
#else
    if (pos >= length) return length;
    pos = token_at(field, pos).end;
    const char *p = advance(text, pos);
    while (*p && classify(SDL_StepUTF8(&p, NULL)) == SPACE) pos++;
    return pos;
#endif
}

static selection_t visual_line(lv_obj_t *field, uint32_t pos)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_point_t point;
    lv_label_get_letter_pos(label, pos, &point);
    point.y += lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN)) / 2;
    point.x = -LV_COORD_MAX / 2;
    uint32_t first = lv_label_get_letter_on(label, &point, true);
    point.x = LV_COORD_MAX / 2;
    uint32_t end = lv_label_get_letter_on(label, &point, true);
    return (selection_t){first, end};
}

static bool navigate(lv_obj_t *field, const SDL_KeyboardEvent *key, selection_t range)
{
#ifdef SDL_PLATFORM_MACOS
    bool word = key->mod & SDL_KMOD_ALT;
    bool command = key->mod & SDL_KMOD_GUI;
    bool document = command;
#else
    bool word = (key->mod & SDL_KMOD_CTRL) && !(key->mod & (SDL_KMOD_ALT | SDL_KMOD_MODE));
    bool command = false;
    bool document = word;
#endif
    bool extend = key->mod & SDL_KMOD_SHIFT;
    uint32_t pos = lv_textarea_get_cursor_pos(field);
    uint32_t anchor = anchor_at(range, pos);
    uint32_t dest;
    bool forward = key->key == SDLK_RIGHT || key->key == SDLK_DELETE;
    switch (key->key) {
        case SDLK_BACKSPACE:
        case SDLK_DELETE:
            if (range.end || (!word && !command)) return false;
            if (command) {
                selection_t line = visual_line(field, pos);
                dest = forward ? line.end : line.first;
            } else dest = word_edge(field, pos, forward);
            if (dest != pos) erase(field, (selection_t){SDL_min(dest, pos), SDL_max(dest, pos)});
            return true;
        case SDLK_LEFT:
        case SDLK_RIGHT:
            if (command) {
                selection_t line = visual_line(field, pos);
                dest = forward ? line.end : line.first;
            } else if (word) dest = word_edge(field, pos, forward);
            else if (!extend && range.end) dest = forward ? range.end : range.first;
            else if (forward) dest = pos + (*advance(lv_textarea_get_text(field), pos) != 0);
            else dest = pos ? pos - 1 : 0;
            break;
        case SDLK_HOME:
        case SDLK_END:
            if (document) dest = key->key == SDLK_HOME ? 0 : SDL_utf8strlen(lv_textarea_get_text(field));
            else {
                selection_t line = visual_line(field, pos);
                dest = key->key == SDLK_HOME ? line.first : line.end;
            }
            break;
        case SDLK_UP:
        case SDLK_DOWN:
            if (command) dest = key->key == SDLK_UP ? 0 : SDL_utf8strlen(lv_textarea_get_text(field));
            else {
                if (key->key == SDLK_UP) lv_textarea_cursor_up(field);
                else lv_textarea_cursor_down(field);
                dest = lv_textarea_get_cursor_pos(field);
            }
            break;
        default: return false;
    }
    lsaf_history_break_group(field);
    select_to(field, extend ? anchor : dest, dest);
    return true;
}

bool lsaf_textedit_key(lv_obj_t *field, const SDL_KeyboardEvent *key)
{
#ifdef SDL_PLATFORM_MACOS
    const SDL_Keymod shortcut = SDL_KMOD_GUI;
#else
    const SDL_Keymod shortcut = SDL_KMOD_CTRL;
#endif
    if ((key->mod & shortcut) && !(key->mod & (SDL_KMOD_ALT | SDL_KMOD_MODE))) {
        switch (key->key) {
            case SDLK_Z:
                if (key->mod & SDL_KMOD_SHIFT) lsaf_textedit_redo(field);
                else lsaf_textedit_undo(field);
                return true;
            case SDLK_Y: lsaf_textedit_redo(field); return true;
            case SDLK_A: lsaf_textedit_select_all(field); return true;
            case SDLK_C: lsaf_textedit_copy(field); return true;
            case SDLK_X: lsaf_textedit_cut(field); return true;
            case SDLK_V: lsaf_textedit_paste(field); return true;
            default: break;
        }
    }
    selection_t range = selection(field);
    if (key->key == SDLK_ESCAPE) {
        lv_textarea_clear_selection(field);
        return true;
    }
    if (navigate(field, key, range)) return true;
    if (!range.end) return false;
    switch (key->key) {
        case SDLK_BACKSPACE:
        case SDLK_DELETE:
            erase(field, range);
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (lv_textarea_get_one_line(field)) break;
            insert(field, "\n");
            return true;
        default: break;
    }
    return false;
}

static uint32_t hit(lv_obj_t *field, lv_point_t point)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_area_t coords;
    lv_obj_get_coords(label, &coords);
    point.x -= coords.x1;
    point.y -= coords.y1;
    return lv_label_get_letter_on(label, &point, true);
}

static selection_t unit_at(lv_obj_t *field, uint32_t pos, Uint8 clicks)
{
    if (clicks == 2) return token_at(field, pos);
    if (clicks >= 3) {
        selection_t line = visual_line(field, pos);
        /* A soft wrap ends on the last glyph. Include it in the selection. */
        const char *end = advance(lv_textarea_get_text(field), line.end);
        if (*end && *end != '\n' && *end != '\r') line.end++;
        return line;
    }
    return (selection_t){pos, pos};
}

void lsaf_textedit_context(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch)
{
    lsaf_textedit_enable(field);
    uint32_t pos = hit(field, point);
    if (!touch) {
        if (!selection(field).end && lv_textarea_get_cursor_click_pos(field))
            lv_textarea_set_cursor_pos(field, pos);
        return;
    }

    text_drag_t *drag = &win->drag;
    if (pos < drag->first || pos >= drag->end) {
        const char *p = advance(lv_textarea_get_text(field), pos);
        selection_t range = {pos, pos};
        if (*p && !lv_textarea_get_password_mode(field) && classify(SDL_StepUTF8(&p, NULL)) != SPACE)
            range = token_at(field, pos);
        drag->first = range.first;
        drag->end = range.end;
    }
    select_to(field, drag->first, drag->end);
}

static void cancel_deleted_drag(lv_event_t *event)
{
    text_drag_t *drag = lv_event_get_user_data(event);
    drag->field = NULL;
}

void lsaf_textedit_press(lsaf_window_t *win, lv_obj_t *field)
{
    if (!editable(field) || !lv_textarea_get_cursor_click_pos(field)) return;
    text_drag_t *drag = &win->drag;
    lsaf_textedit_enable(field);
    if (drag->touch) {
        drag->selecting = true;
        selection_t saved = selection(field);
        drag->first = saved.first;
        drag->end = saved.end;
        drag->origin = win->mouse_position;
    }
    if (drag->touch || lv_obj_get_group(field) != win->group) {
        lv_textarea_clear_selection(field);
        return;
    }

    /* Let the driver own the mouse gesture through release. Native touch
     * selection and scrolling stay with LVGL. */
    lv_obj_add_event_cb(field, cancel_deleted_drag, LV_EVENT_DELETE, drag);
    drag->field = field;
    drag->origin = win->mouse_position;
    drag->scroll_dir = lv_obj_get_scroll_dir(field);
    lv_obj_set_scroll_dir(field, LV_DIR_NONE);
    lv_textarea_set_cursor_click_pos(field, false);
    if (drag->shift) {
        drag->clicks = 1;
        drag->first = drag->end = anchor_at(selection(field), lv_textarea_get_cursor_pos(field));
    } else {
        selection_t unit = unit_at(field, hit(field, drag->origin), drag->clicks);
        drag->first = unit.first;
        drag->end = unit.end;
    }
}

static lv_point_t scroll_drag(lv_obj_t *field, lv_point_t point)
{
    lv_area_t area;
    lv_obj_get_content_coords(field, &area);
    lv_point_t edge = {SDL_clamp(point.x, area.x1, area.x2), SDL_clamp(point.y, area.y1, area.y2)};
    if (point.x != edge.x || point.y != edge.y) {
        lv_obj_stop_scroll_anim(field);
        lv_obj_scroll_by_bounded(field, SDL_clamp(edge.x - point.x, -16, 16),
                                 SDL_clamp(edge.y - point.y, -16, 16), LV_ANIM_OFF);
    }
    return edge;
}

void lsaf_textedit_drag(lsaf_window_t *win)
{
    text_drag_t *drag = &win->drag;
    if (drag->selecting && win->mouse_state == LV_INDEV_STATE_RELEASED) {
        drag->selecting = false;
        lv_obj_t *focused = lv_group_get_focused(win->group);
        if (!win->menu && !win->closing && editable(focused) && selection(focused).end)
            lsaf_menu_open(win, focused, drag->origin, true);
    }
    /* Native touch selection runs through RELEASED. Keep the long-press
     * selection in place until the finger lifts. */
    if (win->holding_menu) {
        select_to(win->menu_field, drag->first, drag->end);
        if (win->mouse_state == LV_INDEV_STATE_RELEASED) win->holding_menu = false;
        return;
    }
    lv_obj_t *field = drag->field;
    if (!field) return;
    bool active = !win->closing && lv_group_get_focused(win->group) == field && editable(field);
    if (active) {
        lv_point_t point = win->mouse_position;
        if (point.x != drag->origin.x || point.y != drag->origin.y)
            point = scroll_drag(field, point);
        if (!drag->field) return;
        uint32_t length = (uint32_t)SDL_utf8strlen(lv_textarea_get_text(field));
        selection_t unit = unit_at(field, hit(field, point), drag->clicks);
        if (unit.first < drag->first) select_to(field, SDL_min(length, drag->end), unit.first);
        else select_to(field, SDL_min(length, drag->first), unit.end);
    }
    if (drag->field && (!active || win->mouse_state == LV_INDEV_STATE_RELEASED)) {
        lv_obj_remove_event_cb_with_user_data(field, cancel_deleted_drag, drag);
        drag->field = NULL;
        lv_textarea_set_cursor_click_pos(field, true);
        lv_obj_set_scroll_dir(field, drag->scroll_dir);
    }
}

/* Touch handles live on the same display as the menu. Their visual centers
 * are offset outwards so even a single selected glyph has two distinct grips. */
enum { GRIP = 18, HIT_RADIUS = 22 };

static lv_obj_t *create_grip(lsaf_window_t *win, int side)
{
    lv_obj_t *dot = lv_obj_create(lv_display_get_layer_top(win->display));
    lv_obj_remove_style_all(dot);
    lv_obj_set_clickable(dot, false);
    lv_obj_set_scrollable(dot, false);
    lv_obj_set_size(dot, GRIP, GRIP);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(0x1677dd), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_t *corner = lv_obj_create(dot);
    lv_obj_remove_style_all(corner);
    lv_obj_set_clickable(corner, false);
    lv_obj_set_scrollable(corner, false);
    lv_obj_set_size(corner, GRIP / 2, GRIP / 2);
    lv_obj_set_style_bg_color(corner, lv_color_hex(0x1677dd), 0);
    lv_obj_set_style_bg_opa(corner, LV_OPA_COVER, 0);
    lv_obj_align(corner, side ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, 0, 0);
    return dot;
}

void lsaf_handles_update(lsaf_window_t *win)
{
    lv_obj_t *field = win->menu_field;
    if (!win->touch_menu || !field) return;
    if (!editable(field) || !lv_obj_is_visible(field) || lv_group_get_focused(win->group) != field) {
        lsaf_menu_close(win);
        return;
    }
    selection_t range = selection(field);
    if (!range.end) {
        if (win->handles.dot[0]) lsaf_menu_close(win);
        return;
    }
    text_handles_t *handles = &win->handles;
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_area_t bounds, coords;
    lv_obj_get_coords(field, &bounds);
    lv_obj_get_coords(label, &coords);
    int32_t line = lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN));
    int32_t width = lv_display_get_horizontal_resolution(win->display);
    int32_t height = lv_display_get_vertical_resolution(win->display);
    for (int i = 0; i < 2; i++) {
        if (!handles->dot[i]) handles->dot[i] = create_grip(win, i);
        lv_obj_t *dot = handles->dot[i];
        lv_point_t p;
        lv_label_get_letter_pos(label, i ? range.end : range.first, &p);
        p.x += coords.x1;
        p.y += coords.y1 + line / 2;
        handles->caret[i] = p;
        bool outside = p.x < bounds.x1 || p.x > bounds.x2 || p.y < bounds.y1 || p.y > bounds.y2;
        lv_obj_set_hidden(dot, outside);
        if (!outside) {
            int32_t x = SDL_clamp(p.x - (i ? 0 : GRIP), 0, width - GRIP);
            int32_t y = SDL_clamp(p.y + line / 2, 0, height - GRIP);
            lv_obj_set_pos(dot, x, y);
        }
    }
}

bool lsaf_handles_press(lsaf_window_t *win, lv_point_t point)
{
    text_handles_t *handles = &win->handles;
    int nearest = -1;
    int32_t distance = HIT_RADIUS * HIT_RADIUS;
    for (int i = 0; i < 2; i++) {
        if (!handles->dot[i] || lv_obj_is_hidden(handles->dot[i])) continue;
        lv_area_t area;
        lv_obj_get_coords(handles->dot[i], &area);
        int32_t dx = point.x - area.x1 - GRIP / 2;
        int32_t dy = point.y - area.y1 - GRIP / 2;
        if (dx * dx + dy * dy < distance) {
            nearest = i;
            distance = dx * dx + dy * dy;
        }
    }
    if (nearest < 0) return false;
    selection_t range = selection(win->menu_field);
    handles->anchor = nearest ? range.first : range.end;
    handles->offset.x = handles->caret[nearest].x - point.x;
    handles->offset.y = handles->caret[nearest].y - point.y;
    handles->dragging = true;
    win->mouse_position = point;
    lv_obj_set_hidden(win->menu, true);
    return true;
}

void lsaf_handles_drag(lsaf_window_t *win, bool released)
{
    text_handles_t *handles = &win->handles;
    lv_obj_t *field = win->menu_field;
    lv_point_t p = {win->mouse_position.x + handles->offset.x,
                    win->mouse_position.y + handles->offset.y};
    p = scroll_drag(field, p);
    if (!handles->dragging) return;
    uint32_t pos = hit(field, p);
    /* Keep at least one character selected when the handles cross. */
    if (pos != handles->anchor) select_to(field, handles->anchor, pos);
    lsaf_handles_update(win);
    if (!released || !handles->dragging) return;
    handles->dragging = false;
    int32_t w = lv_display_get_horizontal_resolution(win->display);
    int32_t h = lv_display_get_vertical_resolution(win->display);
    int32_t width = lv_obj_get_width(win->menu);
    int32_t height = lv_obj_get_height(win->menu);
    int32_t margin = SDL_min(12, w / 8);
    int32_t y = SDL_min(p.y, handles->caret[0].y) - height - 26;
    if (y < margin) y = p.y + GRIP + 16;
    lv_obj_set_pos(win->menu, SDL_clamp(p.x - width / 2, margin, w - width - margin),
                   SDL_clamp(y, 0, h - height));
    lv_obj_set_hidden(win->menu, false);
}
