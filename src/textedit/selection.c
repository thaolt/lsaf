#include "../sdl_driver.h"

selection_t lsaf_selection(lv_obj_t *field)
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
    const char *text = lv_textarea_get_text(field);
    return (selection_t){lsaf_snap(text, first, false), lsaf_snap(text, end, true)};
}

void lsaf_textedit_select_all(lv_obj_t *field)
{
    if (!lsaf_textedit_editable(field)) return;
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

uint32_t lsaf_selection_anchor(selection_t range, uint32_t cursor)
{
    if (!range.end) return cursor;
    return cursor == range.first ? range.end : range.first;
}

void lsaf_select_to(lv_obj_t *field, uint32_t anchor, uint32_t cursor)
{
    const char *text = lv_textarea_get_text(field);
    bool reverse = cursor < anchor;
    cursor = lsaf_snap(text, cursor, cursor > anchor);
    anchor = lsaf_snap(text, anchor, reverse);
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

static uint32_t hit(lv_obj_t *field, lv_point_t point)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_area_t coords;
    lv_obj_get_coords(label, &coords);
    point.x -= coords.x1;
    point.y -= coords.y1;
    uint32_t pos = lv_label_get_letter_on(label, &point, true);
    return lsaf_snap(lv_textarea_get_text(field), pos, false);
}

static selection_t unit_at(lv_obj_t *field, uint32_t pos, Uint8 clicks)
{
    if (clicks == 2) return lsaf_token_at(field, pos);
    if (clicks >= 3) {
        selection_t line = lsaf_visual_line(field, pos);
        /* A soft wrap ends on the last glyph. Include it in the selection. */
        const char *end = lsaf_utf8_advance(lv_textarea_get_text(field), line.end);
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
        if (!lsaf_selection(field).end && lv_textarea_get_cursor_click_pos(field))
            lv_textarea_set_cursor_pos(field, pos);
        return;
    }

    text_drag_t *drag = &win->drag;
    if (pos < drag->first || pos >= drag->end) {
        const char *p = lsaf_utf8_advance(lv_textarea_get_text(field), pos);
        selection_t range = {pos, pos};
        if (*p && !lv_textarea_get_password_mode(field) && !lsaf_utf8_is_space(p))
            range = lsaf_token_at(field, pos);
        drag->first = range.first;
        drag->end = range.end;
    }
    lsaf_select_to(field, drag->first, drag->end);
}

static void cancel_deleted_drag(lv_event_t *event)
{
    text_drag_t *drag = lv_event_get_user_data(event);
    drag->field = NULL;
}

void lsaf_textedit_press(lsaf_window_t *win, lv_obj_t *field)
{
    if (!lsaf_textedit_editable(field) || !lv_textarea_get_cursor_click_pos(field)) return;
    text_drag_t *drag = &win->drag;
    lsaf_textedit_enable(field);
    if (drag->touch) {
        drag->selecting = true;
        selection_t saved = lsaf_selection(field);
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
        drag->first = drag->end = lsaf_selection_anchor(lsaf_selection(field), lv_textarea_get_cursor_pos(field));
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
        if (!win->menu && !win->closing && lsaf_textedit_editable(focused)) {
            /* LVGL's native touch path reports raw code-point offsets. */
            selection_t range = lsaf_selection(focused);
            uint32_t cursor = lv_textarea_get_cursor_pos(focused);
            if (range.end) {
                bool reverse = cursor < range.end;
                lsaf_select_to(focused, reverse ? range.end : range.first,
                               reverse ? range.first : range.end);
                lsaf_menu_open(win, focused, drag->origin, true);
            } else lsaf_select_to(focused, cursor, cursor);
        }
    }
    /* Native touch selection runs through RELEASED. Keep the long-press
     * selection in place until the finger lifts. */
    if (win->holding_menu) {
        lsaf_select_to(win->menu_field, drag->first, drag->end);
        if (win->mouse_state == LV_INDEV_STATE_RELEASED) win->holding_menu = false;
        return;
    }
    lv_obj_t *field = drag->field;
    if (!field) return;
    bool active = !win->closing && lv_group_get_focused(win->group) == field && lsaf_textedit_editable(field);
    if (active) {
        lv_point_t point = win->mouse_position;
        if (point.x != drag->origin.x || point.y != drag->origin.y)
            point = scroll_drag(field, point);
        if (!drag->field) return;
        uint32_t length = (uint32_t)SDL_utf8strlen(lv_textarea_get_text(field));
        selection_t unit = unit_at(field, hit(field, point), drag->clicks);
        if (unit.first < drag->first) lsaf_select_to(field, SDL_min(length, drag->end), unit.first);
        else lsaf_select_to(field, SDL_min(length, drag->first), unit.end);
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
    if (!lsaf_textedit_editable(field) || !lv_obj_is_visible(field) || lv_group_get_focused(win->group) != field) {
        lsaf_menu_close(win);
        return;
    }
    selection_t range = lsaf_selection(field);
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
    selection_t range = lsaf_selection(win->menu_field);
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
    if (pos != handles->anchor) lsaf_select_to(field, handles->anchor, pos);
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
