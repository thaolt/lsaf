#include "lswf.h"
#include "sdl_driver.h"
#include <SDL3/SDL.h>

static uint32_t tick(void)
{
    return (uint32_t)SDL_GetTicks();
}

bool lswf_init(const char *title, int width, int height)
{
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("%s", SDL_GetError());
        return false;
    }

    lv_init();
    lv_tick_set_cb(tick);

    lv_display_t *display = lswf_sdl_display_create(title, width, height);
    if (!display || !lswf_sdl_mouse_create(display) || !lswf_sdl_keyboard_create(display)) {
        lswf_deinit();
        return false;
    }
    return true;
}

void lswf_run(void)
{
    bool running = true;
    lswf_sdl_keyboard_sync();
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            }
            lswf_sdl_mouse_process_event(&event);
            lswf_sdl_keyboard_process_event(&event);
            lswf_sdl_keyboard_sync();
        }
        uint32_t delay = lv_timer_handler();
        lswf_sdl_keyboard_sync();
        if (delay > 5) delay = 5;
        if (delay > 0) SDL_Delay(delay);
    }
}

void lswf_deinit(void)
{
    lswf_sdl_keyboard_destroy();
    lv_deinit();
    lswf_sdl_display_destroy();
    SDL_Quit();
}
