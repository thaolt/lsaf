/* Text: LVGL lays out the label and the font rasterizes each glyph once into
 * an atlas of white coverage, tinted when drawn. */
#include "draw_sdl3_private.h"
#include "src/draw/sw/blend/lv_draw_sw_blend_private.h"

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

void lv_draw_sdl3_drop_font(lv_draw_unit_t *unit, const lv_font_t *font)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (!u || !u->atlas || !font) return;
    for (size_t i = 0; i < ATLAS_SLOTS; i++) {
        if (u->glyphs[i].font == font) {
            /* Holes would break linear probing. Rebuild this window's atlas. */
            sdl3_drop_atlas(u);
            return;
        }
    }
}

static uint32_t *coverage_pixels(const glyph_t *glyph, const uint8_t *alpha, uint32_t stride)
{
    if ((size_t)glyph->w * glyph->h > SIZE_MAX / sizeof(uint32_t)) return NULL;
    uint32_t *pixels = SDL_malloc((size_t)glyph->w * glyph->h * 4);
    if (!pixels) return NULL;
    for (uint32_t y = 0; y < glyph->h; y++)
        for (uint32_t x = 0; x < glyph->w; x++)
            pixels[y * glyph->w + x] = (uint32_t)alpha[y * stride + x] << 24 | 0xffffff;
    return pixels;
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

    uint32_t *pixels = coverage_pixels(glyph, alpha, stride);
    if (!pixels) return false;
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

/* A glyph outside the atlas budget can still use a standalone texture.
 * If upload fails, blend the same coverage on the CPU before releasing it. */
static void draw_uncached(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip,
                          const lv_draw_glyph_dsc_t *dsc, const glyph_t *key,
                          const uint8_t *alpha, uint32_t stride)
{
    lv_area_t visible;
    if (!lv_area_intersect(&visible, clip, dsc->letter_coords)) return;
    /* Bound temporary RGBA storage to one atlas. Huge glyphs can still
     * blend their visible portion without expanding the entire bitmap. */
    uint32_t *pixels = NULL;
    if (key->w <= ATLAS_SIZE && key->h <= ATLAS_SIZE) pixels = coverage_pixels(key, alpha, stride);
    SDL_Texture *texture = pixels ? sdl3_upload(u, pixels, key->w, key->h, key->w * 4) : NULL;
    SDL_free(pixels);
    if (texture) {
        SDL_FRect dst = sdl3_rect(layer, dsc->letter_coords);
        sdl3_copy(u, texture, NULL, &dst, dsc->color, dsc->opa);
        SDL_DestroyTexture(texture);
        return;
    }

    if (sdl3_map_fallback(u, layer, &visible)) {
        lv_draw_sw_blend_dsc_t blend = {0};
        blend.color = dsc->color;
        blend.opa = dsc->opa;
        blend.mask_buf = alpha;
        blend.mask_stride = stride;
        blend.mask_area = blend.blend_area = dsc->letter_coords;
        blend.mask_res = LV_DRAW_SW_MASK_RES_CHANGED;
        lv_draw_sw_blend(layer, &visible, &blend);
        lv_draw_buf_unmap(&layer->draw_buf_mapping);
    }
    /* Readback resets the target's clip. Restore it for the next glyph. */
    sdl3_begin(u, layer, clip);
}

static void draw_bitmap(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip, lv_draw_glyph_dsc_t *dsc)
{
    lv_font_glyph_dsc_t *g = dsc->g;
    const lv_font_t *font = g->resolved_font;
    glyph_t key = {font, font->dsc, g->gid.index, g->box_w, g->box_h, font->line_height, 0, 0};
    glyph_t *slot = NULL;
    bool found = false;
    if (key.w <= ATLAS_MAX_GLYPH && key.h <= ATLAS_MAX_GLYPH) {
        if (!u->atlas) {
            u->atlas = SDL_CreateTexture(u->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                         ATLAS_SIZE, ATLAS_SIZE);
            if (u->atlas) {
                SDL_SetTextureBlendMode(u->atlas, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(u->atlas, SDL_SCALEMODE_NEAREST);
                u->stats.textures_created++;
            }
        }
        if (u->atlas) slot = atlas_slot(u, &key, &found);
    }
    if (found) {
        u->stats.glyph_hits++;
    } else {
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
            if (!bitmap || lv_draw_buf_map(bitmap, NULL, LV_DRAW_BUF_ACCESS_READ, &mapping) != LV_RESULT_OK) {
                sdl3_failure(u, "cannot read glyph bitmap");
                return;
            }
            alpha = mapping.data;
            stride = mapping.stride;
        }

        bool added = false;
        if (alpha && slot) {
            added = u->glyph_count < ATLAS_SLOTS * 3 / 4 && atlas_add(u, &key, alpha, stride);
            if (!added) {
                atlas_reset(u);
                u->stats.glyph_flushes++;
                slot = atlas_slot(u, &key, &found);
                added = atlas_add(u, &key, alpha, stride);
            }
        }
        if (!alpha) sdl3_failure(u, "missing glyph coverage");
        else if (!added) draw_uncached(u, layer, clip, dsc, &key, alpha, stride);
        if (mapping.buf) lv_draw_buf_unmap(&mapping);
        if (!added) return;
        *slot = key;
        u->glyph_count++;
    }
    SDL_FRect src = {slot->x, slot->y, slot->w, slot->h};
    SDL_FRect dst = sdl3_rect(layer, dsc->letter_coords);
    sdl3_copy(u, u->atlas, &src, &dst, dsc->color, dsc->opa);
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
    case LV_FONT_GLYPH_FORMAT_A8:
        draw_bitmap(u, layer, clip, dsc);
        break;
    case LV_FONT_GLYPH_FORMAT_IMAGE: {
        lv_draw_image_dsc_t image;
        lv_draw_image_dsc_init(&image);
        image.opa = dsc->opa;
        image.recolor = dsc->color;
        image.src = lv_font_get_glyph_bitmap_internal(dsc->g, dsc->_draw_buf, lv_draw_buf_get_cpu_interface());
        if (!image.src || lv_image_decoder_get_info(image.src, &image.header) != LV_RESULT_OK) {
            sdl3_failure(u, "invalid image glyph");
            break;
        }
        image.image_area = *dsc->letter_coords;
        sdl3_draw_image(&u->base, layer, clip, &image, dsc->letter_coords);
        sdl3_begin(u, layer, clip);
        break;
    }
    default:
        sdl3_failure(u, "unknown glyph format");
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

void sdl3_draw_letter(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_letter_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;

    lv_draw_glyph_dsc_t glyph;
    lv_draw_glyph_dsc_init(&glyph);
    glyph.opa = dsc->opa;
    glyph.color = dsc->color;
    glyph.pivot = dsc->pivot;
    lv_point_t pos = {coords->x1, coords->y1};
    lv_draw_unit_draw_letter_internal(layer, clip, &glyph, &pos, dsc->font, dsc->unicode, glyph_cb, u);
    if (glyph._draw_buf) lv_draw_buf_destroy(glyph._draw_buf);
}

void sdl3_draw_label(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_label_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;
    lv_draw_label_iterate_characters(layer, clip, dsc, coords, glyph_cb, u);
}
