# LSAF — Little Simple Application Framework

LSAF is a C adapter between LVGL widgets and SDL3 desktop windows. LVGL draws
into a CPU framebuffer. SDL3 presents it through a renderer that may use the GPU.

## Working agreements

- Keep changes scoped to the request. For a review, report findings with file
  and line references and leave the working tree alone. Commit only on request.
- Check `git status --short` before editing. Preserve unrelated and untracked work.
- Treat `lvgl/` and `SDL/` as vendor submodules. Keep fixes in LSAF and preserve
  both pinned revisions unless the user requests a dependency update.
- Use GNU Make with 8 parallel jobs. Keep generated files under the build
  directories. Keep sample-specific behavior in `samples/`.
- Follow the existing C style and use the public LVGL and SDL3 APIs. Check the
  pinned LVGL headers and the installed SDL3 version when APIs differ.

## Where changes belong

| File | Responsibility |
| --- | --- |
| `include/lsaf.h` | Public API, opaque window handles and lifetime rules |
| `src/sdl_driver.h` | Private window state and driver interfaces |
| `src/lsaf_font.c`, `src/font_data.S` | Tiny TTF cache, default theme and bundled font data |
| `src/lsaf.c` | Initialization, SDL event dispatch, LVGL timers and shutdown |
| `src/lsaf_window.c` | Window ownership, current context and deferred destruction |
| `src/sdl_display.c` | Framebuffer, texture upload and presentation |
| `src/draw_sdl3/` | SDL_Renderer draw unit used for all drawing, independent of LSAF. See `docs/sdl3-renderer.md` |
| `src/sdl_mouse.c`, `src/sdl_keyboard.c` | Pointer input, keyboard navigation and focus |
| `src/sdl_clipboard.c` | SDL clipboard availability, copy and paste |
| `src/textedit/textedit.h` | Private editor interfaces and shared selection types |
| `src/textedit/textedit.c` | Editing commands, filters, cut, deletion and replacement |
| `src/textedit/selection.c` | Selection ranges, pointer gestures and touch handles |
| `src/textedit/navigation.c` | Keyboard navigation and visual line boundaries |
| `src/textedit/utf8.c` | UTF-8 traversal, character classes and word boundaries |
| `src/textedit/grapheme.c`, `grapheme_data.h` | Unicode grapheme boundaries and generated property ranges |
| `src/textedit/history.c` | Per-field undo and redo |
| `src/textedit/context_menu.c` | Desktop and touch editing menus |
| `src/sdl_ime.c` | Composition preview, caret geometry and native text input |
| `src/lsaf_ios.c`, `mk/ios.mk`, `platform/ios/` | UIKit entry point, app bundle build, signing and `Info.plist` |
| `src/lsaf_web.c`, `platform/web/` | Browser text input, clipboard, file dialogs, storage and page shell |

Desktop, Android and iOS share `mk/sources.mk` for C files in `src/` and
`src/textedit/`. Keep application code independent of private driver headers. When adding a
source file or sample, update the source lists, targets, dependency includes
and cleanup rules in every applicable Makefile. Keep LVGL configuration flags
consistent between the framework, LVGL and sample objects.

## Behavior to preserve

- Route input by SDL window ID. During callbacks, the LVGL default display
  and focus group must belong to the same window. Cover timer-driven mouse
  reads too. Preserve an explicit window switch made inside a callback.
- Window destruction is deferred. Stop delivering input when closing starts.
  Restore both defaults to a surviving window and invalidate closed handles.
  The main window and current window can differ.
- LSAF controls exit on last close. With that option disabled, the loop must
  keep running until an explicit quit. Keep explicit SDL quit events working.
- Text fields receive committed UTF-8 through `SDL_EVENT_TEXT_INPUT`. Keep
  `SDL_EVENT_TEXT_EDITING` previews separate, mask passwords and report the
  caret in window coordinates. Avoid inserting keypad characters twice.
- Always signal `lv_display_flush_ready()` when a flush completes. The current
  driver uploads a full frame. Partial rendering would require matching changes
  to the upload rectangle and pitch.

## Build and run

Run commands from the repository root. On a fresh checkout with missing
submodules, run `git submodule update --init --recursive`. Builds compile
`lvgl/src` and use the target platform's installed SDL3 via pkg-config.

### Linux

Use a C compiler, GNU Make, pkg-config and SDL3 development headers.
Plain `make` builds the button sample. To build all eight and run one:

```sh
pkg-config --modversion sdl3
make -j8 sample widget_sample login_sample multi_window_sample calculator_sample todo_sample font_sample textedit_sample
./build/calculator_sample
```

### Windows from Fedora

