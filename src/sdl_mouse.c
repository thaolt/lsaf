#include "sdl_driver.h"
#include <SDL3/SDL.h>

static lv_indev_t *mouse;
static lv_point_t position;
static lv_indev_state_t state;

static void read_mouse(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = position;
    data->state = state;
}

lv_indev_t *lswf_sdl_mouse_create(lv_display_t *display)
{
    mouse = lv_indev_create();
    if (mouse) {
        float x, y;
        SDL_GetMouseState(&x, &y);
        position.x = (int32_t)x;
        position.y = (int32_t)y;
        state = LV_INDEV_STATE_RELEASED;
        lv_indev_set_type(mouse, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(mouse, display);
        lv_indev_set_read_cb(mouse, read_mouse);
    }
    return mouse;
}

void lswf_sdl_mouse_process_event(const SDL_Event *event)
{
    if (!mouse) return;

    switch (event->type) {
        case SDL_EVENT_MOUSE_MOTION:
            position.x = (int32_t)event->motion.x;
            position.y = (int32_t)event->motion.y;
            state = (event->motion.state & SDL_BUTTON_LMASK) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button != SDL_BUTTON_LEFT) return;
            position.x = (int32_t)event->button.x;
            position.y = (int32_t)event->button.y;
            state = event->button.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            state = LV_INDEV_STATE_RELEASED;
            break;
        default:
            return;
    }
    lv_indev_read(mouse);
}
