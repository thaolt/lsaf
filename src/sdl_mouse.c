#include "sdl_driver.h"
#include <SDL3/SDL.h>

static void read_mouse(lv_indev_t *indev, lv_indev_data_t *data)
{
    lsaf_window_t *win = lv_indev_get_user_data(indev);
    data->point = win->mouse_position;
    data->state = win->mouse_state;
}

static void read_pointer(lsaf_window_t *win);

static void poll_mouse(lv_timer_t *timer)
{
    lv_indev_t *mouse = lv_timer_get_user_data(timer);
    lsaf_window_t *win = lv_indev_get_user_data(mouse);
    if (win->closing) return;
    lsaf_context_t previous = lsaf_enter_window(win);
    if (win->handles.dragging) lsaf_handles_drag(win, false);
    else {
        read_pointer(win);
        lsaf_textedit_drag(win);
        if (win->touch_menu) lsaf_handles_update(win);
    }
    lsaf_leave_window(win, previous);
}

/* The input device receives the press before the widget, even on the
 * first click in a previously unfocused field. */
static void begin_selection(lv_event_t *event)
{
    lsaf_textedit_press(lv_event_get_user_data(event), lv_event_get_param(event));
}

/* SDL has a single current cursor across all windows. */
static void leave_text(lsaf_window_t *win)
{
    if (win->text_cursor && SDL_GetCursor() == win->text_cursor)
        SDL_SetCursor(SDL_GetDefaultCursor());
}

static lv_obj_t *object_at(lsaf_window_t *win, lv_point_t point)
{
    lv_obj_t *obj = lv_indev_search_obj(lv_display_get_layer_sys(win->display), &point);
    if (!obj) obj = lv_indev_search_obj(lv_display_get_layer_top(win->display), &point);
    if (!obj) obj = lv_indev_search_obj(lv_display_get_screen_active(win->display), &point);
    if (!obj) obj = lv_indev_search_obj(lv_display_get_layer_bottom(win->display), &point);
    return obj;
}

static void target_deleted(lv_event_t *event)
{
    lv_obj_t **target = lv_event_get_user_data(event);
    *target = NULL;
}

/* LVGL applies click focus on press and on entering an unlocked widget
 * mid-drag, even when the new widget receives no PRESSED event. Suppress it
 * only during that pointer read, including reads from the polling timer. */
static void read_pointer(lsaf_window_t *win)
{
    lv_obj_t *target = NULL;
    if (win->mouse_state == LV_INDEV_STATE_PRESSED) {
        lv_obj_t *obj = object_at(win, win->mouse_position);
        if (obj && lv_obj_has_class(obj, &lv_textarea_class) &&
            lv_obj_get_group(obj) == win->group && lv_obj_is_click_focusable(obj) &&
            lv_obj_add_event_cb(obj, target_deleted, LV_EVENT_DELETE, &target)) {
            target = obj;
            lv_obj_set_click_focusable(target, false);
        }
    }
    lv_indev_read(win->mouse);
    if (target) {
        lv_obj_remove_event_cb_with_user_data(target, target_deleted, &target);
        lv_obj_set_click_focusable(target, true);
    }
}

static void confirm_click(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    text_drag_t *drag = &win->drag;
    lv_obj_t *field = lv_event_get_param(event);
    if (!drag->tap_pending || win->closing || !field || field != drag->field ||
        !lv_obj_is_click_focusable(field) || object_at(win, win->mouse_position) != field) return;
    lv_group_focus_obj(field);
    if (!win->closing && drag->field == field && lv_group_get_focused(win->group) == field) {
        drag->tapped = true;
        if (drag->touch) lsaf_sdl_ime_tap(field);
    }
}

static void long_press(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    if (!win->click_pending) {
        lv_indev_stop_processing(win->mouse);
        return;
    }
    if (!win->drag.touch || !win->drag.tap_pending || win->menu || win->closing) return;
    lv_obj_t *field = lv_event_get_param(event);
    if (!field || field != win->drag.field || !win->drag.cursor_click) return;
    win->drag.tap_pending = false;
    lsaf_menu_open(win, field, win->drag.origin, true);
}

