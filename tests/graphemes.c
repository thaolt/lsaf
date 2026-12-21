/* Exercise the streaming rules directly, including U+0000, which cannot
 * appear in an LVGL C string. Built separately from the framework. */
#include "../src/textedit/grapheme.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char line[16384];
    unsigned number = 0, cases = 0, errors = 0;
    while (fgets(line, sizeof(line), stdin)) {
        number++;
        line[strcspn(line, "#")] = 0;
        char *mark = strtok(line, " \t\r\n");
        if (!mark) continue;
        cases++;
        /* Also exercise indexed lookups after an ASCII prefix. Use a line
         * break to isolate the test case from the prefix. */
        char text[16384] = "abc\n";
        char *out = text + 4;
        bool breaks[4096];
        unsigned length = 0;
        bool c_string = true;
        break_state_t state = {.previous = GB_CONTROL};
        while (mark) {
            bool expected = !strcmp(mark, "÷");
            if (!expected && strcmp(mark, "×")) return 2;
            char *hex = strtok(NULL, " \t\r\n");
            if (!hex) {
                if (!expected) return 2;
                break;
            }
            char *end;
            unsigned long cp = strtoul(hex, &end, 16);
            if (*end || cp > 0x10ffff) return 2;
            if (length >= SDL_arraysize(breaks) || out + 4 >= text + sizeof(text)) return 2;
            breaks[length++] = expected;
            if (!cp) c_string = false;
            out = SDL_UCS4ToUTF8((Uint32)cp, out);
            if (boundary(&state, (Uint32)cp) != expected) {
                fprintf(stderr, "Line %u: wrong boundary before U+%04lX\n", number, cp);
                errors++;
            }
            mark = strtok(NULL, " \t\r\n");
            if (!mark) return 2;
        }
        if (!c_string) continue;
        *out = 0;
        for (unsigned i = 0; i < length; i++) {
            unsigned first = i, end = i + 1;
            while (first && !breaks[first]) first--;
            while (end < length && !breaks[end]) end++;
            selection_t range = lsaf_grapheme(text, i + 4);
            if (range.first != first + 4 || range.end != end + 4) {
                fprintf(stderr, "Line %u: wrong cluster at offset %u\n", number, i);
                errors++;
            }
        }
    }
    printf("%u grapheme cases, %u errors\n", cases, errors);
    return !cases || errors || ferror(stdin);
}
