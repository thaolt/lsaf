#include "lsaf.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lsaf_init("Hello", 480, 320)) {
        return 1;
    }

    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello from LSAF");
    lv_obj_center(label);

    lsaf_run();
    lsaf_deinit();
    return 0;
}
