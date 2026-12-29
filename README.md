# LSAF · Little Simple Application Framework

LSAF is a small C framework for building desktop, Android and iOS applications with LVGL widgets
and SDL3 windows. You create widgets with the LVGL API. LSAF opens windows,
routes mouse and keyboard input, runs LVGL timers, and presents each frame.

## Run your first sample

From the repository root, initialize the pinned dependencies once.

```sh
git submodule update --init --recursive
```

Desktop builds compile LVGL from `lvgl/src` and use `pkg-config` to find the
installed SDL3 development package for the target platform. The `SDL/`
submodule supplies SDL3 for Android and iOS builds and the Android Java sources.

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

The build places all nine 64-bit executables in `build/win32/`. To run a
sample on Windows, copy its `.exe` and the accompanying DLLs together
(`SDL3.dll` and, when supplied by MinGW, `libwinpthread-1.dll`).

### Android from Linux

The login, calculator, font and text editing samples build as separate debug APKs for ARM64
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

Each run target installs and opens one app. APKs go to `build/android/`.
The build uses `build/android/debug.keystore`, which the clean targets preserve.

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

### iOS from macOS

All samples except multi_window build as separate apps for iOS 15.0 or later.
Install Xcode with an iOS simulator runtime. SDL3 is built from the pinned
submodule, so Homebrew packages and the Metal Toolchain component are not needed.

```sh
xcrun simctl list devices available
xcrun simctl boot "iPhone 17"       # any listed device
open -a Simulator
make -f Makefile.ios -j8
make -f Makefile.ios -j8 run-calculator_sample
```

Run targets use the booted simulator. Set `IOS_DEVICE` to a device UDID if
several are booted. Apps are written to `build/ios/iphonesimulator/`. The
bundle ID is `APP_ID` with underscores replaced by hyphens.

For a physical device, enable Developer Mode on it and provide a signing
identity and a development provisioning profile that covers the bundle ID
and the device. Free and paid Apple developer teams both issue them.

```sh
security find-identity -v -p codesigning
xcrun devicectl list devices
make -f Makefile.ios -j8 run-login_sample IOS_SDK=iphoneos \
    IOS_IDENTITY="Apple Development: Your Name (TEAMID)" \
    IOS_PROFILE=path/to/profile.mobileprovision IOS_DEVICE=device-udid
```

Without `IOS_IDENTITY`, a device build is signed ad hoc. It checks that the
code compiles and links, but cannot be installed. After changing the identity
or profile, run `make -f Makefile.ios clean` or remove the `.app` directory.

- Windows fill the screen and only one can be open. Layouts stay inside the
  safe area, clear of the status bar, notch and home indicator.
- `lsaf_init` scales a fixed layout to fit and picks portrait or landscape
  from its aspect ratio. `lsaf_init_resizable` follows device rotation.
- LSAF supplies the UIKit entry point. Keep `int main(int argc, char **argv)`,
  include `lsaf.h` in that file and do not include `SDL3/SDL_main.h` yourself.
- Put per-app iOS compiler flags in `APP_IOS_CFLAGS`.
- The build creates no app icon or archive for App Store submission.

## Web (WebAssembly)

Install and activate the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html),
then source `emsdk_env.sh` or set `EMSDK := /path/to/emsdk` in `local.mk`.
The first build downloads Emscripten's SDL 3.4 port. pkg-config is not used.

```sh
make -j8 web                                # all samples except multi_window
make -j8 PLATFORM=web run-textedit_sample   # serve with emrun and open a browser
make PLATFORM=web clean
```

An application directory uses `make -j8 web` and `make -j8 web-run`. Each build
writes `.html`, `.js` and `.wasm` files to `build/web/`. Publish all three over
HTTPS or localhost. Opening the file from disk does not work.

- **Storage.** Files below `SDL_GetPrefPath(NULL, APP_NAME)` are kept in
  IndexedDB for that origin, including the port. The directory name must match
  `APP_NAME`; other paths are lost on reload. Writes reach IndexedDB shortly
  after a file is closed, renamed or deleted, not at `fsync`. Browsers can
  evict or clear site data, so offer an export. A second tab is refused.
  After a critical write, flush application buffers or commit the transaction,
  then call `lsaf_web_sync_storage()` under `#ifdef __EMSCRIPTEN__`. It yields
  the main thread until IndexedDB finishes. On false, keep the tab open and
  treat the change as unsaved. The banner lets the user retry without reloading.
  Closing or killing a tab before completion can lose pending writes.
