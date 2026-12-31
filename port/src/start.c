/* The page of the first start: says what the game needs, takes the player's own files and shows what was wrong with them. The processor paints it into one picture, so that it looks the same on
 * every system; OpenGL only brings that to the screen, and the game goes on in the same window. Picture and letters lie in start/, embed.py packs them into startdata.h; made by tools/startbild. */
#include "hg.h"
#include "import.h"
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third/stb_image.h"
#include "../third/imstb_truetype.h"
#include "startdata.h"

const char *g_firsttest;                                                   /* self test: files to drop, "a|b;c" = first a and b, then c */
enum { E_MAIN, E_LANG, E_QUIT, ENTRIES, E_DROP };                          /* what can be chosen; files dropped on the window */
typedef struct { const char *text, *button, *hint; char head[120]; bool busy, only; } Page;        /* texts in the language of the moment; only: nothing but the button */
typedef struct { float x, y, w, h; } Box;

/* ---------------------------------------------------------------- painting */
static uint32_t *s_px, *s_back; static int s_w, s_h; static float s_u, s_top, s_left; static bool s_big;      /* s_u: pixels for one unit of the page, which is 720 high; s_big: for fingers */
static stbtt_fontinfo s_font[2]; static Box s_box[ENTRIES]; static int s_lines;                          /* s_lines: of the text, for the test */
static uint32_t mix(uint32_t a, uint32_t b, int k)                        /* k of 255 parts of b */
{
    uint32_t o = 0xFF000000u;
    for (int i = 0; i < 24; i += 8) o |= ((a >> i & 255) * (uint32_t)(255 - k) + (b >> i & 255) * (uint32_t)k + 127) / 255 << i;
    return o;
}
#define INK(r, g, b) (0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (r))
#define WHITE INK(236, 240, 244)
#define GREY INK(178, 188, 198)
#define GOLD INK(255, 204, 102)
static float ease(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static bool back(void)                                                    /* the picture, darker under the text, and the lettering */
{
    int w, h, n, tw, th; uint8_t *p = stbi_load_from_memory(START_bild_jpg, sizeof START_bild_jpg, &w, &h, &n, 3), *t = stbi_load_from_memory(START_titel_png, sizeof START_titel_png, &tw, &th, &n, 1);
    if (!p || !t) { free(p); free(t); return false; }
    const float k = fmaxf((float)s_w / w, (float)s_h / h), ox = w - s_w / k - w * .05f * ease(0, .4f, 16 / 9.f - (float)s_w / s_h), oy = (h - s_h / k) * .4f; uint32_t seed = 1;          /* fills the window, right edge at the right; in narrow windows a little further, away from the text */
    for (int y = 0; y < s_h; y++) {
        const float fy = fminf(fmaxf(oy + (y + .5f) / k - .5f, 0), h - 1.001f); const int iy = (int)fy; const float b = fy - iy;
        for (int x = 0; x < s_w; x++) {
            const float fx = fminf(fmaxf(ox + (x + .5f) / k - .5f, 0), w - 1.001f); const int ix = (int)fx; const float a = fx - ix; const uint8_t *q = p + ((size_t)iy * w + ix) * 3, *r = q + w * 3;
            const float dark = .46f + .54f * ease(400, 610, x / s_u - s_left); int o[3];
            seed = seed * 1664525u + 1013904223u; const float grain = ((seed >> 24) + (seed >> 16 & 255)) * (5.f / 255) - 5;        /* against bands in the dark */
            for (int c = 0; c < 3; c++) { const float v = ((q[c] * (1 - a) + q[c + 3] * a) * (1 - b) + (r[c] * (1 - a) + r[c + 3] * a) * b) * dark + grain; o[c] = v < 0 ? 0 : v > 255 ? 255 : (int)(v + .5f); }
            s_back[(size_t)y * s_w + x] = INK(o[0], o[1], o[2]);
        }
    }
    const float f = 4 / s_u; const int x0 = (int)((56 + s_left) * s_u), y0 = (int)(s_top + 68 * s_u);                                              /* four dots of the lettering are one unit */
    for (int y = 0; y < th / f; y++) for (int x = 0; x < tw / f; x++) {
        const int ax = (int)(x * f), ay = (int)(y * f), bx = (int)fminf(fmaxf(ax + 1, (x + 1) * f), tw), by = (int)fminf(fmaxf(ay + 1, (y + 1) * f), th); int sum = 0, m = 0;
        for (int j = ay; j < by; j++) for (int i = ax; i < bx; i++) { sum += t[(size_t)j * tw + i]; m++; }
        if (sum && x0 + x < s_w && y0 + y >= 0 && y0 + y < s_h) { uint32_t *z = &s_back[(size_t)(y0 + y) * s_w + x0 + x]; *z = mix(*z, y * f < 46 * 4 ? INK(196, 212, 224) : WHITE, sum / m); }
    }
    stbi_image_free(p); stbi_image_free(t); return true;
}
static bool size(int w, int h, bool big)
{
    if (w == s_w && h == s_h && big == s_big && s_px) return true;
    free(s_px); free(s_back); s_px = malloc((size_t)w * h * 4); s_back = malloc((size_t)w * h * 4); s_w = w; s_h = h; s_big = big;
    s_u = fminf(h / 720.f, w / 900.f); s_top = (h - 720 * s_u) * .5f; s_left = big && w > h * 1.8f ? 40 : 0;          /* long phones have a camera in the left edge */
    if (!stbtt_InitFont(&s_font[0], START_medium_ttf, 0) || !stbtt_InitFont(&s_font[1], START_fett_ttf, 0) || !s_px || !s_back || !back()) { free(s_px); free(s_back); s_px = s_back = NULL; return false; }
    return true;
}
static int letter(const char **s) { const uint8_t *p = (const uint8_t *)*s; int c = *p++; if (c >= 0xE0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; } else if (c >= 0xC0) c = (c & 31) << 6 | (*p++ & 63); *s = (const char *)p; return c; }
static float line(int font, float x, float y, float em, uint32_t col, const char *s, const char *end, bool paint)       /* one line in units, y = where the letters stand; its width */
{
    const stbtt_fontinfo *f = &s_font[font]; const float k = stbtt_ScaleForMappingEmToPixels(f, em * s_u); float at = x * s_u; const float from = at; static uint8_t b[400 * 400];
    for (int last = 0; s < end;) {
        const int g = stbtt_FindGlyphIndex(f, letter(&s)); int adv, lsb, x0, y0, x1, y1; if (last) at += stbtt_GetGlyphKernAdvance(f, last, g) * k;
        const int ix = (int)floorf(at), iy = (int)floorf(s_top + y * s_u + .5f); const float sub = at - ix;
        stbtt_GetGlyphHMetrics(f, g, &adv, &lsb); stbtt_GetGlyphBitmapBoxSubpixel(f, g, k, k, sub, 0, &x0, &y0, &x1, &y1);
        if (paint && x1 > x0 && y1 > y0 && x1 - x0 <= 400 && y1 - y0 <= 400) {
            stbtt_MakeGlyphBitmapSubpixel(f, b, x1 - x0, y1 - y0, 400, k, k, sub, 0, g);
            for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const int px = ix + i, py = iy + j, v = b[(j - y0) * 400 + i - x0]; if (v && px >= 0 && px < s_w && py >= 0 && py < s_h) { uint32_t *z = &s_px[(size_t)py * s_w + px]; *z = mix(*z, col, v); } }
        }
        at += adv * k; last = g;
    }
    return (at - from) / s_u;
}
static int block(float x, float y, float em, float step, float wide, uint32_t col, const char *s)       /* text broken into lines; their number */
{
    int n = 0;
    while (*s) {
        const char *best = NULL, *e = s;
        for (;;) { while (*e && *e != ' ') e++; if (best && line(0, 0, 0, em, 0, s, e, false) > wide) break; best = e; if (!*e) break; e++; }
        line(0, x, y + n++ * step, em, col, s, best, true); s = *best ? best + 1 : best;
    }
    return n;
}
static void fill(float x, float y, float w, float h, uint32_t col, int k)
{
    for (int j = (int)(s_top + y * s_u); j < (int)(s_top + (y + h) * s_u); j++) for (int i = (int)(x * s_u); i < (int)((x + w) * s_u); i++) if (i >= 0 && i < s_w && j >= 0 && j < s_h) { uint32_t *z = &s_px[(size_t)j * s_w + i]; *z = mix(*z, col, k); }
}
static void stripe(float x, float y, float w, float phase)                 /* gold and black, as on the doors of the old bases */
{
    const float t = 8 * s_u; const int y0 = (int)(s_top + y * s_u), n = (int)fmaxf(5 * s_u, 3);
    for (int j = 0; j < n; j++) for (int i = (int)(x * s_u); i < (int)((x + w) * s_u); i++) if (i < s_w && y0 + j >= 0 && y0 + j < s_h) {
        const float v = (i + j) / t + 1000 - phase, a = v - 2 * floorf(v / 2); s_px[(size_t)(y0 + j) * s_w + i] = mix(INK(28, 20, 10), GOLD, (int)(255 * fmaxf(0, fminf(1, fminf(a, 1 - a) * t + .5f)))); }
}
static void put(int font, float x, float y, float em, uint32_t col, const char *s) { line(font, x, y, em, col, s, s + strlen(s), true); }
static void paint(const Page *g, int hot, float phase)
{
    const float wide = 366, left = 64 + s_left, edge = 48 + s_left, bar = s_big ? 72 : 52, step = s_big ? 54 : 36; float y = 312;
    memcpy(s_px, s_back, (size_t)s_w * s_h * 4); memset(s_box, 0, sizeof s_box); s_lines = 0;
    if (*g->head) { put(1, left, y, 24, GOLD, g->head); y += 33; s_lines++; }
    const int n = block(left, y, 20, 27, wide, WHITE, g->text); s_lines += n; y = fmaxf(y + (n - 1) * 27, 393) + 35;
    if (g->busy) { stripe(edge, y, 312, phase); return; }
    s_box[E_MAIN] = (Box){ edge, y, 312, bar + 5 }; fill(edge, y, 312, bar, hot == E_MAIN ? INK(112, 28, 18) : INK(74, 20, 14), 255); put(1, left, y + bar / 2 + 9, 28, WHITE, g->button); if (hot == E_MAIN) stripe(edge, y + bar, 312, 0);
    y += bar + (s_big ? 32 : 36); if (g->hint) put(0, left, y, 17, GREY, g->hint);
    if (!g->only) for (int i = E_LANG; i < ENTRIES; i++) {
        const char *s = i == E_LANG ? (g_lang ? "English" : "Deutsch") : tr("Beenden"); y += i == E_LANG ? (s_big ? 48 : 50) : step;
        s_box[i] = (Box){ edge, y - step * .5f - 7, 312, step }; put(0, left, y, 22, hot == i ? GOLD : WHITE, s); if (hot == i) stripe(left, y + 7, line(0, 0, 0, 22, 0, s, s + strlen(s), false), 0);
    }
    const char *f = tr("Inoffizieller Fan-Port"); const float w = line(0, 0, 0, 15, 0, f, f + strlen(f), false); put(0, s_w / s_u - 28 - w, (s_h - s_top) / s_u - 24, 15, GREY, f);
}

