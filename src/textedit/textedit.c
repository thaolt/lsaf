#include "textedit.h"

bool lsaf_textedit_editable(lv_obj_t *field)
{
    return field && lv_obj_has_class(field, &lv_textarea_class) &&
           !lv_obj_has_state(field, LV_STATE_DISABLED);
}

static void clear_on_blur(lv_event_t *event)
{
    lv_textarea_clear_selection(lv_event_get_current_target(event));
}

void lsaf_textedit_enable(lv_obj_t *field)
{
    lv_textarea_set_text_selection(field, true);
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        if (lv_event_dsc_get_cb(lv_obj_get_event_dsc(field, i)) == clear_on_blur) return;
    }
    lv_obj_add_event_cb(field, clear_on_blur, LV_EVENT_DEFOCUSED, NULL);
}

/* A synchronous LV_EVENT_VALUE_CHANGED handler can destroy its textarea.
 * A tree membership check would itself dereference the freed object. */
static void track_delete(lv_event_t *event)
{
    if (lv_event_get_target(event) == lv_event_get_current_target(event)) {
        bool *deleted = lv_event_get_user_data(event);
        *deleted = true;
    }
}

static bool has_app_handlers(lv_obj_t *field)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        lv_event_cb_t cb = lv_event_dsc_get_cb(lv_obj_get_event_dsc(field, i));
        if (cb != clear_on_blur && cb != lsaf_history_event && cb != track_delete) return true;
    }
    return false;
}

static bool erase(lv_obj_t *field, selection_t range, const bool *deleted)
{
    /* Plain fields can delete a whole range in one layout pass. Keep the
     * normal LVGL editing path for app callbacks and constrained fields. */
    if (!lv_textarea_get_password_mode(field) && !lv_textarea_get_max_length(field) &&
        !lv_textarea_get_accepted_chars(field) && !has_app_handlers(field)) {
        const char *text = lv_textarea_get_text(field);
        const char *start = lsaf_utf8_advance(text, range.first);
        const char *end = lsaf_utf8_advance(start, range.end - range.first);
        size_t prefix = (size_t)(start - text);
        size_t suffix = SDL_strlen(end) + 1;
        char *remaining = SDL_malloc(prefix + suffix);
        if (!remaining) return false;
        SDL_memcpy(remaining, text, prefix);
        SDL_memcpy(remaining + prefix, end, suffix);
        lv_textarea_set_text(field, remaining);
        SDL_free(remaining);
        if (*deleted) return false;
        lv_textarea_set_cursor_pos(field, range.first);
        return true;
    }

    /* Keep LVGL's password buffer and insert filters in sync. If a filter
     * rejects deletion, stop instead of deleting a different character. */
    lv_textarea_set_cursor_pos(field, range.end);
    for (uint32_t pos = range.end; pos > range.first; pos--) {
        lv_textarea_delete_char(field);
        if (*deleted || !lsaf_textedit_editable(field) ||
            lv_textarea_get_cursor_pos(field) != pos - 1) return false;
    }
    return true;
}

bool lsaf_textedit_erase(lv_obj_t *field, selection_t range)
{
    bool deleted = false;
    lv_event_dsc_t *watch = lv_obj_add_event_cb(field, track_delete, LV_EVENT_DELETE, &deleted);
    if (!watch) return false;
    bool ok = erase(field, range, &deleted);
    if (!deleted) lv_obj_remove_event_dsc(field, watch);
    return ok && !deleted;
}

bool lsaf_textedit_cut(lv_obj_t *field)
{
    if (!lsaf_textedit_copy(field)) return false;
    selection_t range = lsaf_selection(field);
    lsaf_history_t *h = lsaf_history_begin(field);
    bool ok = range.end && lsaf_textedit_erase(field, range);
    lsaf_history_end(h, field, EDIT_SINGLE);
    return ok;
}

/* Collapse CRLF, drop line breaks in one-line fields, and reject an empty
 * replacement before touching the selection. LVGL enforces the length limit. */
static char *prepare(lv_obj_t *field, const char *text)
{
    const char *allowed = lv_textarea_get_accepted_chars(field);
    bool single = lv_textarea_get_one_line(field);
    char *buf = SDL_malloc(SDL_strlen(text) + 1);
    if (!buf) return NULL;
    char *out = buf;
    while (*text) {
        const char *start = text;
        Uint32 c = SDL_StepUTF8(&text, NULL);
        if (c == '\r') {
            if (*text == '\n') text++;
            c = '\n';
        }
        if (single && c == '\n') continue;
        if (allowed && *allowed) {
            const char *p = allowed;
            bool found = false;
            while (*p && !found) found = SDL_StepUTF8(&p, NULL) == c;
            if (!found) continue;
        }
        if (c == '\n') *out++ = '\n';
        else {
            SDL_memcpy(out, start, text - start);
            out += text - start;
        }
    }
    *out = 0;
    return buf;
}

