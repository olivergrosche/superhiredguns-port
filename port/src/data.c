/* Reads the installed Amiga version of Hired Guns: RNC method 1, the game's own backward packer, maps, view pieces. */
#include "hg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <zlib.h>

char g_err[256];
static char s_dir[512];
#define P3(c) { ((c) >> 8 & 15) * 17, ((c) >> 4 & 15) * 17, ((c) & 15) * 17 }
const uint8_t PAL[32][3] = { P3(0x000),P3(0xEDC),P3(0xA98),P3(0x654),P3(0x432),P3(0x000),P3(0x55C),P3(0x251),P3(0x371),P3(0xF00),P3(0x130),
    P3(0x620),P3(0x841),P3(0x962),P3(0x400),P3(0x300),P3(0x122),P3(0x8BA),P3(0x487),P3(0x255),P3(0x033),P3(0x122),P3(0xD70),P3(0x052),
    P3(0x072),P3(0xB23),P3(0x032),P3(0x444),P3(0x554),P3(0x654),P3(0x333),P3(0x222) };

typedef Blob Buf;
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int r16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }

/* ---------------------------------------------------------------- RNC method 1 */
typedef struct { const uint8_t *d; size_t n, p; uint32_t b; int k; } Bits;
static uint32_t rb(Bits *s, size_t i) { return i < s->n ? s->d[i] : 0; }
static void fill(Bits *s) { while (s->k <= 16) { s->b |= (rb(s, s->p) | rb(s, s->p + 1) << 8) << s->k; s->k += 16; s->p += 2; } }
static uint32_t get(Bits *s, int n) { fill(s); uint32_t v = n ? s->b & (0xFFFFFFFFu >> (32 - n)) : 0; s->b = n < 32 ? s->b >> n : 0; s->k -= n; return v; }
typedef struct { int n; struct { int len, sym; uint32_t code; } e[32]; } Huf;
static void mkhuf(Bits *s, Huf *h)
{
    int n = get(s, 5), len[32]; h->n = 0;
    for (int i = 0; i < n; i++) len[i] = get(s, 4);
    uint32_t code = 0;
    for (int l = 1; l <= 16; l++) {
        for (int i = 0; i < n; i++) if (len[i] == l) {
            uint32_t r = 0; for (int k = 0; k < l; k++) if (code >> k & 1) r |= 1u << (l - 1 - k);
            h->e[h->n].len = l; h->e[h->n].sym = i; h->e[h->n++].code = r; code++;
        }
        code <<= 1;
    }
}
static int sym(Bits *s, const Huf *h)
{
    fill(s);
    for (int i = 0; i < h->n; i++) if ((s->b & ((1u << h->e[i].len) - 1)) == h->e[i].code) {
        get(s, h->e[i].len); int v = h->e[i].sym;
        return v < 2 ? v : (int)(1u << (v - 1) | get(s, v - 1));
    }
    return -1;
}
static uint16_t crc16(const uint8_t *d, size_t n)
{
    uint16_t c = 0;
    while (n--) { c ^= *d++; for (int i = 0; i < 8; i++) c = c & 1 ? c >> 1 ^ 0xA001 : c >> 1; }
    return c;
}
static bool rnc1(const uint8_t *d, size_t n, Buf *o)
{
    if (n < 18 || memcmp(d, "RNC\1", 4)) return false;
    size_t ul = r32(d + 4), pl = r32(d + 8); if (18 + pl > n || ul > 4u << 20) return false;
    Bits s = { d + 18, pl, 0, 0, 0 }; get(&s, 2);
    o->p = malloc(ul + 16); o->n = ul; size_t q = 0; memset(o->p, 0, ul + 16);
    for (int ch = d[17]; ch > 0; ch--) {
        Huf a, b, c; mkhuf(&s, &a); mkhuf(&s, &b); mkhuf(&s, &c);
        for (int k = get(&s, 16); k > 0;) {
            int l = sym(&s, &a); if (l < 0 || q + l > ul) goto bad;
            if (l) { while (s.k >= 16) { s.k -= 16; s.p -= 2; s.b &= (1u << s.k) - 1; } for (int i = 0; i < l; i++) o->p[q++] = rb(&s, s.p++); }
            if (--k) {
                int off = sym(&s, &b) + 1, m = sym(&s, &c) + 2;
                if (off < 1 || (size_t)off > q || q + m > ul) goto bad;
                while (m--) { o->p[q] = o->p[q - off]; q++; }
            }
        }
    }
    if (q == ul && crc16(o->p, ul) == (uint16_t)r16(d + 12)) return true;
bad: free(o->p); o->p = NULL; return false;
}
/* ---------------------------------------------------------------- figures: LZ read backwards, byte 0 = bits in the last byte, byte 1 = xor sum */
typedef struct { const uint8_t *lo, *p; int cur, k, x; } Rev;
static int rbit(Rev *s, int n)
{
    int v = 0;
    while (n--) { if (--s->k == 0) { s->cur = s->p > s->lo ? *--s->p : 0; s->x ^= s->cur; s->k = 8; } v = v << 1 | (s->cur & 1); s->cur >>= 1; }
    return v;
}
static bool figunpack(const uint8_t *d, size_t n, Buf *o)
{
    if (n < 12) return false;
    size_t ul = r32(d + 2), pl = r32(d + 6); if (pl > n || ul > 1u << 20 || pl < 11) return false;
    o->p = calloc(1, ul + 16); o->n = ul; long q = (long)ul;
    Rev s = { d + 10, d + pl, 0, d[0] + 1, d[1] }; s.cur = *--s.p; s.x ^= s.cur;
    while (q > 0) {
        int lit = 0, off = 0, len = 0;
        if (rbit(&s, 1)) {
            int c = rbit(&s, 2);
            if (c < 2) { len = c + 3; off = rbit(&s, c + 9); }
            else if (c == 2) { len = rbit(&s, 8) + 1; off = rbit(&s, 12); }
            else lit = rbit(&s, 8) + 9;
        } else if (rbit(&s, 1)) { len = 2; off = rbit(&s, 8); }
        else lit = rbit(&s, 3) + 1;
        while (lit-- > 0 && q > 0) o->p[--q] = rbit(&s, 8);
        while (len-- > 0 && q > 0) { q--; o->p[q] = q + off + 1 < (long)ul ? o->p[q + off + 1] : 0; }
    }
    if (s.x & 255) { snprintf(g_err, sizeof g_err, "figure checksum %02x", s.x & 255); }
    return true;
}
#ifdef _WIN32
FILE *data_open(const char *p) { return fopen(p, "rb"); }
#else
#include <dirent.h>
#include <strings.h>
FILE *data_open(const char *p)                  /* the Amiga does not care about capital letters, other systems do */
{
    FILE *f = fopen(p, "rb");
    if (f) return f;
    char q[700]; snprintf(q, sizeof q, "%s", p);
    char *name = strrchr(q, '/'), *up; DIR *d; bool got;
    if (!name) return NULL;
    *name = 0; up = strrchr(q, '/');
    d = opendir(q);
    if (!d && up) {                  /* the folder itself */
        *up = 0;
        if ((d = opendir(q))) { for (struct dirent *e; (e = readdir(d));) if (!strcasecmp(e->d_name, up + 1)) { memcpy(up + 1, e->d_name, strlen(up + 1)); break; } closedir(d); }
        *up = '/'; d = opendir(q);
    }
    if (!d) return NULL;
    got = false;
    for (struct dirent *e; !got && (e = readdir(d));) if (!strcasecmp(e->d_name, name + 1)) { memcpy(name + 1, e->d_name, strlen(name + 1)); got = true; }
    closedir(d); *name = '/';
    return got ? fopen(q, "rb") : NULL;
}
#endif
static bool load(const char *name, Buf *o, int mode)
{
    char p[640]; snprintf(p, sizeof p, "%s/%s", s_dir, name);
    FILE *f = data_open(p); if (!f) { snprintf(g_err, sizeof g_err, tr("Datei fehlt: %s"), name); return false; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n + 16); size_t got = fread(d, 1, n, f); fclose(f);
    if (got != (size_t)n) { free(d); return false; }
    if (mode == 1) { bool ok = figunpack(d, n, o); free(d); if (!ok) snprintf(g_err, sizeof g_err, tr("Figur defekt: %s"), name); return ok; }
    if (n > 4 && !memcmp(d, "RNC\1", 4)) { bool ok = rnc1(d, n, o); free(d); if (!ok) snprintf(g_err, sizeof g_err, tr("Datei defekt: %s"), name); return ok; }
    o->p = d; o->n = n; return true;
}

