/* The original windows (view frame, store, DTS automap, stats) and signs, put together pixel by pixel from the game's own graphics.
 * Everything is drawn into a small canvas in original pixels; the renderer enlarges it by a whole number. */
#include "hg.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

enum { NONE = 255, GAMEPAL = 32, WW = 160, WH = 103 };              /* colour 0..31 window palette, +32 palette of the bar at the top */
static const uint16_t GP[32] = { 0x000,0xEDC,0xA98,0x654,0x432,0x000,0xFFF,0x251,0x4F4,0xF44,0x130,0x620,0x841,0x962,0x400,0x300,
    0x122,0x8BA,0x487,0x255,0x033,0x122,0xFF0,0x052,0x072,0xB23,0x100,0x900,0x700,0xFFF,0x300,0x500 };
static uint8_t s_cv[PANELH][PANELW], s_out[PANELW * PANELH * 4];
static int s_w, s_h, s_x0, s_y0, s_x1, s_y1;                        /* canvas and clipping rectangle */
static int r16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void clip(int x0, int y0, int x1, int y1) { s_x0 = x0 < 0 ? 0 : x0; s_y0 = y0 < 0 ? 0 : y0; s_x1 = x1 > s_w ? s_w : x1; s_y1 = y1 > s_h ? s_h : y1; }
static void noclip(void) { clip(0, 0, s_w, s_h); }

/* planar picture; op per plane: 0 keep, 1 copy, 2 clear, 3 set */
static void bob(const uint8_t *img, const uint8_t *end, int w, int h, int mask, const uint8_t *op, bool flip, int x, int y, int pal)
{
    int rb = w / 8, ps = rb * h;
    if (w <= 0 || h <= 0 || w > 320 || h > 256) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int X = x + i, Y = y + (flip ? h - 1 - j : j), bit = 7 - (i & 7);
        const uint8_t *a = img + j * rb + (i >> 3);
        if (X < s_x0 || Y < s_y0 || X >= s_x1 || Y >= s_y1) continue;
        #define PL(q) (a + (q) * ps < end ? a[(q) * ps] >> bit & 1 : 0)
        if (mask < 6 && !PL(mask)) continue;
        int v = s_cv[Y][X] == NONE ? 0 : s_cv[Y][X] & 31;
        for (int q = 0; q < 5; q++) { if (op[q] == 1) v = (v & ~(1 << q)) | PL(q) << q; else if (op[q] == 2) v &= ~(1 << q); else if (op[q] == 3) v |= 1 << q; }
        s_cv[Y][X] = v + pal;
    }
}
static void setop(uint8_t *op, int col) { for (int q = 0; q < 5; q++) op[q] = col >> q & 1 ? 3 : 2; }
/* object with a table of pieces (18 byte header, 14 bytes per piece) */
static void piece(Blob b, uint32_t o, int k, int x, int y, int pal)
{
    if (!o || o + 32 + k * 14 > b.n) return;
    const uint8_t *h = b.p + o, *t = h + 18 + k * 14;
    if (r16(t + 8) == 3) return;
    bob(h + r32(t + 10), b.p + b.n, r16(t), r16(t + 2), r16(h + 8), h + 12, r16(t + 8) == 1, x + r16(t + 4), y + r16(t + 6), pal);
}
static uint32_t misc(int i) { return r32(g_misc.p + i * 4); }
static void sign(int i, int x, int y) { piece(g_misc, misc(i), 0, x, y, 0); }

/* ---------------------------------------------------------------- text with the game font */
/* place of a character in the letters of the game. Its German texts need only the umlauts and the sharp s; the font has them behind the plain letters, in this order */
int win_glyph(int c) { switch (c) { case 129: case 132: break; case 142: c = 140; break; case 148: c = 143; break; case 153: c = 147; break; case 154: c = 148; break; case 225: c = 158; break; default: if (c > 128 && c < 226) c = '?'; } return c - 32; }
static int glyph(int c) { return win_glyph(c); }
static const uint8_t *phrase(int id)
{
    const uint8_t *p = g_phrase[g_lang].p;
    return id >= 1 && id <= r16(p) / 2 ? p + r16(p + (id - 1) * 2) : (const uint8_t *)"";
}
static int textwidth(const uint8_t *t) { const uint8_t *f = g_font[g_lang].p + 20; int n = 0; for (; *t && *t != 245 && *t != 254; t++) if (*t >= 32 && *t <= 240) { int g = glyph(*t); if (g < 130) n += f[g]; } return n; }
static int text(const uint8_t *t, int x, int y, int col, int pal)
{
    const uint8_t *f = g_font[g_lang].p, *gl = f + r32(f), *end = f + g_font[g_lang].n;
    uint8_t op[6];
    setop(op, col);
    for (; *t && *t != 245; t++) {
        if (*t == 247) { t++; x += *t - (textwidth(t + 1) >> 1); continue; }       /* centre on */
        if (*t < 32 || *t > 240) continue;
        int g = glyph(*t);
        if (g < 0 || g >= 130) continue;
        if (*t != 127 && *t != '~') bob(gl + g * 12, end, 16, 6, 0, op, false, x, y, pal);
        x += f[20 + g];
    }
    return x;
}
static int str(const char *s, int x, int y, int col, int pal)      /* UTF-8 umlauts to the character set of the game */
{
    uint8_t b[160];
    int n = 0;
    s = tr(s);
    for (const uint8_t *p = (const uint8_t *)s; *p && n < 158; p++) {
        if (*p == 0xC3 && p[1]) { p++; b[n++] = *p == 0x84 ? 142 : *p == 0x96 ? 153 : *p == 0x9C ? 154 : *p == 0xA4 ? 132 : *p == 0xB6 ? 148 : *p == 0xBC ? 129 : *p == 0x9F ? 225 : '?'; }
        else b[n++] = *p;
    }
    b[n] = 0;
    if (x < 0) x = -x - textwidth(b) / 2;                           /* negative: centred on -x */
    return text(b, x, y, col, pal);
}

