#include "../sdl_driver.h"

enum { CUT, COPY, PASTE, SELECT_ALL, ACTION_COUNT };

static void field_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_DELETE || code == LV_EVENT_DEFOCUSED || code == LV_EVENT_VALUE_CHANGED)
        lsaf_menu_close(lv_event_get_user_data(event));
}

static void menu_deleted(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    for (int i = 0; i < 2; i++) {
        if (win->handles.dot[i]) lv_obj_delete(win->handles.dot[i]);
    }
    win->handles = (text_handles_t){0};
    win->touch_menu = false;
    win->menu = NULL;
    win->holding_menu = false;
    lv_obj_remove_event_cb_with_user_data(win->menu_field, field_event, win);
    win->menu_field = NULL;
}

void lsaf_menu_close(lsaf_window_t *win)
{
    if (win->menu) lv_obj_delete(win->menu);
}

static void run_action(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    lv_obj_t *field = win->menu_field;
    int32_t action = lv_obj_get_index(button);
    if (lv_obj_has_state(button, LV_STATE_DISABLED)) return;
    if (action == SELECT_ALL && win->touch_menu && !win->closing &&
        lv_group_get_focused(win->group) == field) {
        lsaf_textedit_select_all(field);
        lsaf_menu_open(win, field, win->drag.origin, true);
        return;
    }
    lsaf_menu_close(win);
    if (win->closing || lv_group_get_focused(win->group) != field) return;
    switch (action) {
        case CUT: lsaf_textedit_cut(field); break;
        case COPY: lsaf_textedit_copy(field); break;
        case PASTE: lsaf_textedit_paste(field); break;
        case SELECT_ALL: lsaf_textedit_select_all(field); break;
    }
}

void lsaf_menu_open(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch)
{
    lsaf_menu_close(win);
    if (!field || !lv_obj_has_class(field, &lv_textarea_class) ||
        lv_obj_has_state(field, LV_STATE_DISABLED) || lv_obj_get_group(field) != win->group) return;
    if (lsaf_sdl_ime_is_composing(win->window)) lsaf_sdl_ime_cancel();
    lv_group_focus_obj(field);
    if (win->closing || lv_group_get_focused(win->group) != field) return;
    /* Direct touch drags and Select all already established their range. */
    if (!touch || win->mouse_state == LV_INDEV_STATE_PRESSED)
        lsaf_textedit_context(win, field, point, touch);

    bool copy = lv_textarea_text_is_selected(field) && !lv_textarea_get_password_mode(field);
    bool enabled[] = {copy, copy, lsaf_sdl_clipboard_has_text(), *lv_textarea_get_text(field) != 0};
    static const char *const captions[] = {"Cut", "Copy", "Paste", "Select all"};
    int32_t w = lv_display_get_horizontal_resolution(win->display);
    int32_t h = lv_display_get_vertical_resolution(win->display);
    int32_t margin = touch ? SDL_min(12, w / 8) : 0;
    int32_t width = 156;
    int32_t row = 36;
    int32_t items[ACTION_COUNT] = {0};
    if (touch) {
        const lv_font_t *font = lsaf_get_default_font();
        row = SDL_max(48, lv_font_get_line_height(font) + 16);
        width = 8;
        for (int i = 0; i < ACTION_COUNT; i++) {
            if (!enabled[i]) continue;
            lv_point_t size;
            lv_text_get_size(&size, captions[i], font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            items[i] = SDL_max(60, size.x + 30);
            width += items[i];
        }
        if (width == 8) return;
    }
    width = SDL_min(w - 2 * margin, width);
    int32_t height = SDL_min(h, 8 + (touch ? row : row * ACTION_COUNT));
    int32_t x = touch ? point.x - width / 2 : point.x;
    int32_t y = touch ? point.y - height - 26 : point.y;
    if (y < margin) y = point.y + 26;
    else if (y + height > h) y = point.y - height;

    lv_obj_t *panel = lv_obj_create(lv_display_get_layer_top(win->display));
    win->menu = panel;
    win->menu_field = field;
    win->touch_menu = touch;
    win->holding_menu = touch && win->mouse_state == LV_INDEV_STATE_PRESSED;
    lv_obj_add_event_cb(field, field_event, LV_EVENT_ALL, win);
    lv_obj_add_event_cb(panel, menu_deleted, LV_EVENT_DELETE, win);
    lv_obj_set_click_focusable(panel, false);
    lv_obj_set_size(panel, width, height);
    lv_obj_set_pos(panel, SDL_clamp(x, margin, w - width - margin), SDL_clamp(y, 0, h - height));
    lv_obj_set_style_pad_all(panel, 4, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_radius(panel, touch ? LV_RADIUS_CIRCLE : 10, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(touch ? 0xffffff : 0x203347), 0);
    lv_obj_set_style_shadow_width(panel, touch ? 18 : 12, 0);
    lv_obj_set_style_shadow_opa(panel, LV_OPA_20, 0);
    if (touch) {
        lv_obj_set_style_shadow_offset_y(panel, 3, 0);
        lv_obj_set_style_shadow_color(panel, lv_color_hex(0x182638), 0);
        lv_obj_set_style_text_font(panel, lsaf_get_default_font(), 0);
    }
    int32_t offset = 0;
    for (int i = 0; i < ACTION_COUNT; i++) {
        lv_obj_t *button = lv_button_create(panel);
        lv_group_remove_obj(button);
        lv_obj_set_click_focusable(button, false);
        /* Keep child indices stable for run_action even when an item is hidden. */
        if (touch && !enabled[i]) {
            lv_obj_set_hidden(button, true);
            continue;
        }
        lv_obj_set_size(button, touch ? items[i] : width - 8, row);
        lv_obj_set_pos(button, touch ? offset : 0, touch ? 0 : i * row);
        offset += items[i];
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_set_style_radius(button, touch ? LV_RADIUS_CIRCLE : 7, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_40, LV_STATE_HOVERED);
        lv_obj_set_style_text_color(button, touch ? lv_color_hex(0x192635) : lv_color_white(), 0);
        if (touch) {
            lv_obj_set_style_bg_color(button, lv_color_hex(0xdcecff), LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, LV_STATE_HOVERED);
            lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED | LV_STATE_HOVERED);
        }
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text_static(label, captions[i]);
        lv_obj_align(label, touch ? LV_ALIGN_CENTER : LV_ALIGN_LEFT_MID, touch ? 0 : 12, 0);
        if (!enabled[i]) {
            lv_obj_add_state(button, LV_STATE_DISABLED);
            lv_obj_set_style_text_color(label, lv_color_hex(0x93a5b7), 0);
        }
        lv_obj_add_event_cb(button, run_action, LV_EVENT_CLICKED, win);
    }
    lv_obj_update_layout(panel);
    if (touch) lsaf_handles_update(win);
}
