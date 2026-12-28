/* Reference images are read-only unless update-golden is explicitly requested. */
#include <stdio.h>
#include "golden.h"

#if SDL_VERSION_ATLEAST(3, 4, 0)
static bool save(SDL_Surface *surface, const char *directory, const char *name, const char *suffix)
{
    char path[512];
    SDL_snprintf(path, sizeof(path), "%s/%s%s.png", directory, name, suffix);
    if (SDL_SavePNG(surface, path)) return true;
    fprintf(stderr, "Cannot save %s: %s\n", path, SDL_GetError());
    return false;
}

bool golden_check(const char *name, SDL_Surface *actual, const char *output, bool update, bool software)
{
    bool images = SDL_strncmp(name, "images", 6) == 0;
    bool transformed = images || SDL_strncmp(name, "layers", 6) == 0 || SDL_strncmp(name, "widgets", 7) == 0;
    /* SDL software rasterizes geometry and transformed textures differently.
     * A software update must never replace the shared OpenGL baselines. */
    if (software && update && !transformed) return true;
    const char *directory = software && transformed ? "tests/golden/software" : "tests/golden";
    if (update) return save(actual, directory, name, "");

    char path[256];
    SDL_snprintf(path, sizeof(path), "%s/%s.png", directory, name);
    SDL_Surface *png = SDL_LoadPNG(path);
    SDL_Surface *expected = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_XRGB8888) : NULL;
    SDL_DestroySurface(png);
    if (!expected || expected->w != actual->w || expected->h != actual->h) {
        fprintf(stderr, "%s FAIL: %s\n", path, expected ? "wrong dimensions" : SDL_GetError());
        save(actual, output, name, "-actual");
        SDL_DestroySurface(expected);
        return false;
    }

    SDL_Surface *diff = SDL_CreateSurface(actual->w, actual->h, SDL_PIXELFORMAT_XRGB8888);
    if (!diff) {
        SDL_DestroySurface(expected);
        return false;
    }
    /* Only allow isolated edge differences on transformed geometry. */
    int allowed = 0;
    if (images) allowed = actual->w * actual->h * 35 / 10000;
    else if (transformed || SDL_strncmp(name, "custom", 6) == 0) allowed = actual->w * actual->h * 15 / 10000;
    int outside = 0;
    for (int y = 0; y < actual->h; y++) {
        const Uint32 *a = (const Uint32 *)((const Uint8 *)actual->pixels + y * actual->pitch);
        const Uint32 *b = (const Uint32 *)((const Uint8 *)expected->pixels + y * expected->pitch);
        Uint32 *d = (Uint32 *)((Uint8 *)diff->pixels + y * diff->pitch);
        for (int x = 0; x < actual->w; x++) {
            int delta = 0;
            for (int c = 0; c < 24; c += 8) {
                int error = (int)((a[x] >> c) & 255) - (int)((b[x] >> c) & 255);
                delta = SDL_max(delta, SDL_abs(error));
            }
            outside += delta > 8;
            d[x] = delta > 8 ? 0xff0000 : (b[x] >> 2) & 0x3f3f3f;
        }
    }
    if (outside > allowed) {
        fprintf(stderr, "%s FAIL: %d pixels outside tolerance (allowed %d), see %s\n", name, outside, allowed, output);
        save(expected, output, name, "-expected");
        save(actual, output, name, "-actual");
        save(diff, output, name, "-difference");
    }
    SDL_DestroySurface(diff);
    SDL_DestroySurface(expected);
    return outside <= allowed;
}
#else
bool golden_check(const char *name, SDL_Surface *actual, const char *output, bool update, bool software)
{
    (void)name;
    (void)actual;
    (void)output;
    (void)update;
    (void)software;
    fprintf(stderr, "Golden images require SDL 3.4 or newer for PNG support.\n");
    return false;
}
#endif
