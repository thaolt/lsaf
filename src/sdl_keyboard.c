#include "sdl_driver.h"

static void read_keyboard(lv_indev_t *indev, lv_indev_data_t *data)
{
    lsaf_window_t *win = lv_indev_get_user_data(indev);
    data->key = win->key;
    data->state = win->key_state;
}

static lv_obj_t *focused_textarea(lsaf_window_t *win)
{
    lv_obj_t *obj = win && win->group ? lv_group_get_focused(win->group) : NULL;
    if (obj && lv_obj_has_class(obj, &lv_textarea_class) && !lv_obj_has_state(obj, LV_STATE_DISABLED)) {
        /* There may be no other visible focus target in this group. */
        for (lv_obj_t *parent = obj; parent; parent = lv_obj_get_parent(parent)) {
            if (lv_obj_is_hidden(parent)) return NULL;
        }
        return obj;
    }
    return NULL;
}

static uint32_t map_key(const SDL_KeyboardEvent *event, bool text_focused)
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
        default: break;
    }

    /* SDL sends printable characters, including keypad input, as UTF-8 text. */
    if (text_focused || (event->mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))) return 0;

    switch (event->key) {
        case SDLK_KP_0:      return '0';
        case SDLK_KP_1:      return '1';
        case SDLK_KP_2:      return '2';
        case SDLK_KP_3:      return '3';
        case SDLK_KP_4:      return '4';
        case SDLK_KP_5:      return '5';
        case SDLK_KP_6:      return '6';
        case SDLK_KP_7:      return '7';
        case SDLK_KP_8:      return '8';
        case SDLK_KP_9:      return '9';
        case SDLK_KP_PERIOD: return '.';
        case SDLK_KP_PLUS:   return '+';
        case SDLK_KP_MINUS:  return '-';
        case SDLK_KP_MULTIPLY: return '*';
        case SDLK_KP_DIVIDE: return '/';
        case SDLK_KP_EQUALS: return '=';
        default: break;
    }
    SDL_Keycode symbol = event->key;
    if (event->scancode != SDL_SCANCODE_UNKNOWN) {
        symbol = SDL_GetKeyFromScancode(event->scancode, event->mod, false);
    }
    return symbol >= 0x21 && symbol < 0x7f ? symbol : 0;
}

bool lsaf_sdl_keyboard_create(lsaf_window_t *win)
{
    win->group = lv_group_create();
    if (!win->group) return false;

    win->keyboard = lv_indev_create();
    if (!win->keyboard) return false;

    win->key = 0;
    win->key_state = LV_INDEV_STATE_RELEASED;
    lv_indev_set_user_data(win->keyboard, win);
    lv_indev_set_type(win->keyboard, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_display(win->keyboard, win->display);
    lv_indev_set_group(win->keyboard, win->group);
    lv_indev_set_read_cb(win->keyboard, read_keyboard);
    lv_indev_set_mode(win->keyboard, LV_INDEV_MODE_EVENT);
    return true;
}

void lsaf_sdl_keyboard_sync(void)
{
    SDL_Window *focus = SDL_GetKeyboardFocus();
    lsaf_window_t *win = focus ? lsaf_window_from_id(SDL_GetWindowID(focus)) : NULL;
    lsaf_sdl_ime_sync(win ? win->window : NULL, focused_textarea(win));
}

void lsaf_sdl_keyboard_process_event(lsaf_window_t *win, const SDL_Event *event)
{
    if (win->date_popup) {
        if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
            (event->key.key == SDLK_ESCAPE || event->key.key == SDLK_AC_BACK))
            lv_obj_send_event(win->date_popup, LV_EVENT_CANCEL, NULL);
        return;
    }
    if (win->menu) {
        if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) return;
        if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_TEXT_INPUT ||
            event->type == SDL_EVENT_TEXT_EDITING) {
            lsaf_menu_close(win);
            if (event->type == SDL_EVENT_KEY_DOWN &&
                (event->key.key == SDLK_ESCAPE || event->key.key == SDLK_AC_BACK)) return;
        }
    }
    if (event->type == SDL_EVENT_TEXT_INPUT || event->type == SDL_EVENT_TEXT_EDITING ||
        event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        lsaf_sdl_ime_process_event(event, focused_textarea(win));
    } else if (event->type == SDL_EVENT_KEY_DOWN) {
        if (lsaf_sdl_ime_is_composing(win->window)) {
            if (event->key.key == SDLK_ESCAPE) lsaf_sdl_ime_cancel();
            return;
        }
        lv_obj_t *field = focused_textarea(win);
        SDL_Keycode code = event->key.key;
        uint32_t caret_before = field ? lv_textarea_get_cursor_pos(field) : 0;
        if (win->cancel_target && (code == SDLK_ESCAPE || code == SDLK_AC_BACK)) {
            if (!event->key.repeat) lv_obj_send_event(win->cancel_target, LV_EVENT_CANCEL, NULL);
            return;
        }
        if (win->overlay && (code == SDLK_ESCAPE || code == SDLK_AC_BACK)) {
            if (!event->key.repeat) lsaf_sidebar_close(win->overlay);
            return;
        }
        bool deletion = code == SDLK_BACKSPACE || code == SDLK_DELETE;
        bool newline = field && (code == SDLK_RETURN || code == SDLK_KP_ENTER) &&
                       !lv_textarea_get_one_line(field);
        lsaf_history_t *h = field && (deletion || newline) ? lsaf_history_begin(field) : NULL;
        if (field && lsaf_textedit_key(field, &event->key)) {
            lsaf_history_end(h, field, EDIT_SINGLE);
            lsaf_sdl_ime_key_done(field, code, caret_before);
            return;
        }
        win->key = map_key(&event->key, field != NULL);
        if (win->key) {
            win->key_state = LV_INDEV_STATE_PRESSED;
            lv_indev_read(win->keyboard);
            win->key_state = LV_INDEV_STATE_RELEASED;
            if (!win->closing) lv_indev_read(win->keyboard);
        }
        lsaf_history_end(h, field, newline ? EDIT_SINGLE :
                         code == SDLK_BACKSPACE ? EDIT_BACKSPACE : EDIT_DELETE);
        lsaf_sdl_ime_key_done(field, code, caret_before);
    }
}
