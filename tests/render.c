/* Draws each scene with the SDL3 draw unit and checks the draw statistics: no
 * failures, the expected caches and atlas reuse, and the software fallbacks. */
#include "../src/sdl_driver.h"
#include "golden.h"
#include <stdio.h>
#include <stdlib.h>

#define WIDTH 640
#define HEIGHT 480

static SDL_Surface *frame;
static const char *golden_output;
static bool update_golden, software;

static uint32_t pixel(int x, int y)
{
    const uint8_t *row = (const uint8_t *)frame->pixels + y * frame->pitch;
    return ((const uint32_t *)row)[x] & 0xffffff;
}

static uint32_t argb[64 * 64];
static uint16_t rgb565[64 * 64];
static uint8_t a8[64 * 64];

#define IMAGE(name, format, size, bytes)                                                    \
    static const lv_image_dsc_t name = {                                                    \
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = format, .w = 64, .h = 64,          \
                   .stride = 64 * size},                                                    \
        .data_size = sizeof(bytes), .data = (const uint8_t *)bytes}
IMAGE(argb_image, LV_COLOR_FORMAT_ARGB8888, 4, argb);
IMAGE(rgb565_image, LV_COLOR_FORMAT_RGB565, 2, rgb565);
IMAGE(a8_image, LV_COLOR_FORMAT_A8, 1, a8);

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

static lv_obj_t *text(lv_obj_t *parent, int x, int y, int pixels, const char *s)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    if (pixels) lv_obj_set_style_text_font(label, lsaf_font(LSAF_FONT_SANS, pixels), 0);
    lv_label_set_text(label, s);
    return label;
}

/* A label can contain both a bitmap larger than an atlas slot and an
 * image whose pixel format is known only inside the glyph callback. */
static uint8_t wide[32][1200];
IMAGE(gray_glyph, LV_COLOR_FORMAT_L8, 1, a8);

static bool test_metrics(const lv_font_t *font, lv_font_glyph_dsc_t *g, uint32_t c, uint32_t next)
{
    (void)font;
    (void)next;
    if (c != 'W' && c != 'I' && c != 'H' && c != 'M') return false;
    uint16_t width = c == 'I' ? 64 : c == 'W' ? 300 : c == 'H' ? 1200 : 32;
    *g = (lv_font_glyph_dsc_t){
        .format = c == 'I' ? LV_FONT_GLYPH_FORMAT_IMAGE : LV_FONT_GLYPH_FORMAT_A8,
        .box_w = width, .box_h = c == 'I' ? 64 : 32,
        .adv_w = width + 4, .stride = sizeof(wide[0]), .gid.index = c
    };
    return true;
}

static const void *test_bitmap(lv_font_glyph_dsc_t *g, lv_draw_buf_t *buf, const lv_draw_buf_interface_t *ifc)
{
    (void)buf;
    (void)ifc;
    if (g->format == LV_FONT_GLYPH_FORMAT_IMAGE) return &gray_glyph;
    return wide;
}

static void scene_fallback(lv_obj_t *s)
{
    static lv_font_t font = {.get_glyph_dsc = test_metrics, .get_glyph_bitmap = test_bitmap,
                             .line_height = 64, .static_bitmap = 1};
    font.fallback = lsaf_get_default_font();
    SDL_memset(wide, 200, sizeof(wide));
    lv_obj_t *label = text(s, 12, 20, 0, "AWIB");
    lv_obj_set_style_text_font(label, &font, 0);
    lv_obj_set_style_text_opa(label, LV_OPA_50, 0);
    lv_obj_set_width(label, 520);
    /* A clipped glyph larger than the entire atlas takes the CPU path. */
    lv_obj_t *parent = box(s, 56, 122, 260, 84, lv_palette_main(LV_PALETTE_BLUE));
    lv_obj_t *huge = text(parent, -48, 0, 0, "H");
    lv_obj_set_style_text_font(huge, &font, 0);
    lv_obj_set_width(huge, 1210);
    /* The same L8 source as an ordinary image is rejected before dispatch. */
    lv_obj_t *gray = lv_image_create(s);
    lv_image_set_src(gray, &gray_glyph);
    lv_obj_set_pos(gray, 10, 240);
    lv_obj_set_style_text_color(label, lv_palette_main(LV_PALETTE_RED), 0);
}

