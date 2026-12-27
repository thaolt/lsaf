/* The draw unit, its texture-backed draw buffers and shared helpers. */
#include "draw_sdl3_private.h"

/* ---- Descriptor selection ---------------------------------------------- */

/* Descriptors are drawn with SDL only into texture targets. CPU buffers, such
 * as a canvas, go to the software unit. So does everything declined below:
 * LVGL maps the target, which reads it back, draws and uploads it again. That
 * keeps drawing order and blending correct at a cost. */
static void sdl3_unsupported(sdl_unit_t *u, const lv_layer_t *layer, lv_draw_dsc_type_t type)
{
    static const char *const names[] = {"none", "fill", "border", "box shadow", "letter", "label", "image",
                                        "layer", "line", "arc", "triangle", "mask rectangle", "blur"};
    u->stats.fallbacks[type]++;
    if (u->logged[type]) return;
    u->logged[type] = true;
    SDL_Log("LSAF SDL3 draw: software fallback for %s (%dx%d target)",
            (size_t)type < SDL_arraysize(names) ? names[type] : "other",
            (int)lv_area_get_width(&layer->buf_area), (int)lv_area_get_height(&layer->buf_area));
}

static bool accept(lv_draw_unit_t *unit, const lv_layer_t *layer, lv_draw_dsc_type_t type, bool supported)
{
    if (!sdl3_is_target(layer)) return false;
    if (!supported) sdl3_unsupported((sdl_unit_t *)unit, layer, type);
    return supported;
}

static bool can_fill(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_fill_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_FILL, dsc->grad.dir <= LV_GRAD_DIR_HOR);
}

static bool can_border(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_border_dsc_t *dsc)
{
    (void)dsc;
    return accept(unit, layer, LV_DRAW_DSC_TYPE_BORDER, true);
}

static bool can_box_shadow(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_box_shadow_dsc_t *dsc)
{
    (void)dsc;
    return accept(unit, layer, LV_DRAW_DSC_TYPE_BOX_SHADOW, true);
}

static bool text_supported(int32_t rotation)
{
#if LV_USE_FREETYPE && LV_USE_VECTOR_GRAPHIC && LV_USE_THORVG
    /* A bitmap font can resolve through a vector fallback. */
    (void)rotation;
    return false;
#else
    return rotation % 3600 == 0;
#endif
}

static bool can_letter(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_letter_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_LETTER, text_supported(dsc->rotation));
}

static bool can_label(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_label_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_LABEL, text_supported(dsc->rotation));
}

static bool image_supported(const lv_draw_image_dsc_t *dsc)
{
    return !dsc->bitmap_mask_src && !dsc->clip_radius && !dsc->skew_x && !dsc->skew_y &&
           dsc->blend_mode == LV_BLEND_MODE_NORMAL;
}

static bool can_image(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_image_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_IMAGE,
                  image_supported(dsc) && !dsc->colorkey && sdl3_image_format_supported(dsc->header.cf));
}

static bool can_layer(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_image_dsc_t *dsc)
{
    const lv_layer_t *src = dsc->src;
    bool supported = image_supported(dsc);
    if (src->draw_buf && lv_draw_sdl3_get_texture(src->draw_buf)) {
        /* Recoloring is baked into converted pixels, not textures already on the GPU. */
        supported = supported && dsc->recolor_opa <= LV_OPA_MIN;
    } else if (src->draw_buf) {
        supported = supported && sdl3_image_format_supported(src->color_format);
    }
    return accept(unit, layer, LV_DRAW_DSC_TYPE_LAYER, supported);
}

static bool can_line(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_line_dsc_t *dsc)
{
    (void)dsc;
    return accept(unit, layer, LV_DRAW_DSC_TYPE_LINE, true);
}

static bool can_arc(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_arc_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_ARC, !dsc->img_src);
}

static bool can_triangle(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_triangle_dsc_t *dsc)
{
    return accept(unit, layer, LV_DRAW_DSC_TYPE_TRIANGLE, dsc->grad.dir <= LV_GRAD_DIR_HOR);
}

static bool can_mask_rect(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_mask_rect_dsc_t *dsc)
{
    (void)dsc;
    return accept(unit, layer, LV_DRAW_DSC_TYPE_MASK_RECTANGLE,
                  sdl3_is_target(layer) && sdl3_can_mask((sdl_unit_t *)unit, layer));
}

