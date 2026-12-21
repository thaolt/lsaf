#ifndef LSAF_SDL_DRIVER_H
#define LSAF_SDL_DRIVER_H

#include "lsaf.h"
#include <SDL3/SDL.h>

typedef struct {
    lv_obj_t *field;
    lv_point_t origin;
    uint32_t first, end;
    lv_dir_t scroll_dir;
    Uint8 clicks;
    bool shift, touch, selecting;
} text_drag_t;

typedef struct {
    lv_obj_t *dot[2];
    lv_point_t caret[2], offset;
    uint32_t anchor;
    bool dragging;
} text_handles_t;

struct lsaf_window {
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
    text_drag_t drag;
    lv_obj_t *menu;
    lv_obj_t *menu_field;
    bool holding_menu, touch_menu;
    text_handles_t handles;
    SDL_Cursor *text_cursor;
    lv_indev_t *keyboard;
    uint32_t key;
    lv_indev_state_t key_state;
    bool closing;
    lsaf_window_t *next;
};

typedef struct lsaf_history lsaf_history_t;
typedef enum { EDIT_SINGLE, EDIT_TYPING, EDIT_BACKSPACE, EDIT_DELETE } edit_kind_t;
void lsaf_history_break_group(lv_obj_t *field);
void lsaf_history_event(lv_event_t *event);
lsaf_history_t *lsaf_history_begin(lv_obj_t *field);
void lsaf_history_end(lsaf_history_t *history, lv_obj_t *field, edit_kind_t kind);
void lsaf_handles_update(lsaf_window_t *win);
bool lsaf_handles_press(lsaf_window_t *win, lv_point_t point);
void lsaf_handles_drag(lsaf_window_t *win, bool released);
void lsaf_menu_open(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch);
void lsaf_menu_close(lsaf_window_t *win);
void lsaf_textedit_context(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch);
void lsaf_textedit_press(lsaf_window_t *win, lv_obj_t *field);
void lsaf_textedit_drag(lsaf_window_t *win);
void lsaf_sdl_mouse_destroy(lsaf_window_t *win);
void lsaf_textedit_enable(lv_obj_t *field);
bool lsaf_textedit_key(lv_obj_t *field, const SDL_KeyboardEvent *key);
bool lsaf_textedit_insert(lv_obj_t *field, const char *text, edit_kind_t kind);
void lsaf_fonts_destroy(void);
bool lsaf_sdl_display_create(lsaf_window_t *win, const char *title, int width, int height);
bool lsaf_sdl_mouse_create(lsaf_window_t *win);
typedef struct {
    lv_display_t *display;
    lv_group_t *group;
} lsaf_context_t;

lsaf_context_t lsaf_enter_window(lsaf_window_t *win);
void lsaf_leave_window(lsaf_window_t *win, lsaf_context_t previous);
void lsaf_sdl_mouse_process_event(lsaf_window_t *win, const SDL_Event *event);
bool lsaf_sdl_keyboard_create(lsaf_window_t *win);
void lsaf_sdl_keyboard_process_event(lsaf_window_t *win, const SDL_Event *event);
void lsaf_sdl_keyboard_sync(void);
void lsaf_sdl_ime_sync(SDL_Window *window, lv_obj_t *textarea);
void lsaf_sdl_ime_process_event(const SDL_Event *event, lv_obj_t *textarea);
bool lsaf_sdl_ime_is_composing(SDL_Window *window);
void lsaf_sdl_ime_cancel(void);
void lsaf_sdl_ime_window_closed(SDL_Window *window);
lsaf_window_t *lsaf_window_from_id(SDL_WindowID id);
bool lsaf_window_is_empty(void);
void lsaf_window_reap(void);
void lsaf_window_destroy_all(void);

#endif
