#include "sdl_driver.h"

/* Only the built-in Twemoji Mozilla font goes through this COLRv0 reader.
 * Tiny TTF still owns cmap lookup, outlines and antialiased layer masks. */
typedef struct {
    const uint8_t *data;
    uint32_t size;
} table_t;

typedef struct {
    lv_font_t font;
    lv_font_t *outlines;
    table_t loca, glyf;
    const uint8_t *bases, *layers, *colors;
    unsigned base_count, layer_count, color_count, pixels;
} emoji_face_t;

static unsigned u16(const uint8_t *p)
{
    return (unsigned)p[0] * 256 + p[1];
}

static uint32_t u32(const uint8_t *p)
{
    return ((uint32_t)u16(p) << 16) | u16(p + 2);
}

static const uint8_t *span(table_t t, uint32_t offset, uint32_t size)
{
    return offset <= t.size && size <= t.size - offset ? t.data + offset : NULL;
}

static table_t table(table_t file, const char tag[4])
{
    for (unsigned i = 0; i < u16(file.data + 4); ++i) {
        const uint8_t *record = span(file, 12 + 16 * i, 16);
        if (!record) break;
        if (SDL_memcmp(record, tag, 4)) continue;
        uint32_t size = u32(record + 12);
        const uint8_t *data = span(file, u32(record + 8), size);
        if (data) return (table_t){data, size};
    }
    return (table_t){0};
}

static bool read_tables(emoji_face_t *face, table_t file, table_t colr)
{
    table_t head = table(file, "head");
    table_t cpal = table(file, "CPAL");
    face->loca = table(file, "loca");
    face->glyf = table(file, "glyf");
    /* The bundled artwork uses a 512-unit em and long glyph offsets. */
    if (head.size < 54 || u16(head.data + 18) != 512 || u16(head.data + 50) != 1 ||
        colr.size < 14 || u16(colr.data) != 0 || cpal.size < 14 || !u16(cpal.data + 4)) return false;
    face->base_count = u16(colr.data + 2);
    face->layer_count = u16(colr.data + 12);
    face->bases = span(colr, u32(colr.data + 4), 6 * face->base_count);
    face->layers = span(colr, u32(colr.data + 8), 4 * face->layer_count);
    unsigned first = u16(cpal.data + 12);
    face->color_count = u16(cpal.data + 2);
    if (first + face->color_count > u16(cpal.data + 6)) return false;
    const uint8_t *colors = span(cpal, u32(cpal.data + 8), 4 * (first + face->color_count));
    if (!colors || !face->bases || !face->layers || !face->loca.size || !face->glyf.size) return false;
    face->colors = colors + 4 * first;
    return true;
}

static bool describe(const lv_font_t *font, lv_font_glyph_dsc_t *out, uint32_t cp, uint32_t next)
{
    (void)next;
    const emoji_face_t *face = font->dsc;
    lv_font_glyph_dsc_t base;
    if (!lv_font_get_glyph_dsc(face->outlines, &base, cp, 0)) return false;
    unsigned lo = 0, hi = face->base_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        const uint8_t *record = face->bases + 6 * mid;
        unsigned id = u16(record);
        if (id < base.gid.index) lo = mid + 1;
        else if (id > base.gid.index) hi = mid;
        else {
            if (!u16(record + 4) || u16(record + 2) + u16(record + 4) > face->layer_count) return false;
            *out = (lv_font_glyph_dsc_t){
                .format = LV_FONT_GLYPH_FORMAT_IMAGE, .gid.src = record,
                .adv_w = face->pixels, .box_w = face->pixels, .box_h = face->pixels,
                .ofs_y = -(int)((face->pixels + 4) / 8)
            };
            return true;
        }
    }
    return false;
}

/* Source-over with straight alpha. CPAL and LVGL ARGB8888 both store BGRA bytes. */
static void blend(uint8_t *dst, const uint8_t *color, unsigned coverage)
{
    unsigned alpha = (coverage * color[3] + 127) / 255;
    if (!alpha) return;
    unsigned back = (dst[3] * (255 - alpha) + 127) / 255;
    for (int c = 0; c < 3; ++c)
        dst[c] = (color[c] * alpha + dst[c] * back + (alpha + back) / 2) / (alpha + back);
    dst[3] = alpha + back;
}

