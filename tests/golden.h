#ifndef LSAF_TEST_GOLDEN_H
#define LSAF_TEST_GOLDEN_H

#include <SDL3/SDL.h>

bool golden_check(const char *name, SDL_Surface *actual, const char *output, bool update, bool software);

#endif
