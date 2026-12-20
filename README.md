# LSWF · Little Simple Widget Framework

LSWF is a small C framework for building desktop applications with LVGL widgets
and SDL3 windows. You create widgets with the LVGL API. LSWF opens windows,
routes mouse and keyboard input, runs LVGL timers, and presents each frame.

## Run your first sample

From the repository root, initialize the pinned dependencies once.

```sh
git submodule update --init --recursive
```

The Makefiles compile LVGL from `lvgl/src` and use `pkg-config` to find the
installed SDL3 development package for the target platform. The `SDL/`
submodule provides source code for reference.

### Linux

Install a C compiler, GNU Make, pkg-config, and SDL3 development headers.
On Fedora, run the following commands to install them and launch the button sample.

```sh
sudo dnf install gcc make pkgconf-pkg-config SDL3-devel
make -j8 sample
./build/sample
```

Click **Click me** to change the label to **Clicked!**. Close the window to exit.

### Windows from Fedora

Cross-compile with MinGW-w64 and run the calculator under Wine.

```sh
sudo dnf install mingw64-gcc mingw64-SDL3 wine
make -f Makefile.win32 -j8
make -f Makefile.win32 -j8 run-calculator_sample
```

The build places all six 64-bit executables in `build-win32/`. To run a
sample on Windows, copy its `.exe` and the accompanying `SDL3.dll` together.

### Android from Linux

The login and calculator samples build as separate debug APKs for ARM64
and x86-64 devices running Android 7.0 or later. Install a JDK (17 or newer),
GNU Make, zip, Android SDK Platform 36, Build Tools 36.0.0, Platform Tools,
and the Android NDK. This build compiles SDL3 and its Java activity from
the pinned SDL submodule. Set `ANDROID_HOME` if the SDK is outside
`~/Android/Sdk`. Set `NDK` to select a specific NDK installation.

Enable USB or wireless debugging and authorize the computer on your device.
Use `ANDROID_SERIAL` to select a device if ADB lists more than one.

```sh
make -f Makefile.android -j8
adb devices
make -f Makefile.android -j8 run-login_sample
make -f Makefile.android -j8 run-calculator_sample
```

Each run target installs and opens one app. APKs and the local debug
signing key live in `build/android/`. Use `make -f Makefile.android clean`
to retain the key. The Linux `make clean` removes the entire build directory,
so set `KEYSTORE` to a persistent debug keystore if you need to preserve
the signing identity across Linux clean builds.

### macOS

Install the Xcode Command Line Tools with `xcode-select --install` if needed.
Then use Homebrew to install the dependencies and build the samples.

```sh
brew install sdl3 pkgconf
make -f Makefile.macos -j8
make -f Makefile.macos -j8 run-calculator_sample
```

The macOS build writes to `build/macos/`. Use `gmake` if that is the name
of GNU Make on your system.

## Explore the samples

Each sample is a standalone C program. On Linux, use its target name with
`make -j8` and run the matching executable in `build/`.

| Target and source | What to try |
| --- | --- |
| [sample](samples/sample.c) | Change a button label from a click callback. |
| [login_sample](samples/login_sample.c) | Move between fields with Tab and Shift-Tab, compose text, and enter a masked password. The form checks for nonempty fields locally. |
| [multi_window_sample](samples/multi_window_sample.c) | Type in two independent windows, close either one, then quit from the main window. |
| [calculator_sample](samples/calculator_sample.c) | Enter arithmetic expressions with the mouse, keyboard, or numeric keypad. |
| [todo_sample](samples/todo_sample.c) | Add tasks with Enter or Add Task, click a task to toggle completion, and use the trash icon to delete it. Tasks last for the session. |
| [widget_sample](samples/widget_sample.c) | Pause and resume a live chart and compare frame rate, LVGL draw time, and SDL presentation time. |

To build all six on Linux:

```sh
make -j8 sample widget_sample login_sample multi_window_sample calculator_sample todo_sample
```

## Write a window in C

The [public header](include/lswf.h) includes LVGL. After `lswf_init()` succeeds,
the first window has an active screen ready for widgets. To try this example
with the existing build, use it as the contents of `samples/sample.c` and
rebuild the `sample` target.

```c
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
```

### Work with multiple windows

Each window owns an LVGL display and a keyboard focus group. Creating a window
makes it current, so `lv_screen_active()` refers to its screen. Insert this
block before `lswf_run()` in the example above to open a second window.

```c
lswf_window_t *main_window = lswf_window_get_main();
lswf_window_t *second = lswf_window_create("Notes", 360, 240);
if (second) {
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_obj_center(field);
    lswf_window_make_current(main_window);
}
```

- `lswf_window_get_current()` returns the window associated with LVGL's
  default display. Input callbacks run in the receiving window's context.
- `lswf_window_get_display(window)` gives access to the LVGL display.
  Use `lswf_window_set_title(window, title)` to change the title.
- `lswf_window_destroy(window)` schedules destruction after the current event
  pass. Stop using the handle once you request closure. If the main window
  closes while others remain, `lswf_window_get_main()` returns `NULL`.
- Closing the last window ends the event loop by default. Call
  `lswf_set_quit_on_last_window(false)` to keep it running without windows.
  A callback can call `lswf_quit()` to end the loop.

## Rendering and text input

LVGL draws into a CPU framebuffer. SDL3 uploads the pixels to a texture and
chooses a presentation backend. The startup log identifies the renderer.
To compare the default backend with software presentation on Linux, run:

```sh
./build/widget_sample
SDL_RENDER_DRIVER=software ./build/widget_sample
```

Focused LVGL text areas receive committed UTF-8 text through SDL3. LSWF
displays temporary composition text separately and reports the caret position
so the desktop input method can place its candidate window. If characters
appear as boxes, check whether the field's LVGL font includes those glyphs.
