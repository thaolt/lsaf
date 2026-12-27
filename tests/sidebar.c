#include "../src/sdl_driver.h"
#include <assert.h>
#include <stdio.h>

static void wheel(lsaf_window_t *win, float x, float y, bool flipped)
{
    SDL_Event event = {0};
    event.wheel.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = win->id;
    event.wheel.mouse_x = event.wheel.mouse_y = 20;
    event.wheel.x = x;
    event.wheel.y = y;
    event.wheel.direction = flipped ? SDL_MOUSEWHEEL_FLIPPED : SDL_MOUSEWHEEL_NORMAL;
    lsaf_sdl_mouse_process_event(win, &event);
}

static lv_obj_t *box(lv_obj_t *parent, int size)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, size, size);
    return obj;
}

static void settle(void)
{
    lv_timer_handler();
    SDL_Delay(220);
    lv_timer_handler();
    lv_obj_update_layout(lv_screen_active());
}

static void cancel(lv_event_t *event)
{
    lv_obj_delete(lv_event_get_target_obj(event));
}

int main(void)
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    assert(lsaf_init_resizable("Sidebar checks", 480, 320));
    lsaf_window_t *win = lsaf_window_get_main();
    int width, height;
    assert(SDL_GetRenderOutputSize(win->renderer, &width, &height));
    assert(lv_display_get_horizontal_resolution(win->display) == width);
    assert(lv_display_get_vertical_resolution(win->display) == height);
    assert(lsaf_window_dp(win, 16) == lv_dpx(16));
    assert(lsaf_window_dp(win, 0) == 0);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *outer = box(screen, 160);
    box(outer, 400);
    lv_obj_t *inner = box(outer, 120);
    box(inner, 180);
    lv_obj_update_layout(screen);
    wheel(win, 0, -0.01f, false);
    assert(lv_obj_get_scroll_y(inner) == 0);
    wheel(win, 0, -0.24f, false);
    assert(lv_obj_get_scroll_y(inner) == 12);
    wheel(win, 0.5f, 0, false);
    assert(lv_obj_get_scroll_x(inner) == 24);
    wheel(win, 0.5f, 0, true);
    assert(lv_obj_get_scroll_x(inner) == 0);
    wheel(win, 0, -2, false);
    assert(lv_obj_get_scroll_y(inner) == 60);
    assert(lv_obj_get_scroll_y(outer) == 48);
    lv_obj_delete(outer);

    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(screen, 0, 0);
    lsaf_sidebar_t *left = lsaf_sidebar_create(win, LV_DIR_LEFT);
    lsaf_sidebar_set_width(left, 160);
    lv_obj_t *main = box(screen, 100);
    lv_obj_set_flex_grow(main, 1);
    lsaf_sidebar_t *right = lsaf_sidebar_create(win, LV_DIR_RIGHT);
    lsaf_sidebar_set_mode(right, LSAF_SIDEBAR_FULLSCREEN);
    lsaf_sidebar_set_mode(left, LSAF_SIDEBAR_DRAWER);
    lsaf_sidebar_toggle(left);
    settle();
    assert(lv_obj_get_width(main) == 480);
    assert(lv_obj_get_width(lsaf_sidebar_content(left)) == 160);
    lsaf_sidebar_set_mode(left, LSAF_SIDEBAR_DRAWER);
    assert(lsaf_sidebar_is_open(left));
    lsaf_sidebar_open(right);
    settle();
    assert(!lsaf_sidebar_is_open(left) && win->overlay == right);
    assert(lv_obj_get_width(lsaf_sidebar_content(right)) == 480);
    lv_group_add_obj(win->group, main);
    lv_obj_t *field = lv_textarea_create(lsaf_sidebar_content(right));
    lv_group_focus_obj(field);
    assert(lv_group_get_focused(win->group) == field);
    lsaf_sidebar_set_mode(right, LSAF_SIDEBAR_DOCKED);
    assert(lv_group_get_focused(win->group) == field);
    lsaf_sidebar_set_mode(right, LSAF_SIDEBAR_FULLSCREEN);
    lsaf_sidebar_open(right);
    settle();
    assert(lv_group_get_focused(win->group) == field);
    SDL_Event back;
    SDL_zero(back);
    back.key.type = SDL_EVENT_KEY_DOWN;
    lv_obj_t *dialog = lv_obj_create(lv_layer_top());
    lv_obj_add_event_cb(dialog, cancel, LV_EVENT_CANCEL, NULL);
    lsaf_window_set_cancel_target(win, dialog);
    back.key.key = SDLK_ESCAPE;
    lsaf_sdl_keyboard_process_event(win, &back);
    assert(!win->cancel_target && lsaf_sidebar_is_open(right));
    back.key.key = SDLK_AC_BACK;
    lsaf_sdl_keyboard_process_event(win, &back);
    settle();
    assert(!lsaf_sidebar_is_open(right) && !win->overlay);
    assert(lv_group_get_focused(win->group) == main);
    lsaf_sidebar_open(left);
    lsaf_sidebar_set_mode(left, LSAF_SIDEBAR_DOCKED);
    settle();
    assert(!win->overlay && lsaf_sidebar_is_open(left));
    assert(lv_obj_get_x(main) == 160 && lv_obj_get_width(main) == 320);
    lsaf_sidebar_open(right);
    lsaf_deinit();
    puts("Wheel and sidebar checks passed");
    return 0;
}
