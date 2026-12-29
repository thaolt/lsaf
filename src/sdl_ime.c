#include "sdl_driver.h"

static lv_obj_t *active_field;
static bool password_mode;
static bool multiline;
static bool composing;
static uint32_t composition_anchor;
static uint32_t composition_cursor;
static bool composition_cursor_visible;
static lv_obj_t *preedit;
static lv_obj_t *preedit_caret;
static SDL_Rect last_area;
static bool area_valid;
static SDL_Window *active_window;
#ifdef __ANDROID__
static bool waiting_for_keyboard_hide;
/* SDL's Android editor receives the input rectangle only when it opens.
 * Keep LsafActivity informed as the LVGL caret and preedit move. */
#define LSAF_CARET_BOTTOM 0x8001
#define LSAF_FIELD_TOP 0x8002
#define LSAF_FIELD_BOTTOM 0x8003
#define LSAF_IME_RESTART 0x8004
static int last_field_top, last_field_bottom;
/* The editor mirrors the field as a prefix and the IME's committed text.
 * Record the caret, length and selection it last saw, so other changes restart it. */
static uint32_t synced_cursor, synced_sel_start, synced_sel_end;
static size_t synced_bytes;
enum { PREFIX_LIMIT = 256, PREFIX_REFILL = 32 };
static uint32_t prefix_start;
static bool restart_pending;
#endif

static void clear_preedit(void)
{
    composing = false;
    if (preedit_caret) {
        lv_obj_delete(preedit_caret);
        preedit_caret = NULL;
    }
    if (preedit) {
        lv_obj_delete(preedit);
        preedit = NULL;
    }
}

static int32_t clamp_coordinate(int32_t value, int32_t min, int32_t max)
{
    return LV_MIN(LV_MAX(value, min), max);
}

static lv_point_t field_caret(lv_obj_t *textarea)
{
    lv_obj_update_layout(textarea);
    lv_obj_t *label = lv_textarea_get_label(textarea);
    lv_point_t pos;
    lv_area_t label_area, content;
    uint32_t index = lv_textarea_get_cursor_pos(textarea);
    uint32_t start = lv_label_get_text_selection_start(label);
    if (composing && start != LV_LABEL_TEXT_SELECTION_OFF) index = start;
    lv_label_get_letter_pos(label, index, &pos);
    lv_obj_get_coords(label, &label_area);
    lv_obj_get_content_coords(textarea, &content);
    pos.x = clamp_coordinate(label_area.x1 + pos.x, content.x1, content.x2);
    pos.y = clamp_coordinate(label_area.y1 + pos.y, content.y1, content.y2);
    return pos;
}

static lv_point_t layout_preedit(lv_point_t pos, int32_t line_height)
{
    if (!preedit) return pos;

    lv_display_t *display = lv_obj_get_display(active_field);
    int32_t width = lv_display_get_horizontal_resolution(display);
    int32_t height = lv_display_get_vertical_resolution(display);
    pos.x = clamp_coordinate(pos.x, 0, width - 1);
    pos.y = clamp_coordinate(pos.y, 0, LV_MAX(0, height - line_height));

    int32_t max_width = LV_MAX(1, width - pos.x);
    if (lv_obj_get_style_max_width(preedit, LV_PART_MAIN) != max_width) {
        lv_obj_set_style_max_width(preedit, max_width, LV_PART_MAIN);
    }
    if (lv_obj_get_x(preedit) != pos.x || lv_obj_get_y(preedit) != pos.y) {
        lv_obj_set_pos(preedit, pos.x, pos.y);
    }
    lv_obj_update_layout(preedit);

    lv_point_t caret_pos;
    lv_label_get_letter_pos(preedit, composition_cursor, &caret_pos);
    pos.x = clamp_coordinate(pos.x + caret_pos.x, 0, width - 1);
    pos.y = clamp_coordinate(pos.y + caret_pos.y, 0, LV_MAX(0, height - line_height));

    if (preedit_caret) {
        if (lv_obj_get_x(preedit_caret) != pos.x || lv_obj_get_y(preedit_caret) != pos.y) {
            lv_obj_set_pos(preedit_caret, pos.x, pos.y);
        }
        if (lv_obj_get_width(preedit_caret) != 1 || lv_obj_get_height(preedit_caret) != line_height) {
            lv_obj_set_size(preedit_caret, 1, line_height);
        }
        lv_obj_set_hidden(preedit_caret, !composition_cursor_visible);
    }
    return pos;
}

