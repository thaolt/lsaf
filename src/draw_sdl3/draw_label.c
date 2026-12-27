/* Text: LVGL lays out the label and the font rasterizes each glyph once into
 * an atlas of white coverage, tinted when drawn. */
#include "draw_sdl3_private.h"

static void atlas_reset(sdl_unit_t *u)
{
    SDL_zeroa(u->glyphs);
    u->glyph_count = 0;
    u->atlas_x = u->atlas_y = u->atlas_row = 0;
}

void sdl3_drop_atlas(sdl_unit_t *u)
{
    SDL_DestroyTexture(u->atlas);
    u->atlas = NULL;
    atlas_reset(u);
}

/* Copy coverage into a free atlas region. One pixel of padding separates glyphs. */
static bool atlas_add(sdl_unit_t *u, glyph_t *glyph, const uint8_t *alpha, uint32_t stride)
{
    if (u->atlas_x + glyph->w > ATLAS_SIZE) {
        u->atlas_x = 0;
        u->atlas_y += u->atlas_row + 1;
        u->atlas_row = 0;
    }
    if (u->atlas_y + glyph->h > ATLAS_SIZE) return false;

    uint32_t *pixels = SDL_malloc((size_t)glyph->w * glyph->h * 4);
    if (!pixels) return false;
    for (uint32_t y = 0; y < glyph->h; y++)
        for (uint32_t x = 0; x < glyph->w; x++)
            pixels[y * glyph->w + x] = (uint32_t)alpha[y * stride + x] << 24 | 0xffffff;
    SDL_Rect rect = {u->atlas_x, u->atlas_y, glyph->w, glyph->h};
    bool ok = SDL_UpdateTexture(u->atlas, &rect, pixels, glyph->w * 4);
    SDL_free(pixels);
    if (!ok) return false;

    glyph->x = (uint16_t)u->atlas_x;
    glyph->y = (uint16_t)u->atlas_y;
    u->atlas_x += glyph->w + 1;
    u->atlas_row = SDL_max(u->atlas_row, glyph->h);
    u->stats.upload_bytes += (uint64_t)glyph->w * glyph->h * 4;
    return true;
}

static glyph_t *atlas_slot(sdl_unit_t *u, const glyph_t *key, bool *found)
{
    uint32_t hash = (uint32_t)((uintptr_t)key->font >> 4) * 31 + key->glyph * 2654435761u;
    for (;; hash++) {
        glyph_t *slot = &u->glyphs[hash % ATLAS_SLOTS];
        *found = slot->font == key->font && slot->glyph == key->glyph && slot->font_data == key->font_data &&
                 slot->w == key->w && slot->h == key->h && slot->line_height == key->line_height;
        if (*found || !slot->font) return slot;
    }
}