bool data_file(const char *name, Blob *b) { return load(name, b, 0); }
bool data_figure(const char *name, Blob *b) { return load(name, b, 1); }

static int s_maps[64], s_nmaps;
const uint8_t *g_genmap;
static uint8_t s_sky[5][44][3], s_planetc[5][44][3];
Blob g_misc, g_fast, g_chip, g_icons, g_font[2], g_items[2], g_phrase[2], g_chars;
int g_lang = 1, g_team[4] = { 1, 2, 6, 7 };
const uint8_t *item(int id) { return id >= 1 && id <= ITEMS ? g_items[g_lang].p + (id - 1) * ITEMREC : NULL; }
#define s_misc g_misc
const uint8_t *data_char(int id, int lang) { return g_chars.p + ((size_t)(id % 12) + (lang && g_chars.n >= 36 * 272 ? 24 : 0)) * 272; }      /* five blocks: English, French, German, Italian, Spanish */
void data_charname(int id, char *out, bool upper)
{
    const uint8_t *t = data_char(id, 0) + 132;
    int n = 0;
    for (; n < 12 && t[n] && t[n] != '.' && t[n] != ' '; n++) out[n] = (char)(upper && t[n] >= 'a' && t[n] <= 'z' ? t[n] - 32 : t[n]);
    out[n] = 0;
}
bool data_init(const char *dir)
{
    snprintf(s_dir, sizeof s_dir, "%s", dir); s_nmaps = 0;
    for (int i = 1; i < 60; i++) {
        char p[640]; snprintf(p, sizeof p, "%s/Maps/%02d.map", dir, i);
        FILE *f = data_open(p); if (f) { fclose(f); s_maps[s_nmaps++] = i; }
    }
    if (!s_nmaps) { snprintf(g_err, sizeof g_err, tr("Keine Karten in %.200s"), dir); return false; }
    if (!load("Game/Misc.gfx", &s_misc, 0) || !load("Game/GameFast.dat", &g_fast, 0) || !load("Game/GameChip.dat", &g_chip, 0) || !load("Game/Items.gfx", &g_icons, 0) ||
        !load("ChSelect/Characters.dat", &g_chars, 0) || !load("Languages/Phrasebook.eng", &g_phrase[0], 0)) return false;
    if (g_fast.n < 155412 || g_chip.n < 31376 + 7834 || g_misc.n < 110000) { snprintf(g_err, sizeof g_err, "%s", tr("Unbekannte Fassung der Spieldaten")); return false; }
    g_items[0].p = g_fast.p + 103308; g_items[0].n = ITEMS * ITEMREC;                   /* names, weights, guns, ammunition */
    g_font[0].p = g_misc.p + 107756; g_font[0].n = g_misc.n - 107756;
    if (!load("Game/Items.ger", &g_items[1], 0) || g_items[1].n < ITEMS * ITEMREC || !load("Game/Foreign.font", &g_font[1], 0) || !load("Languages/Phrasebook.ger", &g_phrase[1], 0)) { g_items[1] = g_items[0]; g_font[1] = g_font[0]; g_phrase[1] = g_phrase[0]; }
    for (int i = 0; i < ITEMS && g_items[1].p != g_items[0].p; i++) memcpy(g_items[1].p + i * ITEMREC + 254, g_items[0].p + i * ITEMREC + 254, 32);      /* the German record of the broken bottle lacks a byte: it showed a rifle */
    Buf e; if (!load("Hired Guns", &e, 0)) return false;
    static const uint8_t sig[16] = { 1,1,1,1,1,1,1,1, 1,1,1,2,1,1,1,2 };
    for (size_t o = 112; o + 1760 < e.n; o += 2) if (!memcmp(e.p + o, sig, 16)) {
        const uint8_t *b = e.p + o - 112;
        for (int s = 0; s < 5; s++) for (int i = 0; i < 44; i++) for (int k = 0; k < 2; k++) {
            int v = r16(b + k * 880 + (s * 44 + i) * 2); uint8_t *t = k ? s_planetc[s][i] : s_sky[s][i];
            t[0] = (v >> 8 & 15) * 17; t[1] = (v >> 4 & 15) * 17; t[2] = (v & 15) * 17;
        }
        break;
    }
    free(e.p); return true;
}
int data_maps(const int **l) { *l = s_maps; return s_nmaps; }
void data_extra(int num) { for (int i = 0; i < s_nmaps; i++) if (s_maps[i] == num) return; if (s_nmaps < 64) s_maps[s_nmaps++] = num; }

