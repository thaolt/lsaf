#include "textedit.h"

/* Independent, bounded histories for short UI text fields. Each edit keeps
 * both caret positions because selection can change between edits. */
#define MAX_EDITS 32
#define MAX_BYTES (256 * 1024)

typedef struct {
    char *text;
    uint32_t cursor, first, end;
} snapshot_t;

typedef struct {
    snapshot_t before, after;
    size_t bytes;
} edit_t;

struct lsaf_history {
    edit_t *edits;
    size_t bytes;
    unsigned count, position, capacity;
    Uint64 last;
    edit_kind_t kind;
    bool busy, deleted;
    snapshot_t pending;
};

static void discard(lsaf_history_t *h, unsigned from)
{
    while (h->count > from) {
        edit_t *edit = &h->edits[--h->count];
        h->bytes -= edit->bytes;
        SDL_free(edit->before.text);
        SDL_free(edit->after.text);
    }
    if (!from) {
        SDL_free(h->edits);
        h->edits = NULL;
        h->capacity = 0;
    }
    h->position = from;
    h->kind = EDIT_SINGLE;
}

void lsaf_history_event(lv_event_t *event)
{
    if (lv_event_get_target(event) != lv_event_get_current_target(event)) return;
    lsaf_history_t *h = lv_event_get_user_data(event);
    switch (lv_event_get_code(event)) {
        case LV_EVENT_DELETE:
            h->deleted = true;
            if (!h->busy) {
                discard(h, 0);
                SDL_free(h);
            }
            break;
        case LV_EVENT_VALUE_CHANGED:
            /* An application changed the value outside an LSAF command. */
            if (!h->busy) discard(h, 0);
            break;
        case LV_EVENT_DEFOCUSED:
        case LV_EVENT_PRESSED:
            h->kind = EDIT_SINGLE;
            break;
        default: break;
    }
}

static lsaf_history_t *history(lv_obj_t *field, bool create)
{
    if (!field || !lv_obj_has_class(field, &lv_textarea_class)) return NULL;
    lsaf_history_t *h = NULL;
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        lv_event_dsc_t *d = lv_obj_get_event_dsc(field, i);
        if (lv_event_dsc_get_cb(d) == lsaf_history_event) {
            h = lv_event_dsc_get_user_data(d);
            break;
        }
    }
    if (h && h->busy) return NULL;
    if (lv_textarea_get_password_mode(field)) {
        if (h) discard(h, 0);
        return NULL;
    }
    if (lv_obj_has_state(field, LV_STATE_DISABLED)) return NULL;
    if (h && h->count) {
        const char *expected = h->position ? h->edits[h->position - 1].after.text : h->edits[0].before.text;
        if (SDL_strcmp(expected, lv_textarea_get_text(field))) discard(h, 0);
    }
    if (!h && create) {
        h = SDL_calloc(1, sizeof(*h));
        if (h && !lv_obj_add_event_cb(field, lsaf_history_event, LV_EVENT_ALL, h)) {
            SDL_free(h);
            return NULL;
        }
    }
    return h;
}

void lsaf_history_break_group(lv_obj_t *field)
{
    lsaf_history_t *h = history(field, false);
    if (h) h->kind = EDIT_SINGLE;
}

static snapshot_t capture(lv_obj_t *field)
{
    lv_obj_t *label = lv_textarea_get_label(field);
    const char *text = lv_textarea_get_text(field);
    return (snapshot_t){
        SDL_strlen(text) < MAX_BYTES ? SDL_strdup(text) : NULL,
        lv_textarea_get_cursor_pos(field),
        lv_label_get_text_selection_start(label),
        lv_label_get_text_selection_end(label)
    };
}

lsaf_history_t *lsaf_history_begin(lv_obj_t *field)
{
    lsaf_history_t *h = history(field, true);
    if (h) {
        h->busy = true;
        h->pending = capture(field);
    }
    return h;
}

static bool finish(lsaf_history_t *h)
{
    h->busy = false;
    if (!h->deleted) return true;
    discard(h, 0);
    SDL_free(h);
    return false;
}

