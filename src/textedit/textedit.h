#ifndef LSAF_TEXTEDIT_H
#define LSAF_TEXTEDIT_H

#include "lsaf.h"
#include <SDL3/SDL.h>

/* LVGL selection offsets count characters. SDL clipboard strings use UTF-8
 * bytes. Keep the label as the only owner of the selection. */
typedef struct {
    uint32_t first;
    uint32_t end;
} selection_t;

typedef struct {
    lv_obj_t *field;
    lv_point_t origin;
    uint32_t first, end;
    lv_dir_t scroll_dir;
    Uint8 clicks;
    bool shift, touch, tap_pending, tapped, cursor_click;
} text_drag_t;

typedef struct {
    lv_obj_t *dot[2];
    lv_point_t caret[2], offset;
    uint32_t anchor;
    bool dragging;
} text_handles_t;

typedef struct lsaf_history lsaf_history_t;
typedef enum { EDIT_SINGLE, EDIT_TYPING, EDIT_BACKSPACE, EDIT_DELETE } edit_kind_t;

/* textedit.c */
bool lsaf_textedit_editable(lv_obj_t *field);
void lsaf_textedit_enable(lv_obj_t *field);
bool lsaf_textedit_key(lv_obj_t *field, const SDL_KeyboardEvent *key);
bool lsaf_textedit_insert(lv_obj_t *field, const char *text, edit_kind_t kind);
bool lsaf_textedit_erase(lv_obj_t *field, selection_t range);

/* selection.c */
selection_t lsaf_selection(lv_obj_t *field);
uint32_t lsaf_selection_anchor(selection_t range, uint32_t cursor);
void lsaf_select_to(lv_obj_t *field, uint32_t anchor, uint32_t cursor);
void lsaf_textedit_context(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch);
void lsaf_textedit_press(lsaf_window_t *win, lv_obj_t *field);
void lsaf_textedit_drag(lsaf_window_t *win);
void lsaf_handles_update(lsaf_window_t *win);
bool lsaf_handles_press(lsaf_window_t *win, lv_point_t point);
void lsaf_handles_drag(lsaf_window_t *win, bool released);

/* navigation.c */
selection_t lsaf_visual_line(lv_obj_t *field, uint32_t pos);
bool lsaf_navigate(lv_obj_t *field, const SDL_KeyboardEvent *key, selection_t range);

/* grapheme.c */
selection_t lsaf_grapheme(const char *text, uint32_t pos);
uint32_t lsaf_snap(const char *text, uint32_t pos, bool forward);

/* utf8.c */
const char *lsaf_utf8_advance(const char *s, uint32_t count);
bool lsaf_utf8_is_space(const char *text);
selection_t lsaf_token_at(lv_obj_t *field, uint32_t pos);
uint32_t lsaf_word_edge(lv_obj_t *field, uint32_t pos, bool forward);

/* history.c */
void lsaf_history_break_group(lv_obj_t *field);
void lsaf_history_event(lv_event_t *event);
lsaf_history_t *lsaf_history_begin(lv_obj_t *field);
void lsaf_history_end(lsaf_history_t *history, lv_obj_t *field, edit_kind_t kind);

/* context_menu.c */
void lsaf_menu_open(lsaf_window_t *win, lv_obj_t *field, lv_point_t point, bool touch);
void lsaf_menu_close(lsaf_window_t *win);

#endif
