#include "sdl_driver.h"
#include <SDL3/SDL.h>

static void read_mouse(lv_indev_t *indev, lv_indev_data_t *data)
{
    lsaf_window_t *win = lv_indev_get_user_data(indev);
    data->point = win->mouse_position;
    data->state = win->mouse_state;
}

static void poll_mouse(lv_timer_t *timer)
{
    lv_indev_t *mouse = lv_timer_get_user_data(timer);
    lsaf_window_t *win = lv_indev_get_user_data(mouse);
    if (win->closing) return;
    lsaf_context_t previous = lsaf_enter_window(win);
    if (win->handles.dragging) lsaf_handles_drag(win, false);
    else {
        lv_indev_read(mouse);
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
    return obj;
}

static void long_press(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    if (!win->drag.touch || win->menu || win->closing) return;
    lv_obj_t *field = lv_event_get_param(event);
    if (field != lv_group_get_focused(win->group) ||
        SDL_abs(win->mouse_position.x - win->drag.origin.x) > 10 ||
        SDL_abs(win->mouse_position.y - win->drag.origin.y) > 10) return;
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
    lv_indev_add_event_cb(win->mouse, long_press, LV_EVENT_LONG_PRESSED, win);
    lv_timer_set_cb(lv_indev_get_read_timer(win->mouse), poll_mouse);
    return true;
}

void lsaf_sdl_mouse_process_event(lsaf_window_t *win, const SDL_Event *event)
{
    switch (event->type) {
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
                win->drag.clicks = event->button.clicks;
                win->drag.shift = SDL_GetModState() & SDL_KMOD_SHIFT;
                win->drag.touch = event->button.which == SDL_TOUCH_MOUSEID;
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
            win->drag.selecting = false;
            win->mouse_state = LV_INDEV_STATE_RELEASED;
            break;
        default:
            return;
    }
    lv_indev_read(win->mouse);
    lsaf_textedit_drag(win);
}
