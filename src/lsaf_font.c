#include "sdl_driver.h"

/* Read-only data and byte counts from font_data.S. */
extern const unsigned char lsaf_sans_data[], lsaf_mono_data[];
extern const uint32_t lsaf_sans_data_size, lsaf_mono_data_size;

typedef struct {
    lv_font_t *sans;
    lv_font_t *mono;
} font_size_t;

static font_size_t sizes[257];
static const lv_font_t *default_font;

const lv_font_t *lsaf_font(lsaf_font_family_t family, int pixels)
{
    if (!lv_is_initialized()) return NULL;
    if (pixels < 1 || pixels > 256) return NULL;
    if (family != LSAF_FONT_SANS && family != LSAF_FONT_MONO) return NULL;

    font_size_t *size = &sizes[pixels];
    lv_font_t **face = family == LSAF_FONT_SANS ? &size->sans : &size->mono;
    if (*face) return *face;

    if (family == LSAF_FONT_SANS) {
        *face = lv_tiny_ttf_create_data(lsaf_sans_data, lsaf_sans_data_size, pixels);
    } else {
        *face = lv_tiny_ttf_create_data_ex(lsaf_mono_data, lsaf_mono_data_size, pixels,
                                           LV_FONT_KERNING_NONE, LV_TINY_TTF_CACHE_GLYPH_CNT);
    }
    if (*face) (*face)->fallback = pixels < 28 ? &lv_font_montserrat_14 : &lv_font_montserrat_32;
    return *face;
}

const lv_font_t *lsaf_get_default_font(void)
{
    return default_font;
}

bool lsaf_set_default_font(const lv_font_t *font)
{
    if (!lv_is_initialized()) return false;
    lsaf_window_t *win = lsaf_window_get_current();
    if (!win || lv_display_get_theme(win->display) != lv_theme_default_get()) return false;
    if (!font) font = lsaf_font(LSAF_FONT_SANS, win->dpi ? lv_display_dpx(win->display, 15) : 15);
    if (!font) return false;

    /* LVGL shares this theme across displays and refreshes its styles in place. */
    lv_obj_t *screen = lv_display_get_screen_active(win->display);
    if (!lv_theme_default_init(win->display, lv_theme_get_color_primary(screen),
                               lv_theme_get_color_secondary(screen), LV_THEME_DEFAULT_DARK, font)) {
        return false;
    }
    default_font = font;
    return true;
}

void lsaf_fonts_destroy(void)
{
    default_font = NULL;
    for (size_t i = 1; i < SDL_arraysize(sizes); i++) {
        lv_tiny_ttf_destroy(sizes[i].sans);
        lv_tiny_ttf_destroy(sizes[i].mono);
        sizes[i] = (font_size_t){0};
    }
}
