#ifndef LSAF_H
#define LSAF_H

#include <lvgl/lvgl.h>
#include "lsaf_icons.h"

#include <SDL3/SDL_platform_defines.h>

#ifdef SDL_PLATFORM_IOS
/* LSAF provides the UIKit entry point, so only rename main to SDL_main. */
#ifndef SDL_MAIN_NOIMPL
#define SDL_MAIN_NOIMPL
#endif
#endif

#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
/* SDL's platform entry point calls the application's main function as SDL_main. */
#include <SDL3/SDL_main.h>
#endif

typedef struct lsaf_window lsaf_window_t;

bool lsaf_init(const char *title, int width, int height);
/* Native-pixel rendering. Android and iOS follow user orientation from launch.
 * Use lv_dpx(n) for positive sizes on the current display, including font
 * sizes. Percentages and LV_SIZE_CONTENT already adapt to the display. */
bool lsaf_init_resizable(const char *title, int width, int height);
void lsaf_run(void);
void lsaf_deinit(void);

#ifdef __EMSCRIPTEN__
/* Call after a commit or file write on the main thread. Yields to the
 * browser until IndexedDB completes. False means changes remain unsaved. */
bool lsaf_web_sync_storage(void);
#endif

typedef enum {
    LSAF_FONT_SANS,
    LSAF_FONT_MONO,
    LSAF_FONT_ICONS
} lsaf_font_family_t;

/* On the UI thread between lsaf_init and lsaf_deinit. Fonts are cached by
 * family and pixel size (1..256). Borrow the result, never free or resize it.
 * Returns NULL on failure. Sans and Mono fall back to LVGL symbols
 * and Phosphor Regular. Use ICONS for standalone LSAF_ICON_* glyphs. */
const lv_font_t *lsaf_font(lsaf_font_family_t family, int pixels);
const lv_font_t *lsaf_get_default_font(void);

/* Updates the shared LVGL default theme, including existing windows.
 * Pass NULL to restore Noto Sans. Caller-supplied fonts must remain valid
 * while in use. Explicit widget styles take precedence. */
bool lsaf_set_default_font(const lv_font_t *font);

/* Opt a stable lv_image_dsc_t into renderer caching via header.flags.
 * Unmarked images can change between draws. LSAF reserves this LVGL user bit. */
#define LSAF_IMAGE_CACHEABLE LV_IMAGE_FLAGS_USER8

/* UI thread, between initialization and shutdown, outside drawing callbacks.
 * Invalidate before changing, reusing or freeing a cached resource. Image
 * invalidation also drops LVGL's decoded image and header. Font invalidation
 * clears renderer glyphs for the supplied face, including its use as a fallback.
 * Neither call frees the source or schedules a widget redraw. */
void lsaf_image_invalidate(const lv_image_dsc_t *image);
void lsaf_font_invalidate(const lv_font_t *font);
/* Release one window's renderer caches. Does not clear LVGL's global caches. */
void lsaf_renderer_clear_caches(lsaf_window_t *window);

/* Calendar field for the current window. Labels are optional, borrowed for the
 * field lifetime. Weekdays start with Sunday regardless of LVGL week layout.
 * The field starts at today. A zero date displays the optional empty label.
 * Listen for LV_EVENT_VALUE_CHANGED on user selection. Setting is silent. */
typedef struct {
    const char *today, *cancel, *month, *empty;
    const char *weekdays[7];
} lsaf_date_labels_t;

lv_obj_t *lsaf_date_picker_create(lv_obj_t *parent, const lsaf_date_labels_t *labels);
bool lsaf_date_picker_set(lv_obj_t *field, lv_calendar_date_t date);
lv_calendar_date_t lsaf_date_picker_get(lv_obj_t *field);

/* Commands for enabled LVGL textareas on the UI thread. Clipboard commands
 * return false when unavailable or rejected. Passwords cannot be copied or cut. */
void lsaf_textedit_select_all(lv_obj_t *field);
bool lsaf_textedit_copy(lv_obj_t *field);
bool lsaf_textedit_cut(lv_obj_t *field);
bool lsaf_textedit_paste(lv_obj_t *field);

/* Per-field edit history. Passwords and disabled fields are excluded.
 * Direct application changes to the textarea reset the history. */
bool lsaf_textedit_can_undo(lv_obj_t *field);
bool lsaf_textedit_can_redo(lv_obj_t *field);
bool lsaf_textedit_undo(lv_obj_t *field);
bool lsaf_textedit_redo(lv_obj_t *field);

/* Stops lsaf_run(). Safe to call from LVGL callbacks. */
void lsaf_quit(void);

/* When true (default), lsaf_run() returns once the last window is closed. */
void lsaf_set_quit_on_last_window(bool enable);

/* Creates a window and makes it current: its display becomes the LVGL default display. */
lsaf_window_t *lsaf_window_create(const char *title, int width, int height);

/* First window opened from an empty list, or NULL once it starts closing. */
lsaf_window_t *lsaf_window_get_main(void);

/* Window owning the LVGL default display, or NULL if none is active. */
lsaf_window_t *lsaf_window_get_current(void);

/* Makes the window's display and input group the defaults for new objects. */
void lsaf_window_make_current(lsaf_window_t *window);

lv_display_t *lsaf_window_get_display(lsaf_window_t *window);

/* Convert a logical length to native pixels for a specific window.
 * Legacy fixed-size windows retain their original pixel units. */
int lsaf_window_dp(lsaf_window_t *window, int units);

/* Opt in to following the render output size. Disabling freezes the layout. */
bool lsaf_window_set_resizable(lsaf_window_t *window, bool enabled);

void lsaf_window_set_title(lsaf_window_t *window, const char *title);

/* Creates a column in the active screen of a horizontally laid out window.
 * The screen owns the handle and its content. Populate the content with
 * ordinary LVGL children. Only one overlay is shown per window.
 * Changing to docked shows the column. Changing to an overlay hides it.
 * Reapplying the same mode preserves the open state. */
typedef struct lsaf_sidebar lsaf_sidebar_t;
typedef enum {
    LSAF_SIDEBAR_DOCKED,
    LSAF_SIDEBAR_DRAWER,
    LSAF_SIDEBAR_FULLSCREEN
} lsaf_sidebar_mode_t;

lsaf_sidebar_t *lsaf_sidebar_create(lsaf_window_t *window, lv_dir_t edge);
lv_obj_t *lsaf_sidebar_content(lsaf_sidebar_t *sidebar);
void lsaf_sidebar_set_width(lsaf_sidebar_t *sidebar, int width);
void lsaf_sidebar_set_mode(lsaf_sidebar_t *sidebar, lsaf_sidebar_mode_t mode);
bool lsaf_sidebar_is_open(const lsaf_sidebar_t *sidebar);
void lsaf_sidebar_open(lsaf_sidebar_t *sidebar);
void lsaf_sidebar_close(lsaf_sidebar_t *sidebar);
void lsaf_sidebar_toggle(lsaf_sidebar_t *sidebar);

/* Route Escape / Android Back to LV_EVENT_CANCEL on a dialog before closing
 * an underlying sidebar. Pass NULL on dismissal. Deleting the target clears it. */
void lsaf_window_set_cancel_target(lsaf_window_t *window, lv_obj_t *target);

/* Closes the window after the current event pass. The pointer is invalid after that. */
void lsaf_window_destroy(lsaf_window_t *window);

#endif
