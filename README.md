LSWF
====
Little Simple Widget Framework

Quick start
-----------

    make sample              # single window
    make multi_window_sample # several windows

Single window:

    #include "lswf.h"

    int main(void)
    {
        if (!lswf_init("My app", 480, 320)) return 1;
        lv_obj_t *label = lv_label_create(lv_screen_active());
        lv_label_set_text(label, "Hello");
        lswf_run();
        lswf_deinit();
        return 0;
    }

Multiple windows:

    lswf_window_t *second = lswf_window_create("Second", 360, 240);
    lv_obj_t *label = lv_label_create(lv_screen_active()); /* goes to "Second" */
    lv_label_set_text(label, "Window 2");
    lswf_window_make_current(second); /* switch new widgets back to it later */

Windows
-------

- `lswf_window_create()` opens a window and makes it current, so new widgets go
  to it.
- `lswf_window_make_current()` switches new widgets to another window.
- `lswf_window_get_display()` returns the window's `lv_display_t`.
- `lswf_window_destroy()` closes a window after the current event pass.
- `lswf_set_quit_on_last_window(false)` keeps `lswf_run()` going with no
  windows. Call `lswf_quit()` to stop it.
- Each window has its own pointer and keyboard input and its own Tab order.

Rendering uses an SDL renderer, so SDL picks the backend. Set
`SDL_RENDER_DRIVER` to force one.
