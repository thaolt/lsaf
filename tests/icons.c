#include "lsaf.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *utf8; uint32_t code; } catalog[] = {
#define ICON(symbol, name, aliases, code) {symbol, code},
#include "../samples/icon/src/icons.inc"
#undef ICON
};

int main(void)
{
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
            for (size_t i = 0; i < sizeof(catalog) / sizeof(*catalog); ++i) {
                const unsigned char *s = (const unsigned char *)catalog[i].utf8;
                uint32_t code = ((s[0] & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63);
                assert(code == catalog[i].code && !s[3]);
                assert(lv_font_get_glyph_dsc(text, &glyph, code, 0));
                assert(glyph.resolved_font == icons && glyph.adv_w && glyph.box_w && glyph.box_h);
            }
        }
    }
    lsaf_deinit();
    puts("Phosphor Regular: 1512 icons, both text fallbacks and LVGL symbols passed.");
    return 0;
}
