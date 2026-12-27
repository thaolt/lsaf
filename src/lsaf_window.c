#include "sdl_driver.h"

static lsaf_window_t *windows;
static lsaf_window_t *main_window;

void lsaf_image_invalidate(const lv_image_dsc_t *image)
{
    /* LVGL broadcasts the drop to all draw units, including other windows. */
    if (image && lv_is_initialized()) lv_image_cache_drop(image);
}

void lsaf_font_invalidate(const lv_font_t *font)
{
#ifdef LSAF_RENDERER_SDL3
    if (!font) return;
    for (lsaf_window_t *win = windows; win; win = win->next)
        lv_draw_sdl3_drop_font(win->draw_unit, font);
#else
    (void)font;
#endif
}

void lsaf_renderer_clear_caches(lsaf_window_t *window)
{
#ifdef LSAF_RENDERER_SDL3
    if (window && !window->closing) lv_draw_sdl3_drop_caches(window->draw_unit);
#else
    (void)window;
#endif
}

static void free_window(lsaf_window_t *win)
{
    if (win == main_window) main_window = NULL;
    lsaf_sdl_ime_window_closed(win->window);
    lv_indev_delete(win->keyboard);
    lsaf_sdl_mouse_destroy(win);
    lv_group_delete(win->group);
#ifdef LSAF_RENDERER_SDL3
    if (SDL_GetHintBoolean("LSAF_RENDER_STATS", false) && win->presented_frames) {
        SDL_Log("LSAF SDL3 window %u", (unsigned)win->id);
        lv_draw_sdl3_print_stats(win->display, win->presented_frames);
    }
#endif
    lv_display_delete(win->display);
    if (win->draw_buffer) lv_draw_buf_destroy(win->draw_buffer);
    SDL_DestroyTexture(win->texture);
#ifdef LSAF_RENDERER_SDL3
    lv_draw_sdl3_destroy(win->draw_unit);
#endif
    SDL_DestroyRenderer(win->renderer);
    SDL_DestroyWindow(win->window);
    SDL_free(win->pixels);
    SDL_free(win);
}

lsaf_window_t *lsaf_window_create(const char *title, int width, int height)
{
    return lsaf_window_create_internal(title, width, height, false);
}

lsaf_window_t *lsaf_window_create_internal(const char *title, int width, int height, bool resizable)
{
#if defined(__EMSCRIPTEN__) || defined(SDL_PLATFORM_IOS)
    /* The browser has a single canvas and iOS windows fill the screen. */
    if (windows) {
        SDL_Log("LSAF supports one window on this platform");
        return NULL;
    }
#endif
    lsaf_window_t *win = SDL_calloc(1, sizeof(*win));
    if (!win) return NULL;

    win->resizable = resizable;
    if (!lsaf_sdl_display_create(win, title, width, height) || !lsaf_sdl_mouse_create(win) ||
        !lsaf_sdl_keyboard_create(win) || !lsaf_theme_attach(win->display)) {
        free_window(win);
        return NULL;
    }

    win->id = SDL_GetWindowID(win->window);
    if (!windows) main_window = win;
    win->next = windows;
    windows = win;
    lsaf_window_make_current(win);
    if (resizable) lsaf_sdl_display_resize(win);
    return win;
}

lsaf_window_t *lsaf_window_get_main(void)
{
    return main_window && !main_window->closing ? main_window : NULL;
}

lsaf_window_t *lsaf_window_get_current(void)
{
    if (!windows) return NULL;
    lv_display_t *display = lv_display_get_default();
    for (lsaf_window_t *win = windows; win; win = win->next) {
        if (win->display == display && !win->closing) return win;
    }
    return NULL;
}

void lsaf_window_make_current(lsaf_window_t *window)
{
    lv_display_set_default(window->display);
    lv_group_set_default(window->group);
}

lsaf_context_t lsaf_enter_window(lsaf_window_t *win)
{
    lsaf_context_t previous = {lv_display_get_default(), lv_group_get_default()};
    /* LVGL uses the global display for hover tests and the group for new widgets. */
    lsaf_window_make_current(win);
    return previous;
}

void lsaf_leave_window(lsaf_window_t *win, lsaf_context_t previous)
{
    /* Preserve a different window explicitly selected by an input callback. */
    if (lv_display_get_default() == win->display && lv_group_get_default() == win->group) {
        lv_display_set_default(previous.display);
        lv_group_set_default(previous.group);
    }
}

lv_display_t *lsaf_window_get_display(lsaf_window_t *window)
{
    return window->display;
}

int lsaf_window_dp(lsaf_window_t *window, int units)
{
    if (!window->dpi) return units;
    return (int)SDL_lroundf(units * (window->dpi / 160.0f));
}

void lsaf_window_set_title(lsaf_window_t *window, const char *title)
{
    SDL_SetWindowTitle(window->window, title);
}

void lsaf_update_back_button(lsaf_window_t *win)
{
#ifdef __ANDROID__
    if (win->overlay || win->cancel_target || win->date_popup) SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    else SDL_ResetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON);
#else
    (void)win;
#endif
}

static void cancel_target_deleted(lv_event_t *event)
{
    lsaf_window_t *win = lv_event_get_user_data(event);
    win->cancel_target = NULL;
    lsaf_update_back_button(win);
}

void lsaf_window_set_cancel_target(lsaf_window_t *win, lv_obj_t *target)
{
    if (!win || win->closing || win->cancel_target == target) return;
    if (target && lv_obj_get_display(target) != win->display) return;
    if (win->cancel_target)
        lv_obj_remove_event_cb_with_user_data(win->cancel_target, cancel_target_deleted, win);
    win->cancel_target = target;
    if (target) lv_obj_add_event_cb(target, cancel_target_deleted, LV_EVENT_DELETE, win);
    lsaf_update_back_button(win);
}

void lsaf_window_destroy(lsaf_window_t *window)
{
    window->closing = true;
}

lsaf_window_t *lsaf_window_from_id(SDL_WindowID id)
{
    lsaf_window_t *win = windows;
    while (win && win->id != id) win = win->next;
    return win && !win->closing ? win : NULL;
}

bool lsaf_window_is_empty(void)
{
    return windows == NULL;
}

void lsaf_window_reap(void)
{
    lsaf_window_t **link = &windows;
    while (*link) {
        lsaf_window_t *win = *link;
        if (win->closing) {
            *link = win->next;
            if (lv_display_get_default() == win->display || lv_group_get_default() == win->group) {
                lsaf_window_t *next = windows;
                while (next && next->closing) next = next->next;
                if (next) lsaf_window_make_current(next);
            }
            free_window(win);
        } else {
            link = &win->next;
        }
    }
}

void lsaf_window_destroy_all(void)
{
    while (windows) {
        lsaf_window_t *win = windows;
        windows = win->next;
        free_window(win);
    }
}
