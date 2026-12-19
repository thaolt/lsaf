#ifndef LSWF_SDL_DRIVER_H
#define LSWF_SDL_DRIVER_H

#include <lvgl/lvgl.h>
#include <SDL3/SDL.h>

lv_display_t *lswf_sdl_display_create(const char *title, int width, int height);
SDL_Window *lswf_sdl_display_get_window(void);
void lswf_sdl_display_destroy(void);
lv_indev_t *lswf_sdl_mouse_create(lv_display_t *display);
void lswf_sdl_mouse_process_event(const SDL_Event *event);
lv_indev_t *lswf_sdl_keyboard_create(lv_display_t *display);
void lswf_sdl_keyboard_process_event(const SDL_Event *event);
void lswf_sdl_keyboard_sync(void);
void lswf_sdl_keyboard_destroy(void);
void lswf_sdl_ime_sync(lv_obj_t *textarea);
void lswf_sdl_ime_process_event(const SDL_Event *event, lv_obj_t *textarea);
bool lswf_sdl_ime_is_composing(void);
void lswf_sdl_ime_cancel(void);
void lswf_sdl_ime_destroy(void);

#endif