/* ---------------------------------------------------------------- items */
static void icon(int id, int x, int y, bool fresh, int key)
{
    const uint8_t *t = item(id);
    if (!t) return;
    const uint8_t *h = g_icons.p, *b = h + 18 + t[255] * 14, *end = h + g_icons.n;
    int w = r16(b), ht = r16(b + 2), m = r16(h + 8), X = x + r16(b + 4), Y = y + r16(b + 6);
    bool fl = r16(b + 8) == 1;
    uint8_t op[6];
    if (r16(b + 8) == 3 || w <= 0 || w > 128) return;
    if (fresh) { setop(op, 1); bob(h + r32(b + 10), end, w, ht, m, op, fl, X - 1, Y, 0); bob(h + r32(b + 10), end, w, ht, m, op, fl, X + 1, Y, 0); bob(h + r32(b + 10), end, w, ht, m, op, fl, X, Y - 1, 0); bob(h + r32(b + 10), end, w, ht, m, op, fl, X, Y + 1, 0); }
    else { setop(op, key ? 5 : 20); bob(h + r32(b + 10), end, w, ht, m, op, fl, X + 2, Y + 2, 0); }
    for (int q = 0; q < 5; q++) op[q] = q < (m >= 1 && m <= 5 ? m : 5) ? 1 : 2;
    bob(h + r32(b + 10), end, w, ht, m, op, fl, X, Y, 0);
}

/* ---------------------------------------------------------------- windows, 160 x 103 pixels at (x, y) */
static void window(int k, int x, int y)
{
    const uint8_t *b = g_fast.p + 58024, *o = b + r32(b + k * 4);
    static const uint8_t COPY[6] = { 1, 1, 1, 1, 1, 0 };
    int w = r16(o + 4), h = r16(o + 6), m = r16(o + 8);
    if (k == 5) { bob(o + r32(o), b + 45284, w, h, m, COPY, false, x, y, 0); return; }
    int X0 = s_x0, Y0 = s_y0, X1 = s_x1, Y1 = s_y1;
    clip(X0, y > Y0 ? y : Y0, X1, y + 11 < Y1 ? y + 11 : Y1); bob(o + r32(o), b + 45284, w, h, m, COPY, false, x, y, GAMEPAL);
    clip(X0, y + 11 > Y0 ? y + 11 : Y0, X1, y + 99 < Y1 ? y + 99 : Y1); bob(o + r32(o), b + 45284, w, h, m, COPY, false, x, y, 0);
    clip(X0, y + 99 > Y0 ? y + 99 : Y0, X1, Y1); bob(o + r32(o), b + 45284, w, h, m, COPY, false, x, y, GAMEPAL);
    s_x0 = X0; s_y0 = Y0; s_x1 = X1; s_y1 = Y1;
}
static void number(int v, int digits, char *o) { for (int i = digits - 1; i >= 0; i--) { o[i] = '0' + v % 10; v /= 10; } o[digits] = 0; }

static void store(const Char *c, int vx, int vy)
{
    clip(vx, vy + 18, vx + 80, vy + 93);
    float sw = c->swapt / .24f;
    for (int r = -4; r <= 4; r++) {
        int s = c->bagpos + r;
        if (!r && s >= 0 && s < BAG && !c->bag[s].id && c->hand.id) { str("LEER", vx + 24, vy + 52, 17, 0); continue; }      /* the empty place takes what is in the hand */
        if (s < 0 || s >= BAG || !c->bag[s].id || (!r && c->swapt > 0 && c->swapdir != 1)) continue;
        icon(c->bag[s].id, vx + 33, vy + 55 + r * 14 + (int)c->scrollpx, c->bag[s].fresh, 0);
    }
    clip(vx + 2, vy + 18, vx + 148, vy + 93);
    if (c->swapt > 0 && c->swapdir != 1) icon(c->bag[c->bagpos].id, vx + 33 + (int)(sw * 83), vy + 55, c->bag[c->bagpos].fresh, 0);
    noclip();
    if (!c->hand.id) return;
    const uint8_t *t = item(c->hand.id);
    icon(c->hand.id, vx + 116 - (c->swapt > 0 && c->swapdir > 0 ? (int)(sw * 83) : 0), vy + 54, c->hand.fresh, 0);
    uint8_t l[4][20];
    for (int k = 0; k < 4; k++) { memcpy(l[k], t + k * 16, 16); l[k][15] = 0; }
    text(l[0], vx + 2, vy + 22, 17, 0); text(l[1], vx + 2, vy + 29, 17, 0);
    if (l[2][2] != '~') {                                           /* "X SHOTS": the number replaces the X */
        if (l[2][2] != 127 && l[2][2] != '*') {
            char n[8];
            int d = l[2][3] == ' ' ? 1 : l[2][4] == ' ' ? 2 : l[2][5] == ' ' ? 3 : 0;
            if (d) { number(d == 1 ? c->hand.ammo % 10 : d == 2 ? c->hand.ammo % 100 : c->hand.ammo, d, n); memcpy(l[2] + 2, n, d); }
        }
        text(l[2], vx + 2, vy + 76, 17, 0);
    }
    if (l[3][2] != '~') {
        if (l[3][2] != 127) { int mx = t[258] << 8 | t[259], p = mx ? (c->hand.dmg << 8) * 100 / mx : 0; char n[8]; number(p > 99 ? 99 : p, 2, n); memcpy(l[3] + 2, n, 2); }
        text(l[3], vx + 2, vy + 83, 17, 0);
    }
    if (c->info) {
        clip(vx + 1, vy + 18, vx + 80, vy + 93); window(5, vx, vy + 18); noclip();
        for (int k = 0; k < 10; k++) { uint8_t b[20]; memcpy(b, t + 64 + k * 19, 19); b[19] = 0; text(b, vx + 1, vy + 20 + k * 7, 1, 0); }
    }
}

