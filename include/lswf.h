#ifndef LSWF_H
#define LSWF_H

#include <lvgl/lvgl.h>

typedef struct lswf_window lswf_window_t;

bool lswf_init(const char *title, int width, int height);
void lswf_run(void);
void lswf_deinit(void);

/* Stops lswf_run(). Safe to call from LVGL callbacks. */
void lswf_quit(void);

/* When true (default), lswf_run() returns once the last window is closed. */
void lswf_set_quit_on_last_window(bool enable);

/* Creates a window and makes it current: its display becomes the LVGL default display. */
lswf_window_t *lswf_window_create(const char *title, int width, int height);

/* Makes the window's display and input group the defaults for new objects. */
void lswf_window_make_current(lswf_window_t *window);

lv_display_t *lswf_window_get_display(lswf_window_t *window);

void lswf_window_set_title(lswf_window_t *window, const char *title);

/* Closes the window after the current event pass. The pointer is invalid after that. */
void lswf_window_destroy(lswf_window_t *window);

#endif