- **Windows.** One window. `lsaf_window_create()` returns NULL for a second.
- **Files.** `SDL_ShowOpenFileDialog` and `SDL_ShowSaveFileDialog` work for a
  single file, shortly after a click or key press. Imports above 64 MiB return
  a NULL file list before the browser reads the file. A save callback must write
  the file before returning; it is then downloaded.
- **Text.** A hidden input supplies IME composition and browser paste
  (Ctrl/Cmd+V). The Paste menu command only sees text copied or pasted within
  the application. Touch keyboards depend on the browser.
- **Loop.** `lsaf_run()` relies on Asyncify. The application is not an offline
  web app: there is no service worker, so loading the page needs the server.

## Create an application

After setting up the dependencies above, run these commands from the LSAF
checkout to create a sibling directory and launch a small window.

```sh
./tools/lsaf new ../hello
cd ../hello
make -j8 run
```

The generator copies [the basic template](templates/basic) and records this
checkout's absolute path in an ignored `local.mk`. It refuses to overwrite an
existing directory. Use a name starting with a letter and containing only
letters, digits and underscores. Use paths without spaces for Make and the NDK.

Edit `src/main.c` to build the UI. In `app.mk`, set the executable name
(`APP_NAME`), Android label (`APP_TITLE`), package ID (`APP_ID`), version
name (`APP_VERSION`) and C source list (`APP_SOURCES`). The template picks
up all C files directly under `src/`. The desktop window title comes from
`lsaf_init()`.

On another machine, initialize the framework submodules and set
`LSAF_DIR := /path/to/lsaf` in the app's `local.mk`, or place the checkout
at `vendor/lsaf` in the app. You can also pass `LSAF_DIR` on the command line.

| Command in the app directory | Result |
| --- | --- |
| `make -j8` | Build in `build/linux/` or `build/macos/` on the host |
| `make -j8 run` | Build and launch the native application |
| `make -j8 windows` | Cross-compile into `build/windows/` with MinGW-w64 |
| `make -j8 android` | Build a debug APK in `build/android/` |
| `make -j8 android-run` | Build, install and launch the app via ADB |
| `make -j8 PLATFORM=android clean` | Clean Android outputs and keep the signing key |
| `make -j8 ios` | Build a simulator app in `build/ios/iphonesimulator/` |
| `make -j8 ios-run` | Build, install and launch on the booted simulator |
| `make PLATFORM=ios clean` | Clean iOS outputs |

Use a separate Make invocation for each platform. The shared entry point
is [mk/lsaf.mk](mk/lsaf.mk). Packaging files live in [platform/android](platform/android)
and [platform/ios](platform/ios).
The root Makefiles keep the original sample target names and output paths.

## Explore the samples

Each sample has its own Makefile and app.mk. Try `make -C samples/calculator -j8 run`
to build and launch one independently. On Linux, use its target name with
`make -j8` and run the matching executable in `build/`.

| Target and source | What to try |
| --- | --- |
| [sample](samples/button/src/main.c) | Change a button label from a click callback. |
| [login_sample](samples/login/src/main.c) | Move between fields with Tab and Shift-Tab, compose text, and enter a masked password. The form checks for nonempty fields locally. |
| [multi_window_sample](samples/multi_window/src/main.c) | Type in two independent windows, close either one, then quit from the main window. |
| [calculator_sample](samples/calculator/src/main.c) | Enter arithmetic expressions with the mouse, keyboard, or numeric keypad. |
| [todo_sample](samples/todo/src/main.c) | Add tasks with Enter or Add Task, click a task to toggle completion, and use the trash icon to delete it. Tasks last for the session. |
| [textedit_sample](samples/textedit/src/main.c) | Drag to select, replace Vietnamese text, and try clipboard actions across fields. |
| [icon_sample](samples/icon/src/main.c) | Search Phosphor Regular by name, alias, macro or codepoint. Select a tile and copy its C macro. |
| [font_sample](samples/font/src/main.c) | Switch between Noto Sans and Mono. Check Vietnamese accents, LVGL symbols and emoji. |
| [widget_sample](samples/widget/src/main.c) | Pause and resume a live chart and compare frame rate, LVGL draw time, and SDL presentation time. |

To build all nine on Linux:

```sh
make -j8 sample widget_sample login_sample multi_window_sample calculator_sample todo_sample font_sample textedit_sample icon_sample
```

## Write a window in C

