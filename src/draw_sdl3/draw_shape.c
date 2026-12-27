/* Rectangles, borders, shadows, lines, arcs, triangles and rounded masks.
 * Straight edges are SDL rectangles. Anti-aliased parts are rasterized once by
 * LVGL's software renderer as white coverage, cached and tinted when drawn. */
#include "draw_sdl3_private.h"

static const lv_color_t white = {0xff, 0xff, 0xff};

static int32_t clamp_radius(int32_t radius, const lv_area_t *area)
{
    int32_t half = LV_MIN(lv_area_get_width(area), lv_area_get_height(area)) / 2;
    return LV_MIN(radius, half);
}

static void draw_cached(sdl_unit_t *u, const cache_key_t *key, lv_display_t *display, int w, int h,
                        raster_cb_t cb, const void *dsc, const SDL_FRect *dst, lv_color_t color, lv_opa_t opa)
{
    SDL_Texture *texture = sdl3_cache_get(u, key);
    bool keep = texture != NULL;
    if (!texture) {
        texture = sdl3_raster(u, display, w, h, cb, dsc);
        if (!texture) return;
        keep = sdl3_cache_put(u, key, texture);
    }
    sdl3_copy(u, texture, NULL, dst, color, opa);
    if (!keep) SDL_DestroyTexture(texture);
}

/* Draw the four c x c corners of a texture to the corners of an area. With
 * edges, stretch its middle row and column between them. */
static void draw_nine(sdl_unit_t *u, const lv_layer_t *layer, SDL_Texture *texture, const lv_area_t *area,
                      int c, bool edges, lv_color_t color, lv_opa_t opa)
{
    float tw, th;
    SDL_GetTextureSize(texture, &tw, &th);
    SDL_FRect d = sdl3_rect(layer, area);
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            if (!edges && (row == 1 || col == 1)) continue;
            float sx[] = {0, (float)c, tw - c}, sw[] = {(float)c, 1, (float)c};
            float sy[] = {0, (float)c, th - c}, sh[] = {(float)c, 1, (float)c};
            float dx[] = {d.x, d.x + c, d.x + d.w - c}, dw[] = {(float)c, d.w - 2 * c, (float)c};
            float dy[] = {d.y, d.y + c, d.y + d.h - c}, dh[] = {(float)c, d.h - 2 * c, (float)c};
            SDL_FRect src = {sx[col], sy[row], sw[col], sh[row]};
            SDL_FRect dst = {dx[col], dy[row], dw[col], dh[row]};
            if (dst.w > 0 && dst.h > 0) sdl3_copy(u, texture, &src, &dst, color, opa);
        }
    }
}

/* ---- Fill ---------------------------------------------------------------- */

static void raster_fill(lv_layer_t *layer, const void *dsc, const lv_area_t *area)
{
    lv_draw_sw_fill(layer, area, dsc, area);
}

/* A circle of radius r: its quadrants are the corners of any rounded rectangle. */
static SDL_Texture *corner_texture(sdl_unit_t *u, lv_display_t *display, int32_t r, bool *keep)
{
    cache_key_t key;
    SDL_zero(key);
    key.kind = KEY_CORNER;
    key.v[0] = r;
    SDL_Texture *texture = sdl3_cache_get(u, &key);
    if (texture) {
        *keep = true;
        return texture;
    }

    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);
    fill.color = white;
    fill.radius = r;
    texture = sdl3_raster(u, display, 2 * r, 2 * r, raster_fill, &fill);
    *keep = texture && sdl3_cache_put(u, &key, texture);
    return texture;
}