/* ---------------------------------------------------------------- the window */
#define GLF(X) X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) X(PFNGLCOMPILESHADERPROC, CompileShader) X(PFNGLCREATEPROGRAMPROC, CreateProgram) X(PFNGLATTACHSHADERPROC, AttachShader) \
 X(PFNGLLINKPROGRAMPROC, LinkProgram) X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) X(PFNGLACTIVETEXTUREPROC, ActiveTexture)
#define X(t, n) static t p##n;
GLF(X)
#undef X
extern bool g_es;
static GLuint s_prog, s_vao, s_tex;
static bool gl(void)
{
    if (!s_tex) glGenTextures(1, &s_tex);
    if (s_prog) return true;
#define X(t, n) if (!(p##n = (t)SDL_GL_GetProcAddress("gl" #n))) return false;
    GLF(X)
#undef X
    static const char *const V = "out vec2 t; void main(){ vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1); t = vec2(p.x, 1.0 - p.y); gl_Position = vec4(p * 2.0 - 1.0, 0, 1); }";
    static const char *const F = "precision highp float; in vec2 t; out vec4 c; uniform highp sampler2D s; void main(){ c = vec4(texture(s, t).rgb, 1); }";
    const char *v[2] = { g_es ? "#version 300 es\n" : "#version 330 core\n", V }, *f[2] = { v[0], F }; const GLuint a = pCreateShader(GL_VERTEX_SHADER), b = pCreateShader(GL_FRAGMENT_SHADER);
    pShaderSource(a, 2, v, NULL); pCompileShader(a); pShaderSource(b, 2, f, NULL); pCompileShader(b);
    s_prog = pCreateProgram(); pAttachShader(s_prog, a); pAttachShader(s_prog, b); pLinkProgram(s_prog); pGenVertexArrays(1, &s_vao); return true;
}
static SDL_Event s_later[32]; static int s_nlater; static SDL_GameController *s_ctl[8]; static int s_ndrop;        /* s_later: controllers that came; the game wants to know them too */
static int s_off; static int s_hot, s_down = -1; static unsigned s_held; static Uint64 s_since; static char s_key[700];
#ifndef __ANDROID__
static char *s_drop[64];
#endif
static bool phone(void)                                                    /* under Android: larger, and the app looks for the files itself */
{
#ifdef __ANDROID__
    return true;
#else
    static int is = -1; if (is < 0) is = getenv("HG_HANDY") != NULL;       /* test */
    return is;
#endif
}
static float seconds(void) { return (float)((double)(SDL_GetPerformanceCounter() - s_since) / SDL_GetPerformanceFrequency()); }
static int under(float x, float y) { x /= s_u; y = (y - s_top) / s_u; for (int i = 0; i < ENTRIES; i++) { const Box *b = &s_box[i]; if (b->w > 0 && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) return i; } return -1; }
static void go(int d) { for (int i = 0; i < ENTRIES; i++) { s_hot = (s_hot + d + ENTRIES) % ENTRIES; if (s_box[s_hot].w > 0) return; } }
static int step(SDL_Window *win, const Page *g)                           /* shows the page, takes what the player does; what was chosen, -1 = nothing */
{
    int w, h, ww, wh, got = -1; char key[700]; SDL_GL_GetDrawableSize(win, &w, &h); SDL_GetWindowSize(win, &ww, &wh);
    if (!s_since) s_since = SDL_GetPerformanceCounter();
    const float t = seconds(), phase = g->busy ? floorf(t * 30) / 12 : 0; const float kx = ww > 0 ? (float)w / ww : 1, ky = wh > 0 ? (float)h / wh : 1;
    const bool big = phone();
    if (w > 0 && h > 0 && gl()) {
        snprintf(key, sizeof key, "%d %d %d %.2f %s|%.300s|%s|%s", w, h, s_hot, phase, g->head, g->text, g->button ? g->button : "", g->hint ? g->hint : "");
        pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, s_tex);
        if (strcmp(key, s_key) && size(w, h, big)) {
            paint(g, s_hot, phase); snprintf(s_key, sizeof s_key, "%s", key); glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_px);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);        /* dot for dot */
        }
        glViewport(0, 0, w, h); pUseProgram(s_prog); pBindVertexArray(s_vao); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); pBindVertexArray(0); pUseProgram(0); glBindTexture(GL_TEXTURE_2D, 0);
        if (getenv("HG_STARTBILD") && s_px) {
            uint8_t *o = malloc((size_t)w * h * 4); int bad = 0; s_off = -1;
            if (o) { glFinish(); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, o); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) bad += abs(o[((size_t)(h - 1 - y) * w + x) * 4 + c] - (int)(s_px[(size_t)y * w + x] >> 8 * c & 255)) > 1; s_off = bad; free(o); }
        }
        SDL_GL_SwapWindow(win);
    }
    usleep(6000);
    for (SDL_Event e; SDL_PollEvent(&e);) {
        if (e.type == SDL_QUIT) got = E_QUIT;
        else if (e.type == SDL_KEYDOWN) switch (e.key.keysym.sym) {
            case SDLK_UP: case SDLK_w: go(-1); break;
            case SDLK_DOWN: case SDLK_s: case SDLK_TAB: go(1); break;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: if (!e.key.repeat && t > .4f) got = s_hot; break;        /* not the key that started the program */
            case SDLK_F4: got = E_LANG; break;
            case SDLK_ESCAPE: if (!e.key.repeat) got = E_QUIT; break;
        }
        else if (e.type == SDL_MOUSEMOTION) { const int i = under(e.motion.x * kx, e.motion.y * ky); if (i >= 0) s_hot = i; }
        else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) { s_down = under(e.button.x * kx, e.button.y * ky); if (s_down >= 0) s_hot = s_down; if (big && s_down >= 0) got = s_down; }
        else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) { if (s_down >= 0 && under(e.button.x * kx, e.button.y * ky) == s_down) got = s_down; s_down = -1; }