/* ---------------------------------------------------------------- view pieces */
enum { CW = 320, CH = 280, CX = 90, CY = 120 };                 /* canvas with room around the 142x84 window */
typedef struct { uint8_t p[CH][CW]; } Canvas;                   /* 255 = empty */
static void piece(Canvas *c, const uint8_t *g, size_t n, uint32_t o, int pos)
{
    if (!o || o + 32 + pos * 14 > n) return;
    const uint8_t *h = g + o, *b = h + 18 + pos * 14;
    int mask = r16(h + 8), w = r16(b), ht = r16(b + 2), x = r16(b + 4), y = r16(b + 6), ct = r16(b + 8);
    size_t img = o + r32(b + 10); int rbn = w / 8, ps = rbn * ht;
    if (ct == 3 || w <= 0 || ht <= 0 || w > 200 || ht > 200 || img + ps > n) return;
    for (int pass = 0; pass < 2; pass++) {
        bool flip; int yy;
        if (ct == 2) { flip = pass; yy = y + pass * ht; } else if (ct > 3) { flip = pass; yy = y + pass * ct; }
        else { if (pass) break; flip = ct == 1; yy = y; }
        for (int j = 0; j < ht; j++) for (int i = 0; i < w; i++) {
            size_t a = img + (size_t)j * rbn + (i >> 3); int bit = 7 - (i & 7), v = 0;
            #define PL(q) (a + (size_t)(q) * ps < n ? g[a + (size_t)(q) * ps] >> bit & 1 : 0)
            if (mask < 6 && !PL(mask)) continue;
            for (int q = 0; q < 5; q++) { int op = h[12 + q]; if (op == 1) v |= PL(q) << q; else if (op == 3) v |= 1 << q; }
            int Y = CY + yy + (flip ? ht - 1 - j : j), X = CX + x + i;
            if (X >= 0 && Y >= 0 && X < CW && Y < CH) c->p[Y][X] = v;
        }
    }
}
static void canv(Canvas *c, const uint8_t *g, size_t n, uint32_t o, int pos) { memset(c, 255, sizeof *c); piece(c, g, n, o, pos); }
#define AT(c, x, y) (c).p[CY + (y)][CX + (x)]

