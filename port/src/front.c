/* Title, menus, world map, briefings and saved games. All pictures and letters come from the original files:
 * Front.dat letters of 64x66 and the blue bars, SmallMesg.dat letters of 32x44, Mesg.dat the same wider (48x44) for the team page, ChSelect.dat twelve portraits side by side (1296x226) and small ones,
 * World.dat the map (480x384 in HAM) and the text panel with its small letters, Static*.pic a view of the place (320x200 in HAM), Death.dat, Outro.dat. */
#include "front.h"
#include "world.h"
#include "net.h"
#include "gen.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

Game g_game;
typedef struct { int w, h; uint32_t *p; } Img;                  /* ABGR, 0 = clear */
typedef struct { const uint8_t *b; size_t n; int w, h, planes; uint32_t off; int tall, wide; } Font;        /* tall, wide: every row, every column so many times; the small letters were made for a screen whose dots are twice as high as wide */
enum { CWMAX = 1300, CHMAX = 1000 };
static uint32_t s_c[CWMAX * CHMAX];                             /* the canvas */
static int s_w, s_h;
static Img s_strip, s_small[13], s_bars, s_map, s_panel, s_pic, s_end[2], s_dead;
static Font s_big, s_mid, s_wide, s_low, s_tiny[2], s_twice[2];            /* s_twice: the letters of the views, twice as large */
#define TINY (&s_tiny[g_lang])
#define TWICE (&s_twice[g_lang])
int win_glyph(int c);                                           /* place of a character in the small letters of the game */
static Blob s_loc, s_fore, s_last[2];                            /* s_last: the closing texts, English and German */
#define s_outro s_last[g_lang && s_last[1].p ? 1 : 0]
static char s_dir[600];
static int r16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t rgb(int v) { return 0xFF000000u | (uint32_t)((v & 15) * 17) << 16 | (uint32_t)((v >> 4 & 15) * 17) << 8 | (uint32_t)((v >> 8 & 15) * 17); }
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static const uint16_t CHROME[16] = { 0, 0xfff, 0xccd, 0xaac, 0x88a, 0x669, 0x447, 0x224, 0, 0xcdf, 0x79b, 0x236, 0x134, 0x023, 0x012, 0x011 };
static const uint16_t FACE[16] = { 0x000, 0x101, 0x212, 0x323, 0x434, 0x545, 0x656, 0x767, 0x877, 0x988, 0xa99, 0xbaa, 0xcbb, 0xdcc, 0xedd, 0xfee };
static const uint16_t LAND[16] = { 0x000, 0x332, 0x260, 0x553, 0x254, 0x572, 0x566, 0x5a2, 0x877, 0x7a6, 0x9b7, 0x8aa, 0xba7, 0xbba, 0xdca, 0xded };
#define ALL(c) { 0, c, c, c, c, c, c, c, c, c, c, c, c, c, c, c }
static const uint16_t BLACK[16] = ALL(0x000), WHITE[16] = ALL(0xfff), GOLD[16] = ALL(0xfc6), BLUE[16] = ALL(0x79b), SOFT[16] = ALL(0xaac);

/* ---------------------------------------------------------------- pictures */
static Img planar(const uint8_t *b, size_t n, size_t off, int bw, int h, int planes, size_t plane, const uint16_t *pal, bool ham, bool clear)
{
    Img g = { bw * 8, h, calloc((size_t)bw * 8 * h, 4) };
    if (!g.p) return g;
    for (int y = 0; y < h; y++) {
        int last = 0;
        for (int x = 0; x < bw * 8; x++) {
            int v = 0;
            for (int k = 0; k < planes; k++) { size_t q = off + k * plane + (size_t)y * bw + (x >> 3); if (q < n && b[q] >> (7 - (x & 7)) & 1) v |= 1 << k; }
            if (ham) {
                int c = v & 15;
                last = v >> 4 == 0 ? pal[c] : v >> 4 == 1 ? (last & 0xff0) | c : v >> 4 == 2 ? (last & 0x0ff) | c << 8 : (last & 0xf0f) | c << 4;
                g.p[y * g.w + x] = rgb(last);
            } else g.p[y * g.w + x] = clear && !v ? 0 : rgb(pal[v]);
        }
    }
    return g;
}
static Font font(const Blob *b, size_t at) { Font f = { b->p + at, b->n - at, r16(b->p + at + 4), r16(b->p + at + 6), r16(b->p + at + 10), r32(b->p + at), 1, 1 }; return f; }
static void palette(const uint8_t *p, int n, uint16_t *o) { for (int i = 0; i < n; i++) o[i] = (uint16_t)r16(p + i * 2); }

static void english(const Blob *o)                              /* the English closing texts stand at the end of the pictures, one after the other, without the table the other languages have */
{
    size_t a = 193834 + 64; int n = 0;
    while (a + 8 < o->n && !(o->p[a] == 248 && o->p[a + 2] == 251)) a++;
    if (a + 8 >= o->n || !(s_last[0].p = calloc(1, 48 + o->n - a + 1))) return;
    uint8_t *t = (uint8_t *)s_last[0].p; s_last[0].n = 48 + o->n - a; memcpy(t + 48, o->p + a, o->n - a);
    for (size_t i = 48; i < s_last[0].n && n < 12; n++) {       /* 251 and 255 are followed by two words, which may hold zeros; 246 to 248 by one byte */
        for (int k = 0; k < 4; k++) t[n * 4 + k] = (uint8_t)(i >> (24 - 8 * k));
        while (i < s_last[0].n && t[i]) i += t[i] == 251 || t[i] == 255 ? 5 : t[i] >= 246 && t[i] <= 248 ? 2 : 1;
        i++;
    }
    if (n < 12) { free(t); s_last[0].p = NULL; }
}
bool front_init(const char *dir)
{
    Blob f, m, g, c, w, d, o;
    uint16_t pal[32];
    snprintf(s_dir, sizeof s_dir, "%sspielstaende", dir);
    if (!data_file("Front/Front.dat", &f) || !data_file("Front/SmallMesg.dat", &m) || !data_file("ChSelect/ChSelect.dat", &c) || !data_file("World/World.dat", &w) || !data_file("World/Locations.dat", &s_loc)
        || !data_file("Front/Death.dat", &d) || !data_file("Front/Outro.dat", &o)) return false;
    if (!data_file("World/WorldForeign.dat", &s_fore) || s_fore.n < 74636) s_fore.p = NULL;
    if (!data_file("Front/Outro.ger", &s_last[1])) s_last[1].p = NULL;
    english(&o);
    if (!data_file("Front/Mesg.dat", &g)) g = m;
    s_big = font(&f, 2240); s_mid = font(&m, 0); s_wide = font(&g, 0); s_low = font(&w, 137244); s_low.tall = 2; s_tiny[0] = font(&g_font[0], 0); s_tiny[1] = font(&g_font[1], 0); for (int i = 0; i < 2; i++) { s_twice[i] = s_tiny[i]; s_twice[i].tall = s_twice[i].wide = 2; }
    s_bars = planar(f.p, f.n, 198840, 80, 42, 4, 3360, CHROME, false, false);
    s_strip = planar(c.p, c.n, 58864, 162, 226, 4, 36612, FACE, false, true);
    static const uint16_t SM[8] = { 0, 0xfff, 0xccd, 0xaac, 0x88a, 0x669, 0x447, 0x224 };
    for (int k = 0; k < 13; k++) s_small[k] = planar(c.p, c.n, 205312 + k * 1920, 8, 80, 3, 640, SM, false, false);
    s_map = planar(w.p, w.n, 146920, 60, 384, 6, 23040, LAND, true, false);
    s_panel = planar(w.p, w.n, 285192, 80, 51, 4, 4080, CHROME, false, false);
    palette(d.p + 171282, 32, pal); s_dead = planar(d.p, d.n, 128882, 40, 212, 5, 8480, pal, false, false);
    palette(o.p + 151402, 16, pal); s_end[0] = planar(o.p, o.n, 100522, 40, 212, 6, 8480, pal, true, false);
    palette(o.p + 193834, 32, pal); s_end[1] = planar(o.p, o.n, 151434, 40, 212, 5, 8480, pal, false, false);
    free(c.p); free(d.p); free(o.p);
    return s_map.p && s_strip.p;
}
static void fill(int x, int y, int w, int h, uint32_t c, int a)  /* a of 255 */
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < s_h; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < s_w; i++) {
        uint32_t *p = &s_c[j * s_w + i], q = *p, r = 0;
        if (a >= 255) { *p = c | 0xFF000000u; continue; }
        for (int k = 0; k < 24; k += 8) r |= (((q >> k & 255) * (255 - a) + (c >> k & 255) * a) / 255) << k;
        int old = q >> 24;
        *p = r | (uint32_t)(old + (255 - old) * a / 255) << 24;
    }
}
static uint32_t shade(uint32_t q, int dim) { uint32_t r = 0; if (dim >= 256) return q; for (int k = 0; k < 24; k += 8) r |= ((q >> k & 255) * dim >> 8) << k; return r | 0xFF000000u; }
static void blit(const Img *g, int x, int y, int dim)            /* dim of 256 */
{
    for (int j = 0; j < g->h; j++) {
        int Y = y + j;
        if (Y < 0 || Y >= s_h) continue;
        for (int i = x < 0 ? -x : 0; i < g->w && x + i < s_w; i++) { uint32_t q = g->p[j * g->w + i]; if (q >> 24) s_c[Y * s_w + x + i] = shade(q, dim); }
    }
}
static void box(int x, int y, int w, int h, uint32_t c) { fill(x, y, w, 1, c, 255); fill(x, y + h - 1, w, 1, c, 255); fill(x, y, 1, h, c, 255); fill(x + w - 1, y, 1, h, c, 255); }

