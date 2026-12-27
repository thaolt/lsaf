/* Images and layer composition. Images in memory are converted and uploaded
 * once. Files and draw buffers, such as a canvas, can change at any time and
 * are uploaded each time they are drawn. */
#include "draw_sdl3_private.h"
#include "src/draw/sw/lv_draw_sw_private.h"

static const lv_color_t white = {0xff, 0xff, 0xff};

bool sdl3_image_format_supported(lv_color_format_t cf)
{
    switch (cf) {
    case LV_COLOR_FORMAT_ARGB8888:
    case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
    case LV_COLOR_FORMAT_XRGB8888:
    case LV_COLOR_FORMAT_RGB888:
    case LV_COLOR_FORMAT_RGB565:
    case LV_COLOR_FORMAT_RGB565A8:
    case LV_COLOR_FORMAT_A8:
        return true;
    default:
        return false;
    }
}

static bool alpha_only(lv_color_format_t cf)
{
    return cf == LV_COLOR_FORMAT_A8;
}

/* Convert to straight ARGB8888, applying the recolor. A8 becomes white
 * coverage for the caller to tint. */
static SDL_Texture *convert(sdl_unit_t *u, lv_draw_buf_t *buffer, const lv_draw_image_dsc_t *dsc)
{
    lv_draw_buf_mapping_t map;
    if (lv_draw_buf_map(buffer, NULL, LV_DRAW_BUF_ACCESS_READ, &map) != LV_RESULT_OK) return NULL;
    uint32_t w = buffer->header.w, h = buffer->header.h;
    lv_color_format_t cf = buffer->header.cf;
    bool premultiplied = cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED ||
                         (buffer->header.flags & LV_IMAGE_FLAGS_PREMULTIPLIED);
    uint32_t mix = dsc->recolor_opa > LV_OPA_MIN && !alpha_only(cf) ? dsc->recolor_opa : 0;
    SDL_Texture *texture = NULL;
    uint32_t *pixels = SDL_malloc((size_t)w * h * 4);
    for (uint32_t y = 0; pixels && y < h; y++) {
        const uint8_t *row = map.data + (size_t)y * map.stride;
        for (uint32_t x = 0; x < w; x++) {
            uint32_t a = 255, r = 255, g = 255, b = 255;
            if (cf == LV_COLOR_FORMAT_A8) {
                a = row[x];
            } else if (cf == LV_COLOR_FORMAT_RGB565 || cf == LV_COLOR_FORMAT_RGB565A8) {
                uint16_t c = ((const uint16_t *)row)[x];
                r = (c >> 11) * 255 / 31;
                g = ((c >> 5) & 63) * 255 / 63;
                b = (c & 31) * 255 / 31;
                if (cf == LV_COLOR_FORMAT_RGB565A8) a = map.alpha[(size_t)y * (map.stride / 2) + x];
            } else {
                const uint8_t *p = row + (size_t)x * (cf == LV_COLOR_FORMAT_RGB888 ? 3 : 4);
                b = p[0];
                g = p[1];
                r = p[2];
                if (cf != LV_COLOR_FORMAT_RGB888 && cf != LV_COLOR_FORMAT_XRGB8888) a = p[3];
            }
            if (premultiplied && a && a < 255) {
                r = SDL_min(255, r * 255 / a);
                g = SDL_min(255, g * 255 / a);
                b = SDL_min(255, b * 255 / a);
            }
            if (mix && (cf == LV_COLOR_FORMAT_RGB565 || cf == LV_COLOR_FORMAT_RGB565A8)) {
                /* Software rendering recolors 16-bit images at 16 bits. */
                uint32_t r5 = ((dsc->recolor.red >> 3) * mix + (r >> 3) * (255 - mix)) >> 8;
                uint32_t g6 = ((dsc->recolor.green >> 2) * mix + (g >> 2) * (255 - mix)) >> 8;
                uint32_t b5 = ((dsc->recolor.blue >> 3) * mix + (b >> 3) * (255 - mix)) >> 8;
                r = r5 * 255 / 31;
                g = g6 * 255 / 63;
                b = b5 * 255 / 31;
            } else if (mix) {
                r = (dsc->recolor.red * mix + r * (255 - mix)) >> 8;
                g = (dsc->recolor.green * mix + g * (255 - mix)) >> 8;
                b = (dsc->recolor.blue * mix + b * (255 - mix)) >> 8;
            }
            pixels[(size_t)y * w + x] = a << 24 | r << 16 | g << 8 | b;
        }
    }
    if (pixels) texture = sdl3_upload(u, pixels, (int)w, (int)h, (int)w * 4);
    SDL_free(pixels);
    lv_draw_buf_unmap(&map);
    return texture;
}

