#include "lsaf.h"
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
        case SDL_EVENT_MOUSE_WHEEL:       return event->wheel.windowID;
        case SDL_EVENT_MOUSE_MOTION:      return event->motion.windowID;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:   return event->button.windowID;
        case SDL_EVENT_KEY_DOWN:          return event->key.windowID;
        case SDL_EVENT_TEXT_INPUT:        return event->text.windowID;
        case SDL_EVENT_TEXT_EDITING:      return event->edit.windowID;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        case SDL_EVENT_WINDOW_FOCUS_LOST: return event->window.windowID;
#ifdef LSAF_RENDERER_SDL3
        case SDL_EVENT_RENDER_TARGETS_RESET:
        case SDL_EVENT_RENDER_DEVICE_RESET: return event->render.windowID;
#endif
        default:                          return 0;
    }
}

static void dispatch(SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        running = false;
        return;
    }

    lsaf_window_t *win = lsaf_window_from_id(event_window_id(event));
    if (!win) return;

    if (event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        lsaf_window_destroy(win);
        return;
    }
#ifdef LSAF_RENDERER_SDL3
    if (event->type == SDL_EVENT_RENDER_TARGETS_RESET || event->type == SDL_EVENT_RENDER_DEVICE_RESET) {
        if (event->type == SDL_EVENT_RENDER_DEVICE_RESET) lsaf_sdl_display_reset(win);
        lv_obj_invalidate(lv_display_get_screen_active(win->display));
        return;
    }
#endif
#ifdef SDL_PLATFORM_IOS
    /* Fixed layouts also move with the safe area. */
    bool follows_output = true;
#else
    bool follows_output = win->resizable;
#endif
    if (follows_output && (event->type == SDL_EVENT_WINDOW_RESIZED ||
                           event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                           event->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                           event->type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED ||
                           event->type == SDL_EVENT_WINDOW_RESTORED)) {
        lsaf_sdl_display_resize(win);
        return;
    }
    if (event->type == SDL_EVENT_WINDOW_EXPOSED || event->type == SDL_EVENT_WINDOW_RESTORED ||
        event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        /* The window surface can lose its contents while LVGL's widgets stay unchanged. */
        lv_obj_invalidate(lv_display_get_screen_active(win->display));
        return;
    }
    lsaf_context_t previous = lsaf_enter_window(win);
    SDL_ConvertEventToRenderCoordinates(win->renderer, event);
    lsaf_sdl_mouse_process_event(win, event);
    lsaf_sdl_keyboard_process_event(win, event);
    lsaf_leave_window(win, previous);
}

static bool init_window(const char *title, int width, int height, bool resizable)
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

    if (!lsaf_window_create_internal(title, width, height, resizable) || !lsaf_set_default_font(NULL)) {
        lsaf_deinit();
        return false;
    }
    return true;
}

bool lsaf_init(const char *title, int width, int height)
{
    return init_window(title, width, height, false);
}

bool lsaf_init_resizable(const char *title, int width, int height)
{
    return init_window(title, width, height, true);
}

void lsaf_run(void)
{
    SDL_Event event;
    running = true;
    lsaf_sdl_keyboard_sync();
    while (running) {
#ifdef __EMSCRIPTEN__
        size_t queued_texts = lsaf_web_text_count();
#endif
        while (SDL_PollEvent(&event)) {
            dispatch(&event);
            lsaf_sdl_keyboard_sync();
        }
#ifdef __EMSCRIPTEN__
        lsaf_web_poll(queued_texts);
#endif
        uint32_t delay = lv_timer_handler();
        lsaf_window_reap();
        lsaf_sdl_keyboard_sync();
        if (lsaf_window_is_empty()) {
            if (quit_on_last_window) {
                running = false;
            } else if (SDL_WaitEventTimeout(&event, 100)) {
                dispatch(&event);
            }
        } else {
            if (delay > 5) delay = 5;
#ifdef __EMSCRIPTEN__
            /* Always yield, or the browser cannot paint or deliver input. */
            if (!delay) delay = 1;
#endif
            if (delay > 0) SDL_Delay(delay);
        }
    }
}

void lsaf_deinit(void)
{
    lsaf_window_destroy_all();
    lsaf_fonts_destroy();
    lv_deinit();
    SDL_Quit();
#ifdef __EMSCRIPTEN__
    lsaf_web_stopped();
#endif
}

void lsaf_quit(void)
{
    running = false;
}

void lsaf_set_quit_on_last_window(bool enable)
{
    quit_on_last_window = enable;
}
