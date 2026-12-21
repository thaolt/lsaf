/* Run with the offscreen SDL driver so the tests own an isolated clipboard. */
#include "../src/sdl_driver.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef SDL_PLATFORM_MACOS
#define SHORTCUT SDL_KMOD_GUI
#else
#define SHORTCUT SDL_KMOD_CTRL
#endif

static void key(lsaf_window_t *win, SDL_Keycode code, SDL_Keymod mods)
{
    SDL_Event event;
    SDL_zero(event);
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(win->window);
    event.key.key = code;
    event.key.mod = mods;
    lsaf_sdl_keyboard_process_event(win, &event);
}

static void input(lsaf_window_t *win, bool editing, const char *s)
{
    SDL_Event event;
    SDL_zero(event);
    if (editing) {
        event.edit.type = SDL_EVENT_TEXT_EDITING;
        event.edit.windowID = SDL_GetWindowID(win->window);
        event.edit.text = s;
    } else {
        event.text.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = SDL_GetWindowID(win->window);
        event.text.text = s;
    }
    lsaf_sdl_keyboard_process_event(win, &event);
}

static void clipboard(const char *expected)
{
    char *actual = SDL_GetClipboardText();
    if (!actual || strcmp(actual, expected))
        fprintf(stderr, "Clipboard mismatch: expected [%s], got [%s]\n", expected, actual ? actual : SDL_GetError());
    assert(actual && !strcmp(actual, expected));
    SDL_free(actual);
}

static void pointer_clicks(lsaf_window_t *win, SDL_EventType type, lv_point_t point, Uint8 clicks)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.x = point.x;
        event.motion.y = point.y;
        event.motion.state = SDL_BUTTON_LMASK;
    } else {
        event.button.clicks = clicks;
        event.button.x = point.x;
        event.button.y = point.y;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    }
    lsaf_sdl_mouse_process_event(win, &event);
}

static void pointer(lsaf_window_t *win, SDL_EventType type, lv_point_t point)
{
    pointer_clicks(win, type, point, 1);
}

static lv_point_t letter(lv_obj_t *field, uint32_t index)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_point_t pos;
    lv_area_t coords;
    lv_obj_get_coords(label, &coords);
    lv_label_get_letter_pos(label, index, &pos);
    pos.x += coords.x1 + 1;
    pos.y += coords.y1 + 6;
    return pos;
}

static void drag(lsaf_window_t *win, lv_obj_t *field, uint32_t from, uint32_t to)
{
    lv_obj_update_layout(field);
    lv_point_t start = letter(field, from);
    lv_point_t end = letter(field, to);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    pointer(win, SDL_EVENT_MOUSE_MOTION, end);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, end);
}

static void gestures(lsaf_window_t *win, lv_obj_t *field)
{
    lv_textarea_set_text(field, "Đá chào thế giới\nabc");
    lv_obj_update_layout(field);
    lv_point_t start = letter(field, 4);
    lv_point_t end = letter(field, 9);
    pointer_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, start, 2);
    assert(lsaf_textedit_copy(field));
    clipboard("chào");
    pointer(win, SDL_EVENT_MOUSE_MOTION, end);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, end);
    assert(lsaf_textedit_copy(field));
    clipboard("chào thế");
    pointer_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, start, 3);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, start);
    assert(lsaf_textedit_copy(field));
    clipboard("Đá chào thế giới");
    drag(win, field, 3, 3);
    SDL_SetModState(SDL_KMOD_SHIFT);
    drag(win, field, 7, 7);
    SDL_SetModState(SDL_KMOD_NONE);
    assert(lsaf_textedit_copy(field));
    clipboard("chào");
    assert(lv_textarea_get_cursor_click_pos(field));

    lv_textarea_set_text(field, "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight");
    lv_textarea_set_cursor_pos(field, 0);
    lv_obj_update_layout(field);
    lv_obj_scroll_to_y(field, 0, LV_ANIM_OFF);
    start = letter(field, 0);
    end = (lv_point_t){start.x, 120};
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    pointer(win, SDL_EVENT_MOUSE_MOTION, end);
    int32_t before = lv_obj_get_scroll_y(field);
    for (int i = 0; i < 6; i++) {
        lv_timer_ready(lv_indev_get_read_timer(win->mouse));
        lv_timer_handler();
    }
    assert(lv_obj_get_scroll_y(field) > before);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, end);
    assert(lv_textarea_text_is_selected(field));

    lv_obj_t *temporary = lv_textarea_create(lv_screen_active());
    lv_textarea_set_text(temporary, "temporary");
    lv_obj_update_layout(temporary);
    start = letter(temporary, 1);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    assert(win->drag.field == temporary);
    lv_obj_delete(temporary);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, start);
    assert(!win->drag.field);
    lv_group_focus_obj(field);
}