typedef uint8_t Tile[TEX][TEX];
static void t_front(Tile t, const Canvas *c) { for (int y = 0; y < 80; y++) for (int x = 0; x < 80; x++) t[y][x] = AT(*c, 31 + x, 2 + y); }
/* plane through the cell centre, two cells away: 60 pixels per cell, kept in the upper left 60x60 of the layer */
static void t_mid(Tile t, const Canvas *c) { memset(t, 255, sizeof(Tile)); for (int y = 0; y < 60; y++) for (int x = 0; x < 60; x++) t[y][x] = AT(*c, 41 + x, 12 + y); }
static void t_flat(Tile t, const Canvas *c, bool under)
{
    for (int j = 0; j < 80; j++) for (int i = 0; i < 80; i++) {
        float z = 1.5f + (79.5f - j) / 80.f; int Y = under ? (int)(42 - 60 / z) : (int)(42 + 60 / z - .01f), X = (int)(71 + ((i + .5f) / 80 - .5f) * 120 / z);
        uint8_t v = AT(*c, X, Y); if (v == 255) v = AT(*c, X, Y + (under ? -1 : 1)); if (v == 255) v = AT(*c, X, Y + (under ? 1 : -1));
        t[j][i] = v;
    }
}
static uint32_t s_seed = 1;
static uint32_t rnd(void) { s_seed ^= s_seed << 13; s_seed ^= s_seed >> 17; s_seed ^= s_seed << 5; return s_seed; }
static int cdiff(int a, int b)
{
    if (a == b) return 0;
    if (a == 255 || b == 255) return 60000;
    int d = 0; for (int k = 0; k < 3; k++) { int e = PAL[a & 31][k] - PAL[b & 31][k]; d += e * e; } return d;
}
/* Grass, soil and rubble only exist in perspective. Their pixels are square on screen, so a seamless flat tile is put together
 * from small patches of the original piece (image quilting, wraps around at the edges). */