#ifndef __ANDROID__
        else if (e.type == SDL_DROPFILE) { if (e.drop.file && s_ndrop < 64) s_drop[s_ndrop++] = strdup(e.drop.file); SDL_free(e.drop.file); }
#endif
        else if (e.type == SDL_CONTROLLERDEVICEADDED
#ifdef _WIN32
            || e.type == SDL_JOYDEVICEADDED
#endif
            ) {
            if (g_firsttest && !(e.type == SDL_CONTROLLERDEVICEADDED && SDL_JoystickIsVirtual(e.cdevice.which))) continue;        /* never the real ones */
            bool known = false; for (int i = 0; i < s_nlater; i++) known |= s_later[i].type == e.type && s_later[i].cdevice.which == e.cdevice.which;       /* gone and back again: once is enough */
            if (!known && s_nlater < 32) s_later[s_nlater++] = e;
            if (e.type == SDL_CONTROLLERDEVICEADDED) for (int i = 0; i < 8; i++) if (!s_ctl[i]) { s_ctl[i] = SDL_GameControllerOpen(e.cdevice.which); break; }
        }
    }
    unsigned held = 0;
    for (int i = 0; i < 8; i++) if (s_ctl[i]) {
        static const uint8_t B[] = { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN };
        for (int b = 0; b < 4; b++) held |= (unsigned)(SDL_GameControllerGetButton(s_ctl[i], B[b]) != 0) << b;
        const int a = SDL_GameControllerGetAxis(s_ctl[i], SDL_CONTROLLER_AXIS_LEFTY); held |= (a < -20000) << 2 | (a > 20000) << 3;
    }
    const unsigned fresh = t > .4f ? held & ~s_held : 0; s_held = held;
    if (fresh & 3) got = s_hot;
    if (fresh & 4) go(-1);
    if (fresh & 8) go(1);
    if (s_ndrop && got < 0) got = E_DROP;
    return got;
}
static void leave(void)                                                    /* gives everything back; the game learns of the controllers */
{
    for (int i = 0; i < 8; i++) if (s_ctl[i]) { SDL_GameControllerClose(s_ctl[i]); s_ctl[i] = NULL; }
    for (int i = 0; i < s_nlater; i++) SDL_PushEvent(&s_later[i]);
    free(s_px); free(s_back); s_px = s_back = NULL; s_nlater = 0; s_key[0] = 0; s_since = 0; s_hot = 0; s_down = -1; s_w = s_h = 0;
    if (s_tex) glDeleteTextures(1, &s_tex);
    s_tex = 0;
}

