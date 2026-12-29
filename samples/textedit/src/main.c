#include "lsaf.h"

static lv_obj_t *status;
static lv_obj_t *undo_button, *redo_button;
static lv_obj_t *fields[4];
static const char *names[] = {"Single line", "Vietnamese", "Password", "Multiline"};

enum { INK = 0x172b35, MUTED = 0x526979, TEAL = 0x006d63, EDGE = 0xcbdce0,
       PAPER = 0xf4f7f9, WHITE = 0xffffff, PALE = 0xd9f5ec };

static lv_obj_t *row(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_size(obj, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(obj, lv_dpx(8), 0);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, int color, int size)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(obj, lsaf_font(LSAF_FONT_SANS, lv_dpx(size)), 0);
    return obj;
}

static void field(lv_obj_t *parent, int index, const char *text)
{
    lv_obj_t *caption = label(parent, names[index], MUTED, 14);
    lv_obj_set_style_margin_top(caption, lv_dpx(10), 0);
    lv_obj_t *obj = fields[index] = lv_textarea_create(parent);
    lv_textarea_set_one_line(obj, index != 3);
    lv_obj_set_width(obj, LV_PCT(100));
    lv_obj_set_style_pad_all(obj, lv_dpx(12), 0);
    lv_obj_set_style_radius(obj, lv_dpx(10), 0);
    lv_obj_set_style_border_width(obj, lv_dpx(1), 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(EDGE), 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(TEAL), LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(obj, lv_color_hex(TEAL), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_text_color(obj, lv_color_hex(INK), 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    if (index == 3) {
        lv_obj_set_style_min_height(obj, lv_dpx(116), 0);
        lv_obj_set_flex_grow(obj, 1);
    }
    if (index == 2) {
        lv_textarea_set_password_mode(obj, true);
        lv_textarea_set_placeholder_text(obj, "Copy and cut are blocked");
    }
    lv_textarea_set_text(obj, text);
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
    if (!lsaf_init_resizable("LSAF - Text editing", 600, 700)) return 1;
    lv_obj_t *root = lv_screen_active();
    lv_obj_set_style_bg_color(root, lv_color_hex(PAPER), 0);
    lv_obj_set_style_text_font(root, lsaf_get_default_font(), 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(root, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(root, false);

    lv_obj_t *form = lv_obj_create(root);
    lv_obj_remove_style_all(form);
    lv_obj_set_size(form, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_max_width(form, lv_dpx(720), 0);
    lv_obj_set_style_max_height(form, lv_dpx(900), 0);
    lv_obj_set_scroll_dir(form, LV_DIR_VER);
    lv_obj_set_style_pad_all(form, lv_dpx(16), 0);
    lv_obj_set_style_pad_row(form, lv_dpx(6), 0);
    lv_obj_set_flex_flow(form, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *head = row(form);
    lv_obj_t *icon = label(head, LSAF_ICON_PENCIL_LINE, TEAL, 24);
    lv_obj_set_style_text_font(icon, lsaf_font(LSAF_FONT_ICONS, lv_dpx(26)), 0);
    lv_obj_t *title = label(head, "Text editing", INK, 22);
    lv_obj_set_flex_grow(title, 1);
    lv_obj_set_style_min_width(title, lv_dpx(128), 0);

    lv_obj_t *history_bar = row(head);
    lv_obj_set_width(history_bar, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(history_bar, LV_FLEX_FLOW_ROW);

    field(form, 0, "Select a word and replace it.");
    field(form, 1, "Xin chào thế giới! Cà phê sữa đá.");
    field(form, 2, "");
    lv_font_glyph_dsc_t emoji;
    field(form, 3, lv_font_get_glyph_dsc(lsaf_get_default_font(), &emoji, 0x1f600, 0)
        ? "Drag across multiple lines.\nTiếng Việt có dấu. 😀 🍎 🚀\nTry copying into another app."
        : "Drag across multiple lines.\nTiếng Việt có dấu.\nTry copying into another app.");

    lv_obj_t *tools = row(form);
    lv_obj_set_style_margin_top(tools, lv_dpx(10), 0);
    /* Wrap clipboard actions in pairs on narrow screens. */
    lv_obj_t *pairs[] = {row(tools), row(tools)};
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_min_width(pairs[i], lv_dpx(140), 0);
        lv_obj_set_flex_grow(pairs[i], 1);
    }
    const char *actions[] = {"Select all", "Copy", "Cut", "Paste",
                             LSAF_ICON_ARROW_U_UP_LEFT, LSAF_ICON_ARROW_U_UP_RIGHT};
    for (uintptr_t i = 0; i < 6; i++) {
        bool history = i >= 4;
        lv_obj_t *button = lv_button_create(history ? history_bar : pairs[i / 2]);
        lv_group_remove_obj(button);
        lv_obj_set_click_focusable(button, false);
        lv_obj_set_size(button, lv_dpx(44), lv_dpx(44));
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_set_style_radius(button, lv_dpx(10), 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(history ? PALE : TEAL), 0);
        if (history) {
            lv_obj_add_state(button, LV_STATE_DISABLED);
            lv_obj_set_style_opa(button, LV_OPA_40, LV_STATE_DISABLED);
            if (i == 4) undo_button = button;
            else redo_button = button;
        } else {
            lv_obj_set_flex_grow(button, 1);
            lv_obj_set_style_min_width(button, lv_dpx(i == 0 ? 74 : 58), 0);
        }
        lv_obj_t *caption = label(button, actions[i], history ? TEAL : WHITE, 14);
        if (history) lv_obj_set_style_text_font(caption, lsaf_font(LSAF_FONT_ICONS, lv_dpx(22)), 0);
        lv_obj_center(caption);
        lv_obj_add_event_cb(button, command, LV_EVENT_CLICKED, (void *)i);
    }
    status = label(form, "", MUTED, 13);
    lv_obj_set_width(status, LV_PCT(100));
    lv_obj_set_style_text_align(status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_margin_top(status, lv_dpx(6), 0);
    lv_group_focus_obj(fields[0]);
    lv_timer_t *timer = lv_timer_create(update_status, 120, NULL);
    lsaf_run();
    lv_timer_delete(timer);
    lsaf_deinit();
    return 0;
}