/* Place an image at area, applying LVGL's pivot, scale and rotation. */
static void composite(sdl_unit_t *u, const lv_layer_t *layer, SDL_Texture *texture,
                      const lv_draw_image_dsc_t *dsc, const lv_area_t *area, lv_color_format_t cf)
{
    float sx = dsc->scale_x / 256.0f, sy = dsc->scale_y / 256.0f;
    SDL_FRect dst = sdl3_rect(layer, area);
    SDL_GetTextureSize(texture, &dst.w, &dst.h); /* never stretched to the area */
    SDL_FPoint center = {dsc->pivot.x * sx, dsc->pivot.y * sy};
    dst.x += dsc->pivot.x - center.x;
    dst.y += dsc->pivot.y - center.y;
    dst.w *= sx;
    dst.h *= sy;
    bool transformed = dsc->rotation || dsc->scale_x != LV_SCALE_NONE || dsc->scale_y != LV_SCALE_NONE;
    if (transformed) {
        /* LVGL transforms pixel indexes while SDL samples pixel centers. Shift
         * by the difference, half a destination pixel and half a source one. */
        float angle = dsc->rotation / 10.0f * SDL_PI_F / 180.0f;
        float hx = sx / 2, hy = sy / 2;
        dst.x += 0.5f - (hx * SDL_cosf(angle) - hy * SDL_sinf(angle));
        dst.y += 0.5f - (hx * SDL_sinf(angle) + hy * SDL_cosf(angle));
    }
    SDL_SetTextureScaleMode(texture, transformed && dsc->antialias ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);

    lv_color_t color = alpha_only(cf) ? dsc->recolor : white;
    uint8_t opa = dsc->opa >= LV_OPA_MAX ? 255 : dsc->opa;
    SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
    SDL_GetTextureBlendMode(texture, &blend);
    /* Premultiplied layers fade all four channels together. */
    if (blend == SDL_BLENDMODE_BLEND_PREMULTIPLIED) color = (lv_color_t){opa, opa, opa};
    SDL_SetTextureColorMod(texture, color.red, color.green, color.blue);
    SDL_SetTextureAlphaMod(texture, opa);
    if (!SDL_RenderTextureRotated(u->renderer, texture, NULL, &dst, dsc->rotation / 10.0, &center, SDL_FLIP_NONE))
        sdl3_failure(u, SDL_GetError());
}

/* Applications may reuse the memory of an image for another one without
 * telling LVGL, so the key samples the content: all of a small image, about a
 * thousand words of a large one. */
