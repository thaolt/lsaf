/* UI-thread editing costs, excluding presentation and native IME latency. */
#include "../src/sdl_driver.h"
#include <stdio.h>

static double average_us(Uint64 start, unsigned count)
{
    return (SDL_GetTicksNS() - start) / (1000.0 * count);
}

static bool measure(lv_obj_t *field, unsigned repeats)
{
    static const char phrase[] = "Xin chào Việt Nam! a\u0306\u0301 ";
    char *text = SDL_malloc(repeats * (sizeof(phrase) - 1) + 1);
    if (!text) return false;
    for (unsigned i = 0; i < repeats; i++)
        SDL_memcpy(text + i * (sizeof(phrase) - 1), phrase, sizeof(phrase));
    uint32_t length = SDL_utf8strlen(text);
    lv_textarea_set_text(field, text);
    SDL_free(text);
    const char *value = lv_textarea_get_text(field);
    lv_obj_update_layout(field);
    SDL_KeyboardEvent arrow = {0};
    Uint64 start = SDL_GetTicksNS();
    for (unsigned i = 0; i < 2000; i++)
        lsaf_grapheme(value, length - 1 - i % 16);
    double lookup = average_us(start, 2000);
    start = SDL_GetTicksNS();
    for (unsigned i = 0; i < 200; i++) {
        arrow.key = i % 2 ? SDLK_RIGHT : SDLK_LEFT;
        if (!lsaf_textedit_key(field, &arrow)) return false;
    }
    double move = average_us(start, 200);
    start = SDL_GetTicksNS();
    for (unsigned i = 0; i < 40; i++) {
        if (!lsaf_textedit_insert(field, "đ", EDIT_SINGLE) || !lsaf_textedit_undo(field)) return false;
    }
    printf("%u code points: lookup %.2f us, arrow %.2f us, insert + undo %.2f us\n",
           (unsigned)length, lookup, move, average_us(start, 40));
    return true;
}

/* Check SDL allocation balance separately from timing and font warm-up. */
static bool churn(void)
{
    int baseline = SDL_GetNumAllocations();
    for (unsigned i = 0; i < 100; i++) {
        lv_obj_t *field = lv_textarea_create(lv_screen_active());
        for (unsigned j = 0; j < 36; j++) {
            if (!lsaf_textedit_insert(field, "a\u0306\u0301", EDIT_SINGLE)) return false;
        }
        if (!lsaf_textedit_undo(field) || !lsaf_textedit_redo(field)) return false;
        lv_textarea_set_text(field, "reset");
        if (lsaf_textedit_can_undo(field)) return false;
        if (!lsaf_textedit_insert(field, "!", EDIT_SINGLE)) return false;
        lv_obj_delete(field);
    }
    printf("100 field lifecycles: SDL allocation count delta %+d\n", SDL_GetNumAllocations() - baseline);
    return true;
}

int main(void)
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    if (!lsaf_init("Editing benchmark", 420, 300)) return 1;
    lv_obj_t *field = lv_textarea_create(lv_screen_active());
    lv_obj_set_size(field, 380, 220);
    bool ok = measure(field, 4) && measure(field, 40) && measure(field, 200) && churn();
    lsaf_deinit();
    return ok ? 0 : 1;
}
