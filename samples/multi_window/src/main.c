#include "lsaf.h"

static void close_window(lv_event_t *event)
{
    lsaf_window_destroy(lv_event_get_user_data(event));
}

static void quit_app(lv_event_t *event)
{
    (void)event;
    lsaf_quit();
}

static void open_secondary(const char *title, const char *heading)
{
    lsaf_window_t *window = lsaf_window_create(title, 360, 240);
    if (!window) return;

    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, heading);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 20);

    lv_obj_t *field = lv_textarea_create(screen);
    lv_textarea_set_one_line(field, true);
    lv_textarea_set_placeholder_text(field, "Type here");
    lv_obj_set_size(field, 280, 44);
    lv_obj_align(field, LV_ALIGN_CENTER, 0, -10);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 140, 40);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_t *button_label = lv_label_create(button);
    lv_label_set_text(button_label, "Close");
    lv_obj_center(button_label);
    lv_obj_add_event_cb(button, close_window, LV_EVENT_CLICKED, window);

    lv_group_focus_obj(field);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lsaf_init("LSAF - Main", 480, 320)) {
        return 1;
    }

    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, "Main window");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 40);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 140, 40);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_t *button_label = lv_label_create(button);
    lv_label_set_text(button_label, "Quit");
    lv_obj_center(button_label);
    lv_obj_add_event_cb(button, quit_app, LV_EVENT_CLICKED, NULL);

    open_secondary("LSAF - Window 2", "Window 2");
    open_secondary("LSAF - Window 3", "Window 3");

    lsaf_run();
    lsaf_deinit();
    return 0;
}
