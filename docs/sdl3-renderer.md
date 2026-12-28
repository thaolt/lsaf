# SDL3 draw unit

`src/draw_sdl3/` is the LVGL draw unit that draws every LSAF window. It renders
through the SDL_Renderer API and depends on LVGL and SDL3 only. Applications need
no build option.

```sh
make -j8 sample                                # Linux
make -f Makefile.macos -j8                     # macOS
make -f Makefile.android -j8 run-calculator_sample
make -C path/to/myapp -j8 run                  # generated projects
```

SDL chooses the backend when the window is created. It uses a GPU API when one
works and SDL's software renderer otherwise. Set `SDL_RENDER_DRIVER` to force one,
for example `SDL_RENDER_DRIVER=software`. LSAF adds no option of its own.

## Architecture

```
LVGL draw descriptor -> SDL3 draw unit -> render target texture
                                            -> window (SDL_RenderPresent)
```

- Each window has its own draw unit, with its own targets, glyph atlas and
  caches. LVGL cannot delete a single unit, so units of closed windows are
  reused.
- Display and layer buffers are target textures. Images, glyphs and canvases
  stay in CPU memory.
- The display buffer keeps its content, so LSAF uses LVGL's direct render mode
  and redraws only invalidated areas. The software backend redraws the whole
  screen.
- Layers with alpha are premultiplied. Opaque layers, which LVGL declares as
  RGB565, keep 8 bits per channel.
- LVGL draw interfaces are private and change between versions. All includes
  of them are in `draw_sdl3_private.h`. Check them on every LVGL update.

The draw buffer mapping keeps the buffer's stride rather than the mapped
width. The pinned LVGL's software blending steps rows by the former.

## Drawing operations

| Descriptor | How it is drawn |
| --- | --- |
| Fill | Rectangles, with cached corner textures when rounded |
| Gradient fill | Horizontal and vertical only, cached strip texture |
| Border, outline | Rectangles and cached corners; partial rounded sides cached whole |
| Box shadow | Cached texture, 9-slice when the size allows |
| Unrotated labels and standalone letters | Glyph atlas, 1024x1024 per window, cleared when full |
| Line | Rectangles when straight, geometry with an anti-aliased edge otherwise |
| Arc, triangle | Rasterized by LVGL, cached as textures |
| Image | Texture; scale, rotation, tiling, opacity and recolor |
| Layer | Target composition with opacity, scale and rotation |
| Mask rectangle | Custom blend mode, software fallback if the renderer lacks it |

"Cached" shapes are rasterized by the CPU the first time and after eviction.
The cache holds at most 512 textures and 64 MiB per window. Released layer
targets are pooled, up to 16 textures and 64 MiB.

## Profiling a running app

Set `LSAF_RENDER_STATS=1` and close the window normally.
Each window logs frame and readback totals, average upload and readback bytes
per frame, fallback counts, cache activity and draw failures. For example:

```sh
LSAF_RENDER_STATS=1 ./build/widget_sample
```

The readback count covers draw buffer mappings. It excludes the benchmark's
separate one-pixel synchronization read. A low readback count can still
coincide with repeated uploads of uncached images.

## Software fallback

LVGL's software unit handles rotated letters and labels, blur, radial, conical and linear gradients, skew, non-normal blend
modes, bitmap masks, rounded image clipping, color keys, recolored layers,
arcs with an image and indexed or other unlisted image formats.

LVGL maps the target for them: the area is read back from the GPU, drawn by
the CPU and uploaded. This preserves drawing order and blending, and it is
slow. A screen that animates one of these operations may be slower than with
the software renderer. Each kind is logged once, for example
`LSAF SDL3 draw: software fallback for blur`.

Drawing into a canvas or another CPU buffer also uses software, without a
readback.

Some decisions are possible only after dispatch. Bitmap glyphs up to 256
pixels per side use the atlas. Larger ones use a temporary texture up to
1024 pixels per side. Beyond that limit, or if the upload fails, LVGL blends
the visible coverage into the mapped target. The rest of the label continues
through SDL3. When a decoder returns a format the SDL3 converter cannot handle,
LVGL draws the current decoded tile in software. This preserves draw order and
avoids replaying translucent content. The software unit must support the format.

