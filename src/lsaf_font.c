#include "sdl_driver.h"

/* Read-only data and byte counts from font_data.S. */
extern const unsigned char lsaf_sans_data[], lsaf_mono_data[], lsaf_icons_data[], lsaf_emoji_data[];
extern const uint32_t lsaf_sans_data_size, lsaf_mono_data_size, lsaf_icons_data_size, lsaf_emoji_data_size;

typedef struct {
    lv_font_t *sans;
    lv_font_t *mono;
    lv_font_t *icons;
    lv_font_t *emoji;
    lv_font_t symbols;
} font_size_t;

static font_size_t sizes[257];
static const lv_font_t *default_font;
static lv_theme_t *theme;

static void settle_popup(void *data)
{
    lv_obj_t *list = data;
    if (lv_obj_is_hidden(list)) return;
    lv_obj_update_layout(list);
    lv_obj_readjust_scroll(list, LV_ANIM_OFF);
}

static void free_popup_style(lv_event_t *event)
{
    lv_async_call_cancel(settle_popup, lv_event_get_current_target(event));
    lv_style_t *style = lv_event_get_user_data(event);
    lv_obj_remove_style(lv_event_get_current_target(event), style, 0);
    lv_style_reset(style);
    lv_free(style);
}

/* Keep the style on the list so application-local overrides still take priority. */
static lv_style_t *popup_style(lv_obj_t *list)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(list); i++) {
        lv_event_dsc_t *dsc = lv_obj_get_event_dsc(list, i);
        if (lv_event_dsc_get_cb(dsc) == free_popup_style)
            return lv_event_dsc_get_user_data(dsc);
    }
    lv_style_t *style = lv_malloc(sizeof(*style));
    if (!style) return NULL;
    lv_style_init(style);
    lv_obj_add_event_cb(list, free_popup_style, LV_EVENT_DELETE, style);
    return style;
}

static void dropdown_ready(lv_event_t *event)
{
    lv_obj_t *dropdown = lv_event_get_current_target(event);
    if (lv_event_get_target(event) != dropdown) return;
    lv_obj_t *list = lv_dropdown_get_list(dropdown);
    lv_style_t *style = popup_style(list);
    if (!style) return;
    lv_obj_remove_style(list, style, 0);
    lv_style_reset(style);
    lv_style_set_max_height(style, lv_display_dpx(lv_obj_get_display(list), 2 * LV_DPI_DEF));

    /* LVGL reparents the list before READY, then uses absolute Y for vertical
     * popups. Convert to the parent content origin on every open. */
    lv_dir_t dir = lv_dropdown_get_dir(dropdown);
    if (dir == LV_DIR_TOP || dir == LV_DIR_BOTTOM) {
        lv_obj_t *parent = lv_obj_get_parent(list);
        lv_area_t coords;
        lv_obj_get_coords(parent, &coords);
        int32_t offset = lv_obj_get_scroll_y(parent) - coords.y1 -
                         lv_obj_get_style_space_top(parent, LV_PART_MAIN);
        lv_style_set_translate_y(style, offset);
    }
    lv_obj_add_style(list, style, 0);
    /* LVGL scrolls to the selected row after READY. Clamp once the final
     * height is known so a selection near the end doesn't leave blank rows. */
    lv_async_call_cancel(settle_popup, list);
    lv_async_call(settle_popup, list);
}

static void apply_theme(lv_theme_t *current, lv_obj_t *obj)
{
    (void)current;
    if (!lv_obj_check_type(obj, &lv_dropdown_class)) return;
    lv_obj_remove_event_cb(obj, dropdown_ready);
    lv_obj_add_event_cb(obj, dropdown_ready, LV_EVENT_READY, NULL);
}

static void refresh_theme(void)
{
    lv_theme_copy(theme, lv_theme_default_get());
    lv_theme_set_parent(theme, lv_theme_default_get());
    lv_theme_set_apply_cb(theme, apply_theme);
}

bool lsaf_theme_attach(lv_display_t *display)
{
    if (!theme) {
        theme = lv_theme_create();
        if (!theme) return false;
        refresh_theme();
    }
    lv_display_set_theme(display, theme);
    return true;
}

const lv_font_t *lsaf_font(lsaf_font_family_t family, int pixels)
{
    if (!lv_is_initialized()) return NULL;
    if (pixels < 1 || pixels > 256) return NULL;
    if (family != LSAF_FONT_SANS && family != LSAF_FONT_MONO && family != LSAF_FONT_ICONS)
        return NULL;

    font_size_t *size = &sizes[pixels];
    if (!size->icons) {
        size->icons = lv_tiny_ttf_create_data_ex(lsaf_icons_data, lsaf_icons_data_size, pixels,
                                                 LV_FONT_KERNING_NONE, LV_TINY_TTF_CACHE_GLYPH_CNT);
        if (!size->icons) return NULL;
        /* Copy the descriptor only. The shared Montserrat data stays immutable. */
        size->symbols = pixels < 28 ? lv_font_montserrat_14 : lv_font_montserrat_32;
        size->symbols.fallback = size->icons;
    }
    if (family == LSAF_FONT_ICONS) return size->icons;
    lv_font_t **face = family == LSAF_FONT_SANS ? &size->sans : &size->mono;
    if (*face) return *face;

    if (family == LSAF_FONT_SANS) {
        *face = lv_tiny_ttf_create_data(lsaf_sans_data, lsaf_sans_data_size, pixels);
    } else {
        *face = lv_tiny_ttf_create_data_ex(lsaf_mono_data, lsaf_mono_data_size, pixels,
                                           LV_FONT_KERNING_NONE, LV_TINY_TTF_CACHE_GLYPH_CNT);
    }
    if (*face && lsaf_emoji_data_size && !size->emoji) {
        size->emoji = lv_tiny_ttf_create_data_ex(lsaf_emoji_data, lsaf_emoji_data_size, pixels,
                                                 LV_FONT_KERNING_NONE, LV_TINY_TTF_CACHE_GLYPH_CNT);
        size->icons->fallback = size->emoji;
    }
    if (*face) (*face)->fallback = &size->symbols;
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
    if (!win || lv_display_get_theme(win->display) != theme) return false;
    if (!font) font = lsaf_font(LSAF_FONT_SANS, win->dpi ? lv_display_dpx(win->display, 15) : 15);
    if (!font) return false;

    /* LVGL shares this theme across displays and refreshes its styles in place. */
    lv_obj_t *screen = lv_display_get_screen_active(win->display);
    if (!lv_theme_default_init(win->display, lv_theme_get_color_primary(screen),
                               lv_theme_get_color_secondary(screen), LV_THEME_DEFAULT_DARK, font)) {
        return false;
    }
    refresh_theme();
    lv_obj_report_style_change(NULL);
    default_font = font;
    return true;
}

void lsaf_fonts_destroy(void)
{
    if (theme) lv_theme_delete(theme);
    theme = NULL;
    default_font = NULL;
    for (size_t i = 1; i < SDL_arraysize(sizes); i++) {
        lv_tiny_ttf_destroy(sizes[i].sans);
        lv_tiny_ttf_destroy(sizes[i].mono);
        lv_tiny_ttf_destroy(sizes[i].icons);
        lv_tiny_ttf_destroy(sizes[i].emoji);
        sizes[i] = (font_size_t){0};
    }
}