/* ---------------------------------------------------------------- what the page says */
bool g_langset;                                                              /* the player has chosen a language here: the game keeps it */
enum { S_ASK, S_BUSY, S_DONE, S_MISSING, S_BAD, S_ALIEN, S_PACKED, S_NOROOM, S_NOTHING, S_NODIALOG, S_ALLOW, S_LOOK, S_NONE, S_SAY, S_BROKEN, S_TORN, STATES };
static int s_state; static const char *s_said[2];
static int number(uint8_t bits, char *o, size_t size)                      /* "1, 3 und 5" */
{
    int n = 0, k = 0; size_t at = 0; for (int i = 0; i < 5; i++) n += bits >> i & 1;
    *o = 0; for (int i = 0; i < 5; i++) if (bits >> i & 1) { at += (size_t)snprintf(o + at, size - at, "%s%d", !k ? "" : k == n - 1 ? tr(" und ") : ", ", i + 1); k++; }
    return n;
}
static Page page(void)
{
    Page g = { 0 }; char l[40]; const char *h = ""; g.button = tr("Dateien auswählen"); g.hint = tr("Oder zieh sie einfach in dieses Fenster."); g.text = "";
    switch (s_state) {
    case S_ASK: g.text = tr("Zum Spielen brauchst du das Originalspiel für den Amiga: entweder die fünf Disketten als ADF-Dateien (auch gezippt) oder den Ordner, in dem es installiert ist."); break;
    case S_BUSY: g.busy = true; h = tr("Einen Moment …"); g.text = tr("Die Dateien werden geprüft und kopiert."); break;
    case S_DONE: h = tr("Alles da!"); g.text = tr("Das Spiel hat alles kopiert, was es braucht. An deinen Dateien wurde nichts geändert."); g.button = tr("Spielen"); g.hint = NULL; break;
    case S_MISSING: snprintf(g.head, sizeof g.head, number(~import_why.good & 31, l, sizeof l) == 1 ? tr("Diskette %s fehlt noch.") : tr("Disketten %s fehlen noch."), l); g.text = tr("Die anderen sind in Ordnung. Wähle einfach noch aus, was fehlt."); break;
    case S_BAD: snprintf(g.head, sizeof g.head, number(import_why.bad, l, sizeof l) == 1 ? tr("Diskette %s ist beschädigt.") : tr("Disketten %s sind beschädigt."), l); g.text = tr("Ein Teil der Daten ist nicht lesbar. Versuch es mit einer anderen Kopie."); break;
    case S_ALIEN: h = tr("Das ist nicht Hired Guns."); g.text = tr("Du brauchst die fünf Disketten des Originalspiels von 1993, vollständig und unverändert."); break;
    case S_PACKED: h = tr("Dieses Format geht leider nicht."); g.text = tr("Möglich sind ADF-Dateien, ZIP-Archive und der installierte Ordner. Andere Archive musst du vorher entpacken."); break;
    case S_NOROOM: h = tr("Das Kopieren hat nicht geklappt."); g.text = tr("Entweder ist die Festplatte voll, oder das Spiel darf hier nichts speichern. Verschieb seinen Ordner dann zum Beispiel auf den Desktop."); break;
    case S_NOTHING: h = tr("Kein vollständiges Spiel gefunden."); g.text = tr("Du brauchst alle fünf Disketten als ADF-Dateien (auch gezippt) oder den kompletten Ordner des installierten Spiels."); break;
    case S_NODIALOG: h = tr("Die Dateiauswahl öffnet sich nicht."); g.text = tr("Zieh die Dateien stattdessen in dieses Fenster, oder kopiere sie in den Ordner des Spiels und starte es neu."); break;
    case S_ALLOW: g.text = tr("Kopiere das Originalspiel für den Amiga in den Ordner „Download“: entweder die fünf Disketten als ADF-Dateien (auch gezippt) oder den Ordner, in dem es installiert ist."); g.button = tr("Zugriff erlauben"); g.hint = tr("Komm danach hierher zurück."); break;
    case S_LOOK: g.text = tr("Kopiere das Originalspiel für den Amiga in den Ordner „Download“: entweder die fünf Disketten als ADF-Dateien (auch gezippt) oder den Ordner, in dem es installiert ist."); g.button = tr("Suchen"); g.hint = NULL; break;
    case S_NONE: h = tr("Nichts gefunden."); g.text = tr("Kopiere die fünf Disketten (ADF, auch gezippt) oder den installierten Ordner nach „Download“ und tippe dann auf „Suchen“."); g.button = tr("Suchen"); g.hint = NULL; break;
    case S_BROKEN: h = tr("Mit diesen Dateien startet das Spiel nicht."); g.text = tr("Mindestens eine Datei ist beschädigt oder gehört zu einer anderen Version. Versuch es mit einer anderen Kopie."); break;
    case S_TORN: h = tr("Die ZIP-Datei ist beschädigt."); g.text = tr("Sie lässt sich nicht vollständig entpacken. Versuch es mit einer anderen Kopie."); break;
    case S_SAY: h = tr(s_said[0]); g.text = tr(s_said[1]); g.button = tr("Schließen"); g.hint = NULL; g.only = true; break;
    }
    if (phone() && (s_state == S_MISSING || s_state == S_BAD || s_state == S_NOROOM || s_state == S_BROKEN)) {
        g.button = tr("Suchen"); g.hint = NULL;
        g.text = s_state == S_MISSING ? tr("Kopiere sie zu den anderen nach „Download“ und tippe dann auf „Suchen“.") : s_state == S_BAD ? tr("Ein Teil der Daten ist nicht lesbar. Kopiere eine andere Fassung davon nach „Download“ und tippe dann auf „Suchen“.") : s_state == S_BROKEN ? tr("Mindestens eine Datei ist beschädigt oder gehört zu einer anderen Version. Kopiere andere nach „Download“ und tippe dann auf „Suchen“.") : tr("Wahrscheinlich ist der Speicher voll. Mach etwas Platz und tippe dann auf „Suchen“.");
    }
    if (!*g.head) snprintf(g.head, sizeof g.head, "%s", h);
    return g;
}
static int reason(void)
{
    if (import_why.unwritable) return S_NOROOM;
    if (import_why.broken) return S_BROKEN;
    if (import_why.bad) return S_BAD;
    if (import_why.torn) return S_TORN;
    if (import_why.good && import_why.good != 31) return S_MISSING;
    return import_why.packed ? S_PACKED : import_why.alien ? S_ALIEN : S_NOTHING;
}