static void scene_rects(lv_obj_t *s)
{
    const int radius[] = {0, 1, 4, 12, 30, LV_RADIUS_CIRCLE};
    for (int i = 0; i < 6; i++) {
        lv_obj_t *r = box(s, 10 + i * 100, 10, 90, 60, lv_palette_main(LV_PALETTE_BLUE));
        lv_obj_set_style_radius(r, radius[i], 0);
        r = box(s, 10 + i * 100, 80, 90, 60, lv_color_white());
        lv_obj_set_style_radius(r, radius[i], 0);
        lv_obj_set_style_border_color(r, lv_color_black(), 0);
        lv_obj_set_style_border_width(r, 1 + i * 2, 0);
        lv_obj_set_style_border_opa(r, i % 2 ? LV_OPA_50 : LV_OPA_COVER, 0);
        r = box(s, 10 + i * 100, 150, 90, 60, lv_color_white());
        lv_obj_set_style_radius(r, radius[i], 0);
        lv_obj_set_style_border_color(r, lv_palette_main(LV_PALETTE_RED), 0);
        lv_obj_set_style_border_width(r, 5, 0);
        const lv_border_side_t sides[] = {LV_BORDER_SIDE_TOP, LV_BORDER_SIDE_BOTTOM, LV_BORDER_SIDE_LEFT,
                                          LV_BORDER_SIDE_RIGHT, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT,
                                          LV_BORDER_SIDE_BOTTOM};
        lv_obj_set_style_border_side(r, sides[i], 0);
        for (int dir = 0; dir < 2; dir++) {
            r = box(s, 10 + i * 100, 220 + dir * 70, 90, 60, lv_palette_main(LV_PALETTE_GREEN));
            lv_obj_set_style_radius(r, radius[i], 0);
            lv_obj_set_style_bg_grad_color(r, lv_palette_main(LV_PALETTE_PURPLE), 0);
            lv_obj_set_style_bg_grad_dir(r, dir ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, 0);
            if (i % 2) lv_obj_set_style_bg_grad_opa(r, LV_OPA_20, 0);
        }
        r = box(s, 30 + i * 90, 370, 110, 80, lv_palette_main(i % 2 ? LV_PALETTE_ORANGE : LV_PALETTE_TEAL));
        lv_obj_set_style_bg_opa(r, LV_OPA_50, 0);
        lv_obj_set_style_radius(r, 10, 0);
        lv_obj_set_style_outline_width(r, 2, 0);
        lv_obj_set_style_outline_pad(r, 3, 0);
    }
}

static void scene_text(lv_obj_t *s)
{
    const int sizes[] = {10, 13, 16, 20, 28, 40};
    for (int i = 0, y = 8; i < 6; y += sizes[i] + 12, i++)
        text(s, 10, y, sizes[i], "Tiếng Việt: Nguyễn Thị Phương 12.500₫ AVTo");
    lv_obj_t *label = text(s, 10, 215, 24, "Mờ 50% và màu " LV_SYMBOL_OK LV_SYMBOL_WIFI LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_opa(label, LV_OPA_50, 0);
    lv_obj_set_style_text_color(label, lv_palette_main(LV_PALETTE_RED), 0);
    label = text(s, 10, 250, 18, "Gạch chân và gạch ngang\nDòng thứ hai căn giữa");
    lv_obj_set_width(label, 400);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_decor(label, LV_TEXT_DECOR_UNDERLINE | LV_TEXT_DECOR_STRIKETHROUGH, 0);
    label = text(s, 10, 310, 20, "Chọn một phần của dòng chữ này");
    lv_label_set_text_selection_start(label, 5);
    lv_label_set_text_selection_end(label, 17);
    label = text(s, 10, 345, 0, "Montserrat mặc định " LV_SYMBOL_BELL);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_32, 0);
    lv_obj_t *clip = box(s, 10, 390, 180, 30, lv_color_white());
    text(clip, -15, -8, 28, "Cắt bớt ở mép khung");
    text(s, 220, 390, 90, "Ấg");
    lv_obj_t *mono = text(s, 350, 400, 0, "0123456789 ĐƠN GIÁ");
    lv_obj_set_style_text_font(mono, lsaf_font(LSAF_FONT_MONO, 18), 0);
}