/* The DTS map. The original shows 9 x 5 cells around the figure; here it fills the window, can be moved, zoomed and leafed through level by level, and knows what the whole
 * team has seen. Tiles, colours and the arrow are those of the original. */
typedef struct { float x, y, tile, want; int lev; bool held, open; } MapView;    /* middle in cells; size of a cell in screen pixels, now and where it glides to; levels above the own one */
static MapView s_mv[4];
static uint8_t s_tile[64][256], s_arrow[4][256];                    /* colours of the map tiles, 255 = clear */
static uint8_t s_mp[PANELW * PANELH * 4]; static int s_mw, s_mh;
static const uint8_t TEAMCOL[5][3] = { { 224, 216, 200 }, { 215, 160, 48 }, { 73, 184, 208 }, { 120, 184, 60 }, { 200, 96, 168 } };

static void maptiles(World *w)                                      /* draws every tile once into the small canvas and keeps it */
{
    static const uint8_t *have;
    const uint8_t *g = w->L.style_gfx.p, *end = g + w->L.style_gfx.n, *mb = g + r32(g + 47 * 4);
    if (have == g) return;
    have = g; s_w = s_h = 16; noclip();
    for (int k = 0; k < 68; k++) {
        for (int y = 0; y < 16; y++) memset(s_cv[y], NONE, 16);
        if (k < 64) bob(mb + 18 + k * 128, end, 16, 16, r16(mb + 8), mb + 12, false, 0, 0, 0); else { const uint8_t *a = g_misc.p + misc(49) + 18 + (k - 64) * 14; piece(g_misc, misc(49), k - 64, -r16(a + 4), -r16(a + 6), 0); }        /* its own offset belongs to the old window */
        for (int y = 0; y < 16; y++) memcpy((k < 64 ? s_tile[k] : s_arrow[k - 64]) + y * 16, s_cv[y], 16);
    }
}
static int mapcell(const World *w, int who, bool far, int x, int y, int z)       /* number of the tile, 0 = nothing known or nothing there */
{
    if (!in3(x, y, z)) return 0;
    int i = idx3(x, y, z), t;
    uint32_t a = w->L.c[i], b = w->L.c2[i];
    (void)who;
    if (!far && !(b & 0x3C0)) return 0;                             /* bits 6..9: seen by one of the four */
    t = b & 63;
    if (b & 0x400) t = 31;                                          /* something has changed here */
    if (a & 0x100) t = (a & M_BLOCK) == (C_BLOCK | 1u << 11) ? 15 : 23;
    if (!t && z && (w->L.c[i - AREA] & M_BLOCK) == (C_BLOCK | 1u << 11)) t = 63;
    return t;
}
static void mappx(int x, int y, const uint8_t *c, int a)
{
    if (x < 0 || y < 0 || x >= s_mw || y >= s_mh) return;
    uint8_t *o = s_mp + (y * s_mw + x) * 4;
    for (int k = 0; k < 3; k++) o[k] = (uint8_t)(o[k] + (c[k] - o[k]) * a / 256);
}
static void maptext(const char *t, int x, int y, const uint8_t *c, int f)     /* x, y < 0: counted from the right and lower edge; f = size, made smaller if it does not fit */
{
    static const uint8_t DARK[3] = { 0, 0, 0 };
    s_w = 400; s_h = 12; noclip();
    for (int k = 0; k < s_h; k++) memset(s_cv[k], NONE, s_w);
    str(t, 1, 2, 1, 0);
    int n = win_width(t) + 2;
    while (f > 1 && n * f > s_mw - 8) f--;
    if (y < 0) y += s_mh - 11 * f;
    if (x < 0) x += s_mw - n * f;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < s_h * f; j++) for (int i = 0; i < n * f && i / f < s_w; i++) if (s_cv[j / f][i / f] != NONE) { if (pass) mappx(x + i, y + j, c, 256); else for (int q = 0; q < 9; q++) mappx(x + i + q % 3 - 1, y + j + q / 3 - 1, DARK, 150); }
}
static void mapfigure(const Char *c, float sx, float sy, float size, const uint8_t *col, bool own, float bright)
{
    int n = (int)(size + .5f), dir = (int)floorf(remainderf(c->yaw, 6.2831853f) / 1.5707963f + 4.5f) & 3;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        int v = s_arrow[dir][(y * 16 / n) * 16 + x * 16 / n];
        if (v == NONE) continue;
        bool red = PAL[v & 31][0] > 128;                            /* the arrow itself; the rest of its picture is dark */
        mappx((int)(sx - size / 2) + x, (int)(sy - size / 2) + y, own || !red ? PAL[v & 31] : col, (int)((red ? 256 : 120) * bright));
    }
}
bool win_mapstate(int who, float *x, float *y, float *tile, int *lev) { const MapView *v = &s_mv[who]; *x = v->x; *y = v->y; *tile = v->want; *lev = v->lev; return v->open; }
void win_mapmove(World *w, int who, float dx, float dy, float zoom, int level, bool home)          /* dx, dy in screen pixels, zoom = factor */
{
    MapView *v = &s_mv[who];
    if (!v->open || v->tile <= 0) return;
    if (dx || dy) { v->held = true; v->x = fmaxf(0, fminf(MW, v->x + dx / v->tile)); v->y = fmaxf(0, fminf(MW, v->y + dy / v->tile)); }
    if (zoom != 1) v->want *= zoom;
    int z = (int)floorf(w->ch[who].z + .35f);
    if (level && z + v->lev + level >= 0 && z + v->lev + level < MH) v->lev += level;
    if (home) { v->held = false; v->lev = 0; }
}
/* W, H: size of the picture in pixels of its own, each u screen pixels wide */
void win_map(World *w, int who, int W, int H, int u, float dt, const int *player, const char *hint, Panel *out)
{
    static const uint8_t RED[3] = { 240, 32, 24 }, PALE[3] = { 224, 216, 200 }, GREY[3] = { 130, 124, 116 };
    const Char *c = &w->ch[who];
    MapView *v = &s_mv[who];
    bool far = items_has(c, 80), dts = far || items_has(c, 79);
    if (W > PANELW) W = PANELW;
    if (H > PANELH) H = PANELH;
    s_mw = W; s_mh = H; memset(s_mp, 0, (size_t)W * H * 4);
    for (int i = 0; i < W * H; i++) s_mp[i * 4 + 3] = 255;
    *out = (Panel){ W, H, s_mp };
    if (!dts) {                                                     /* no DTS module: the screen stays offline, with noise */
        uint32_t r = (uint32_t)(w->time * 25) * 2654435761u ^ (who + 1) * 0x9E3779B9u;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { if (!(x & 1) && !(y & 1)) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; } int g = (r >> ((x >> 1) + (y >> 1)) % 13 & 1) ? 44 : 12; uint8_t *o = s_mp + (y * W + x) * 4; if ((x & 1) || (y & 1)) { const uint8_t *q = s_mp + ((y & ~1) * W + (x & ~1)) * 4; o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; } else o[0] = o[1] = o[2] = (uint8_t)g; }
        maptext("KEINE DTS-EINHEIT IM GEPÄCK", 6, H / 2 - 6, PALE, 2);
        return;
    }
    maptiles(w);
    float least = H * u / 23.5f < W * u / 23.5f ? H * u / 23.5f : W * u / 23.5f, most = H * u / 4.f;
    if (!v->open) { v->open = true; v->held = false; v->lev = 0; v->x = c->x; v->y = c->y; if (v->want <= 0) v->want = H * u / 9.f; v->tile = v->want; }
    v->want = fmaxf(least, fminf(most, v->want));
    v->tile += (v->want - v->tile) * (1 - expf(-dt * 14));
    if (!v->held) { v->x += (c->x - v->x) * (1 - expf(-dt * 12)); v->y += (c->y - v->y) * (1 - expf(-dt * 12)); }
    int own = (int)floorf(c->z + .35f), z = own + v->lev < 0 ? 0 : own + v->lev >= MH ? MH - 1 : own + v->lev;
    float t = v->tile / u;                                          /* a cell in pixels of this picture */
    static uint8_t here[MW][MW], below[MW][MW];
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { here[y][x] = mapcell(w, who, far, x, y, z); below[y][x] = here[y][x] ? 0 : mapcell(w, who, far, x, y, z - 1); }
    int ss = t < 15 ? 2 : 1;                                        /* made smaller: four samples per pixel */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int r = 0, g = 0, b = 0;
        for (int q = 0; q < ss * ss; q++) {
            float fx = v->x + (x + (q % ss + .5f) / ss - W * .5f) / t, fy = v->y + (y + (q / ss + .5f) / ss - H * .5f) / t;
            int X = (int)floorf(fx), Y = (int)floorf(fy);
            if (X < 0 || Y < 0 || X >= MW || Y >= MW) continue;
            int k = here[Y][X], dim = 256;
            if (!k) { k = below[Y][X]; dim = 70; }                  /* a hole: what lies one level deeper shows through darkly */
            if (!k) continue;
            int p = s_tile[k][(int)((fy - Y) * 16) * 16 + (int)((fx - X) * 16)];
            if (p == NONE) continue;
            r += PAL[p & 31][0] * dim; g += PAL[p & 31][1] * dim; b += PAL[p & 31][2] * dim;
        }
        uint8_t *o = s_mp + (y * W + x) * 4; int d = ss * ss * 256;
        o[0] = (uint8_t)(r / d); o[1] = (uint8_t)(g / d); o[2] = (uint8_t)(b / d);
    }
    #define SX(a) (((a) - v->x) * t + W * .5f)
    #define SY(a) (((a) - v->y) * t + H * .5f)
    int lx = (int)SX(c->x), ly = (int)SY(c->y);                     /* the red lines of the original meet at the figure */
    for (int x = 0; x < W; x++) mappx(x, ly, RED, v->lev ? 60 : 170);
    for (int y = 0; y < H; y++) mappx(lx, y, RED, v->lev ? 60 : 170);
    float size = fmaxf(t, 15);
    for (int pass = 0; pass < 3; pass++) for (int i = 0; i < 4; i++) {        /* the others, then oneself, names on top */
        const Char *f = &w->ch[i];
        if ((pass < 2 && (i == who) != pass) || f->dead || f->exited) continue;
        int dz = (int)floorf(f->z + .35f) - z;
        const uint8_t *col = TEAMCOL[player[i] & 7 ? player[i] : 0];
        if (pass < 2) mapfigure(f, SX(f->x), SY(f->y), dz ? size * .7f : size, col, i == who, dz ? .45f : 1);
        else if (i != who && t >= 24) { char n[40]; snprintf(n, sizeof n, dz > 0 ? "%s +%d" : dz < 0 ? "%s %d" : "%s", f->name, dz); int q = t >= 70 ? 2 : 1; maptext(n, (int)(SX(f->x) - win_width(n) * q * .5f), (int)(SY(f->y) + size * .42f), col, q); }
    }
    char n[60];
    if (v->lev) snprintf(n, sizeof n, tr("EBENE %d   %s%d"), z, v->lev > 0 ? "+" : "", v->lev); else snprintf(n, sizeof n, tr("EBENE %d"), z);
    maptext(n, 5, 3, PALE, W > 300 ? 2 : 1);
    if (v->held || v->lev) maptext(c->name, -5, 3, GREY, W > 300 ? 2 : 1);
    maptext(hint, 5, -3, GREY, 2);
}
static void mapframe(World *w, int who, int cw, int ch)             /* the original window, widened by repeating plain parts like the frame of the view */
{
    static uint8_t src[WH][WW]; static bool have;
    const Char *c = &w->ch[who];
    if (!have) {
        int a = s_w, b = s_h; s_w = WW; s_h = WH; noclip(); for (int y = 0; y < WH; y++) memset(s_cv[y], NONE, WW);
        window(WIN_MAP, 0, 0); for (int y = 0; y < WH; y++) memcpy(src[y], s_cv[y], WW);
        s_w = a; s_h = b; noclip(); have = true;
    }
    for (int y = 0; y < ch; y++) {
        int sy = ch < WH ? y : y < 32 ? y : y >= ch - 71 ? y - ch + WH : 30 + (y - 30) % 4;
        for (int x = 0; x < cw; x++) { int sx = cw < WW ? x : x < 100 ? x : x >= cw - 56 ? x - cw + WW : 100 + (x - 100) % 4; s_cv[y][x] = src[sy][sx]; }
    }
    char n[4];                                                      /* range to the exit */
    static int ex[3]; static int exmap;
    int px = (int)floorf(c->x), py = (int)floorf(c->y), z = (int)floorf(c->z + .35f);
    if (exmap != w->L.num) { exmap = w->L.num; ex[0] = -1; for (int i = 0; i < CELLS; i++) if ((w->L.c[i] & C_BLOCK) && BLK(w->L.c[i]) == B_EXIT) { ex[0] = i % AREA % MW; ex[1] = i % AREA / MW; ex[2] = i / AREA; } }
    if (ex[0] >= 0 && (items_has(c, 79) || items_has(c, 80))) { int d = (int)(2 * sqrtf((ex[0] - px) * (ex[0] - px) + (ex[1] - py) * (ex[1] - py) + (ex[2] - z) * (ex[2] - z))); number(d > 99 ? 99 : d, 2, n); str(n, cw - 16, ch - 51, 9, 0); }
}

