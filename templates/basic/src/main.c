#include "lswf.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lswf_init("Hello", 480, 320)) {
        return 1;
    }

    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello from LSWF");
    lv_obj_center(label);

    lswf_run();
    lswf_deinit();
    return 0;
}