static void scene_widgets(lv_obj_t *s)
{
    lv_obj_t *obj = lv_button_create(s);
    lv_obj_set_pos(obj, 10, 10);
    text(obj, 0, 0, 0, "Đăng nhập");
    obj = lv_checkbox_create(s);
    lv_obj_set_pos(obj, 140, 14);
    lv_obj_add_state(obj, LV_STATE_CHECKED);
    obj = lv_switch_create(s);
    lv_obj_set_pos(obj, 260, 14);
    obj = lv_slider_create(s);
    lv_obj_set_pos(obj, 340, 24);
    lv_slider_set_value(obj, 40, LV_ANIM_OFF);
    obj = lv_dropdown_create(s);
    lv_obj_set_pos(obj, 480, 10);
    obj = lv_textarea_create(s);
    lv_obj_set_pos(obj, 10, 60);
    lv_obj_set_size(obj, 200, 70);
    lv_textarea_set_text(obj, "Văn bản đang soạn thảo");
    lv_obj_add_state(obj, LV_STATE_FOCUSED);
    obj = lv_roller_create(s);
    lv_obj_set_pos(obj, 220, 60);
    lv_roller_set_options(obj, "Một\nHai\nBa\nBốn\nNăm", LV_ROLLER_MODE_NORMAL);
    obj = lv_arc_create(s);
    lv_obj_set_pos(obj, 330, 60);
    lv_arc_set_value(obj, 70);
    obj = lv_spinner_create(s);
    lv_obj_set_pos(obj, 490, 60);
    obj = lv_table_create(s);
    lv_obj_set_pos(obj, 10, 210);
    lv_obj_set_size(obj, 290, 150);
    lv_table_set_column_count(obj, 2);
    for (int i = 0; i < 4; i++) {
        lv_table_set_cell_value_fmt(obj, i, 0, "Hàng %d", i);
        lv_table_set_cell_value_fmt(obj, i, 1, "%d.000 ₫", i * 125);
    }
    obj = lv_chart_create(s);
    lv_obj_set_pos(obj, 310, 210);
    lv_obj_set_size(obj, 320, 150);
    lv_chart_set_point_count(obj, 24);
    lv_chart_series_t *series = lv_chart_add_series(obj, lv_palette_main(LV_PALETTE_RED), LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < 24; i++) lv_chart_set_next_value(obj, series, (i * 37) % 90);
    static const lv_point_precise_t points[] = {{0, 0}, {60, 40}, {120, 40}, {120, 80}, {200, 10}};
    for (int i = 0; i < 2; i++) {
        obj = lv_line_create(s);
        lv_line_set_points(obj, points, 5);
        lv_obj_set_pos(obj, 20 + i * 240, 375);
        lv_obj_set_style_line_width(obj, i ? 9 : 2, 0);
        lv_obj_set_style_line_rounded(obj, i, 0);
    }
    static const lv_point_precise_t dashed[] = {{0, 0}, {140, 0}, {140, 60}};
    obj = lv_line_create(s);
    lv_line_set_points(obj, dashed, 3);
    lv_obj_set_pos(obj, 480, 380);
    lv_obj_set_style_line_width(obj, 3, 0);
    lv_obj_set_style_line_dash_width(obj, 8, 0);
    lv_obj_set_style_line_dash_gap(obj, 5, 0);
}

static lv_obj_t *image(lv_obj_t *s, int x, int y, const void *src)
{
    lv_obj_t *obj = lv_image_create(s);
    lv_obj_set_pos(obj, x, y);
    lv_image_set_src(obj, src);
    return obj;
}

static void scene_images(lv_obj_t *s)
{
    const void *sources[] = {&argb_image, &rgb565_image, &a8_image};
    for (int i = 0; i < 3; i++) {
        int y = 20 + i * 100;
        image(s, 10, y, sources[i]);
        lv_obj_set_style_image_opa(image(s, 90, y, sources[i]), LV_OPA_50, 0);
        lv_obj_t *obj = image(s, 170, y, sources[i]);
        lv_obj_set_style_image_recolor(obj, lv_palette_main(LV_PALETTE_RED), 0);
        lv_obj_set_style_image_recolor_opa(obj, LV_OPA_50, 0);
        lv_image_set_scale(image(s, 270, y, sources[i]), 384);
        lv_image_set_scale(image(s, 370, y, sources[i]), 160);
        lv_image_set_rotation(image(s, 460, y, sources[i]), 300);
        lv_image_set_rotation(image(s, 550, y, sources[i]), 900);
    }
    lv_obj_t *tiled = image(s, 10, 330, &argb_image);
    lv_obj_set_size(tiled, 300, 130);
    lv_image_set_inner_align(tiled, LV_IMAGE_ALIGN_TILE);
    static uint8_t pixels[LV_CANVAS_BUF_SIZE(200, 120, 32, 4) + 64];
    lv_obj_t *canvas = lv_canvas_create(s);
    lv_obj_set_pos(canvas, 330, 340);
    lv_canvas_set_buffer(canvas, pixels, sizeof(pixels), 200, 120, LV_COLOR_FORMAT_ARGB8888);
    lv_canvas_fill_bg(canvas, lv_palette_lighten(LV_PALETTE_YELLOW, 2), LV_OPA_COVER);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.text = "Canvas vẽ sẵn";
    lv_area_t area = {10, 10, 190, 60};
    lv_draw_label(&layer, &label, &area);
    lv_canvas_finish_layer(canvas, &layer);
}

