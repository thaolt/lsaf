/* Rendering benchmark shared by both backends:
 *   bench-render SCENARIO [WIDTH HEIGHT [FRAMES]]
 * By default frames are composited but not presented, and each one waits for
 * the GPU, so the display refresh cannot cap the result. "submit" is CPU time
 * before that wait and "avg/p50/p95" include it. LSAF_BENCH_PRESENT=1 instead
 * measures the application's presenting path, without the GPU wait. */
#include "../src/sdl_driver.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#ifndef _WIN32
#include <sys/resource.h>
#endif
#ifdef LSAF_RENDERER_SDL3
#include "../src/draw_sdl3/draw_sdl3.h"
#endif

#define WARMUP 20
#define IMAGE_SIZE 128

static int width = 1280, height = 720, frames = 300;
static uint64_t submit_time;
static bool present;
static lv_obj_t *target, *chart;
static lv_chart_series_t *series[3];
static uint32_t image_pixels[IMAGE_SIZE * IMAGE_SIZE];
static const lv_image_dsc_t image = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .flags = LSAF_IMAGE_CACHEABLE, .cf = LV_COLOR_FORMAT_ARGB8888,
               .w = IMAGE_SIZE, .h = IMAGE_SIZE, .stride = IMAGE_SIZE * 4},
    .data_size = sizeof(image_pixels),
    .data = (const uint8_t *)image_pixels,
};

static lv_obj_t *column(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_COLUMN);
    return obj;
}

static void setup_form(lv_obj_t *screen)
{
    lv_obj_t *form = column(screen, 420, LV_SIZE_CONTENT);
    lv_obj_center(form);
    lv_obj_t *title = lv_label_create(form);
    lv_label_set_text(title, "Đăng nhập hệ thống");
    static const char *const hints[] = {"Tên đăng nhập", "Mật khẩu"};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *field = lv_textarea_create(form);
        lv_textarea_set_one_line(field, true);
        lv_textarea_set_placeholder_text(field, hints[i]);
        lv_obj_set_width(field, lv_pct(100));
    }
    lv_obj_t *check = lv_checkbox_create(form);
    lv_checkbox_set_text(check, "Ghi nhớ trên thiết bị này");
    lv_obj_t *button = lv_button_create(form);
    lv_obj_set_width(button, lv_pct(100));
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Đăng nhập");
    lv_obj_center(label);
    target = lv_label_create(screen);
    lv_obj_align(target, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_label_set_text(target, "0");
}

static void setup_list(lv_obj_t *screen)
{
    target = column(screen, width - 40, height - 40);
    lv_obj_center(target);
    for (int i = 0; i < 300; i++) {
        lv_obj_t *row = lv_button_create(target);
        lv_obj_set_width(row, lv_pct(100));
        lv_obj_t *label = lv_label_create(row);
        lv_label_set_text_fmt(label, "%03d  Hóa đơn bán hàng - Nguyễn Thị Phương - 12.500.000 ₫", i);
    }
}

/* Custom widgets may position individual glyphs instead of using labels. */
static void draw_letters(lv_event_t *event)
{
    lv_draw_letter_dsc_t letter;
    lv_draw_letter_dsc_init(&letter);
    letter.font = lsaf_font(LSAF_FONT_SANS, 24);
    letter.color = lv_color_black();
    for (int i = 0; i < 24; i++) {
        lv_point_t at = {12 + (i % 8) * 36, 32 + (i / 8) * 40};
        letter.unicode = 'A' + i;
        lv_draw_letter(lv_event_get_layer(event), &letter, &at);
    }
}

static void setup_letters(lv_obj_t *screen)
{
    lv_obj_add_event_cb(screen, draw_letters, LV_EVENT_DRAW_MAIN_END, NULL);
}

