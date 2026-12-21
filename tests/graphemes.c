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
            if (boundary(&state, (Uint32)cp) != expected) {
                fprintf(stderr, "Line %u: wrong boundary before U+%04lX\n", number, cp);
                errors++;
            }
            mark = strtok(NULL, " \t\r\n");
            if (!mark) return 2;
        }
    }
    printf("%u grapheme cases, %u errors\n", cases, errors);
    return !cases || errors || ferror(stdin);
}
