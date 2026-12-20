#include "lswf.h"
#include <string.h>

static lv_obj_t *input;
static lv_obj_t *tasks;
static lv_obj_t *notice;

/* Each task owns several widgets. Extend LVGL's heap for this sample only. */
static uint64_t task_pools[8][LV_MEM_SIZE / sizeof(uint64_t)];

static void show_completion(lv_obj_t *button)
{
    bool done = lv_obj_has_state(button, LV_STATE_CHECKED);
    lv_obj_t *mark = lv_obj_get_child(button, 0);
    lv_obj_t *text = lv_obj_get_child(button, 1);
    lv_label_set_text(mark, done ? LV_SYMBOL_OK : LV_SYMBOL_MINUS);
    lv_obj_set_style_text_color(mark, lv_color_hex(done ? 0x20ef30 : 0x888888), 0);
    lv_obj_set_style_text_color(text, lv_color_hex(done ? 0x888888 : 0xffffff), 0);
    lv_obj_set_style_text_decor(text, done ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE, 0);
}

static void toggle_task(lv_event_t *event)
{
    show_completion(lv_event_get_target(event));
}

static void delete_task(lv_event_t *event)
{
    lv_obj_delete_async(lv_event_get_user_data(event));
    lv_label_set_text(notice, "");
    lv_group_focus_obj(input);
}

static lv_obj_t *row_button(lv_obj_t *row, int x, int width)
{
    lv_obj_t *button = lv_button_create(row);
    lv_obj_remove_style_all(button);
    lv_obj_set_pos(button, x, 0);
    lv_obj_set_size(button, width, 40);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x343434), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
    return button;
}

static void create_task(const char *name, bool done)
{
    lv_obj_t *row = lv_obj_create(tasks);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, 680, 40);
    lv_obj_set_scrollable(row, false);

    lv_obj_t *button = row_button(row, 0, 630);
    lv_obj_set_checkable(button, true);
    lv_obj_t *mark = lv_label_create(button);
    lv_obj_align(mark, LV_ALIGN_LEFT_MID, 18, 0);
    lv_obj_t *text = lv_label_create(button);
    lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(text, 560, LV_SIZE_CONTENT);
    lv_label_set_max_lines(text, 1);
    lv_label_set_text(text, name);
    lv_obj_align(text, LV_ALIGN_LEFT_MID, 56, 0);
    if (done) lv_obj_add_state(button, LV_STATE_CHECKED);
    show_completion(button);
    lv_obj_add_event_cb(button, toggle_task, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *remove = row_button(row, 630, 50);
    lv_obj_t *icon = lv_label_create(remove);
    lv_label_set_text(icon, LV_SYMBOL_TRASH);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xf02020), 0);
    lv_obj_center(icon);
    lv_obj_add_event_cb(remove, delete_task, LV_EVENT_CLICKED, row);
    lv_obj_scroll_to_view(row, LV_ANIM_OFF);
}

static void add_task(lv_event_t *event)
{
    (void)event;
    const char *name = lv_textarea_get_text(input);
    name += strspn(name, " \t\r\n");
    if (lv_obj_get_child_count(tasks) >= 100) {
        lv_label_set_text(notice, "List full. Delete a task to add another.");
    } else if (*name) {
        create_task(name, false);
        lv_textarea_set_text(input, "");
    }
    lv_group_focus_obj(input);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lswf_init("LSWF - TODO List", 800, 600)) return 1;
    for (size_t i = 0; i < sizeof(task_pools) / sizeof(task_pools[0]); i++) {
        if (!lv_mem_add_pool(task_pools[i], sizeof(task_pools[i]))) {
            lswf_deinit();
            return 1;
        }
    }

    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x1f1f1f), 0);
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "TODO List");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    input = lv_textarea_create(screen);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_max_length(input, 128);
    lv_textarea_set_placeholder_text(input, "Enter a new task...");
    lv_obj_set_pos(input, 60, 111);
    lv_obj_set_size(input, 564, 42);
    lv_obj_set_style_pad_all(input, 10, 0);
    lv_obj_set_style_bg_color(input, lv_color_hex(0x2d2d2d), 0);
    lv_obj_set_style_border_color(input, lv_color_hex(0x404040), 0);
    lv_obj_set_style_text_color(input, lv_color_white(), 0);
    lv_obj_set_style_text_color(input, lv_color_hex(0x999999), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(input, lv_color_white(), LV_PART_CURSOR | LV_STATE_FOCUSED);
    lv_obj_add_event_cb(input, add_task, LV_EVENT_READY, NULL);

    lv_obj_t *add = lv_button_create(screen);
    lv_obj_set_pos(add, 634, 113);
    lv_obj_set_size(add, 106, 38);
    lv_obj_set_style_bg_color(add, lv_color_hex(0x007bff), 0);
    lv_obj_set_style_radius(add, 12, 0);
    lv_obj_t *label = lv_label_create(add);
    lv_label_set_text(label, "Add Task");
    lv_obj_center(label);
    lv_obj_add_event_cb(add, add_task, LV_EVENT_CLICKED, NULL);

    notice = lv_label_create(screen);
    lv_label_set_text(notice, "");
    lv_obj_set_style_text_color(notice, lv_color_white(), 0);
    lv_obj_set_pos(notice, 60, 166);

    tasks = lv_obj_create(screen);
    lv_obj_remove_style_all(tasks);
    lv_obj_set_pos(tasks, 60, 208);
    lv_obj_set_size(tasks, 680, 360);
    lv_obj_set_scroll_dir(tasks, LV_DIR_VER);
    lv_obj_set_flex_flow(tasks, LV_FLEX_FLOW_COLUMN);
    create_task("Buy milk", false);
    create_task("Buy groceries", false);
    create_task("Call mom", true);
    lv_group_focus_obj(input);

    lswf_run();
    lswf_deinit();
    return 0;
}