static void stats(World *w, int who, int vx, int vy)
{
    const Char *c = &w->ch[who];
    const uint8_t *f = w->L.fig[who].p, *e = f + w->L.fig[who].n, *b = f + 18 + 44 * 14;
    static const struct { int col, x, y; } E[4] = { { 21, 19, 25 }, { 20, 18, 24 }, { 19, 17, 23 }, { -1, 16, 22 } };      /* embossed portrait */
    clip(vx + 2, vy + 14, vx + 158, vy + 98);
    for (int k = 0; k < 4; k++) { uint8_t op[6] = { 1, 1, 1, 1, 2, 0 }; if (E[k].col >= 0) setop(op, E[k].col); bob(f + r32(b + 10), e, r16(b), r16(b + 2), r16(f + 8), op, false, vx + E[k].x, vy + E[k].y, 0); }
    str(c->title, vx + 55, vy + 20, 2, 0);
    text(phrase(246 + (c->sex <= 2 ? c->sex : 2)), vx + 113, vy + 20, 17, 0);
    text(phrase(249 + (c->cls <= 13 ? c->cls : 0) - (c->cls >= 12 ? 1 : 0)), vx + 55, vy + 29, 13, 0);
    text(phrase(241 + (c->race <= 4 ? c->race : 0)), vx + 113, vy + 29, 17, 0);
    char n[12];
    static const int Y[5] = { 41, 51, 61, 71, 81 }, X[5] = { 111, 114, 114, 114, 104 };
    int v[5] = { c->fitness / 655, c->physique, c->agility, c->experience, (int)(c->weight / 1000) };
    for (int k = 0; k < 5; k++) { snprintf(n, sizeof n, "%5d", v[k]); str(n, vx + X[k], vy + Y[k], k == 4 && c->heavy ? 9 : 1, 0); }
    noclip();
}

