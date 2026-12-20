/* Linux only: the two windows of the first start, done with SDL3 (file dialog of the desktop); the same two functions as pick.c for Windows */
#include <SDL3/SDL.h>
#include <string.h>
static char *s_buf; static size_t s_size; static const char **s_file; static int s_max, s_n, s_done;
static void SDLCALL got(void *u, const char *const *l, int filter)
{
    size_t at = 0; (void)u; (void)filter; s_n = l ? 0 : -1;
    for (; l && *l && s_n < s_max; l++) { const size_t k = strlen(*l) + 1; if (at + k > s_size) break; memcpy(s_buf + at, *l, k); s_file[s_n++] = s_buf + at; at += k; }
    s_done = 1;
}
void pick_say(const char *title, const char *text) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, title, text, NULL); }
int pick_files(const char *title, const char *text, const char *ask, char *buf, size_t size, const char **file, int max)
{
    const SDL_MessageBoxButtonData b[2] = { { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "X" }, { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK" } };
    const SDL_MessageBoxData m = { SDL_MESSAGEBOX_INFORMATION, NULL, title, text, 2, b, NULL }; int hit = 0;
    (void)ask; if (!SDL_ShowMessageBox(&m, &hit) || hit != 1) return 0;
    s_buf = buf; s_size = size; s_file = file; s_max = max; s_n = s_done = 0;
    SDL_ShowOpenFileDialog(got, NULL, NULL, NULL, 0, NULL, true);
    while (!s_done) { SDL_PumpEvents(); SDL_Delay(10); }
    if (s_n < 0) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, SDL_GetError(), NULL); return 0; }       /* neither a portal nor zenity: the files can still be put beside the program */
    return s_n;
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
