#include "sdl_driver.h"

bool lsaf_sdl_clipboard_has_text(void)
{
    return SDL_HasClipboardText();
}

bool lsaf_textedit_copy(lv_obj_t *field)
{
    if (!lsaf_textedit_editable(field) || lv_textarea_get_password_mode(field)) return false;
    selection_t range = lsaf_selection(field);
    if (!range.end) return false;
    const char *start = lsaf_utf8_advance(lv_textarea_get_text(field), range.first);
    const char *end = lsaf_utf8_advance(start, range.end - range.first);
    char *text = SDL_strndup(start, (size_t)(end - start));
    if (!text) return false;
    bool ok = SDL_SetClipboardText(text);
#ifdef __EMSCRIPTEN__
    if (ok) lsaf_web_copy(text);
#endif
    SDL_free(text);
    return ok;
}

bool lsaf_textedit_paste(lv_obj_t *field)
{
    if (!lsaf_textedit_editable(field)) return false;
    char *text = SDL_GetClipboardText();
    bool ok = lsaf_textedit_insert(field, text, EDIT_SINGLE);
    SDL_free(text);
    return ok;
}
