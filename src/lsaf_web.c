/* Browser services missing from SDL's Emscripten port: IME and on-screen
 * keyboard input, the system clipboard and file dialogs. */
#ifdef __EMSCRIPTEN__
#include "sdl_driver.h"
#include <emscripten.h>
#include <stdlib.h>
#include <string.h>

EM_JS_DEPS(lsaf_web, "$UTF8ToString,$stringToNewUTF8");

/* An invisible input owns the DOM focus while an LVGL field is being edited.
 * SDL still sees keys as they bubble to the window. Characters SDL handled
 * through keypress never reach the input, so only composed text arrives here. */
EM_JS(void, web_text_start, (int password), {
    let input = Module.lsafInput;
    if (!input) {
        input = Module.lsafInput = document.body.appendChild(document.createElement('input'));
        input.style.cssText = 'position:fixed;left:0;top:0;width:1px;height:1px;padding:0;border:0;' +
            'opacity:0;font-size:16px';
        input.autocomplete = 'off';
        input.spellcheck = false;
        const send = (editing, text) => _lsaf_web_text(editing, stringToNewUTF8(text));
        const mac = /Mac|iP(hone|ad)/.test(navigator.platform);
        input.addEventListener('keydown', event => {
            const key = event.key.toLowerCase();
            if (event.isComposing || event.keyCode === 229) {
                event.stopPropagation();
            } else if ((event.ctrlKey || event.metaKey) && key === 'v') {
                event.stopPropagation(); // Let the browser raise "paste".
            } else if (mac && event.metaKey && 'acxyz'.includes(key)) {
                event.preventDefault();
                event.stopPropagation();
                _lsaf_web_shortcut(key.charCodeAt(0), event.shiftKey);
            }
        });
        input.addEventListener('paste', event => {
            event.preventDefault();
            _lsaf_web_paste(stringToNewUTF8(event.clipboardData.getData('text/plain')));
        });
        input.addEventListener('compositionupdate', event => send(1, event.data));
        input.addEventListener('compositionend', event => {
            send(1, "");
            if (event.data) send(0, event.data);
            input.value = "";
        });
        input.addEventListener('input', event => {
            if (event.isComposing) return;
            if (event.inputType === 'insertText' && event.data) send(0, event.data);
            input.value = "";
        });
        /* Clicking the canvas takes the DOM focus. Take it back, inside the
         * gesture so that touch browsers show their keyboard again. */
        document.addEventListener("pointerup", () => {
            if (Module.lsafEditing) input.focus({ preventScroll: true });
        });
    }
    Module.lsafEditing = true;
    input.type = password ? 'password' : 'text';
    input.value = "";
    input.focus({ preventScroll: true });
});

EM_JS(void, web_text_stop, (void), {
    Module.lsafEditing = false;
    Module.lsafInput?.blur();
});

EM_JS(void, web_text_area, (int x, int y, int height), {
    const input = Module.lsafInput;
    if (!input) return;
    const canvas = Module.canvas.getBoundingClientRect();
    input.style.left = canvas.left + x + 'px';
    input.style.top = canvas.top + y + 'px';
    input.style.height = height + 'px';
});

EM_JS(void, web_copy, (const char *text), {
    navigator.clipboard?.writeText(UTF8ToString(text)).catch(error => console.warn(error));
});

EM_JS(void, web_open, (void *request, const char *accept), {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = UTF8ToString(accept);
    input.style.display = 'none';
    const finish = path => {
        input.remove();
        _lsaf_web_picked(request, path ? stringToNewUTF8(path) : 0);
    };
    input.addEventListener('cancel', () => finish(""));
    input.addEventListener('change', async () => {
        const file = input.files[0];
        if (!file) return finish("");
        try {
            const bytes = new Uint8Array(await file.arrayBuffer());
            /* Keep one picked file in memory. */
            if (Module.lsafPicked) FS.unlink(Module.lsafPicked);
            Module.lsafPicked = null;
            FS.mkdirTree('/tmp/lsaf-open');
            const path = '/tmp/lsaf-open/' + file.name;
            FS.writeFile(path, bytes);
            Module.lsafPicked = path;
            finish(path);
        } catch (error) {
            console.error(error);
            finish(null);
        }
    });
    document.body.appendChild(input);
    input.click();
});

EM_JS(void, web_download, (const char *path), {
    const file = UTF8ToString(path);
    if (!FS.analyzePath(file).exists) return;
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([FS.readFile(file)], { type: 'application/octet-stream' }));
    link.download = file.slice(file.lastIndexOf('/') + 1);
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    FS.unlink(file);
});

/* Give the canvas an explicit CSS size for SDL to follow. Its own detection
 * reads a 1px probe, which fails at fractional browser zoom. */
EM_JS(void, lsaf_web_canvas_size, (int width, int height, int resizable), {
    Module.canvas.style.width = resizable ? "100%" : width + "px";
    Module.canvas.style.height = resizable ? "100%" : height + "px";
});