static void scene_layers(lv_obj_t *s)
{
    /* Shadows. */
    for (int i = 0; i < 4; i++) {
        lv_obj_t *card = box(s, 30 + i * 150, 30, 100 + i * 8, 70, lv_color_white());
        lv_obj_set_style_radius(card, i * 8, 0);
        lv_obj_set_style_shadow_width(card, 10 + i * 8, 0);
        lv_obj_set_style_shadow_spread(card, i, 0);
        lv_obj_set_style_shadow_offset_y(card, i * 3, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_50, 0);
    }
    /* Layer opacity: the children must not show through each other. */
    lv_obj_t *group = box(s, 20, 140, 180, 100, lv_palette_main(LV_PALETTE_BLUE));
    lv_obj_set_style_opa_layered(group, LV_OPA_50, 0);
    lv_obj_set_style_radius(group, 12, 0);
    box(group, 20, 20, 90, 50, lv_palette_main(LV_PALETTE_RED));
    text(group, 40, 40, 20, "Lớp mờ");
    /* Transformed layers. */
    for (int i = 0; i < 2; i++) {
        lv_obj_t *obj = box(s, 250 + i * 190, 150, 130, 70, lv_palette_main(LV_PALETTE_GREEN));
        lv_obj_set_style_radius(obj, 10, 0);
        text(obj, 10, 20, 18, i ? "Phóng to" : "Xoay nghiêng");
        if (i) lv_obj_set_style_transform_scale(obj, 320, 0);
        else lv_obj_set_style_transform_rotation(obj, 150, 0);
    }
    /* Rounded clipping of children. */
    lv_obj_t *clipped = box(s, 20, 260, 160, 100, lv_color_white());
    lv_obj_set_style_radius(clipped, 40, 0);
    lv_obj_set_style_clip_corner(clipped, true, 0);
    box(clipped, 0, 0, 100, 50, lv_palette_main(LV_PALETTE_PURPLE));
    box(clipped, 60, 50, 100, 50, lv_palette_main(LV_PALETTE_ORANGE));
    /* Nested scrolling containers. */
    lv_obj_t *outer = lv_obj_create(s);
    lv_obj_set_pos(outer, 210, 270);
    lv_obj_set_size(outer, 200, 180);
    lv_obj_t *inner = lv_obj_create(outer);
    lv_obj_set_size(inner, 220, 120);
    for (int i = 0; i < 8; i++) text(inner, 0, i * 24, 0, "Dòng cuộn lồng nhau dài quá khung");
    lv_obj_update_layout(s);
    lv_obj_scroll_to_y(inner, 37, LV_ANIM_OFF);
    /* Unsupported by the SDL3 unit: drawn by software after a readback. */
    lv_obj_t *blend = box(s, 430, 270, 120, 90, lv_palette_main(LV_PALETTE_YELLOW));
    lv_obj_set_style_blend_mode(blend, LV_BLEND_MODE_ADDITIVE, 0);
    lv_obj_t *shadowed = text(s, 430, 390, 28, "Bóng chữ");
    lv_obj_set_style_drop_shadow_opa(shadowed, LV_OPA_50, 0);
    lv_obj_set_style_drop_shadow_radius(shadowed, 4, 0);
    lv_obj_set_style_drop_shadow_offset_y(shadowed, 3, 0);
}

static void draw_custom(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_triangle_dsc_t triangle;
    lv_draw_triangle_dsc_init(&triangle);
    triangle.color = lv_palette_main(LV_PALETTE_RED);
    triangle.p[0] = (lv_point_precise_t){20, 20};
    triangle.p[1] = (lv_point_precise_t){150, 60};
    triangle.p[2] = (lv_point_precise_t){60, 140};
    lv_draw_triangle(layer, &triangle);
    triangle.grad.dir = LV_GRAD_DIR_VER;
    triangle.grad.stops_count = 2;
    triangle.grad.stops[0] = (lv_grad_stop_t){lv_palette_main(LV_PALETTE_BLUE), LV_OPA_COVER, 0};
    triangle.grad.stops[1] = (lv_grad_stop_t){lv_palette_main(LV_PALETTE_GREEN), LV_OPA_50, 255};
    for (int i = 0; i < 3; i++) triangle.p[i].x += 160;
    lv_draw_triangle(layer, &triangle);
    lv_draw_letter_dsc_t letter;
    lv_draw_letter_dsc_init(&letter);
    letter.font = lsaf_font(LSAF_FONT_SANS, 40);
    letter.unicode = 0x1EC6;
    letter.color = lv_color_black();
    letter.rotation = 200;
    lv_point_t at = {360, 40};
    lv_draw_letter(layer, &letter, &at);
}

static void draw_letters(lv_event_t *event)
{
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target_obj(event), &area);
    lv_draw_letter_dsc_t letter;
    lv_draw_letter_dsc_init(&letter);
    letter.font = lsaf_font(LSAF_FONT_SANS, 40);
    letter.unicode = 0x1EC6;
    letter.color = lv_color_hex(0x153860);
    for (int i = 0; i < 3; i++) {
        lv_point_t pos = {area.x1 + 16 + 36 * i, area.y1 + 45};
        letter.opa = LV_OPA_COVER - i * 60;
        lv_draw_letter(lv_event_get_layer(event), &letter, &pos);
    }
}