static void draw_rounded(sdl_unit_t *u, const lv_layer_t *layer, const lv_area_t *area, int32_t r,
                         lv_color_t color, lv_opa_t opa)
{
    bool keep = false;
    SDL_Texture *corner = r > 0 ? corner_texture(u, layer->display, r, &keep) : NULL;
    if (!corner) {
        sdl3_fill_rect(u, layer, area, color, opa);
        return;
    }
    draw_nine(u, layer, corner, area, r, false, color, opa);
    if (!keep) SDL_DestroyTexture(corner);
    lv_area_t top = {area->x1 + r, area->y1, area->x2 - r, area->y1 + r - 1};
    lv_area_t middle = {area->x1, area->y1 + r, area->x2, area->y2 - r};
    lv_area_t bottom = {area->x1 + r, area->y2 - r + 1, area->x2 - r, area->y2};
    sdl3_fill_rect(u, layer, &top, color, opa);
    sdl3_fill_rect(u, layer, &middle, color, opa);
    sdl3_fill_rect(u, layer, &bottom, color, opa);
}

static uint64_t hash(uint64_t h, uint32_t value)
{
    return (h ^ value) * 1099511628211ull;
}

/* A gradient varies along one axis only, so software renders it once with the
 * minimum width: the two corner columns and one to stretch between them. */
static void draw_gradient(sdl_unit_t *u, const lv_layer_t *layer, const lv_draw_fill_dsc_t *dsc,
                          const lv_area_t *area, int32_t r)
{
    bool ver = dsc->grad.dir == LV_GRAD_DIR_VER;
    int32_t length = ver ? lv_area_get_height(area) : lv_area_get_width(area);
    int32_t across = 2 * r + 1;
    int w = ver ? across : length, h = ver ? length : across;

    uint64_t stops = 14695981039346656037ull;
    for (int i = 0; i < dsc->grad.stops_count; i++) {
        const lv_grad_stop_t *stop = &dsc->grad.stops[i];
        stops = hash(stops, stop->color.red << 16 | stop->color.green << 8 | stop->color.blue);
        stops = hash(stops, stop->opa << 8 | stop->frac);
    }
    cache_key_t key;
    SDL_zero(key);
    key.kind = KEY_GRADIENT;
    key.v[0] = r;
    key.v[1] = length;
    key.v[2] = dsc->grad.dir | dsc->grad.stops_count << 8;
    key.v[3] = (int32_t)stops;
    key.v[4] = (int32_t)(stops >> 32);

    SDL_Texture *texture = sdl3_cache_get(u, &key);
    bool keep = texture != NULL;
    if (!texture) {
        lv_draw_fill_dsc_t fill = *dsc;
        fill.radius = r;
        fill.opa = LV_OPA_COVER;
        texture = sdl3_raster(u, layer->display, w, h, raster_fill, &fill);
        if (!texture) return;
        keep = sdl3_cache_put(u, &key, texture);
    }

    SDL_FRect d = sdl3_rect(layer, area);
    float span = (float)(ver ? d.w : d.h) - 2 * r;
    float from[] = {0, (float)r, (float)r + 1}, size[] = {(float)r, 1, (float)r};
    float at[] = {0, (float)r, r + span}, stretch[] = {(float)r, span, (float)r};
    for (int i = 0; i < 3; i++) {
        if (size[i] <= 0 || stretch[i] <= 0) continue;
        SDL_FRect src = ver ? (SDL_FRect){from[i], 0, size[i], (float)h} : (SDL_FRect){0, from[i], (float)w, size[i]};
        SDL_FRect dst = ver ? (SDL_FRect){d.x + at[i], d.y, stretch[i], d.h}
                            : (SDL_FRect){d.x, d.y + at[i], d.w, stretch[i]};
        sdl3_copy(u, texture, &src, &dst, white, dsc->opa);
    }
    if (!keep) SDL_DestroyTexture(texture);
}

void sdl3_draw_fill(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                    const lv_draw_fill_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;
    int32_t r = clamp_radius(dsc->radius, coords);
    if (dsc->grad.dir == LV_GRAD_DIR_NONE) draw_rounded(u, layer, coords, r, dsc->color, dsc->opa);
    else draw_gradient(u, layer, dsc, coords, r);
}

