/* Experimental LVGL draw unit that renders through SDL_Renderer. It depends
 * on LVGL and SDL3 only. Use it on the thread that owns the renderer. */
#ifndef LV_DRAW_SDL3_H
#define LV_DRAW_SDL3_H

#include <SDL3/SDL_render.h>
#include <lvgl/lvgl.h>

typedef struct {
    uint64_t draws;              /* times a descriptor drew into a target */
    uint64_t upload_bytes;       /* pixels copied from the CPU to textures */
    uint64_t readback_bytes;     /* pixels copied back for software fallback */
    uint64_t readbacks;
    uint64_t glyph_hits, glyph_misses, glyph_flushes;
    uint64_t cache_hits, cache_misses;
    uint64_t textures_created;
    uint64_t fallbacks[LV_DRAW_DSC_TYPE_COUNT]; /* declined before dispatch */
    uint64_t runtime_fallbacks; /* software draws inside an accepted descriptor */
    uint64_t draw_failures;     /* rendering errors detected by this unit */
} lv_draw_sdl3_stats_t;

/* A unit owns the textures of one renderer. Select it for a display with
 * lv_display_set_draw_unit() before creating its draw buffers. */
lv_draw_unit_t *lv_draw_sdl3_create(SDL_Renderer *renderer);
/* Delete the unit's displays and buffers first, then call this before
 * destroying the renderer. */
void lv_draw_sdl3_destroy(lv_draw_unit_t *unit);
/* Drop all cached textures for this unit, for example after a device reset. */
void lv_draw_sdl3_drop_caches(lv_draw_unit_t *unit);
void lv_draw_sdl3_drop_font(lv_draw_unit_t *unit, const lv_font_t *font);
/* NULL if the buffer is in CPU memory. */
SDL_Texture *lv_draw_sdl3_get_texture(const lv_draw_buf_t *buffer);

/* Counters for the unit of an SDL3 display. */
const lv_draw_sdl3_stats_t *lv_draw_sdl3_get_stats(lv_display_t *display);
void lv_draw_sdl3_reset_stats(lv_display_t *display);
void lv_draw_sdl3_print_stats(lv_display_t *display, uint64_t frames);

#endif