static void update_input_area(SDL_Window *window)
{
    lv_obj_t *label = lv_textarea_get_label(active_field);
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    int32_t line_height = lv_font_get_line_height(font);
    lv_point_t pos = layout_preedit(field_caret(active_field), line_height);

    lv_display_t *display = lv_obj_get_display(active_field);
    int width, height;
    if (!SDL_GetWindowSize(window, &width, &height)) return;

    int32_t display_width = lv_display_get_horizontal_resolution(display);
    int32_t display_height = lv_display_get_vertical_resolution(display);
    if (width <= 0 || height <= 0 || display_width <= 0 || display_height <= 0) return;

    SDL_Rect area = {
        .x = clamp_coordinate((int64_t)pos.x * width / display_width, 0, width - 1),
        .y = clamp_coordinate((int64_t)pos.y * height / display_height, 0, height - 1),
        .w = 1,
        .h = LV_MAX(1, (int64_t)line_height * height / display_height),
    };
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
    SDL_Renderer *renderer = SDL_GetRenderer(window);
    float x, y, bottom;
    if (!SDL_RenderCoordinatesToWindow(renderer, pos.x, pos.y, &x, &y) ||
        !SDL_RenderCoordinatesToWindow(renderer, pos.x, pos.y + line_height, NULL, &bottom)) return;
    area.x = clamp_coordinate(x, 0, width - 1);
    area.y = clamp_coordinate(y, 0, height - 1);
    area.h = LV_MAX(1, (int)(bottom - y));
#endif
    area.h = LV_MIN(area.h, height - area.y);
    bool unchanged = area_valid && SDL_RectsEqual(&last_area, &area);
#ifdef __ANDROID__
    /* A layout change can move the field edges without moving the caret. */
    lv_area_t bounds;
    lv_obj_get_coords(active_field, &bounds);
    float field_top, field_bottom;
    if (!SDL_RenderCoordinatesToWindow(renderer, 0, bounds.y1, NULL, &field_top) ||
        !SDL_RenderCoordinatesToWindow(renderer, 0, bounds.y2 + 1, NULL, &field_bottom)) return;
    int top_px = (int)SDL_floorf(field_top);
    int bottom_px = (int)SDL_ceilf(field_bottom);
    bool resized = !area_valid || top_px != last_field_top || bottom_px != last_field_bottom;
    if (resized) unchanged = false;
#endif
    if (unchanged) return;
    if (SDL_SetTextInputArea(window, &area, 0)) {
#ifdef __ANDROID__
        /* Queue both edges first. CARET_BOTTOM applies the complete geometry. */
        if (resized) {
            if (!SDL_SendAndroidMessage(LSAF_FIELD_TOP, top_px) ||
                !SDL_SendAndroidMessage(LSAF_FIELD_BOTTOM, bottom_px)) return;
            last_field_top = top_px;
            last_field_bottom = bottom_px;
        }
        if ((resized || area.y + area.h != last_area.y + last_area.h) &&
            !SDL_SendAndroidMessage(LSAF_CARET_BOTTOM, area.y + area.h)) {
            area_valid = false;
            return;
        }
#endif
        last_area = area;
        area_valid = true;
#ifdef __EMSCRIPTEN__
        lsaf_web_text_area(&area);
#endif
    }
}

