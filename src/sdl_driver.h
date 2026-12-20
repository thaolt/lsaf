#ifndef LSWF_SDL_DRIVER_H
#define LSWF_SDL_DRIVER_H

#include "lswf.h"
#include <SDL3/SDL.h>

struct lswf_window {
    SDL_Window *window;
    SDL_WindowID id;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    uint32_t *pixels;
    lv_display_t *display;
    lv_group_t *group;
    lv_indev_t *mouse;
    lv_point_t mouse_position;
    lv_indev_state_t mouse_state;
    lv_indev_t *keyboard;
    uint32_t key;
    lv_indev_state_t key_state;
    bool closing;
    lswf_window_t *next;
};

bool lswf_sdl_display_create(lswf_window_t *win, const char *title, int width, int height);
bool lswf_sdl_mouse_create(lswf_window_t *win);
typedef struct {
    lv_display_t *display;
    lv_group_t *group;
} lswf_context_t;

lswf_context_t lswf_enter_window(lswf_window_t *win);
void lswf_leave_window(lswf_window_t *win, lswf_context_t previous);
void lswf_sdl_mouse_process_event(lswf_window_t *win, const SDL_Event *event);
bool lswf_sdl_keyboard_create(lswf_window_t *win);
void lswf_sdl_keyboard_process_event(lswf_window_t *win, const SDL_Event *event);
void lswf_sdl_keyboard_sync(void);
void lswf_sdl_ime_sync(SDL_Window *window, lv_obj_t *textarea);
void lswf_sdl_ime_process_event(const SDL_Event *event, lv_obj_t *textarea);
bool lswf_sdl_ime_is_composing(void);
void lswf_sdl_ime_cancel(void);
void lswf_sdl_ime_window_closed(SDL_Window *window);
lswf_window_t *lswf_window_from_id(SDL_WindowID id);
bool lswf_window_is_empty(void);
void lswf_window_reap(void);
void lswf_window_destroy_all(void);

#endif