Builds with FreeType, vector graphics and ThorVG enabled together delegate
labels to software so outline glyphs can use LVGL's vector setup.

## Resource lifetime

The SDL3 unit skips persistent texture caching for unmarked memory images,
files and canvases. This makes single-pixel edits visible on the next draw
without hashing image content. Unmarked memory images handled by the SDL3
image decoder path also bypass LVGL's optional decoded-image cache.

For embedded assets and other stable descriptors set `LSAF_IMAGE_CACHEABLE`
in `header.flags` before first use. The image benchmark uses this policy.
Cache entries belong to the descriptor address, including every recolor.
Keep both the descriptor and its pixels valid and unchanged until invalidation.
If multiple descriptors share writable pixels, invalidate each descriptor.

- `lsaf_image_invalidate(&photo)` calls `lv_image_cache_drop(&photo)`.
  LVGL drops its header and decoded data and notifies every draw unit.
  Existing direct calls to LVGL work too. `lv_image_cache_drop(NULL)`
  discards all image entries while retaining shape textures and glyphs.
- `lsaf_font_invalidate(face)` drops the entire atlas in each window that
  cached glyphs from the resolved face. Invalidate the actual fallback face
  if it changes. A font provider's own caches remain its responsibility.
  Image-based fonts should also invalidate any explicitly cached image sources.
- `lsaf_renderer_clear_caches(window)` releases that window's textures,
  glyph atlas and pooled targets. It leaves LVGL's global caches alone.

Use these calls on the UI thread before modifying or releasing the resource.
They do not remove widget references or schedule redraws. After editing,
invalidate each affected widget. Reapply the image source or font style if
its dimensions or metrics change.

## Limitations

- Only the frames described under verification have been checked.
  `LV_USE_VECTOR_GRAPHIC` and 3D textures are not enabled or handled.
- Frequently redrawn unmarked images require repeated conversion and upload.
  Opt stable images into caching when that cost matters.
- Shapes whose geometry changes every frame, such as a spinner's arc, are
  rasterized and uploaded every frame.
- Snapshot buffers must be destroyed before their window.
- SDL's `software` render driver draws anti-aliased lines and transformed
  layers differently from LVGL's CPU renderer. This is accepted: the software
  driver is what SDL uses when no GPU backend is available. No CPU reference
  is kept.
- Many small descriptors cost CPU time to submit. Draw calls are not batched
  beyond what SDL does.

## Verification status

| Platform | Status |
| --- | --- |
| macOS 27, Apple M2 | Compared with software on the Metal, OpenGL and gpu drivers |
| iOS 26.5 simulator | `font_sample` and `textedit_sample` started and displayed. No input testing |
| iOS device | Not tested |
| Linux | OpenGL under X11, visual regression and window lifecycle tests |
| Windows | MinGW build, visual regression and window lifecycle tests under Wine with OpenGL |
| Web | Emscripten build, Chromium button sample |
| Android | Built all four samples for arm64-v8a and x86_64. Verified calculator rendering and touch input on a Samsung SM-M156B using OpenGL ES. |

Not yet exercised anywhere: a real renderer device reset, backgrounding on
mobile, orientation and DPI changes, very large textures and native IME or
pointer input with this backend.

## Tests

Run from the repository root. Add `-f Makefile.macos` on macOS or
`-f Makefile.win32` for Wine.

```sh
make -j8 test-render
make -j8 test-render-golden
SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software make -j8 test-render-golden
```

Both targets check draw statistics and sample pixels from the SDL3 draw
buffer. They exercise same-address image changes, tinted textures, glyph
invalidation, cross-window cache isolation, atlas and draw unit reuse, and
fallback rendering for grayscale images, image glyphs and oversized glyphs.

The lifecycle test repeatedly creates and destroys windows, resizes a window
20 times and checks output dimensions and retained content. Offscreen windows
start resizable because the driver cannot toggle that flag. The test requests
native minimize and restore and reports when it must simulate the events.
On Wayland it simulates both events because xdg-shell provides no request
to unminimize a window. Restoring from the taskbar needs a manual check.
It clears the retained texture before dispatching restore, target reset and
device reset events through LSAF. Each must present a new frame with the
marker visible. Device reset must also rebuild glyphs.

### Golden images