/* The cached glyph, rasterizing and uploading it on first use. */
static const glyph_t *atlas_glyph(sdl_unit_t *u, lv_draw_glyph_dsc_t *dsc)
{
    lv_font_glyph_dsc_t *g = dsc->g;
    const lv_font_t *font = g->resolved_font;
    glyph_t key = {font, font->dsc, g->gid.index, g->box_w, g->box_h, font->line_height, 0, 0};
    if (!u->atlas) {
        u->atlas = SDL_CreateTexture(u->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                     ATLAS_SIZE, ATLAS_SIZE);
        if (!u->atlas) return NULL;
        SDL_SetTextureBlendMode(u->atlas, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(u->atlas, SDL_SCALEMODE_NEAREST);
        u->stats.textures_created++;
    }

    bool found;
    glyph_t *slot = atlas_slot(u, &key, &found);
    if (found) {
        u->stats.glyph_hits++;
        return slot;
    }
    u->stats.glyph_misses++;

    const uint8_t *alpha;
    uint32_t stride;
    lv_draw_buf_mapping_t mapping = {0};
    if (lv_font_has_static_bitmap_internal(font) && g->format == LV_FONT_GLYPH_FORMAT_A8) {
        g->req_raw_bitmap = 1;
        alpha = lv_font_get_glyph_static_bitmap_internal(g);
        stride = g->stride ? g->stride : g->box_w;
    } else {
        lv_draw_buf_t *bitmap = (lv_draw_buf_t *)lv_font_get_glyph_bitmap_internal(g, dsc->_draw_buf,
                                                                                   lv_draw_buf_get_cpu_interface());
        if (!bitmap || lv_draw_buf_map(bitmap, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) return NULL;
        alpha = mapping.data;
        stride = mapping.stride;
    }

    /* The atlas and its table have fixed bounds: start over when either fills. */
    bool added = alpha && u->glyph_count < ATLAS_SLOTS * 3 / 4 && atlas_add(u, &key, alpha, stride);
    if (alpha && !added) {
        atlas_reset(u);
        u->stats.glyph_flushes++;
        slot = atlas_slot(u, &key, &found);
        added = atlas_add(u, &key, alpha, stride);
    }
    if (mapping.buf) lv_draw_buf_unmap(&mapping);
    if (!added) return NULL;
    *slot = key;
    u->glyph_count++;
    return slot;
}

static void draw_glyph(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip, lv_draw_glyph_dsc_t *dsc)
{
    switch (dsc->format) {
    case LV_FONT_GLYPH_FORMAT_NONE:
#if LV_USE_FONT_PLACEHOLDER
        if (dsc->bg_coords) {
            lv_draw_border_dsc_t border;
            lv_draw_border_dsc_init(&border);
            border.color = dsc->color;
            border.opa = dsc->opa;
            border.width = 1;
            sdl3_draw_border(&u->base, layer, clip, &border, dsc->bg_coords);
        }
#endif
        break;
    case LV_FONT_GLYPH_FORMAT_A1:
    case LV_FONT_GLYPH_FORMAT_A2:
    case LV_FONT_GLYPH_FORMAT_A3:
    case LV_FONT_GLYPH_FORMAT_A4:
    case LV_FONT_GLYPH_FORMAT_A8: {
        if (dsc->g->box_w > ATLAS_MAX_GLYPH || dsc->g->box_h > ATLAS_MAX_GLYPH) goto unsupported;
        const glyph_t *glyph = atlas_glyph(u, dsc);
        if (!glyph) break;
        SDL_FRect src = {glyph->x, glyph->y, glyph->w, glyph->h};
        SDL_FRect dst = sdl3_rect(layer, dsc->letter_coords);
        dst.w = src.w;
        dst.h = src.h;
        sdl3_copy(u, u->atlas, &src, &dst, dsc->color, dsc->opa);
        break;
    }
    case LV_FONT_GLYPH_FORMAT_IMAGE: {
        lv_draw_image_dsc_t image;
        lv_draw_image_dsc_init(&image);
        image.opa = dsc->opa;
        image.src = lv_font_get_glyph_bitmap_internal(dsc->g, dsc->_draw_buf, lv_draw_buf_get_cpu_interface());
        if (!image.src || lv_image_decoder_get_info(image.src, &image.header) != LV_RESULT_OK) break;
        image.image_area = *dsc->letter_coords;
        sdl3_draw_image(&u->base, layer, clip, &image, dsc->letter_coords);
        break;
    }
    default:
    unsupported:
        sdl3_unsupported(u, layer, LV_DRAW_DSC_TYPE_LETTER);
        break;
    }
}

static void glyph_cb(lv_layer_t *layer, const lv_area_t *clip, lv_draw_glyph_dsc_t *glyph,
                     lv_draw_fill_dsc_t *fill, const lv_area_t *fill_area, void *data)
{
    sdl_unit_t *u = data;
    if (glyph) draw_glyph(u, layer, clip, glyph);
    if (fill && fill_area) sdl3_draw_fill(&u->base, layer, clip, fill, fill_area);
}

void sdl3_draw_label(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_label_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;
    lv_draw_label_iterate_characters(layer, clip, dsc, coords, glyph_cb, u);
}