/* ---------------------------------------------------------------- letters; umlauts are put together where the original has none */
static int glyphw(const Font *f, int c) { if (f->h < 8) { int g = win_glyph(c); return c >= 32 && g >= 0 && g < 130 ? f->b[20 + g] * f->wide : 0; } return c >= 32 && c < 32 + 140 ? f->b[20 + c - 32] : 0; }
static void glyph(const Font *f, int c, int x, int y, const uint16_t *pal, int dim)
{
    int rb = f->w / 8, g = f->h < 8 ? win_glyph(c) : c - 32;
    size_t sz = (size_t)rb * f->h, at = f->off + (size_t)g * sz * f->planes;
    if (c < 32 || g < 0 || g >= 140 || at + sz * f->planes > f->n) return;
    for (int J = 0; J < f->h * f->tall; J++) for (int I = 0; I < f->w * f->wide; I++) {
        int v = 0, X = x + I, Y = y + J, j = J / f->tall, i = I / f->wide;
        if (X < 0 || Y < 0 || X >= s_w || Y >= s_h) continue;
        for (int k = 0; k < f->planes; k++) v |= (f->b[at + k * sz + j * rb + (i >> 3)] >> (7 - (i & 7)) & 1) << k;
        if (!v) continue;
        const uint32_t q = shade(rgb(pal[v & 15]), dim);
        if (f->tall > 1 && f->wide == 1 && v > 5) {                             /* the soft rims of the small letters: without them an a looks like an o */
            const uint32_t o = s_c[Y * s_w + X]; const int a = v == 6 ? 165 : 85, under = o >> 24;
            uint32_t m = (uint32_t)(under + (255 - under) * a / 256) << 24;
            for (int k = 0; k < 24; k += 8) m |= (uint32_t)((int)(o >> k & 255) + ((int)(q >> k & 255) - (int)(o >> k & 255)) * a / 256) << k;
            s_c[Y * s_w + X] = m;
        } else s_c[Y * s_w + X] = q;
    }
}
static int letter(const uint8_t **p, bool *dots)                 /* next character of a UTF-8 text; 's' twice for sharp s is signalled by 0xDF */
{
    int c = **p;
    *dots = false;
    if (c != 0xC3 || !(*p)[1]) return c;
    c = *++*p;
    if (c == 0x9F) return 0xDF;
    *dots = true;
    return c == 0x84 ? 'A' : c == 0x96 ? 'O' : c == 0x9C ? 'U' : c == 0xA4 ? 'a' : c == 0xB6 ? 'o' : 'u';
}
static int own(const uint8_t **p)                                 /* the small letters have umlauts of their own */
{
    if (**p != 0xC3 || !(*p)[1]) return **p;
    int c = *++*p;
    return c == 0x84 ? 142 : c == 0x96 ? 153 : c == 0x9C ? 154 : c == 0xA4 ? 132 : c == 0xB6 ? 148 : c == 0xBC ? 129 : 225;
}
static char s_said[6000]; static size_t s_nsaid;                  /* every text on the last picture and where it stands, for the self tests */
static struct { int x, y, w, h; const char *t; } s_place[200]; static int s_nplace;
static void noted(const Font *f, const char *t, int x, int y)
{
    const size_t n = strlen(t); if (!n || s_nsaid + n + 2 >= sizeof s_said || s_nplace == 200) return;
    s_place[s_nplace].t = s_said + s_nsaid; s_place[s_nplace].x = x; s_place[s_nplace].y = y; s_place[s_nplace].h = f->h * f->tall; s_place[s_nplace++].w = 0;          /* put() adds the width */
    memcpy(s_said + s_nsaid, t, n); s_nsaid += n; s_said[s_nsaid++] = '\n'; s_said[s_nsaid] = 0;
}
bool front_shows(const char *t)                                   /* a text that was broken into lines counts as well */
{
    t = tr(t);
    for (const char *p = s_said; *p; p++) { size_t k = 0; while (t[k] && (p[k] == t[k] || (p[k] == '\n' && t[k] == ' '))) k++; if (!t[k]) return true; }
    return false;
}
static int width(const Font *f, const char *t)
{
    t = tr(t);
    int n = 0; bool d;
    if (f->h < 8) { for (const uint8_t *p = (const uint8_t *)t; *p; p++) n += glyphw(f, own(&p)); return n; }
    for (const uint8_t *p = (const uint8_t *)t; *p; p++) { int c = letter(&p, &d); n += c == 0xDF ? 2 * glyphw(f, 's') : glyphw(f, c); }
    return n;
}
static int put(const Font *f, const char *t, int x, int y, const uint16_t *pal, int dim)      /* texts without places for numbers are translated here, forms where they are filled in */
{
    t = tr(t); noted(f, t, x, y);
    bool dots; const int from = x, at_ = s_nplace;
    if (f->h < 8) { for (const uint8_t *p = (const uint8_t *)t; *p; p++) { int c = own(&p); glyph(f, c, x, y, pal, dim); x += glyphw(f, c); } if (at_) s_place[at_ - 1].w = x - from; return x; }
    for (const uint8_t *p = (const uint8_t *)t; *p; p++) {
        int c = letter(&p, &dots), n = c == 0xDF ? 2 : 1;
        if (n == 2) c = 's';
        for (; n; n--) { glyph(f, c, x, y, pal, dim); if (n > 1) x += glyphw(f, c); }
        int w = glyphw(f, c);
        if (dots) {                                             /* two little squares over the letter */
            int top = f->h, d = f->h > 40 ? 3 : 1, rb = f->w / 8; size_t at = f->off + (size_t)(c - 32) * rb * f->h * f->planes;
            for (int j = 0; j < f->h && top == f->h; j++) for (int k = 0; k < f->planes * rb; k++) if (f->b[at + (size_t)(k / rb) * rb * f->h + j * rb + k % rb]) { top = j; break; }
            uint32_t q = shade(rgb(pal[1]), dim);
            int mx = x + w / 2 - (f->h > 40 ? 1 : 0), Y = y + top * f->tall - d * f->tall - (f->h > 40 ? 3 : 1);
            if (f->tall > 1) { fill(mx - 3, Y, 2, 2, q, 255); fill(mx + 2, Y, 2, 2, q, 255); }
            else { fill(mx - d - d / 2 - (d == 1), Y, d, d, q, 255); fill(mx + d / 2 + (d == 1), Y, d, d, q, 255); }
        }
        x += w;
    }
    if (at_) s_place[at_ - 1].w = x - from;
    return x;
}
static void mid(const Font *f, const char *t, int cx, int y, const uint16_t *pal, int dim) { put(f, t, cx - width(f, t) / 2, y, pal, dim); }
static void right(const Font *f, const char *t, int x, int y, const uint16_t *pal, int dim) { put(f, t, x - width(f, t), y, pal, dim); }
static int lines(const Font *f, const char *t, int x, int y, int w, int step, const uint16_t *pal, bool centre)      /* a text broken into lines of this width; without colours it is only measured. How many there are */
{
    char b[160]; int n = 0;
    for (t = tr(t); *t; n++) {
        int good = 0, at = 0;
        while (*t == ' ') t++;
        while (t[at]) {                                          /* word by word */
            int e = at + 1; while (t[e] && t[e] != ' ') e++;
            if (e >= (int)sizeof b) break;
            memcpy(b, t, e); b[e] = 0;
            if (good && width(f, b) > w) break;
            good = at = e;
        }
        if (!good) break;
        memcpy(b, t, good); b[good] = 0; t += good;
        if (pal) put(f, b, centre ? x + (w - width(f, b)) / 2 : x, y + n * step, pal, 256);
    }
    return n;
}
static int even(const Font *f, const char *t, int w) { const int n = lines(f, t, 0, 0, w, 0, NULL, false); while (w > 80 && lines(f, t, 0, 0, w - 8, 0, NULL, false) == n) w -= 8; return w; }       /* the narrowest width with as many lines: no single word is left over */
static void latin(const uint8_t *t, int n, char *o)              /* text in the character set of the original -> UTF-8; o needs 2 n + 1 */
{
    int k = 0;
    for (int i = 0; i < n && t[i] && t[i] < 240; i++) {
        int c = t[i];
        const char *u = c == 129 ? "ü" : c == 132 ? "ä" : c == 148 ? "ö" : c == 142 ? "Ä" : c == 153 ? "Ö" : c == 154 ? "Ü" : c == 225 ? "ß" : NULL;
        if (u) { o[k++] = u[0]; o[k++] = u[1]; } else if (c >= 32 && c < 127 && c != '~') o[k++] = (char)c;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
/* a text of the original with its control codes: 251 x y = go to, 252 centred, 254 new line, 245 end */
static void coded(const Font *f, const uint8_t *t, size_t n, int x0, int y0, int wide, const uint16_t *pal)
{
    int x = 0, y = 0;
    for (size_t i = 0; i < n && t[i] && t[i] != 245; i++) {
        int c = t[i];
        if (c == 251) { x = r16(t + i + 1); y = r16(t + i + 3) * f->tall; i += 4; }
        else if (c == 255) { x += (int16_t)r16(t + i + 1); y += (int16_t)r16(t + i + 3) * f->tall; i += 4; }
        else if (c == 254) { x = 0; y += f->h * f->tall; }
        else if (c == 252) { int w = 0; for (size_t k = i + 1; k < n && t[k] && t[k] < 240; k++) w += glyphw(f, t[k]); x = (wide - w) / 2; }
        else if (c >= 246 && c <= 248) i++;
        else if (c >= 32 && c < 240) {                          /* a whole run at once, because of the umlauts */
            char u[300]; int m = 0;
            while (i + m < n && m < 140 && t[i + m] >= 32 && t[i + m] < 240) m++;
            latin(t + i, m, u); x = put(f, u, x0 + x, y0 + y, pal, 256) - x0; i += m - 1;
        }
    }
}

/* ---------------------------------------------------------------- places */
static uint8_t s_rec[542];                                      /* the record of a place, German if wanted */
static void place(int n)                                        /* 1..47 */
{
    if (n < 1 || (size_t)n * 542 > s_loc.n) { memset(s_rec, 0, sizeof s_rec); return; }
    memcpy(s_rec, s_loc.p + (n - 1) * 542, 542);
    if (g_lang && s_fore.p) { const uint8_t *g = s_fore.p + 18659 + (n - 1) * 397; memcpy(s_rec + 61, g, 132); memcpy(s_rec + 260, g + 132, 265); }
}
static const uint8_t *rec(int n) { return s_loc.p + (n - 1) * 542; }
static bool known(int n) { return n >= 1 && n <= 21 && n != 16; }
static int px(int n) { return known(n) ? r16(rec(n)) : 0; }
static int py(int n) { return known(n) ? r16(rec(n) + 2) : 0; }
static bool linked(int a, int b) { for (int k = 0; k < 4 && known(a); k++) if (r16(rec(a) + 534 + k * 2) == b) return true; return false; }

/* ---------------------------------------------------------------- state */
typedef struct { const char *name; int map; } Entry;
static const struct { const char *title; Entry e[6]; } LIST[5] = {
    { "Kurz-Action 1", { { "Tiergehege", 23 }, { "Reaktor", 25 }, { "Zuchthaus", 26 }, { "Überleben", 27 } } },
    { "Kurz-Action 2", { { "Garten von Jarrys", 28 }, { "Lemming-Kriege 1", 29 }, { "Stromgenerator", 30 }, { "Die Anstalt", 31 } } },
    { "Kurz-Action 3", { { "Großer Käse", 33 }, { "Flucht in den Tod", 34 }, { "Bat-Mobil", 35 }, { "Buckminster-Park", 37 } } },
    { "Kurz-Action 4", { { "Freizeitzentrum", 38 }, { "Leichenhalle", 39 }, { "Städtische Siedlung", 40 }, { "Einkaufspassage", 41 }, { "Lemming-Kriege 2", 42 } } },
    { "Training", { { "Erkundung", 43 }, { "Hindernisse", 44 }, { "Feuerkampf", 45 }, { "Wurfreichweite", 46 }, { "Wachdienst", 47 } } } };
static int s_pages, s_page4[4];
static int s_scr, s_from, s_sel, s_page, s_n, s_cur, s_outpage, s_picno = -1;
static float s_t, s_cx, s_cy, s_sx, s_sy, s_roll, s_note;
static bool s_saving, s_late, s_padhint; static char s_cin[8];          /* s_padhint: a controller is in use; s_cin: code typed so far */
static char s_msg[80];
typedef struct { bool on, inside, dead[4]; int kind, place, missions, team[4]; char code[GEN_CODE]; } Slotinfo;          /* code: of a built map */
static Slotinfo s_slot[6], s_go;
static int s_goslot = -1;                       /* what "Weiterspielen" takes up again: 6 = the mission that was left, 0 = the campaign, -1 = nothing */
int g_players = 1, g_own[4], g_pads, g_okpad = -1, g_newpad = -1, g_seat; bool g_here[5]; Nav g_nav[5];
static int s_whocur[5];
static const int OWN[4][4] = { { 0, 0, 0, 0 }, { 1, 2, 1, 2 }, { 1, 2, 3, 0 }, { 1, 2, 3, 4 } };                    /* $a232: who gets which place */
static const uint32_t PBOX[5] = { 0x7B6353, 0x30A0D7, 0xD0B849, 0x3CB878, 0xA860C8 };
static const uint16_t PINK[5][16] = { ALL(0x79b), ALL(0xda3), ALL(0x5bd), ALL(0x7b4), ALL(0xc6a) };
int g_me = 1; bool g_away[5];
typedef struct { int scr, from, sel, page, n, cur, outpage, pages, page4[4], saving, late, players, own[4], whocur[5], you; bool here[5]; float t, cx, cy, roll, note; char msg[80]; Game game; GenSet gen; } Mirror;          /* gen: the settings of a built map */
_Static_assert(sizeof(Mirror) <= MIRROR, "front_state() needs more room");
static bool common(int s) { return s == F_JOIN || s == F_TEAM || s == F_WORLD || s == F_ASK || s == F_BRIEF || s == F_WHO || s == F_DONE || s == F_FAILED || s == F_OUTRO; }
static bool s_anybody;                          /* the code was asked for in the middle of a game: for as many as there are figures, not only for those expected */
bool front_shared(void) { return common(s_scr); }
size_t front_state(void *o, int you)
{
    Mirror m = { .scr = s_scr, .from = s_from, .sel = s_sel, .page = s_page, .n = s_n, .cur = s_cur, .outpage = s_outpage, .pages = s_pages, .saving = s_saving, .late = s_late, .players = g_players, .you = you, .t = s_t, .cx = s_cx, .cy = s_cy, .roll = s_roll, .note = s_note, .game = g_game, .gen = g_genset };
    memcpy(m.page4, s_page4, sizeof m.page4); memcpy(m.own, g_own, sizeof m.own); memcpy(m.whocur, s_whocur, sizeof m.whocur); memcpy(m.here, g_here, sizeof m.here); memcpy(m.msg, s_msg, sizeof m.msg);
    memcpy(o, &m, sizeof m); return sizeof m;
}
static bool within(int v, int a, int b) { return v >= a && v <= b; }
static void truth(bool *b) { uint8_t v; memcpy(&v, b, 1); *b = v != 0; }                        /* a byte from the network made into a proper bool */
bool front_mirror(const void *d, size_t n)
{
    Mirror m; if (n != sizeof m) return false;
    memcpy(&m, d, n); bool ok = common(m.scr) && within(m.from, 0, F_COUNT - 1) && within(m.sel, 0, 20) && within(m.page, 0, 4) && within(m.n, 0, 4) && within(m.cur, 0, 47) && within(m.outpage, 0, 5) && within(m.pages, 0, 4) && within(m.players, 1, 4) && within(m.you, 0, 4)
        && within(m.game.place, 0, 47) && (within(m.game.dest, 0, 47) || (m.game.kind == G_BUILD && m.game.dest == GEN_MAP && m.scr != F_WORLD && m.scr != F_ASK)) && within(m.game.kind, 0, 4) && gen_fine(&m.gen) && fabsf(m.cx) < 999 && fabsf(m.cy) < 999 && m.roll >= 0 && m.roll <= 12 && m.t >= 0;
    if (m.scr == F_TEAM) ok = ok && m.cur < 12;
    for (int i = 0; i < 4; i++) ok = ok && within(m.page4[i], 0, 11) && within(m.own[i], 0, 4) && within(m.game.team[i], 0, 11);
    for (int i = 0; i < 5; i++) ok = ok && within(m.whocur[i], 0, 3);
    if (!ok) return false;
    for (int i = 0; i < 5; i++) truth(&m.here[i]);
    for (int i = 0; i < 48; i++) truth(&m.game.seen[i]);
    for (int i = 0; i < 4; i++) truth(&m.game.m[i].dead);
    s_scr = m.scr; s_from = m.from; s_sel = m.sel; s_page = m.page; s_n = m.n; s_cur = m.cur; s_outpage = m.outpage; s_pages = m.pages; s_saving = m.saving; s_late = m.late; s_t = m.t; s_cx = m.cx; s_cy = m.cy; s_roll = m.roll; s_note = m.note;
    g_players = m.players; g_me = m.you; g_game = m.game; g_genset = m.gen; memcpy(s_page4, m.page4, sizeof s_page4); memcpy(g_own, m.own, sizeof g_own); memcpy(s_whocur, m.whocur, sizeof s_whocur); memcpy(g_here, m.here, sizeof g_here); memcpy(s_msg, m.msg, sizeof s_msg); s_msg[sizeof s_msg - 1] = 0;
    for (int p = 0; p < 5; p++) g_away[p] = p != m.you;
    return true;
}
static int has(int p); static void hint(const char *t);
static int vacancy(void) { for (int p = 2; p <= g_players; p++) if (!g_here[p]) return p; return 0; }
int front_seat(void)
{
    const int v = vacancy();
    if (v && (s_scr == F_JOIN || s_scr == F_TEAM || (s_scr == F_BRIEF && has(v)))) { g_here[v] = true; if (s_scr == F_JOIN) s_t = 0; return v; }
    if (s_scr == F_TEAM && g_players < 4) {              /* one more than expected: the places are given out anew, everybody chooses his or her own */
        memcpy(g_own, OWN[g_players], sizeof g_own); g_here[++g_players] = true; s_n = s_n > 1 ? 1 : s_n; hint("Ein Spieler ist dazugekommen, die Auswahl beginnt von vorn"); return g_players;
    }
    if (s_scr == F_BRIEF) front_open(F_WHO);             /* the team is chosen already: who plays whom? */
    if (s_scr == F_WHO) for (int p = 2; p < 5; p++) if (!g_here[p]) { g_here[p] = true; s_whocur[p] = 0; return p; }
    return 0;
}
int front_expected(void) { return s_anybody || g_players < 2 ? 4 : g_players; }
static void letworld(void) { if (net_worldly() && !net_worldfail()) net_world(false); else { s_anybody = s_scr == F_WHO; net_world(true); } s_t = 0; }               /* the same for the internet, with a code */
static void letin(void) { if (net_mode() == NET_HOST) net_close(); else net_open(); s_t = 0; }          /* on the pages where players meet: lets those from other machines in, or not */
int front_turn(void) { return s_scr == F_TEAM && g_players > 1 && s_n < 4 ? (g_own[s_n] ? g_own[s_n] : 1) : 0; }
int front_lastowner(void) { return s_scr == F_TEAM && g_players > 1 && s_n == 4 ? (g_own[3] ? g_own[3] : 1) : 0; }
static int gone(int c) { return g_game.carry && g_game.m[c].dead; }
static int has(int p) { int n = 0; for (int c = 0; c < 4; c++) n += g_own[c] == p && !gone(c); return n; }
static void hint(const char *t) { snprintf(s_msg, sizeof s_msg, "%s", tr(t)); s_note = 2.5f; }
void front_hint(const char *t) { hint(t); s_note = 5; }
bool g_touch;
enum { H_PICK, H_STEP, H_UNDO, H_OK, H_MAP, H_NET, H_WHO, H_INET, H_DEL };          /* places on the picture that can be tapped, noted while drawing */
static struct { int x, y, w, h, kind, val; } s_hot[40];
static int s_nhot, s_ox, s_oy, s_mapm = 1; static float s_s = 1;
static float s_mapx, s_mapy, s_mapbottom;
static void hot(int x, int y, int w, int h, int kind, int val) { if (s_nhot < 40) { s_hot[s_nhot].x = x; s_hot[s_nhot].y = y; s_hot[s_nhot].w = w; s_hot[s_nhot].h = h; s_hot[s_nhot].kind = kind; s_hot[s_nhot++].val = val; } }
static bool slotread(int i, Slotinfo *o);
static void ipfile(bool write);
static void nokeys(Slot *s, int n) { for (int k = 0; k < n; k++) while (s[k].id >= 71 && s[k].id <= 76) { memmove(s + k, s + k + 1, (n - 1 - k) * sizeof *s); memset(s + n - 1, 0, sizeof *s); } }

/* ---------------------------------------------------------------- the map builder: eight sliders and a seed make a code, the code is the map */
enum { GB_CODE = GEN_SLIDERS, GB_DICE, GB_ALL, GB_KEEP, GB_LIST, GB_PLAY, GB_ROWS, PLACES = 15 };      /* the rows below the sliders */
static const uint8_t ROW[GEN_SLIDERS] = { GS_ENV, GS_PLACE, GS_SIZE, GS_LEVELS, GS_WATER, GS_MONSTERS, GS_PUZZLES, GS_GEAR };         /* the sliders as they stand on the page: the place is what counts. In the code they keep their order */
static GenSet s_gs = { { 2, 1, 1, 1, 1, 1, 1, 1 }, 0 };          /* the settings on the page */
static bool s_gsin, s_gsok;                                     /* read from the file; its map has been built */
static uint8_t s_view[23 * 23];                                 /* that map from above */
static char s_gin[GEN_CODE];                                    /* a code being typed, without the dash */
static char s_played[GEN_CODE];                                 /* the map of the last mission, "" = none yet */
typedef struct { char code[GEN_CODE], name[28]; } Kept;
static Kept s_kept[40]; static int s_nkept;
#define GENABC GEN_ABC
static uint32_t roll(void)                                       /* the dice of the page; not those of the game, whose order the tests count */
{
    static uint64_t st;
    if (!st) st = (uint64_t)time(NULL) * 0x9E3779B97F4A7C15ull ^ (uint64_t)clock() * 0xD1B54A32D192ED03ull ^ (uint64_t)(uintptr_t)&st;
    uint64_t z = (st += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (uint32_t)((z ^ (z >> 31)) >> 32);
}
static void kartfile(bool write)                                 /* spielstaende/karten.txt: "zuletzt CODE" (on the page), "gespielt CODE" (last mission), then "CODE name" for every kept map */
{
    char p[700], c[GEN_CODE], line[160];
    snprintf(p, sizeof p, "%s/karten.txt", s_dir);
    if (write) {
        MKDIR(s_dir); FILE *f = fopen(p, "w"); if (!f) return;
        gen_encode(&s_gs, c); fprintf(f, "zuletzt %s\n", c); if (*s_played) fprintf(f, "gespielt %s\n", s_played);
        for (int i = 0; i < s_nkept; i++) fprintf(f, "%s %s\n", s_kept[i].code, s_kept[i].name);
        fclose(f); return;
    }
    FILE *f = fopen(p, "r"); s_nkept = 0;
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char a[24] = ""; int at = 0; GenSet g;
        if (sscanf(line, "%23s %n", a, &at) < 1) continue;
        char *nm = line + at; size_t n = strlen(nm); while (n && (nm[n - 1] == '\n' || nm[n - 1] == '\r' || nm[n - 1] == ' ')) nm[--n] = 0;
        if (!strcmp(a, "zuletzt")) { if (gen_decode(nm, &g)) s_gs = g; continue; }
        if (!strcmp(a, "gespielt")) { if (gen_decode(nm, &g)) gen_encode(&g, s_played); continue; }
        if (s_nkept >= 40 || !gen_decode(a, &g)) continue;
        gen_encode(&g, s_kept[s_nkept].code); snprintf(s_kept[s_nkept].name, sizeof s_kept[s_nkept].name, "%s", n ? nm : s_kept[s_nkept].code); s_nkept++;
    }
    fclose(f);
}
static int placeno(const GenSet *g) { return g->v[GS_ENV] * 3 + g->v[GS_PLACE]; }          /* 0 .. PLACES - 1 */
static void setplace(int p) { s_gs.v[GS_ENV] = (uint8_t)(p / 3); s_gs.v[GS_PLACE] = (uint8_t)(p % 3); }
static void rollseed(void) { const uint32_t was = s_gs.seed; do s_gs.seed = roll() % GEN_SEEDS; while (s_gs.seed == was); }                /* another map of the same place */
static void rollall(void)                                        /* another place as well: never the one on the page and never that of the last mission */
{
    const int now = placeno(&s_gs); GenSet g; const int last = gen_decode(s_played, &g) ? placeno(&g) : -1; int p;
    do p = (int)(roll() % PLACES); while (p == now || p == last);
    for (int i = 0; i < GEN_SLIDERS; i++) s_gs.v[i] = (uint8_t)(roll() % GEN_STEPS[i]);
    setplace(p); rollseed();
}
static void pageread(void)                                      /* the first time: the last settings, or a place at random */
{
    if (s_gsin) return;
    s_gsin = true; setplace((int)(roll() % PLACES)); rollseed(); kartfile(false);
}
static void keepname(char *o, size_t size)                      /* named after the place, "Stufentempel 3": higher than all the numbers there are */
{
    const char *e = tr(gen_value(&s_gs, GS_PLACE)); const size_t n = strlen(e); int top = 0;
    for (int i = 0; i < s_nkept; i++) if (!strncmp(s_kept[i].name, e, n) && s_kept[i].name[n] == ' ') { const int v = lim(atoi(s_kept[i].name + n + 1), 0, 9998); if (v > top) top = v; }
    snprintf(o, size, "%s %d", e, top + 1);
}
static void rebuild(void) { s_gsok = gen_build(&s_gs); gen_preview(s_view); if (!s_gsok) hint(g_err); }
static int listpage(void) { return g_game.kind == G_BUILD ? F_BUILD : F_LIST; }          /* where a short mission goes back to */
const char *front_gencode(void) { static char c[GEN_CODE]; gen_encode(&s_gs, c); return c; }
const char *front_kept(int i) { return i >= 0 && i < s_nkept ? s_kept[i].code : NULL; }
const char *front_keptname(int i) { return i >= 0 && i < s_nkept ? s_kept[i].name : NULL; }
static void typed(int c)                                         /* a letter of a code; the last one takes the code over */
{
    const size_t n = strlen(s_gin); GenSet g;
    if (c < 0) { if (n) s_gin[n - 1] = 0; return; }
    if (n >= 10) { s_gin[0] = (char)c; s_gin[1] = 0; return; }
    s_gin[n] = (char)c; s_gin[n + 1] = 0;
    if (n + 1 < 10) return;
    if (!gen_decode(s_gin, &g)) { hint("Code ungültig"); return; }
    s_gs = g; rebuild(); kartfile(true); front_open(F_BUILD); s_sel = GB_PLAY; hint("Code übernommen");
}

int g_opt[OPT_COUNT];
int front_screen(void) { return s_scr; }
bool front_behind(void) { return s_scr == F_PAUSE || ((s_scr == F_OPTIONS || s_scr == F_WHO || s_scr == F_KEYS) && s_from == F_PAUSE); }
void front_open(int screen)
{
    if (screen == F_SLOTS || screen == F_OPTIONS || screen == F_WHO) s_from = s_scr;
    s_scr = screen; s_t = 0; s_sel = 0; s_note = 0;
    if (screen == F_TEAM) { s_n = 0; s_cur = 1; s_roll = 1; }
    if (screen == F_WORLD) {
        for (int i = 0; i < 4; i++) { nokeys(g_game.m[i].bag, BAG); nokeys(&g_game.m[i].hand, 1); }                    /* $c894: keys stay behind */
        s_cx = px(g_game.place); s_cy = py(g_game.place); s_cur = g_game.place;
    }
    if (screen == F_SLOTS) for (int i = 0; i < 6; i++) slotread(i, &s_slot[i]);
    if (screen == F_TITLE) { g_game.kind = G_TEST; s_goslot = slotread(6, &s_go) ? 6 : slotread(0, &s_go) ? 0 : -1; }
    if (screen == F_PLAYERS) s_sel = lim(lim(g_pads, 1, 4) + net_guests(), 1, 4) - 1;
    if (screen == F_NET) ipfile(false);
    if (screen == F_CODE) { s_cin[0] = 0; s_sel = 4; }
    if (screen == F_BUILD) { pageread(); rebuild(); }
    if (screen == F_GENCODE) { s_gin[0] = 0; s_sel = 0; }
    if (screen == F_WHO) {
        s_anybody = true;                       /* from here on the code is for as many as there are figures */
        if (!has(1)) for (int c = 0; c < 4; c++) if (!gone(c) && g_own[c] < 2) { g_own[c] = 1; break; }
        for (int p = 1; p < 5; p++) { s_whocur[p] = p - 1; for (int c = 3; c >= 0; c--) if (g_own[c] == p) s_whocur[p] = c; }
    }
    if (screen == F_BRIEF && g_players > 1) for (int p = 1; p < 5; p++) if (g_here[p] && !has(p) && p <= g_players) { front_open(F_WHO); s_from = F_BRIEF; return; }       /* somebody lost his or her last one */
}
int front_map(void) { return g_game.dest; }
int front_cursor(void) { return s_cur; }                        /* tests */
int front_goal(void) { return g_game.kind == G_TEST ? 0 : g_game.dest == GEN_MAP || g_game.dest < 1 || (size_t)g_game.dest * 542 > s_loc.n || rec(g_game.dest)[8] == 1 ? 1 : 2; }
int front_song(void)
{
    switch (s_scr == F_SLOTS || s_scr == F_OPTIONS || s_scr == F_WHO || s_scr == F_KEYS ? s_from : s_scr) {
    case F_TITLE: case F_KIND: case F_LIST: case F_PLAYERS: case F_JOIN: case F_NET: case F_NETWAIT: case F_CODE: case F_BUILD: case F_GENCODE: case F_GENLIST: return 0;
    case F_TEAM: return 1;
    case F_WORLD: case F_ASK: case F_DONE: return 2;
    case F_BRIEF: { int n = g_game.dest == GEN_MAP ? 1 + g_genset.v[GS_ENV] % 5 : g_game.dest ? rec(g_game.dest)[528] : 0; return n >= 1 && n <= 5 ? 2 + n : 3; }
    case F_FAILED: return 10;
    case F_OUTRO: return 9;
    }
    return -1;
}
void front_begin(World *w)
{
    w->goal = front_goal(); w->timeleft = g_game.kind == G_CAMPAIGN ? 0 : w->L.limit * 12.f;
    for (int i = 0; i < 4 && g_game.carry; i++) {
        Char *c = &w->ch[i]; const Member *m = &g_game.m[i];
        c->physique = m->physique; c->agility = m->agility; c->experience = m->experience; c->kills = m->kills; c->hand = m->hand; memcpy(c->bag, m->bag, sizeof c->bag); c->bagpos = 0;
        if (m->dead) { c->dead = true; c->deadt = 9; c->fitness = 0; memset(&c->hand, 0, sizeof c->hand); memset(c->bag, 0, sizeof c->bag); }
        items_weigh(c);
    }
    for (int i = 0; i < 4 && w->ch[w->active].dead; i++) w->active = (w->active + 1) & 3;
    if (w->goal) talk(w, 4, w->active);
    if (g_game.kind != G_BUILD) return;
    char t[64]; snprintf(t, sizeof t, "%s", tr(gen_value(&g_genset, GS_PLACE)));                /* the original has no name for this place, so the view says where they are; what the leader has to say comes after it */
    for (char *p = t; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); else if ((uint8_t)*p == 0xC3 && p[1]) { p++; if ((uint8_t)*p >= 0xA0) *p = (char)(*p - 32); }
    say(w, t);
    pageread(); gen_encode(&g_genset, s_played); kartfile(true);
}
static void forget(void);
static void keep(World *w)                                      /* $1040e: skills and things go on to the next mission */
{
    g_game.carry = 1;
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i]; Member *m = &g_game.m[i];
        bool lost = c->dead && !c->exited;
        if (lost && !m->dead) g_game.fallen++;
        m->physique = c->physique - c->strong; m->agility = c->agility; m->experience = c->experience; m->kills = c->kills; m->hand = c->hand; memcpy(m->bag, c->bag, sizeof m->bag);
        if (lost) { memset(&m->hand, 0, sizeof m->hand); memset(m->bag, 0, sizeof m->bag); }
        m->dead = lost && w->monmode == MON_ORIG;              /* as in the original the fallen are gone for good; in the easier modes they come back, with empty hands */
    }
}
void front_end(World *w, bool won)
{
    forget();
    if (!won) { s_late = w->timeleft < 0; front_open(F_FAILED); return; }
    g_game.missions++;
    keep(w);
    if (g_game.kind == G_CAMPAIGN) {
        if (w->rings == 4) {                                    /* the original tells what became of each of the twelve; here of those who made it */
            s_pages = 0;
            for (int i = 0; i < 4; i++) if (w->ch[i].exited) s_page4[s_pages++] = g_game.team[i];
            front_open(F_OUTRO); s_outpage = 0; return;
        }
        g_game.place = g_game.dest; g_game.seen[g_game.dest] = true;
        if (!front_save(w, 0, false)) fprintf(stderr, "automatischer Spielstand nicht geschrieben\n");
    }
    front_open(F_DONE);
}