static bool insert(lv_obj_t *field, const char *text)
{
    if (!lsaf_textedit_editable(field) || !text || !*text) return false;
    selection_t range = lsaf_selection(field);
    char *buf = prepare(field, text);
    if (!buf) return false;
    /* LVGL counts code points. Truncate a paste at a whole cluster before
     * deleting the current selection, including when nothing will fit. */
    uint32_t limit = lv_textarea_get_max_length(field);
    if (limit) {
        uint32_t kept = SDL_utf8strlen(lv_textarea_get_text(field)) - (range.end - range.first);
        uint32_t room = limit > kept ? limit - kept : 0;
        if (SDL_utf8strlen(buf) > room) {
            uint32_t count = lsaf_snap(buf, room, false);
            buf[lsaf_utf8_advance(buf, count) - buf] = 0;
        }
    }
    if (!*buf) {
        SDL_free(buf);
        return false;
    }

    /* LV_EVENT_INSERT can reject a replacement after accepting the delete.
     * Keep a transient snapshot only for selected fields with app handlers. */
    char *original = NULL;
    uint32_t cursor = lv_textarea_get_cursor_pos(field);
    if (range.end && has_app_handlers(field)) {
        original = SDL_strdup(lv_textarea_get_text(field));
        if (!original) {
            SDL_free(buf);
            return false;
        }
    }
    bool deleted = false;
    lv_event_dsc_t *watch = lv_obj_add_event_cb(field, track_delete, LV_EVENT_DELETE, &deleted);
    bool ok = watch && (!range.end || erase(field, range, &deleted)) && !deleted;
    if (ok) {
        uint32_t pos = lv_textarea_get_cursor_pos(field);
        lv_textarea_add_text(field, buf);
        ok = !deleted && lv_textarea_get_cursor_pos(field) != pos;
    }
    if (watch && !ok && original && !deleted && lsaf_textedit_editable(field)) {
        if (SDL_strcmp(original, lv_textarea_get_text(field))) lv_textarea_set_text(field, original);
        if (!deleted) {
            lv_textarea_set_cursor_pos(field, cursor);
            lv_obj_t *label = lv_textarea_get_label(field);
            lv_label_set_text_selection_start(label, range.first);
            lv_label_set_text_selection_end(label, range.end);
        }
    }
    if (watch && !deleted) lv_obj_remove_event_dsc(field, watch);
    SDL_free(original);
    SDL_free(buf);
    return ok;
}

bool lsaf_textedit_insert(lv_obj_t *field, const char *text, edit_kind_t kind)
{
    lsaf_history_t *h = lsaf_history_begin(field);
    bool ok = insert(field, text);
    if (ok) {
        uint32_t cursor = lv_textarea_get_cursor_pos(field);
        uint32_t next = lsaf_snap(lv_textarea_get_text(field), cursor, true);
        if (next != cursor) lv_textarea_set_cursor_pos(field, next);
    }
    lsaf_history_end(h, field, kind);
    return ok;
}

bool lsaf_textedit_key(lv_obj_t *field, const SDL_KeyboardEvent *key)
{
#ifdef SDL_PLATFORM_MACOS
    const SDL_Keymod shortcut = SDL_KMOD_GUI;
#else
    const SDL_Keymod shortcut = SDL_KMOD_CTRL;
#endif
    if ((key->mod & shortcut) && !(key->mod & (SDL_KMOD_ALT | SDL_KMOD_MODE))) {
        switch (key->key) {
            case SDLK_Z:
                if (key->mod & SDL_KMOD_SHIFT) lsaf_textedit_redo(field);
                else lsaf_textedit_undo(field);
                return true;
            case SDLK_Y: lsaf_textedit_redo(field); return true;
            case SDLK_A: lsaf_textedit_select_all(field); return true;
            case SDLK_C: lsaf_textedit_copy(field); return true;
            case SDLK_X: lsaf_textedit_cut(field); return true;
            case SDLK_V: lsaf_textedit_paste(field); return true;
            default: break;
        }
    }
    selection_t range = lsaf_selection(field);
    if (key->key == SDLK_ESCAPE) {
        lv_textarea_clear_selection(field);
        return true;
    }
    if (lsaf_navigate(field, key, range)) return true;
    if (!range.end) return false;
    switch (key->key) {
        case SDLK_BACKSPACE:
        case SDLK_DELETE:
            lsaf_textedit_erase(field, range);
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (lv_textarea_get_one_line(field)) break;
            insert(field, "\n");
            return true;
        default: break;
    }
    return false;
}