static void create_preedit(void)
{
    lv_obj_t *source = lv_textarea_get_label(active_field);
    lv_obj_t *layer = lv_display_get_layer_top(lv_obj_get_display(active_field));
    preedit = lv_label_create(layer);
    if (!preedit) return;

    lv_obj_set_clickable(preedit, false);
    lv_obj_set_scrollable(preedit, false);
    lv_obj_set_click_focusable(preedit, false);
    lv_obj_set_style_text_font(preedit, lv_obj_get_style_text_font(source, LV_PART_MAIN), LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(preedit, lv_obj_get_style_text_letter_space(source, LV_PART_MAIN), LV_PART_MAIN);
    lv_obj_set_style_text_line_space(preedit, lv_obj_get_style_text_line_space(source, LV_PART_MAIN), LV_PART_MAIN);
    lv_obj_set_style_text_color(preedit, lv_obj_get_style_text_color_filtered(source, LV_PART_MAIN), LV_PART_MAIN);
    lv_obj_set_style_bg_color(preedit, lv_obj_get_style_bg_color_filtered(active_field, LV_PART_MAIN), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(preedit, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_text_decor(preedit, LV_TEXT_DECOR_UNDERLINE, LV_PART_MAIN);
    lv_obj_set_style_text_color(preedit, lv_obj_get_style_text_color_filtered(source, LV_PART_SELECTED), LV_PART_SELECTED);
    lv_obj_set_style_bg_color(preedit, lv_obj_get_style_bg_color_filtered(source, LV_PART_SELECTED), LV_PART_SELECTED);
    lv_label_set_long_mode(preedit, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(preedit, LV_SIZE_CONTENT);

    preedit_caret = lv_obj_create(layer);
    if (preedit_caret) {
        lv_obj_remove_style_all(preedit_caret);
        lv_obj_set_clickable(preedit_caret, false);
        lv_obj_set_scrollable(preedit_caret, false);
        lv_obj_set_click_focusable(preedit_caret, false);
        lv_obj_set_style_bg_color(preedit_caret, lv_obj_get_style_text_color_filtered(source, LV_PART_MAIN), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(preedit_caret, LV_OPA_COVER, LV_PART_MAIN);
    }
}

static void update_preedit(const SDL_TextEditingEvent *edit)
{
    if (!edit->text || !*edit->text) {
        clear_preedit();
        return;
    }

    if (!composing) {
        composition_anchor = lv_textarea_get_cursor_pos(active_field);
        composing = true;
    }
    if (!preedit) create_preedit();
    if (!preedit) return;

    uint32_t length = (uint32_t)SDL_utf8strlen(edit->text);
    if (password_mode) {
        char *masked = SDL_malloc((size_t)length + 1);
        if (!masked) return;
        SDL_memset(masked, '*', length);
        masked[length] = '\0';
        lv_label_set_text(preedit, masked);
        SDL_free(masked);
    } else {
        lv_label_set_text(preedit, edit->text);
    }

    composition_cursor_visible = edit->start >= 0;
    composition_cursor = composition_cursor_visible ? LV_MIN((uint32_t)edit->start, length) : length;
    if (composition_cursor_visible && edit->length > 0) {
        uint32_t selection_length = LV_MIN((uint32_t)edit->length, length - composition_cursor);
        lv_label_set_text_selection_start(preedit, composition_cursor);
        lv_label_set_text_selection_end(preedit, composition_cursor + selection_length);
    } else {
        lv_label_set_text_selection_start(preedit, LV_LABEL_TEXT_SELECTION_OFF);
        lv_label_set_text_selection_end(preedit, LV_LABEL_TEXT_SELECTION_OFF);
    }
}

static void stop_text_input(void)
{
    clear_preedit();
    if (active_window && SDL_TextInputActive(active_window)) {
#ifdef __ANDROID__
        /* SDL posts the hide request to Android's UI thread asynchronously. */
        waiting_for_keyboard_hide = SDL_ScreenKeyboardShown(active_window);
#endif
        SDL_ClearComposition(active_window);
        SDL_StopTextInput(active_window);
#ifdef __EMSCRIPTEN__
        lsaf_web_text_input(NULL, false);
#endif
    }
#ifdef __ANDROID__
    if (active_window && area_valid) SDL_SendAndroidMessage(LSAF_CARET_BOTTOM, 0);
#endif
    if (active_window && area_valid) SDL_SetTextInputArea(active_window, NULL, 0);
    active_field = NULL;
    active_window = NULL;
    area_valid = false;
}

#ifdef __ANDROID__
static void set_cursor_hint(void)
{
    char offset[16];
    /* A commit replaces the selection at its start. Keep a deletable
     * placeholder at offset zero so Backspace can still erase a selection. */
    selection_t range = lsaf_selection(active_field);
    uint32_t cursor = range.end ? range.first : lv_textarea_get_cursor_pos(active_field);
    uint32_t prefix = LV_MIN(cursor, (uint32_t)PREFIX_LIMIT);
    prefix_start = cursor - prefix;
    if (range.end && !prefix) prefix = 1;
    SDL_snprintf(offset, sizeof(offset), "%u", prefix);
    SDL_SetHintWithPriority("LSAF_ANDROID_CURSOR", offset, SDL_HINT_OVERRIDE);
}

static void remember_view(void)
{
    lv_obj_t *label = lv_textarea_get_label(active_field);
    synced_cursor = lv_textarea_get_cursor_pos(active_field);
    synced_bytes = SDL_strlen(lv_textarea_get_text(active_field));
    synced_sel_start = lv_label_get_text_selection_start(label);
    synced_sel_end = lv_label_get_text_selection_end(label);
}

static bool view_changed(void)
{
    lv_obj_t *label = lv_textarea_get_label(active_field);
    return lv_textarea_get_cursor_pos(active_field) != synced_cursor ||
           SDL_strlen(lv_textarea_get_text(active_field)) != synced_bytes ||
           lv_label_get_text_selection_start(label) != synced_sel_start ||
           lv_label_get_text_selection_end(label) != synced_sel_end;
}

/* LsafActivity builds the editor prefix when the IME connects, so restart it. */
static void restart_ime(void)
{
    set_cursor_hint();
    restart_pending = !SDL_SendAndroidMessage(LSAF_IME_RESTART, 0);
    if (!restart_pending) remember_view();
}
#endif

static void start_text_input(SDL_Window *window)
{
#ifdef __ANDROID__
    restart_pending = false;
    set_cursor_hint();
    remember_view();
#endif
    update_input_area(window);
    SDL_PropertiesID props = SDL_CreateProperties();
    if (!props) {
        SDL_Log("Unable to create text input properties: %s", SDL_GetError());
        return;
    }
    SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER,
                          password_mode ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT);
    SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, multiline);
    if (password_mode) SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
    if (!SDL_StartTextInputWithProperties(window, props)) {
        SDL_Log("Unable to start text input: %s", SDL_GetError());
    }
    SDL_DestroyProperties(props);
#ifdef __EMSCRIPTEN__
    lsaf_web_text_input(window, password_mode);
    if (area_valid) lsaf_web_text_area(&last_area);
#endif
}

void lsaf_sdl_ime_sync(SDL_Window *window, lv_obj_t *textarea)
{
    if (!window) textarea = NULL;

    bool masked = textarea && lv_textarea_get_password_mode(textarea);
    bool multiple_lines = textarea && !lv_textarea_get_one_line(textarea);
    if (textarea != active_field || (textarea && (masked != password_mode || multiple_lines != multiline))) {
        stop_text_input();
        if (!textarea) return;
#ifdef __ANDROID__
        if (waiting_for_keyboard_hide && SDL_ScreenKeyboardShown(window)) return;
        waiting_for_keyboard_hide = false;
#endif
        active_field = textarea;
        active_window = window;
        password_mode = masked;
        multiline = multiple_lines;
        start_text_input(window);
    } else if (active_field) {
        if (composing && lv_textarea_get_cursor_pos(active_field) != composition_anchor) {
            lsaf_sdl_ime_cancel();
        }
#ifdef __ANDROID__
        if (active_window && SDL_TextInputActive(active_window) && (restart_pending || view_changed())) restart_ime();
#endif
        update_input_area(active_window);
    }
}

void lsaf_sdl_ime_tap(lv_obj_t *field)
{
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
    if (field && field == active_field && active_window && !SDL_ScreenKeyboardShown(active_window))
        start_text_input(active_window);
#else
    (void)field;
#endif
}

void lsaf_sdl_ime_process_event(const SDL_Event *event, lv_obj_t *textarea)
{
    if (!textarea || textarea != active_field) return;

    SDL_Window *window = active_window;
#ifdef __ANDROID__
    /* Android can dismiss the keyboard while the same LVGL field keeps focus. */
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.which != SDL_TOUCH_MOUSEID) {
        lv_area_t bounds;
        lv_obj_get_coords(textarea, &bounds);
        if (event->button.x >= bounds.x1 && event->button.x <= bounds.x2 &&
            event->button.y >= bounds.y1 && event->button.y <= bounds.y2) {
            lsaf_sdl_ime_tap(textarea);
        }
        return;
    }
#endif
    if (!window || !SDL_TextInputActive(window)) return;
    SDL_WindowID window_id = SDL_GetWindowID(window);

    if (event->type == SDL_EVENT_TEXT_EDITING && event->edit.windowID == window_id) {
        update_preedit(&event->edit);
        update_input_area(window);
    } else if (event->type == SDL_EVENT_TEXT_INPUT && event->text.windowID == window_id) {
        const char *text = event->text.text;
        bool typing = !composing && text && SDL_utf8strlen(text) == 1 &&
                      *text != '\n' && *text != '\r';
        clear_preedit();
#ifdef __ANDROID__
        selection_t range = lsaf_selection(textarea);
        uint32_t cursor = range.end ? range.first : lv_textarea_get_cursor_pos(textarea);
        const char *before = lv_textarea_get_text(textarea);
        size_t bytes = SDL_strlen(before);
        if (range.end) {
            bytes -= lsaf_utf8_advance(before, range.end) - lsaf_utf8_advance(before, range.first);
        }
#endif
        bool inserted = lsaf_textedit_insert(textarea, text, typing ? EDIT_TYPING : EDIT_SINGLE);
#ifdef __ANDROID__
        /* Look up the live focus again before reading anything from the old field. */
        lsaf_window_t *win = lsaf_window_from_id(window_id);
        if (!win || textarea != active_field || lv_group_get_focused(win->group) != textarea) return;
        const char *actual = lv_textarea_get_text(textarea);
        if (!inserted || lv_textarea_get_cursor_pos(textarea) != cursor + SDL_utf8strlen(text) ||
            SDL_strlen(actual) != bytes + SDL_strlen(text) ||
            SDL_strncmp(lsaf_utf8_advance(actual, cursor), text, SDL_strlen(text)) != 0) {
            restart_ime();
        } else remember_view();
#else
        (void)inserted;
#endif
    }
}

/* Only an ordinary Backspace advances the Android mirror predictably.
 * Replenish the masked prefix before keyboards run out of deletable text. */
void lsaf_sdl_ime_key_done(lv_obj_t *field, SDL_Keycode key, uint32_t caret_before)
{
#ifdef __ANDROID__
    if (key != SDLK_BACKSPACE && key != SDLK_DELETE && key != SDLK_RETURN && key != SDLK_KP_ENTER) return;
    if (!field || field != active_field || !active_window || !SDL_TextInputActive(active_window)) return;
    lsaf_window_t *win = lsaf_window_from_id(SDL_GetWindowID(active_window));
    if (!win || lv_group_get_focused(win->group) != field) return;
    uint32_t caret = lv_textarea_get_cursor_pos(field);
    bool selection = synced_sel_start != LV_LABEL_TEXT_SELECTION_OFF && synced_sel_start != synced_sel_end;
    if (key == SDLK_BACKSPACE && !selection && caret + 1 == caret_before &&
        (!prefix_start || caret > prefix_start + PREFIX_REFILL)) {
        remember_view();
    } else {
        restart_ime();
    }
#else
    (void)field;
    (void)key;
    (void)caret_before;
#endif
}

bool lsaf_sdl_ime_is_composing(SDL_Window *window)
{
    return composing && window == active_window;
}

void lsaf_sdl_ime_cancel(void)
{
    if (active_window && SDL_TextInputActive(active_window)) SDL_ClearComposition(active_window);
    clear_preedit();
}

void lsaf_sdl_ime_window_closed(SDL_Window *window)
{
    if (window && window == active_window) stop_text_input();
}
