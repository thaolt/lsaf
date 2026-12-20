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
    lv_indev_read(mouse);
    lsaf_leave_window(win, previous);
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
    lv_timer_set_cb(lv_indev_get_read_timer(win->mouse), poll_mouse);
    return true;
}

void lsaf_sdl_mouse_process_event(lsaf_window_t *win, const SDL_Event *event)
{
    switch (event->type) {
        case SDL_EVENT_MOUSE_MOTION:
            win->mouse_position.x = (int32_t)event->motion.x;
            win->mouse_position.y = (int32_t)event->motion.y;
            win->mouse_state = (event->motion.state & SDL_BUTTON_LMASK) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button != SDL_BUTTON_LEFT) return;
            win->mouse_position.x = (int32_t)event->button.x;
            win->mouse_position.y = (int32_t)event->button.y;
            win->mouse_state = event->button.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            win->mouse_state = LV_INDEV_STATE_RELEASED;
            break;
        default:
            return;
    }
    lv_indev_read(win->mouse);
}