static void setup_chart(lv_obj_t *screen)
{
    chart = lv_chart_create(screen);
    lv_obj_set_size(chart, width - 40, height - 40);
    lv_obj_center(chart);
    lv_chart_set_point_count(chart, 256);
    lv_chart_set_div_line_count(chart, 6, 9);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    const lv_palette_t colors[] = {LV_PALETTE_BLUE, LV_PALETTE_GREEN, LV_PALETTE_ORANGE};
    for (int i = 0; i < 3; i++) {
        series[i] = lv_chart_add_series(chart, lv_palette_main(colors[i]), LV_CHART_AXIS_PRIMARY_Y);
        for (int p = 0; p < 256; p++) lv_chart_set_next_value(chart, series[i], (p * (i + 3) * 7) % 100);
    }
}

static void setup_cards(lv_obj_t *screen)
{
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_ROW_WRAP);
    int count = (width / 236) * (height / 156);
    for (int i = 0; i < count; i++) {
        lv_obj_t *card = lv_obj_create(screen);
        lv_obj_set_size(card, 220, 140);
        lv_obj_set_style_radius(card, 16, 0);
        lv_obj_set_style_shadow_width(card, 20, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_30, 0);
        lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_bg_grad_color(card, lv_palette_lighten(LV_PALETTE_BLUE, 4), 0);
        lv_obj_t *label = lv_label_create(card);
        lv_label_set_text_fmt(label, "Thẻ số %d", i);
        lv_obj_t *bar = lv_bar_create(card);
        lv_obj_set_width(bar, lv_pct(100));
        lv_bar_set_value(bar, i * 13 % 100, LV_ANIM_OFF);
        lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_t *arc = lv_arc_create(card);
        lv_obj_set_size(arc, 60, 60);
        lv_arc_set_value(arc, i * 29 % 100);
        lv_obj_align(arc, LV_ALIGN_TOP_RIGHT, 0, 0);
    }
}

static void setup_images(lv_obj_t *screen)
{
    for (int y = 0; y < IMAGE_SIZE; y++)
        for (int x = 0; x < IMAGE_SIZE; x++)
            image_pixels[y * IMAGE_SIZE + x] = 0xc0000000u | (x * 2) << 16 | (y * 2) << 8 | 0x60;
    target = lv_obj_create(screen);
    lv_obj_remove_style_all(target);
    lv_obj_set_size(target, width, height);
    for (int y = 0; y < height / 180; y++) {
        for (int x = 0; x < width / 180; x++) {
            lv_obj_t *img = lv_image_create(target);
            lv_image_set_src(img, &image);
            lv_obj_set_pos(img, x * 180 + 20, y * 180 + 20);
            lv_image_set_scale(img, 200 + (x + y) % 5 * 24);
        }
    }
}

/* Every scenario but "partial" repaints the whole screen each frame. */
static void animate(const char *scenario, int frame)
{
    if (!SDL_strcmp(scenario, "partial")) {
        lv_label_set_text_fmt(target, "Số dư: %d ₫", frame * 1000);
        return;
    }
    if (!SDL_strcmp(scenario, "scroll")) {
        lv_obj_scroll_to_y(target, frame * 7 % 4000, LV_ANIM_OFF);
    } else if (!SDL_strcmp(scenario, "chart")) {
        for (int i = 0; i < 3; i++) lv_chart_set_next_value(chart, series[i], (frame * (i + 5) * 3) % 100);
    } else if (!SDL_strcmp(scenario, "images")) {
        for (uint32_t i = 0; i < lv_obj_get_child_count(target); i++)
            lv_image_set_rotation(lv_obj_get_child(target, i), (frame * 20 + i * 100) % 3600);
    }
    lv_obj_invalidate(lv_screen_active());
}

static lsaf_window_t *window;

/* The application's flush without presentation. */
#ifdef LSAF_RENDERER_SDL3
static void composite(lv_display_t *display, const lv_area_t *area, lv_draw_buf_t *buffer)
{
    (void)area;
    if (lv_display_flush_is_last(display)) {
        SDL_SetRenderTarget(window->renderer, NULL);
        SDL_RenderTexture(window->renderer, lv_draw_sdl3_get_texture(buffer), NULL, NULL);
    }
    lv_display_flush_ready(display);
}
#else
static void composite(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area;
    SDL_UpdateTexture(window->texture, NULL, data, lv_display_get_horizontal_resolution(display) * 4);
    SDL_RenderTexture(window->renderer, window->texture, NULL, NULL);
    lv_display_flush_ready(display);
}
#endif

