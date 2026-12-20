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
