#include "sdl_driver.h"

struct lsaf_sidebar {
    lsaf_window_t *window;
    lv_obj_t *host;
    lv_obj_t *content;
    lsaf_sidebar_mode_t mode;
    lv_dir_t edge;
    int width;
    int index;
    int progress;
    bool open;
};

static void release_overlay(lsaf_sidebar_t *bar)
{
    if (bar->window->overlay != bar) return;
    bar->window->overlay = NULL;
#ifdef __ANDROID__
    SDL_ResetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON);
#endif
}

static void hide_panel(lsaf_sidebar_t *bar)
{
    lv_obj_set_hidden(bar->host, true);
    /* LVGL only advances focus when the focused widget itself is hidden.
     * A field nested in a sidebar must also stop receiving keyboard input. */
    lv_group_t *group = bar->window->group;
    for (lv_obj_t *obj = lv_group_get_focused(group); obj; obj = lv_obj_get_parent(obj)) {
        if (obj == bar->host) {
            lv_group_focus_next(group);
            break;
        }
    }
}

static void hide_overlay(lsaf_sidebar_t *bar)
{
    hide_panel(bar);
    lv_obj_move_to_index(bar->host, bar->index);
    release_overlay(bar);
}

static void slide(void *data, int32_t value)
{
    lsaf_sidebar_t *bar = data;
    bar->progress = value;
    int offset = bar->edge == LV_DIR_LEFT ? value - 100 : 100 - value;
    lv_obj_set_style_translate_x(bar->content, LV_PCT(offset), 0);
    lv_obj_set_style_bg_opa(bar->host, value * LV_OPA_40 / 100, 0);
    if (!value && !bar->open) hide_overlay(bar);
}

static void animate(lsaf_sidebar_t *bar)
{
    lv_anim_delete(bar, slide);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, bar);
    lv_anim_set_exec_cb(&anim, slide);
    lv_anim_set_values(&anim, bar->progress, bar->open ? 100 : 0);
    lv_anim_set_duration(&anim, 170);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}

static void deleted(lv_event_t *event)
{
    lsaf_sidebar_t *bar = lv_event_get_user_data(event);
    lv_anim_delete(bar, slide);
    release_overlay(bar);
    SDL_free(bar);
}

static void backdrop(lv_event_t *event)
{
    lsaf_sidebar_t *bar = lv_event_get_user_data(event);
    if (lv_event_get_target_obj(event) == bar->host) lsaf_sidebar_close(bar);
}

static void size_panel(lsaf_sidebar_t *bar)
{
    bool docked = bar->mode == LSAF_SIDEBAR_DOCKED;
    bool drawer = bar->mode == LSAF_SIDEBAR_DRAWER;
    lv_obj_set_width(bar->host, docked ? bar->width : LV_PCT(100));
    lv_obj_set_width(bar->content, drawer ? bar->width : LV_PCT(100));
    lv_obj_set_style_max_width(bar->content, LV_PCT(100), 0);
    lv_obj_set_style_shadow_width(bar->content, drawer ? lsaf_window_dp(bar->window, 30) : 0, 0);
}

lsaf_sidebar_t *lsaf_sidebar_create(lsaf_window_t *window, lv_dir_t edge)
{
    if (!window || window->closing || (edge != LV_DIR_LEFT && edge != LV_DIR_RIGHT)) return NULL;
    lsaf_sidebar_t *bar = SDL_calloc(1, sizeof(*bar));
    if (!bar) return NULL;
    bar->window = window;
    bar->edge = edge;
    bar->open = true;
    bar->width = lsaf_window_dp(window, 240);
    bar->host = lv_obj_create(lv_display_get_screen_active(window->display));
    lv_obj_remove_style_all(bar->host);
    lv_obj_set_height(bar->host, LV_PCT(100));
    lv_obj_set_scrollable(bar->host, false);
    lv_obj_set_style_bg_color(bar->host, lv_color_black(), 0);
    lv_obj_add_event_cb(bar->host, deleted, LV_EVENT_DELETE, bar);
    lv_obj_add_event_cb(bar->host, backdrop, LV_EVENT_CLICKED, bar);

    bar->content = lv_obj_create(bar->host);
    lv_obj_remove_style_all(bar->content);
    lv_obj_set_scrollable(bar->content, false);
    lv_obj_set_height(bar->content, LV_PCT(100));
    lv_obj_set_align(bar->content, edge == LV_DIR_LEFT ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT);
    lv_obj_set_style_bg_color(bar->content, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(bar->content, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_opa(bar->content, LV_OPA_30, 0);
    lv_obj_set_style_shadow_color(bar->content, lv_color_black(), 0);
    size_panel(bar);
    return bar;
}

lv_obj_t *lsaf_sidebar_content(lsaf_sidebar_t *bar)
{
    return bar->content;
}

void lsaf_sidebar_set_width(lsaf_sidebar_t *bar, int width)
{
    if (width <= 0) return;
    bar->width = width;
    size_panel(bar);
}

void lsaf_sidebar_set_mode(lsaf_sidebar_t *bar, lsaf_sidebar_mode_t mode)
{
    if (bar->mode == mode || mode < LSAF_SIDEBAR_DOCKED || mode > LSAF_SIDEBAR_FULLSCREEN) return;
    lv_anim_delete(bar, slide);
    if (bar->window->overlay == bar) {
        /* Docking keeps the content visible and must preserve input focus. */
        lv_obj_move_to_index(bar->host, bar->index);
        release_overlay(bar);
    }
    bar->mode = mode;
    bar->open = mode == LSAF_SIDEBAR_DOCKED;
    bar->progress = 0;
    lv_obj_set_hidden(bar->host, !bar->open);
    lv_obj_set_floating(bar->host, !bar->open);
    lv_obj_set_pos(bar->host, 0, 0);
    lv_obj_set_style_translate_x(bar->content, 0, 0);
    lv_obj_set_style_bg_opa(bar->host, LV_OPA_TRANSP, 0);
    size_panel(bar);
}

bool lsaf_sidebar_is_open(const lsaf_sidebar_t *bar)
{
    return bar->open;
}

void lsaf_sidebar_open(lsaf_sidebar_t *bar)
{
    if (bar->open) return;
    bar->open = true;
    if (bar->mode != LSAF_SIDEBAR_DOCKED) {
        lsaf_sidebar_t *old = bar->window->overlay;
        if (old && old != bar) {
            lv_anim_delete(old, slide);
            old->open = false;
            slide(old, 0);
        }
        if (old != bar) {
            bar->index = lv_obj_get_index(bar->host);
            lv_obj_move_to_index(bar->host, -1);
            bar->window->overlay = bar;
#ifdef __ANDROID__
            SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
        }
        animate(bar);
    }
    lv_obj_set_hidden(bar->host, false);
}

void lsaf_sidebar_close(lsaf_sidebar_t *bar)
{
    if (!bar->open) return;
    bar->open = false;
    if (bar->mode == LSAF_SIDEBAR_DOCKED) hide_panel(bar);
    else animate(bar);
}

void lsaf_sidebar_toggle(lsaf_sidebar_t *bar)
{
    if (bar->open) lsaf_sidebar_close(bar);
    else lsaf_sidebar_open(bar);
}