/* ---------------------------------------------------------------- whole canvas of one view */
/* $385a: a hit lights a white star around the life bar, the two lines of the bar itself stay free. It is a hardware sprite of 32 x 17 points (GameChip.dat +39058) that the four players
 * share in turns, one picture of the display each: it flickers and looks translucent. Here it stays translucent and is stronger when it is this one's turn. */
static int s_markx, s_marky;
static void hitmark(const World *w, int who, int cw, int ch)
{
    if (g_mark[who] <= 0 || w->ch[who].dead || g_chip.n < 39058 + 152) return;
    const int a = ((int)(w->time * 50) & 3) == who ? 200 : 105;
    for (int r = 0; r < 17; r++) for (int i = 0; i < 32; i++) {
        const uint8_t *q = g_chip.p + 39058 + (i >> 4) * 76 + 4 + r * 4;
        const int X = s_markx + i, Y = s_marky + r;
        if (X < 0 || Y < 0 || X >= cw || Y >= ch || !((r16(q) | r16(q + 2)) >> (15 - (i & 15)) & 1)) continue;
        uint8_t *o = s_out + (Y * cw + X) * 4;
        if (o[3]) for (int k = 0; k < 3; k++) o[k] = (uint8_t)(o[k] + (255 - o[k]) * a / 255); else { o[0] = o[1] = o[2] = 255; o[3] = (uint8_t)a; }
    }
}
static void topbar(World *w, int who, int x, int y, int xr, int face)    /* portrait, team sign, health; xr = right end of the bar */
{
    const Char *c = &w->ch[who];
    Blob fig = w->L.fig[who];
    int X1 = s_x1, Y1 = s_y1;
    if (face) clip(x, y, x + (c->win == WIN_STORE ? 32 : c->win == WIN_MAP ? 48 : 160), y + (c->win == WIN_STATS ? 30 : 10));
    piece(fig, 14224, face, x, y, face ? GAMEPAL : GAMEPAL);
    s_x0 = 0; s_y0 = 0; s_x1 = X1; s_y1 = Y1;
    uint32_t l = misc(who != w->active && c->order == O_FOLLOW && !w->human[who] ? 32 : 33);
    const uint8_t *q = g_misc.p + l;
    bob(q + 18, g_misc.p + g_misc.n, r16(q + 4), r16(q + 6), r16(q + 8), q + 12, false, xr - 160 + (c->win == WIN_VIEW ? 145 : c->win == WIN_MAP ? 143 : 147), y + 11, 0);
    int ok = c->fitness * 31 / 65535;
    s_markx = xr - 48; s_marky = y + 5 - 7;
    for (int r = 5; r < 7; r++) for (int i = 0; i < 32; i++) {      /* green and red: two planes over the dotted bar */
        int X = xr - 48 + i, Y = y + r;
        if (X < 0 || Y < 0 || X >= s_w || Y >= s_h || s_cv[Y][X] == NONE) continue;
        s_cv[Y][X] = ((s_cv[Y][X] & 31 & ~9) | 8 | (i > ok)) + GAMEPAL;
    }
}