The [public header](include/lsaf.h) includes LVGL. After `lsaf_init()` succeeds,
the first window has an active screen ready for widgets. To try this example
with the existing build, use it as the contents of `samples/button/src/main.c` and
rebuild the `sample` target.

```c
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
```

### Work with multiple windows

Each window owns an LVGL display and a keyboard focus group. Creating a window
makes it current, so `lv_screen_active()` refers to its screen. Insert this
block before `lsaf_run()` in the example above to open a second window.

```c
lsaf_window_t *main_window = lsaf_window_get_main();
lsaf_window_t *second = lsaf_window_create("Notes", 360, 240);
if (second) {
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_obj_center(field);
    lsaf_window_make_current(main_window);
}
```

- `lsaf_window_get_current()` returns the window associated with LVGL's
  default display. Input callbacks run in the receiving window's context.
- `lsaf_window_get_display(window)` gives access to the LVGL display.
  Use `lsaf_window_set_title(window, title)` to change the title.
- `lsaf_window_destroy(window)` schedules destruction after the current event
  pass. Stop using the handle once you request closure. If the main window
  closes while others remain, `lsaf_window_get_main()` returns `NULL`.
- Closing the last window ends the event loop by default. Call
  `lsaf_set_quit_on_last_window(false)` to keep it running without windows.
  A callback can call `lsaf_quit()` to end the loop.

## Icons

`lsaf.h` includes [lsaf_icons.h](include/lsaf_icons.h). Its UTF-8 string macros
cover 1,512 distinct Phosphor Regular glyphs and 18 alternative names.
Both bundled text families support mixed labels.

```c
lv_obj_t *caption = lv_label_create(parent);
lv_label_set_text(caption, LSAF_ICON_SHOPPING_CART "  Giỏ hàng");

lv_obj_t *icon = lv_label_create(parent);
lv_obj_set_style_text_font(icon, lsaf_font(LSAF_FONT_ICONS, lv_dpx(32)), 0);
lv_label_set_text(icon, LSAF_ICON_CASH_REGISTER);
```

Run `make -j8 run-icon_sample` to browse the catalog. Try `cash register`,
`LSAF_ICON_CASH_REGISTER` or `U+ED80`. Select an icon to see its canonical
macro and use the copy button to put the name on the clipboard.
Custom fonts need their own fallback configuration.

## Fonts

LSAF sets the shared LVGL default theme to **Noto Sans Regular, 15 px**.
Noto Sans Mono is available at the same sizes. Both use LVGL's Montserrat
fonts for symbols, followed by Phosphor Regular for icons and the selected emoji
font. Apps that need Japanese can supply their own font.

Choose an emoji fallback at build time. Only the selected [font and license](assets/fonts/)
are embedded. Switching modes requires no clean build.

| Make option | Fallback | Approximate font size |
| --- | --- | --- |
| `EMOJI=mono` (default) | Noto Emoji Regular in the text color | 868 KiB |
| `EMOJI=color` | Twemoji Mozilla 0.7.0 with its original palette | 1.41 MiB |
| `EMOJI=none` | No bundled emoji | 0 |

Run `make -j8 EMOJI=color run-font_sample` or build the Android editor with
`make -f Makefile.android -j8 EMOJI=color textedit_sample`.
The color provider uses Tiny TTF to rasterize the bundled COLRv0 layers and
composites them on demand. It caches up to 48 images across all font sizes
with a 1 MiB pixel budget, separate from the renderer texture cache.

Both fonts support individual emoji such as 😀, 🍎 and 🚀. Coverage differs by
font. Flags, skin tones and joined sequences may appear as separate glyphs or
boxes. The setting only affects rendering. UTF-8 text editing still works.

LVGL's Tiny TTF draws glyphs on demand. LSAF uses the C
allocator for LVGL so that glyph caches can grow beyond the fixed 64 KiB pool.

```sh
make -j8 run-font_sample
# Or build and launch on an authorized Android device
make -f Makefile.android -j8 run-font_sample
```

Use the font API on the UI thread after `lsaf_init()` and before
`lsaf_deinit()`. This example assumes an existing LVGL label.

```c
const lv_font_t *mono = lsaf_font(LSAF_FONT_MONO, 16);
if (mono) lv_obj_set_style_text_font(label, mono, 0);

const lv_font_t *body = lsaf_font(LSAF_FONT_SANS, 18);
if (body) lsaf_set_default_font(body);
```

- `lsaf_font(family, pixels)` caches sizes 1–256 and returns NULL on failure.
  LSAF owns the returned fonts until shutdown. Do not resize or free them.