static void t_quilt(Tile t, const Canvas *c, int y0, int y1)
{
    enum { B = 10, O = 4 };
    bool set[TEX][TEX]; memset(set, 0, sizeof set);
    int cand[4096][2], nc = 0;
    for (int y = y0; y + B + O <= y1; y++) for (int x = 20; x + B + O < 125; x++) {
        bool ok = true;
        for (int j = 0; j < B + O && ok; j++) for (int i = 0; i < B + O; i++) if (AT(*c, x + i, y + j) == 255) { ok = false; break; }
        if (ok && nc < 4096) { cand[nc][0] = x; cand[nc++][1] = y; }
    }
    if (!nc) { t_flat(t, c, false); return; }
    for (int by = 0; by < TEX; by += B) for (int bx = 0; bx < TEX; bx += B) {
        long best = -1; int pick = 0; static long err[4096];
        for (int k = 0; k < nc; k++) {
            long e = 0;
            for (int j = 0; j < B + O; j++) for (int i = 0; i < B + O; i++) {
                int Y = (by + j) % TEX, X = (bx + i) % TEX; if (set[Y][X]) e += cdiff(t[Y][X], AT(*c, cand[k][0] + i, cand[k][1] + j));
            }
            err[k] = e; if (best < 0 || e < best) best = e;
        }
        int m = 0; for (int k = 0; k < nc; k++) if (err[k] <= best + best / 6 + 2000) m++;
        m = rnd() % m; for (int k = 0; k < nc; k++) if (err[k] <= best + best / 6 + 2000 && m-- == 0) { pick = k; break; }
        for (int j = 0; j < B + O; j++) for (int i = 0; i < B + O; i++) {
            int Y = (by + j) % TEX, X = (bx + i) % TEX, v = AT(*c, cand[pick][0] + i, cand[pick][1] + j);
            /* in the overlap keep the old pixel where it fits better towards its own side */
            if (set[Y][X] && ((i < O && (int)(rnd() % O) >= i) || (j < O && (int)(rnd() % O) >= j))) continue;
            t[Y][X] = v; set[Y][X] = true;
        }
    }
}
static void putlayer(Level *L, int l, Tile t)
{
    uint8_t *o = L->layers + (size_t)l * TEX * TEX * 4;
    int s[3] = { 0 }, n = 0;
    for (int y = 0; y < TEX; y++) for (int x = 0; x < TEX; x++) if (t[y][x] != 255) { for (int k = 0; k < 3; k++) s[k] += PAL[t[y][x] & 31][k]; n++; }
    for (int y = 0; y < TEX; y++) for (int x = 0; x < TEX; x++, o += 4) {
        int v = t[y][x];
        for (int k = 0; k < 3; k++) o[k] = v == 255 ? (n ? s[k] / n : 0) : PAL[v & 31][k];
        o[3] = v == 255 ? 0 : 255;
    }
}
static int s_ax, s_ay, s_ah;
static void sprite(Level *L, int id, const Canvas *c)
{
    int x0 = CW, x1 = -1, y0 = CH, y1 = -1;
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) if (c->p[y][x] != 255) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    Sprite *s = &L->spr[id]; memset(s, 0, sizeof *s); if (x1 < 0) return;
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if (s_ax + w + 2 > ATLAS) { s_ax = 1; s_ay += s_ah + 2; s_ah = 0; }
    if (s_ay + h + 2 > ATLAS) return;
    if (h > s_ah) s_ah = h;
    s->x = s_ax; s->y = s_ay; s->w = w; s->h = h;
    s->cw = w / 60.f; s->ch = h / 60.f; s->ox = (x0 - CX - 71) / 60.f; s->oz = (72 - (y1 + 1 - CY)) / 60.f;
    for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) {
        int sx = x0 + x, sy = y0 + y, v = (sx < 0 || sy < 0 || sx >= CW || sy >= CH) ? 255 : c->p[sy][sx];
        uint8_t *o = L->atlas + ((size_t)(s_ay + y) * ATLAS + s_ax + x) * 4;
        if (v != 255) { memcpy(o, PAL[v & 31], 3); o[3] = v == 9 || v == 25 ? 254 : 255; } else o[3] = 0;
    }
    s_ax += w + 2;
}