static void viewframe(int cw, int ch)                               /* frame of the original view window, widened by repeating plain parts */
{
    static uint8_t src[WH][WW]; static bool have;
    if (!have) {
        uint8_t keep[WH][WW];
        for (int y = 0; y < WH; y++) { memcpy(keep[y], s_cv[y], WW); memset(s_cv[y], NONE, WW); }
        int a = s_w, b = s_h; s_w = WW; s_h = WH; noclip(); window(0, 0, 0); s_w = a; s_h = b; noclip();
        for (int y = 0; y < WH; y++) { memcpy(src[y], s_cv[y], WW); memcpy(s_cv[y], keep[y], WW); }
        for (int y = 14; y < 98; y++) { int r = 143; while (r > 100 && (src[y][r] & 31)) r--; for (int x = 2; x <= r; x++) if (!(src[y][x] & 31)) src[y][x] = NONE; }
        have = true;
    }
    for (int y = 0; y < ch; y++) {
        int sy = y < 34 ? y : y >= ch - 65 ? y - ch + WH : 34 + (y - 34) % 4;
        for (int x = 0; x < cw; x++) {
            int sx = x < 100 ? x : x >= cw - 49 ? x - cw + WW - 7 : 100 + (x - 100) % 4;        /* the last 7 columns are only black */
            if (cw < WW) sx = x;
            if (ch < WH) sy = y;
            uint8_t v = src[sy][sx];
            if (v != NONE) s_cv[y][x] = v;
        }
    }
}

static void signs(World *w, int who, int vx, int vy)                /* warnings at their original places */
{
    const Char *c = &w->ch[who];
    if (c->dead) return;
    if (c->win == WIN_VIEW) {
        if (c->lockt > 0) { if (!c->lockkey) sign(36, vx - 45, vy + 23); else { sign(35, vx - 46, vy + 23); icon(c->lockkey, vx + 27, vy + 82, false, 1); } }
        if (c->usedt > 0) { sign(35, vx - 46, vy + 23); sign(55, vx - 46, vy + 23); icon(c->usedkey, vx + 27, vy + 82, false, 1); }
    }
    int a = c->noammo > 0 ? 48 : c->noroom > 0 ? 38 : c->tooheavy > 0 || c->heavy ? 37 : -1;
    if (a >= 0 && c->win <= WIN_STORE) sign(a, vx + 3, vy + 26);
    if (c->win != WIN_VIEW) return;
    int b = c->air > item_breath(c) ? 63 : c->fitness < 13100 && fmodf(w->time, 1.28f) > .64f ? 34 : -1;
    if (b >= 0) sign(b, vx + 3, vy + 43);
    if (c->invalidt > 0) sign(58, vx + 3, vy + 60); else if (c->misst > 0) sign(56, vx + 3, vy + 60); else if (c->blockedt > 0) sign(57, vx + 3, vy + 60);
    else if (c->armedt > 0) { const uint8_t *q = g_fast.p + 143720; Blob b = { (uint8_t *)q, g_fast.n - 143720 }; piece(b, r32(q + 24), 0, vx + 3, vy + 60, 0); }
}
static void powers(World *w, const Char *c, int x, int y)           /* the five signs of the original for what is at work, right to left; they blink before they go out */
{
    const struct { bool on; float t; int pic; } P[5] = { { c->shield, c->shieldt, 43 }, { c->strong, c->strongt, 44 }, { c->feathert > 0, c->feathert, 45 }, { c->aqua, c->aquat, 46 }, { c->immunet > 0, c->immunet, 47 } };
    for (int k = 0; k < 5; k++) if (P[k].on) { if (P[k].t > 10 || fmodf(w->time, .5f) < .3f) piece(g_misc, misc(P[k].pic), 0, x - 143, y - 98, 0); x -= 17; }
}