/* ---------------------------------------------------------------- saved games: a head, the game, and for a mission in progress the whole world, compressed */
enum { MAGIC = 0x31534748, WORLDV = 1 };
typedef struct { uint32_t magic, game, world, packed; Game g; int map, active, monmode; } Head;
static Head s_head;
static uint8_t *s_packed;
static void slotname(int i, char *o, size_t n) { if (i == 6) snprintf(o, n, "%s/weiter.sav", s_dir); else if (i) snprintf(o, n, "%s/stand%d.sav", s_dir, i); else snprintf(o, n, "%s/automatisch.sav", s_dir); }
static bool slotread(int i, Slotinfo *o)
{
    char p[700]; Head h;
    memset(o, 0, sizeof *o); slotname(i, p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return false;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == MAGIC && h.game == sizeof(Game);
    uint8_t k[4 + GEN_CODE] = { 0 }; GenSet g;
    if (ok && h.g.kind == G_BUILD) ok = !fseek(f, (long)(sizeof h + h.packed + 9), SEEK_SET) && fread(k, sizeof k, 1, f) == 1 && !memcmp(k, "KART", 4) && (k[4 + GEN_CODE - 1] = 0, gen_decode((const char *)k + 4, &g));
    fclose(f);
    if (!ok) return false;
    if (h.g.kind == G_BUILD) gen_encode(&g, o->code);
    o->on = true; o->kind = h.g.kind; o->inside = h.packed > 0; o->place = h.packed ? h.g.dest : h.g.place; o->missions = h.g.missions;
    for (int k = 0; k < 4; k++) { o->team[k] = lim(h.g.team[k], 0, 11); o->dead[k] = h.g.carry && h.g.m[k].dead; }
    return true;
}
bool front_save(World *w, int slot, bool inside)
{
    char p[700], t[720]; Head h;
    MKDIR(s_dir);
    memset(&h, 0, sizeof h);
    h.magic = MAGIC; h.game = sizeof(Game); h.world = sizeof(World) * 16 + WORLDV; h.g = g_game; h.map = w->L.num; h.active = w->active; h.monmode = w->monmode;
    uLongf n = 0; uint8_t *z = NULL;
    if (inside) {
        n = compressBound(sizeof(World)); z = malloc(n);
        if (!z || compress2(z, &n, (const Bytef *)w, sizeof(World), 6) != Z_OK) { free(z); return false; }
        h.packed = (uint32_t)n;
    }
    slotname(slot, p, sizeof p); snprintf(t, sizeof t, "%s.neu", p);
    FILE *f = fopen(t, "wb");
    uint8_t who[9] = { 'W', 'E', 'R', '1', (uint8_t)g_players, (uint8_t)g_own[0], (uint8_t)g_own[1], (uint8_t)g_own[2], (uint8_t)g_own[3] };      /* behind everything else, so that older saved games stay good */
    uint8_t kart[4 + GEN_CODE] = { 'K', 'A', 'R', 'T' }; gen_encode(&g_genset, (char *)kart + 4);          /* a built map: its code, behind that */
    bool ok = f && fwrite(&h, sizeof h, 1, f) == 1 && (!n || fwrite(z, n, 1, f) == 1) && fwrite(who, sizeof who, 1, f) == 1 && (g_game.kind != G_BUILD || fwrite(kart, sizeof kart, 1, f) == 1);
    if (f) ok = !fclose(f) && ok;
    free(z);
    if (!ok) { remove(t); return false; }
    remove(p);                                                  /* the old one goes only after the new one is complete */
    return rename(t, p) == 0;
}
int front_savedmap(int *active) { *active = s_head.active & 3; return s_head.map; }
void front_suspend(World *w)
{
    bool alive = false;
    for (int i = 0; i < 4; i++) alive |= !w->ch[i].dead;
    if (alive && g_game.kind != G_TEST && (s_scr == F_NONE || front_behind() || (s_scr == F_SLOTS && s_from == F_PAUSE))) front_save(w, 6, true);
}
static void forget(void)                        /* the mission that was kept is over or given up */
{
    Slotinfo q; char p[700];
    if (slotread(6, &q) && q.kind == g_game.kind && q.place == g_game.dest) { slotname(6, p, sizeof p); remove(p); }
}
void front_wipe(void) { char p[700]; for (int i = 0; i < 7; i++) { slotname(i, p, sizeof p); remove(p); } snprintf(p, sizeof p, "%s/karten.txt", s_dir); remove(p); }
bool front_load(World *w, int slot)
{
    if (slot >= 0) {
        char p[700];
        slotname(slot, p, sizeof p);
        FILE *f = fopen(p, "rb");
        if (!f) return false;
        Head h; uint8_t *z = NULL;
        bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == MAGIC && h.game == sizeof(Game) && h.packed < 64u << 20;
        if (ok && h.packed) { z = malloc(h.packed); ok = z && fread(z, h.packed, 1, f) == 1; }
        uint8_t who[9] = { 0 }, kart[4 + GEN_CODE] = { 0 }; GenSet g;
        if (ok && (fread(who, sizeof who, 1, f) != 1 || memcmp(who, "WER1", 4) || who[4] < 1 || who[4] > 4)) memset(who, 0, sizeof who);
        if (ok && h.g.kind == G_BUILD) ok = fread(kart, sizeof kart, 1, f) == 1 && !memcmp(kart, "KART", 4) && (kart[4 + GEN_CODE - 1] = 0, gen_decode((const char *)kart + 4, &g));
        fclose(f);
        for (int i = 0; i < 4; i++) ok = ok && h.g.team[i] >= 0 && h.g.team[i] < 12;
        ok = ok && h.g.kind >= 0 && h.g.kind <= G_BUILD && h.g.place >= 0 && h.g.place < 48 && ((h.g.dest >= 0 && h.g.dest < 48) || (h.g.kind == G_BUILD && h.g.dest == GEN_MAP));
        if (ok && h.g.kind == G_BUILD) ok = gen_build(&g);                      /* the map comes back from its code */
        if (!ok) { free(z); return false; }
        free(s_packed); s_packed = z; s_head = h;
        g_players = who[4] ? who[4] : 1; for (int i = 0; i < 4; i++) g_own[i] = who[5 + i] > 4 ? 0 : who[5 + i];
        g_game = h.g; memcpy(g_team, g_game.team, sizeof g_team); w->monmode = lim(h.monmode, 0, 2);
        return true;
    }
    World *t = malloc(sizeof *t); uLongf n = sizeof *t;
    if (!t || !s_packed || uncompress((Bytef *)t, &n, s_packed, s_head.packed) != Z_OK || n != sizeof *t) { free(t); return false; }
    t->L.layers = w->L.layers; t->L.atlas = w->L.atlas; t->L.style_gfx = w->L.style_gfx; memcpy(t->L.fig, w->L.fig, sizeof t->L.fig);          /* pictures stay those just loaded */
    t->fx = w->fx; t->lang = w->lang; t->dirty = t->relight = true; t->liftsound = false;
    *w = *t; free(t); free(s_packed); s_packed = NULL;
    return true;
}

/* ---------------------------------------------------------------- what the buttons do */
/* ---- playing over the network: open one's own game, or join one that was found or whose address was typed */
static char s_ip[48];
static void ipfile(bool put_) { char p[700]; snprintf(p, sizeof p, "%s/netzadresse.txt", s_dir); FILE *f = fopen(p, put_ ? "w" : "r"); if (!f) return; if (put_) fprintf(f, "%s\n", s_ip); else if (fscanf(f, "%47s", s_ip) != 1) s_ip[0] = 0; fclose(f); }
static int netrows(void) { const NetGame *g; return net_games(&g) + 1 + net_meets(); }
/* the code of a game in the internet: six digits, with a pad of keys for fingers and controllers: 1 2 3 / 4 5 6 / 7 8 9 / erase 0 */
static void digit(int c)
{
    const size_t n = strlen(s_cin); if (net_coming()) return;
    if (c < 0) { if (n) s_cin[n - 1] = 0; return; }
    if (n < 6) { s_cin[n] = (char)('0' + c); s_cin[n + 1] = 0; if (n == 5 && !net_joincode(s_cin)) s_cin[0] = 0; }          /* the last one starts the search */
    else { s_cin[0] = (char)('0' + c); s_cin[1] = 0; }                                   /* after a try: a new code */
}
static void padkey(int k) { if (k == 9) digit(-1); else if (k != 11) digit(k == 10 ? 0 : k + 1); }
bool front_type(int c)
{
    if (s_scr == F_CODE) { if (c == 8) digit(-1); else if (c >= '0' && c <= '9') digit(c - '0'); else return false; return true; }
    if (s_scr == F_GENCODE) {                                   /* every letter of the keyboard; the arrows move on the pad */
        const int u = c >= 'a' && c <= 'z' ? c - 32 : c; const char *q = u > 0 && u < 128 ? strchr(GENABC, u) : NULL;
        if (c == 8) typed(-1); else if (q) typed(u); else return false;
        return true;
    }
    if (s_scr != F_NET) return false;
    const int last = netrows() - 1; const size_t n = strlen(s_ip);
    if (s_scr != F_NET) return false;
    if ((c >= '0' && c <= '9') || c == '.') s_sel = last; else if (s_sel != last || !((c >= 'a' && c <= 'z') || c == '-' || c == 8)) return false;
    if (c == 8) { if (n) s_ip[n - 1] = 0; } else if (n + 1 < sizeof s_ip) { s_ip[n] = (char)c; s_ip[n + 1] = 0; }
    return true;
}
static int opts(void) { return g_touch ? OPT_COUNT : OPT_KEYS; }              /* the last one is only for playing with the fingers */
static int menu(const Nav *n, int count) { if (n->dy) s_sel = (s_sel + (n->dy > 0 ? 1 : count - 1)) % count; return n->ok ? s_sel : -1; }
static int listed(int page) { int c = 0; while (c < 6 && LIST[page].e[c].name) c++; return c; }
static void stepworld(const Nav *n, float dt)
{
    if (n->dx || n->dy) {                                       /* the next place in this direction, seen from the one under the cross */
        int from = s_cur ? s_cur : g_game.place, best = 0; float bd = 1e9f;
        for (int p = 1; p <= 21; p++) {
            if (p == from || !known(p)) continue;
            float dx = px(p) - px(from), dy = py(p) - py(from), al = dx * n->dx + dy * n->dy, si = fabsf(dx * n->dy - dy * n->dx), d = al + si * 1.5f - (linked(from, p) ? 60 : 0);
            if (al <= 0 || si > al * 1.8f || d >= bd) continue;
            bd = d; best = p;
        }
        if (best) { s_cur = best; s_cx = px(best); s_cy = py(best); }
    }
    if (fabsf(n->ax) + fabsf(n->ay) > .01f) {
        s_cx = fmaxf(8, fminf(472, s_cx + n->ax * dt * 190)); s_cy = fmaxf(6, fminf(378, s_cy + n->ay * dt * 190)); s_cur = 0;
        for (int p = 1; p <= 21; p++) if (known(p) && hypotf(px(p) - s_cx, py(p) - s_cy) < 11) s_cur = p;
    }
}
void front_tap(float x, float y, Nav *n)
{
    if (s_scr == F_WORLD && y < s_mapbottom) {                  /* the first tap puts the cross on a place, the second one goes there */
        float mx = (x - s_mapx) / s_mapm, my = (y - s_mapy) / s_mapm, bd = 26; int best = 0;
        for (int p = 1; p <= 21; p++) { float d = known(p) ? hypotf(px(p) - mx, py(p) - my) : 99; if (d < bd) { bd = d; best = p; } }
        if (best && best == s_cur) n->ok = true; else if (best) { s_cur = best; s_cx = px(best); s_cy = py(best); }
        return;
    }
    const float X = (x - s_ox) / s_s, Y = (y - s_oy) / s_s;
    for (int i = s_nhot - 1; i >= 0; i--) {
        if (X < s_hot[i].x || Y < s_hot[i].y || X >= s_hot[i].x + s_hot[i].w || Y >= s_hot[i].y + s_hot[i].h) continue;
        switch (s_hot[i].kind) {
        case H_PICK: s_sel = s_hot[i].val; n->ok = true; break;
        case H_STEP: n->dx = s_hot[i].val; break;
        case H_UNDO: n->x = true; break;
        case H_OK: n->ok = true; break;
        case H_NET: n->y = true; break;
        case H_INET: n->x = true; break;
        case H_WHO: n->pick = 1 + s_hot[i].val; n->ok = true; break;
        case H_DEL: s_sel = s_hot[i].val; n->x = true; break;
        }
        return;
    }
    if (s_scr == F_BRIEF || s_scr == F_DONE || s_scr == F_OUTRO || s_scr == F_WORLD) n->ok = true;
}
bool front_spot(int kind, int val, float *x, float *y)
{
    if (kind == FS_INET) kind = H_INET;
    if (kind == H_MAP) { *x = s_mapx + px(val) * s_mapm; *y = s_mapy + py(val) * s_mapm; return *y < s_mapbottom; }
    for (int i = s_nhot - 1; i >= 0; i--) if (s_hot[i].kind == kind && s_hot[i].val == val) { *x = s_ox + (s_hot[i].x + s_hot[i].w * .5f) * s_s; *y = s_oy + (s_hot[i].y + s_hot[i].h * .5f) * s_s; return true; }
    return false;
}
int front_step(World *w, const Nav *n, float dt)
{
    int k;
    s_t += dt; s_note = fmaxf(0, s_note - dt);
    switch (s_scr) {
    case F_TITLE:
        if (n->back) { s_sel = 4 + (s_goslot >= 0); break; }
        k = menu(n, 5 + (s_goslot >= 0));
        if (s_goslot >= 0 && k == 0) {
            if (!front_load(w, s_goslot)) { hint("Dieser Stand ist beschädigt"); break; }
            if (s_head.packed) { s_scr = F_NONE; return s_head.world == sizeof(World) * 16 + WORLDV ? C_LOADED : C_PLAY; }
            front_open(F_WORLD); break;
        }
        if (k >= 0) k -= s_goslot >= 0;
        if (k == 0) front_open(F_KIND);
        else if (k == 1) { front_open(F_SLOTS); s_saving = false; }
        else if (k == 2) { s_scr = F_NONE; return C_TEST; }
        else if (k == 3) front_open(F_OPTIONS);
        else if (k == 4) return C_QUIT;
        break;
    case F_KIND:
        if (n->back) { front_open(F_TITLE); break; }
        if ((k = menu(n, 5)) < 0) break;
        if (k == 4) { front_open(F_NET); break; }
        if (k == 3) { front_open(F_BUILD); break; }
        memset(&g_game, 0, sizeof g_game);
        g_game.kind = k == 0 ? G_CAMPAIGN : k == 1 ? G_ACTION : G_TRAINING;
        s_page = k == 2 ? 4 : 0;
        front_open(k == 0 ? F_PLAYERS : F_LIST);
        break;
    case F_LIST:
        if (n->back) { front_open(F_KIND); break; }
        if (n->dx && s_page < 4) { s_page = (s_page + (n->dx > 0 ? 1 : 3)) & 3; s_sel = 0; break; }
        if ((k = menu(n, listed(s_page))) >= 0) { g_game.dest = LIST[s_page].e[k].map; g_game.carry = 0; front_open(F_PLAYERS); }
        break;
    case F_PLAYERS:
        if (n->back) { front_open(g_game.kind == G_CAMPAIGN ? F_KIND : listpage()); if (s_scr == F_BUILD) s_sel = GB_PLAY; break; }
        if ((k = menu(n, 4)) < 0) break;
        k = lim(k, lim(net_guests(), 0, 3), 3);                /* whoever is connected takes part */
        s_anybody = false; g_players = k + 1; memcpy(g_own, OWN[k], sizeof g_own); memset(g_here, 0, sizeof g_here); g_here[1] = true;
        front_open(k ? F_JOIN : F_TEAM);
        return C_FIRST;
    case F_JOIN:
        if (n->back) { front_open(F_PLAYERS); break; }
        if (n->y) { letin(); break; }
        if (n->x && net_meets()) { letworld(); break; }
        if ((k = vacancy())) { if (g_newpad < 0) break; g_seat = k; s_t = 0; return C_SEAT; }
        if (s_t > .8f) front_open(F_TEAM);
        break;
    case F_WHO: {
        bool done = n->start, all = true;
        if (n->y) { letin(); break; }
        if (n->x && net_meets()) { letworld(); break; }
        if (g_newpad >= 0) for (int p = 2; p < 5; p++) if (!g_here[p]) { g_seat = p; s_whocur[p] = 0; return C_SEAT; }
        for (int p = 1; p < 5; p++) {
            const Nav *v = &g_nav[p]; int *c = &s_whocur[p]; char t[60];
            if (!g_here[p]) continue;
            if (v->dx) *c = (*c + (v->dx > 0 ? 1 : 3)) & 3;
            if (v->pick) *c = (v->pick - 1) & 3;
            if (v->back) done = true;
            if (!v->ok) continue;
            const int o = g_own[*c];
            if (gone(*c) || (s_from == F_PAUSE && w->ch[*c].dead)) hint("Wer gefallen ist, spielt nicht mehr mit");
            else if (o == p) g_own[*c] = 0;
            else if (!o || !g_here[o]) g_own[*c] = p;
            else { snprintf(t, sizeof t, tr("Die Figur gehört Spieler %d"), o); hint(t); }
        }
        if (!done) break;
        g_players = 1;
        for (int p = 1; p < 5; p++) if (g_here[p]) {
            int m = 0; char t[60];
            for (int c = 0; c < 4; c++) m += g_own[c] == p && !gone(c) && !(s_from == F_PAUSE && w->ch[c].dead);
            if (p > g_players) g_players = p;
            if (!m && all) { snprintf(t, sizeof t, tr("Spieler %d hat noch keine Figur"), p); hint(t); all = false; }
        }
        if (!all) break;
        if (s_from == F_PAUSE) { s_scr = F_NONE; return C_SWAP; }
        s_scr = F_BRIEF; s_t = 1;
        break; }
    case F_TEAM:
        if (n->dx) s_cur = (s_cur + n->dx + 120) % 12;
        { float d = s_cur - s_roll; d -= 12 * roundf(d / 12); s_roll += d * (1 - expf(-dt * 11)); if (s_roll < 0) s_roll += 12; else if (s_roll >= 12) s_roll -= 12; }      /* the short way round */
        if (n->y && g_players == 1) { static const int STD[4] = { 1, 2, 6, 7 }; memcpy(g_game.team, STD, sizeof STD); s_n = 4; break; }
        if (n->back || n->x) {                   /* x: whoever's turn it is, back: player 1. Everybody takes back only what is his or her own; player 1 also that of others, but has to press twice */
            static int sure; const int whose = s_n && g_own[s_n - 1] ? g_own[s_n - 1] : 1, turn = s_n < 4 ? (g_own[s_n] ? g_own[s_n] : 1) : whose; char t[60];      /* team full: the last choice is the turn of its owner */
            if (!s_n) { if (n->back) front_open(F_PLAYERS); break; }
            if (whose == (n->back ? 1 : turn) || (n->back && sure == s_n && s_note > 0)) { s_n--; sure = 0; break; }
            snprintf(t, sizeof t, tr(n->back ? "Die Figur gehört Spieler %d. Noch einmal, um sie wegzunehmen" : "Die Figur gehört Spieler %d"), whose); hint(t); sure = n->back ? s_n : 0;
            break;
        }
        if (n->ok && s_n < 4) {
            bool have = false;
            for (int i = 0; i < s_n; i++) have |= g_game.team[i] == s_cur;
            if (have) hint("Schon im Team"); else g_game.team[s_n++] = s_cur;
        } else if ((n->ok || n->start) && s_n == 4) {
            memcpy(g_team, g_game.team, sizeof g_team);
            if (g_game.kind == G_CAMPAIGN) { g_game.place = 13; g_game.seen[13] = true; front_save(w, 0, false); front_open(F_WORLD); } else front_open(F_BRIEF);
        }
        break;
    case F_WORLD:
        if (n->back || n->start) { front_open(F_SLOTS); s_saving = true; s_sel = 1; break; }
        stepworld(n, dt);
        if (!n->ok || !s_cur) break;
        if (s_cur == 13) hint("Die Landezone ist leer");
        else if (s_cur != g_game.place && !linked(g_game.place, s_cur)) hint("Zu weit weg - du kannst nur zu einem Nachbarort");
        else { g_game.dest = s_cur; front_open(g_game.seen[s_cur] ? F_ASK : F_BRIEF); }
        break;
    case F_ASK:
        if (n->back) { front_open(F_WORLD); break; }
        if ((k = menu(n, 2)) == 0) front_open(F_BRIEF);
        if (k == 1) { g_game.place = g_game.dest; front_open(F_WORLD); }
        break;
    case F_BRIEF:
        if (n->back) { front_open(g_game.kind == G_CAMPAIGN ? F_WORLD : listpage()); if (s_scr == F_BUILD) s_sel = GB_PLAY; break; }
        if (n->x && (g_players > 1 || g_pads > 1)) { front_open(F_WHO); break; }
        if ((n->ok || n->start) && s_t > .3f) { s_scr = F_NONE; return C_PLAY; }
        break;
    case F_PAUSE:
        if (n->back || n->start) { s_scr = F_NONE; return C_RESUME; }
        if ((k = menu(n, g_game.kind == G_TEST ? 4 : 9)) < 0) break;
        if (g_game.kind != G_TEST) { if (k == 5) { front_open(F_WHO); break; } if (k > 5) k--; }
        if (g_game.kind == G_TEST && k >= 2) k = k == 2 ? 4 : 7;
        if (k == 0) { s_scr = F_NONE; return C_RESUME; }
        if (k == 1) { s_scr = F_NONE; return C_HELP; }
        if (k == 2) { front_open(F_SLOTS); s_saving = true; s_sel = 1; }
        if (k == 3) { front_open(F_SLOTS); s_saving = false; }
        if (k == 4) front_open(F_OPTIONS);
        if (k == 5) { s_scr = F_NONE; return C_PLAY; }
        if (k == 6) { forget(); front_open(g_game.kind == G_CAMPAIGN ? F_WORLD : listpage()); }
        if (k == 7) { front_suspend(w); front_open(F_TITLE); }              /* kept, "Weiterspielen" leads back */
        break;
    case F_NET: {
        const NetGame *g; net_search(); const int c = net_games(&g), far_ = net_meets();
        if (s_sel > c + far_) s_sel = c + far_;
        if (n->back) { net_close(); front_open(F_KIND); s_sel = 4; break; }
        if ((k = menu(n, c + far_ + 1)) < 0) break;
        if (k < c) net_join(g[k].addr);
        else if (far_ && k == c) front_open(F_CODE);
        else if (*s_ip) { ipfile(true); net_join(s_ip); } else hint("Adresse mit der Tastatur eingeben");
        break; }
    case F_NETWAIT: if (n->back) { net_close(); front_open(F_NET); } break;
    case F_CODE: {
        if (n->back) { if (net_mode() == NET_GUEST) net_close(); else { front_open(F_NET); s_sel = netrows() - 2; } break; }
        int x = s_sel % 3, y = s_sel / 3; x = (x + (n->dx > 0) - (n->dx < 0) + 3) % 3; y = (y + (n->dy > 0) - (n->dy < 0) + 4) % 4; s_sel = y * 3 + x; if (s_sel == 11) s_sel = n->dx < 0 || n->dy < 0 ? 10 : n->dx > 0 ? 9 : 10;
        if (n->x) digit(-1); else if (n->ok) padkey(s_sel);
        break; }
    case F_KEYS: if (n->back || n->start || n->ok) { s_scr = F_OPTIONS; s_t = 2; s_sel = OPT_KEYS; } break;
    case F_BUILD: {
        if (n->back) { kartfile(true); front_open(F_KIND); s_sel = 3; break; }
        if (n->y) { rollseed(); rebuild(); kartfile(true); break; }          /* Y or space: another map of the same place, the same settings */
        k = menu(n, GB_ROWS);
        if (s_sel < GEN_SLIDERS) {                               /* a slider: left, right, or once more on it */
            if (!n->dx && k < 0) break;
            const int i = ROW[s_sel], st = GEN_STEPS[i], d = n->dx < 0 ? -1 : 1;
            s_gs.v[i] = (uint8_t)((s_gs.v[i] + d + st) % st); rebuild(); kartfile(true); break;
        }
        if (k == GB_CODE) front_open(F_GENCODE);
        else if (k == GB_DICE) { rollseed(); rebuild(); }
        else if (k == GB_ALL) { rollall(); rebuild(); }
        else if (k == GB_KEEP) {
            char c[GEN_CODE], t[80]; gen_encode(&s_gs, c);
            for (int i = 0; i < s_nkept; i++) if (!strcmp(s_kept[i].code, c)) { hint("Schon gemerkt"); k = -1; }
            if (k < 0) break;
            if (s_nkept >= 40) { hint("Die Liste ist voll"); break; }
            Kept q; snprintf(q.code, sizeof q.code, "%s", c); keepname(q.name, sizeof q.name); s_kept[s_nkept++] = q;
            snprintf(t, sizeof t, tr("Gemerkt: %s"), q.name); hint(t);
        }
        else if (k == GB_LIST) { if (s_nkept) front_open(F_GENLIST); else hint("Noch keine Karte gemerkt"); }
        else if (k == GB_PLAY) {
            if (!s_gsok) rebuild();
            if (!s_gsok) break;
            memset(&g_game, 0, sizeof g_game); g_game.kind = G_BUILD; g_game.dest = GEN_MAP;
            kartfile(true); front_open(F_PLAYERS); break;
        }
        if (k >= 0) kartfile(true);
        break; }
    case F_GENCODE: {                                           /* eight letters in a row, four rows; the last place erases */
        if (n->back) { front_open(F_BUILD); s_sel = GB_CODE; break; }
        int x = s_sel % 8, y = s_sel / 8; x = (x + (n->dx > 0) - (n->dx < 0) + 8) % 8; y = (y + (n->dy > 0) - (n->dy < 0) + 4) % 4; s_sel = y * 8 + x;
        if (n->x) typed(-1); else if (n->ok) typed(s_sel == 31 ? -1 : GENABC[s_sel]);
        break; }
    case F_GENLIST: {
        static int sure = -1;
        if (n->back || !s_nkept) { front_open(F_BUILD); s_sel = GB_LIST; break; }
        if (s_sel >= s_nkept) s_sel = s_nkept - 1;
        if (n->x) {                                              /* X or backspace, twice: away with it */
            if (sure != s_sel || s_note <= 0) { sure = s_sel; hint("Noch einmal, um sie zu löschen"); break; }
            memmove(s_kept + s_sel, s_kept + s_sel + 1, (size_t)(s_nkept - s_sel - 1) * sizeof *s_kept); s_nkept--; sure = -1; kartfile(true); hint("Gelöscht");
            if (s_sel >= s_nkept && s_sel) s_sel--;
            break;
        }
        if ((k = menu(n, s_nkept)) < 0) break;
        GenSet g; if (gen_decode(s_kept[k].code, &g)) { s_gs = g; kartfile(true); }
        front_open(F_BUILD); s_sel = GB_PLAY;
        break; }
    case F_OPTIONS: {
        static const int MAX[OPT_COUNT] = { 3, 5, 2, 2, 1, 1, 100, 100, 1, 1, 2, 1, 1, 2, 2, 0 };
        k = menu(n, opts() + 1); if (k >= 0 && k == opts()) k = OPT_COUNT;
        if (n->back || n->start || k == OPT_COUNT) { s_scr = s_from; s_t = 2; s_sel = s_from == F_TITLE ? 3 + (s_goslot >= 0) : g_game.kind == G_TEST ? 2 : 4; break; }
        if ((k < 0 && !n->dx) || s_sel >= opts()) break;
        if (s_sel == OPT_KEYS) { if (k >= 0) { s_scr = F_KEYS; s_t = 0; } break; }
        int *v = &g_opt[s_sel], d = n->dx < 0 ? -1 : 1, low = s_sel == OPT_PIXEL;
        if (MAX[s_sel] == 100) *v = k >= 0 && *v >= 100 ? 0 : lim(*v + d * 10, 0, 100);
        else { *v += d; if (*v > MAX[s_sel]) *v = low; if (*v < low) *v = MAX[s_sel]; }
        return C_OPTIONS; }
    case F_FAILED:
        if (s_t < 1 || (k = menu(n, 3)) < 0) break;
        if (k == 0) { s_scr = F_NONE; return C_PLAY; }
        if (k == 1) { front_open(F_SLOTS); s_saving = false; }
        if (k == 2) front_open(F_TITLE);
        break;
    case F_DONE:
        if (!(n->ok || n->start) || s_t < .6f) break;
        if (g_game.kind == G_CAMPAIGN) { front_open(F_WORLD); break; }
        g_game.carry = 0; memset(g_game.m, 0, sizeof g_game.m); s_page = g_game.kind == G_TRAINING ? 4 : s_page & 3; front_open(listpage()); if (s_scr == F_BUILD) s_sel = GB_PLAY;
        break;
    case F_OUTRO:
        if (n->back) front_open(F_TITLE);
        else if ((n->ok || n->start) && s_t > .5f) { s_t = 0; if (++s_outpage > s_pages) front_open(F_TITLE); }
        break;
    case F_SLOTS: {
        bool world = s_from == F_WORLD;                         /* from the world map the same page saves, loads and leaves */
        if (n->back || n->start) { if (world) front_open(F_WORLD); else { s_scr = s_from; s_t = 2; s_sel = 0; } break; }
        if ((k = menu(n, 6 + world * 2)) < 0) break;
        if (k == 6) { s_saving = !s_saving; s_sel = 1; hint(s_saving ? "Wähle einen Platz zum Speichern" : "Wähle einen Platz zum Laden"); }
        else if (k == 7) front_open(F_TITLE);
        else if (s_saving) {
            if (!k) hint("Hier speichert das Spiel von selbst");
            else if (front_save(w, k, s_from == F_PAUSE)) { slotread(k, &s_slot[k]); hint("Gespeichert"); }
            else hint("Speichern ist fehlgeschlagen");
        } else if (!s_slot[k].on) hint("Dieser Platz ist leer");
        else if (!front_load(w, k)) hint("Dieser Stand ist beschädigt");
        else if (s_head.packed) { s_scr = F_NONE; return s_head.world == sizeof(World) * 16 + WORLDV ? C_LOADED : C_PLAY; }        /* from another version of the program: the mission starts over */
        else front_open(F_WORLD);
        break; }
    }
    return C_NONE;
}

/* ---------------------------------------------------------------- drawing */
static void bars(int dim)                                       /* the picture is 640 wide: its left part stays at the left, its right rim at the right, between them it is dark */
{
    for (int y = 0; y < s_h; y++) for (int x = 0; x < s_w; x++) {
        const int k = x >= s_w - 60 ? x - s_w + 640 : x < 580 ? x : 579; const uint32_t q = s_bars.p[y % 42 % s_bars.h * s_bars.w + (k < s_bars.w ? k : s_bars.w - 1)];
        if (q >> 24) s_c[y * s_w + x] = shade(q, dim);
    }
}
static void items(const char *const *t, int n, int y, int step) { for (int i = 0; i < n; i++) { mid(&s_mid, t[i], s_w / 2, y + i * step, CHROME, i == s_sel ? 256 : 96); hot(s_w / 2 - 190, y + i * step - 2, 380, step, H_PICK, i); } }
enum { FOOT = 20, REPORT = 102 + FOOT };                          /* heights of the line at the bottom, and of the panel with a report above it */
static void foot(const char *t)                                  /* in the largest letters that fit */
{
    const int k = width(&s_low, t) < s_w - 16 ? 0 : width(TWICE, t) < s_w - 8 ? 1 : 2;
    fill(0, s_h - FOOT, s_w, FOOT, 0, 170); mid(k == 0 ? &s_low : k == 1 ? TWICE : TINY, t, s_w / 2, s_h - (k == 0 ? 18 : k == 1 ? 16 : 13), SOFT, 256);
}
static void squeezed(const Font *f, const char *t, int x, int y, int w, const uint16_t *pal)        /* a line pressed together to this width */
{
    const int n = width(f, t), h = f->h + 8;
    if (n <= w || n + 8 > s_w || x < 0 || x + w > s_w) { put(f, t, x, y, pal, 256); return; }
    static uint32_t keep[CWMAX * 64], line[CWMAX * 64];
    for (int j = 0; j < h && j < 64 && y - 6 + j < s_h; j++) { memcpy(keep + j * CWMAX, s_c + (y - 6 + j) * s_w, (size_t)s_w * 4); memset(s_c + (y - 6 + j) * s_w, 0, (size_t)s_w * 4); }
    put(f, t, 0, y, pal, 256); if (s_nplace) { s_place[s_nplace - 1].x = x; s_place[s_nplace - 1].w = w; }
    for (int j = 0; j < h && j < 64 && y - 6 + j < s_h; j++) {
        uint32_t *row = s_c + (y - 6 + j) * s_w;
        memcpy(line, row, (size_t)s_w * 4); memcpy(row, keep + j * CWMAX, (size_t)s_w * 4);
        for (int i = 0; i < w; i++) {                           /* average of the points that fall together */
            const float a = (float)i * n / w, b = (float)(i + 1) * n / w; float sum[3] = { 0 }, all = 0;
            for (int k = (int)a; k < b && k < s_w; k++) { const float part = fminf(b, k + 1) - fmaxf(a, k); if (line[k] >> 24) { for (int q = 0; q < 3; q++) sum[q] += (line[k] >> q * 8 & 255) * part; all += part; } }
            if (all <= 0) continue;
            const float cover = all / (b - a); uint32_t v = 0;
            for (int q = 0; q < 3; q++) v |= (uint32_t)(sum[q] / all * cover + (row[x + i] >> q * 8 & 255) * (1 - cover)) << q * 8;
            row[x + i] = v | 0xFF000000u;
        }
    }
}
static void itemname(int id, char *o, size_t size)
{
    const uint8_t *t = item(id); char a[40], b[40];
    o[0] = 0;
    if (!t) return;
    latin(t + 2, 13, a); latin(t + 18, 13, b);
    size_t n = strlen(a);
    if (n && a[n - 1] == '-') a[n - 1] = 0;
    snprintf(o, size, n && a[n - 1] == 0 ? "%s%s" : *b ? "%s %s" : "%s", a, b);
}
static void bar(const char *t, int v, int max, int x, int y, bool big) { const int a = big ? 70 : 48, h = big ? 12 : 6; put(big ? TWICE : TINY, t, x, y, SOFT, 256); fill(x + a, y, 110, h, 0x342301, 255); fill(x + a, y, lim(v * 110 / max, 2, 110), h, 0xFFDFCC, 255); }
/* The team page as on the Amiga: 640 x 512 points of an interlaced picture. The strip of faces is stored with half as many columns, so every one of them is two points wide. */
static void team(void)
{
    char t[200], u[90];
    const bool side = s_w >= 790;                               /* room for the equipment beside the original page */
    const int x0 = side ? lim((s_w - 850) / 2, 0, 999) : (s_w - 640) / 2, low = s_h >= 470 ? 204 : 186, sh = lim(s_h - 22 - low, 100, 226), top = (s_h - 22 - low - sh) / 2, hx = x0 + 64, y = top + sh + 6;
    for (int X = 0; X < s_w; X++) {
        int rel = (int)floorf((X - hx + roundf(s_roll * 160)) / 2), sx = 120 + (rel % 960 + 960) % 960;       /* twelve faces, round and round */
        for (int j = top < 0 ? -top : 0; j < sh && top + j < s_h; j++) { uint32_t q = s_strip.p[j * s_strip.w + sx]; if (q >> 24) s_c[(top + j) * s_w + X] = X >= hx && X < hx + 160 ? q : shade(q, 105); }
    }
    for (int Y = y + 4; Y < y + low - 4 && Y < s_h; Y++) for (int X = 0; X < s_w; X++) {                             /* the blue bars, only as far as they glow in the original */
        int bx = X - x0; if (bx < 0) bx = 0; if (bx >= 330) break;
        uint32_t q = s_bars.p[((Y - y - 4) % s_bars.h) * s_bars.w + bx]; if (q >> 24) s_c[Y * s_w + X] = q;
    }
    fill(0, y, s_w, 2, 0xFFFFFF, 255);
    for (int i = -1; i <= 5; i++) hot(hx + i * 160, top, 160, sh, i && s_n < 4 ? H_STEP : H_OK, i);
    const uint8_t *c = data_char(s_cur, g_lang);
    const int pitch = low > 190 ? 40 : 36, tw = 412;
    for (int i = 0; i < 4; i++) { char v[80]; latin(c + i * 33, 32, v); const int n = width(&s_wide, v); squeezed(&s_wide, v, x0 + 42, y + 8 + i * pitch + (i > 1 ? pitch / 3 : 0), n > tw ? tw : n, CHROME); }
    const int gx = side ? x0 + 610 : s_w - 178, rows0 = side ? y + 6 : top + sh - 124;
    int rows = 0;
    if (!side) fill(gx - 8, rows0 - 6, 186, 130, 0, 190);
    bar("Kraft", r16(c + 182), 330, gx, rows0, side); bar("Geschick", r16(c + 184), 220, gx, rows0 + (side ? 16 : 12), side);
    for (int i = -1; i < 9; i++) {                              /* what he or she brings along */
        int id = i < 0 ? c[192] : c[196 + i * 4], many = 1; bool again = false;
        if (!id) continue;
        for (int k = -1; k < i; k++) again |= (k < 0 ? c[192] : c[196 + k * 4]) == id;
        if (again) continue;
        for (int k = i + 1; k < 9; k++) many += c[196 + k * 4] == id;
        itemname(id, u, sizeof u);
        if (many > 1) snprintf(t, sizeof t, "%d x %s", many, u); else snprintf(t, sizeof t, "%s", u);
        Font f = side ? *TWICE : *TINY;
        if (side && gx + width(&f, t) > s_w - 2) f.wide = 1;    /* long names: as high as the others, but narrow */
        put(&f, t, gx, rows0 + (side ? 38 + rows * 15 : 30 + rows * 9), i < 0 ? GOLD : SOFT, 256); rows++;
    }
    const int step = low > 190 ? 96 : 88;
    for (int i = 0; i < 4; i++) {
        const int X = x0 + 458 + (i & 1) * 80, Y = y + 8 + (i >> 1) * step;
        if (i < s_n) blit(&s_small[1 + g_game.team[i]], X, Y, 256); else { fill(X, Y, 62, 78, 0x442222, 255); fill(X, Y, 62, 2, 0xAA8888, 255); fill(X, Y, 2, 78, 0xCCAAAA, 255); }
        if (g_players > 1) {
            char v[8]; snprintf(v, sizeof v, "P%d", g_own[i] ? g_own[i] : 1);
            box(X - 2, Y - 2, 68, 84, PBOX[g_own[i]]); if (i == s_n) box(X - 4, Y - 4, 72, 88, 0xFFFFFF);
            fill(X + 1, Y + 59, 26, 20, 0, 190); put(&s_low, v, X + 3, Y + 61, PINK[g_own[i]], 256);
        } else if (i == s_n) box(X - 2, Y - 2, 66, 82, 0x66CCFF);
        hot(X - 4, Y - 4, 76, step, s_n < 4 || i == 3 ? H_UNDO : H_OK, 0);
    }
}
static void players(const World *w)                             /* who plays whom: four characters, every player with a pointer of his or her own */
{
    const int y = s_h / 2 - 86; char v[40]; (void)w;
    mid(&s_mid, "Wer spielt wen?", s_w / 2, s_h / 2 - 172, CHROME, 256);
    for (int c = 0; c < 4; c++) {
        const int x = s_w / 2 - 300 + c * 152, o = g_own[c]; const bool out = gone(c) || (s_from == F_PAUSE && w->ch[c].dead); char nm[16];
        hot(x, y, 144, 176, H_WHO, c);
        fill(x, y, 144, 176, 0x140C06, 225); box(x, y, 144, 176, out ? 0x404060 : PBOX[o]); if (o && !out) box(x + 1, y + 1, 142, 174, PBOX[o]);
        blit(&s_small[1 + g_game.team[c]], x + 40, y + 8, out ? 80 : 256);
        data_charname(g_game.team[c], nm, false); mid(&s_low, nm, x + 72, y + 92, WHITE, 256);
        if (out) snprintf(v, sizeof v, "gefallen"); else if (o && g_here[o]) snprintf(v, sizeof v, tr("Spieler %d"), o); else snprintf(v, sizeof v, "Begleiter");
        mid(&s_low, v, x + 72, y + 111, out ? GOLD : o && g_here[o] ? PINK[o] : BLUE, 256);
        for (int p = 1, k = 0; p < 5; p++) if (g_here[p]) { if (s_whocur[p] == c) { int X = x + 3 + k * 35; fill(X, y + 140, 33, 22, PBOX[p], 256); snprintf(v, sizeof v, "P%d", p); put(&s_low, v, X + 5, y + 143, BLACK, 256); for (int i = 0; i < 6; i++) fill(X + 10 + i, y + 134 + (5 - i), 12 - 2 * i, 1, PBOX[p], 256); } k++; }
    }
}
static void netrow(int y)                                       /* the host: shall others be able to come in from their own machines? */
{
    const bool open = net_mode() == NET_HOST; char r[120];
    if (g_me != 1) return;
    fill(s_w / 2 - 300, y, 600, 26, 0x1A1008, 220); box(s_w / 2 - 300, y, 600, 26, open ? 0x66CCFF : 0x604838); hot(s_w / 2 - 300, y, 600, 26, H_NET, 0);
    if (open) snprintf(r, sizeof r, tr("Im Netzwerk offen unter %s, verbunden: %d"), net_address(), net_guests()); else snprintf(r, sizeof r, "%s", tr("Auch Spieler von anderen Geräten hereinlassen"));
    mid(&s_low, r, s_w / 2, y + 5, open ? GOLD : BLUE, 256);
    if (net_meets()) {
        const char *c = net_code(); const bool has_ = *c != 0, bad = net_worldfail(); char q[150]; y += 30;
        fill(s_w / 2 - 300, y, 600, 26, 0x1A1008, 220); box(s_w / 2 - 300, y, 600, 26, has_ ? 0x66CCFF : 0x604838); hot(s_w / 2 - 300, y, 600, 26, H_INET, 0);
        if (has_) snprintf(q, sizeof q, tr("Internet-Code: %.3s %.3s"), c, c + 3); else if (net_worldly() && !bad) snprintf(q, sizeof q, "%s", tr(net_note()));
        else { snprintf(r, sizeof r, "%s", tr(bad ? net_note() : "Auch übers Internet, mit einem Code")); if (g_touch && !s_padhint) snprintf(q, sizeof q, "%s", r); else snprintf(q, sizeof q, "%s: %s", s_padhint ? "X" : tr("Rücktaste"), r); }
        mid(&s_low, q, s_w / 2, y + 5, has_ ? GOLD : BLUE, 256);
        if (has_ && s_note <= 0) { mid(&s_low, "Dort: Neues Spiel starten, Im Netzwerk mitspielen, Internet-Code.", s_w / 2, y + 34, BLUE, 200); return; }
    }
    if (s_note <= 0 && open && net_barred()) mid(&s_low, "macOS sperrt es: Datenschutz & Sicherheit, Lokales Netzwerk.", s_w / 2, y + 34, GOLD, 256);
    else if (s_note <= 0) mid(&s_low, open ? "Am anderen Gerät: Neues Spiel starten, Im Netzwerk mitspielen." : *net_note() ? net_note() : "Weitere Spieler: mit einem Controller oder übers Netzwerk.", s_w / 2, y + 34, BLUE, 200);
}
static void joining(void)                                       /* everybody presses A once */
{
    const int y = s_h / 2 - 60, v_ = vacancy(); char v[40];
    mid(&s_mid, "Wer spielt mit?", s_w / 2, s_h / 2 - 160, CHROME, 256);
    for (int p = 1; p <= g_players; p++) {
        const int x = s_w / 2 - g_players * 76 + (p - 1) * 152 + 4; const bool in = p == 1 || g_here[p], next = p == v_;
        fill(x, y, 144, 100, 0x140C06, 225); box(x, y, 144, 100, in || next ? PBOX[p] : 0x604838); if (in) box(x + 1, y + 1, 142, 98, PBOX[p]);
        snprintf(v, sizeof v, tr("Spieler %d"), p); mid(&s_low, v, x + 72, y + 20, PINK[p], in || next ? 256 : 110);
        mid(&s_low, in ? p == g_me && g_me != 1 ? "das bist du" : "ist dabei" : next ? net_mode() == NET_HOST || g_me != 1 ? "kommt noch" : "A drücken" : "wartet", x + 72, y + 48, in ? WHITE : next && fmodf(s_t, 1) < .6f ? GOLD : BLUE, 256);
    }
    if (g_me == 1) netrow(y + 122);
}
static void panel(int y)                                        /* as wide as the window, like bars() */
{
    fill(0, y - 3, s_w, s_h - y + 3, 0, 255);
    for (int j = y < 0 ? -y : 0; j < s_panel.h * 2 && y + j < s_h; j++) for (int x = 0; x < s_w; x++) s_c[(y + j) * s_w + x] = s_panel.p[j / 2 * s_panel.w + (x >= s_w - 60 ? x - s_w + 640 : x < 580 ? x : 579)];
}
static void report(int n, int y)                                /* the panel with the report of a place */
{
    int x = (s_w - 640) / 2;
    panel(y);
    if (!n) return;
    place(n); coded(&s_low, s_rec + 10, 250, x, y, 640, WHITE);
    if (n == 13) return;
    char t[80]; snprintf(t, sizeof t, "%s%s", tr(g_game.seen[n] ? "RAUM KOMPROMITTIERT" : "RAUM NICHT KOMPROMITTIERT"), n != g_game.place && !linked(g_game.place, n) ? tr(" - AUSSER REICHWEITE") : "");
    mid(TWICE, t, s_w / 2, y + 78, g_game.seen[n] ? BLUE : GOLD, 256);
}
static void placename(const Slotinfo *q, char *o, size_t size)
{
    const int kind = q->kind, n = q->place;
    o[0] = 0;
    if (kind == G_BUILD) { GenSet g; if (gen_decode(q->code, &g)) snprintf(o, size, "%s", tr(gen_value(&g, GS_PLACE))); return; }
    if (kind != G_CAMPAIGN) { for (int a = 0; a < 5; a++) for (int b = 0; b < 6; b++) if (LIST[a].e[b].name && LIST[a].e[b].map == n) snprintf(o, size, "%s", tr(LIST[a].e[b].name)); return; }
    place(n);
    for (int k = 61; k < 190; k++) if (s_rec[k] >= 'A' && s_rec[k] <= 'Z') { int m = 0; char u[200]; while (m < 64 && s_rec[k + m] >= 32 && s_rec[k + m] < 240 && s_rec[k + m] != '~') m++; latin(s_rec + k, m, u); char *d = strstr(u, ". "); snprintf(o, size, "%.80s", d ? d + 2 : u); return; }
}
static void slots(void)
{
    static const char *const K[5] = { "Test", "Operation", "Kurz-Action", "Training", "Kartenbaukasten" };
    bool world = s_from == F_WORLD;
    int x = s_w / 2 - 300, y0 = lim((s_h - FOOT - 54 - 6 * 43 - world * 44) / 2, 0, 999);
    char t[120], nm[90];
    mid(&s_mid, s_saving ? "Spiel speichern" : "Spiel laden", s_w / 2, y0 + 2, CHROME, 256);
    for (int i = 0; i < 6 + world * 2; i++) {
        bool on = i == s_sel;
        if (i >= 6) {
            int y = y0 + 50 + 6 * 43 + (i - 6) * 22; hot(x, y, 600, 22, H_PICK, i);
            fill(x, y, 600, 20, on ? 0x6A4420 : 0x1A1008, 220); put(&s_low, i == 7 ? "Zum Hauptmenü" : s_saving ? "Stattdessen laden" : "Stattdessen speichern", x + 8, y + 2, on ? WHITE : BLUE, 256);
            continue;
        }
        int y = y0 + 50 + i * 43; const Slotinfo *q = &s_slot[i]; hot(x, y, 600, 43, H_PICK, i);
        fill(x, y, 600, 40, on ? 0x6A4420 : 0x1A1008, 220);
        if (on) box(x, y, 600, 40, 0xFFDFCC);
        snprintf(t, sizeof t, tr(i ? "Platz %d" : "Automatisch%.0d"), i); put(&s_low, t, x + 8, y + 3, on ? WHITE : BLUE, 256);
        if (!q->on) { put(&s_low, "leer", x + 150, y + 3, BLUE, 160); continue; }
        placename(q, nm, sizeof nm); if (q->kind == G_BUILD) snprintf(t, sizeof t, "%s", nm); else snprintf(t, sizeof t, "%s%s", tr(K[lim(q->kind, 0, 4)]), q->inside ? tr(", im Einsatz") : "");
        put(&s_low, t, x + 150, y + 3, WHITE, 256); put(&s_low, q->kind == G_BUILD ? q->code : nm, x + 150, y + 21, GOLD, 256);          /* a built map: its place and its code */
        snprintf(t, sizeof t, tr("Einsätze: %d"), q->missions); put(&s_low, t, x + 8, y + 21, BLUE, 256);
        for (int k = 0; k < 4; k++) for (int b = 0; b < 36; b++) for (int a = 0; a < 48; a++) {
            const Img *g = &s_small[1 + q->team[k]]; int X = x + 396 + k * 50 + a, Y = y + 2 + b;
            if (X < s_w && Y >= 0 && Y < s_h) s_c[Y * s_w + X] = shade(g->p[(6 + b) * g->w + 8 + a], q->dead[k] ? 70 : 256);
        }
    }
}
static void options(void)
{
    static const char *const N[OPT_COUNT + 1] = { "Ansicht", "Pixelgröße", "Fadenkreuz", "Fadenkreuzfarbe", "Effekte", "Sprache", "Lautstärke Effekte", "Lautstärke Musik", "Klangbild", "Stereo", "Monster", "Eigenbeschuss", "Automatisch nachladen", "Schaden bei Stürzen", "Wasserschaden an der Ausrüstung", "Tasten auf dem Bildschirm", "Zurück" },
        *const V[OPT_COUNT][4] = { { "Vier gleich große", "Eine groß, drei klein", "Vollbild, drei klein", "Vollbild, nur eine" }, { 0 }, { "Punkt", "Kleines Kreuz", "Größeres Kreuz" }, { "Weiß", "Grün", "Rot" }, { "aus", "an" }, { "English", "Deutsch" }, { 0 }, { 0 }, { "Amiga 500, warm", "Amiga 1200, hell" },
            { "Wie am Amiga", "Weich, für Kopfhörer" }, { "Wie im Original", "Leicht, ein Viertel Schaden", "Friedlich" }, { "aus", "an, wie im Original" }, { "aus, wie im Original", "an" }, { "Wie im Original", "Modern, erst ab zwei Blöcken", "Keiner" }, { "Wie im Original", "Halb so viel", "Keiner" }, { "anordnen ..." } };
    const int rows = opts() + 1, pitch = lim((s_h - FOOT - 46) / rows, 18, 30), x = s_w / 2 - 290, y0 = lim((s_h - FOOT - 46 - rows * pitch) / 2, 0, 999);       /* as airy as the window allows */
    char t[80];
    mid(&s_mid, "Optionen", s_w / 2, y0, CHROME, 256);
    for (int i = 0; i < rows; i++) {
        bool on = i == s_sel; int y = y0 + 44 + i * pitch;
        fill(x, y, 580, pitch - 2, on ? 0x6A4420 : 0x1A1008, 220); hot(x, y, 580, pitch, H_PICK, i);
        if (on) box(x, y, 580, pitch - 2, 0xFFDFCC);
        put(&s_low, N[i == rows - 1 ? OPT_COUNT : i], x + 10, y + (pitch - 17) / 2, on ? WHITE : BLUE, 256);
        if (i == rows - 1) continue;
        if (V[i][0]) snprintf(t, sizeof t, "%s", tr(V[i][g_opt[i]])); else snprintf(t, sizeof t, i == OPT_PIXEL ? "%d" : "%d %%", g_opt[i]);
        right(&s_low, t, x + 570, y + (pitch - 17) / 2, GOLD, 256);
    }
}
static void centred(const Img *g, int W, int H, int room)        /* a picture as large as it fits, in whole numbers */
{
    int m = lim(W / g->w < room / g->h ? W / g->w : room / g->h, 1, 16); Panel p = { g->w, g->h, (uint8_t *)g->p };
    if (g->p) gfx_panel(0, &p, floorf((W - g->w * m) / 2.f), floorf((room - g->h * m) / 2.f), m, W, H);
}
static void worldmap(int W, int H, float s)                       /* as large as possible, gliding with the cross */
{
    static uint32_t map[480 * 384];
    int room = H - (int)(REPORT * s), m = lim((W + 479) / 480, 1, 12);
    while (m > 1 && 384 * m > room * 2) m--;
    float vw = (float)W / m, vh = (float)room / m;
    float tx = vw >= 480 ? 240 : fmaxf(vw / 2, fminf(480 - vw / 2, s_cx)), ty = vh >= 384 ? 192 : fmaxf(vh / 2, fminf(384 - vh / 2, s_cy));
    if (s_t < .05f) { s_sx = tx; s_sy = ty; }
    s_sx += (tx - s_sx) * .12f; s_sy += (ty - s_sy) * .12f;
    memcpy(map, s_map.p, sizeof map);
    #define DOT(X, Y, C) do { int x_ = (X), y_ = (Y); if (x_ >= 0 && y_ >= 0 && x_ < 480 && y_ < 384) map[y_ * 480 + x_] = (C); } while (0)
    float blink = .5f + .5f * sinf(s_t * 5);
    for (int q = 1; q <= 21; q++) {
        if (!known(q)) continue;
        bool here = q == g_game.place, near_ = linked(g_game.place, q), seen = g_game.seen[q];
        uint32_t c = here ? (blink > .5f ? 0xFFFFFFFFu : 0xFF40C0FFu) : seen ? 0xFFB09060u : near_ ? 0xFF50E070u : 0xFF303030u;
        for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) DOT(px(q) + x, py(q) + y, c);
        if (near_ && !seen) for (int a = 0; a < 48; a++) if ((a + (int)(s_t * 12)) % 6 < 3) DOT(px(q) + (int)roundf(cosf(a * .1309f) * 9), py(q) + (int)roundf(sinf(a * .1309f) * 9), 0xFF50E070u);
        if (here) for (int a = 0; a < 96; a++) DOT(px(q) + (int)roundf(cosf(a * .0654f) * (6 + blink * 8)), py(q) + (int)roundf(sinf(a * .0654f) * (6 + blink * 8)), 0xFFFFFFFFu);
    }
    for (int k = 5; k < 12; k++) { DOT((int)s_cx + k, (int)s_cy, 0xFFFFFFFFu); DOT((int)s_cx - k, (int)s_cy, 0xFFFFFFFFu); DOT((int)s_cx, (int)s_cy + k, 0xFFFFFFFFu); DOT((int)s_cx, (int)s_cy - k, 0xFFFFFFFFu); }
    Panel p = { 480, 384, (uint8_t *)map };
    s_mapx = floorf(W / 2.f - s_sx * m); s_mapy = floorf(room / 2.f - s_sy * m); s_mapm = m; s_mapbottom = room;
    gfx_panel(0, &p, s_mapx, s_mapy, m, W, H);
}
static void ending(void)
{
    int n = s_outro.p ? (int)(r32(s_outro.p) / 4) : 0, k = s_outpage > 0 && s_outpage <= s_pages ? s_page4[s_outpage - 1] : -1, rows = 0, z = 0; uint8_t line[200]; char nm[16];
    if (k < 0 || k >= n) return;
    blit(&s_small[1 + k], s_w / 2 - 32, 18, 256); data_charname(k, nm, true); mid(&s_low, nm, s_w / 2, 100, GOLD, 256);
    size_t a = r32(s_outro.p + k * 4), b = k + 1 < n ? r32(s_outro.p + (k + 1) * 4) : s_outro.n;
    char row[700] = "", u[220], both[700];                      /* broken anew, so that it stays inside the picture */
    #define FLUSH() do { if (*row) { mid(&s_low, row, s_w / 2, 126 + rows++ * 18, WHITE, 256); *row = 0; } } while (0)
    for (size_t i = a; i <= b && i <= s_outro.n; i++) {
        int c = i < b ? s_outro.p[i] : 0;
        if (c > 32 && c < 240) { if (z < 99) line[z++] = (uint8_t)(c >= 'a' && c <= 'z' ? c - 32 : c == 129 ? 154 : c == 132 ? 142 : c == 148 ? 153 : c); continue; }
        if (z) {
            latin(line, z, u); z = 0;
            snprintf(both, sizeof both, *row ? "%.470s %s" : "%.470s%s", row, u);
            if (width(&s_low, both) > 440) { FLUSH(); snprintf(row, sizeof row, "%s", u); } else snprintf(row, sizeof row, "%s", both);
        }
        if (c == 251 || c == 255) i += 4; else if (c >= 246 && c <= 248) i++; else if (c == 254 && i + 1 < b && s_outro.p[i + 1] == 254) { FLUSH(); rows++; }
    }
    FLUSH();
}
static void results(const World *w, int cy)
{
    char t[200], nm[16]; int first = -1;
    mid(&s_mid, g_game.kind == G_CAMPAIGN ? "Einsatz beendet" : "Missionsziel erfüllt", s_w / 2, cy - 165, CHROME, 256);
    for (int i = 0; i < 4; i++) {
        const Char *c = &w->ch[i]; int x = s_w / 2 - 300 + i * 152, y = cy - 108; bool lost = c->dead && !c->exited;
        if (c->exited && (first < 0 || c->experience > w->ch[first].experience)) first = i;
        fill(x, y, 144, 190, 0x140C06, 225); box(x, y, 144, 190, c->exited ? 0x9BCDDF : 0x404060);
        blit(&s_small[1 + g_game.team[i]], x + 40, y + 8, lost ? 90 : 256);
        data_charname(g_game.team[i], nm, false); mid(&s_low, nm, x + 72, y + 92, WHITE, 256);
        mid(&s_low, c->exited ? "entkommen" : lost ? "gefallen" : "im Einsatz", x + 72, y + 110, lost ? GOLD : BLUE, 256);
        if (!lost) { snprintf(t, sizeof t, tr("Leben %d"), c->fitness * 100 / 65535); mid(&s_low, t, x + 72, y + 131, BLUE, 256); }
        snprintf(t, sizeof t, tr("Abschüsse %d"), c->kills); mid(&s_low, t, x + 72, y + 149, BLUE, 256);
        snprintf(t, sizeof t, tr("Erfahrung %d"), c->experience); mid(&s_low, t, x + 72, y + 167, BLUE, 256);
    }
    if (g_game.kind == G_CAMPAIGN || first < 0) return;
    data_charname(g_game.team[first], nm, true); snprintf(t, sizeof t, tr("T.B.S. gratuliert %s und bedauert die weniger erfolgreichen ..."), nm); mid(&s_low, t, s_w / 2, cy + 96, GOLD, 256);
}
static const Font *headline(int w)                              /* the letters for the names of places: the wide ones if every name fits */
{
    for (int p = 0; p < PLACES; p++) if (width(&s_wide, GEN_PLACES[p / 3][p % 3]) > w) return &s_mid;
    return &s_wide;
}
static int s_viewat[4];                                         /* where the map lies on the page (tests) */
static void builder(void)                                       /* on the left the sliders, on the right what one gets: the place, its mission, and the map from above */
{
    static const uint32_t COL[GP_START + 1] = { 0, 0x221A16, 0x5A6470, 0x98A4B0, 0xA0602C, 0xD09050, 0x2C8CD8, 0x70B8C8, 0x2E8A3A, 0xFFFFFF };
    static const struct { uint8_t kind, also; const char *t; } KEY[] = { { GP_START, GP_START, "Start" }, { GP_STAIR, GP_STAIR, "Treppe" }, { GP_DOOR, GP_DOOR, "Tür" }, { GP_WATER, GP_HIGHWATER, "Wasser" }, { GP_TREE, GP_TREE, "Baum" } };      /* what the colours mean, as far as they are to be seen */
    enum { HEAD = 24, NAME = 46, STEP = 18, KEYS = 5, SQUARE = 10 };
    const int rows = GB_ROWS, room = s_h - FOOT - 10, pitch = lim((room - HEAD - 4) / rows, 18, 32), high = HEAD + rows * pitch + 4, y0 = lim((room - high) / 2, 0, 999) + 4;
    const int all = lim(s_w - 28, 612, 900), left = all < 760 ? 268 : 340, x = (s_w - all) / 2, rx = x + left + 16, rw = all - left - 16;
    char t[80]; GenSet g; int text = 0, there = 0, keyw = 0, keysum = 0; bool see[KEYS];
    put(&s_low, "Kartenbaukasten", x + 2, y0, SOFT, 256);
    for (int i = 0; i < rows; i++) {
        const bool on = i == s_sel; const int y = y0 + HEAD + i * pitch + (i >= GEN_SLIDERS) * 4, ty = y + (pitch - 17) / 2;
        const char *name = i < GEN_SLIDERS ? GEN_NAMES[ROW[i]] : i == GB_CODE ? "Code" : i == GB_DICE ? "Würfeln" : i == GB_ALL ? "Alles würfeln" : i == GB_KEEP ? "Merken" : i == GB_LIST ? t : "Spielen",
            *value = i < GEN_SLIDERS ? gen_value(&s_gs, ROW[i]) : i == GB_CODE ? front_gencode() : i == GB_DICE ? "gleicher Ort" : i == GB_ALL ? "anderer Ort" : "";
        snprintf(t, sizeof t, tr("Gemerkte Karten (%d)"), s_nkept);
        fill(x, y, left, pitch - 2, i == GB_PLAY ? on ? 0x7A5424 : 0x2A1A0C : on ? 0x6A4420 : 0x1A1008, 220); hot(x, y, left, pitch, H_PICK, i);
        if (on) box(x, y, left, pitch - 2, 0xFFDFCC);
        put(&s_low, name, x + 10, ty, on ? WHITE : i == GB_PLAY ? GOLD : BLUE, 256); if (*value) right(&s_low, value, x + left - 10, ty, i > GB_CODE ? SOFT : GOLD, 256);
    }
    for (int p = 0; p < PLACES; p++) { g = s_gs; g.v[GS_ENV] = (uint8_t)(p / 3); g.v[GS_PLACE] = (uint8_t)(p % 3); const int n = lines(&s_low, gen_brief(&g), 0, 0, rw, STEP, NULL, false); if (n > text) text = n; }      /* room for the longest one, so that the map stays where it is */
    squeezed(headline(rw), gen_value(&s_gs, GS_PLACE), rx, y0 - 4, rw, CHROME);
    lines(&s_low, gen_brief(&s_gs), rx, y0 + NAME, even(&s_low, gen_brief(&s_gs), rw), STEP, WHITE, false);
    for (int k = 0; k < KEYS; k++) { see[k] = false; for (int i = 0; i < 23 * 23; i++) see[k] |= s_view[i] == KEY[k].kind || s_view[i] == KEY[k].also; const int n = width(&s_low, KEY[k].t) + SQUARE + 4; if (n > keyw) keyw = n; if (see[k]) { there++; keysum += n; } }
    const int top = y0 + NAME + text * STEP + 8, bottom = y0 + high - 2, beside = lim(lim(rw - 78, 0, bottom - top - 8) / 23, 5, 18), under = lim(lim(rw - 8, 0, bottom - top - 8 - 22) / 23, 5, 18);        /* the meaning of the colours stands where it costs the map least */
    const bool side_ = beside >= under && rw - beside * 23 - 16 >= keyw; const int cell = side_ ? beside : under, side = cell * 23, mx = rx + 4 + (side_ ? 0 : (rw - 8 - side) / 2), my = top + 4;
    fill(mx - 4, my - 4, side + 8, side + 8, 0x0C0804, 240); box(mx - 4, my - 4, side + 8, side + 8, 0x604838);
    s_viewat[0] = mx; s_viewat[1] = my; s_viewat[2] = side; s_viewat[3] = bottom;
    if (!s_gsok) { mid(&s_low, "Karte ließ sich nicht bauen", mx + side / 2, my + side / 2 - 8, GOLD, 256); return; }
    for (int y = 0; y < 23; y++) for (int x_ = 0; x_ < 23; x_++) { const int k = s_view[y * 23 + x_]; if (k && k <= GP_START) fill(mx + x_ * cell, my + y * cell, cell - 1, cell - 1, COL[k], 255); }
    const int gap = there > 1 ? lim((rw - keysum) / (there - 1), 4, 16) : 0; int kx = side_ ? mx + side + 12 : rx + (rw - keysum - gap * (there - 1)) / 2, ky = side_ ? my : my + side + 8;
    for (int k = 0; k < KEYS; k++) {
        if (!see[k]) continue;
        fill(kx, ky + 1, SQUARE, SQUARE, COL[KEY[k].kind], 255); const int e = put(&s_low, KEY[k].t, kx + SQUARE + 4, ky, SOFT, 256);
        if (side_) ky += STEP + 3; else kx = e + gap;
    }
}
static void codepad(bool pad)                                    /* typing a code with a controller or a finger */
{
    const int cy = s_h / 2; const size_t z = strlen(s_gin);
    mid(&s_mid, "Code eingeben", s_w / 2, cy - 180, CHROME, 200);
    for (int i = 0; i < 10; i++) {
        const int x = s_w / 2 - 230 + i * 44 + (i > 4) * 20; char d[2] = { i < (int)z ? s_gin[i] : 0, 0 };
        fill(x, cy - 124, 38, 34, 0x1A1008, 230); box(x, cy - 124, 38, 34, i == (int)z ? 0xFFDFCC : 0x604838);
        if (*d) mid(&s_low, d, x + 19, cy - 115, GOLD, 256); else if (i == (int)z && fmodf(s_t, 1) < .5f) mid(&s_low, "_", x + 19, cy - 115, WHITE, 256);
        if (i == 4) mid(&s_low, "-", x + 48, cy - 115, SOFT, 256);
    }
    for (int k = 0; k < 32; k++) {
        const int x = s_w / 2 - 280 + k % 8 * 70, y = cy - 66 + k / 8 * 44; const bool on = k == s_sel && !(g_touch && !pad); char d[12];
        if (k == 31) snprintf(d, sizeof d, "%s", tr("löschen")); else { d[0] = GENABC[k]; d[1] = 0; }
        const Font *f = k == 31 && width(&s_low, d) > 56 ? TWICE : &s_low;            /* the word has to fit on the key */
        fill(x, y, 64, 38, on ? 0x6A4420 : 0x1A1008, 225); box(x, y, 64, 38, on ? 0xFFDFCC : 0x604838); mid(f, d, x + 32, y + (38 - f->h * f->tall) / 2, on ? WHITE : SOFT, 256); hot(x, y, 64, 38, H_PICK, k);
    }
    mid(&s_low, "Zehn Zeichen, ohne 0, O, 1, I und L.", s_w / 2, cy + 116, BLUE, 256);
}
static void keptlist(void)
{
    const int rows = lim((s_h - FOOT - 70) / 26, 3, 14), first = lim(s_sel - rows / 2, 0, s_nkept > rows ? s_nkept - rows : 0), x = s_w / 2 - 290, y0 = lim((s_h - FOOT - 50 - rows * 26) / 2, 0, 999);
    mid(&s_mid, "Gemerkte Karten", s_w / 2, y0, CHROME, 256);
    for (int i = first; i < s_nkept && i < first + rows; i++) {
        const bool on = i == s_sel; const int y = y0 + 48 + (i - first) * 26;
        fill(x, y, 500, 24, on ? 0x6A4420 : 0x1A1008, 220); if (on) box(x, y, 500, 24, 0xFFDFCC); hot(x, y, 500, 26, H_PICK, i);
        put(&s_low, s_kept[i].name, x + 10, y + 4, on ? WHITE : BLUE, 256); right(&s_low, s_kept[i].code, x + 490, y + 4, GOLD, 256);
        fill(x + 506, y, 74, 24, 0x1A1008, 220); box(x + 506, y, 74, 24, 0x604838); mid(&s_low, "löschen", x + 543, y + 4, SOFT, 256); hot(x + 506, y, 74, 26, H_DEL, i);
    }
}
static void genbrief(int cy)                                     /* a built map has no report of the original: the place, what is to be done there, and how it was set */
{
    char c[GEN_CODE]; const char *brief = gen_brief(&g_genset), *name = gen_value(&g_genset, GS_PLACE);
    const int w = even(&s_low, brief, 560), n = lines(&s_low, brief, 0, 0, w, 20, NULL, false), high = 60 + n * 20 + 38 + 100, x = s_w / 2 - 320, y = cy - high / 2 - 8;
    bars(100); fill(x, y, 640, high, 0x140C06, 225); box(x, y, 640, high, 0x9BCDDF);
    const Font *f = headline(600); mid(f, name, s_w / 2, y + 8, CHROME, 256);
    lines(&s_low, brief, s_w / 2 - w / 2, y + 60, w, 20, WHITE, true);
    mid(&s_low, "Findet den Ausgang. Alle müssen hinaus.", s_w / 2, y + 60 + n * 20 + 8, GOLD, 256);
    gen_encode(&g_genset, c); fill(x + 20, y + 60 + n * 20 + 34, 600, 1, 0x604838, 255);
    for (int i = 0; i < GEN_SLIDERS; i++) {                      /* smaller, for those who want to know: every slider but the place, and the code */
        const int k = i == GEN_SLIDERS - 1 ? -1 : ROW[i + (i > 0)], X = x + 80 + i % 4 * 160, Y = y + 60 + n * 20 + 42 + i / 4 * 44;
        mid(TWICE, k < 0 ? "Code" : GEN_NAMES[k], X, Y, BLUE, 200); mid(&s_low, k < 0 ? c : gen_value(&g_genset, k), X, Y + 17, SOFT, 256);
    }
}
void front_draw(const World *w, int W, int H, bool pad)
{
    static const char *const TITLE[6] = { "Weiterspielen", "Neues Spiel starten", "Spiel laden", "Testgelände", "Optionen", "Beenden" }, *const PLAYERS[4] = { "Ein Spieler", "Zwei Spieler", "Drei Spieler", "Vier Spieler" }, *const KIND[5] = { "Vollständige Operation", "Kurz-Action-Spiel", "Training", "Kartenbaukasten", "Im Netzwerk mitspielen" },
        *const PAUSE[9] = { "Weiterspielen", "Steuerung", "Spiel speichern", "Spiel laden", "Optionen", "Wer spielt wen?", "Nochmals versuchen", "Einsatz abbrechen", "Hauptmenü" }, *const SHORT[4] = { "Weiterspielen", "Steuerung", "Optionen", "Hauptmenü" },
        *const AGAIN[3] = { "Nochmals versuchen", "Spiel laden", "Hauptmenü" };
    const char *OK = pad ? "A" : tr(g_touch ? "Tippen" : "Enter"), *BACK = pad ? "B" : tr(g_touch ? "Zurück-Geste" : "Esc");
    s_padhint = pad; float s = fminf(W / 640.f, H / 440.f); const int scr = s_scr;                 /* whole numbers, except in small windows */
    s = s >= 2 ? fminf(floorf(s), 12) : fmaxf(s, 1);
    char t[200] = "";
    s = fmaxf(s, fmaxf((float)W / CWMAX, (float)H / CHMAX));
    s_w = (int)(W / s + .01f); s_h = (int)(H / s + .01f); s_s = s; s_ox = (int)(W - s_w * s) / 2; s_oy = (int)(H - s_h * s) / 2; s_nhot = 0;
    int cy = s_h / 2;
    memset(s_c, 0, (size_t)s_w * s_h * 4); s_nsaid = 0; *s_said = 0; s_nplace = 0;
    if (!front_behind() && !(scr == F_SLOTS && s_from == F_PAUSE)) fill(0, 0, s_w, s_h, 0, 255);
    else fill(0, 0, s_w, s_h, 0x100804, scr == F_PAUSE ? 170 : scr == F_OPTIONS ? 90 : scr == F_KEYS ? 120 : scr == F_WHO ? 150 : 235);
    switch (scr) {
    case F_TITLE: {
        static const char WORD[] = "()2%$ '5.3";                /* HIRED GUNS: the letters sit on the places of the signs */
        const int sw = width(&s_wide, "Super"), tx = (s_w - sw - 10 - width(&s_big, WORD)) / 2;        /* the original logo has no P: "Super" stands before it in the letters of the team page */
        bars(256); put(&s_wide, "Super", tx, cy - 152, CHROME, 256); put(&s_big, WORD, tx + sw + 10, cy - 168, CHROME, 256);
        mid(&s_low, "Ein DMA-Design-Spiel von Scott Johnston, 1993 Psygnosis", s_w / 2, cy - 98, SOFT, 256);
        if (s_goslot < 0) items(TITLE + 1, 5, cy - 70, 44); else items(TITLE, 6, cy - 76, 40);
        if (s_goslot >= 0 && !s_sel) { char nm[90]; placename(&s_go, nm, sizeof nm); snprintf(t, sizeof t, tr("%s: weiter mit %s%s%s"), OK, tr(s_go.kind == G_CAMPAIGN ? "der Operation" : s_go.kind == G_ACTION ? "der Kurz-Action" : s_go.kind == G_BUILD ? "dem Kartenbaukasten" : "dem Training"), *nm ? ", " : "", nm); }
        else snprintf(t, sizeof t, tr("%s: auswählen"), OK);
        break; }
    case F_KIND: bars(150); mid(&s_mid, "Spielart auswählen", s_w / 2, cy - 160, CHROME, 200); items(KIND, 5, cy - 92, 44); snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK); break;
    case F_LIST: {
        const char *T[6]; int c = listed(s_page);
        for (int i = 0; i < c; i++) T[i] = LIST[s_page].e[i].name;
        bars(150); mid(&s_mid, LIST[s_page].title, s_w / 2, cy - 172, CHROME, 200); items(T, c, cy - 112, 44);
        snprintf(t, sizeof t, tr(s_page < 4 ? g_touch && !pad ? "%s: auswählen     zur Seite wischen: nächste Liste     %s: zurück" : "%s: auswählen     links, rechts: nächste Liste     %s: zurück" : "%s: auswählen     %s: zurück"), OK, BACK);
        break; }
    case F_PLAYERS: bars(150); mid(&s_mid, "Wieviel Mitspieler?", s_w / 2, cy - 160, CHROME, 200); items(PLAYERS, 4, cy - 80, 46); snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK); break;
    case F_JOIN: bars(130); joining(); if (g_me == 1) snprintf(t, sizeof t, tr("Controller: A drücken     %s: Netzwerk     %s: zurück"), pad ? "Y" : g_touch ? tr("Antippen") : tr("Leertaste"), BACK); break;
    case F_WHO: if (s_from != F_PAUSE) bars(110); players(w); netrow(s_h / 2 + 104); if (g_me == 1) snprintf(t, sizeof t, tr("links, rechts: Figur     %s: nehmen, freigeben     %s: Netzwerk     %s: fertig"), OK, pad ? "Y" : g_touch ? tr("Antippen") : tr("Leertaste"), BACK); else snprintf(t, sizeof t, tr("links, rechts: Figur     %s: nehmen, freigeben"), OK); break;
    case F_TEAM:
        team();
        const int now_ = front_turn(), then = s_n < 3 ? g_own[s_n + 1] ? g_own[s_n + 1] : 1 : 0; bool net = false;
        for (int p = 1; p < 5; p++) net |= g_away[p];
        if (now_ && g_here[now_] && g_away[now_]) snprintf(t, sizeof t, tr(then == g_me ? "Spieler %d wählt gerade Figur %d, danach bist du dran" : "Spieler %d wählt gerade Figur %d"), now_, s_n + 1);
        else if (now_ && now_ == g_me && net) snprintf(t, sizeof t, tr("Du bist dran, Figur %d     %s: nehmen     %s: letzte Wahl löschen"), s_n + 1, g_touch && !pad ? tr("helles Bild antippen") : OK, g_touch && !pad ? tr("Team antippen") : BACK);
        else if (s_n < 4 && g_players > 1) snprintf(t, sizeof t, tr("Spieler %d wählt Figur %d     %s: nehmen     %s: letzte Wahl löschen"), front_turn(), s_n + 1, front_turn() == g_me ? OK : "A", front_turn() == g_me ? BACK : "B");
        else if (s_n == 4 && g_me != 1) snprintf(t, sizeof t, "%s", tr("Das Team ist komplett, Spieler 1 macht weiter."));
        else if (s_n < 4 && g_touch && !pad) snprintf(t, sizeof t, "%s", tr("Helles Bild antippen: ins Team     andere: blättern     Team antippen: letzte Wahl löschen"));
        else if (s_n < 4) snprintf(t, sizeof t, tr("%s: ins Team     links, rechts: blättern     %s: letzte Wahl löschen     %s: Stammteam"), OK, BACK, pad ? "Y" : tr("Leertaste"));
        else snprintf(t, sizeof t, tr("Dein Team ist komplett - %s: weiter     %s: letzte Wahl löschen"), OK, BACK);
        break;
    case F_WORLD: case F_ASK:
        worldmap(W, H, s);
        memset(s_c, 0, (size_t)s_w * s_h * 4);
        report(scr == F_ASK ? g_game.dest : s_cur, s_h - REPORT);
        if (scr == F_ASK) {
            fill(s_w / 2 - 290, cy - 100, 580, 104, 0x120A04, 235); box(s_w / 2 - 290, cy - 100, 580, 104, 0x9B7979);
            mid(&s_low, "*** SYSTEMMELDUNG ***", s_w / 2, cy - 93, GOLD, 256); mid(&s_low, "Hier warst du schon, willst du weiter forschen?", s_w / 2, cy - 71, WHITE, 256);
            mid(&s_low, "Ja, die Gegend erforschen.", s_w / 2, cy - 43, s_sel ? BLUE : WHITE, 256); mid(&s_low, "Nein, nur hinbewegen.", s_w / 2, cy - 20, s_sel ? WHITE : BLUE, 256);
            hot(s_w / 2 - 290, cy - 48, 580, 25, H_PICK, 0); hot(s_w / 2 - 290, cy - 23, 580, 26, H_PICK, 1);
            snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK);
        } else {
            if (g_me != 1) snprintf(t, sizeof t, "%s", tr("Spieler 1 sucht den nächsten Ort aus."));
            else if (g_touch && !pad) snprintf(t, sizeof t, tr("Antippen: wählen, nochmals: hingehen   %s: Menü"), BACK);
            else snprintf(t, sizeof t, tr("%s: hingehen   %s: Ort wählen   %s: speichern, Menü"), OK, tr(pad ? "Stick" : "Pfeile"), BACK);
        }
        break;
    case F_BRIEF: {
        if (g_game.dest == GEN_MAP) {
            genbrief(cy);
            if (g_touch && !pad) snprintf(t, sizeof t, tr("%s: Einsatz beginnen     %s: zurück"), OK, BACK); else snprintf(t, sizeof t, tr("%s: Einsatz beginnen     %s: wer spielt wen     %s: zurück"), OK, pad ? "X" : tr("Rücktaste"), BACK);
            break;
        }
        int no = g_game.dest ? rec(g_game.dest)[527] : 0;
        if (no != s_picno) {
            char f[40]; Blob b;
            snprintf(f, sizeof f, "Static/Static%02d.pic", no); free(s_pic.p); memset(&s_pic, 0, sizeof s_pic); s_picno = no;
            if (no && data_file(f, &b)) { uint16_t pal[16]; if (b.n >= 48032) { palette(b.p + 48000, 16, pal); s_pic = planar(b.p, b.n, 0, 40, 200, 6, 8000, pal, true, false); } free(b.p); }
        }
        if (s_pic.p) { centred(&s_pic, W, H, H - (int)(REPORT * s)); memset(s_c, 0, (size_t)s_w * s_h * 4); }
        place(g_game.dest);
        if (s_pic.p) { panel(s_h - REPORT); coded(&s_low, s_rec + 260, 264, (s_w - 640) / 2, s_h - REPORT, 640, WHITE); }
        else { bars(100); fill(s_w / 2 - 320, cy - 80, 640, 140, 0x140C06, 225); box(s_w / 2 - 320, cy - 80, 640, 140, 0x9BCDDF); coded(&s_low, s_rec + 260, 264, (s_w - 640) / 2, cy - 64, 640, WHITE); }      /* short missions have no picture */
        if (g_touch && !pad) snprintf(t, sizeof t, tr("%s: Einsatz beginnen     %s: zurück"), OK, BACK);          /* fingers find "who plays whom" in the pause */
        else snprintf(t, sizeof t, tr("%s: Einsatz beginnen     %s: wer spielt wen     %s: zurück"), OK, pad ? "X" : tr("Rücktaste"), BACK);
        break; }
    case F_PAUSE:
        mid(&s_low, "*** PAUSE ***", s_w / 2, cy - 196, GOLD, 256);
        if (g_game.kind == G_TEST) items(SHORT, 4, cy - 90, 46); else items(PAUSE, 9, cy - 164, 37);
        break;
    case F_FAILED:
        centred(&s_dead, W, H, H); memset(s_c, 0, (size_t)s_w * s_h * 4);
        if (s_late) mid(&s_low, "Missionszeit abgelaufen.", s_w / 2, 6, GOLD, 256);
        if (s_t > 1) { fill(s_w / 2 - 170, 24, 340, 144, 0, 110); items(AGAIN, 3, 30, 44); }
        break;
    case F_NET: {
        const NetGame *g; const int c = net_games(&g), far_ = net_meets(), y0 = cy - 60; char r[120];
        bars(130); mid(&s_mid, "Im Netzwerk mitspielen", s_w / 2, cy - 172, CHROME, 200);
        mid(&s_low, "Das andere Gerät muss sein Spiel zuerst im Netzwerk öffnen.", s_w / 2, cy - 112, SOFT, 256);
        for (int i = 0; i < c + far_ + 1; i++) {
            const int y = y0 + i * 30; const bool on = i == s_sel;
            if (i < c) snprintf(r, sizeof r, tr("Beitreten: %s  (%s)"), g[i].name, g[i].addr);
            else if (far_ && i == c) snprintf(r, sizeof r, "%s", tr("Mit einem Internet-Code beitreten"));
            else snprintf(r, sizeof r, tr("Beitreten über Adresse: %s%s"), s_ip, on && fmodf(s_t, 1) < .5f ? "_" : "");
            fill(s_w / 2 - 290, y, 580, 26, on ? 0x6A4420 : 0x1A1008, 220); if (on) box(s_w / 2 - 290, y, 580, 26, 0xFFDFCC);
            put(&s_low, r, s_w / 2 - 280, y + 5, on ? WHITE : BLUE, 256); hot(s_w / 2 - 290, y, 580, 30, H_PICK, i);
        }
        if (net_barred()) { mid(&s_low, "macOS lässt das Spiel nicht ins Netzwerk: Systemeinstellungen,", s_w / 2, y0 + (c + far_ + 1) * 30 + 12, GOLD, 256); mid(&s_low, "Datenschutz & Sicherheit, Lokales Netzwerk: Spiel einschalten.", s_w / 2, y0 + (c + far_ + 1) * 30 + 32, GOLD, 256); }
        else if (*net_note()) mid(&s_low, net_note(), s_w / 2, y0 + (c + far_ + 1) * 30 + 12, GOLD, 256);
        else if (!c) mid(&s_low, "Im Heimnetz ist noch kein offenes Spiel zu sehen.", s_w / 2, y0 + (c + far_ + 1) * 30 + 12, BLUE, 256);
        snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK);
        break; }
    case F_CODE: {
        bars(130); mid(&s_mid, "Internet-Code eingeben", s_w / 2, cy - 172, CHROME, 200); const size_t z = strlen(s_cin); const bool busy = net_coming();
        for (int i = 0; i < 6; i++) { const int x = s_w / 2 - 138 + i * 44 + (i > 2) * 16; char d[2] = { i < (int)z ? s_cin[i] : 0, 0 }; fill(x, cy - 112, 38, 34, 0x1A1008, 230); box(x, cy - 112, 38, 34, i == (int)z && !busy ? 0xFFDFCC : 0x604838); if (*d) mid(&s_low, d, x + 19, cy - 103, GOLD, 256); else if (i == (int)z && fmodf(s_t, 1) < .5f) mid(&s_low, "_", x + 19, cy - 103, WHITE, 256); }
        for (int k = 0; k < 11 && !busy; k++) { const int x = s_w / 2 - 150 + k % 3 * 102, y = cy - 62 + k / 3 * 44; const bool on = k == s_sel && !(g_touch && !pad); char d[12]; if (k == 9) snprintf(d, sizeof d, "%s", tr("löschen")); else snprintf(d, sizeof d, "%d", k == 10 ? 0 : k + 1);
            fill(x, y, 96, 38, on ? 0x6A4420 : 0x1A1008, 225); box(x, y, 96, 38, on ? 0xFFDFCC : 0x604838); mid(&s_low, d, x + 48, y + 11, on ? WHITE : SOFT, 256); hot(x, y, 96, 38, H_PICK, k); }
        if (*net_note()) mid(&s_low, net_note(), s_w / 2, busy ? cy : cy + 122, GOLD, 256); else mid(&s_low, "Spieler 1 sieht ihn auf der Seite \"Wer spielt mit?\".", s_w / 2, cy + 122, BLUE, 256);
        if (busy) snprintf(t, sizeof t, tr("%s: abbrechen"), BACK); else snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK);
        break; }
    case F_NETWAIT: bars(130); mid(&s_mid, "Verbunden", s_w / 2, cy - 60, CHROME, 256); mid(&s_low, "Es geht los, sobald Spieler 1 so weit ist.", s_w / 2, cy, BLUE, 256); snprintf(t, sizeof t, tr("%s: Verbindung trennen"), BACK); break;
    case F_DONE: bars(110); results(w, cy); snprintf(t, sizeof t, tr("%s: weiter"), OK); break;
    case F_OUTRO: centred(&s_end[s_outpage ? 1 : 0], W, H, H); memset(s_c, 0, (size_t)s_w * s_h * 4); ending(); snprintf(t, sizeof t, tr("%s: weiter"), OK); break;
    case F_KEYS:
        if (s_from != F_PAUSE) bars(90);
        mid(&s_low, "Zieh die Tasten mit dem Finger dorthin, wo du sie haben willst.", s_w / 2, (int)(s_h * .33f), WHITE, 256);
        mid(&s_low, "Liegen zwei aufeinander, springt die Taste zurück.", s_w / 2, (int)(s_h * .375f), SOFT, 256);
        break;
    case F_OPTIONS:
        if (s_from != F_PAUSE) bars(90);
        options(); snprintf(t, sizeof t, tr(g_touch && !pad ? "Antippen: ändern     %s: zurück" : "links, rechts: ändern     %s: zurück"), BACK);
        break;
    case F_BUILD: bars(90); builder(); if (g_touch && !pad) snprintf(t, sizeof t, tr("Antippen: ändern, auswählen     %s: zurück"), BACK); else snprintf(t, sizeof t, tr("links, rechts: ändern   %s: auswählen   %s: würfeln   %s: zurück"), OK, pad ? "Y" : tr("Leertaste"), BACK); break;
    case F_GENCODE: bars(90); codepad(pad); if (g_touch && !pad) snprintf(t, sizeof t, tr("Zeichen antippen     %s: zurück"), BACK); else snprintf(t, sizeof t, tr("Zeichen wählen     %s: setzen     %s: löschen     %s: zurück"), OK, pad ? "X" : tr("Rücktaste"), BACK); break;
    case F_GENLIST: bars(90); keptlist(); if (g_touch && !pad) snprintf(t, sizeof t, tr("Antippen: übernehmen     %s: zurück"), BACK); else snprintf(t, sizeof t, tr("%s: übernehmen     %s: löschen     %s: zurück"), OK, pad ? "X" : tr("Rücktaste"), BACK); break;
    case F_SLOTS: if (s_from != F_PAUSE) bars(90); slots(); snprintf(t, sizeof t, tr("%s: auswählen     %s: zurück"), OK, BACK); break;
    }
    if (!g_me && scr != F_WHO) snprintf(t, sizeof t, "%s", tr("Zu spät. Im Einsatz bekommst du eine freie Figur."));
    else if (g_me != 1 && (scr == F_ASK || scr == F_BRIEF || scr == F_DONE || scr == F_OUTRO || scr == F_FAILED)) snprintf(t, sizeof t, "%s", tr("Spieler 1 macht weiter."));
    if (*t) foot(t);
    if (s_note > 0) { int n = width(&s_low, s_msg) + 24; fill(s_w / 2 - n / 2, s_h - 96, n, 24, 0x2A1A0A, 240); box(s_w / 2 - n / 2, s_h - 96, n, 24, 0x66CCFF); mid(&s_low, s_msg, s_w / 2, s_h - 91, GOLD, 256); }
    Panel p = { s_w, s_h, (uint8_t *)s_c };
    gfx_panel(1, &p, floorf((W - s_w * s) / 2.f), floorf((H - s_h * s) / 2.f), s, W, H);
}
