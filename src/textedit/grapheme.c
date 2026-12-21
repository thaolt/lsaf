#include "textedit.h"
#include "grapheme_data.h"

/* Each entry packs the first code point of a range and its property byte. */
static unsigned properties(Uint32 cp)
{
    if (cp >= 0x20 && cp <= 0x7e) return GB_OTHER;
    if (cp >= 0xac00 && cp <= 0xd7a3) return (cp - 0xac00) % 28 ? GB_LVT : GB_LV;
    size_t lo = 0, hi = SDL_arraysize(grapheme_ranges);
    while (lo + 1 < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if ((grapheme_ranges[mid] >> 8) <= cp) lo = mid;
        else hi = mid;
    }
    return grapheme_ranges[lo] & 255;
}

typedef struct {
    unsigned previous;
    bool odd_ri, pictograph, emoji_join, linked;
} break_state_t;

/* UAX #29 extended grapheme clusters. Check the boundary before cp, then
 * retain only the suffix needed by the contextual rules GB9c and GB11–13. */
static bool boundary(break_state_t *s, Uint32 cp)
{
    unsigned flags = properties(cp);
    unsigned a = s->previous, b = flags & 15;
    bool split = true;
    if (a == GB_CR && b == GB_LF) split = false;
    else if ((a >= GB_CR && a <= GB_CONTROL) || (b >= GB_CR && b <= GB_CONTROL)) split = true;
    else if (a == GB_L && (b == GB_L || b == GB_V || b == GB_LV || b == GB_LVT)) split = false;
    else if ((a == GB_LV || a == GB_V) && (b == GB_V || b == GB_T)) split = false;
    else if ((a == GB_LVT || a == GB_T) && b == GB_T) split = false;
    else if (b == GB_EXTEND || b == GB_ZWJ || b == GB_SPACINGMARK || a == GB_PREPEND) split = false;
    else if (s->linked && (flags & CONSONANT)) split = false;
    else if (s->emoji_join && (flags & PICTOGRAPH)) split = false;
    else if (s->odd_ri && b == GB_REGIONAL_INDICATOR) split = false;

    s->odd_ri = b == GB_REGIONAL_INDICATOR && !s->odd_ri;
    s->emoji_join = b == GB_ZWJ && s->pictograph;
    if (b != GB_EXTEND) s->pictograph = flags & PICTOGRAPH;
    if (flags & LINKER) s->linked = true;
    else if (!(flags & INDIC_EXTEND)) s->linked = false;
    s->previous = b;
    return split;
}

/* LVGL addresses code points. Return the half-open cluster containing pos,
 * or an empty range at end of text. No normalization or per-field cache. */
selection_t lsaf_grapheme(const char *text, uint32_t pos)
{
    break_state_t state = {.previous = GB_CONTROL};
    /* Two consecutive printable ASCII characters always have a boundary
     * between them. Restart at the second one, keeping the entire suffix
     * for combining marks, regional indicators and contextual rules. */
    const char *scan = text;
    uint32_t i = 0;
    for (uint32_t n = 0; n < pos && *scan; n++) {
        if ((unsigned char)*scan < 128) {
            if (*scan >= ' ' && *scan < 127 && scan[1] >= ' ' && (unsigned char)scan[1] < 127) {
                text = scan + 1;
                i = n + 1;
            }
            scan++;
        } else SDL_StepUTF8(&scan, NULL);
    }
    uint32_t start = i;
    while (*text) {
        if (boundary(&state, SDL_StepUTF8(&text, NULL))) {
            if (i > pos) return (selection_t){start, i};
            start = i;
        }
        i++;
    }
    return (selection_t){pos < i ? start : i, i};
}

uint32_t lsaf_snap(const char *text, uint32_t pos, bool forward)
{
    if (!pos) return 0;
    selection_t cluster = lsaf_grapheme(text, pos);
    return forward && pos > cluster.first ? cluster.end : cluster.first;
}