static void hover(lsaf_window_t *win)
{
    lv_obj_t *obj = object_at(win, win->mouse_position);
    if (obj && lv_obj_has_class(obj, &lv_textarea_class) && !lv_obj_has_state(obj, LV_STATE_DISABLED)) {
        if (!win->text_cursor) win->text_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
        if (win->text_cursor && SDL_GetCursor() != win->text_cursor) SDL_SetCursor(win->text_cursor);
    } else leave_text(win);
}

void lsaf_sdl_mouse_destroy(lsaf_window_t *win)
{
    lsaf_menu_close(win);
    leave_text(win);
    if (win->text_cursor) SDL_DestroyCursor(win->text_cursor);
    lv_indev_delete(win->mouse);
}

bool lsaf_sdl_mouse_create(lsaf_window_t *win)
{
    win->mouse = lv_indev_create();
    if (!win->mouse) return false;

    win->mouse_state = LV_INDEV_STATE_RELEASED;
    lv_indev_set_user_data(win->mouse, win);
    lv_indev_set_type(win->mouse, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(win->mouse, win->display);
    lv_indev_set_read_cb(win->mouse, read_mouse);
    lv_indev_add_event_cb(win->mouse, begin_selection, LV_EVENT_PRESSED, win);
    lv_indev_add_event_cb(win->mouse, confirm_click, LV_EVENT_CLICKED, win);
    lv_indev_add_event_cb(win->mouse, long_press, LV_EVENT_LONG_PRESSED, win);
    lv_indev_add_event_cb(win->mouse, long_press, LV_EVENT_LONG_PRESSED_REPEAT, win);
    lv_timer_set_cb(lv_indev_get_read_timer(win->mouse), poll_mouse);
    return true;
}

/* Retain subpixel trackpad deltas. SDL reports positive X to the right
 * and positive Y upward, while LVGL translates the content itself. */
static int wheel_pixels(float *fraction, float delta)
{
    if (!delta) return 0;
    float pixels = *fraction + delta * 48;
    pixels = SDL_clamp(pixels, -32767.0f, 32767.0f);
    int whole = (int)SDL_roundf(pixels);
    *fraction = pixels - whole;
    return whole;
}

static void wheel(lsaf_window_t *win, const SDL_MouseWheelEvent *event)
{
    float sign = event->direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
    sign *= win->dpi ? win->dpi / 160.0f : 1.0f;
    int dx = wheel_pixels(&win->wheel_x, -sign * event->x);
    int dy = wheel_pixels(&win->wheel_y, sign * event->y);
    lv_point_t point = {event->mouse_x, event->mouse_y};
    /* Hand any remaining distance to the next scrollable ancestor. */
    for (lv_obj_t *obj = object_at(win, point); obj && (dx || dy); obj = lv_obj_get_parent(obj)) {
        if (!lv_obj_is_scrollable(obj)) continue;
        lv_dir_t dir = lv_obj_get_scroll_dir(obj);
        int x = (dir & (dx > 0 ? LV_DIR_LEFT : LV_DIR_RIGHT)) ? dx : 0;
        int y = (dir & (dy > 0 ? LV_DIR_TOP : LV_DIR_BOTTOM)) ? dy : 0;
        int left = lv_obj_get_scroll_x(obj);
        int top = lv_obj_get_scroll_y(obj);
        lv_obj_scroll_by_bounded(obj, x, y, LV_ANIM_OFF);
        dx += lv_obj_get_scroll_x(obj) - left;
        dy += lv_obj_get_scroll_y(obj) - top;
    }
}

void lsaf_sdl_mouse_process_event(lsaf_window_t *win, const SDL_Event *event)
{
    bool was_pressed = win->mouse_state == LV_INDEV_STATE_PRESSED;
    switch (event->type) {
        case SDL_EVENT_MOUSE_WHEEL:
            wheel(win, &event->wheel);
            return;
        case SDL_EVENT_MOUSE_MOTION:
            win->mouse_position.x = (int32_t)event->motion.x;
            win->mouse_position.y = (int32_t)event->motion.y;
            if (win->handles.dragging) {
                lsaf_handles_drag(win, false);
                return;
            }
            if (event->motion.which != SDL_TOUCH_MOUSEID) hover(win);
            win->mouse_state = (event->motion.state & SDL_BUTTON_LMASK) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (win->handles.dragging && event->button.button == SDL_BUTTON_LEFT) {
                if (!event->button.down) {
                    win->mouse_position = (lv_point_t){event->button.x, event->button.y};
                    lsaf_handles_drag(win, true);
                }
                return;
            }
            if (event->button.down) {
                lv_point_t point = {(int32_t)event->button.x, (int32_t)event->button.y};
                if (win->touch_menu && event->button.button == SDL_BUTTON_LEFT &&
                    event->button.which == SDL_TOUCH_MOUSEID && lsaf_handles_press(win, point)) return;
                if (win->menu) {
                    lv_area_t area;
                    lv_obj_get_coords(win->menu, &area);
                    if (point.x < area.x1 || point.x > area.x2 || point.y < area.y1 || point.y > area.y2)
                        lsaf_menu_close(win);
                }
                if (event->button.button == SDL_BUTTON_RIGHT && !win->menu &&
                    win->mouse_state == LV_INDEV_STATE_RELEASED) {
                    leave_text(win);
                    lsaf_menu_open(win, object_at(win, point), point, false);
                }
            }
            if (event->button.button != SDL_BUTTON_LEFT) return;
            if (event->button.down) {
                lv_point_t point = {event->button.x, event->button.y};
                lv_obj_t *origin = object_at(win, point);
                win->drag.tap_pending = origin && lv_obj_has_class(origin, &lv_textarea_class) &&
                                        lv_obj_is_click_focusable(origin);
                win->drag.clicks = event->button.clicks;
                win->drag.shift = SDL_GetModState() & SDL_KMOD_SHIFT;
                win->drag.touch = event->button.which == SDL_TOUCH_MOUSEID;
                win->press_origin = point;
                win->click_tolerance = lsaf_window_dp(win, win->drag.touch ? 10 : 4);
                win->click_pending = true;
            }
            win->mouse_position.x = (int32_t)event->button.x;
            win->mouse_position.y = (int32_t)event->button.y;
            win->mouse_state = event->button.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            leave_text(win);
            return;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            lsaf_menu_close(win);
            win->click_pending = false;
            win->mouse_state = LV_INDEV_STATE_RELEASED;
            break;
        default:
            return;
    }
    /* Track the entire path, including the final button-up position. A
     * swipe stays canceled even if the pointer returns to its origin. */
    if (win->click_pending) {
        int64_t dx = win->mouse_position.x - win->press_origin.x;
        int64_t dy = win->mouse_position.y - win->press_origin.y;
        int64_t limit = win->click_tolerance;
        if (dx * dx + dy * dy > limit * limit) win->click_pending = false;
    }
    if (!win->click_pending) {
        win->drag.tap_pending = false;
        /* Keep sending motion to drag controls. At release, ask LVGL for
         * PRESS_LOST instead of a click unless it owns an active scroll. */
        if (was_pressed && win->mouse_state == LV_INDEV_STATE_RELEASED &&
            !lv_indev_get_scroll_obj(win->mouse))
            lv_indev_wait_release(win->mouse);
    }
    read_pointer(win);
    lsaf_textedit_drag(win);
    if (win->mouse_state == LV_INDEV_STATE_RELEASED) {
        win->click_pending = false;
        win->drag.tap_pending = false;
    }
}
