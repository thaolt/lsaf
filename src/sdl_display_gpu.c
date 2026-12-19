#include "sdl_driver.h"
#include <SDL3/SDL.h>

#include "../lvgl/src/drivers/opengles/glad/include/glad/gles2.h"
#include "../lvgl/src/drivers/opengles/lv_opengles_texture_private.h"

static SDL_Window *window;
static SDL_GLContext context;

static GLADapiproc get_gl_proc(const char *name)
{
    return (GLADapiproc)SDL_GL_GetProcAddress(name);
}

static void flush(lv_display_t *display, const lv_area_t *area, lv_draw_buf_t *draw_buf)
{
    (void)area;
    (void)draw_buf;
    if (lv_display_flush_is_last(display)) {
        lv_opengles_texture_render_display(lv_display_get_driver_data(display), display);
        SDL_GL_SwapWindow(window);
    }
    lv_display_flush_ready(display);
}

lv_display_t *lswf_sdl_display_create(const char *title, int width, int height)
{
    if (width <= 0 || height <= 0) {
        return NULL;
    }

    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0) ||
        !SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8) ||
        !SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1)) {
        SDL_Log("%s", SDL_GetError());
        return NULL;
    }

    window = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL);
    if (!window) {
        SDL_Log("%s", SDL_GetError());
        return NULL;
    }

    context = SDL_GL_CreateContext(window);
    if (!context || !gladLoadGLES2(get_gl_proc)) {
        SDL_Log("Unable to initialize OpenGL ES: %s", SDL_GetError());
        return NULL;
    }

    if (!SDL_GL_SetSwapInterval(0)) {
        SDL_Log("Unable to disable OpenGL VSync: %s", SDL_GetError());
    }
    SDL_Log("OpenGL renderer: %s", (const char *)glGetString(GL_RENDERER));
    int interval;
    if (SDL_GL_GetSwapInterval(&interval)) {
        SDL_Log("OpenGL swap interval: %d", interval);
    }

    if (lv_opengles_init() != LV_RESULT_OK) {
        SDL_Log("Unable to initialize LVGL's OpenGL renderer");
        return NULL;
    }

    lv_display_t *display = lv_opengles_texture_create(width, height);
    if (!display) {
        return NULL;
    }
    lv_display_set_render_mode(display, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_draw_buf_flush_cb(display, flush);
    return display;
}

SDL_Window *lswf_sdl_display_get_window(void)
{
    return window;
}

void lswf_sdl_display_destroy(void)
{
    if (context) {
        lv_opengles_deinit();
        SDL_GL_DestroyContext(context);
        context = NULL;
    }
    if (window) {
        SDL_DestroyWindow(window);
        window = NULL;
    }
}