Install once with `sudo dnf install mingw64-gcc mingw64-SDL3 wine`.

```sh
make -f Makefile.win32 -j8
make -f Makefile.win32 -j8 run-calculator_sample
```

The MinGW-w64 build places the executables and SDL3.dll together in
`build/win32/`. The run target uses Wine. Report native Windows testing separately.

### Web

Source `emsdk_env.sh` or set `EMSDK` in `local.mk`, then run `make -j8 web`.
Outputs go to `build/web/`. Test in a real browser at a fractional zoom as well
as 100%, since SDL's canvas sizing differs. Synthetic DOM events do not replace
tests with a native input method or a touch device. Keep `SDL_WINDOW_OPENGL` on
web windows: renderer-driven window recreation loses the canvas size.

### macOS

Use Xcode Command Line Tools and install dependencies with
`brew install sdl3 pkgconf`. Use `gmake` if GNU Make is installed under that name.

```sh
make -f Makefile.macos -j8
make -f Makefile.macos -j8 run-calculator_sample
```

Outputs go to `build/macos/`. The macOS clean target removes that directory.
Desktop clean targets preserve the Android debug keystore.

### iOS

Run `make -f Makefile.ios -j8`, then `run-<sample>` with a booted simulator.
Outputs go to `build/ios/<sdk>/`. SDL comes from the pinned submodule through
`xcodebuild`, skipping its `.metal` sources. `IOS_SDK=iphoneos` without a signing
identity only checks that device code builds. Layout and input must respect the
safe area. The simulator reports the Mac keyboard as hardware, so test the
on-screen keyboard, touch gestures, IMEs and rotation by hand and say which ran.
`SIMCTL_CHILD_*` variables and `simctl launch --console-pty` help with probes.

### Android and standalone projects

Run `make -f Makefile.android -j8` for the login, calculator, font and text editing APKs.
Android builds use the pinned SDL submodule and files in `platform/android/`.
Shared GNU Make rules live in `mk/`. Each sample has an `app.mk` and
`src/main.c`. Register sample directories in the root Makefile. Check
`tools/lsaf new` with a project outside this checkout after build system changes.

## Verify changes

Build affected samples. For shared driver or public API changes, build all
eight. Use the closest sample to exercise the changed behavior.

| Sample | What to check |
| --- | --- |
| `sample` | Clicking the button changes its label to “Clicked!” |
| `todo_sample` | Add tasks by button and Enter, toggle completion, delete a row and scroll the list |
| `widget_sample` | Chart updates, pauses and resumes. Record the SDL renderer when comparing timing. |
| `login_sample` | Tab and Shift-Tab, keypad entry, masked password, Enter and IME commit or cancellation |
| `multi_window_sample` | Independent focus and typing, hover in an inactive window, closing windows in different orders |
| `textedit_sample` | Drag in both directions, copy and paste Vietnamese, check password protection and run `make -j8 test-textedit` |
| `font_sample` | Toggle Sans and Mono, check Vietnamese, currency and LVGL symbols |
| `calculator_sample` | Mouse and keypad input, shifted operators, backspace, division by zero and recovery |

For a Linux startup check without a visible window:

```sh
SDL_VIDEO_DRIVER=offscreen timeout 4 ./build/login_sample
```

Exit 124 means the process ran until the timeout. Check stderr too. Use an
interactive session or a virtual display to verify input and window behavior.
For IME changes, distinguish synthetic events from tests with a native input
method. Report what ran and any platforms or behaviors left unverified.

For drawing changes, run `make -j8 test-render` (add `-f Makefile.macos` on
macOS). It checks draw statistics, cache behavior, fallback pixels and window
lifecycle. With SDL 3.4 or newer, also run `make -j8 test-render-golden` for
full and partial frame comparisons. See `docs/sdl3-renderer.md` before updating
references. `bench-render` runs the same SDL3 path. On macOS `test-textedit` and
`test-sidebar` cannot start, because SDL's offscreen driver needs OpenGL there.

## Linux sanitizers

Install once on Fedora with `sudo dnf install libasan libubsan`. Clean before
and after changing compiler flags because Make reuses existing objects.

```sh
make clean
make -j8 CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g" \
    LDFLAGS="-fsanitize=address,undefined" \
    sample widget_sample login_sample multi_window_sample calculator_sample todo_sample font_sample textedit_sample
ASAN_OPTIONS=detect_leaks=0 SDL_VIDEO_DRIVER=offscreen timeout 4 ./build/login_sample
make clean
```

The standard smoke test disables leak detection because an SDL-only renderer
test also retained about 22 KB in the original environment. AddressSanitizer
and UBSan diagnostics still need investigation. Rebuild normally after cleanup.