static void navigation(lsaf_window_t *win, lv_obj_t *field)
{
#ifdef SDL_PLATFORM_MACOS
    const SDL_Keymod word = SDL_KMOD_ALT;
#else
    const SDL_Keymod word = SDL_KMOD_CTRL;
#endif
    lv_textarea_set_text(field, "Đá chào thế giới");
    lv_textarea_set_cursor_pos(field, 7);
    key(win, SDLK_LEFT, word | SDL_KMOD_SHIFT);
    assert(lsaf_textedit_copy(field));
    clipboard("chào");
    key(win, SDLK_RIGHT, SDL_KMOD_SHIFT);
    assert(lsaf_textedit_copy(field));
    clipboard("hào");
    key(win, SDLK_RIGHT, 0);
    assert(!lv_textarea_text_is_selected(field) && lv_textarea_get_cursor_pos(field) == 7);
    key(win, SDLK_BACKSPACE, word);
    assert(!strcmp(lv_textarea_get_text(field), "Đá  thế giới"));
    key(win, SDLK_DELETE, word);
#ifdef SDL_PLATFORM_MACOS
    assert(!strcmp(lv_textarea_get_text(field), "Đá  giới"));
#else
    assert(!strcmp(lv_textarea_get_text(field), "Đá thế giới"));
#endif
    lv_textarea_set_text(field, "aaaaaa\nb\naaaaaa");
    lv_obj_update_layout(field);
    lv_textarea_set_cursor_pos(field, 4);
    key(win, SDLK_DOWN, SDL_KMOD_SHIFT);
    assert(lv_textarea_get_cursor_pos(field) == 8);
    key(win, SDLK_DOWN, SDL_KMOD_SHIFT);
    assert(lv_textarea_get_cursor_pos(field) == 13);
    assert(lsaf_textedit_copy(field));
    clipboard("aa\nb\naaaa");
    key(win, SDLK_HOME, 0);
    assert(lv_textarea_get_cursor_pos(field) == 9);
    key(win, SDLK_END, SDL_KMOD_SHIFT);
    assert(lsaf_textedit_copy(field));
    clipboard("aaaaaa");
    key(win, SDLK_HOME, SHORTCUT);
    assert(lv_textarea_get_cursor_pos(field) == 0);
    key(win, SDLK_END, SHORTCUT | SDL_KMOD_SHIFT);
    assert(lsaf_textedit_copy(field));
    clipboard(lv_textarea_get_text(field));
    key(win, SDLK_UP, 0);
    key(win, SDLK_HOME, 0);
    assert(lv_textarea_get_cursor_pos(field) == 7);
}

static void context_click(lsaf_window_t *win, lv_obj_t *field, uint32_t index)
{
    lv_obj_update_layout(field);
    lv_point_t point = letter(field, index);
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.down = true;
    event.button.button = SDL_BUTTON_RIGHT;
    event.button.x = point.x;
    event.button.y = point.y;
    lsaf_sdl_mouse_process_event(win, &event);
    assert(win->menu && win->menu_field == field);
    assert(lv_group_get_focused(win->group) == field);
}

