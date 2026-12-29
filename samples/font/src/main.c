#include "lsaf.h"

static bool mono;
static lv_obj_t *switch_label;
static lv_obj_t *title;

static void toggle(lv_event_t *event)
{
    (void)event;
    const lv_font_t *font = lsaf_font(mono ? LSAF_FONT_SANS : LSAF_FONT_MONO, 15);
    if (font && lsaf_set_default_font(font)) {
        mono = !mono;
        lv_label_set_text(title, mono ? "Noto Sans Mono" : "Noto Sans");
        lv_label_set_text(switch_label, mono ? "Use Noto Sans" : "Use Noto Sans Mono");
    }
}

static lv_obj_t *label(int x, int y, const char *text, const lv_font_t *font, int color)
{
    lv_obj_t *obj = lv_label_create(lv_screen_active());
    lv_label_set_text(obj, text);
    if (font) lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_pos(obj, x, y);
    return obj;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!lsaf_init("LSAF - Font sample", 400, 600)) return 1;

    const lv_font_t *heading = lsaf_font(LSAF_FONT_SANS, 27);
    const lv_font_t *caption = lsaf_font(LSAF_FONT_SANS, 13);
    const lv_font_t *code = lsaf_font(LSAF_FONT_MONO, 16);
    if (!heading || !caption || !code) {
        lsaf_deinit();
        return 1;
    }

    const int ink = 0x17283e, accent = 0x096b67;
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0xf7f9fc), 0);
    label(24, 22, "LSAF   /   TYPE SAMPLE", caption, accent);
    title = label(24, 46, "Noto Sans", heading, ink);
    label(24, 111, "ENGLISH", caption, accent);
    label(24, 134, "The quick brown fox jumps\nover the lazy dog. 0123456789", NULL, ink);
    label(24, 203, "TIẾNG VIỆT", caption, accent);
    label(24, 226, "Xin chào thế giới! Đường đến Hà Nội.\nCà phê sữa đá  •  35.000 ₫", NULL, ink);
    label(24, 295, "VIETNAMESE TONE MARKS", caption, accent);
    label(24, 318, "a à á ả ã ạ    ă ằ ắ ẳ ẵ ặ\nơ ờ ớ ở ỡ ợ    ư ừ ứ ử ữ ự", NULL, ink);
    label(24, 387, "NOTO SANS MONO", caption, accent);
    label(24, 410, "0123456789  |  1.250.000 ₫\nABCDEFGHIJ  |  Tiếng Việt", code, ink);
    label(24, 478, LV_SYMBOL_HOME "   " LV_SYMBOL_SETTINGS "   " LV_SYMBOL_OK
          "   " LV_SYMBOL_WIFI "   " LV_SYMBOL_TRASH "   LVGL symbols", NULL, ink);

    lv_font_glyph_dsc_t emoji;
    if (lv_font_get_glyph_dsc(heading, &emoji, 0x1f600, 0))
        label(24, 497, "😀  😂  🐱  🍎  🌍  🚀", lsaf_font(LSAF_FONT_SANS, 21), accent);

    lv_obj_t *button = lv_button_create(lv_screen_active());
    lv_obj_set_size(button, 352, 48);
    lv_obj_set_pos(button, 24, 526);
    lv_obj_set_style_bg_color(button, lv_color_hex(accent), 0);
    switch_label = lv_label_create(button);
    lv_label_set_text(switch_label, "Use Noto Sans Mono");
    lv_obj_center(switch_label);
    lv_obj_add_event_cb(button, toggle, LV_EVENT_CLICKED, NULL);

    lsaf_run();
    lsaf_deinit();
    return 0;
}