/* ---- Border -------------------------------------------------------------- */

static void raster_border(lv_layer_t *layer, const void *dsc, const lv_area_t *area)
{
    lv_draw_sw_border(layer, area, dsc, area);
}

void sdl3_draw_border(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                      const lv_draw_border_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || dsc->width <= 0 || dsc->side == LV_BORDER_SIDE_NONE ||
        !sdl3_begin(u, layer, clip)) return;

    int32_t w = lv_area_get_width(coords), h = lv_area_get_height(coords);
    int32_t r = clamp_radius(dsc->radius, coords);
    int32_t width = dsc->width;
    bool full = (dsc->side & LV_BORDER_SIDE_FULL) == LV_BORDER_SIDE_FULL;

    if (r <= 0) {
        lv_area_t inner = *coords;
        if (dsc->side & LV_BORDER_SIDE_TOP) inner.y1 = LV_MIN(coords->y1 + width, coords->y2 + 1);
        if (dsc->side & LV_BORDER_SIDE_BOTTOM) inner.y2 = LV_MAX(coords->y2 - width, inner.y1 - 1);
        if (dsc->side & LV_BORDER_SIDE_LEFT) inner.x1 = LV_MIN(coords->x1 + width, coords->x2 + 1);
        if (dsc->side & LV_BORDER_SIDE_RIGHT) inner.x2 = LV_MAX(coords->x2 - width, inner.x1 - 1);
        lv_area_t strips[] = {
            {coords->x1, coords->y1, coords->x2, inner.y1 - 1},
            {coords->x1, inner.y2 + 1, coords->x2, coords->y2},
            {coords->x1, inner.y1, inner.x1 - 1, inner.y2},
            {inner.x2 + 1, inner.y1, coords->x2, inner.y2},
        };
        for (int i = 0; i < 4; i++) sdl3_fill_rect(u, layer, &strips[i], dsc->color, dsc->opa);
        return;
    }

    lv_draw_border_dsc_t mask = *dsc;
    mask.color = white;
    mask.opa = LV_OPA_COVER;
    mask.radius = r;
    int32_t c = LV_MAX(r, width);
    cache_key_t key;
    SDL_zero(key);

    if (full && w >= 2 * c + 1 && h >= 2 * c + 1) {
        key.kind = KEY_BORDER_CORNER;
        key.v[0] = r;
        key.v[1] = width;
        SDL_Texture *texture = sdl3_cache_get(u, &key);
        bool keep = texture != NULL;
        if (!texture) {
            texture = sdl3_raster(u, layer->display, 2 * c + 1, 2 * c + 1, raster_border, &mask);
            if (!texture) return;
            keep = sdl3_cache_put(u, &key, texture);
        }
        /* The corners hold the curves. The edges are straight strips of the border width. */
        draw_nine(u, layer, texture, coords, c, false, dsc->color, dsc->opa);
        if (!keep) SDL_DestroyTexture(texture);
        lv_area_t strips[] = {
            {coords->x1 + c, coords->y1, coords->x2 - c, coords->y1 + width - 1},
            {coords->x1 + c, coords->y2 - width + 1, coords->x2 - c, coords->y2},
            {coords->x1, coords->y1 + c, coords->x1 + width - 1, coords->y2 - c},
            {coords->x2 - width + 1, coords->y1 + c, coords->x2, coords->y2 - c},
        };
        for (int i = 0; i < 4; i++) sdl3_fill_rect(u, layer, &strips[i], dsc->color, dsc->opa);
        return;
    }

    key.kind = KEY_BORDER;
    key.v[0] = r;
    key.v[1] = width;
    key.v[2] = w;
    key.v[3] = h;
    key.v[4] = dsc->side;
    SDL_FRect dst = sdl3_rect(layer, coords);
    draw_cached(u, &key, layer->display, w, h, raster_border, &mask, &dst, dsc->color, dsc->opa);
}