/* ---------------------------------------------------------------- copying, while the page goes on */
static struct { bool (*run)(void); volatile int done; bool ok; } s_job;
#ifdef _WIN32
static DWORD WINAPI worker(void *u) { (void)u; s_job.ok = s_job.run(); __sync_synchronize(); s_job.done = 1; return 0; }
#else
static void *worker(void *u) { (void)u; s_job.ok = s_job.run(); __sync_synchronize(); s_job.done = 1; return NULL; }
#endif
static bool work(SDL_Window *win, bool (*run)(void), bool *quit)           /* what run() says; quit: the player closed the window meanwhile */
{
    s_state = S_BUSY; Page g = page(); s_job.run = run; s_job.done = 0; s_job.ok = false; if (step(win, &g) == E_QUIT) *quit = true;
#ifdef _WIN32
    HANDLE h = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (h) CloseHandle(h); else worker(NULL);
#else
    pthread_t t; if (pthread_create(&t, NULL, worker, NULL) == 0) pthread_detach(t); else worker(NULL);
#endif
    const float from = seconds();
    while (!s_job.done || seconds() - from < .5f) if (step(win, &g) == E_QUIT) *quit = true;        /* long enough to be read */
    __sync_synchronize(); s_hot = E_MAIN; return s_job.ok;
}
void start_say(SDL_Window *win, const char *head, const char *text)        /* a message, until the player has read it */
{
    s_state = S_SAY; s_said[0] = head; s_said[1] = text;
    for (;;) { const Page g = page(); const int c = step(win, &g); if (c == E_MAIN || c == E_QUIT) break; }
    leave();
}