static bool can_blur(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_draw_blur_dsc_t *dsc)
{
    (void)dsc;
    return accept(unit, layer, LV_DRAW_DSC_TYPE_BLUR, false);
}

static const lv_draw_unit_draw_cbs_t callbacks = {
    .draw_fill_cb = sdl3_draw_fill, .can_draw_fill_cb = can_fill,
    .draw_border_cb = sdl3_draw_border, .can_draw_border_cb = can_border,
    .draw_box_shadow_cb = sdl3_draw_box_shadow, .can_draw_box_shadow_cb = can_box_shadow,
    .draw_letter_cb = sdl3_draw_letter, .can_draw_letter_cb = can_letter,
    .draw_label_cb = sdl3_draw_label, .can_draw_label_cb = can_label,
    .draw_image_cb = sdl3_draw_image, .can_draw_image_cb = can_image,
    .draw_layer_cb = sdl3_draw_layer, .can_draw_layer_cb = can_layer,
    .draw_line_cb = sdl3_draw_line, .can_draw_line_cb = can_line,
    .draw_arc_cb = sdl3_draw_arc, .can_draw_arc_cb = can_arc,
    .draw_triangle_cb = sdl3_draw_triangle, .can_draw_triangle_cb = can_triangle,
    .draw_mask_rect_cb = sdl3_draw_mask_rect, .can_draw_mask_rect_cb = can_mask_rect,
    .can_draw_blur_cb = can_blur,
};

/* ---- Drawing helpers ---------------------------------------------------- */

void sdl3_failure(sdl_unit_t *u, const char *reason)
{
    u->stats.draw_failures++;
    SDL_Log("LSAF SDL3 draw failed: %s", reason);
}

/* LVGL has already dispatched the descriptor. Map only the visible part of
 * this operation, relative to the layer, just like LVGL's map_layer(). */
bool sdl3_map_fallback(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip)
{
    lv_area_t area;
    if (!lv_area_intersect(&area, clip, &layer->buf_area)) return false;
    lv_area_move(&area, -layer->buf_area.x1, -layer->buf_area.y1);
    if (lv_draw_buf_map(layer->draw_buf, &area, LV_DRAW_BUF_ACCESS_RW, &layer->draw_buf_mapping) != LV_RESULT_OK) {
        sdl3_failure(u, "cannot map software fallback target");
        return false;
    }
    u->stats.runtime_fallbacks++;
    return true;
}

bool sdl3_is_target(const lv_layer_t *layer)
{
    return layer->draw_buf && lv_draw_sdl3_get_texture(layer->draw_buf);
}

bool sdl3_begin(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip)
{
    lv_area_t area;
    if (!lv_area_intersect(&area, clip, &layer->buf_area)) return false;
    SDL_Rect rect = {area.x1 - layer->buf_area.x1, area.y1 - layer->buf_area.y1,
                     lv_area_get_width(&area), lv_area_get_height(&area)};
    if (!SDL_SetRenderTarget(u->renderer, lv_draw_sdl3_get_texture(layer->draw_buf)) ||
        !SDL_SetRenderClipRect(u->renderer, &rect)) {
        sdl3_failure(u, SDL_GetError());
        return false;
    }
    u->stats.draws++;
    return true;
}

SDL_FRect sdl3_rect(const lv_layer_t *layer, const lv_area_t *area)
{
    return (SDL_FRect){(float)(area->x1 - layer->buf_area.x1), (float)(area->y1 - layer->buf_area.y1),
                       (float)lv_area_get_width(area), (float)lv_area_get_height(area)};
}

