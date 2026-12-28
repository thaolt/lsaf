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

static void pointer(lsaf_window_t *win, SDL_EventType type, int x, int y, bool touch)
{
    SDL_Event event = {0};
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.which = touch ? SDL_TOUCH_MOUSEID : 0;
        event.motion.state = SDL_BUTTON_LMASK;
        event.motion.x = x;
        event.motion.y = y;
    } else {
        event.button.which = touch ? SDL_TOUCH_MOUSEID : 0;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.x = x;
        event.button.y = y;
    }
    lsaf_sdl_mouse_process_event(win, &event);
}

static void count_click(lv_event_t *event)
{
    int *count = lv_event_get_user_data(event);
    (*count)++;
}

static void check_swipes(lsaf_window_t *win, bool touch)
{
    lv_obj_t *list = box(lv_screen_active(), 240);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_t *row = box(list, 200);
    lv_obj_set_clickable(row, true);
    lv_obj_set_checkable(row, true);
    int clicks = 0;
    lv_obj_add_event_cb(row, count_click, LV_EVENT_CLICKED, &clicks);
    lv_obj_update_layout(list);

    int limit = lsaf_window_dp(win, touch ? 10 : 4);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 70, touch);
    assert(!clicks);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 60 + limit, 70, touch);
    assert(clicks == 1 && lv_obj_has_state(row, LV_STATE_CHECKED));

    /* No scroll range, even though the list allows vertical scrolling. */
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 60, 35, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 60, 35, touch);
    assert(clicks == 1 && lv_obj_has_state(row, LV_STATE_CHECKED));
    /* A coalesced release and a return to the origin must both cancel. */
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 61 + limit, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 120, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 60, 70, touch);
    assert(clicks == 1 && !lv_obj_has_state(row, LV_STATE_PRESSED));

    lv_obj_set_height(row, 480);
    lv_obj_update_layout(list);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 120, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 120, 70, touch);
    assert(clicks == 1 && lv_obj_get_scroll_y(list) == 0);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 60, 100, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 60, 70, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 60, 40, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 60, 40, touch);
    assert(clicks == 1 && lv_obj_get_scroll_y(list) > 0);
    lv_obj_delete(list);

    lv_obj_t *slider = lv_slider_create(lv_screen_active());
    lv_obj_set_pos(slider, 20, 40);
    lv_obj_set_size(slider, 200, 20);
    lv_obj_update_layout(slider);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, 22, 50, touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, 190, 50, touch);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, 190, 50, touch);
    assert(lv_slider_get_value(slider) > 60 && !lv_slider_is_dragged(slider));
    lv_obj_delete(slider);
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
    check_swipes(win, false);
    check_swipes(win, true);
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
