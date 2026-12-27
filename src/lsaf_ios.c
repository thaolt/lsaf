#include <SDL3/SDL_platform_defines.h>

#ifdef SDL_PLATFORM_IOS
/* Defines main(), which starts UIKit and then calls the application's SDL_main. */
#include <SDL3/SDL_main.h>
#endif
