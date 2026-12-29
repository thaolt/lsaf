/* Run the Android branch against real LVGL fields and an offscreen SDL window.
 * Only the message queue to the Android Activity is simulated. */
#include "../src/sdl_driver.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int restarts;
static bool android_message(Uint32 command, int param)
{
    (void)param;
    if (command == 0x8004) restarts++;
    return true;
}

#define SDL_SendAndroidMessage android_message
#define __ANDROID__ 1
#include "../src/sdl_ime.c"
#undef __ANDROID__
#undef SDL_SendAndroidMessage

static void commit(lsaf_window_t *win, const char *text)
{
    SDL_Event e = {0};
    e.text.type = SDL_EVENT_TEXT_INPUT;
    e.text.windowID = win->id;
    e.text.text = text;
    lsaf_sdl_keyboard_process_event(win, &e);
}

static void backspace(lsaf_window_t *win)
{
    SDL_Event e = {0};
    e.key.type = SDL_EVENT_KEY_DOWN;
    e.key.windowID = win->id;
    e.key.key = SDLK_BACKSPACE;
    lsaf_sdl_keyboard_process_event(win, &e);
}

static void replace(lv_event_t *e)
{
    if (!strcmp(lv_event_get_param(e), "a"))
        lv_textarea_set_insert_replace(lv_event_get_target_obj(e), "b");
}

static void destroy(lv_event_t *e)
{
    lv_obj_delete(lv_event_get_target_obj(e));
}

int main(void)
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    assert(lsaf_init("IME checks", 420, 300));
    lsaf_window_t *win = lsaf_window_get_main();
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_group_focus_obj(field);
    lv_textarea_set_accepted_chars(field, "0123456789");
    lsaf_sdl_ime_sync(win->window, field);
    commit(win, "12");
    assert(!restarts);
    commit(win, "x");
    assert(restarts == 1 && !strcmp(lv_textarea_get_text(field), "12"));
    commit(win, "x3");
    assert(restarts == 2 && !strcmp(lv_textarea_get_text(field), "123"));
    lv_textarea_set_accepted_chars(field, NULL);
    lv_obj_add_event_cb(field, replace, LV_EVENT_INSERT, NULL);
    commit(win, "a");
    assert(restarts == 3 && !strcmp(lv_textarea_get_text(field), "123b"));
    lv_obj_remove_event_cb(field, replace);
    lv_textarea_set_text(field, "Xin chào\nViệt Nam");
    lsaf_textedit_select_all(field);
    lsaf_sdl_ime_sync(win->window, field);
    restarts = 0;
    commit(win, "N");
    lsaf_sdl_ime_sync(win->window, field);
    commit(win, "a");
    assert(!restarts && !strcmp(lv_textarea_get_text(field), "Na"));
    char long_text[601];
    memset(long_text, 'x', 600);
    long_text[600] = 0;
    lv_textarea_set_text(field, long_text);
    lv_textarea_set_cursor_pos(field, 600);
    lsaf_sdl_ime_sync(win->window, field);
    assert(!strcmp(SDL_GetHint("LSAF_ANDROID_CURSOR"), "256"));
    restarts = 0;
    for (int i = 600; i > 0; --i) {
        backspace(win);
        lsaf_sdl_ime_sync(win->window, field);
        assert(lv_textarea_get_cursor_pos(field) == (uint32_t)i - 1);
        if (i > 1) assert(prefix_start < (uint32_t)i - 1);
    }
    assert(restarts == 2);
    for (int i = 0; i < 2; ++i) {
        lv_obj_t *temp = lv_textarea_create(lv_screen_active());
        lv_textarea_set_text(temp, "abc");
        lv_group_focus_obj(temp);
        lsaf_sdl_ime_sync(win->window, temp);
        lv_obj_add_event_cb(temp, destroy, LV_EVENT_VALUE_CHANGED, NULL);
        if (i) {
            lsaf_textedit_select_all(temp);
            backspace(win);
        } else commit(win, "z");
        assert(lv_group_get_focused(win->group) != temp);
        lv_group_focus_obj(field);
        lsaf_sdl_ime_sync(win->window, field);
    }
    lsaf_deinit();
    puts("Android IME filtering, replacement, long prefix and field deletion passed");
    return 0;
}