/* ---- Box shadow ----------------------------------------------------------- */

typedef struct {
    lv_draw_box_shadow_dsc_t dsc;
    lv_area_t coords; /* the casting rectangle within the raster */
} shadow_t;

static void raster_shadow(lv_layer_t *layer, const void *data, const lv_area_t *area)
{
    const shadow_t *shadow = data;
    lv_draw_sw_box_shadow(layer, area, &shadow->dsc, &shadow->coords);
}

void sdl3_draw_box_shadow(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                          const lv_draw_box_shadow_dsc_t *dsc, const lv_area_t *coords)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;

    /* The shadow's bounds relative to the rectangle, as in the software renderer. */
    int32_t grow = dsc->spread + dsc->width / 2 + 1;
    int32_t w = lv_area_get_width(coords), h = lv_area_get_height(coords);
    lv_area_t bounds = {coords->x1 + dsc->ofs_x - grow, coords->y1 + dsc->ofs_y - grow,
                        coords->x2 + dsc->ofs_x + grow, coords->y2 + dsc->ofs_y + grow};
    if (lv_area_get_width(&bounds) <= 0 || lv_area_get_height(&bounds) <= 0) return;

    /* Unless the background covers it, the software renderer cuts the casting
     * rectangle out of the shadow. That rectangle does not move with the
     * offset, so the offset then becomes part of the raster. */
    int32_t radius = LV_MIN(dsc->radius, LV_MIN(w, h) / 2);
    int32_t ofs_x = dsc->bg_cover ? 0 : dsc->ofs_x, ofs_y = dsc->bg_cover ? 0 : dsc->ofs_y;
    /* Large shadows are a 9-slice of a small one, as their edges are uniform. */
    int32_t reach = dsc->width + radius + LV_ABS(dsc->spread) + LV_MAX(LV_ABS(ofs_x), LV_ABS(ofs_y)) + 2;
    bool sliced = !ofs_x && !ofs_y && w >= 2 * reach + 1 && h >= 2 * reach + 1;
    if (sliced) {
        /* The software blur depends on the parity of the size, so keep it. */
        w = 2 * reach + 1 + !(w & 1);
        h = 2 * reach + 1 + !(h & 1);
    }

    int32_t x = grow - ofs_x, y = grow - ofs_y;
    shadow_t shadow = {*dsc, {x, y, x + w - 1, y + h - 1}};
    shadow.dsc.color = white;
    shadow.dsc.opa = LV_OPA_COVER;
    shadow.dsc.ofs_x = ofs_x;
    shadow.dsc.ofs_y = ofs_y;
    shadow.dsc.radius = radius;
    cache_key_t key;
    SDL_zero(key);
    key.kind = KEY_SHADOW;
    key.v[0] = w;
    key.v[1] = h;
    key.v[2] = radius;
    key.v[3] = dsc->width;
    key.v[4] = dsc->spread;
    key.v[5] = ofs_x * 65536 + (ofs_y & 0xffff);
    key.v[6] = dsc->bg_cover;

    int32_t tw = w + 2 * grow, th = h + 2 * grow;
    SDL_Texture *texture = sdl3_cache_get(u, &key);
    bool keep = texture != NULL;
    if (!texture) {
        texture = sdl3_raster(u, layer->display, tw, th, raster_shadow, &shadow);
        if (!texture) return;
        keep = sdl3_cache_put(u, &key, texture);
    }
    if (sliced) {
        draw_nine(u, layer, texture, &bounds, (LV_MIN(tw, th) - 1) / 2, true, dsc->color, dsc->opa);
    } else {
        SDL_FRect dst = sdl3_rect(layer, &bounds);
        sdl3_copy(u, texture, NULL, &dst, dsc->color, dsc->opa);
    }
    if (!keep) SDL_DestroyTexture(texture);
}

