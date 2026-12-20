#include "sdl_driver.h"

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area;
    lsaf_window_t *win = lv_display_get_driver_data(display);
    int pitch = lv_display_get_horizontal_resolution(display) * sizeof(uint32_t);
    SDL_UpdateTexture(win->texture, NULL, data, pitch);
#ifdef __ANDROID__
    /* TODO: Match the letterbox color to the active LVGL screen background. */
    SDL_SetRenderDrawColor(win->renderer, 245, 245, 245, 255);
    SDL_RenderClear(win->renderer);
#endif
    SDL_RenderTexture(win->renderer, win->texture, NULL, NULL);
    SDL_RenderPresent(win->renderer);
    lv_display_flush_ready(display);
}

bool lsaf_sdl_display_create(lsaf_window_t *win, const char *title, int width, int height)
{
    if (width <= 0 || height <= 0 || (uint64_t)width * height * sizeof(uint32_t) > UINT32_MAX) {
        return false;
    }

    if (!SDL_CreateWindowAndRenderer(title, width, height, 0, &win->window, &win->renderer)) {
        SDL_Log("%s", SDL_GetError());
        return false;
    }

#ifdef __ANDROID__
    if (!SDL_SetRenderLogicalPresentation(win->renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_Log("Cannot scale the display: %s", SDL_GetError());
        return false;
    }
#endif
    if (!SDL_SetRenderVSync(win->renderer, 0)) {
        SDL_Log("Unable to disable renderer VSync: %s", SDL_GetError());
    }
    SDL_Log("SDL renderer: %s", SDL_GetRendererName(win->renderer));
    int vsync;
    if (SDL_GetRenderVSync(win->renderer, &vsync)) {
        SDL_Log("SDL renderer VSync: %d", vsync);
    }

    win->texture = SDL_CreateTexture(win->renderer, SDL_PIXELFORMAT_XRGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, width, height);
    uint32_t size = (uint32_t)((uint64_t)width * height * sizeof(uint32_t));
    win->pixels = SDL_malloc(size);
    if (!win->texture || !win->pixels) {
        SDL_Log("Unable to create display buffer: %s", SDL_GetError());
        return false;
    }

    win->display = lv_display_create(width, height);
    if (!win->display) {
        return false;
    }
    lv_display_set_driver_data(win->display, win);
    lv_display_set_color_format(win->display, LV_COLOR_FORMAT_XRGB8888);
    if (lv_display_set_buffers(win->display, win->pixels, NULL, size, LV_DISPLAY_RENDER_MODE_FULL) != LV_RESULT_OK) {
        return false;
    }
    lv_display_set_flush_cb(win->display, flush);
    return true;
}