static void handinfo(World *w, int who, int x, int y, bool active, const char *key)     /* lower right corner: what is in the hand, if it is no gun; lower left: thing in reach. The rounds are only in the bag, as in the original */
{
    const Char *c = &w->ch[who];
    if (c->hand.id && !item_isgun(c->hand.id)) icon(c->hand.id, x - 36, y - 20 + (int)(c->recoil * 2), false, 1);
    int cell = active ? items_near(w, c) : -1;
    if (active && cell < 0 && c->pullt <= 0 && key[1] == ' ' && block_front(w, c) >= 0) {          /* fingers have buttons for it */
        const char *h = tr(key[0] == 'A' ? "A  SCHIEBEN   X  ZIEHEN" : "E  SCHIEBEN   R  ZIEHEN");
        int tw = textwidth((const uint8_t *)h), tx = x / 2 - tw / 2 > 2 ? x / 2 - tw / 2 : 2;
        for (int k = 0; k < 9; k++) if (k != 4) str(h, tx + k % 3 - 1, y - 8 + k / 3 - 1, 5, 0);
        str(h, tx, y - 8, 1, 0);
    }
    if (cell >= 0) {
        int id = w->L.c3[cell] & 255;
        const uint8_t *t = item(id);
        if (!t) return;
        uint8_t l[2][20];
        for (int k = 0; k < 2; k++) { memcpy(l[k], t + k * 16 + 2, 14); l[k][14] = 0; }
        int cx = x / 2 > 60 ? 62 : x / 2;
        y -= 5;
        icon(id, cx - 24, y - 12, true, 0);
        for (int k = 0; k < 2; k++) { text(l[k], cx + 11, y - 18 + k * 7 + 1, 5, 0); text(l[k], cx + 10, y - 18 + k * 7, 1, 0); }
        str(key, cx + 11, y - 3, 5, 0); str(key, cx + 10, y - 4, 22 + GAMEPAL - GAMEPAL, 0);
    }
}

/* lines of text in the game font on a dark plate; a line may hold columns separated by tabs */
void win_lines(const char *const *t, int n, const int *cols, int width, int col, bool box, Panel *out)
{
    s_w = width > PANELW ? PANELW : width; s_h = n * 8 + (box ? 10 : 4); noclip();
    for (int y = 0; y < s_h; y++) memset(s_cv[y], NONE, s_w);
    for (int i = 0; i < n; i++) {
        char b[160];
        int k = 0;
        const char *p = tr(t[i]);
        while (*p) {
            int m = 0;
            while (*p && *p != '\t' && m < 158) b[m++] = *p++;
            b[m] = 0;
            if (*p) p++;
            int c = box ? (i == 0 ? 13 : i == 2 ? 17 : k ? 1 : 2) : col, x = cols ? cols[k] : -s_w / 2, y = (box ? 6 : 2) + i * 8;
            str(b, x < 0 ? x - 1 : x + 1, y + 1, 5, 0); str(b, x, y, c, 0);
            k++;
        }
    }
    for (int y = 0; y < s_h; y++) for (int x = 0; x < s_w; x++) {
        int v = s_cv[y][x];
        uint8_t *o = s_out + (y * s_w + x) * 4;
        if (v != NONE) { memcpy(o, PAL[v], 3); o[3] = 255; }
        else if (box) { bool e = !x || !y || x == s_w - 1 || y == s_h - 1; o[0] = e ? 168 : 10; o[1] = e ? 152 : 12; o[2] = e ? 136 : 16; o[3] = e ? 255 : 225; }
        else { o[0] = o[1] = o[2] = 0; o[3] = 130; }
    }
    *out = (Panel){ s_w, s_h, s_out };
}
int win_width(const char *t) { uint8_t b[200]; int n = 0; t = tr(t); for (; *t && n < 198; t++) if ((*t & 0xC0) != 0x80) b[n++] = (*t & 0x80) ? 'O' : *t; b[n] = 0; return textwidth(b); }

