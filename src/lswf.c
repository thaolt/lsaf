#include "lswf.h"
#include "sdl_driver.h"
#include <SDL3/SDL.h>

static bool running;
static bool quit_on_last_window = true;

static uint32_t tick(void)
{
    return (uint32_t)SDL_GetTicks();
}

static SDL_WindowID event_window_id(const SDL_Event *event)
{
    switch (event->type) {
        case SDL_EVENT_MOUSE_MOTION:      return event->motion.windowID;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:   return event->button.windowID;
        case SDL_EVENT_KEY_DOWN:          return event->key.windowID;
        case SDL_EVENT_TEXT_INPUT:        return event->text.windowID;
        case SDL_EVENT_TEXT_EDITING:      return event->edit.windowID;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_WINDOW_FOCUS_LOST: return event->window.windowID;
        default:                          return 0;
    }
}

static void dispatch(SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        running = false;
        return;
    }

    lswf_window_t *win = lswf_window_from_id(event_window_id(event));
    if (!win) return;

    if (event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        lswf_window_destroy(win);
        return;
    }
    if (event->type == SDL_EVENT_WINDOW_EXPOSED || event->type == SDL_EVENT_WINDOW_RESTORED ||
        event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        /* The window surface can lose its contents while LVGL's widgets stay unchanged. */
        lv_obj_invalidate(lv_display_get_screen_active(win->display));
        return;
    }
    lswf_context_t previous = lswf_enter_window(win);
#ifdef __ANDROID__
    SDL_ConvertEventToRenderCoordinates(win->renderer, event);
#endif
    lswf_sdl_mouse_process_event(win, event);
    lswf_sdl_keyboard_process_event(win, event);
    lswf_leave_window(win, previous);
}

bool lswf_init(const char *title, int width, int height)
{
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
    /* Let the window list decide when closing a window should quit the app. */
    SDL_SetHintWithPriority(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0", SDL_HINT_OVERRIDE);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("%s", SDL_GetError());
        return false;
    }

    lv_init();
    lv_tick_set_cb(tick);

    if (!lswf_window_create(title, width, height)) {
        lswf_deinit();
        return false;
    }
    return true;
}

void lswf_run(void)
{
    SDL_Event event;
    running = true;
    lswf_sdl_keyboard_sync();
    while (running) {
        while (SDL_PollEvent(&event)) {
            dispatch(&event);
            lswf_sdl_keyboard_sync();
        }
        uint32_t delay = lv_timer_handler();
        lswf_window_reap();
        lswf_sdl_keyboard_sync();
        if (lswf_window_is_empty()) {
            if (quit_on_last_window) {
                running = false;
            } else if (SDL_WaitEventTimeout(&event, 100)) {
                dispatch(&event);
            }
        } else {
            if (delay > 5) delay = 5;
            if (delay > 0) SDL_Delay(delay);
        }
    }
}

void lswf_deinit(void)
{
    lswf_window_destroy_all();
    lv_deinit();
    SDL_Quit();
}

void lswf_quit(void)
{
    running = false;
}

void lswf_set_quit_on_last_window(bool enable)
{
    quit_on_last_window = enable;
}
