#include "textedit.h"

selection_t lsaf_visual_line(lv_obj_t *field, uint32_t pos)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    lv_point_t point;
    lv_label_get_letter_pos(label, pos, &point);
    point.y += lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN)) / 2;
    point.x = -LV_COORD_MAX / 2;
    uint32_t first = lv_label_get_letter_on(label, &point, true);
    point.x = LV_COORD_MAX / 2;
    uint32_t end = lv_label_get_letter_on(label, &point, true);
    return (selection_t){first, end};
}

bool lsaf_navigate(lv_obj_t *field, const SDL_KeyboardEvent *key, selection_t range)
{
#ifdef SDL_PLATFORM_MACOS
    bool word = key->mod & SDL_KMOD_ALT;
    bool command = key->mod & SDL_KMOD_GUI;
    bool document = command;
#else
    bool word = (key->mod & SDL_KMOD_CTRL) && !(key->mod & (SDL_KMOD_ALT | SDL_KMOD_MODE));
    bool command = false;
    bool document = word;
#endif
    const char *text = lv_textarea_get_text(field);
    bool extend = key->mod & SDL_KMOD_SHIFT;
    uint32_t pos = lv_textarea_get_cursor_pos(field);
    uint32_t anchor = lsaf_selection_anchor(range, pos);
    uint32_t dest;
    bool forward = key->key == SDLK_RIGHT || key->key == SDLK_DELETE;
    switch (key->key) {
        case SDLK_BACKSPACE:
        case SDLK_DELETE:
            if (range.end) return false;
            if (!word && !command) {
                if (!forward && !pos) return false;
                selection_t glyph = lsaf_grapheme(text, forward ? pos : pos - 1);
                /* Preserve LVGL key dispatch for ordinary single-code-point edits. */
                if (glyph.end - glyph.first <= 1) return false;
                lsaf_textedit_erase(field, glyph);
                return true;
            }
            if (command) {
                selection_t line = lsaf_visual_line(field, pos);
                dest = forward ? line.end : line.first;
            } else dest = lsaf_word_edge(field, pos, forward);
            dest = lsaf_snap(text, dest, forward);
            if (dest != pos) lsaf_textedit_erase(field, (selection_t){SDL_min(dest, pos), SDL_max(dest, pos)});
            return true;
        case SDLK_LEFT:
        case SDLK_RIGHT:
            if (command) {
                selection_t line = lsaf_visual_line(field, pos);
                dest = forward ? line.end : line.first;
            } else if (word) dest = lsaf_word_edge(field, pos, forward);
            else if (!extend && range.end) dest = forward ? range.end : range.first;
            else if (forward) dest = lsaf_grapheme(text, pos).end;
            else dest = pos ? lsaf_grapheme(text, pos - 1).first : 0;
            break;
        case SDLK_HOME:
        case SDLK_END:
            if (document) dest = key->key == SDLK_HOME ? 0 : SDL_utf8strlen(lv_textarea_get_text(field));
            else {
                selection_t line = lsaf_visual_line(field, pos);
                dest = key->key == SDLK_HOME ? line.first : line.end;
            }
            break;
        case SDLK_UP:
        case SDLK_DOWN:
            if (command) dest = key->key == SDLK_UP ? 0 : SDL_utf8strlen(lv_textarea_get_text(field));
            else {
                if (key->key == SDLK_UP) lv_textarea_cursor_up(field);
                else lv_textarea_cursor_down(field);
                dest = lv_textarea_get_cursor_pos(field);
            }
            break;
        default: return false;
    }
    dest = lsaf_snap(text, dest, dest > pos);
    lsaf_history_break_group(field);
    lsaf_select_to(field, extend ? anchor : dest, dest);
    return true;
}
