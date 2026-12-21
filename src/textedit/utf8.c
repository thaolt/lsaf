#include "textedit.h"

const char *lsaf_utf8_advance(const char *s, uint32_t count)
{
    while (count-- && *s) SDL_StepUTF8(&s, NULL);
    return s;
}

enum token { SPACE, WORD, PUNCT };

static enum token classify(Uint32 c)
{
    if (c <= ' ' || c == 0xa0 || (c >= 0x2000 && c <= 0x200a) || c == 0x202f || c == 0x3000)
        return SPACE;
    if (c < 128) return SDL_isalnum((int)c) || c == '_' ? WORD : PUNCT;
    return (c >= 0x2010 && c <= 0x206f) ? PUNCT : WORD;
}

bool lsaf_utf8_is_space(const char *text)
{
    return classify(SDL_StepUTF8(&text, NULL)) == SPACE;
}

/* Expand over adjacent characters of one kind without indexing UTF-8 bytes
 * with a character offset. Passwords always behave as one opaque word. */
selection_t lsaf_token_at(lv_obj_t *field, uint32_t pos)
{
    const char *text = lv_textarea_get_text(field);
    uint32_t length = (uint32_t)SDL_utf8strlen(text);
    if (!length || lv_textarea_get_password_mode(field)) return (selection_t){0, length};
    if (pos >= length) pos = length - 1;
    const char *left = lsaf_utf8_advance(text, pos);
    const char *right = left;
    enum token kind = classify(SDL_StepUTF8(&right, NULL));
    selection_t range = {pos, pos + 1};
    while (left > text && classify(SDL_StepBackUTF8(text, &left)) == kind) range.first--;
    while (*right && classify(SDL_StepUTF8(&right, NULL)) == kind) range.end++;
    return range;
}

uint32_t lsaf_word_edge(lv_obj_t *field, uint32_t pos, bool forward)
{
    const char *text = lv_textarea_get_text(field);
    uint32_t length = (uint32_t)SDL_utf8strlen(text);
    if (lv_textarea_get_password_mode(field)) return forward ? length : 0;
    if (!forward) {
        const char *p = lsaf_utf8_advance(text, pos);
        while (pos && classify(SDL_StepBackUTF8(text, &p)) == SPACE) pos--;
        return pos ? lsaf_token_at(field, pos - 1).first : 0;
    }
#ifdef SDL_PLATFORM_MACOS
    const char *p = lsaf_utf8_advance(text, pos);
    while (*p && classify(SDL_StepUTF8(&p, NULL)) == SPACE) pos++;
    return pos < length ? lsaf_token_at(field, pos).end : length;
#else
    if (pos >= length) return length;
    pos = lsaf_token_at(field, pos).end;
    const char *p = lsaf_utf8_advance(text, pos);
    while (*p && classify(SDL_StepUTF8(&p, NULL)) == SPACE) pos++;
    return pos;
#endif
}