static void shot(void)                                                     /* self test: every page as a picture, and whether the graphics chip shows just that */
{
    static int n, last = -1; char p[400]; const char *e = getenv("HG_STARTBILD"); if (s_state * 2 + g_lang == last || !s_px) return;
    last = s_state * 2 + g_lang; const Page g = page(); printf("Startseite %d: %s | %s (%dx%d, Punkte falsch: %d)\n", s_state, g.head, g.text, s_w, s_h, s_off); fflush(stdout);
    if (e) { snprintf(p, sizeof p, "%s%02d_%d.png", e, n++, s_state); png_write(p, s_w, s_h, (const uint8_t *)s_px, false); }
}

#ifndef __ANDROID__
int pick_files(const char *ask, char *buf, size_t size, const char **file, int max);        /* pick.c: the file dialog of the system; 0 = given up, -1 = there is none */
static void drop(int n) { for (int i = 0; i < n; i++) free(s_drop[i]); s_ndrop -= n; memmove(s_drop, s_drop + n, (size_t)s_ndrop * sizeof *s_drop); }        /* the first n are done with */
static char s_to[1100], s_fresh[1100], s_kept[64][1100]; static const char *s_file[128]; static int s_nfile, s_nkept;
static bool take(void)                                                     /* the choice alone; if that is not everything, together with the disks chosen before */
{
    const int n = s_nfile; bool ok = import_files(s_file, n, s_fresh); const ImportWhy why = import_why;
    if (!ok && s_nkept && why.good && !why.unwritable) { for (int i = 0; i < s_nkept && s_nfile < 128; i++) s_file[s_nfile++] = s_kept[i]; ok = import_files(s_file, s_nfile, s_fresh); }
    if (ok && !data_init(s_fresh)) { ok = false; import_why.broken = true; printf("%s\n", g_err); }
    if (ok && import_settle(s_fresh, s_to)) return true;
    const ImportWhy last = import_why; import_clear(s_fresh); import_why = last;
    if (why.good && !last.broken) for (int i = 0; i < n && s_nkept < 64; i++) if (strlen(s_file[i]) < sizeof s_kept[0]) strcpy(s_kept[s_nkept++], s_file[i]);
    return false;
}
static int bright(uint32_t p) { const float k[3] = { .2126f, .7152f, .0722f }; float o = 0; for (int c = 0; c < 3; c++) { const float v = (p >> 8 * c & 255) / 255.f; o += k[c] * (v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f)); } return (int)(o * 10000); }
static bool all(int w, int h)                                              /* self test "alle": every page in both languages: does it fit, can it be read? */
{
    int bad = 0, top = 0; const char *e = getenv("HG_STARTBILD"); const char *lost = "Datei defekt: Maps/01.map";
    if (!size(w, h, phone())) return false;
    for (int y = (int)(s_top + 290 * s_u); y < (int)(s_top + 420 * s_u); y++) for (int x = (int)((60 + s_left) * s_u); x < (int)((435 + s_left) * s_u) && x < s_w; x++) { const int l = bright(s_back[(size_t)y * s_w + x]); if (l > top) top = l; }
    const float k = (bright(WHITE) + 500.f) / (top + 500.f); printf("Lesbarkeit an der hellsten Stelle hinter dem Text: %.1f\n", k); bad += k < 4.5f;          /* at least 4.5 to 1 */
    for (int l = 0; l < 2; l++) for (s_state = 0; s_state < STATES; s_state++) {
        g_lang = l; import_why = (ImportWhy){ .good = 0x15, .bad = 0x0A }; s_said[0] = "Das Spiel lässt sich nicht starten."; s_said[1] = lost; const Page g = page(); paint(&g, 0, 0); float low = 0; for (int i = 0; i < ENTRIES; i++) if (s_box[i].w > 0) low = fmaxf(low, s_box[i].y + s_box[i].h);
        const float wide = line(1, 0, 0, 24, 0, g.head, g.head + strlen(g.head), false), button = g.button ? line(1, 0, 0, 28, 0, g.button, g.button + strlen(g.button), false) : 0, hint = g.hint ? line(0, 0, 0, 17, 0, g.hint, g.hint + strlen(g.hint), false) : 0;
        if (low > 712 || wide > 400 || button > 290 || hint > 366 || s_lines > 5) { printf("Seite %d Sprache %d passt nicht: unten %.0f, breit %.0f %.0f %.0f, %d Zeilen\n", s_state, l, low, wide, button, hint, s_lines); bad++; }
        if (e) { char p[400]; snprintf(p, sizeof p, "%s%d_%02d.png", e, l, s_state); png_write(p, s_w, s_h, (const uint8_t *)s_px, false); }
    }
    printf("%dx%d: %d Seiten, %d Fehler\n", w, h, 2 * STATES, bad); return !bad;
}
bool start_run(SDL_Window *win, const char *base, bool broken)             /* until the files are in the folder "daten": true, or false = the player gave up; broken: some are there, but the game cannot read them */
{
    if (g_firsttest && !strcmp(g_firsttest, "alle")) { int w, h; SDL_GL_GetDrawableSize(win, &w, &h); return all(w, h); }
    static char buf[32768]; bool done = false, quit = false; const char *test = g_firsttest;
    snprintf(s_to, sizeof s_to, "%sdaten", base); snprintf(s_fresh, sizeof s_fresh, "%sdaten.neu", base); s_state = broken ? S_BROKEN : S_ASK;
    while (!quit) {
        const Page g = page(); int c = step(win, &g); shot();
        if (g_firsttest && c < 0) {
            if (!done && *test == '@') {                                    /* "@120,560;" = a click there, in units of the page */
                float x = 0, y = 0; int w, h, ww, wh; SDL_GL_GetDrawableSize(win, &w, &h); SDL_GetWindowSize(win, &ww, &wh); sscanf(test + 1, "%f,%f", &x, &y); test += strcspn(test, ";"); test += *test == ';';
                SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)(x * s_u * ww / w); e.button.y = (int)((s_top + y * s_u) * wh / h); SDL_PushEvent(&e); if (!phone()) { e.type = SDL_MOUSEBUTTONUP; SDL_PushEvent(&e); }
                continue;
            }
            if (done) c = getenv("HG_ENDE") ? E_QUIT : E_MAIN; else if (!*test) break;
            else for (char end = '|'; end == '|'; c = E_DROP) { const size_t k = strcspn(test, "|;"); char *f = malloc(k + 1); if (f && s_ndrop < 64) { memcpy(f, test, k); f[k] = 0; s_drop[s_ndrop++] = f; } end = test[k]; test += k + (end != 0); }
        }
        if (c == E_QUIT) { quit = true; break; }
        if (c == E_LANG) { g_lang ^= 1; g_langset = true; }
        if (c == E_MAIN && done) break;
        if (done) drop(s_ndrop);                                          /* everything is there: what is dropped now changes nothing */
        if (done || (c != E_MAIN && c != E_DROP)) continue;
        int n = 0, used = 0;
        if (c == E_DROP) { for (; n < s_ndrop; n++) s_file[n] = s_drop[n]; used = n; } else n = pick_files(tr("Disketten oder ZIP auswählen (oder eine beliebige Datei aus dem installierten Ordner)"), buf, sizeof buf, s_file, 64);
        if (n < 0) s_state = S_NODIALOG;
        if (n > 0) { s_nfile = n; done = work(win, take, &quit); s_state = done ? S_DONE : reason(); if (g_firsttest) { printf("Versuch: Seite %d\n", s_state); fflush(stdout); } }
        drop(used);                                                       /* what came while copying is next */
    }
    drop(s_ndrop); leave(); return done && !quit;
}
#else
bool start_android(SDL_Window *win, bool (*may)(void), void (*ask)(void), bool (*find)(void), bool broken)       /* the same under Android, where the app looks for the files itself as soon as it may */
{
    bool done = false, quit = false, had = broken && may(); if (broken) s_state = S_BROKEN;
    while (!quit) {
        const bool m = may(); int c = -1;
        if (!done && m && !had) c = E_MAIN; else { if (!done && !m && s_state != S_BROKEN) s_state = S_ALLOW; else if (!done && s_state == S_ALLOW) s_state = S_LOOK; const Page g = page(); c = step(win, &g); shot(); if (getenv("HG_STARTBILD") && seconds() > 4) break; }
        had = m;
        if (c == E_QUIT) { quit = true; break; }
        if (c == E_LANG) { g_lang ^= 1; g_langset = true; }
        if (c != E_MAIN) continue;
        if (done) break;
        if (!m) { ask(); continue; }
        memset(&import_why, 0, sizeof import_why); done = work(win, find, &quit);
        s_state = done ? S_DONE : import_why.unwritable ? S_NOROOM : import_why.broken ? S_BROKEN : import_why.bad ? S_BAD : import_why.good && import_why.good != 31 ? S_MISSING : S_NONE;
    }
    leave(); return done && !quit;
}
#endif
