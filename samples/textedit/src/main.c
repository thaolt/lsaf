#include "lsaf.h"

static lv_obj_t *status;
static lv_obj_t *undo_button, *redo_button;
static lv_obj_t *fields[4];
static const char *names[] = {"Single line", "Vietnamese", "Password", "Multiline"};

static lv_obj_t *label(const char *text, int x, int y, int color)
{
    lv_obj_t *obj = lv_label_create(lv_screen_active());
    lv_label_set_text(obj, text);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

static lv_obj_t *field(int index, int y, const char *text)
{
    label(names[index], 22, y, 0x34506a);
    lv_obj_t *obj = lv_textarea_create(lv_screen_active());
    lv_textarea_set_one_line(obj, index != 3);
    lv_obj_set_size(obj, 376, index == 3 ? 114 : 46);
    lv_obj_set_pos(obj, 22, y + 26);
    if (index == 2) {
        lv_textarea_set_password_mode(obj, true);
        lv_textarea_set_placeholder_text(obj, "Copy and cut are blocked");
    }
    lv_textarea_set_text(obj, text);
    return obj;
}

static void command(lv_event_t *event)
{
    lv_obj_t *obj = lv_group_get_focused(lv_group_get_default());
    if (!obj) return;
    switch ((uintptr_t)lv_event_get_user_data(event)) {
        case 0: lsaf_textedit_select_all(obj); break;
        case 1: lsaf_textedit_copy(obj); break;
        case 2: lsaf_textedit_cut(obj); break;
        case 3: lsaf_textedit_paste(obj); break;
        case 4: lsaf_textedit_undo(obj); break;
        case 5: lsaf_textedit_redo(obj); break;
    }
}

static void update_status(lv_timer_t *timer)
{
    (void)timer;
    lv_obj_t *obj = lv_group_get_focused(lv_group_get_default());
    lv_obj_set_state(undo_button, LV_STATE_DISABLED, !lsaf_textedit_can_undo(obj));
    lv_obj_set_state(redo_button, LV_STATE_DISABLED, !lsaf_textedit_can_redo(obj));
    for (int i = 0; i < 4; i++) {
        if (fields[i] != obj) continue;
        lv_obj_t *text = lv_textarea_get_label(obj);
        uint32_t start = lv_label_get_text_selection_start(text);
        uint32_t end = lv_label_get_text_selection_end(text);
        uint32_t cursor = lv_textarea_get_cursor_pos(obj);
        if (end == LV_TEXTAREA_CURSOR_LAST) end = cursor;
        if (start == LV_LABEL_TEXT_SELECTION_OFF || end == LV_LABEL_TEXT_SELECTION_OFF)
            start = end = cursor;
        lv_label_set_text_fmt(status, "%s   /   Cursor %u   /   Selected %u", names[i],
                              (unsigned)cursor, (unsigned)(end - start));
        break;
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!lsaf_init("LSAF - Text editing", 420, 620)) return 1;
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0xf5f8fb), 0);
    lv_obj_t *title = label("Text editing", 22, 14, 0x142c44);
    lv_obj_set_style_text_font(title, lsaf_font(LSAF_FONT_SANS, 24), 0);
    fields[0] = field(0, 64, "Select a word and type to replace it.");
    fields[1] = field(1, 155, "Xin chào thế giới! Cà phê sữa đá.");
    fields[2] = field(2, 246, "");
    fields[3] = field(3, 337, "Drag across multiple lines.\nTiếng Việt có dấu.\nTry copying into another app.");

    const char *actions[] = {"Select all", "Copy", "Cut", "Paste", "Undo", "Redo"};
    for (uintptr_t i = 0; i < 6; i++) {
        lv_obj_t *button = lv_button_create(lv_screen_active());
        lv_group_remove_obj(button);
        lv_obj_set_click_focusable(button, false);
        lv_obj_set_size(button, 88, 42);
        if (i < 4) lv_obj_set_pos(button, 22 + i * 96, 502);
        else {
            lv_obj_set_pos(button, 214 + (i - 4) * 96, 10);
            lv_obj_add_state(button, LV_STATE_DISABLED);
            if (i == 4) undo_button = button;
            else redo_button = button;
        }
        lv_obj_set_style_bg_color(button, lv_color_hex(0x126961), 0);
        lv_obj_t *caption = lv_label_create(button);
        lv_label_set_text(caption, actions[i]);
        lv_obj_center(caption);
        lv_obj_add_event_cb(button, command, LV_EVENT_CLICKED, (void *)i);
    }
    status = label("", 22, 568, 0x34506a);
    lv_group_focus_obj(fields[0]);
    lv_timer_t *timer = lv_timer_create(update_status, 120, NULL);
    lsaf_run();
    lv_timer_delete(timer);
    lsaf_deinit();
    return 0;
}