/* ---- Lines ---------------------------------------------------------------- */

/* A quad with a one pixel coverage ramp along both long sides. As in the
 * software renderer, the thickness is measured across the major axis, with a
 * correction for the angle, and ends are cut along the normal. */
static void draw_skew_line(sdl_unit_t *u, const lv_layer_t *layer, const lv_draw_line_dsc_t *dsc)
{
    float x1 = (float)dsc->p1.x - layer->buf_area.x1, y1 = (float)dsc->p1.y - layer->buf_area.y1;
    float x2 = (float)dsc->p2.x - layer->buf_area.x1, y2 = (float)dsc->p2.y - layer->buf_area.y1;
    float dx = x2 - x1, dy = y2 - y1, length = SDL_sqrtf(dx * dx + dy * dy);
    bool flat = SDL_fabsf(dx) > SDL_fabsf(dy);
    float slope = flat ? SDL_fabsf(dy / dx) : SDL_fabsf(dx / dy);
    int32_t width = (int32_t)(dsc->width * SDL_sqrtf(1 + slope * slope) + 0.5f);
    float center = (width & 1) * 0.5f;
    if (flat) {
        y1 += center;
        y2 += center;
    } else {
        x1 += center;
        x2 += center;
    }
    float nx = -dy / length, ny = dx / length;
    float half = width * SDL_fabsf(flat ? dx : dy) / length / 2;
    float offsets[] = {-half - 0.5f, -half + 0.5f, half - 0.5f, half + 0.5f};
    SDL_FColor color = {dsc->color.red / 255.0f, dsc->color.green / 255.0f, dsc->color.blue / 255.0f,
                        (dsc->opa >= LV_OPA_MAX ? 255 : dsc->opa) / 255.0f};
    SDL_Vertex vertices[8];
    SDL_zeroa(vertices);
    for (int i = 0; i < 4; i++) {
        for (int end = 0; end < 2; end++) {
            SDL_Vertex *v = &vertices[i * 2 + end];
            v->position.x = (end ? x2 : x1) + nx * offsets[i];
            v->position.y = (end ? y2 : y1) + ny * offsets[i];
            v->color = color;
            if (i == 0 || i == 3) v->color.a = 0;
        }
    }
    static const int indices[] = {0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4, 4, 5, 7, 4, 7, 6};
    SDL_SetRenderDrawBlendMode(u->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(u->renderer, NULL, vertices, 8, indices, SDL_arraysize(indices));
}

static void draw_line_segment(lv_layer_t *layer, const lv_area_t *clip, const lv_draw_line_dsc_t *dsc, void *data)
{
    sdl_unit_t *u = data;
    if (dsc->width == 0 || dsc->opa <= LV_OPA_MIN || (dsc->p1.x == dsc->p2.x && dsc->p1.y == dsc->p2.y)) return;

    /* Straight lines cover the same pixels as in the software renderer. */
    int32_t before = (dsc->width - 1) / 2 + ((dsc->width - 1) & 1), after = (dsc->width - 1) / 2;
    int32_t x1 = (int32_t)dsc->p1.x, y1 = (int32_t)dsc->p1.y, x2 = (int32_t)dsc->p2.x, y2 = (int32_t)dsc->p2.y;
    bool hor = y1 == y2;
    if (hor || x1 == x2) {
        lv_area_t line = hor ? (lv_area_t){LV_MIN(x1, x2), y1 - before, LV_MAX(x1, x2) - 1, y1 + after}
                             : (lv_area_t){x1 - before, LV_MIN(y1, y2), x1 + after, LV_MAX(y1, y2) - 1};
        if (dsc->dash_gap <= 0 || dsc->dash_width <= 0) {
            sdl3_fill_rect(u, layer, &line, dsc->color, dsc->opa);
        } else if (lv_area_intersect(&line, &line, clip)) {
            int32_t period = dsc->dash_width + dsc->dash_gap;
            int32_t first = hor ? line.x1 : line.y1, last = hor ? line.x2 : line.y2;
            /* Vertical dashes start a pixel later in the software renderer. */
            if (!hor && first % period == 0) {
                lv_area_t dot = {line.x1, first, line.x2, first};
                sdl3_fill_rect(u, layer, &dot, dsc->color, dsc->opa);
            }
            for (int32_t at = first - first % period - (hor ? 0 : period - 1); at <= last; at += period) {
                int32_t from = LV_MAX(at, first), to = LV_MIN(at + dsc->dash_width - 1, last);
                lv_area_t dash = hor ? (lv_area_t){from, line.y1, to, line.y2} : (lv_area_t){line.x1, from, line.x2, to};
                sdl3_fill_rect(u, layer, &dash, dsc->color, dsc->opa);
            }
        }
    } else {
        draw_skew_line(u, layer, dsc);
    }

    int32_t r = dsc->width / 2, odd = dsc->width & 1;
    for (int end = 0; end < 2; end++) {
        if (!(end ? dsc->round_end : dsc->round_start)) continue;
        int32_t x = end ? x2 : x1, y = end ? y2 : y1;
        lv_area_t cap = {x - r, y - r, x + r - !odd, y + r - !odd};
        if (r > 0) draw_rounded(u, layer, &cap, clamp_radius(LV_RADIUS_CIRCLE, &cap), dsc->color, dsc->opa);
    }
}

void sdl3_draw_line(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip, const lv_draw_line_dsc_t *dsc)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (sdl3_begin(u, layer, clip)) lv_draw_line_iterate(layer, clip, dsc, draw_line_segment, u);
}

