#ifndef LV_DRAW_SDL3_PRIVATE_H
#define LV_DRAW_SDL3_PRIVATE_H

#include "draw_sdl3.h"
#include <SDL3/SDL.h>

/* Private LVGL interfaces of the pinned revision. Draw unit, buffer and glyph
 * APIs are not stable across LVGL versions, so check these on every update. */
#include "src/draw/lv_draw_buf_private.h"
#include "src/draw/lv_draw_image_private.h"
#include "src/draw/lv_draw_label_private.h"
#include "src/draw/lv_draw_private.h"
#include "src/image/lv_image_decoder_private.h"
#include "src/misc/lv_area_private.h"
#include "src/draw/sw/lv_draw_sw.h"
#include "src/font/lv_font_private.h"

#define CACHE_ENTRIES 512
#define CACHE_BYTES (64u << 20)
#define POOL_ENTRIES 16
#define POOL_BYTES (64u << 20)
#define ATLAS_SIZE 1024
#define ATLAS_SLOTS 4096
#define ATLAS_MAX_GLYPH 256

typedef struct {
    lv_draw_buf_t base;
    SDL_Texture *texture;
    bool layer; /* released targets of layers are pooled */
} sdl_buf_t;

/* Cached textures: rasterized shapes and converted images. Keys are compared
 * byte by byte, so zero them before filling. */
typedef enum { KEY_CORNER = 1, KEY_BORDER_CORNER, KEY_BORDER, KEY_SHADOW, KEY_GRADIENT, KEY_ARC, KEY_TRIANGLE, KEY_IMAGE } key_kind_t;

typedef struct {
    const void *ptr;
    int32_t kind;
    int32_t v[7];
} cache_key_t;

typedef struct {
    cache_key_t key;
    SDL_Texture *texture;
    uint32_t bytes;
    uint64_t used;
} cache_entry_t;

typedef struct {
    const lv_font_t *font;
    const void *font_data;
    uint32_t glyph;
    uint16_t w, h;
    int32_t line_height;
    uint16_t x, y; /* position in the atlas */
} glyph_t;

typedef struct {
    lv_draw_unit_t base;
    lv_draw_buf_interface_t ifc;
    SDL_Renderer *renderer; /* NULL while the unit is free for reuse */

    cache_entry_t cache[CACHE_ENTRIES];
    uint32_t cache_count, cache_bytes;
    uint64_t clock;

    SDL_Texture *pool[POOL_ENTRIES]; /* released layer targets, oldest first */
    uint32_t pool_count, pool_bytes;

    SDL_Texture *atlas;
    glyph_t glyphs[ATLAS_SLOTS];
    uint32_t glyph_count;
    int atlas_x, atlas_y, atlas_row;

    bool mask_blend_checked, mask_blend_supported;
    bool logged[LV_DRAW_DSC_TYPE_COUNT];
    lv_draw_sdl3_stats_t stats;
} sdl_unit_t;

/* Draw with SW into a transparent CPU buffer of the area's size. */
typedef void (*raster_cb_t)(lv_layer_t *layer, const void *dsc, const lv_area_t *area);

bool sdl3_is_target(const lv_layer_t *layer);
/* Bind the layer's texture and clip to an absolute area. False if nothing is visible. */
bool sdl3_begin(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip);
SDL_FRect sdl3_rect(const lv_layer_t *layer, const lv_area_t *area);
void sdl3_fill_rect(sdl_unit_t *u, const lv_layer_t *layer, const lv_area_t *area, lv_color_t color, lv_opa_t opa);
/* Draw a texture tinted by a color and opacity. */
void sdl3_copy(sdl_unit_t *u, SDL_Texture *texture, const SDL_FRect *src, const SDL_FRect *dst,
               lv_color_t color, lv_opa_t opa);
SDL_Texture *sdl3_upload(sdl_unit_t *u, const void *pixels, int w, int h, int pitch);
SDL_Texture *sdl3_cache_get(sdl_unit_t *u, const cache_key_t *key);
/* Takes ownership. False if too large to keep: destroy it after drawing. */
bool sdl3_cache_put(sdl_unit_t *u, const cache_key_t *key, SDL_Texture *texture);
SDL_Texture *sdl3_raster(sdl_unit_t *u, lv_display_t *display, int w, int h, raster_cb_t cb, const void *dsc);
void sdl3_failure(sdl_unit_t *u, const char *reason);
bool sdl3_map_fallback(sdl_unit_t *u, lv_layer_t *layer, const lv_area_t *clip);

void sdl3_draw_fill(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                    const lv_draw_fill_dsc_t *dsc, const lv_area_t *coords);
void sdl3_draw_border(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                      const lv_draw_border_dsc_t *dsc, const lv_area_t *coords);
void sdl3_draw_box_shadow(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                          const lv_draw_box_shadow_dsc_t *dsc, const lv_area_t *coords);
void sdl3_draw_line(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip, const lv_draw_line_dsc_t *dsc);
void sdl3_draw_triangle(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                        const lv_draw_triangle_dsc_t *dsc);
void sdl3_draw_arc(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                   const lv_draw_arc_dsc_t *dsc, const lv_area_t *coords);
bool sdl3_can_mask(sdl_unit_t *u, const lv_layer_t *layer);
void sdl3_draw_mask_rect(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                         const lv_draw_mask_rect_dsc_t *dsc);
void sdl3_drop_atlas(sdl_unit_t *u);
void sdl3_draw_letter(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_letter_dsc_t *dsc, const lv_area_t *coords);
void sdl3_draw_label(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_label_dsc_t *dsc, const lv_area_t *coords);
bool sdl3_image_format_supported(lv_color_format_t cf);
void sdl3_draw_image(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_image_dsc_t *dsc, const lv_area_t *coords);
void sdl3_draw_layer(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                     const lv_draw_image_dsc_t *dsc, const lv_area_t *coords);

#endif
