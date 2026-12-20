#include "lsaf.h"

static lv_obj_t *username;
static lv_obj_t *password;
static lv_obj_t *status;

static void submit(lv_event_t *event)
{
    (void)event;
    if (*lv_textarea_get_text(username) && *lv_textarea_get_text(password)) {
        lv_label_set_text(status, "Form submitted.");
    } else {
        lv_label_set_text(status, "Enter your username and password.");
    }
}

static void focus_password(lv_event_t *event)
{
    (void)event;
    lv_group_focus_obj(password);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

#ifdef LOGIN_PORTRAIT
    /* Leave room below the form for the on-screen keyboard. */
    const int width = 360;
    const int height = 640;
#else
    const int width = 480;
    const int height = 360;
#endif
    if (!lsaf_init("LSAF - Login", width, height)) {
        return 1;
    }

    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Sign in");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 24);

    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, "Username");
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, (width - 320) / 2, 66);

    username = lv_textarea_create(screen);
    lv_textarea_set_one_line(username, true);
    lv_textarea_set_placeholder_text(username, "Enter username");
    lv_obj_set_size(username, 320, 48);
    lv_obj_align(username, LV_ALIGN_TOP_MID, 0, 88);

    label = lv_label_create(screen);
    lv_label_set_text(label, "Password");
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, (width - 320) / 2, 151);

    password = lv_textarea_create(screen);
    lv_textarea_set_one_line(password, true);
    lv_textarea_set_password_mode(password, true);
    lv_textarea_set_placeholder_text(password, "Enter password");
    lv_obj_set_size(password, 320, 48);
    lv_obj_align(password, LV_ALIGN_TOP_MID, 0, 173);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 320, 45);
    lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 242);
    lv_obj_t *button_label = lv_label_create(button);
    lv_label_set_text(button_label, "Sign in");
    lv_obj_center(button_label);

    status = lv_label_create(screen);
    lv_label_set_text(status, "");
    lv_obj_align(status, LV_ALIGN_TOP_MID, 0, 305);

    lv_obj_add_event_cb(username, focus_password, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(password, submit, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(button, submit, LV_EVENT_CLICKED, NULL);
    lv_group_focus_obj(username);

    lsaf_run();
    lsaf_deinit();
    return 0;
}