/* Strings referenced by queued SDL events. */
static char *texts[64];
static int text_count;
static SDL_WindowID text_window;

typedef struct request {
    SDL_DialogFileCallback callback;
    void *userdata;
    char *path;
    bool save, failed;
    struct request *next;
} request_t;

static request_t *finished, **finished_tail = &finished;

static void complete(request_t *request)
{
    request->next = NULL;
    *finished_tail = request;
    finished_tail = &request->next;
}

EMSCRIPTEN_KEEPALIVE void lsaf_web_text(int editing, char *text)
{
    SDL_Event event = {0};
    if (editing) {
        event.type = SDL_EVENT_TEXT_EDITING;
        event.edit.windowID = text_window;
        event.edit.text = text;
        event.edit.start = (Sint32)SDL_utf8strlen(text);
    } else {
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = text_window;
        event.text.text = text;
    }
    if (text_count < (int)SDL_arraysize(texts) && SDL_PushEvent(&event)) texts[text_count++] = text;
    else free(text);
}

EMSCRIPTEN_KEEPALIVE void lsaf_web_shortcut(int key, int shift)
{
    SDL_Event event = {0};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = text_window;
    event.key.key = (SDL_Keycode)key;
    event.key.mod = SDL_KMOD_LCTRL | (shift ? SDL_KMOD_LSHIFT : 0);
    event.key.down = true;
    SDL_PushEvent(&event);
}

EMSCRIPTEN_KEEPALIVE void lsaf_web_paste(char *text)
{
    SDL_SetClipboardText(text);
    free(text);
    lsaf_web_shortcut(SDLK_V, 0);
}

EMSCRIPTEN_KEEPALIVE void lsaf_web_picked(request_t *request, char *path)
{
    request->path = path;
    request->failed = !path;
    complete(request);
}

void lsaf_web_text_input(SDL_Window *window, bool password)
{
    if (window) {
        text_window = SDL_GetWindowID(window);
        web_text_start(password);
    } else web_text_stop();
}

void lsaf_web_text_area(const SDL_Rect *area)
{
    web_text_area(area->x, area->y, area->h);
}

void lsaf_web_copy(const char *text)
{
    web_copy(text);
}

/* Call after draining the event queue. Dialog callbacks run here so that
 * applications may use LVGL from them. */
void lsaf_web_poll(void)
{
    while (text_count) free(texts[--text_count]);
    while (finished) {
        request_t *request = finished;
        finished = request->next;
        if (!finished) finished_tail = &finished;
        const char *paths[] = {request->path && *request->path ? request->path : NULL, NULL};
        request->callback(request->userdata, request->failed ? NULL : paths, -1);
        if (request->save && request->path) web_download(request->path);
        free(request->path);
        free(request);
    }
}

static request_t *request_create(SDL_DialogFileCallback callback, void *userdata)
{
    request_t *request = calloc(1, sizeof(*request));
    if (!request) {
        callback(userdata, NULL, -1);
        return NULL;
    }
    request->callback = callback;
    request->userdata = userdata;
    return request;
}

/* Browsers only open a picker shortly after a click or key press. */
void SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window,
                            const SDL_DialogFileFilter *filters, int nfilters,
                            const char *default_location, bool allow_many)
{
    (void)window;
    (void)default_location;
    (void)allow_many;
    request_t *request = request_create(callback, userdata);
    if (!request) return;

    char accept[256] = "";
    for (int i = 0; i < nfilters; i++) {
        const char *pattern = filters[i].pattern;
        if (SDL_strcmp(pattern, "*") == 0) {
            accept[0] = '\0';
            break;
        }
        while (*pattern) {
            size_t length = strcspn(pattern, ";");
            size_t used = SDL_strlen(accept);
            SDL_snprintf(accept + used, sizeof(accept) - used, "%s.%.*s", used ? "," : "", (int)length, pattern);
            pattern += length + (pattern[length] == ';');
        }
    }
    web_open(request, accept);
}

/* The callback writes the file, which is then offered as a download. */
void SDL_ShowSaveFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window,
                            const SDL_DialogFileFilter *filters, int nfilters,
                            const char *default_location)
{
    (void)window;
    (void)filters;
    (void)nfilters;
    request_t *request = request_create(callback, userdata);
    if (!request) return;
    const char *name = default_location ? default_location : "";
    const char *slash = SDL_strrchr(name, '/');
    if (slash) name = slash + 1;
    SDL_asprintf(&request->path, "/tmp/lsaf-save/%s", *name ? name : "download");
    request->save = true;
    request->failed = !request->path || !SDL_CreateDirectory("/tmp/lsaf-save");
    if (!request->failed) SDL_RemovePath(request->path);
    complete(request);
}

EM_JS(void, lsaf_web_stopped, (void), {
    Module.lsafStopped?.();
});
#endif
