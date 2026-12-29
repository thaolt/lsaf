#include "lsaf.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *utf8; uint32_t code; } catalog[] = {
#define ICON(symbol, name, aliases, code) {symbol, code},
#include "../samples/icon/src/icons.inc"
#undef ICON
};

static void check_color(const lv_font_t *font, uint32_t cp, int size)
{
    lv_font_glyph_dsc_t glyph;
    assert(lv_font_get_glyph_dsc(font, &glyph, cp, 0));
    assert(glyph.format == LV_FONT_GLYPH_FORMAT_IMAGE);
    const lv_image_dsc_t *img = lv_font_get_glyph_bitmap(&glyph, NULL, lv_draw_buf_get_cpu_interface());
    assert(img && img->header.cf == LV_COLOR_FORMAT_ARGB8888);
    assert(img->header.w == size && img->header.h == size);
    bool yellow = false, red = false, clear = false;
    for (unsigned i = 0; i < img->data_size; i += 4) {
        const uint8_t *p = img->data + i;
        clear |= p[3] == 0;
        yellow |= p[3] > 240 && p[2] > 240 && p[1] > 160 && p[0] < 120;
        red |= p[3] > 240 && p[2] > 200 && p[1] < 100 && p[0] < 120;
    }
    assert(clear);
    if (cp == 0x1f600) assert(yellow);
    if (cp == 0x1f34e) assert(red);
    lv_font_glyph_release_draw_data(&glyph);
}

int main(int argc, char **argv)
{
    bool color = argc > 1 && !strcmp(argv[1], "color");
    bool emoji = argc < 2 || strcmp(argv[1], "none") != 0;
    assert(lsaf_init("Icon checks", 360, 240));
    assert(!lsaf_font(LSAF_FONT_ICONS, 0) && !lsaf_font(LSAF_FONT_ICONS, 257));
    assert(!strcmp(LSAF_ICON_ARCHIVE_BOX, LSAF_ICON_BOX_ARROW_DOWN));
    assert(sizeof(catalog) / sizeof(*catalog) == 1512);
    for (int size = 16; size <= 32; size += 16) {
        const lv_font_t *icons = lsaf_font(LSAF_FONT_ICONS, size);
        assert(icons && icons == lsaf_font(LSAF_FONT_ICONS, size));
        for (int family = LSAF_FONT_SANS; family <= LSAF_FONT_MONO; family++) {
            const lv_font_t *text = lsaf_font(family, size);
            lv_font_glyph_dsc_t glyph;
            assert(lv_font_get_glyph_dsc(text, &glyph, 0x1ec7, 0) && glyph.resolved_font == text);
            assert(lv_font_get_glyph_dsc(text, &glyph, 0xf015, 0) && glyph.resolved_font != icons);
            const uint32_t examples[] = {0x1f600, 0x1f34e, 0x1f680};
            for (size_t j = 0; j < sizeof(examples) / sizeof(*examples); ++j) {
                bool found = lv_font_get_glyph_dsc(text, &glyph, examples[j], 0);
                assert((found && !glyph.is_placeholder) == emoji);
                if (emoji) {
                    assert(glyph.resolved_font != text && glyph.resolved_font != icons);
                    assert(glyph.adv_w && glyph.box_w && glyph.box_h);
                    if (color) check_color(text, examples[j], size);
                    else assert(glyph.format == LV_FONT_GLYPH_FORMAT_A8);
                }
            }
            for (size_t i = 0; i < sizeof(catalog) / sizeof(*catalog); ++i) {
                const unsigned char *s = (const unsigned char *)catalog[i].utf8;
                uint32_t code = ((s[0] & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63);
                assert(code == catalog[i].code && !s[3]);
                assert(lv_font_get_glyph_dsc(text, &glyph, code, 0));
                assert(glyph.resolved_font == icons && glyph.adv_w && glyph.box_w && glyph.box_h);
            }
        }
    }
    if (color) {
        /* Exceed both cache limits and recheck the original colors after reuse. */
        const lv_font_t *font = lsaf_font(LSAF_FONT_SANS, 32);
        for (uint32_t cp = 0x1f600; cp <= 0x1f63f; ++cp) check_color(font, cp, 32);
        for (uint32_t cp = 0x1f600; cp <= 0x1f606; ++cp)
            check_color(lsaf_font(LSAF_FONT_MONO, 256), cp, 256);
        check_color(font, 0x1f34e, 32);
        check_color(font, 0x1f600, 32);
    }
    lsaf_deinit();
    puts("Phosphor Regular: 1512 icons, both text fallbacks and LVGL symbols passed.");
    return 0;
}
