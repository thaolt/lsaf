#include "sdl_driver.h"

/* Render output available to LVGL, in native pixels. */
static bool drawable_area(lsaf_window_t *win, SDL_Rect *area)
{
#ifdef SDL_PLATFORM_IOS
    /* iOS windows extend under the status bar, notch and home indicator. */
    SDL_Rect safe;
    float density = SDL_GetWindowPixelDensity(win->window);
    if (density <= 0 || !SDL_GetWindowSafeArea(win->window, &safe)) return false;
    area->x = (int)SDL_lroundf(safe.x * density);
    area->y = (int)SDL_lroundf(safe.y * density);
    area->w = (int)SDL_lroundf(safe.w * density);
    area->h = (int)SDL_lroundf(safe.h * density);
#else
    area->x = area->y = 0;
    if (!SDL_GetRenderOutputSize(win->renderer, &area->w, &area->h)) return false;
#endif
    return area->w > 0 && area->h > 0;
}

#ifdef SDL_PLATFORM_IOS
/* Fixed layouts are scaled and centered in the safe area. SDL maps input
 * through the same viewport and scale. */
static void fit_safe_area(lsaf_window_t *win)
{
    SDL_Rect area;
    if (!drawable_area(win, &area)) return;
#ifdef LSAF_RENDERER_SDL3
    /* The viewport and scale belong to the window, not a draw target. */
    SDL_SetRenderTarget(win->renderer, NULL);
#endif
    int width = lv_display_get_horizontal_resolution(win->display);
    int height = lv_display_get_vertical_resolution(win->display);
    float scale = win->resizable ? 1.0f : SDL_min((float)area.w / width, (float)area.h / height);
    SDL_Rect viewport = {
        (int)SDL_lroundf((area.x + (area.w - width * scale) / 2) / scale),
        (int)SDL_lroundf((area.y + (area.h - height * scale) / 2) / scale),
        width, height
    };
    SDL_SetRenderScale(win->renderer, scale, scale);
    SDL_SetRenderViewport(win->renderer, &viewport);
}
#endif

static void present(lsaf_window_t *win, SDL_Texture *texture)
{
#ifdef __ANDROID__
    if (!win->resizable) {
        /* TODO: Match the letterbox color to the active LVGL screen background. */
        SDL_SetRenderDrawColor(win->renderer, 245, 245, 245, 255);
        SDL_RenderClear(win->renderer);
    }
#elif defined(SDL_PLATFORM_IOS)
    /* Extend the screen background into the margins around the safe area. */
    lv_color_t color = lv_obj_get_style_bg_color(lv_display_get_screen_active(win->display), LV_PART_MAIN);
    SDL_SetRenderDrawColor(win->renderer, color.red, color.green, color.blue, 255);
    SDL_RenderClear(win->renderer);
#endif
    SDL_RenderTexture(win->renderer, texture, NULL, NULL);
    SDL_RenderPresent(win->renderer);
}

#ifdef LSAF_RENDERER_SDL3
/* The display's buffer is a render target which keeps its content, so LVGL
 * redraws only invalidated areas and each frame is presented once. */
static void flush(lv_display_t *display, const lv_area_t *area, lv_draw_buf_t *buffer)
{
    (void)area;
    if (lv_display_flush_is_last(display)) {
        lsaf_window_t *win = lv_display_get_driver_data(display);
        SDL_SetRenderTarget(win->renderer, NULL);
        present(win, lv_draw_sdl3_get_texture(buffer));
        win->presented_frames++;
    }
    lv_display_flush_ready(display);
}

static lv_draw_buf_t *create_buffer(lsaf_window_t *win, int width, int height)
{
    return lv_draw_buf_create_display(lv_display_get_draw_buf_interface(win->display), width, height,
                                      LV_COLOR_FORMAT_XRGB8888);
}

static void use_buffer(lsaf_window_t *win, lv_draw_buf_t *buffer)
{
    lv_display_set_draw_buffers(win->display, buffer, NULL, NULL);
    if (win->draw_buffer) lv_draw_buf_destroy(win->draw_buffer);
    win->draw_buffer = buffer;
}