static bool paint(const emoji_face_t *face, const uint8_t *layer, uint8_t *pixels)
{
    unsigned id = u16(layer), palette = u16(layer + 2);
    const uint8_t *loc = span(face->loca, 4 * id, 8);
    if (!loc || palette >= face->color_count) return false;
    if (u32(loc) == u32(loc + 4)) return true;
    const uint8_t *bounds = span(face->glyf, u32(loc), 10);
    if (!bounds) return false;
    int side = face->pixels;
    /* Match Tiny TTF's floor-rounded bitmap origin relative to the baseline. */
    int x0 = (int)SDL_floorf((int16_t)u16(bounds + 2) * side / 512.0f);
    int y0 = side - (side + 4) / 8 + (int)SDL_floorf(-(int16_t)u16(bounds + 8) * side / 512.0f);
    lv_font_glyph_dsc_t mask = {.resolved_font = face->outlines, .gid.index = id,
                                .format = LV_FONT_GLYPH_FORMAT_A8};
    lv_draw_buf_t *buf = (lv_draw_buf_t *)lv_font_get_glyph_bitmap(&mask, NULL, lv_draw_buf_get_cpu_interface());
    lv_draw_buf_mapping_t map;
    bool ok = buf && lv_draw_buf_map(buf, NULL, LV_DRAW_BUF_ACCESS_READ, &map) == LV_RESULT_OK;
    if (ok) {
        const uint8_t *color = face->colors + 4 * palette;
        int width = LV_MIN(side - x0, lv_area_get_width(&map.area));
        int height = LV_MIN(side - y0, lv_area_get_height(&map.area));
        for (int y = LV_MAX(0, -y0); y < height; ++y) {
            for (int x = LV_MAX(0, -x0); x < width; ++x)
                blend(pixels + 4 * ((y0 + y) * side + x0 + x), color, map.data[y * map.stride + x]);
        }
        lv_draw_buf_unmap(&map);
    }
    lv_font_glyph_release_draw_data(&mask);
    return ok;
}

/* A shared FIFO bounds storage across all sizes. Descriptors point to immutable
 * COLR records until draw time, so measuring a long label cannot evict its images. */
typedef struct {
    lv_image_dsc_t image;
    const void *record;
} cached_t;

static cached_t cache[48];
static unsigned oldest, count, bytes;

static void evict(void)
{
    cached_t *slot = &cache[oldest];
    lsaf_image_invalidate(&slot->image);
    bytes -= slot->image.data_size;
    SDL_free((void *)slot->image.data);
    *slot = (cached_t){0};
    oldest = (oldest + 1) % SDL_arraysize(cache);
    count--;
}

static const void *bitmap(lv_font_glyph_dsc_t *glyph, lv_draw_buf_t *buf, const lv_draw_buf_interface_t *ifc)
{
    (void)buf;
    (void)ifc;
    const emoji_face_t *face = glyph->resolved_font->dsc;
    const uint8_t *record = glyph->gid.src;
    unsigned side = face->pixels, size = side * side * 4;
    for (unsigned i = 0; i < count; ++i) {
        cached_t *slot = &cache[(oldest + i) % SDL_arraysize(cache)];
        if (slot->record == record && slot->image.header.w == side) return &slot->image;
    }
    while (count == SDL_arraysize(cache) || bytes + size > 1024 * 1024) evict();
    uint8_t *data = SDL_calloc(1, size);
    if (!data) return NULL;
    unsigned first = u16(record + 2);
    for (unsigned i = 0; i < u16(record + 4); ++i) {
        if (!paint(face, face->layers + 4 * (first + i), data)) {
            SDL_free(data);
            return NULL;
        }
    }
    cached_t *slot = &cache[(oldest + count) % SDL_arraysize(cache)];
    slot->record = record;
    slot->image = (lv_image_dsc_t){
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .flags = LSAF_IMAGE_CACHEABLE,
                   .cf = LV_COLOR_FORMAT_ARGB8888, .w = side, .h = side, .stride = side * 4},
        .data = data, .data_size = size
    };
    bytes += size;
    count++;
    return &slot->image;
}

lv_font_t *lsaf_emoji_create(const unsigned char *data, uint32_t length, int pixels)
{
    if (length < 12) return NULL;
    table_t file = {data, length};
    table_t colr = table(file, "COLR");
    lv_font_t *ttf = lv_tiny_ttf_create_data_ex(data, length, pixels, LV_FONT_KERNING_NONE,
                                               LV_TINY_TTF_CACHE_GLYPH_CNT);
    if (!ttf || !colr.data) return ttf;
    emoji_face_t *face = SDL_calloc(1, sizeof(*face));
    if (!face || !read_tables(face, file, colr)) {
        SDL_free(face);
        lv_tiny_ttf_destroy(ttf);
        return NULL;
    }
    face->outlines = ttf;
    face->pixels = pixels;
    face->font = (lv_font_t){.dsc = face, .get_glyph_dsc = describe, .get_glyph_bitmap = bitmap,
                             .line_height = ttf->line_height, .base_line = ttf->base_line};
    return &face->font;
}

void lsaf_emoji_destroy(lv_font_t *font)
{
    if (!font) return;
    if (font->get_glyph_bitmap == bitmap) {
        emoji_face_t *face = (emoji_face_t *)font->dsc;
        while (count) evict();
        lv_tiny_ttf_destroy(face->outlines);
        SDL_free(face);
    } else lv_tiny_ttf_destroy(font);
}
