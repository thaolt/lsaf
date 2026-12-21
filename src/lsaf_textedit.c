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

static bool erase(lv_obj_t *field, selection_t range)
{
    /* Plain fields can delete a whole range in one layout pass. Keep the
     * normal LVGL editing path for app callbacks and constrained fields. */
    if (!lv_textarea_get_password_mode(field) && !lv_textarea_get_max_length(field) &&
        !lv_textarea_get_accepted_chars(field) && lv_obj_get_event_count(field) == 1 &&
        lv_event_dsc_get_cb(lv_obj_get_event_dsc(field, 0)) == clear_on_blur) {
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
    return range.end && erase(field, range);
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

bool lsaf_textedit_insert(lv_obj_t *field, const char *text)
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
    if (range.end && lv_obj_get_event_count(field) > 1) {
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

bool lsaf_textedit_paste(lv_obj_t *field)
{
    if (!editable(field)) return false;
    char *text = SDL_GetClipboardText();
    bool ok = lsaf_textedit_insert(field, text);
    SDL_free(text);
    return ok;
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
    if (!range.end) return false;
    switch (key->key) {
        case SDLK_BACKSPACE:
        case SDLK_DELETE:
            erase(field, range);
            return true;
        case SDLK_LEFT:
        case SDLK_RIGHT:
            lv_textarea_clear_selection(field);
            lv_textarea_set_cursor_pos(field, key->key == SDLK_LEFT ? range.first : range.end);
            return true;
        case SDLK_HOME:
        case SDLK_END:
        case SDLK_UP:
        case SDLK_DOWN:
            lv_textarea_clear_selection(field);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (lv_textarea_get_one_line(field)) break;
            lsaf_textedit_insert(field, "\n");
            return true;
        default: break;
    }
    return false;
}