static void scene_letters(lv_obj_t *s)
{
    lv_obj_t *canvas = box(s, 12, 16, 110, 62, lv_color_white());
    lv_obj_add_event_cb(canvas, draw_letters, LV_EVENT_DRAW_MAIN_END, NULL);
}

static void scene_custom(lv_obj_t *s)
{
    lv_obj_t *canvas = box(s, 0, 0, WIDTH, 170, lv_color_white());
    lv_obj_add_event_cb(canvas, draw_custom, LV_EVENT_DRAW_MAIN_END, NULL);
    for (int i = 0; i < 12; i++)
        box(s, 20 + i * 40, 200 + (i % 3) * 20, 30, 120, lv_palette_main((lv_palette_t)i));
    lv_obj_t *glass = box(s, 40, 240, 400, 100, lv_color_white());
    lv_obj_set_style_bg_opa(glass, LV_OPA_20, 0);
    lv_obj_set_style_radius(glass, 16, 0);
    lv_obj_set_style_blur_radius(glass, 12, 0);
    lv_obj_set_style_blur_backdrop(glass, true, 0);
    text(glass, 20, 30, 24, "Kính mờ phía sau");
}

static void capture(lv_display_t *display)
{
    lv_refr_now(display);
    lv_draw_buf_mapping_t map;
    if (lv_draw_buf_map(lv_display_get_buf_active(display), NULL, LV_DRAW_BUF_ACCESS_READ, &map) != LV_RESULT_OK) exit(1);
    int w = lv_display_get_horizontal_resolution(display);
    int h = lv_display_get_vertical_resolution(display);
    if (!frame || frame->w != w || frame->h != h) {
        SDL_DestroySurface(frame);
        frame = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
        if (!frame) exit(1);
    }
    for (int y = 0; y < h; y++)
        SDL_memcpy((uint8_t *)frame->pixels + y * frame->pitch, map.data + y * map.stride, w * 4);
    lv_draw_buf_unmap(&map);
}

/* Images replaced in the same memory, as after freeing and loading another,
 * and a radius larger than any cached corner of the other scenes. */
static int revision;

static void scene_reload(lv_obj_t *s)
{
    static uint32_t pixels[64 * 64];
    static lv_image_dsc_t reused = {
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = 64, .h = 64, .stride = 256},
        .data_size = sizeof(pixels), .data = (const uint8_t *)pixels};
    for (int i = 0; i < 64 * 64; i++) pixels[i] = revision == 2 ? 0xff2060c0 : 0xffc06020;
    /* Word 1 was never inspected by the old sampled fingerprint. */
    if (revision == 1) pixels[1] = 0xff2060c0;
    revision++;
    lv_obj_t *circle = box(s, -1500, 100, 3000, 3000, lv_palette_main(LV_PALETTE_TEAL));
    lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
    image(s, 40, 20, &reused);
}

/* Change a few widgets so only their areas are redrawn over the kept frame. */
static void touch(void)
{
    lv_obj_t *screen = lv_screen_active();
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); i += 3) {
        lv_obj_t *child = lv_obj_get_child(screen, i);
        lv_obj_set_x(child, lv_obj_get_x(child) + 3);
    }
    lv_anim_delete_all();
}

static void render(lv_display_t *display, void (*scene)(lv_obj_t *screen))
{
    lv_display_set_default(display);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_anim_delete_all(); /* spinners and cursors must not differ by their timing */
    scene(screen);
    lv_anim_delete_all();
    lv_obj_invalidate(screen);
    capture(display);
}

static bool check(const char *name, const lv_draw_sdl3_stats_t *stats)
{
    uint64_t fallbacks = 0;
    for (int i = 0; i < LV_DRAW_DSC_TYPE_COUNT; i++) fallbacks += stats->fallbacks[i];
    printf("%-9s %s: %d early, %d runtime, %d failures\n", name, stats->draw_failures ? "FAIL" : "ok  ",
           (int)fallbacks, (int)stats->runtime_fallbacks, (int)stats->draw_failures);
    return !stats->draw_failures;
}

static lv_image_dsc_t photo, other;
static lv_font_t face;

static void scene_resources(lv_obj_t *s)
{
    image(s, 10, 10, &photo);
    lv_obj_t *tinted = image(s, 90, 10, &photo);
    lv_obj_set_style_image_recolor(tinted, lv_color_black(), 0);
    lv_obj_set_style_image_recolor_opa(tinted, LV_OPA_50, 0);
    image(s, 170, 10, &other);
    lv_obj_set_style_text_font(text(s, 10, 100, 0, "M"), &face, 0);
}