/* ---- Arcs and triangles --------------------------------------------------- */

static void raster_arc(lv_layer_t *layer, const void *dsc, const lv_area_t *area)
{
    lv_draw_sw_arc(layer, area, dsc, area);
}

void sdl3_draw_arc(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                   const lv_draw_arc_dsc_t *dsc, const lv_area_t *coords)
{
    (void)coords;
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || dsc->width <= 0 || !dsc->radius || dsc->start_angle == dsc->end_angle ||
        !sdl3_begin(u, layer, clip)) return;

    int32_t r = dsc->radius;
    lv_area_t bounds = {dsc->center.x - r, dsc->center.y - r, dsc->center.x + r - 1, dsc->center.y + r - 1};
    lv_draw_arc_dsc_t mask = *dsc;
    mask.color = white;
    mask.opa = LV_OPA_COVER;
    mask.center = (lv_point_t){r, r};
    cache_key_t key;
    SDL_zero(key);
    key.kind = KEY_ARC;
    key.v[0] = r;
    key.v[1] = dsc->width;
    key.v[2] = (int32_t)(dsc->start_angle * 10);
    key.v[3] = (int32_t)(dsc->end_angle * 10);
    key.v[4] = dsc->rounded;
    SDL_FRect dst = sdl3_rect(layer, &bounds);
    draw_cached(u, &key, layer->display, 2 * r, 2 * r, raster_arc, &mask, &dst, dsc->color, dsc->opa);
}

static void raster_triangle(lv_layer_t *layer, const void *dsc, const lv_area_t *area)
{
    lv_draw_sw_triangle(layer, area, dsc);
}

