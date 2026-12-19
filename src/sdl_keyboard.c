#include "sdl_driver.h"

static lv_indev_t *keyboard;
static uint32_t key;
static lv_indev_state_t state;
static bool text_input_requested;

static void read_keyboard(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->key = key;
    data->state = state;
}

static lv_obj_t *focused_textarea(void)
{
    lv_group_t *group = keyboard ? lv_indev_get_group(keyboard) : NULL;
    lv_obj_t *obj = group ? lv_group_get_focused(group) : NULL;
    if (obj && lv_obj_has_class(obj, &lv_textarea_class) && !lv_obj_has_state(obj, LV_STATE_DISABLED)) {
        return obj;
    }
    return NULL;
}

static uint32_t map_key(const SDL_KeyboardEvent *event)
{
    switch (event->key) {
        case SDLK_LEFT:      return LV_KEY_LEFT;
        case SDLK_RIGHT:     return LV_KEY_RIGHT;
        case SDLK_UP:        return LV_KEY_UP;
        case SDLK_DOWN:      return LV_KEY_DOWN;
        case SDLK_HOME:      return LV_KEY_HOME;
        case SDLK_END:       return LV_KEY_END;
        case SDLK_BACKSPACE: return LV_KEY_BACKSPACE;
        case SDLK_DELETE:    return LV_KEY_DEL;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:  return LV_KEY_ENTER;
        case SDLK_ESCAPE:   return LV_KEY_ESC;
        case SDLK_TAB:      return (event->mod & SDL_KMOD_SHIFT) ? LV_KEY_PREV : LV_KEY_NEXT;
        default:            return 0;
    }
}

lv_indev_t *lswf_sdl_keyboard_create(lv_display_t *display)
{
    lv_group_t *group = lv_group_create();
    if (!group) return NULL;

    keyboard = lv_indev_create();
    if (!keyboard) {
        lv_group_delete(group);
        return NULL;
    }

    key = 0;
    state = LV_INDEV_STATE_RELEASED;
    text_input_requested = false;
    lv_group_set_default(group);
    lv_indev_set_type(keyboard, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_display(keyboard, display);
    lv_indev_set_group(keyboard, group);
    lv_indev_set_read_cb(keyboard, read_keyboard);
    lv_indev_set_mode(keyboard, LV_INDEV_MODE_EVENT);
    return keyboard;
}

void lswf_sdl_keyboard_sync(void)
{
    SDL_Window *window = lswf_sdl_display_get_window();
    if (!window || !keyboard) return;

    bool wanted = focused_textarea() && SDL_GetKeyboardFocus() == window;
    if (wanted == text_input_requested) return;
    text_input_requested = wanted;

    if (wanted) {
        if (!SDL_StartTextInput(window)) {
            SDL_Log("Unable to start text input: %s", SDL_GetError());
        }
    } else if (SDL_TextInputActive(window)) {
        SDL_StopTextInput(window);
    }
}

void lswf_sdl_keyboard_process_event(const SDL_Event *event)
{
    if (!keyboard) return;
    SDL_WindowID window_id = SDL_GetWindowID(lswf_sdl_display_get_window());

    if (event->type == SDL_EVENT_TEXT_INPUT && event->text.windowID == window_id) {
        lv_obj_t *textarea = focused_textarea();
        if (textarea && event->text.text) {
            lv_textarea_add_text(textarea, event->text.text);
        }
    } else if (event->type == SDL_EVENT_KEY_DOWN && event->key.windowID == window_id) {
        key = map_key(&event->key);
        if (key) {
            state = LV_INDEV_STATE_PRESSED;
            lv_indev_read(keyboard);
            state = LV_INDEV_STATE_RELEASED;
            lv_indev_read(keyboard);
        }
    }
}

void lswf_sdl_keyboard_destroy(void)
{
    SDL_Window *window = lswf_sdl_display_get_window();
    if (window && SDL_TextInputActive(window)) {
        SDL_StopTextInput(window);
    }
    keyboard = NULL;
    text_input_requested = false;
}