static bool check_resources(lsaf_window_t *win, const char *name, int misses, bool cold_font)
{
    lsaf_window_make_current(win);
    lv_draw_sdl3_reset_stats(win->display);
    render(win->display, scene_resources);
    const lv_draw_sdl3_stats_t *stats = lv_draw_sdl3_get_stats(win->display);
    bool match = check(name, stats);
    /* Check actual content as well as eviction counts, including the tinted copy. */
    uint32_t source = ((const uint32_t *)photo.data)[1] & 0xffffff;
    bool bright_tint = (pixel(91, 10) >> 16) > 80;
    bool light_glyph = (pixel(20, 145) >> 16) > 128;
    if (pixel(11, 10) != source || bright_tint != (source == 0xffffff) || light_glyph != (wide[0][0] == 64)) {
        printf("%s FAIL: unexpected photo, tint or glyph pixels (%06x %06x %06x)\n",
               name, pixel(11, 10), pixel(91, 10), pixel(20, 145));
        return false;
    }
    if (stats->cache_misses != (uint64_t)misses || stats->cache_hits != (uint64_t)(3 - misses) ||
        (stats->glyph_misses > 0) != cold_font) {
        printf("%s FAIL: unexpected texture or font eviction (%u misses, %u hits, %u glyph misses)\n",
               name, (unsigned)stats->cache_misses, (unsigned)stats->cache_hits, (unsigned)stats->glyph_misses);
        return false;
    }
    return match;
}

static int resource_lifetime(void)
{
    lsaf_window_t *main = lsaf_window_get_main();
    lsaf_window_t *second = lsaf_window_create("LSAF resources", WIDTH, HEIGHT);
    if (!second) return 1;
    static uint32_t pixels[64 * 64];
    photo = other = argb_image;
    photo.header.flags = other.header.flags = LSAF_IMAGE_CACHEABLE;
    photo.data = (const uint8_t *)pixels;
    for (size_t i = 0; i < SDL_arraysize(pixels); i++) pixels[i] = 0xff2060c0;
    face = (lv_font_t){.get_glyph_dsc = test_metrics, .get_glyph_bitmap = test_bitmap,
                       .line_height = 64, .static_bitmap = 1};
    int failures = !check_resources(main, "cold", 3, true);
    failures += !check_resources(second, "cold2", 3, true);
    failures += !check_resources(main, "warm", 0, false);

    lsaf_image_invalidate(&photo);
    pixels[1] = 0xffffffff;
    failures += !check_resources(main, "image", 2, false);
    failures += !check_resources(second, "image2", 2, false);

    lsaf_font_invalidate(&face);
    SDL_memset(wide, 64, sizeof(wide)); /* same face, metrics and glyph ID */
    failures += !check_resources(main, "font", 0, true);
    failures += !check_resources(second, "font2", 0, true);

    lsaf_renderer_clear_caches(main);
    failures += !check_resources(second, "isolated", 0, false);
    failures += !check_resources(main, "cleared", 3, true);
    lv_image_cache_drop(NULL);
    failures += !check_resources(main, "drop-all", 3, false);
    failures += !check_resources(second, "drop-all2", 3, false);
    lsaf_window_destroy(second);
    lsaf_window_reap();
    lsaf_window_make_current(main);
    return failures;
}

/* Repeating exactly the same glyphs must rebuild a discarded atlas even
 * when no new character would otherwise trigger a texture allocation. */
static bool check_atlas(lsaf_window_t *win, const char *name)
{
    lv_draw_sdl3_reset_stats(win->display);
    render(win->display, scene_text);
    const lv_draw_sdl3_stats_t *stats = lv_draw_sdl3_get_stats(win->display);
    bool match = check(name, stats);
    if (golden_output && !update_golden && !golden_check("text", frame, golden_output, false, software)) return false;
    if (!stats->glyph_misses || !stats->glyph_hits) {
        printf("%s FAIL: expected both new and cached glyphs\n", name);
        return false;
    }
    return match;
}

static int atlas_lifetime(void)
{
    lsaf_window_t *main_window = lsaf_window_get_main();
    lsaf_window_make_current(main_window);
    lv_draw_unit_t *previous = NULL;
    int failures = 0;
    for (int i = 0; i < 2; i++) {
        lsaf_window_t *win = lsaf_window_create("LSAF atlas", WIDTH, HEIGHT);
        if (!win) return failures + 1;
        if (!previous) {
            previous = win->draw_unit;
            failures += !check_atlas(win, "atlas");
            lv_draw_sdl3_drop_caches(win->draw_unit);
            failures += !check_atlas(win, "drop");
            lsaf_sdl_display_reset(win);
            failures += !check_atlas(win, "reset");
        } else {
            if (win->draw_unit != previous) {
                printf("reuse FAIL: expected the released draw unit\n");
                failures++;
            }
            failures += !check_atlas(win, "reuse");
        }
        lsaf_window_destroy(win);
        lsaf_window_reap();
        lsaf_window_make_current(main_window);
    }
    return failures;
}