void win_wheel(int sel, const char *to, const char *aim, bool fireoff, bool pad, Panel *out)
{
    static const int AT[8][2] = { { 100, 9 }, { 158, 24 }, { 170, 54 }, { 158, 84 }, { 100, 99 }, { 42, 84 }, { 30, 54 }, { 42, 24 } };
    const char *T[8] = { aim, "ANGREIFEN", fireoff ? "FEUER FREI" : "FEUER AUS", "HEILEN", "HALTEN", "ZU MIR", "FOLGEN", "EINSAMMELN" };
    for (int k = 0; k < 8; k++) T[k] = tr(T[k]);
    to = tr(to);
    s_w = 200; s_h = 108; noclip();
    for (int y = 0; y < s_h; y++) memset(s_cv[y], NONE, s_w);
    for (int k = 0; k < 8; k++) {
        int w = textwidth((const uint8_t *)T[k]), x = AT[k][0] - w / 2, y = AT[k][1] - 3;
        if (x < 3) x = 3;
        if (x + w > s_w - 4) x = s_w - 4 - w;
        for (int j = -3; j < 10; j++) for (int i = -4; i < w + 4; i++) if (y + j >= 0 && y + j < s_h && x + i >= 0 && x + i < s_w) { bool rim = j == -3 || j == 9 || i == -4 || i == w + 3; s_cv[y + j][x + i] = rim ? (k == sel ? 1 : 3) : k == sel ? 18 : 31; }
        str(T[k], x, y, k == sel ? 1 : 2, 0);
    }
    const char *h = pad ? "LB  RB" : "1 2 3 4";                      /* in the middle: who is meant */
    int w = textwidth((const uint8_t *)to), v = textwidth((const uint8_t *)h), b = (w > v ? w : v) / 2 + 6;
    for (int y = 42; y < 67; y++) for (int x = 100 - b; x <= 100 + b; x++) s_cv[y][x] = y == 42 || y == 66 || x == 100 - b || x == 100 + b ? 13 : 31;
    str(to, 100 - w / 2, 46, 13, 0); str(h, 100 - v / 2, 57, 2, 0);
    for (int y = 0; y < s_h; y++) for (int x = 0; x < s_w; x++) { int v = s_cv[y][x]; uint8_t *o = s_out + (y * s_w + x) * 4; if (v == NONE) { o[0] = o[1] = o[2] = o[3] = 0; continue; } memcpy(o, PAL[v & 31], 3); o[3] = v == 31 ? 215 : 255; }
    *out = (Panel){ s_w, s_h, s_out };
}
static void fallen(int x, int y, bool out) { const char *t = tr(out ? "DRAUSSEN" : "GEFALLEN"); int n = textwidth((const uint8_t *)t); for (int k = 0; k < 4; k++) str(t, x - n / 2 + (k & 1 ? 1 : -1), y + (k & 2 ? 1 : -1), 5, 0); str(t, x - n / 2, y, 1, 0); }
void win_compose(World *w, int who, int cw, int ch, int style, bool active, const char *key, Panel *out)
{
    const Char *c = &w->ch[who];
    if (c->win != WIN_MAP) s_mv[who].open = false;
    if (cw > PANELW) cw = PANELW;
    if (ch > PANELH) ch = PANELH;
    s_w = cw; s_h = ch; noclip();
    if (c->dead) active = false;
    for (int y = 0; y < ch; y++) memset(s_cv[y], NONE, cw);
    if (c->win == WIN_VIEW) {
        if (style == 0) {
            viewframe(cw, ch);
            topbar(w, who, 0, 0, cw + 7, 0);
            piece(g_misc, misc(25 + ((int)floorf(remainderf(c->yaw, 6.2831853f) / 1.5707963f + 4.5f) & 3)), 0, cw - 160 + 9, 14, 0);
            signs(w, who, (cw - 160) / 2, (ch - WH) / 2);
            if (!c->dead) powers(w, c, cw - 12, ch - 20);
            if (!c->dead) handinfo(w, who, cw - 12, ch - 7, active, key); else fallen(cw / 2, ch / 2 + 4, c->exited);
            const char *o = order_name(w, who);                     /* what a companion is busy with */
            if (*o) { for (int k = 0; k < 9; k++) if (k != 4) str(o, 8 + k % 3 - 1, ch - 14 + k / 3 - 1, 5, 0); str(o, 8, ch - 14, 17, 0); }
        } else {                                                    /* full screen: only the bar, at the upper left */
            int x = 0;
            clip(x, 0, x + 153, 14); window(0, x, 0); noclip();
            topbar(w, who, x, 0, x + 160, 0);
            piece(g_misc, misc(25 + ((int)floorf(remainderf(c->yaw, 6.2831853f) / 1.5707963f + 4.5f) & 3)), 0, x + 2, 14, 0);
            signs(w, who, (cw - 160) / 2, (ch - WH) / 2);
            if (!c->dead) powers(w, c, cw - 4, ch - 16);
            if (!c->dead) handinfo(w, who, cw - 4, ch - 3, active, key); else fallen(cw / 2, ch / 2 + 4, c->exited);
        }
    } else {
        int x = (cw - WW) / 2, y = (ch - WH) / 2, xr = x + 160;
        if (c->win == WIN_MAP) { x = y = 0; xr = cw; mapframe(w, who, cw, ch); } else window(c->win, x, y);
        if (c->win == WIN_STORE) store(c, x, y); else if (c->win == WIN_STATS) stats(w, who, x, y);
        signs(w, who, x, y);
        topbar(w, who, x, y, xr, 1);
        if (c->win == WIN_STORE && active) { int cell = items_near(w, c); if (cell >= 0) { const uint8_t *t = item(w->L.c3[cell] & 255); if (t && y + WH + 9 < ch) { str(key, x + 4, y + WH + 3, 1, 0); icon(w->L.c3[cell] & 255, x + 120, y + WH + 8, true, 0); } }
            if (item_eatable(c->bag[c->bagpos].id) && key && key[1] == ' ') { int b = y + WH + (cell >= 0 ? 13 : 3); if (b + 6 < ch) str(key && key[0] == 'E' ? "LEERTASTE  BENUTZEN" : "RT  BENUTZEN", x + 4, b, 1, 0); } }
    }
    for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++) {
        int v = s_cv[y][x];
        uint8_t *o = s_out + (y * cw + x) * 4;
        if (v == NONE) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
        if (v >= GAMEPAL) { int q = GP[v & 31]; o[0] = (q >> 8 & 15) * 17; o[1] = (q >> 4 & 15) * 17; o[2] = (q & 15) * 17; } else memcpy(o, PAL[v], 3);
        if (v == 6) o[0] = o[1] = o[2] = 255;
        o[3] = 255;
    }
    hitmark(w, who, cw, ch);
    *out = (Panel){ cw, ch, s_out };
}