static void choose(lsaf_window_t *win, int index)
{
    lv_area_t area;
    lv_obj_get_coords(lv_obj_get_child(win->menu, index), &area);
    lv_point_t center = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, center);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, center);
    assert(!win->menu);
}

static void drag_handle(lsaf_window_t *win, int side, uint32_t target)
{
    assert(win->handles.dot[side]);
    lv_obj_update_layout(win->menu);
    lv_area_t area;
    lv_obj_get_coords(win->handles.dot[side], &area);
    SDL_Event touch;
    SDL_zero(touch);
    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    touch.button.which = SDL_TOUCH_MOUSEID;
    touch.button.button = SDL_BUTTON_LEFT;
    touch.button.x = (area.x1 + area.x2) / 2;
    touch.button.y = (area.y1 + area.y2) / 2;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(win->handles.dragging && lv_obj_is_hidden(win->menu));
    lv_point_t end = letter(win->menu_field, target);
    touch.button.x = end.x - win->handles.offset.x;
    touch.button.y = end.y - win->handles.offset.y;
    SDL_Event move;
    SDL_zero(move);
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.which = SDL_TOUCH_MOUSEID;
    move.motion.state = SDL_BUTTON_LMASK;
    move.motion.x = touch.button.x;
    move.motion.y = touch.button.y;
    lsaf_sdl_mouse_process_event(win, &move);
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(!win->handles.dragging && win->menu && !lv_obj_is_hidden(win->menu));
    lv_obj_update_layout(win->menu);
}

static void finger(lsaf_window_t *win, SDL_EventType type, lv_point_t point)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.which = SDL_TOUCH_MOUSEID;
        event.motion.state = SDL_BUTTON_LMASK;
        event.motion.x = point.x;
        event.motion.y = point.y;
    } else {
        event.button.which = SDL_TOUCH_MOUSEID;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.x = point.x;
        event.button.y = point.y;
    }
    lsaf_sdl_mouse_process_event(win, &event);
    lsaf_sdl_keyboard_process_event(win, &event);
}

static void count_focus(lv_event_t *event)
{
    int *count = lv_event_get_user_data(event);
    (*count)++;
}