static uint32_t unit_count(void)
{
    uint32_t count = 0;
    for (lv_draw_unit_t *unit = NULL; (unit = lv_draw_unit_get_next(unit)) != NULL;) count++;
    return count;
}

/* Exercise normal dispatch without waiting indefinitely for a user to quit. */
static bool dispatch_event(lsaf_window_t *win, Uint32 type)
{
    SDL_Event event = {0};
    event.type = type;
    if (type == SDL_EVENT_RENDER_DEVICE_RESET || type == SDL_EVENT_RENDER_TARGETS_RESET)
        event.render.windowID = win->id;
    else
        event.window.windowID = win->id;
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    if (!SDL_PushEvent(&event) || !SDL_PushEvent(&quit)) return false;
    lsaf_run();
    return true;
}

/* Discard the retained contents without invalidating any LVGL widgets. The
 * event itself must trigger a new frame, including the unchanged marker. */
static bool recovery(lsaf_window_t *win, Uint32 type, const char *name)
{
    SDL_Texture *texture = lv_draw_sdl3_get_texture(win->draw_buffer);
    if (!SDL_SetRenderTarget(win->renderer, texture) ||
        !SDL_SetRenderDrawColor(win->renderer, 0, 0, 0, 255) ||
        !SDL_RenderClear(win->renderer) || !SDL_SetRenderTarget(win->renderer, NULL)) return false;
    uint64_t before = win->presented_frames;
    lv_draw_sdl3_reset_stats(win->display);
    if (!dispatch_event(win, type)) return false;
    capture(win->display);
    const lv_draw_sdl3_stats_t *stats = lv_draw_sdl3_get_stats(win->display);
    bool ok = win->presented_frames > before && pixel(8, 8) == 0x327abc &&
              !stats->draw_failures && (type != SDL_EVENT_RENDER_DEVICE_RESET || stats->glyph_misses);
    printf("%s %s\n", name, ok ? "ok" : "FAIL");
    return ok;
}

static bool minimize_restore(lsaf_window_t *win)
{
    SDL_Window *window = win->window;
    const char *driver = SDL_GetCurrentVideoDriver();
    /* Wayland's xdg-shell can request minimization, but only the compositor
     * can unminimize. Do not leave the test waiting for a user action. */
    bool native = SDL_strcmp(driver, "wayland") != 0 && SDL_MinimizeWindow(window);
    if (native) {
        SDL_SyncWindow(window);
        SDL_PumpEvents();
        native = (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0;
    }
    if (native) {
        if (!SDL_RestoreWindow(window)) {
            printf("native restore FAIL (%s): %s\n", driver, SDL_GetError());
            return false;
        }
        SDL_SyncWindow(window);
        SDL_PumpEvents();
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
            printf("native restore FAIL (%s): window still minimized\n", driver);
            return false;
        }
        printf("native minimize/restore ok\n");
    } else {
        printf("native minimize/restore unavailable (%s), simulating window events\n", driver);
        if (!dispatch_event(win, SDL_EVENT_WINDOW_MINIMIZED)) return false;
    }
    return recovery(win, SDL_EVENT_WINDOW_RESTORED, "restore redraw");
}