static uint32_t fingerprint(const uint8_t *data, uint32_t size)
{
    uint32_t hash = 2166136261u, words = size / 4;
    uint32_t step = words / 1024 + 1;
    for (uint32_t i = 0; i < words; i += step) {
        uint32_t word;
        SDL_memcpy(&word, data + i * 4, 4);
        hash = (hash ^ word) * 16777619u;
    }
    for (uint32_t i = size > 16 ? size - 16 : 0; i < size; i++) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

/* The key of a cacheable source, an image in memory. */
static bool image_key(const lv_draw_image_dsc_t *dsc, cache_key_t *key)
{
    SDL_zerop(key);
    if (lv_image_src_get_type(dsc->src) != LV_IMAGE_SRC_VARIABLE) return false;
    const lv_image_dsc_t *image = dsc->src;
    key->kind = KEY_IMAGE;
    key->ptr = image->data;
    key->v[0] = image->header.w;
    key->v[1] = image->header.h;
    key->v[2] = image->header.cf | image->header.stride << 16;
    if (dsc->recolor_opa > LV_OPA_MIN) {
        key->v[3] = dsc->recolor.red << 16 | dsc->recolor.green << 8 | dsc->recolor.blue;
        key->v[4] = dsc->recolor_opa;
    }
    key->v[5] = (int32_t)fingerprint(image->data, image->data_size);
    return true;
}

static bool draw_hit(sdl_unit_t *u, const lv_layer_t *layer, const lv_draw_image_dsc_t *dsc, const lv_area_t *area)
{
    cache_key_t key;
    if (!image_key(dsc, &key)) return false;
    SDL_Texture *texture = sdl3_cache_get(u, &key);
    if (!texture) return false;
    composite(u, layer, texture, dsc, area, dsc->header.cf);
    return true;
}

/* Called by LVGL's helpers with decoded pixels: the whole image, a tile of it
 * or a part decoded on its own. */
static void image_cb(lv_layer_t *layer, const lv_draw_image_dsc_t *dsc, const lv_image_decoder_dsc_t *decoder,
                     lv_draw_image_sup_t *sup, const lv_area_t *area, const lv_area_t *clip, void *data)
{
    sdl_unit_t *u = data;
    lv_draw_buf_t *decoded = (lv_draw_buf_t *)decoder->decoded;
    if (!decoded) {
        sdl3_failure(u, "decoder returned no pixels");
        return;
    }
    if (!sdl3_begin(u, layer, clip)) return;
    SDL_Texture *texture = lv_draw_sdl3_get_texture(decoded);
    if (texture && decoded->ifc == &u->ifc && dsc->recolor_opa <= LV_OPA_MIN) {
        composite(u, layer, texture, dsc, area, decoded->header.cf);
        return;
    }
    if (!sdl3_image_format_supported(decoded->header.cf)) goto software;

    bool whole = decoded->header.w == (uint32_t)lv_area_get_width(area) &&
                 decoded->header.h == (uint32_t)lv_area_get_height(area) &&
                 decoded->header.w == dsc->header.w && decoded->header.h == dsc->header.h;
    cache_key_t key;
    bool cacheable = whole && image_key(dsc, &key);
    texture = cacheable && dsc->tile ? sdl3_cache_get(u, &key) : NULL;
    bool keep = texture != NULL;
    if (!texture) {
        texture = convert(u, decoded, dsc);
        if (!texture) goto software;
        keep = cacheable && sdl3_cache_put(u, &key, texture);
    }
    composite(u, layer, texture, dsc, area, decoded->header.cf);
    if (!keep) SDL_DestroyTexture(texture);
    return;

software:
    /* The decoder may have produced a different format from its header.
     * Reuse its current tile, including the original transform and clipping. */
    if (sdl3_map_fallback(u, layer, clip)) {
        lv_draw_sw_image_core(layer, dsc, decoder, sup, area, clip, NULL);
        lv_draw_buf_unmap(&layer->draw_buf_mapping);
    }
}

void sdl3_draw_image(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_image_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN) return;
    if (dsc->tile) {
        lv_draw_image_tiled_helper(layer, clip, dsc, coords, image_cb, NULL, u);
    } else {
        /* A cache hit avoids decoding the source again. */
        cache_key_t key;
        if (image_key(dsc, &key)) {
            if (!sdl3_begin(u, layer, clip)) return;
            if (draw_hit(u, layer, dsc, coords)) return;
        }
        lv_draw_image_normal_helper(layer, clip, dsc, coords, image_cb, NULL, u);
    }
}

void sdl3_draw_layer(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_image_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    lv_draw_buf_t *source = ((const lv_layer_t *)dsc->src)->draw_buf;
    if (!source || dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;

    SDL_Texture *texture = lv_draw_sdl3_get_texture(source);
    if (texture) {
        composite(u, layer, texture, dsc, coords, source->header.cf);
        return;
    }
    texture = convert(u, source, dsc);
    if (texture) composite(u, layer, texture, dsc, coords, source->header.cf);
    else if (sdl3_map_fallback(u, layer, clip)) {
        lv_draw_sw_layer(layer, clip, dsc, coords);
        lv_draw_buf_unmap(&layer->draw_buf_mapping);
    }
    SDL_DestroyTexture(texture);
}