void sdl3_fill_rect(sdl_unit_t *u, const lv_layer_t *layer, const lv_area_t *area, lv_color_t color, lv_opa_t opa)
{
    if (area->x2 < area->x1 || area->y2 < area->y1) return;
    SDL_FRect rect = sdl3_rect(layer, area);
    SDL_SetRenderDrawBlendMode(u->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(u->renderer, color.red, color.green, color.blue, opa >= LV_OPA_MAX ? 255 : opa);
    if (!SDL_RenderFillRect(u->renderer, &rect)) sdl3_failure(u, SDL_GetError());
}

void sdl3_copy(sdl_unit_t *u, SDL_Texture *texture, const SDL_FRect *src, const SDL_FRect *dst,
               lv_color_t color, lv_opa_t opa)
{
    SDL_SetTextureColorMod(texture, color.red, color.green, color.blue);
    SDL_SetTextureAlphaMod(texture, opa >= LV_OPA_MAX ? 255 : opa);
    if (!SDL_RenderTexture(u->renderer, texture, src, dst)) sdl3_failure(u, SDL_GetError());
}

/* ---- Textures and caches ------------------------------------------------ */

static uint32_t texture_bytes(SDL_Texture *texture)
{
    float w = 0, h = 0;
    SDL_GetTextureSize(texture, &w, &h);
    return (uint32_t)w * (uint32_t)h * 4;
}

SDL_Texture *sdl3_upload(sdl_unit_t *u, const void *pixels, int w, int h, int pitch)
{
    SDL_Texture *texture = SDL_CreateTexture(u->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!texture || !SDL_UpdateTexture(texture, NULL, pixels, pitch)) {
        SDL_Log("LSAF SDL3 draw: cannot create a %dx%d texture: %s", w, h, SDL_GetError());
        SDL_DestroyTexture(texture);
        return NULL;
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    u->stats.textures_created++;
    u->stats.upload_bytes += (uint64_t)w * h * 4;
    return texture;
}

static void cache_remove(sdl_unit_t *u, uint32_t i)
{
    SDL_DestroyTexture(u->cache[i].texture);
    u->cache_bytes -= u->cache[i].bytes;
    u->cache[i] = u->cache[--u->cache_count];
}

/* lv_image_cache_drop() sends the original source, or NULL for all images.
 * Walk backwards because cache_remove fills each hole from the last slot. */
static void draw_unit_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_INVALIDATE_AREA) return;
    sdl_unit_t *u = lv_event_get_current_target(event);
    const void *src = lv_event_get_param(event);
    for (uint32_t i = u->cache_count; i > 0; i--) {
        const cache_key_t *key = &u->cache[i - 1].key;
        if (key->kind == KEY_IMAGE && (!src || key->ptr == src)) cache_remove(u, i - 1);
    }
}

SDL_Texture *sdl3_cache_get(sdl_unit_t *u, const cache_key_t *key)
{
    for (uint32_t i = 0; i < u->cache_count; i++) {
        if (!SDL_memcmp(&u->cache[i].key, key, sizeof(*key))) {
            u->cache[i].used = ++u->clock;
            u->stats.cache_hits++;
            return u->cache[i].texture;
        }
    }
    u->stats.cache_misses++;
    return NULL;
}

bool sdl3_cache_put(sdl_unit_t *u, const cache_key_t *key, SDL_Texture *texture)
{
    uint32_t bytes = texture_bytes(texture);
    if (bytes > CACHE_BYTES) return false;
    while (u->cache_count == CACHE_ENTRIES || u->cache_bytes + bytes > CACHE_BYTES) {
        uint32_t oldest = 0;
        for (uint32_t i = 1; i < u->cache_count; i++)
            if (u->cache[i].used < u->cache[oldest].used) oldest = i;
        cache_remove(u, oldest);
    }
    u->cache[u->cache_count++] = (cache_entry_t){*key, texture, bytes, ++u->clock};
    u->cache_bytes += bytes;
    return true;
}

SDL_Texture *sdl3_raster(sdl_unit_t *u, lv_display_t *display, int w, int h, raster_cb_t cb, const void *dsc)
{
    lv_draw_buf_t *buffer = lv_draw_buf_create_layer(lv_draw_buf_get_cpu_interface(), w, h, LV_COLOR_FORMAT_ARGB8888);
    if (!buffer) {
        sdl3_failure(u, "cannot allocate shape buffer");
        return NULL;
    }
    lv_draw_buf_clear(buffer, NULL);

    lv_layer_t layer;
    lv_layer_init(&layer);
    layer.display = display;
    layer.draw_buf = buffer;
    layer.color_format = LV_COLOR_FORMAT_ARGB8888;
    layer.buf_area = (lv_area_t){0, 0, w - 1, h - 1};
    layer._clip_area = layer.phy_clip_area = layer.buf_area;
    cb(&layer, dsc, &layer.buf_area);

    SDL_Texture *texture = sdl3_upload(u, lv_draw_buf_cpu_get(buffer)->data, w, h, buffer->header.stride);
    lv_draw_buf_destroy(buffer);
    if (!texture) sdl3_failure(u, "cannot upload shape texture");
    return texture;
}

/* ---- Draw buffers ------------------------------------------------------- */

/* Displays and layers are render targets. Alpha layers hold premultiplied
 * pixels, which is what SDL's blending leaves in a transparent target. Opaque
 * layers default to RGB565 in LVGL but are kept at full precision here. Other
 * formats, such as straight alpha or A8, stay in CPU memory. */