bool level_load(Level *L, int num)
{
    uint8_t *lay = L->layers, *atl = L->atlas;
    free(L->style_gfx.p); for (int i = 0; i < 4; i++) free(L->fig[i].p);
    memset(L, 0, sizeof *L); L->layers = lay ? lay : malloc((size_t)L_COUNT * TEX * TEX * 4); L->atlas = atl ? atl : malloc(ATLAS * ATLAS * 4);
    memset(L->atlas, 0, ATLAS * ATLAS * 4); s_ax = s_ay = 1; s_ah = 0; s_seed = 12345;
    char nm[64]; Buf m, g; snprintf(nm, sizeof nm, "Maps/%02d.map", num);
    if (num == 99) {                                                                     /* GEN_MAP: built by gen.c from a code */
        if (!g_genmap) { snprintf(g_err, sizeof g_err, "%s", tr("Keine gebaute Karte")); return false; }
        m.n = 157738; m.p = malloc(m.n); memcpy(m.p, g_genmap, m.n);
    } else if (!load(nm, &m, 0)) return false;
    if (m.n != 157738) { snprintf(g_err, sizeof g_err, tr("Karte %d hat %d Bytes"), num, (int)m.n); free(m.p); return false; }
    const uint8_t *b = m.p + 542;
    L->limit = m.p[685]; L->num = num; L->atmos = m.p[529] & 7; L->mons[0] = m.p[530]; L->mons[1] = m.p[531]; L->sky = m.p[532] > 4 ? 0 : m.p[532]; L->style = m.p[533] > 4 ? 0 : m.p[533];
    for (int i = 0; i < CELLS; i++) { L->c[i] = r32(b + 27936 + i * 4); L->c2[i] = r32(b + 27936 + 43240 + i * 4); L->c3[i] = r32(b + 27936 + 86480 + i * 4); }
    memcpy(L->start, b + 128, 12); memcpy(L->horizon, b + 666, 2304); memcpy(L->buttons, b + 8398, 896);
    memcpy(L->lifts, b + 9294, 320); memcpy(L->doors, b + 9616, 384);
    for (int i = 0; i < 50; i++) { uint32_t v = r32(m.p + 3512 + i * 6); if (!v) break; L->trig[L->ntrig] = v / 4; L->trigat[L->ntrig++] = r16(m.p + 3516 + i * 6); }
    memcpy(L->story, m.p + 3816, 4582);
    for (int i = 0; i < 32; i++) { L->blocks[i].cell = (uint16_t)r16(m.p + 10544 + i * 6) / 4; L->blocks[i].look = r32(m.p + 10546 + i * 6); }
    memcpy(L->skyrgb, s_sky[L->sky], sizeof L->skyrgb); memcpy(L->planetrgb, s_planetc[L->sky], sizeof L->planetrgb);
    snprintf(nm, sizeof nm, "Styles/Style%02d.gfx", L->style);
    if (!load(nm, &g, 0)) { free(m.p); return false; }
    uint32_t t[47]; for (int i = 0; i < 47; i++) t[i] = r32(g.p + i * 4);

    static Canvas c; Tile a, w;
    #define CV(e, pos) canv(&c, g.p, g.n, t[e], pos)
    CV(4, 41); t_front(w, &c); putlayer(L, L_WALL, w);
    bool noisy = L->style < 2;
    CV(4, 62); piece(&c, g.p, g.n, t[4], 65);
    if (noisy) t_quilt(a, &c, 66, 84); else t_flat(a, &c, false);
    putlayer(L, L_TOP, a);
    if (!noisy) { CV(4, 16); t_flat(a, &c, true); }
    putlayer(L, L_UNDER, a);
    CV(5, 41); t_front(a, &c); putlayer(L, L_CRATE, a);
    CV(5, 62); t_flat(a, &c, false); putlayer(L, L_CRATETOP, a);
    CV(0, 41); piece(&c, g.p, g.n, t[0], 44);
    if (L->style < 3) t_quilt(a, &c, 60, 84); else t_flat(a, &c, false);
    putlayer(L, L_FLOOR, a);
    CV(2, 41); t_flat(a, &c, false); for (int i = 0; i < 6400; i++) if (((uint8_t *)a)[i] == 255) ((uint8_t *)a)[i] = 3;
    putlayer(L, L_LIFT, a);
    CV(3, 41); memset(a, 255, sizeof a);
    for (int j = 0; j < 80; j++) for (int i = 0; i < 80; i++) { float z = 1.5f + (79.5f - j) / 80.f; a[j][i] = AT(c, (int)(71 + ((i + .5f) / 80 - .5f) * 120 / z), (int)(42 + 60 / z - .01f)); }
    putlayer(L, L_STAIN, a);
    CV(24, 41); t_mid(a, &c); putlayer(L, L_DOOR, a);
    CV(43, 41); t_mid(a, &c); putlayer(L, L_FRAME, a);
    CV(t[20] ? 20 : 4, 41);                                                              /* four steps, every row stretched to full width */
    { Tile q; int r = 0;
      for (int j = 0; j < 84 && r < 80; j++) {
        int x0 = 999, x1 = -1; for (int i = 25; i < 120; i++) if (AT(c, i, j) != 255) { if (i < x0) x0 = i; x1 = i; }
        if (x1 < 0) continue;
        for (int i = 0; i < 80; i++) { q[r][i] = AT(c, x0 + (x1 - x0) * i / 79, j); if (q[r][i] == 255) q[r][i] = 4; }
        r++;
      }
      for (int j = 0; j < 80; j++) memcpy(a[j], q[j * r / 80], 80); }
    putlayer(L, L_STEP, a);
    for (int k = 0; k < 2; k++) { CV(29 + k, 41); memcpy(a, w, sizeof a); for (int y = 0; y < 80; y++) for (int x = 0; x < 80; x++) if (AT(c, 31 + x, 2 + y) != 255) a[y][x] = AT(c, 31 + x, 2 + y); putlayer(L, L_BTN_IN + k, a); }
    for (int k = 0; k < 32; k++) {                                                       /* screens with the map's own 48x40 pictures */
        CV(28, 41); memcpy(a, w, sizeof a);
        for (int y = 0; y < 80; y++) for (int x = 0; x < 80; x++) if (AT(c, 31 + x, 2 + y) != 255) a[y][x] = AT(c, 31 + x, 2 + y);
        const uint8_t *q = b + 10196 + k * 480;
        for (int y = 0; y < 40; y++) for (int x = 0; x < 48; x++) {
            int v = (q[y * 6 + (x >> 3)] >> (7 - (x & 7)) & 1) | (q[240 + y * 6 + (x >> 3)] >> (7 - (x & 7)) & 1) << 1;
            if (v) a[20 + y][17 + x] = v;
        }
        putlayer(L, L_TEXT + k, a);
    }
    CV(8, 41); sprite(L, S_SCENERY, &c);
    CV(11, 41); sprite(L, S_PIPE, &c);
    for (int k = 0; k < 7; k++) { CV(31 + k, 41); sprite(L, S_AUX + k, &c); }
    if (num == 99 && L->style == 4) {                      /* a built spaceport: its eggs hatch, so they look like those of the alien building (here object 0 is the socket of a reactor ring) */
        Buf e; if (!load("Styles/Style03.gfx", &e, 0)) { free(g.p); free(m.p); return false; }
        for (int k = 0; k < 2; k++) { canv(&c, e.p, e.n, r32(e.p + (31 + k) * 4), 41); sprite(L, S_AUX + k, &c); }
        free(e.p);
    }
    canv(&c, s_misc.p, s_misc.n, r32(s_misc.p + 59 * 4), 41); sprite(L, S_AUX + 7, &c);
    if (L->style == 4) { CV(45, 41); sprite(L, S_DEAD, &c); sprite(L, S_DEAD + 1, &c); }        /* a heap of bones */
    for (int k = 0; k < 2; k++) {
        if (L->mons[k] < 1 || L->mons[k] > 19) { if (L->style == 4) for (int d = 0; d < 4; d++) { CV(12 + d, 41); sprite(L, S_MON + k * 4 + d, &c); } continue; }
        Buf f; snprintf(nm, sizeof nm, "MonstersGfx/Monster%02d.gfx", L->mons[k]);
        if (!load(nm, &f, 1)) { free(g.p); free(m.p); return false; }
        uint8_t *z = calloc(1, f.n + 4); memcpy(z + 4, f.p, f.n);
        for (int d = 0; d < 4; d++) { canv(&c, z, f.n + 4, 4 + d * 3556, 41); sprite(L, S_MON + k * 4 + d, &c); }
        canv(&c, z, f.n + 4, 4 + 14224, 41); sprite(L, S_DEAD + k, &c);
        canv(&c, z, f.n + 4, 4 + 16710, 0); sprite(L, S_BITE + k, &c); free(z); free(f.p);                              /* jaws wide open: shown while it attacks */
    }
    for (int k = 0; k < 4; k++) {
        char who[16]; Buf f; snprintf(nm, sizeof nm, "CharactersGfx/%s.gfx", (data_charname(g_team[k], who, false), who));
        if (!load(nm, &f, 1)) { free(g.p); free(m.p); return false; }
        uint8_t *z = calloc(1, f.n + 4); memcpy(z + 4, f.p, f.n);
        for (int d = 0; d < 4; d++) { canv(&c, z, f.n + 4, 4 + d * 3556, 41); sprite(L, S_FIG + k * 4 + d, &c); }
        canv(&c, z, f.n + 4, 4 + 14224, 0); sprite(L, S_FACE + k, &c);
        free(z); L->fig[k] = f;
    }
    { const uint8_t *q = s_misc.p + r32(s_misc.p + 42 * 4); q += r32(q + 28); for (int y = 0; y < 42; y++) for (int x = 0; x < 96; x++) L->planet[y][x] = q[y * 12 + (x >> 3)] >> (7 - (x & 7)) & 1; }
    for (int d = 0; d < 4; d++) { const uint8_t *q = g_fast.p + 143720; canv(&c, q, g_fast.n - 143720, r32(q + (2 + d) * 4), 41); sprite(L, S_SENTRY + d, &c); }          /* sentry on its tripod */
    for (int k = 0; k < 15 + 36; k++) {                                                  /* muzzle flashes 3 kinds x 5 and impacts 4 distances x 9: two bit planes, kept as numbers 1..3 */
        bool fl = k < 15;
        const uint8_t *q = g_chip.p + 31376 + 50 + (fl ? k * 336 : 5040 + (k - 15) * 72);
        memset(&c, 255, sizeof c);
        for (int half = 0; half < (fl ? 2 : 1); half++) for (int y = 0; y < (fl ? 40 : 16); y++) {
            const uint8_t *e = q + half * 168 + 4 + y * 4;
            for (int x = 0; x < 16; x++) { int v = ((e[x >> 3] >> (7 - (x & 7))) & 1) | ((e[2 + (x >> 3)] >> (7 - (x & 7))) & 1) << 1; if (v) c.p[CY + y][CX + half * 16 + x] = v; }
        }
        int id = fl ? S_FLASH + k : S_HIT + k - 15, w0 = fl ? 32 : 16, h0 = fl ? 40 : 16;
        if (s_ax + w0 + 2 > ATLAS) { s_ax = 1; s_ay += s_ah + 2; s_ah = 0; }
        if (h0 > s_ah) s_ah = h0;
        Sprite *s = &L->spr[id]; *s = (Sprite){ s_ax, s_ay, w0, h0, 0, 0, w0 / 60.f, h0 / 60.f };
        for (int y = 0; y < h0; y++) for (int x = 0; x < w0; x++) { int v = c.p[CY + y][CX + x]; uint8_t *o = L->atlas + ((size_t)(s_ay + y) * ATLAS + s_ax + x) * 4; o[0] = v == 255 ? 0 : v * 85; o[1] = o[2] = 0; o[3] = v == 255 ? 0 : 255; }
        s_ax += w0 + 2;
    }
    L->style_gfx = g; free(m.p); return true;
}

