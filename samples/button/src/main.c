#include "lswf.h"

static void clicked(lv_event_t *event)
{
    lv_obj_t *label = lv_event_get_user_data(event);
    lv_label_set_text(label, "Clicked!");
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lswf_init("LSWF", 480, 320)) {
        return 1;
    }

    lv_obj_t *button = lv_button_create(lv_screen_active());
    lv_obj_set_size(button, 120, 48);
    lv_obj_center(button);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Click me");
    lv_obj_center(label);
    lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, label);

    lswf_run();
    lswf_deinit();
    return 0;
}
