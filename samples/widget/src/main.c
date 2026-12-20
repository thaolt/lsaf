#include "lsaf.h"
#include <SDL3/SDL_timer.h>
#include <math.h>

#define POINTS 256

static lv_obj_t *chart;
static lv_chart_series_t *series[3];
static lv_obj_t *stats;
static lv_timer_t *animation;
static lv_timer_t *refresh_timer;
static uint32_t sample_index;
static bool paused;

static uint64_t draw_start;
static uint64_t total_draw_time;
static uint64_t flush_start;
static uint64_t total_flush_time;
static uint64_t stats_start;
static uint32_t frames;

static int32_t signal_value(uint32_t channel, uint32_t index)
{
    double t = index * 0.09;
    return (int32_t)(50 + 28 * sin(t + channel * 1.8)
                       + 13 * cos(t * 2.7 + channel));
}

static void animate(lv_timer_t *timer)
{
    (void)timer;
    for (uint32_t i = 0; i < 3; i++) {
        lv_chart_set_next_value(chart, series[i], signal_value(i, sample_index));
    }
    sample_index++;
}

static void measure_draw(lv_event_t *event)
{
    uint64_t now = SDL_GetTicksNS();
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_RENDER_START) {
        draw_start = now;
    } else if (code == LV_EVENT_FLUSH_START) {
        total_draw_time += now - draw_start;
        flush_start = now;
    } else {
        total_flush_time += now - flush_start;
        frames++;
    }
}

static void update_stats(lv_timer_t *timer)
{
    (void)timer;
    uint64_t now = SDL_GetTicksNS();
    uint32_t fps = (uint32_t)(frames * 1000000000ULL / (now - stats_start));
    uint32_t draw = frames ? (uint32_t)(total_draw_time / frames / 100000) : 0;
    uint32_t flush = frames ? (uint32_t)(total_flush_time / frames / 100000) : 0;

    lv_label_set_text_fmt(stats, "%u FPS  |  LVGL draw: %u.%u ms  |  SDL flush: %u.%u ms",
                          fps, draw / 10, draw % 10, flush / 10, flush % 10);
    stats_start = now;
    total_draw_time = 0;
    total_flush_time = 0;
    frames = 0;
}

static void toggle_animation(lv_event_t *event)
{
    lv_obj_t *label = lv_event_get_user_data(event);
    paused = !paused;
    lv_timer_set_period(refresh_timer, paused ? LV_DEF_REFR_PERIOD : 0);
    if (paused) {
        lv_timer_pause(animation);
        lv_label_set_text(label, "Resume");
    } else {
        lv_timer_resume(animation);
        lv_label_set_text(label, "Pause");
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lsaf_init("LSAF - Live chart", 800, 480)) {
        return 1;
    }

    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Live chart - 768 points");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 20, 20);

    chart = lv_chart_create(screen);
    lv_obj_set_size(chart, 760, 350);
    lv_obj_align(chart, LV_ALIGN_TOP_MID, 0, 54);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, POINTS);
    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart, 6, 9);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);

    const lv_palette_t colors[] = {LV_PALETTE_BLUE, LV_PALETTE_GREEN, LV_PALETTE_ORANGE};
    for (uint32_t i = 0; i < 3; i++) {
        series[i] = lv_chart_add_series(chart, lv_palette_main(colors[i]), LV_CHART_AXIS_PRIMARY_Y);
        for (uint32_t point = 0; point < POINTS; point++) {
            lv_chart_set_series_value_by_id(chart, series[i], point, signal_value(i, point));
        }
    }
    sample_index = POINTS;

    stats = lv_label_create(screen);
    lv_label_set_text(stats, "Measuring rendering...");
    lv_obj_align(stats, LV_ALIGN_BOTTOM_LEFT, 20, -29);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 110, 40);
    lv_obj_align(button, LV_ALIGN_BOTTOM_RIGHT, -20, -16);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Pause");
    lv_obj_center(label);
    lv_obj_add_event_cb(button, toggle_animation, LV_EVENT_CLICKED, label);

    lv_display_t *display = lv_display_get_default();
    refresh_timer = lv_display_get_refr_timer(display);
    lv_timer_set_period(refresh_timer, 0);
    lv_display_add_event_cb(display, measure_draw, LV_EVENT_RENDER_START, NULL);
    lv_display_add_event_cb(display, measure_draw, LV_EVENT_FLUSH_START, NULL);
    lv_display_add_event_cb(display, measure_draw, LV_EVENT_FLUSH_FINISH, NULL);

    stats_start = SDL_GetTicksNS();
    animation = lv_timer_create(animate, 0, NULL);
    lv_timer_create(update_stats, 1000, NULL);

    lsaf_run();
    lsaf_deinit();
    return 0;
}