void lsaf_history_end(lsaf_history_t *h, lv_obj_t *field, edit_kind_t kind)
{
    if (!h) return;
    snapshot_t before = h->pending;
    h->pending = (snapshot_t){0};
    if (!finish(h)) {
        SDL_free(before.text);
        return;
    }
    if (!before.text || lv_textarea_get_password_mode(field)) {
        SDL_free(before.text);
        discard(h, 0);
        return;
    }
    if (!SDL_strcmp(before.text, lv_textarea_get_text(field))) {
        SDL_free(before.text);
        return;
    }
    snapshot_t after = capture(field);
    if (!after.text) {
        SDL_free(before.text);
        discard(h, 0);
        return;
    }

    Uint64 now = SDL_GetTicks();
    /* A replacement starts a new typing run, including its first character. */
    bool replacing = before.first != LV_LABEL_TEXT_SELECTION_OFF && before.first != before.end;
    if (h->position < h->count) discard(h, h->position);
    if (!replacing && kind != EDIT_SINGLE && kind == h->kind && now - h->last < 800 && h->count &&
        h->edits[h->count - 1].after.cursor == before.cursor) {
        edit_t *last = &h->edits[--h->count];
        h->bytes -= last->bytes;
        SDL_free(last->after.text);
        SDL_free(before.text);
        before = last->before;
    }
    size_t bytes = SDL_strlen(before.text) + SDL_strlen(after.text) + 2;
    if (bytes > MAX_BYTES) {
        SDL_free(before.text);
        SDL_free(after.text);
        discard(h, 0);
        return;
    }
    while (h->count == MAX_EDITS || h->bytes + bytes > MAX_BYTES) {
        h->bytes -= h->edits[0].bytes;
        SDL_free(h->edits[0].before.text);
        SDL_free(h->edits[0].after.text);
        h->count--;
        SDL_memmove(h->edits, h->edits + 1, h->count * sizeof(edit_t));
    }
    /* Most fields only need a few undo steps. Grow without moving the
     * history object registered with LVGL's event callback. */
    if (h->count == h->capacity) {
        unsigned capacity = h->capacity ? SDL_min(h->capacity * 2, MAX_EDITS) : 4;
        edit_t *edits = SDL_realloc(h->edits, capacity * sizeof(*edits));
        if (!edits) {
            SDL_free(before.text);
            SDL_free(after.text);
            discard(h, 0);
            return;
        }
        h->edits = edits;
        h->capacity = capacity;
    }
    h->edits[h->count++] = (edit_t){before, after, bytes};
    h->position = h->count;
    h->bytes += bytes;
    h->last = now;
    h->kind = kind;
}

static void restore(lv_obj_t *field, const snapshot_t *state)
{
    uint32_t cursor = state->cursor;
    if (state->first != LV_LABEL_TEXT_SELECTION_OFF && state->first != state->end) {
        bool reverse = cursor == state->first;
        lsaf_select_to(field, reverse ? state->end : state->first,
                       reverse ? state->first : state->end);
    } else lsaf_select_to(field, cursor, cursor);
}

static bool replay(lv_obj_t *field, bool redo)
{
    lsaf_history_t *h = history(field, false);
    if (!h || (redo ? h->position == h->count : !h->position)) return false;
    edit_t *edit = &h->edits[redo ? h->position : h->position - 1];
    snapshot_t *target = redo ? &edit->after : &edit->before;
    snapshot_t *current = redo ? &edit->before : &edit->after;
    h->busy = true;
    h->kind = EDIT_SINGLE;
    lv_textarea_set_text(field, target->text);
    bool ok = !h->deleted && !SDL_strcmp(lv_textarea_get_text(field), target->text);
    if (ok) {
        restore(field, target);
        if (redo) h->position++;
        else h->position--;
    } else if (!h->deleted) {
        /* A filter may have changed since the original edit. */
        lv_textarea_set_text(field, current->text);
        if (!h->deleted) restore(field, current);
    }
    return finish(h) && ok;
}

bool lsaf_textedit_can_undo(lv_obj_t *field)
{
    lsaf_history_t *h = history(field, false);
    return h && h->position;
}

bool lsaf_textedit_can_redo(lv_obj_t *field)
{
    lsaf_history_t *h = history(field, false);
    return h && h->position < h->count;
}

bool lsaf_textedit_undo(lv_obj_t *field)
{
    return replay(field, false);
}

bool lsaf_textedit_redo(lv_obj_t *field)
{
    return replay(field, true);
}