/* Windows come and go, resize and lose their textures. */
static bool lifecycle(void)
{
    lsaf_window_t *main_window = lsaf_window_get_main();
    uint32_t units = 0;
    for (int i = 0; i < 40; i++) {
        lsaf_window_t *window = lsaf_window_create("LSAF lifecycle", 300 + i, 200);
        if (!window) return false;
        scene_layers(lv_screen_active());
        lv_refr_now(lsaf_window_get_display(window));
        if (!units) units = unit_count();
        lsaf_window_destroy(window);
        lsaf_window_reap();
        lsaf_window_make_current(main_window);
    }
    if (unit_count() != units) return false; /* released units must be reused */

    /* Offscreen can resize programmatically but cannot change the resizable flag. */
    bool offscreen = !SDL_strcmp(SDL_GetCurrentVideoDriver(), "offscreen");
    lsaf_window_t *window = lsaf_window_create_internal("LSAF resize", 320, 240, offscreen);
    if (!window) return false;
    bool ok = offscreen || lsaf_window_set_resizable(window, true);
    lv_display_t *display = window->display;
    scene_images(lv_screen_active());
    box(lv_screen_active(), 2, 2, 13, 13, lv_color_hex(0x327abc));
    text(lv_screen_active(), 22, 2, 16, "Reset");
    int initial_width = lv_display_get_horizontal_resolution(display);
    for (int i = 1; ok && i <= 20; i++) {
        int w, h;
        if (!SDL_SetWindowSize(window->window, 320 + i * 36, 240 + i * 20)) {
            ok = false;
            break;
        }
        SDL_SyncWindow(window->window);
        lsaf_sdl_display_resize(window);
        capture(display);
        ok = SDL_GetRenderOutputSize(window->renderer, &w, &h) && frame->w == w && frame->h == h &&
             pixel(8, 8) == 0x327abc && !lv_draw_sdl3_get_stats(display)->draw_failures;
    }
    if (!ok || frame->w == initial_width) {
        printf("resize FAIL: %s\n", SDL_GetError());
        ok = false;
    } else {
        ok = minimize_restore(window);
        ok &= recovery(window, SDL_EVENT_RENDER_TARGETS_RESET, "target reset");
        ok &= recovery(window, SDL_EVENT_RENDER_DEVICE_RESET, "device reset");
    }
    lsaf_window_destroy(window);
    lsaf_window_reap();
    lsaf_window_make_current(main_window);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !SDL_strcmp(argv[1], "--golden")) golden_output = argv[2];
    else if (argc == 2 && !SDL_strcmp(argv[1], "--update-golden")) update_golden = true;
    else if (argc != 1) return 2;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            int i = y * 64 + x;
            uint32_t alpha = (x - 32) * (x - 32) + (y - 32) * (y - 32) < 900 ? 255 : (x + y) * 2;
            argb[i] = alpha << 24 | (x * 4) << 16 | (y * 4) << 8 | 0x80;
            rgb565[i] = (uint16_t)((x / 2) << 11 | y << 5 | 16);
            a8[i] = (uint8_t)((x / 8 + y / 8) % 2 ? 255 : x * 2);
        }
    }
    if (!lsaf_init("LSAF render test", WIDTH, HEIGHT)) return 1;
    software = !SDL_strcmp(SDL_GetRendererName(lsaf_window_get_main()->renderer), "software");
    lv_display_t *accelerated = lv_display_get_default();

    static const struct {
        const char *name;
        void (*draw)(lv_obj_t *screen);
    } scenes[] = {
        {"rects", scene_rects}, {"text", scene_text}, {"widgets", scene_widgets},
        {"letters", scene_letters}, {"fallback", scene_fallback},
        {"images", scene_images}, {"layers", scene_layers},
        {"custom", scene_custom}, {"reload", scene_reload}, {"one-pixel", scene_reload},
        {"reload2", scene_reload},
    };
    int failures = 0;
    for (size_t s = 0; s < SDL_arraysize(scenes); s++) {
        lv_draw_sdl3_reset_stats(accelerated);
        render(accelerated, scenes[s].draw);

        const lv_draw_sdl3_stats_t *stats = lv_draw_sdl3_get_stats(accelerated);
        failures += !check(scenes[s].name, stats);
        if (golden_output || update_golden)
            failures += !golden_check(scenes[s].name, frame, golden_output, update_golden, software);
        if (scenes[s].draw == scene_reload && pixel(41, 20) != (revision == 1 ? 0xc06020 : 0x2060c0)) {
            printf("%s FAIL: stale mutable image\n", scenes[s].name);
            failures++;
        }
        /* capture() itself reads the display once. */
        if (scenes[s].draw == scene_letters && (stats->readbacks != 1 || !stats->glyph_hits)) {
            printf("letters FAIL: expected atlas reuse without renderer readbacks\n");
            failures++;
        }
        /* Direct L8, translucent image glyph and oversized clipped glyph.
         * Check contrasting interiors even when running without PNG files. */
        if (scenes[s].draw == scene_fallback &&
            (pixel(20, 250) != 0x141414 || pixel(340, 35) == pixel(348, 35) ||
             pixel(80, 170) == pixel(80, 135) || pixel(80, 170) != pixel(300, 170))) {
            printf("fallback FAIL: missing or incorrectly blended software pixels\n");
            failures++;
        }
        if (scenes[s].draw == scene_fallback &&
            (!stats->fallbacks[LV_DRAW_DSC_TYPE_IMAGE] || stats->runtime_fallbacks < 2 || !stats->glyph_misses)) {
            printf("fallback FAIL: expected early rejection, both runtime paths and native glyph drawing\n");
            failures++;
        }

        char name[32];
        snprintf(name, sizeof(name), "%s+", scenes[s].name);
        touch();
        lv_draw_sdl3_reset_stats(accelerated);
        capture(accelerated);
        failures += !check(name, lv_draw_sdl3_get_stats(accelerated));
        if (golden_output || update_golden)
            failures += !golden_check(name, frame, golden_output, update_golden, software);
    }
    failures += resource_lifetime();
    failures += atlas_lifetime();
    bool alive = lifecycle();
    printf("lifecycle %s\n", alive ? "ok" : "FAIL");
    failures += !alive;
    SDL_DestroySurface(frame);
    lsaf_deinit();
    return failures != 0;
}
