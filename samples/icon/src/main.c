#include "lsaf.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *macro, *glyph, *name, *aliases;
    unsigned code;
} icon_t;

static const icon_t icons[] = {
#define ICON(symbol, name, aliases, code) {#symbol, symbol, name, aliases, code},
#include "icons.inc"
#undef ICON
};

enum { PAGE = 24, INK = 0x172b35, MUTED = 0x526979, TEAL = 0x006d63,
       PALE = 0xd9f5ec, WHITE = 0xffffff, PAPER = 0xf4f7f9, EDGE = 0xdbe5e9 };
static lv_obj_t *query, *clear, *grid, *tiles[PAGE], *empty, *counter, *prev, *next;
static lv_obj_t *preview, *macro, *details, *copy;
static const icon_t *matches[SDL_arraysize(icons)];
static int count, first, selected;

static lv_obj_t *box(lv_obj_t *parent, int w, int h, int background, lv_flex_flow_t flow)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(background), 0);
    lv_obj_set_flex_flow(obj, flow);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(obj, lv_dpx(10), 0);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *str, lsaf_font_family_t family, int size, int color)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, str);
    lv_obj_set_style_text_font(obj, lsaf_font(family, lv_dpx(size)), 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

static lv_obj_t *button(lv_obj_t *parent, const char *symbol, lv_event_cb_t action)
{
    lv_obj_t *obj = box(parent, lv_dpx(44), lv_dpx(44), WHITE, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_radius(obj, lv_dpx(12), 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(PALE), LV_STATE_PRESSED);
    lv_obj_set_style_opa(obj, LV_OPA_30, LV_STATE_DISABLED);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(obj, action, LV_EVENT_CLICKED, NULL);
    label(obj, symbol, LSAF_FONT_ICONS, 23, TEAL);
    return obj;
}

static void select_icon(int index)
{
    selected = index;
    for (int i = 0; i < PAGE; i++)
        lv_obj_set_state(tiles[i], LV_STATE_CHECKED, count && i == selected);
    const icon_t *icon = count ? matches[first + selected] : NULL;
    lv_label_set_text(preview, icon ? icon->glyph : LSAF_ICON_MAGNIFYING_GLASS);
    lv_label_set_text(macro, icon ? icon->macro : "No matching icon");
    if (icon) lv_label_set_text_fmt(details, "U+%04X   /   %s", icon->code, icon->name);
    else lv_label_set_text(details, "Try another name");
    lv_obj_set_state(copy, LV_STATE_DISABLED, !icon);
    lv_label_set_text(lv_obj_get_child(copy, 0), LSAF_ICON_COPY);
}

static void show_page(void)
{
    int end = LV_MIN(first + PAGE, count);
    for (int i = 0; i < PAGE; i++) {
        lv_obj_set_hidden(tiles[i], first + i >= end);
        if (first + i >= end) continue;
        const icon_t *icon = matches[first + i];
        lv_label_set_text(lv_obj_get_child(tiles[i], 0), icon->glyph);
        lv_label_set_text(lv_obj_get_child(tiles[i], 1), icon->name);
    }
    lv_obj_set_hidden(empty, count != 0);
    lv_label_set_text_fmt(counter, "%d–%d of %d", count ? first + 1 : 0, end, count);
    lv_obj_set_state(prev, LV_STATE_DISABLED, first == 0);
    lv_obj_set_state(next, LV_STATE_DISABLED, end == count);
    select_icon(0);
    lv_obj_scroll_to_y(grid, 0, LV_ANIM_OFF);
}

static void search(lv_event_t *event)
{
    (void)event;
    char needle[96];
    SDL_strlcpy(needle, lv_textarea_get_text(query), sizeof(needle));
    lv_obj_set_hidden(clear, !needle[0]);
    SDL_strlwr(needle);
    char *key = needle;
    if (!strncmp(key, "lsaf_icon_", 10)) key += 10;
    for (char *p = key; *p; ++p)
        if (*p == '_' || *p == ' ') *p = '-';
    first = count = 0;
    for (size_t i = 0; i < SDL_arraysize(icons); ++i) {
        const icon_t *icon = &icons[i];
        char hex[10];
        snprintf(hex, sizeof(hex), "u+%04x", icon->code);
        if (strstr(icon->name, key) || strstr(icon->aliases, key) ||
            !strcmp(hex, key) || !strcmp(hex + 2, key))
            matches[count++] = icon;
    }
    show_page();
}

static void reset(lv_event_t *event)
{
    (void)event;
    lv_textarea_set_text(query, "");
    search(NULL);
    lv_group_focus_obj(query);
}

static void browse(lv_event_t *event)
{
    int offset = first + (lv_event_get_target_obj(event) == prev ? -PAGE : PAGE);
    if (offset < 0 || offset >= count) return;
    first = offset;
    show_page();
}

static void choose(lv_event_t *event)
{
    select_icon((int)(intptr_t)lv_event_get_user_data(event));
}

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
/* SDL's web clipboard is local to the canvas. Report browser denials too. */
EM_ASYNC_JS(bool, write_macro, (const char *name), {
    try {
        await navigator.clipboard.writeText(UTF8ToString(name));
        return true;
    } catch (error) {
        return false;
    }
});
#else
static bool write_macro(const char *name)
{
    return SDL_SetClipboardText(name);
}
#endif

static void copy_macro(lv_event_t *event)
{
    (void)event;
    if (!count) return;
    bool ok = write_macro(matches[first + selected]->macro);
    lv_label_set_text(lv_obj_get_child(copy, 0), ok ? LSAF_ICON_CHECK : LSAF_ICON_X);
    lv_label_set_text(details, ok ? "Macro copied" : "Clipboard unavailable");
}

static void resize_tiles(void *data)
{
    (void)data;
    int width = lv_obj_get_content_width(grid);
    int gap = lv_dpx(10);
    int columns = LV_CLAMP(1, (width + gap) / (lv_dpx(106) + gap), 8);
    int side = (width + gap) / columns - gap;
    if (side > 0)
        for (int i = 0; i < PAGE; i++) lv_obj_set_width(tiles[i], side);
}

static void resized(lv_event_t *event)
{
    (void)event;
    /* Flex layout can still be measuring the grid during SIZE_CHANGED. */
    lv_async_call_cancel(resize_tiles, NULL);
    lv_async_call(resize_tiles, NULL);
}

static void finish_search(lv_event_t *event)
{
    (void)event;
    lv_group_focus_obj(grid);
}

static void build(void)
{
    lv_obj_t *root = lv_screen_active();
    lv_obj_remove_style_all(root);
    lv_obj_set_style_text_font(root, lsaf_get_default_font(), 0);
    lv_obj_set_scrollable(root, false);
    lv_obj_set_style_bg_color(root, lv_color_hex(PAPER), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(root, lv_dpx(16), 0);
    lv_obj_set_style_pad_row(root, lv_dpx(12), 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *head = box(root, LV_PCT(100), lv_dpx(44), PAPER, LV_FLEX_FLOW_ROW);
    label(head, LSAF_ICON_SQUARES_FOUR, LSAF_FONT_ICONS, 30, TEAL);
    label(head, "Phosphor", LSAF_FONT_SANS, 24, INK);
    label(head, "Regular", LSAF_FONT_SANS, 15, MUTED);

    lv_obj_t *bar = box(root, LV_PCT(100), lv_dpx(50), WHITE, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_radius(bar, lv_dpx(12), 0);
    lv_obj_set_style_pad_left(bar, lv_dpx(14), 0);
    label(bar, LSAF_ICON_MAGNIFYING_GLASS, LSAF_FONT_ICONS, 23, TEAL);
    query = lv_textarea_create(bar);
    lv_textarea_set_one_line(query, true);
    lv_textarea_set_placeholder_text(query, "Search icons or macros");
    lv_textarea_set_max_length(query, 80);
    lv_obj_set_flex_grow(query, 1);
    lv_obj_set_style_border_width(query, 0, 0);
    lv_obj_set_style_radius(query, 0, 0);
    lv_obj_set_style_pad_hor(query, 0, 0);
    clear = button(bar, LSAF_ICON_X, reset);

    lv_obj_t *nav = box(root, LV_PCT(100), lv_dpx(44), PAPER, LV_FLEX_FLOW_ROW);
    counter = label(nav, "", LSAF_FONT_SANS, 15, MUTED);
    lv_obj_set_flex_grow(counter, 1);
    prev = button(nav, LSAF_ICON_CARET_LEFT, browse);
    next = button(nav, LSAF_ICON_CARET_RIGHT, browse);

    grid = box(root, LV_PCT(100), 0, PAPER, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_grow(grid, 1);
    lv_obj_set_style_outline_width(grid, 0, LV_STATE_FOCUS_KEY);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollable(grid, true);
    lv_obj_set_scroll_dir(grid, LV_DIR_VER);
    for (int i = 0; i < PAGE; ++i) {
        lv_obj_t *tile = tiles[i] = box(grid, lv_dpx(110), lv_dpx(102), WHITE, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_radius(tile, lv_dpx(12), 0);
        lv_obj_set_style_border_width(tile, lv_dpx(1), 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(EDGE), 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(TEAL), LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(tile, lv_color_hex(PALE), LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(tile, lv_color_hex(PALE), LV_STATE_PRESSED);
        lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        label(tile, "", LSAF_FONT_ICONS, 34, INK);
        lv_obj_t *name = label(tile, "", LSAF_FONT_SANS, 13, MUTED);
        lv_obj_set_width(name, LV_PCT(94));
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_event_cb(tile, choose, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
    empty = label(grid, "No matches. Try “cart” or “receipt”.", LSAF_FONT_SANS, 15, MUTED);
    lv_obj_add_event_cb(grid, resized, LV_EVENT_SIZE_CHANGED, NULL);

    lv_obj_t *foot = box(root, LV_PCT(100), LV_SIZE_CONTENT, INK, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_radius(foot, lv_dpx(14), 0);
    lv_obj_set_style_pad_all(foot, lv_dpx(14), 0);
    preview = label(foot, "", LSAF_FONT_ICONS, 38, PALE);
    lv_obj_t *info = box(foot, 0, LV_SIZE_CONTENT, INK, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_grow(info, 1);
    lv_obj_set_style_pad_row(info, lv_dpx(4), 0);
    macro = label(info, "", LSAF_FONT_MONO, 15, WHITE);
    details = label(info, "", LSAF_FONT_SANS, 13, 0xb7dcd6);
    lv_obj_set_width(macro, LV_PCT(100));
    lv_obj_set_width(details, LV_PCT(100));
    copy = button(foot, LSAF_ICON_COPY, copy_macro);
    lv_obj_add_event_cb(query, search, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(query, finish_search, LV_EVENT_READY, NULL);
    lv_group_add_obj(lv_group_get_default(), grid);
    lv_group_focus_obj(grid);
    search(NULL);
    lv_obj_update_layout(root);
    resize_tiles(NULL);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!lsaf_init_resizable("LSAF · Icon browser", 820, 756)) return 1;
    build();
    lsaf_run();
    lv_async_call_cancel(resize_tiles, NULL);
    lsaf_deinit();
    return 0;
}
