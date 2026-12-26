#include "sdl_driver.h"

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area;
    lsaf_window_t *win = lv_display_get_driver_data(display);
    int pitch = lv_display_get_horizontal_resolution(display) * sizeof(uint32_t);
    SDL_UpdateTexture(win->texture, NULL, data, pitch);
#ifdef __ANDROID__
    if (!win->resizable) {
        /* TODO: Match the letterbox color to the active LVGL screen background. */
        SDL_SetRenderDrawColor(win->renderer, 245, 245, 245, 255);
        SDL_RenderClear(win->renderer);
    }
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

    SDL_WindowFlags flags = win->resizable ? (SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY) : 0;
#ifdef __EMSCRIPTEN__
    /* Ask for WebGL up front. SDL loses the canvas size if the renderer
     * has to recreate the window. */
    flags |= SDL_WINDOW_OPENGL;
    lsaf_web_canvas_size(width, height, win->resizable);
#endif
    if (!SDL_CreateWindowAndRenderer(title, width, height, flags, &win->window, &win->renderer)) {
        SDL_Log("%s", SDL_GetError());
        return false;
    }

#ifdef __ANDROID__
    if (!win->resizable && !SDL_SetRenderLogicalPresentation(win->renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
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

    if (win->resizable) {
        int w, h;
        if (SDL_GetRenderOutputSize(win->renderer, &w, &h) && w > 0 && h > 0) {
            if ((uint64_t)w * h > UINT32_MAX / sizeof(uint32_t)) return false;
            width = w;
            height = h;
        }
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

/* LVGL defines one density-independent unit at 160 DPI. SDL already
 * combines the pixel density and the user's preferred display scale. */
static void update_density(lsaf_window_t *win)
{
    float scale = SDL_GetWindowDisplayScale(win->window);
    int dpi = scale > 0 ? (int)SDL_lroundf(160 * scale) : 160;
    if (dpi == win->dpi) return;
    win->dpi = dpi;
    lv_display_set_dpi(win->display, dpi);
    lv_indev_set_scroll_limit(win->mouse, LV_MIN(255, lv_display_dpx(win->display, LV_INDEV_DEF_SCROLL_LIMIT)));
    SDL_Log("LSAF native display: %dx%d at %d DPI", lv_display_get_horizontal_resolution(win->display),
            lv_display_get_vertical_resolution(win->display), dpi);
}

void lsaf_sdl_display_resize(lsaf_window_t *win)
{
    int width, height;
    if (!SDL_GetRenderOutputSize(win->renderer, &width, &height)) return;
    if (width <= 0 || height <= 0 || (uint64_t)width * height > UINT32_MAX / sizeof(uint32_t)) return;

    lv_display_t *display = win->display;
    if (width == lv_display_get_horizontal_resolution(display) &&
        height == lv_display_get_vertical_resolution(display)) {
        update_density(win);
        lv_obj_invalidate(lv_display_get_screen_active(display));
        return;
    }

    /* Prepare the entire new surface before notifying any layout callbacks. */
    uint32_t size = (uint32_t)width * height * sizeof(uint32_t);
    uint32_t *pixels = SDL_malloc(size);
    SDL_Texture *texture = SDL_CreateTexture(win->renderer, SDL_PIXELFORMAT_XRGB8888,
                                             SDL_TEXTUREACCESS_STREAMING, width, height);
    lv_draw_buf_t *buffer = pixels && texture ?
        lv_draw_buf_import(lv_display_get_draw_buf_interface(win->display), pixels, size, width, height,
                           LV_COLOR_FORMAT_XRGB8888, width * sizeof(uint32_t), 0) : NULL;
    if (!buffer) {
        SDL_Log("Cannot resize display to %dx%d", width, height);
        if (texture) SDL_DestroyTexture(texture);
        SDL_free(pixels);
        return;
    }

    lv_display_set_draw_buffers(display, buffer, NULL, NULL);
    if (win->draw_buffer) lv_draw_buf_destroy(win->draw_buffer);
    win->draw_buffer = buffer;
    SDL_DestroyTexture(win->texture);
    SDL_free(win->pixels);
    win->texture = texture;
    win->pixels = pixels;

    lsaf_context_t previous = lsaf_enter_window(win);
    update_density(win);
    lv_display_set_resolution(display, width, height);
    lsaf_leave_window(win, previous);
}

bool lsaf_window_set_resizable(lsaf_window_t *win, bool enabled)
{
    if (!win || win->closing) return false;
#ifndef __ANDROID__
    if (!SDL_SetWindowResizable(win->window, enabled)) return false;
#endif
    if (!SDL_SetRenderLogicalPresentation(win->renderer,
            lv_display_get_horizontal_resolution(win->display),
            lv_display_get_vertical_resolution(win->display),
            enabled ? SDL_LOGICAL_PRESENTATION_DISABLED : SDL_LOGICAL_PRESENTATION_LETTERBOX)) return false;
    win->resizable = enabled;
    if (enabled) lsaf_sdl_display_resize(win);
    return true;
}
