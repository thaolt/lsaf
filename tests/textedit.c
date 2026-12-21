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
    SDL_Event event = {0};
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(win->window);
    event.key.key = code;
    event.key.mod = mods;
    lsaf_sdl_keyboard_process_event(win, &event);
}

static void input(lsaf_window_t *win, bool editing, const char *s)
{
    SDL_Event event = {0};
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
    assert(actual && !strcmp(actual, expected));
    SDL_free(actual);
}

static void pointer(lsaf_window_t *win, SDL_EventType type, lv_point_t point)
{
    SDL_Event event = {0};
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.x = point.x;
        event.motion.y = point.y;
        event.motion.state = SDL_BUTTON_LMASK;
    } else {
        event.button.x = point.x;
        event.button.y = point.y;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    }
    lsaf_sdl_mouse_process_event(win, &event);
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

static void reject_bang(lv_event_t *event)
{
    if (!strcmp(lv_event_get_param(event), "!"))
        lv_textarea_set_insert_replace(lv_event_get_target(event), "");
}

int main(void)
{
    assert(lsaf_init("Text editing checks", 420, 300));
    lsaf_window_t *win = lsaf_window_get_main();
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_obj_set_size(field, 380, 80);
    lv_textarea_set_text(field, "Đá chào thế giới");
    lv_group_focus_obj(field);
    lsaf_sdl_ime_sync(win->window, field);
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