static void pointer_focus(lsaf_window_t *win, lv_obj_t *first)
{
    lv_obj_t *second = lv_textarea_create(lv_screen_active());
    lv_obj_set_pos(second, 0, 120);
    lv_obj_set_size(second, 380, 70);
    lv_textarea_set_text(second, "second field");
    lv_obj_update_layout(second);
    lv_point_t here = letter(second, 2);
    lv_point_t across = letter(second, 9);
    lv_point_t outside = {here.x, 105};
    int focuses = 0;
    lv_obj_add_event_cb(second, count_focus, LV_EVENT_FOCUSED, &focuses);
    /* A held button may cross the field, or even enter the window with
     * no local button-down. Neither is a click on the field. */
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, outside);
    pointer(win, SDL_EVENT_MOUSE_MOTION, here);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    assert(!focuses && lv_group_get_focused(win->group) == first);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    pointer(win, SDL_EVENT_MOUSE_MOTION, here);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(!focuses && lv_group_get_focused(win->group) == first);

    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, here);
    pointer(win, SDL_EVENT_MOUSE_MOTION, across);
    pointer(win, SDL_EVENT_MOUSE_MOTION, here);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(!focuses && lv_group_get_focused(win->group) == first);
    assert(lv_textarea_get_cursor_pos(second) == 12);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, here);
    assert(!focuses);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(focuses == 1 && lv_group_get_focused(win->group) == second);
    assert(lv_textarea_get_cursor_pos(second) == 2);
    drag(win, second, 2, 9);
    assert(lv_textarea_text_is_selected(second));
    lv_group_focus_obj(first);
    lv_textarea_set_cursor_pos(second, 12);
    focuses = 0;

    finger(win, SDL_EVENT_MOUSE_BUTTON_DOWN, here);
    assert(lv_group_get_focused(win->group) == first);
    finger(win, SDL_EVENT_MOUSE_MOTION, across);
    finger(win, SDL_EVENT_MOUSE_BUTTON_UP, across);
    assert(!focuses && lv_group_get_focused(win->group) == first);
    assert(lv_textarea_get_cursor_pos(second) == 12);

    finger(win, SDL_EVENT_MOUSE_BUTTON_DOWN, outside);
    finger(win, SDL_EVENT_MOUSE_MOTION, here);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    finger(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(!focuses && lv_group_get_focused(win->group) == first);

    finger(win, SDL_EVENT_MOUSE_BUTTON_DOWN, here);
    assert(!focuses);
    finger(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(focuses == 1 && lv_group_get_focused(win->group) == second);
    assert(lv_textarea_get_cursor_pos(second) == 2);
    lv_group_focus_obj(first);
    finger(win, SDL_EVENT_MOUSE_BUTTON_DOWN, here);
    SDL_Delay(550);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    finger(win, SDL_EVENT_MOUSE_BUTTON_UP, here);
    assert(win->touch_menu && lv_group_get_focused(win->group) == second);
    assert(lsaf_textedit_copy(second));
    clipboard("second");
    lsaf_menu_close(win);
    lv_group_focus_obj(first);
    lv_obj_delete(second);
}

static void context_menu(lsaf_window_t *win, lv_obj_t *field)
{
    lv_textarea_set_text(field, "Đá chào thế giới");
    lv_obj_update_layout(field);
    lv_obj_scroll_to_y(field, 0, LV_ANIM_OFF);
    assert(SDL_SetClipboardText(""));
    context_click(win, field, 3);
    assert(lv_textarea_get_cursor_pos(field) == 3);
    for (int i = 0; i < 3; i++)
        assert(lv_obj_has_state(lv_obj_get_child(win->menu, i), LV_STATE_DISABLED));
    choose(win, 3);
    assert(lv_textarea_text_is_selected(field));
    context_click(win, field, 1);
    key(win, SDLK_ESCAPE, 0);
    assert(!win->menu && lv_textarea_text_is_selected(field));
    drag(win, field, 3, 7);
    context_click(win, field, 1);
    choose(win, 1);
    clipboard("chào");
    context_click(win, field, 4);
    choose(win, 0);
    assert(!strcmp(lv_textarea_get_text(field), "Đá  thế giới"));
    context_click(win, field, 3);
    choose(win, 2);
    assert(!strcmp(lv_textarea_get_text(field), "Đá chào thế giới"));

    assert(SDL_SetClipboardText(""));
    lv_point_t point = letter(field, 4);
    SDL_Event touch;
    SDL_zero(touch);
    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    touch.button.which = SDL_TOUCH_MOUSEID;
    touch.button.button = SDL_BUTTON_LEFT;
    touch.button.x = point.x;
    touch.button.y = point.y;
    lsaf_sdl_mouse_process_event(win, &touch);
    SDL_Delay(550);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    assert(win->touch_menu && win->menu);
    assert(lv_obj_is_hidden(lv_obj_get_child(win->menu, 2)));
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(win->menu && !win->drag.field);
    drag_handle(win, 1, 11);
    assert(lsaf_textedit_copy(field));
    clipboard("chào thế");
    drag_handle(win, 0, 0);
    assert(lsaf_textedit_copy(field));
    clipboard("Đá chào thế");
    drag_handle(win, 0, 16);
    assert(lsaf_textedit_copy(field));
    clipboard(" giới");
    drag_handle(win, 1, 3);
    drag_handle(win, 1, 7);
    assert(SDL_SetClipboardText("before"));
    choose(win, 1);
    clipboard("chào");
    assert(!win->handles.dot[0] && !win->handles.dot[1]);
    lv_textarea_clear_selection(field);

    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    touch.button.x = letter(field, 3).x;
    lsaf_sdl_mouse_process_event(win, &touch);
    pointer(win, SDL_EVENT_MOUSE_MOTION, letter(field, 7));
    assert(!lv_textarea_text_is_selected(field));
    pointer(win, SDL_EVENT_MOUSE_MOTION, letter(field, 3));
    SDL_Delay(550);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(!win->menu && !lv_textarea_text_is_selected(field));

    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    lsaf_sdl_mouse_process_event(win, &touch);
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(lv_textarea_get_cursor_pos(field) == 3 && !win->menu);

    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    lsaf_sdl_mouse_process_event(win, &touch);
    SDL_Delay(550);
    lv_timer_ready(lv_indev_get_read_timer(win->mouse));
    lv_timer_handler();
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(win->touch_menu && win->handles.dot[0] && win->handles.dot[1]);
    lv_area_t area;
    lv_obj_get_coords(lv_obj_get_child(win->menu, 3), &area);
    lv_point_t all = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    pointer(win, SDL_EVENT_MOUSE_BUTTON_DOWN, all);
    pointer(win, SDL_EVENT_MOUSE_BUTTON_UP, all);
    assert(win->touch_menu && win->handles.dot[0] && win->handles.dot[1]);
    assert(lsaf_textedit_copy(field));
    clipboard("Đá chào thế giới");
    key(win, SDLK_RIGHT, 0);
    assert(!win->menu && !win->handles.dot[0] && !win->handles.dot[1]);

    lv_obj_t *secret = lv_textarea_create(lv_screen_active());
    lv_textarea_set_password_mode(secret, true);
    lv_textarea_set_text(secret, "secret");
    lv_group_focus_obj(secret);
    lsaf_textedit_select_all(secret);
    context_click(win, secret, 1);
    for (int i = 0; i < 2; i++)
        assert(lv_obj_has_state(lv_obj_get_child(win->menu, i), LV_STATE_DISABLED));
    lv_obj_delete(secret);
    assert(!win->menu && !win->menu_field);
    lv_group_focus_obj(field);
    context_click(win, field, 1);
    drag(win, field, 0, 0);
    assert(!win->menu);

    lv_textarea_set_text(field, "one\ntwo\nthree\nfour\nfive\nsix\nseven");
    lv_textarea_set_cursor_pos(field, 0);
    lv_obj_update_layout(field);
    lv_obj_scroll_to_y(field, 0, LV_ANIM_OFF);
    point = letter(field, 9);
    touch.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    touch.button.down = true;
    touch.button.x = point.x;
    touch.button.y = point.y;
    lsaf_sdl_mouse_process_event(win, &touch);
    for (int i = 0; i < 5; i++) {
        point.y -= 8;
        pointer(win, SDL_EVENT_MOUSE_MOTION, point);
        assert(!lv_textarea_text_is_selected(field));
    }
    touch.type = SDL_EVENT_MOUSE_BUTTON_UP;
    touch.button.down = false;
    touch.button.y = point.y;
    lsaf_sdl_mouse_process_event(win, &touch);
    assert(!win->menu && !lv_textarea_text_is_selected(field));
    assert(lv_textarea_get_cursor_pos(field) == 0);
    assert(lv_obj_get_scroll_y(field) > 0);
    lv_obj_stop_scroll_anim(field);
    lv_obj_scroll_to_y(field, 0, LV_ANIM_OFF);
}

static void grapheme_checks(lsaf_window_t *win, lv_obj_t *field)
{
    static const char *const clusters[] = {
        "a\u0306\u0301", "👍🏽", "🇻🇳", "👨‍👩‍👧", "1\ufe0f\u20e3", "क्ष", "각"
    };
    lsaf_sdl_ime_sync(win->window, field);
    for (size_t i = 0; i < SDL_arraysize(clusters); i++) {
        char text[96];
        SDL_snprintf(text, sizeof(text), "X%sY", clusters[i]);
        uint32_t end = 1 + SDL_utf8strlen(clusters[i]);
        lv_textarea_set_text(field, text);
        lv_textarea_set_cursor_pos(field, 1);
        key(win, SDLK_RIGHT, 0);
        assert(lv_textarea_get_cursor_pos(field) == end);
        key(win, SDLK_LEFT, SDL_KMOD_SHIFT);
        assert(lv_textarea_get_cursor_pos(field) == 1);
        assert(lsaf_textedit_copy(field));
        clipboard(clusters[i]);
        input(win, false, "!");
        assert(!strcmp(lv_textarea_get_text(field), "X!Y"));
        assert(lsaf_textedit_undo(field));
        assert(!strcmp(lv_textarea_get_text(field), text));
        assert(lsaf_textedit_copy(field));
        clipboard(clusters[i]);
        key(win, SDLK_RIGHT, 0);
        key(win, SDLK_BACKSPACE, 0);
        assert(!strcmp(lv_textarea_get_text(field), "XY"));
        assert(lsaf_textedit_undo(field));
        assert(lv_textarea_get_cursor_pos(field) == end);
        key(win, SDLK_LEFT, 0);
        key(win, SDLK_DELETE, 0);
        assert(!strcmp(lv_textarea_get_text(field), "XY"));
        assert(lsaf_textedit_undo(field));
        assert(lsaf_textedit_redo(field));
        assert(!strcmp(lv_textarea_get_text(field), "XY"));
    }

    lv_textarea_set_text(field, "Xa\u0306\u0301Y");
    drag(win, field, 1, 4);
    assert(lsaf_textedit_copy(field));
    clipboard("a\u0306\u0301");
    lsaf_textedit_select_all(field);
    lsaf_menu_open(win, field, letter(field, 1), true);
    drag_handle(win, 0, 1);
    drag_handle(win, 1, 4);
    choose(win, 1);
    clipboard("a\u0306\u0301");

    /* A partial range from native selection must expand before copy or cut. */
    lv_textarea_set_text(field, "Xa\u0306\u0301Y");
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_label_set_text_selection_start(label, 2);
    lv_label_set_text_selection_end(label, 3);
    assert(lsaf_textedit_cut(field));
    clipboard("a\u0306\u0301");
    assert(!strcmp(lv_textarea_get_text(field), "XY"));
    assert(lsaf_textedit_undo(field));
    assert(lv_label_get_text_selection_start(label) == 1);
    assert(lv_label_get_text_selection_end(label) == 4);

    lv_textarea_set_text(field, "");
    lv_textarea_set_max_length(field, 3);
    input(win, false, "xa\u0306\u0301");
    assert(!strcmp(lv_textarea_get_text(field), "x"));
    lv_textarea_set_max_length(field, 0);
}

static void history_checks(lsaf_window_t *win, lv_obj_t *field)
{
    lv_textarea_set_text(field, "");
    lsaf_sdl_ime_sync(win->window, field);
    assert(!lsaf_textedit_can_undo(field));
    lv_textarea_set_text(field, "chào");
    lsaf_textedit_select_all(field);
    input(win, false, "h");
    input(win, false, "i");
    assert(lsaf_textedit_undo(field));
    assert(!strcmp(lv_textarea_get_text(field), "chào") && lv_textarea_text_is_selected(field));
    assert(lsaf_textedit_redo(field));
    assert(!strcmp(lv_textarea_get_text(field), "hi"));
    lv_textarea_set_text(field, "");
    input(win, false, "a");
    input(win, false, "b");
    input(win, false, "đ");
    key(win, SDLK_Z, SHORTCUT);
    assert(!*lv_textarea_get_text(field));
    assert(lsaf_textedit_can_redo(field));
    key(win, SDLK_Y, SHORTCUT);
    assert(!strcmp(lv_textarea_get_text(field), "abđ"));
    key(win, SDLK_BACKSPACE, 0);
    key(win, SDLK_BACKSPACE, 0);
    assert(!strcmp(lv_textarea_get_text(field), "a"));
    assert(lsaf_textedit_undo(field));
    assert(!strcmp(lv_textarea_get_text(field), "abđ"));
    assert(lv_textarea_get_cursor_pos(field) == 3);
    key(win, SDLK_LEFT, SDL_KMOD_SHIFT);
    input(win, true, "Viê");
    input(win, false, "Việt");
    assert(!strcmp(lv_textarea_get_text(field), "abViệt"));
    assert(!lsaf_textedit_can_redo(field));
    key(win, SDLK_Z, SHORTCUT);
    assert(lv_textarea_get_cursor_pos(field) == 2);
    assert(lsaf_textedit_copy(field));
    clipboard("đ");
    key(win, SDLK_Z, SHORTCUT | SDL_KMOD_SHIFT);
    assert(!strcmp(lv_textarea_get_text(field), "abViệt"));
    assert(!lv_textarea_text_is_selected(field));
    key(win, SDLK_RETURN, 0);
    assert(!strcmp(lv_textarea_get_text(field), "abViệt\n"));
    assert(lsaf_textedit_undo(field));
    assert(!strcmp(lv_textarea_get_text(field), "abViệt"));
    lsaf_textedit_select_all(field);
    assert(lsaf_textedit_cut(field));
    assert(lsaf_textedit_undo(field));
    assert(lv_textarea_text_is_selected(field));
    assert(SDL_SetClipboardText("new"));
    assert(lsaf_textedit_paste(field));
    assert(lsaf_textedit_undo(field));
    assert(!strcmp(lv_textarea_get_text(field), "abViệt"));
    assert(lsaf_textedit_redo(field));
    assert(!strcmp(lv_textarea_get_text(field), "new"));
    lv_obj_t *other = lv_textarea_create(lv_screen_active());
    lv_group_focus_obj(other);
    assert(!lsaf_textedit_can_undo(other));
    assert(lsaf_textedit_paste(other));
    assert(lsaf_textedit_undo(other));
    assert(!*lv_textarea_get_text(other));
    assert(!strcmp(lv_textarea_get_text(field), "new"));
    lv_obj_delete(other);
    lv_group_focus_obj(field);
    lv_textarea_set_text(field, "reset");
    assert(!lsaf_textedit_can_undo(field) && !lsaf_textedit_can_redo(field));
    for (int i = 0; i < 36; i++) assert(lsaf_textedit_paste(field));
    for (int i = 0; i < 32; i++) assert(lsaf_textedit_undo(field));
    assert(!lsaf_textedit_undo(field));
    assert(!strcmp(lv_textarea_get_text(field), "resetnewnewnewnew"));
}

static void reject_bang(lv_event_t *event)
{
    if (!strcmp(lv_event_get_param(event), "!"))
        lv_textarea_set_insert_replace(lv_event_get_target(event), "");
}

int main(void)
{
    /* Never exercise clipboard writes against a developer's desktop. */
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    assert(lsaf_init("Text editing checks", 420, 300));
    assert(!strcmp(SDL_GetCurrentVideoDriver(), "offscreen"));
    lsaf_window_t *win = lsaf_window_get_main();
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_obj_set_size(field, 380, 80);
    lv_textarea_set_text(field, "Đá chào thế giới");
    lv_group_focus_obj(field);
    lsaf_sdl_ime_sync(win->window, field);
    pointer_focus(win, field);
    drag(win, field, 3, 7);
    key(win, SDLK_C, SHORTCUT);
    clipboard("chào");
    drag(win, field, 7, 3);
    key(win, SDLK_X, SHORTCUT);
    clipboard("chào");
    assert(!strcmp(lv_textarea_get_text(field), "Đá  thế giới"));
    assert(lv_textarea_get_cursor_pos(field) == 3);
    key(win, SDLK_V, SHORTCUT);
    assert(!strcmp(lv_textarea_get_text(field), "Đá chào thế giới"));
    key(win, SDLK_A, SHORTCUT);
    input(win, true, "Viê");
    assert(lsaf_sdl_ime_is_composing(win->window));
    assert(!strcmp(lv_textarea_get_text(field), "Đá chào thế giới"));
    key(win, SDLK_ESCAPE, 0);
    assert(!lsaf_sdl_ime_is_composing(win->window) && lv_textarea_text_is_selected(field));
    input(win, true, "Việt");
    input(win, false, "Việt Nam");
    assert(!strcmp(lv_textarea_get_text(field), "Việt Nam"));
    assert(lv_textarea_get_cursor_pos(field) == 8);
    key(win, SDLK_A, SHORTCUT);
    key(win, SDLK_BACKSPACE, 0);
    assert(!*lv_textarea_get_text(field));
    assert(SDL_SetClipboardText("a\r\nb\rc"));
    key(win, SDLK_V, SHORTCUT);
    assert(!strcmp(lv_textarea_get_text(field), "a\nb\nc"));
    key(win, SDLK_A, SHORTCUT);
    key(win, SDLK_DELETE, 0);
    assert(!*lv_textarea_get_text(field));

    navigation(win, field);
    gestures(win, field);
    context_menu(win, field);
    history_checks(win, field);
    grapheme_checks(win, field);
    assert(SDL_SetClipboardText("a\r\nb\rc"));
    lv_textarea_set_text(field, "old");
    lv_obj_add_event_cb(field, reject_bang, LV_EVENT_INSERT, NULL);
    lsaf_textedit_select_all(field);
    input(win, false, "!");
    assert(!strcmp(lv_textarea_get_text(field), "old"));
    assert(lv_textarea_text_is_selected(field));
    key(win, SDLK_RETURN, 0);
    assert(!strcmp(lv_textarea_get_text(field), "\n"));
    lv_textarea_set_text(field, "");
    lv_textarea_set_one_line(field, true);
    assert(lsaf_textedit_paste(field));
    assert(!strcmp(lv_textarea_get_text(field), "abc"));
    lv_textarea_set_max_length(field, 3);
    lv_textarea_set_accepted_chars(field, "abcđ");
    lsaf_textedit_select_all(field);
    assert(SDL_SetClipboardText("99"));
    assert(!lsaf_textedit_paste(field));
    assert(!strcmp(lv_textarea_get_text(field), "abc"));
    assert(SDL_SetClipboardText("đ1cab"));
    assert(lsaf_textedit_paste(field));
    assert(!strcmp(lv_textarea_get_text(field), "đca"));

    lv_obj_t *password = lv_textarea_create(lv_screen_active());
    lv_textarea_set_password_mode(password, true);
    lv_textarea_set_text(password, "secret");
    lsaf_textedit_select_all(field);
    lv_group_focus_obj(password);
    assert(!lv_textarea_text_is_selected(field));
    key(win, SDLK_A, SHORTCUT);
    key(win, SDLK_X, SHORTCUT);
    key(win, SDLK_C, SHORTCUT);
    clipboard("đ1cab");
    assert(!strcmp(lv_textarea_get_text(password), "secret"));
    key(win, SDLK_V, SHORTCUT);
    assert(!strcmp(lv_textarea_get_text(password), "đ1cab"));
    assert(!lsaf_textedit_can_undo(password) && !lsaf_textedit_undo(password));
    lv_obj_add_state(password, LV_STATE_DISABLED);
    assert(!lsaf_textedit_paste(password));

    lsaf_window_t *other = lsaf_window_create("Second", 300, 160);
    assert(other);
    lv_obj_t *target = lv_textarea_create(lv_screen_active());
    lv_group_focus_obj(target);
    assert(!lsaf_textedit_copy(field));
    lsaf_textedit_select_all(field);
    assert(lsaf_textedit_copy(field));
    lv_obj_remove_state(password, LV_STATE_DISABLED);
    lv_group_focus_obj(field);
    lsaf_sdl_ime_sync(win->window, field);
    input(win, true, "đ");
    assert(lsaf_sdl_ime_is_composing(win->window));
    key(other, SDLK_V, SHORTCUT);
    assert(lsaf_sdl_ime_is_composing(win->window));
    lsaf_sdl_ime_cancel();
    assert(!strcmp(lv_textarea_get_text(target), "đca"));
    assert(!strcmp(lv_textarea_get_text(field), "đca"));
    lsaf_deinit();
    puts("Text editing checks passed");
}