static bool attach_display(lsaf_window_t *win, int width, int height)
{
    win->display = lv_display_create(width, height);
    if (!win->display) return false;
    lv_display_set_driver_data(win->display, win);
    lv_display_set_color_format(win->display, LV_COLOR_FORMAT_XRGB8888);
    win->draw_unit = lv_draw_sdl3_create(win->renderer);
    if (!win->draw_unit || lv_display_set_draw_unit(win->display, win->draw_unit) != LV_RESULT_OK) return false;
    lv_draw_buf_t *buffer = create_buffer(win, width, height);
    if (!buffer) return false;
    use_buffer(win, buffer);
    lv_display_set_render_mode(win->display, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_draw_buf_flush_cb(win->display, flush);
    return true;
}

/* Every texture is gone after a device reset. */
void lsaf_sdl_display_reset(lsaf_window_t *win)
{
    int width = lv_display_get_horizontal_resolution(win->display);
    int height = lv_display_get_vertical_resolution(win->display);
    lv_draw_sdl3_drop_caches(win->draw_unit);
    lv_draw_buf_t *buffer = create_buffer(win, width, height);
    if (buffer) use_buffer(win, buffer);
}
#else
static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area;
    lsaf_window_t *win = lv_display_get_driver_data(display);
    int pitch = lv_display_get_horizontal_resolution(display) * sizeof(uint32_t);
    SDL_UpdateTexture(win->texture, NULL, data, pitch);
    present(win, win->texture);
    lv_display_flush_ready(display);
}

static bool attach_display(lsaf_window_t *win, int width, int height)
{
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
#endif

bool lsaf_sdl_display_create(lsaf_window_t *win, const char *title, int width, int height)
{
    if (width <= 0 || height <= 0 || (uint64_t)width * height * sizeof(uint32_t) > UINT32_MAX) {
        return false;
    }

    SDL_WindowFlags flags = win->resizable ? (SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY) : 0;
#ifdef SDL_PLATFORM_IOS
    flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    /* A fixed layout takes its orientation from its aspect ratio. Set the
     * hint because SDL forgets the requested size after the first resize. */
    if (!win->resizable && !SDL_GetHint(SDL_HINT_ORIENTATIONS)) {
        SDL_SetHint(SDL_HINT_ORIENTATIONS, width > height ? "LandscapeLeft LandscapeRight" : "Portrait");
    }
#endif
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
        SDL_Rect area;
        if (drawable_area(win, &area)) {
            if ((uint64_t)area.w * area.h > UINT32_MAX / sizeof(uint32_t)) return false;
            width = area.w;
            height = area.h;
        }
    }
    if (!attach_display(win, width, height)) return false;
#ifdef SDL_PLATFORM_IOS
    fit_safe_area(win);
#endif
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
    lv_display_t *display = win->display;
#ifdef SDL_PLATFORM_IOS
    if (!win->resizable) {
        fit_safe_area(win);
        lv_obj_invalidate(lv_display_get_screen_active(display));
        return;
    }
#endif
    SDL_Rect area;
    if (!drawable_area(win, &area)) return;
    int width = area.w, height = area.h;
    if ((uint64_t)width * height > UINT32_MAX / sizeof(uint32_t)) return;

    if (width == lv_display_get_horizontal_resolution(display) &&
        height == lv_display_get_vertical_resolution(display)) {
        update_density(win);
#ifdef SDL_PLATFORM_IOS
        fit_safe_area(win);
#endif
        lv_obj_invalidate(lv_display_get_screen_active(display));
        return;
    }

    /* Prepare the entire new surface before notifying any layout callbacks. */
#ifdef LSAF_RENDERER_SDL3
    lv_draw_buf_t *buffer = create_buffer(win, width, height);
    if (!buffer) {
        SDL_Log("Cannot resize display to %dx%d", width, height);
        return;
    }
    use_buffer(win, buffer);
#else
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
#endif

    lsaf_context_t previous = lsaf_enter_window(win);
    update_density(win);
    lv_display_set_resolution(display, width, height);
#ifdef SDL_PLATFORM_IOS
    fit_safe_area(win);
#endif
    lsaf_leave_window(win, previous);
}

bool lsaf_window_set_resizable(lsaf_window_t *win, bool enabled)
{
    if (!win || win->closing) return false;
#if !defined(__ANDROID__) && !defined(SDL_PLATFORM_IOS)
    if (!SDL_SetWindowResizable(win->window, enabled)) return false;
#endif
#ifdef SDL_PLATFORM_IOS
    win->resizable = enabled;
    lsaf_sdl_display_resize(win);
#else
#ifdef LSAF_RENDERER_SDL3
    SDL_SetRenderTarget(win->renderer, NULL);
#endif
    if (!SDL_SetRenderLogicalPresentation(win->renderer,
            lv_display_get_horizontal_resolution(win->display),
            lv_display_get_vertical_resolution(win->display),
            enabled ? SDL_LOGICAL_PRESENTATION_DISABLED : SDL_LOGICAL_PRESENTATION_LETTERBOX)) return false;
    win->resizable = enabled;
    if (enabled) lsaf_sdl_display_resize(win);
#endif
    return true;
}