bool png_write(const char *path, int w, int h, const uint8_t *rgba, bool flip)
{
    size_t rl = (size_t)w * 3 + 1; uint8_t *raw = malloc(rl * h);
    for (int y = 0; y < h; y++) { uint8_t *o = raw + rl * y; *o++ = 0; const uint8_t *s = rgba + (size_t)(flip ? h - 1 - y : y) * w * 4; for (int x = 0; x < w; x++, s += 4) { *o++ = s[0]; *o++ = s[1]; *o++ = s[2]; } }
    uLongf zl = compressBound(rl * h); uint8_t *z = malloc(zl); compress2(z, &zl, raw, rl * h, 6); free(raw);
    FILE *f = fopen(path, "wb"); if (!f) { free(z); return false; }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ih[13] = { w >> 24, w >> 16, w >> 8, w, h >> 24, h >> 16, h >> 8, h, 8, 2, 0, 0, 0 };
    const struct { const char *t; const uint8_t *d; size_t n; } ck[3] = { { "IHDR", ih, 13 }, { "IDAT", z, zl }, { "IEND", z, 0 } };
    for (int i = 0; i < 3; i++) {
        uint32_t n = ck[i].n; uint8_t l[4] = { n >> 24, n >> 16, n >> 8, n }; fwrite(l, 1, 4, f); fwrite(ck[i].t, 1, 4, f); fwrite(ck[i].d, 1, n, f);
        uint32_t cr = crc32(crc32(0, (const Bytef *)ck[i].t, 4), ck[i].d, n); uint8_t e[4] = { cr >> 24, cr >> 16, cr >> 8, cr }; fwrite(e, 1, 4, f);
    }
    fclose(f); free(z); return true;
}
#ifdef DATATEST
int main(int ac, char **av)
{
    if (!data_init(av[1])) { puts(g_err); return 1; }
    const int *l; int n = data_maps(&l), ok = 0; static Level L;
    for (int i = 0; i < n; i++) { g_err[0] = 0; if (level_load(&L, l[i])) ok++; else printf("map %d: ", l[i]); if (g_err[0]) puts(g_err); }
    printf("maps %d ok %d\n", n, ok);
    level_load(&L, ac > 2 ? atoi(av[2]) : 1);
    int cols = 9, rows = (L_COUNT + cols - 1) / cols, W = cols * 82; uint8_t *o = calloc(W * rows * 82, 4);
    for (int k = 0; k < L_COUNT; k++) for (int y = 0; y < 80; y++) for (int x = 0; x < 80; x++) {
        uint8_t *s = L.layers + (k * 6400 + y * 80 + x) * 4, *d = o + ((k / cols * 82 + y) * W + k % cols * 82 + x) * 4; if (s[3]) memcpy(d, s, 4); else { d[0] = 60; d[2] = 60; } }
    png_write(av[3], W, rows * 82, o, false);
    for (int i = 0; i < ATLAS * ATLAS; i++) if (!L.atlas[i * 4 + 3]) { L.atlas[i * 4] = 60; L.atlas[i * 4 + 1] = 0; L.atlas[i * 4 + 2] = 60; }
    png_write(av[4], ATLAS, 420, L.atlas, false);
    for (int i = 0; i < S_COUNT; i++) printf("%d:%dx%d(%.2f,%.2f) ", i, L.spr[i].w, L.spr[i].h, L.spr[i].ox, L.spr[i].oz);
    puts(""); return 0;
}
#endif
