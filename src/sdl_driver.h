#ifndef LSAF_SDL_DRIVER_H
#define LSAF_SDL_DRIVER_H

#include "textedit/textedit.h"
#include "draw_sdl3/draw_sdl3.h"

struct lsaf_window {
    SDL_Window *window;
    SDL_WindowID id;
    SDL_Renderer *renderer;
    lv_draw_buf_t *draw_buffer;
    lv_draw_unit_t *draw_unit;
    uint64_t presented_frames;
    lv_display_t *display;
    lv_group_t *group;
    lv_indev_t *mouse;
    lsaf_sidebar_t *overlay;
    lv_obj_t *cancel_target;
    lv_obj_t *date_popup;
    float wheel_x, wheel_y;
    lv_point_t mouse_position;
    lv_point_t press_origin;
    int click_tolerance;
    bool click_pending;
    lv_indev_state_t mouse_state;
    text_drag_t drag;
    lv_obj_t *menu;
    lv_obj_t *menu_field;
    bool touch_menu;
    text_handles_t handles;
    SDL_Cursor *text_cursor;
    lv_indev_t *keyboard;
    uint32_t key;
    lv_indev_state_t key_state;
    bool closing;
    bool resizable;
    int dpi;
    lsaf_window_t *next;
};

void lsaf_update_back_button(lsaf_window_t *win);
bool lsaf_sdl_clipboard_has_text(void);
void lsaf_sdl_mouse_destroy(lsaf_window_t *win);
bool lsaf_theme_attach(lv_display_t *display);
void lsaf_fonts_destroy(void);
lv_font_t *lsaf_emoji_create(const unsigned char *data, uint32_t length, int pixels);
void lsaf_emoji_destroy(lv_font_t *font);
lsaf_window_t *lsaf_window_create_internal(const char *title, int width, int height, bool resizable);
void lsaf_sdl_display_resize(lsaf_window_t *win);
void lsaf_sdl_display_reset(lsaf_window_t *win);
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
void lsaf_sdl_ime_tap(lv_obj_t *field);
void lsaf_sdl_ime_sync(SDL_Window *window, lv_obj_t *textarea);
void lsaf_sdl_ime_process_event(const SDL_Event *event, lv_obj_t *textarea);
void lsaf_sdl_ime_key_done(lv_obj_t *field, SDL_Keycode key, uint32_t caret_before);
bool lsaf_sdl_ime_is_composing(SDL_Window *window);
void lsaf_sdl_ime_cancel(void);
void lsaf_sdl_ime_window_closed(SDL_Window *window);
lsaf_window_t *lsaf_window_from_id(SDL_WindowID id);
bool lsaf_window_is_empty(void);
void lsaf_window_reap(void);
void lsaf_window_destroy_all(void);

#ifdef __EMSCRIPTEN__
void lsaf_web_canvas_size(int width, int height, int resizable);
void lsaf_web_text_input(SDL_Window *window, bool password);
void lsaf_web_text_area(const SDL_Rect *area);
void lsaf_web_copy(const char *text);
size_t lsaf_web_text_count(void);
void lsaf_web_poll(size_t queued_texts);
void lsaf_web_stopped(void);
#endif

#endif
