#include "sdl_driver.h"
#include <SDL3/SDL.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static uint32_t *pixels;

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area;
    int pitch = lv_display_get_horizontal_resolution(display) * sizeof(uint32_t);
    SDL_UpdateTexture(texture, NULL, data, pitch);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    lv_display_flush_ready(display);
}

lv_display_t *lswf_sdl_display_create(const char *title, int width, int height)
{
    if (width <= 0 || height <= 0 || (uint64_t)width * height * sizeof(uint32_t) > UINT32_MAX) {
        return NULL;
    }

    if (!SDL_CreateWindowAndRenderer(title, width, height, 0, &window, &renderer)) {
        SDL_Log("%s", SDL_GetError());
        return NULL;
    }

    if (!SDL_SetRenderVSync(renderer, 0)) {
        SDL_Log("Unable to disable renderer VSync: %s", SDL_GetError());
    }
    SDL_Log("SDL renderer: %s", SDL_GetRendererName(renderer));
    int vsync;
    if (SDL_GetRenderVSync(renderer, &vsync)) {
        SDL_Log("SDL renderer VSync: %d", vsync);
    }

    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888,
                                SDL_TEXTUREACCESS_STREAMING, width, height);
    uint32_t size = (uint32_t)((uint64_t)width * height * sizeof(uint32_t));
    pixels = SDL_malloc(size);
    if (!texture || !pixels) {
        SDL_Log("Unable to create display buffer: %s", SDL_GetError());
        return NULL;
    }

    lv_display_t *display = lv_display_create(width, height);
    if (!display) {
        return NULL;
    }
    lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
    if (lv_display_set_buffers(display, pixels, NULL, size, LV_DISPLAY_RENDER_MODE_FULL) != LV_RESULT_OK) {
        return NULL;
    }
    lv_display_set_flush_cb(display, flush);
    return display;
}

SDL_Window *lswf_sdl_display_get_window(void)
{
    return window;
}

void lswf_sdl_display_destroy(void)
{
    SDL_free(pixels);
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    pixels = NULL;
    texture = NULL;
    renderer = NULL;
    window = NULL;
}