void sdl3_draw_triangle(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                        const lv_draw_triangle_dsc_t *dsc)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (dsc->opa <= LV_OPA_MIN || !sdl3_begin(u, layer, clip)) return;

    lv_area_t bounds = {
        (int32_t)LV_MIN3(dsc->p[0].x, dsc->p[1].x, dsc->p[2].x), (int32_t)LV_MIN3(dsc->p[0].y, dsc->p[1].y, dsc->p[2].y),
        (int32_t)LV_MAX3(dsc->p[0].x, dsc->p[1].x, dsc->p[2].x), (int32_t)LV_MAX3(dsc->p[0].y, dsc->p[1].y, dsc->p[2].y),
    };
    int32_t w = lv_area_get_width(&bounds), h = lv_area_get_height(&bounds);
    lv_draw_triangle_dsc_t mask = *dsc;
    for (int i = 0; i < 3; i++) {
        mask.p[i].x -= bounds.x1;
        mask.p[i].y -= bounds.y1;
    }
    /* Solid triangles are tinted masks. Gradients keep their colors in the texture. */
    bool solid = dsc->grad.dir == LV_GRAD_DIR_NONE;
    if (solid) {
        mask.color = white;
        mask.opa = LV_OPA_COVER;
    }
    SDL_FRect dst = sdl3_rect(layer, &bounds);
    if (!solid) {
        SDL_Texture *texture = sdl3_raster(u, layer->display, w, h, raster_triangle, &mask);
        if (texture) sdl3_copy(u, texture, NULL, &dst, white, LV_OPA_COVER);
        SDL_DestroyTexture(texture);
        return;
    }
    cache_key_t key;
    SDL_zero(key);
    key.kind = KEY_TRIANGLE;
    for (int i = 0; i < 3; i++) {
        key.v[i * 2] = (int32_t)mask.p[i].x;
        key.v[i * 2 + 1] = (int32_t)mask.p[i].y;
    }
    draw_cached(u, &key, layer->display, w, h, raster_triangle, &mask, &dst, dsc->color, dsc->opa);
}

/* ---- Rounded clipping ----------------------------------------------------- */

/* Multiplies a premultiplied target by the coverage of the source. */
static SDL_BlendMode mask_blend(void)
{
    return SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                      SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
}

bool sdl3_can_mask(sdl_unit_t *u, const lv_layer_t *layer)
{
    if (layer->color_format != LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) return false;
    if (!u->mask_blend_checked) {
        u->mask_blend_checked = true;
        u->mask_blend_supported = SDL_SetRenderDrawBlendMode(u->renderer, mask_blend());
        SDL_SetRenderDrawBlendMode(u->renderer, SDL_BLENDMODE_BLEND);
    }
    return u->mask_blend_supported;
}

void sdl3_draw_mask_rect(lv_draw_unit_t *unit, lv_layer_t *layer, const lv_area_t *clip,
                         const lv_draw_mask_rect_dsc_t *dsc)
{
    sdl_unit_t *u = (sdl_unit_t *)unit;
    if (!sdl3_begin(u, layer, clip)) return;

    if (!dsc->keep_outside) {
        const lv_area_t *a = &dsc->area, *b = &layer->buf_area;
        lv_area_t outside[] = {
            {b->x1, b->y1, b->x2, a->y1 - 1}, {b->x1, a->y2 + 1, b->x2, b->y2},
            {b->x1, a->y1, a->x1 - 1, a->y2}, {a->x2 + 1, a->y1, b->x2, a->y2},
        };
        SDL_SetRenderDrawBlendMode(u->renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(u->renderer, 0, 0, 0, 0);
        for (int i = 0; i < 4; i++) {
            if (outside[i].x2 < outside[i].x1 || outside[i].y2 < outside[i].y1) continue;
            SDL_FRect rect = sdl3_rect(layer, &outside[i]);
            SDL_RenderFillRect(u->renderer, &rect);
        }
    }

    int32_t r = clamp_radius(dsc->radius, &dsc->area);
    bool keep = false;
    SDL_Texture *corner = r > 0 ? corner_texture(u, layer->display, r, &keep) : NULL;
    if (!corner) return;
    SDL_SetTextureBlendMode(corner, mask_blend());
    draw_nine(u, layer, corner, &dsc->area, r, false, white, LV_OPA_COVER);
    if (keep) SDL_SetTextureBlendMode(corner, SDL_BLENDMODE_BLEND);
    else SDL_DestroyTexture(corner);
}
