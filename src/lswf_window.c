#include "sdl_driver.h"

static lswf_window_t *windows;
static lswf_window_t *main_window;

static void free_window(lswf_window_t *win)
{
    if (win == main_window) main_window = NULL;
    lswf_sdl_ime_window_closed(win->window);
    lv_indev_delete(win->keyboard);
    lv_indev_delete(win->mouse);
    lv_group_delete(win->group);
    lv_display_delete(win->display);
    SDL_DestroyTexture(win->texture);
    SDL_DestroyRenderer(win->renderer);
    SDL_DestroyWindow(win->window);
    SDL_free(win->pixels);
    SDL_free(win);
}

lswf_window_t *lswf_window_create(const char *title, int width, int height)
{
    lswf_window_t *win = SDL_calloc(1, sizeof(*win));
    if (!win) return NULL;

    if (!lswf_sdl_display_create(win, title, width, height) || !lswf_sdl_mouse_create(win) ||
        !lswf_sdl_keyboard_create(win)) {
        free_window(win);
        return NULL;
    }

    win->id = SDL_GetWindowID(win->window);
    if (!windows) main_window = win;
    win->next = windows;
    windows = win;
    lswf_window_make_current(win);
    return win;
}

lswf_window_t *lswf_window_get_main(void)
{
    return main_window && !main_window->closing ? main_window : NULL;
}

lswf_window_t *lswf_window_get_current(void)
{
    if (!windows) return NULL;
    lv_display_t *display = lv_display_get_default();
    for (lswf_window_t *win = windows; win; win = win->next) {
        if (win->display == display && !win->closing) return win;
    }
    return NULL;
}

void lswf_window_make_current(lswf_window_t *window)
{
    lv_display_set_default(window->display);
    lv_group_set_default(window->group);
}

lswf_context_t lswf_enter_window(lswf_window_t *win)
{
    lswf_context_t previous = {lv_display_get_default(), lv_group_get_default()};
    /* LVGL uses the global display for hover tests and the group for new widgets. */
    lswf_window_make_current(win);
    return previous;
}

void lswf_leave_window(lswf_window_t *win, lswf_context_t previous)
{
    /* Preserve a different window explicitly selected by an input callback. */
    if (lv_display_get_default() == win->display && lv_group_get_default() == win->group) {
        lv_display_set_default(previous.display);
        lv_group_set_default(previous.group);
    }
}

lv_display_t *lswf_window_get_display(lswf_window_t *window)
{
    return window->display;
}

void lswf_window_set_title(lswf_window_t *window, const char *title)
{
    SDL_SetWindowTitle(window->window, title);
}

void lswf_window_destroy(lswf_window_t *window)
{
    window->closing = true;
}

lswf_window_t *lswf_window_from_id(SDL_WindowID id)
{
    lswf_window_t *win = windows;
    while (win && win->id != id) win = win->next;
    return win && !win->closing ? win : NULL;
}

bool lswf_window_is_empty(void)
{
    return windows == NULL;
}

void lswf_window_reap(void)
{
    lswf_window_t **link = &windows;
    while (*link) {
        lswf_window_t *win = *link;
        if (win->closing) {
            *link = win->next;
            if (lv_display_get_default() == win->display || lv_group_get_default() == win->group) {
                lswf_window_t *next = windows;
                while (next && next->closing) next = next->next;
                if (next) lswf_window_make_current(next);
            }
            free_window(win);
        } else {
            link = &win->next;
        }
    }
}

void lswf_window_destroy_all(void)
{
    while (windows) {
        lswf_window_t *win = windows;
        windows = win->next;
        free_window(win);
    }
}