- `lsaf_get_default_font()` returns the current LSAF default. Use it for custom
  drawing. LVGL's compile-time `LV_FONT_DEFAULT` remains the bitmap font.
- `lsaf_set_default_font(font)` updates inherited styles in existing and new
  windows using the LVGL default theme. Pass NULL to reset. A custom LVGL
  font must remain alive while in use and supply its own fallbacks.
  Explicit widget styles take precedence.

Use precomposed UTF-8 (NFC) for Vietnamese. Tiny TTF does not normalize
input or provide full shaping for combining sequences.

## Image and font caches

The SDL3 draw unit treats in-memory images as mutable by default. For a
stable image, set `LSAF_IMAGE_CACHEABLE` in its descriptor's `header.flags`
before first use. This reserves LVGL's `LV_IMAGE_FLAGS_USER8` bit. Each
window can then reuse the uploaded texture until the image changes.

For a cached image, invalidate the descriptor before editing its pixels,
replacing its buffer or freeing it. For example, with a writable pixel array
and an image widget that already uses the descriptor:

```c
lsaf_image_invalidate(&photo);
pixels[index] = new_pixel;
lv_obj_invalidate(photo_widget);
```

Call `lsaf_font_invalidate(font)` before changing or destroying a custom
font. Remove all widget and style references before freeing a resource.
LSAF-managed fonts need no manual cleanup. Use
`lsaf_renderer_clear_caches(window)` to release one window's renderer caches.
These functions run on the UI thread outside drawing callbacks. Invalidation
and widget redraw are separate. See the [cache policy](docs/sdl3-renderer.md#resource-lifetime).

## Date picker

Create a date field in the current window. Clicking the calendar icon or
date opens a modal month grid. Selecting a day or Today sends
`LV_EVENT_VALUE_CHANGED` to the field. Cancel, Escape, Android Back and a
click outside the dialog preserve the previous value.

```c
static void date_changed(lv_event_t *event)
{
    lv_obj_t *field = lv_event_get_current_target_obj(event);
    lv_calendar_date_t date = lsaf_date_picker_get(field);
    lv_label_set_text_fmt(lv_event_get_user_data(event), "%04d-%02d-%02d",
                          date.year, date.month, date.day);
}

static void add_date_filter(lv_obj_t *column)
{
    lv_obj_t *field = lsaf_date_picker_create(column, NULL);
    lv_obj_t *result = lv_label_create(column);
    lv_label_set_text(result, "");
    lv_obj_add_event_cb(field, date_changed, LV_EVENT_VALUE_CHANGED, result);
}
```

The field starts at the local date and displays DD/MM/YYYY. Pass a static
`lsaf_date_labels_t` instead of NULL to localize the controls and weekday
names (Sunday first). Call `lsaf_date_picker_set(field, date)` to update
silently. Invalid dates return false. An all-zero date clears the field.

## Rendering and text input

LVGL draws through an SDL3 draw unit, which turns drawing into SDL_Renderer
commands on textures. SDL chooses the backend at runtime: a GPU API when one
works, and SDL's software renderer otherwise. Applications need no source
changes, and the startup log identifies the renderer.

To force a backend, set `SDL_RENDER_DRIVER`, for example on Linux:

```sh
./build/widget_sample
SDL_RENDER_DRIVER=software ./build/widget_sample
```

See [SDL3 draw unit](docs/sdl3-renderer.md) for supported
operations, limitations, verification status and benchmarks.

Focused LVGL text areas receive committed UTF-8 text through SDL3. LSAF
displays temporary composition text separately and reports the caret position
so the desktop input method can place its candidate window. If characters
appear as boxes, check whether the field's LVGL font includes those glyphs.

## Text selection and clipboard

LSAF enables drag selection on the first pointer press in an ordinary LVGL
textarea. Keyboard commands apply to the focused textarea in the receiving
window. Select text by dragging, then type or paste to replace it.
Backspace and Delete erase the selection. Escape cancels composition first,
then clears selection. Left and Right collapse a selection to either end.

Hold Shift while moving the caret to extend the selection. Up and Down retain
the preferred horizontal position across short lines. Home and End move to
the edges of the current visual line.

| Action | Linux and Windows | macOS |
| --- | --- | --- |
| Move by word | Ctrl+Left/Right | Option+Left/Right |
| Delete by word | Ctrl+Backspace/Delete | Option+Backspace/Delete |
| Move to document start or end | Ctrl+Home/End | Cmd+Up/Down |
| Move to line start or end | Home/End | Cmd+Left/Right |

Click a field to focus it, then drag to select text. Holding the left mouse
button and moving across another field leaves focus where it was.
Double-click a word or triple-click a line, then drag to extend by whole
words or lines. Shift+click extends from the current anchor. Drag beyond
the field to scroll.

Ordinary textareas get a **Cut, Copy, Paste, Select all** menu automatically.
Right-click on desktop to keep the selection or place the caret when
nothing is selected. On Android and iOS, long-press a word to select it and open
the toolbar. Tap to focus a field and place the caret. A swipe can scroll
without focusing a field, opening the keyboard or selecting text, even if
it crosses another field. Move either blue handle to adjust the range. The toolbar hides while dragging and returns on release.
Long-press inside a selection to keep it. Tap outside the menu
or press Escape to dismiss it. Unavailable commands are hidden on touch
screens and dimmed in the desktop menu.

Word movement groups letters, digits and underscores, including Vietnamese
letters. It uses simple character classes and treats passwords as a single
word. Languages requiring dictionary-based word breaks may select larger runs.

| Action | Linux and Windows | macOS | Toolbar API |
| --- | --- | --- | --- |
| Select all | Ctrl+A | Cmd+A | `lsaf_textedit_select_all(field)` |
| Copy | Ctrl+C | Cmd+C | `lsaf_textedit_copy(field)` |
| Cut | Ctrl+X | Cmd+X | `lsaf_textedit_cut(field)` |
| Paste | Ctrl+V | Cmd+V | `lsaf_textedit_paste(field)` |
| Undo | Ctrl+Z | Cmd+Z | `lsaf_textedit_undo(field)` |
| Redo | Ctrl+Y or Ctrl+Shift+Z | Cmd+Shift+Z | `lsaf_textedit_redo(field)` |

Undo restores the text, caret and selection for the focused field. Consecutive
typing or deletion within 800 ms groups into one step. Cut, paste and IME
commits with a composition preview are separate steps. A new edit clears redo.
Use `lsaf_textedit_can_undo(field)` and `lsaf_textedit_can_redo(field)` to
enable toolbar buttons, as shown in `textedit_sample`.

History lives in memory for the lifetime of each field, up to 32 edits and
256 KiB of UTF-8 snapshots. A single edit over that budget clears history.
Password fields skip history. Setting text directly through LVGL resets it.

The clipboard functions return a boolean. Password fields block copy and cut.
Pasting into a single-line field removes line breaks. Multiline fields use LF.
Caret movement, deletion and selection use Unicode 18 extended grapheme
clusters. For example, a Vietnamese letter with separately encoded tone marks
takes one Backspace. LVGL offsets, length limits and the sample counters still
use code points. Editing preserves the original UTF-8 encoding. Displaying
emoji and complex scripts depends on the font and renderer. The sample's buttons demonstrate how to keep focus on the field
while invoking these commands. LSAF draws the menu with LVGL.

```sh
make -j8 run-textedit_sample
make -j8 test-textedit
```

The desktop regression test uses SDL's offscreen driver with its own clipboard
and simulated pointer, keyboard and IME events. It checks focus, selection,
Unicode editing, clipboard commands and undo history. Native input methods
still need testing on each target desktop.

Run the editing benchmark with `make -j8 bench-textedit`. It measures
grapheme lookup, arrow movement and an insert/undo pair on Vietnamese and
English text. Times exclude presentation and native IME latency. The final
line reports the change in SDL's allocation count after creating, editing
and deleting 100 fields. This check covers SDL allocations only.

Use `make -j8 -f Makefile.win32 test-textedit bench-textedit` for Windows
binaries under Wine or `make -j8 -f Makefile.macos test-textedit bench-textedit`
on macOS. If Wine's DXVK fails to initialize in a virtual display, prefix
the test command with `WINEDLLOVERRIDES="dxgi,d3d11=d"` to disable those
libraries for the test process.

The checked-in [grapheme table](src/textedit/grapheme_data.h) uses the
[Unicode License](src/textedit/UNICODE-LICENSE.txt). Applications need no
extra dependencies. To regenerate the table or run the optional Unicode
conformance suite, use the Unicode 18.0.0 character database.

```sh
UCD=/usr/share/unicode/ucd
python3 tools/generate-graphemes.py "$UCD" > src/textedit/grapheme_data.h
make -j8 test-graphemes UCD="$UCD"
```