static lv_draw_buf_t *alloc_target(const lv_draw_buf_interface_t *ifc, uint32_t w, uint32_t h, lv_color_format_t cf)
{
    sdl_unit_t *u = ifc->ctx;
    if (cf != LV_COLOR_FORMAT_XRGB8888 && cf != LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED &&
        cf != LV_COLOR_FORMAT_RGB565)
        return lv_draw_buf_cpu_alloc(ifc, w, h, cf);

    SDL_PixelFormat format = cf == LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED ? SDL_PIXELFORMAT_ARGB8888
                                                                          : SDL_PIXELFORMAT_XRGB8888;
    sdl_buf_t *buf = lv_malloc_zeroed(sizeof(*buf));
    if (!buf) return NULL;
    for (uint32_t i = 0; i < u->pool_count; i++) {
        SDL_Texture *texture = u->pool[i];
        if ((uint32_t)texture->w == w && (uint32_t)texture->h == h && texture->format == format) {
            u->pool_bytes -= w * h * 4;
            SDL_memmove(&u->pool[i], &u->pool[i + 1], (--u->pool_count - i) * sizeof(u->pool[0]));
            buf->texture = texture;
            break;
        }
    }
    if (!buf->texture) {
        buf->texture = SDL_CreateTexture(u->renderer, format, SDL_TEXTUREACCESS_TARGET, (int)w, (int)h);
        if (!buf->texture) {
            SDL_Log("LSAF SDL3 draw: cannot create a %ux%u target: %s", (unsigned)w, (unsigned)h, SDL_GetError());
            lv_free(buf);
            return NULL;
        }
        u->stats.textures_created++;
    }
    SDL_SetTextureBlendMode(buf->texture, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    buf->base.header.magic = LV_DRAW_BUF_HEADER_MAGIC;
    buf->base.header.w = w;
    buf->base.header.h = h;
    buf->base.header.cf = cf;
    buf->base.header.stride = lv_draw_buf_get_stride(ifc, w, cf);
    return &buf->base;
}

static lv_draw_buf_t *alloc_layer(const lv_draw_buf_interface_t *ifc, uint32_t w, uint32_t h, lv_color_format_t cf)
{
    lv_draw_buf_t *buffer = alloc_target(ifc, w, h, cf);
    if (buffer && !buffer->is_cpu_buf) ((sdl_buf_t *)buffer)->layer = true;
    return buffer;
}

static void free_buffer(const lv_draw_buf_interface_t *ifc, lv_draw_buf_t *buffer)
{
    if (buffer->is_cpu_buf) {
        lv_draw_buf_cpu_free(ifc, buffer);
        return;
    }
    sdl_unit_t *u = ifc->ctx;
    sdl_buf_t *buf = (sdl_buf_t *)buffer;
    /* Layers come and go every frame, so keep their targets for reuse. */
    uint32_t bytes = buffer->header.w * buffer->header.h * 4;
    if (u->renderer && buf->layer && bytes <= POOL_BYTES / 4) {
        while (u->pool_count == POOL_ENTRIES || u->pool_bytes + bytes > POOL_BYTES) {
            u->pool_bytes -= texture_bytes(u->pool[0]);
            SDL_DestroyTexture(u->pool[0]);
            SDL_memmove(&u->pool[0], &u->pool[1], --u->pool_count * sizeof(u->pool[0]));
        }
        u->pool[u->pool_count++] = buf->texture;
        u->pool_bytes += bytes;
    } else if (u->renderer) {
        SDL_DestroyTexture(buf->texture);
    }
    buf->base.header.magic = 0;
    lv_free(buf);
}

static lv_result_t clear_buffer(const lv_draw_buf_interface_t *ifc, lv_draw_buf_t *buffer, const lv_area_t *area)
{
    if (buffer->is_cpu_buf) return LV_RESULT_INVALID;
    sdl_unit_t *u = ifc->ctx;
    SDL_FRect rect = {(float)area->x1, (float)area->y1, (float)lv_area_get_width(area), (float)lv_area_get_height(area)};
    if (!SDL_SetRenderTarget(u->renderer, ((sdl_buf_t *)buffer)->texture)) return LV_RESULT_INVALID;
    SDL_SetRenderClipRect(u->renderer, NULL);
    SDL_SetRenderDrawBlendMode(u->renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(u->renderer, 0, 0, 0, 0);
    if (!SDL_RenderFillRect(u->renderer, &rect)) sdl3_failure(u, SDL_GetError());
    return LV_RESULT_OK;
}

static SDL_PixelFormat mapped_format(const lv_draw_buf_t *buffer)
{
    return buffer->header.cf == LV_COLOR_FORMAT_RGB565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB8888;
}

/* CPU access to a target is a copy of the area, read back now and uploaded on
 * unmap. LVGL's software blending steps rows by the buffer's stride, not the
 * mapping's, so the copy keeps that stride. */
static lv_result_t map_buffer(const lv_draw_buf_interface_t *ifc, lv_draw_buf_t *buffer, const lv_area_t *area,
                              lv_draw_buf_access_t access, lv_draw_buf_mapping_t *mapping)
{
    if (buffer->is_cpu_buf) return lv_draw_buf_cpu_map(ifc, buffer, area, access, mapping);
    sdl_unit_t *u = ifc->ctx;
    int w = lv_area_get_width(area), h = lv_area_get_height(area);
    int stride = (int)buffer->header.stride;
    uint8_t *pixels = lv_malloc((size_t)stride * h);
    if (!pixels) return LV_RESULT_INVALID;

    if (access != LV_DRAW_BUF_ACCESS_WRITE) {
        SDL_Rect rect = {area->x1, area->y1, w, h};
        SDL_Surface *surface = NULL;
        if (SDL_SetRenderTarget(u->renderer, ((sdl_buf_t *)buffer)->texture)) {
            SDL_SetRenderClipRect(u->renderer, NULL);
            surface = SDL_RenderReadPixels(u->renderer, &rect);
        }
        if (!surface || !SDL_ConvertPixels(w, h, surface->format, surface->pixels, surface->pitch,
                                           mapped_format(buffer), pixels, stride)) {
            SDL_Log("LSAF SDL3 draw: readback failed: %s", SDL_GetError());
            SDL_DestroySurface(surface);
            lv_free(pixels);
            return LV_RESULT_INVALID;
        }
        SDL_DestroySurface(surface);
        u->stats.readbacks++;
        u->stats.readback_bytes += (uint64_t)w * h * 4;
    }
    mapping->data = pixels;
    mapping->stride = stride;
    return LV_RESULT_OK;
}

static void unmap_buffer(const lv_draw_buf_interface_t *ifc, lv_draw_buf_mapping_t *mapping)
{
    if (mapping->buf->is_cpu_buf) return;
    sdl_unit_t *u = ifc->ctx;
    if (mapping->access != LV_DRAW_BUF_ACCESS_READ) {
        SDL_Rect rect = {mapping->area.x1, mapping->area.y1, lv_area_get_width(&mapping->area),
                         lv_area_get_height(&mapping->area)};
        SDL_Texture *texture = ((sdl_buf_t *)mapping->buf)->texture;
        const void *pixels = mapping->data;
        int pitch = (int)mapping->stride;
        uint32_t *converted = NULL;
        if (mapped_format(mapping->buf) == SDL_PIXELFORMAT_RGB565) {
            converted = SDL_malloc((size_t)rect.w * rect.h * 4);
            if (converted && SDL_ConvertPixels(rect.w, rect.h, SDL_PIXELFORMAT_RGB565, pixels, pitch,
                                               SDL_PIXELFORMAT_XRGB8888, converted, rect.w * 4)) {
                pixels = converted;
                pitch = rect.w * 4;
            } else {
                texture = NULL;
            }
        }
        /* Queued commands must not run after the upload. */
        SDL_FlushRenderer(u->renderer);
        if (texture && SDL_UpdateTexture(texture, &rect, pixels, pitch))
            u->stats.upload_bytes += (uint64_t)rect.w * rect.h * 4;
        else
            sdl3_failure(u, "cannot upload a software drawing");
        SDL_free(converted);
    }
    lv_free(mapping->data);
}

SDL_Texture *lv_draw_sdl3_get_texture(const lv_draw_buf_t *buffer)
{
    if (!buffer || buffer->is_cpu_buf || !buffer->ifc || buffer->ifc->free_cb != free_buffer) return NULL;
    return ((const sdl_buf_t *)buffer)->texture;
}

/* ---- Unit lifetime ------------------------------------------------------ */

lv_draw_unit_t *lv_draw_sdl3_create(SDL_Renderer *renderer)
{
    /* LVGL cannot remove a single unit, so reuse the ones released by closed windows. */
    sdl_unit_t *u = NULL;
    for (lv_draw_unit_t *unit = lv_draw_unit_get_next(NULL); unit; unit = lv_draw_unit_get_next(unit)) {
        if (unit->draw_cbs == &callbacks && !((sdl_unit_t *)unit)->renderer) {
            u = (sdl_unit_t *)unit;
            break;
        }
    }
    if (!u) {
        u = lv_draw_create_unit(sizeof(*u));
        if (!u) return NULL;
        u->base.name = "SDL3";
        u->base.draw_cbs = &callbacks;
        u->base.event_cb = draw_unit_event;
        u->base.fallback = lv_draw_sw_get_draw_unit();
        u->base.explicit_only = true;
        u->base.layer_alpha_cf = LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
        u->ifc = (lv_draw_buf_interface_t){
            .alloc_display_cb = alloc_target,
            .alloc_layer_cb = alloc_layer,
            .alloc_image_cb = lv_draw_buf_cpu_alloc,
            .alloc_glyph_cb = lv_draw_buf_cpu_alloc,
            .free_cb = free_buffer,
            .import_cb = lv_draw_buf_cpu_import,
            .import_unaligned_cb = lv_draw_buf_import_copy,
            .map_cb = map_buffer,
            .unmap_cb = unmap_buffer,
            .clear_cb = clear_buffer,
            .ctx = u,
        };
        u->base.buf_ifc = &u->ifc;
    }
    u->renderer = renderer;
    SDL_zero(u->stats);
    SDL_zeroa(u->logged);
    u->mask_blend_checked = false;
    return &u->base;
}

void lv_draw_sdl3_drop_caches(lv_draw_unit_t *unit)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    while (u->cache_count) cache_remove(u, u->cache_count - 1);
    while (u->pool_count) SDL_DestroyTexture(u->pool[--u->pool_count]);
    u->pool_bytes = 0;
    sdl3_drop_atlas(u);
}

void lv_draw_sdl3_destroy(lv_draw_unit_t *unit)
{
    if (!unit) return;
    lv_draw_sdl3_drop_caches(unit);
    ((sdl_unit_t *)unit)->renderer = NULL;
}

/* ---- Diagnostics -------------------------------------------------------- */

static sdl_unit_t *display_unit(lv_display_t *display)
{
    lv_draw_unit_t *unit = lv_display_get_draw_unit(display);
    return unit && unit->draw_cbs == &callbacks ? (sdl_unit_t *)unit : NULL;
}

const lv_draw_sdl3_stats_t *lv_draw_sdl3_get_stats(lv_display_t *display)
{
    sdl_unit_t *u = display_unit(display);
    return u ? &u->stats : NULL;
}

void lv_draw_sdl3_reset_stats(lv_display_t *display)
{
    sdl_unit_t *u = display_unit(display);
    if (u) SDL_zero(u->stats);
}

void lv_draw_sdl3_print_stats(lv_display_t *display, uint64_t frames)
{
    sdl_unit_t *u = display_unit(display);
    if (!u || frames < 1) return;
    const lv_draw_sdl3_stats_t *s = &u->stats;
    uint64_t fallbacks = 0;
    for (int i = 0; i < LV_DRAW_DSC_TYPE_COUNT; i++) fallbacks += s->fallbacks[i];
    SDL_Log("%" SDL_PRIu64 " frames, %" SDL_PRIu64 " readbacks (%" SDL_PRIu64 " B)",
            frames, s->readbacks, s->readback_bytes);
    SDL_Log("per frame: draws %.1f, uploads %.0f B, readbacks %.2f (%.0f B), fallbacks %.2f",
            (double)s->draws / frames, (double)s->upload_bytes / frames, (double)s->readbacks / frames,
            (double)s->readback_bytes / frames, (double)fallbacks / frames);
    SDL_Log("runtime fallbacks %" SDL_PRIu64 ", draw failures %" SDL_PRIu64, s->runtime_fallbacks, s->draw_failures);
    SDL_Log("glyphs %" SDL_PRIu64 " hits %" SDL_PRIu64 " misses %" SDL_PRIu64 " flushes, cache %" SDL_PRIu64
            " hits %" SDL_PRIu64 " misses, %" SDL_PRIu64 " textures created, %u cached (%u KiB), %u pooled",
            s->glyph_hits, s->glyph_misses, s->glyph_flushes, s->cache_hits, s->cache_misses,
            s->textures_created, u->cache_count, u->cache_bytes >> 10, u->pool_count);
}
