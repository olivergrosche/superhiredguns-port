/* Linux only: the file dialog of the first start, done with SDL3 (the one of the desktop); the same function as pick.c for Windows */
#include <SDL3/SDL.h>
#include <string.h>
static char *s_buf; static size_t s_size; static const char **s_file; static int s_max, s_n, s_done; static intptr_t s_turn;
static void SDLCALL got(void *u, const char *const *l, int filter)
{
    size_t at = 0; (void)filter; if ((intptr_t)u != s_turn) return;         /* the answer of a dialog nobody waits for any more */
    s_n = l ? 0 : -1;
    for (; l && *l && s_n < s_max; l++) { if (!**l) continue; const size_t k = strlen(*l) + 1; if (at + k > s_size) break; memcpy(s_buf + at, *l, k); s_file[s_n++] = s_buf + at; at += k; }
    s_done = 1;
}
int pick_files(const char *ask, char *buf, size_t size, const char **file, int max)
{
    s_buf = buf; s_size = size; s_file = file; s_max = max; s_n = s_done = 0;
    const SDL_PropertiesID p = SDL_CreateProperties(); SDL_SetStringProperty(p, SDL_PROP_FILE_DIALOG_TITLE_STRING, ask); SDL_SetBooleanProperty(p, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, true); SDL_SetPointerProperty(p, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, SDL_GL_GetCurrentWindow());
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, got, (void *)++s_turn, p); SDL_DestroyProperties(p);
    while (!s_done) { SDL_PumpEvents(); if (SDL_HasEvent(SDL_EVENT_QUIT)) { s_turn++; return 0; } SDL_Delay(10); }        /* the window was closed: the page sees that too */
    SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP); SDL_FlushEvents(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP);
    return s_n;                                                          /* -1: neither a portal nor zenity; the files can still be dropped on the window or put beside the program */
}

/* ---------------------------------------------------------------- one POST by HTTPS for wan.c: libcurl of the system, which nearly every desktop has; the status, 0 = no answer */
#include <dlfcn.h>
typedef struct { char *p; int n, size; } Got;
static size_t more(char *d, size_t a, size_t b, void *u) { Got *g = u; size_t n = a * b, k = n; if ((int)k > g->size - 1 - g->n) k = (size_t)(g->size - 1 - g->n); memcpy(g->p + g->n, d, k); g->n += (int)k; return n; }
int hg_https(const char *url, const char *body, char *out, int size)
{
    static const char *const L[] = { "libcurl.so.4", "libcurl-gnutls.so.4", "libcurl-nss.so.4" }; void *h = NULL; long st = 0; Got g = { out, 0, size }; out[0] = 0;
    for (int i = 0; i < 3 && !h; i++) h = dlopen(L[i], RTLD_NOW | RTLD_LOCAL);
    if (!h) return 0;
    void *(*init)(void) = (void *(*)(void))dlsym(h, "curl_easy_init"); int (*opt)(void *, int, ...) = (int (*)(void *, int, ...))dlsym(h, "curl_easy_setopt"), (*run)(void *) = (int (*)(void *))dlsym(h, "curl_easy_perform"), (*info)(void *, int, ...) = (int (*)(void *, int, ...))dlsym(h, "curl_easy_getinfo"); void (*end)(void *) = (void (*)(void *))dlsym(h, "curl_easy_cleanup");
    void *c = init && opt && run && info && end ? init() : NULL; if (!c) return 0;
    opt(c, 10002, url); opt(c, 10015, body); opt(c, 20011, more); opt(c, 10001, (void *)&g); opt(c, 13, 12L); opt(c, 78, 6L); opt(c, 99, 1L); opt(c, 10018, "SuperHiredGuns");        /* URL, POSTFIELDS, WRITEFUNCTION, WRITEDATA, TIMEOUT, CONNECTTIMEOUT, NOSIGNAL, USERAGENT */
    if (run(c) == 0) info(c, 0x200002, &st);                                              /* RESPONSE_CODE */
    end(c); out[g.n] = 0; return (int)st;
}