`test-render-golden` additionally checks 11 full scenes and their partial
redraws (filenames ending in `+`) against reviewed PNGs in `tests/golden/`.
It compares the text scene again after atlas teardown, reset and window
reuse. This target requires SDL 3.4 or later for PNG support. No external
image library or CPU reference renderer is needed.

RGB differences up to 8 per channel are tolerated. Larger deviations fail
the test, except for up to 0.35% of pixels in images and 0.15% in widgets,
layers and custom drawing. These scenes contain transformed or antialiased
edges. SDL's software renderer uses separate references for widgets, images
and layers. The other scenes share the OpenGL references.

On mismatch, inspect `*-expected.png`, `*-actual.png` and
`*-difference.png` under the platform build directory's `render-diffs/`.
Red pixels indicate differences beyond the channel tolerance. Missing or
invalid references fail the check and produce the actual image.

Only regenerate after an intentional rendering change. Review both full and
partial images before committing. The software command updates only the six
software-specific PNGs. These commands reproduce the Linux reference setup.

```sh
SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=opengl make -j8 update-golden
SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software make -j8 update-golden
```

## Diagnostics

`lv_draw_sdl3_get_stats()` and `lv_draw_sdl3_print_stats()` distinguish
descriptors declined before dispatch (`fallbacks`), software draws within
accepted descriptors (`runtime_fallbacks`) and errors detected by the SDL3
unit (`draw_failures`). A fallback count alone cannot confirm correct pixels.
The statistics also include uploads, readbacks and cache hits. To find whether a
defect belongs to the SDL driver, compare with another `SDL_RENDER_DRIVER`.

## Benchmarks

```sh
make -f Makefile.macos -j8 bench-render
./build/macos/bench-render chart 3840 2160 200
```

The `letters` scenario draws 24 individually positioned glyphs with
`lv_draw_letter`. With the default bitmap rendering path, warmed frames should
report atlas hits and zero renderer readbacks. Rotated letters still require
software blending.

Other scenarios are `form`, `partial`, `scroll`, `chart`, `cards` and `images`. All
but `partial` invalidate the whole screen each frame. The output columns are
scenario, size, mode, frames per second, average, median and 95th percentile
milliseconds, CPU submission milliseconds, CPU percentage and peak resident
MiB.

The default `composite` mode hides the window, composites each frame without
presenting it and waits for the GPU with a one pixel readback. Without this the
display refresh caps both renderers. `LSAF_BENCH_PRESENT=1` measures the
presenting path instead.

### Results

The software columns were measured with the CPU framebuffer path before it was
removed.

Apple M2 with 8 GB, macOS 27.3, SDL 3.4.22, Metal, `-O2`, 200 frames per run.
Milliseconds per completed frame as average / median / 95th percentile.