static int compare(const void *a, const void *b)
{
    double d = *(const double *)a - *(const double *)b;
    return (d > 0) - (d < 0);
}

static double cpu_seconds(void)
{
#ifdef _WIN32
    return 0;
#else
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    return usage.ru_utime.tv_sec + usage.ru_stime.tv_sec +
           (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
#endif
}

static void run(const char *scenario)
{
    double *times = SDL_malloc(frames * sizeof(*times));
    if (!times) exit(1);
    double cpu = 0, total = 0;
    uint64_t wall = 0;
    for (int i = -WARMUP; i < frames; i++) {
        if (i == 0) {
            submit_time = 0;
            cpu = cpu_seconds();
            wall = SDL_GetTicksNS();
#ifdef LSAF_RENDERER_SDL3
            lv_draw_sdl3_reset_stats(lv_display_get_default());
            lv_draw_reset_counters();
#endif
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {}
        animate(scenario, i + WARMUP);
        uint64_t start = SDL_GetTicksNS();
        lv_refr_now(NULL);
        submit_time += SDL_GetTicksNS() - start;
        if (!present) {
            SDL_Rect pixel = {0, 0, 1, 1};
            SDL_DestroySurface(SDL_RenderReadPixels(window->renderer, &pixel));
        }
        if (i >= 0) total += times[i] = (SDL_GetTicksNS() - start) / 1e6;
    }
    double seconds = (SDL_GetTicksNS() - wall) / 1e9;
    cpu = cpu_seconds() - cpu;
    qsort(times, frames, sizeof(*times), compare);
    printf("%s,%dx%d,%s,%.0f,%.3f,%.3f,%.3f,%.3f,%.0f", scenario, width, height,
           present ? "present" : "composite", frames / seconds, total / frames, times[frames / 2],
           times[frames * 95 / 100], submit_time / 1e6 / frames, 100 * cpu / seconds);
#ifndef _WIN32
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
    printf(",%.0f", usage.ru_maxrss / 1048576.0);
#else
    printf(",%.0f", usage.ru_maxrss / 1024.0);
#endif
#endif
    printf("\n");
    SDL_free(times);
}

int main(int argc, char **argv)
{
    const char *scenario = argc > 1 ? argv[1] : "form";
    if (argc > 3) {
        width = atoi(argv[2]);
        height = atoi(argv[3]);
    }
    if (argc > 4) frames = atoi(argv[4]);
    static const struct {
        const char *name;
        void (*setup)(lv_obj_t *screen);
    } scenarios[] = {
        {"form", setup_form}, {"partial", setup_form}, {"scroll", setup_list},
        {"letters", setup_letters}, {"chart", setup_chart}, {"cards", setup_cards}, {"images", setup_images},
    };
    size_t s = 0;
    while (s < SDL_arraysize(scenarios) && SDL_strcmp(scenario, scenarios[s].name)) s++;
    if (s == SDL_arraysize(scenarios) || frames < 1 || !lsaf_init("LSAF benchmark", width, height)) return 1;

    lv_display_t *display = lv_display_get_default();
    window = lsaf_window_get_current();
    present = SDL_getenv("LSAF_BENCH_PRESENT") != NULL;
    if (!present) {
#ifdef LSAF_RENDERER_SDL3
        lv_display_set_draw_buf_flush_cb(display, composite);
#else
        lv_display_set_flush_cb(display, composite);
#endif
    }
    scenarios[s].setup(lv_screen_active());

    run(scenario);
#ifdef LSAF_RENDERER_SDL3
    lv_draw_sdl3_print_stats(display, frames);
#endif
    lsaf_deinit();
    return 0;
}