| Scenario | Size | Software | SDL3 | CPU submit, software / SDL3 | CPU %, software / SDL3 | Peak MiB, software / SDL3 |
| --- | --- | --- | --- | --- | --- | --- |
| form | 1280x720 | 0.84 / 0.81 / 1.09 | 0.58 / 0.48 / 1.70 | 0.42 / 0.11 | 71 / 47 | 86 / 83 |
| form | 1920x1080 | 1.73 / 1.65 / 2.47 | 0.76 / 0.66 / 1.46 | 0.91 / 0.12 | 70 / 39 | 131 / 85 |
| form | 2560x1440 | 2.70 / 2.65 / 3.14 | 0.99 / 0.88 / 1.92 | 1.62 / 0.12 | 75 / 30 | 118 / 86 |
| form | 3840x2160 | 5.73 / 5.70 / 6.21 | 1.65 / 1.51 / 2.32 | 3.60 / 0.13 | 77 / 23 | 171 / 90 |
| partial | 1280x720 | 0.85 / 0.84 / 0.97 | 0.38 / 0.31 / 0.89 | 0.44 / 0.03 | 72 / 45 | 86 / 83 |
| partial | 1920x1080 | 1.68 / 1.60 / 2.28 | 0.60 / 0.52 / 1.40 | 0.90 / 0.04 | 70 / 30 | 99 / 84 |
| partial | 2560x1440 | 2.83 / 2.73 / 3.48 | 0.77 / 0.67 / 1.51 | 1.74 / 0.04 | 76 / 24 | 118 / 86 |
| partial | 3840x2160 | 5.72 / 5.68 / 6.26 | 1.29 / 1.17 / 2.13 | 3.59 / 0.04 | 77 / 19 | 171 / 89 |
| scroll | 1280x720 | 1.76 / 1.74 / 1.91 | 0.87 / 0.73 / 2.00 | 1.31 / 0.34 | 85 / 60 | 86 / 84 |
| scroll | 1920x1080 | 4.03 / 3.82 / 4.76 | 1.27 / 1.14 / 2.15 | 3.09 / 0.48 | 85 / 54 | 100 / 88 |
| scroll | 2560x1440 | 6.44 / 6.35 / 6.87 | 1.73 / 1.60 / 2.46 | 5.29 / 0.62 | 89 / 51 | 118 / 89 |
| scroll | 3840x2160 | 14.01 / 13.92 / 14.79 | 2.90 / 2.80 / 3.67 | 11.79 / 0.88 | 90 / 43 | 171 / 93 |
| chart | 1280x720 | 9.62 / 9.58 / 10.56 | 0.65 / 0.56 / 1.46 | 9.06 / 0.16 | 96 / 48 | 86 / 80 |
| chart | 1920x1080 | 16.24 / 16.19 / 18.16 | 0.92 / 0.81 / 1.73 | 15.39 / 0.16 | 97 / 35 | 99 / 80 |
| chart | 2560x1440 | 24.00 / 23.87 / 26.29 | 1.21 / 1.09 / 1.98 | 22.80 / 0.16 | 97 / 28 | 118 / 82 |
| chart | 3840x2160 | 54.12 / 52.66 / 63.95 | 2.06 / 1.93 / 2.72 | 51.74 / 0.17 | 97 / 21 | 171 / 82 |
| cards | 1280x720 | 2.40 / 2.32 / 2.88 | 1.24 / 1.09 / 2.45 | 1.94 / 0.70 | 90 / 89 | 86 / 85 |
| cards | 1920x1080 | 5.60 / 5.45 / 6.86 | 2.43 / 2.33 / 3.14 | 4.77 / 1.73 | 91 / 105 | 99 / 87 |
| cards | 2560x1440 | 11.57 / 11.95 / 13.51 | 4.03 / 3.95 / 4.53 | 10.27 / 3.29 | 93 / 119 | 118 / 90 |
| cards | 3840x2160 | 23.71 / 23.51 / 25.09 | 9.06 / 8.98 / 9.55 | 21.47 / 7.72 | 94 / 125 | 177 / 93 |
| images | 1280x720 | 3.46 / 3.33 / 4.42 | 0.57 / 0.47 / 1.69 | 2.83 / 0.12 | 89 / 47 | 91 / 75 |
| images | 1920x1080 | 6.77 / 6.67 / 7.41 | 0.94 / 0.81 / 1.81 | 5.93 / 0.23 | 92 / 43 | 104 / 79 |
| images | 2560x1440 | 12.44 / 12.31 / 13.52 | 1.60 / 1.26 / 3.12 | 11.30 / 0.41 | 95 / 39 | 123 / 76 |
| images | 3840x2160 | 28.77 / 28.51 / 30.36 | 2.72 / 2.47 / 3.91 | 26.50 / 0.86 | 96 / 43 | 176 / 82 |

Presenting at 3840x2160 on a 120 Hz display, in frames per second:

| Scenario | Software | SDL3 |
| --- | --- | --- |
| form | 120 | 112 to 120 (refresh limit) |
| chart | 18 to 21 | 120 (refresh limit) |
| cards | 43 to 46 | 105 to 119 |

At 3840x2160 in composite mode, SDL3 uploaded nothing and read nothing back
after warm-up in every scenario. Glyph and texture cache hits were 100%. The
heaviest, `cards`, drew 1885 descriptors per frame. A software frame uploads
33 MB at this size.

Figures vary between runs: the software `chart` average at 4K ranged from 44
to 54 ms. GPU load and GPU memory were not measured. The `cards` scenario uses
more CPU time per second with SDL3 than with software at some sizes, though
a frame takes about half as long or less. Other GPUs may behave differently,
so measure before assuming a gain.
