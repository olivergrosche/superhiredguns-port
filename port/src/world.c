/* World of the test program: free movement on the original grid, doors, lifts, switches, shots, particles, light volume. */
#include "world.h"
#include "gen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define EYE EYEH
int g_hold = 1;                                  /* guns in the hands: 0 middle, 1 right */

const float WATERH[4] = { .25f, .5f, .75f, 1.f };        /* measured from the original water pieces */
const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
static uint32_t s_r = 0x1234567;
static uint32_t rn(void) { s_r ^= s_r << 13; s_r ^= s_r >> 17; s_r ^= s_r << 5; return s_r; }
float frnd(void) { return (rn() & 0xFFFFFF) / 16777216.f; }
static float srnd(void) { return frnd() * 2 - 1; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
/* ---------------------------------------------------------------- what they say: the original has remarks for many occasions (Messages.ger) */
static void talk_text(World *w, const uint8_t *t, int who)      /* ESC p1 = the one it is about, ESC 5 or 6 = anybody else; several in a row are a conversation */
{
    int last = -1;
    while (*t && w->ntalk < 6) {
        if (*t++ != 27) continue;
        int sp = who;
        if (*t == 'p') { t++; if (*t) t++; }
        else {
            int d = *t ? *t++ : 0;
            for (int n = 0; n < 12; n++) { sp = (int)(frnd() * 4) & 3; if (!w->ch[sp].dead && (n > 8 || (sp != last && (d != '6' || sp == who)))) break; }
        }
        if (w->ch[sp].dead && sp != who) sp = who;
        last = sp;
        char *o = w->talk[w->ntalk]; char who_[16]; memcpy(who_, w->ch[sp].name, 16); int n = snprintf(o, 32, "%s: ", who_);
        while (*t == ' ') t++;
        for (; *t && *t != 27 && n < 144; t++) {
            static const struct { uint8_t c; const char *u; } U[7] = { { 129, "ü" }, { 132, "ä" }, { 148, "ö" }, { 142, "Ä" }, { 153, "Ö" }, { 154, "Ü" }, { 225, "ß" } };
            const char *u = NULL;
            for (int k = 0; k < 7; k++) if (U[k].c == *t) u = U[k].u;
            if (u) { o[n++] = u[0]; o[n++] = u[1]; } else if (*t >= 32 && *t < 127) o[n++] = (char)*t;
        }
        while (n && o[n - 1] == ' ') n--;
        o[n] = 0; w->ntalk++;
    }
}
void talk(World *w, int group, int who)
{
    static Blob ger; static bool tried;
    if (!tried) { tried = true; if (!data_file("Game/Messages.ger", &ger)) ger.p = NULL; }
    const uint8_t *b = g_lang && ger.p ? ger.p : g_fast.p + 135912; size_t n = g_lang && ger.p ? ger.n : g_fast.n - 135912;
    size_t at;
    if (group == 25) at = 100 + 2 < n ? (size_t)be16(b + 100) : 0;
    else { int k = be16(b + group * 4), o = be16(b + group * 4 + 2) + 2 * ((int)(frnd() * k) % (k ? k : 1)); at = (size_t)o + 2 < n ? (size_t)be16(b + o) : 0; }
    if (w->goal && at && at + 10 < n && w->ntalk < 3) talk_text(w, b + at + 8, who);
}
void talk_next(World *w)                                        /* shows the next line as soon as there is room */
{
    if (!w->ntalk || w->msgt > 0) return;
    say(w, w->talk[0]); w->msgt = 1.6f + strlen(w->talk[0]) * .035f;
    memmove(w->talk[0], w->talk[1], sizeof w->talk - sizeof w->talk[0]); w->ntalk--;
}
/* the line of text in the view: what the figures say themselves, as in the original. What the original tells by signs and sounds gets no text;
 * only what is new here and has no sign does: orders, players who join or leave, the end of a poisoning, food used straight from the bag */
void say(World *w, const char *t) { snprintf(w->msg, sizeof w->msg, "%s", tr(t)); w->msgt = 3.5f; }

float stair_s(int dir, float fx, float fy) { return dir == 0 ? 1 - fy : dir == 1 ? fx : dir == 2 ? fy : 1 - fx; }

/* ramp height inside a stair cell, -1 if there is none. A staircase climbs at 45 degrees from the middle of one cell (object 8-11) to the middle of the
 * next (block 16-19), measured on the original pictures; that way staircases in a row join up */
static float ramp(uint32_t c, float fx, float fy)
{
    if ((c & C_BLOCK) && BLK(c) >= 16 && BLK(c) <= 19) return fminf(1, .5f + stair_s(BLK(c) - 16, fx, fy));
    if ((c & C_AUX) && AUXT(c) >= 8 && AUXT(c) <= 11) { float s = stair_s(AUXT(c) - 8, fx, fy); return s > .5f ? s - .5f : -1; }
    return -1;
}

/* the same in the world: if a block lies on the lower half, the upper one is level ground, so that one can walk on over the block, as in the original ($13a98) */
static float rampat(const World *w, int x, int y, int k, uint32_t c, float fx, float fy)
{
    float r = ramp(c, fx, fy);
    if (r >= 0 && (c & C_BLOCK) && BLK(c) >= 16 && BLK(c) <= 19) { int d = ((int)BLK(c) - 16) ^ 2; if (blk(cellat(w, x + DX[d], y + DY[d], k)) <= 1 && (cellat(w, x + DX[d], y + DY[d], k) & C_MOVES)) return 1; }
    return r;
}

/* highest ground not above zmax in the column, -1 = none */
float world_floor(const World *w, float x, float y, float zmax)
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    for (int k = (int)fminf(zmax, MH - 1); k >= 0; k--) {
        uint32_t c = cellat(w, ix, iy, k);
        float best = -1, r = rampat(w, ix, iy, k, c, fx, fy);
        if (r >= 0 && k + r <= zmax) best = k + r;
        if (c & C_FLOOR) {
            float h = k + (FLOORT(c) == 2 ? w->anim[idx3(ix, iy, k)][1] / 255.f : 0);
            if (h <= zmax && h > best) best = h;
        }
        uint32_t u = k ? cellat(w, ix, iy, k - 1) : C_OPAQUE;
        int b = blk(u);
        if ((carries(b) || border(u)) && k <= zmax && k > best) best = k;      /* stairs count by their ramp, one cell further down */
        if (best >= 0) return best;
    }
    return -1;
}

Door *door_at(World *w, int cell)
{
    for (int i = 0; i < 32; i++) if (w->door[i].on && w->door[i].cell == cell) return &w->door[i];
    return NULL;
}

/* can a body not stand here? *hit = cell of the obstacle */
bool blocked(World *w, float x, float y, float z, int *hit)
{
    static const float P[9][2] = { {0,0},{1,0},{-1,0},{0,1},{0,-1},{.7f,.7f},{-.7f,.7f},{.7f,-.7f},{-.7f,-.7f} };
    const float R = .22f, lo = z + .34f, hi = z + .86f;
    for (int p = 0; p < 9; p++) {
        float px = x + P[p][0] * R, py = y + P[p][1] * R;
        int ix = (int)floorf(px), iy = (int)floorf(py);
        for (int k = (int)floorf(lo); k <= (int)floorf(hi); k++) {
            uint32_t c = cellat(w, ix, iy, k);
            int b = blk(c);
            *hit = in3(ix, iy, k) ? idx3(ix, iy, k) : -1;
            if (b <= 1 || b == B_REPEL || border(c)) return true;
            if (b == 20 || b == 21) {
                float d = b == 20 ? py - iy - .5f : px - ix - .5f;
                if (w->anim[*hit][0] < 215 && fabsf(d) < .1f) return true;
            }
            float r = rampat(w, ix, iy, k, c, px - ix, py - iy);
            if (r >= 0 && k + r > lo) return true;
            if (c & C_FLOOR) {
                float h = k + (FLOORT(c) == 2 ? w->anim[*hit][1] / 255.f : 0);
                if (h > lo && h < hi) return true;
            }
        }
    }
    int ix = (int)floorf(x), iy = (int)floorf(y), k = (int)floorf(z + .4f), np = 0, px[9], py[9];
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        int b = blk(cellat(w, ix + dx, iy + dy, k));
        if (b == B_PIPE) { px[np] = ix + dx; py[np++] = iy + dy; }
        float q = b == B_SCENERY ? .3f : b == B_PIPE ? .26f : 0;
        if (q > 0 && hypotf(x - ix - dx - .5f, y - iy - dy - .5f) < q) {
            *hit = in3(ix + dx, iy + dy, k) ? idx3(ix + dx, iy + dy, k) : -1;
            return true;
        }
    }
    for (int i = 1; i < np; i++) for (int j = 0; j < i; j++) {          /* pipes side by side are a fence, nobody squeezes through */
        int ex = px[i] - px[j], ey = py[i] - py[j];
        if (abs(ex) > 1 || abs(ey) > 1) continue;
        float ax = x - px[j] - .5f, ay = y - py[j] - .5f, t = (ax * ex + ay * ey) / (ex * ex + ey * ey);
        if (t > 0 && t < 1 && hypotf(ax - ex * t, ay - ey * t) < R) { *hit = in3(px[i], py[i], k) ? idx3(px[i], py[i], k) : -1; return true; }
    }
    return false;
}

/* solid for shots and particles */
bool solidpt(const World *w, float x, float y, float z)
{
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    if (!in3(ix, iy, iz)) return false;
    int i = idx3(ix, iy, iz);
    uint32_t c = w->L.c[i];
    int b = blk(c);
    float fx = x - ix, fy = y - iy, fz = z - iz;
    if (b <= 1) return true;
    if (b == 20 || b == 21) {
        float o = w->anim[i][0] / 510.f, d = b == 20 ? fy - .5f : fx - .5f;
        if (fabsf(d) < .06f && fabsf(fz - .5f) >= o) return true;
    }
    float r = ramp(c, fx, fy);
    if (r >= 0 && fz < r) return true;
    if (c & C_FLOOR) {
        float h = FLOORT(c) == 2 ? w->anim[i][1] / 255.f : 0;
        if (FLOORT(c) != 1 && fz >= h && fz < h + .025f) return true;
    }
    return false;
}

float waterz(const World *w, float x, float y, float z)      /* water surface above this point, -1 = dry */
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float s = -1;
    for (int k = (int)floorf(z); k < MH; k++) {
        uint32_t c = cellat(w, ix, iy, k);
        if (border(c) || !(c & C_WATER)) break;
        s = k + WATERH[WATERT(c)];
        if (WATERT(c) < 3) break;
    }
    return s;
}

/* ---------------------------------------------------------------- light volume: sky through open ceilings plus glowing things */
static bool opaque_l(const World *w, int x, int y, int z) { uint32_t c = w->L.c[idx3(x, y, z)]; return blk(c) <= 1 || border(c); }

static float ray_sky(const World *w, float x, float y, float z, const float *d)       /* 1 = reaches the sky */
{
    for (int i = 0; i < 70; i++) {
        float oz = z;
        x += d[0] * .5f; y += d[1] * .5f; z += d[2] * .5f;
        int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
        if (!in3(ix, iy, iz)) return 1;
        uint32_t c = w->L.c[idx3(ix, iy, iz)];
        if (border(c)) return 1;
        if (blk(c) <= 1 || blk(c) == 20 || blk(c) == 21) return 0;
        if (iz != (int)floorf(oz) && (c & C_FLOOR) && FLOORT(c) != 3) return 0;
    }
    return 1;
}

bool ray_free(const World *w, float x0, float y0, float z0, float x1, float y1, float z1)
{
    float d = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
    int n = (int)(d * 4) + 1, lz = (int)floorf(z0);
    for (int i = 1; i < n; i++) {
        float t = (float)i / n, x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, z = z0 + (z1 - z0) * t;
        int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
        if (!in3(ix, iy, iz) || opaque_l(w, ix, iy, iz)) return false;
        if (iz != lz) {
            uint32_t c = w->L.c[idx3(ix, iy, iz > lz ? iz : lz)];
            if ((c & C_FLOOR) && FLOORT(c) < 3) return false;
        }
        lz = iz;
    }
    return true;
}

void world_bake(World *w)
{
    static float acc[CELLS][3], nx[CELLS][3];
    memset(acc, 0, sizeof acc);
    enum { ND = 40 };
    float dir[ND][3];
    for (int i = 0; i < ND; i++) {
        float u = (i + .5f) / ND, a = i * 2.39996f, r = sqrtf(1 - u * u);
        dir[i][0] = cosf(a) * r; dir[i][1] = sinf(a) * r; dir[i][2] = u;
    }
    static const float SC[5][3] = { {.35f,.42f,.5f}, {.62f,.78f,.78f}, {.5f,.42f,.85f}, {.95f,.55f,.32f}, {.32f,.5f,.95f} };
    const float *sc = SC[w->L.sky];
    for (int z = 0; z < MH; z++) for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        if (opaque_l(w, x, y, z)) continue;
        float s = 0;
        for (int k = 0; k < ND; k++) s += ray_sky(w, x + .5f, y + .5f, z + .5f, dir[k]);
        for (int k = 0; k < 3; k++) acc[idx3(x, y, z)][k] += s / ND * sc[k] * 1.1f;
    }
    for (int z = 0; z < MH; z++) for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {        /* emitters */
        uint32_t c = w->L.c[idx3(x, y, z)];
        int b = blk(c);
        float e[3] = { 0, 0, 0 }, rad = 4.5f;
        if (b == B_HEAL) { e[0] = .25f; e[1] = 1.3f; e[2] = .4f; }
        else if (b == B_EXIT) { e[0] = .6f; e[1] = .9f; e[2] = 1.6f; }
        else if (b == B_REPEL) { e[0] = 1.3f; e[1] = .3f; e[2] = .9f; }
        else if (b == B_TELEPORT) { e[0] = .3f; e[1] = .9f; e[2] = 1.4f; }
        else if (b == 0 && (c & C_PANEL)) {
            rad = 2.6f;
            if (PANELT(c)) { e[0] = .5f; e[1] = .12f; } else { e[0] = .28f; e[1] = .26f; e[2] = .2f; }
        } else continue;
        int R = (int)rad + 1;
        for (int dz = -R; dz <= R; dz++) for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
            int X = x + dx, Y = y + dy, Z = z + dz;
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d < .5f || d > rad || !in3(X, Y, Z) || opaque_l(w, X, Y, Z)) continue;
            if (d > 1.1f && !ray_free(w, X + .5f, Y + .5f, Z + .5f, x + .5f + dx / d * .8f, y + .5f + dy / d * .8f, z + .5f + dz / d * .8f)) continue;
            float a = (1 - d / rad) / (.6f + d);
            for (int k = 0; k < 3; k++) acc[idx3(X, Y, Z)][k] += e[k] * a;
        }
    }
    for (int it = 0; it < 3; it++) {                                                     /* a little bounce into side rooms */
        memcpy(nx, acc, sizeof nx);
        for (int z = 0; z < MH; z++) for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
            static const int D[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
            int i = idx3(x, y, z);
            if (opaque_l(w, x, y, z)) continue;
            for (int q = 0; q < 6; q++) {
                int X = x + D[q][0], Y = y + D[q][1], Z = z + D[q][2];
                if (!in3(X, Y, Z) || opaque_l(w, X, Y, Z)) continue;
                for (int k = 0; k < 3; k++) {
                    float v = acc[idx3(X, Y, Z)][k] * .72f;
                    if (v > nx[i][k]) nx[i][k] = nx[i][k] * .5f + v * .5f;
                }
            }
        }
        memcpy(acc, nx, sizeof acc);
    }
    for (int i = 0; i < CELLS; i++) {
        bool o = blk(w->L.c[i]) <= 1 || border(w->L.c[i]);
        for (int k = 0; k < 3; k++) w->light[i][k] = o ? 0 : (uint8_t)clampf(acc[i][k] * 127.5f, 0, 255);
        w->light[i][3] = o ? 0 : 255;
    }
}

/* ---------------------------------------------------------------- sounds: samples, channels, pitches as in the original program */
int hearing(const World *w, float x, float y, float z)                /* table at $18d0c, whole cells */
{
    int best = 0;
    for (int i = 0; i < 4; i++) {
        int dx = abs((int)floorf(w->ch[i].x) - (int)floorf(x)), dy = abs((int)floorf(w->ch[i].y) - (int)floorf(y)), dz = abs((int)floorf(w->ch[i].z + .3f) - (int)floorf(z));
        if (dx > 11 || dy > 11 || dz > 11) continue;
        int v = (int)(63.5f - 63 * sqrtf(dx * dx + dy * dy + dz * dz) / 12);
        if (v > best) best = v;
    }
    return best;
}
static int side(const World *w, const Char *c) { return vbody((int)(c - w->ch)); }        /* characters 1 and 3 left, 2 and 4 right */

/* ---------------------------------------------------------------- particles */
Part *padd(World *w, int type, float x, float y, float z, float vx, float vy, float vz, float life, float size, int col)
{
    static Part trash;
    Part *p = w->npart < MAXPART ? &w->part[w->npart++] : &trash;
    *p = (Part){ x, y, z, vx, vy, vz, life, life, size, 0, 0, { PAL[col][0], PAL[col][1], PAL[col][2] }, type, 0, 1 };
    return p;
}

void light(World *w, float x, float y, float z, float r, float g, float b, float rad, float life)
{
    int k = 0;
    for (int i = 0; i < MAXLIGHT; i++) {
        if (w->lt[i].life <= 0) { k = i; break; }
        if (w->lt[i].life < w->lt[k].life) k = i;
    }
    w->lt[k] = (Light){ x, y, z, r, g, b, rad, life, life };
}

Decal g_decal[MAXDECAL]; int g_ndecal;
void decal_add(const Decal *d) { g_ndecal = (g_ndecal % MAXDECAL + MAXDECAL) % MAXDECAL; g_decal[g_ndecal] = *d; g_ndecal = (g_ndecal + 1) % MAXDECAL; }
static void mark(const World *w, float x, float y, float z, float nx, float ny, float nz, float size, int kind)      /* the last 256 stay; no random numbers, the comparisons with the original count them */
{
    if (!w->fx || size < .04f) return;
    const float s = sinf(x * 12.9898f + y * 78.233f + z * 37.719f) * 43758.547f;
    decal_add(&(Decal){ x, y, z, nx, ny, nz, size, s - floorf(s), kind, 1 });
}
static void soot(const World *w, float x, float y, float z, float r)    /* scorched floor and walls round an explosion: only on flat floors and plain walls */
{
    static const float D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    const int ix = (int)floorf(x), iy = (int)floorf(y);
    if (!w->fx || !in3(ix, iy, 0)) return;
    const float g = world_floor(w, x, y, z + .05f), h = fmaxf(z, g) + .3f;     /* the floor under it, not one above */
    if (g > z - .7f && fabsf(g - roundf(g)) < .001f) {                       /* not on stairs, not on a lift on its way */
        const int k = (int)roundf(g);
        if (in3(ix, iy, k)) {
            const uint32_t c = w->L.c[idx3(ix, iy, k)];
            if ((c & C_FLOOR) && FLOORT(c) == 0) mark(w, x, y, k + .025f, 0, 0, 1, r, 1);
            else if (k > 0 && blk(w->L.c[idx3(ix, iy, k - 1)]) <= 1) mark(w, x, y, (float)k, 0, 0, 1, r, 1);
        }
    }
    if (solidpt(w, x, y, h)) return;
    for (int k = 0; k < 4; k++) {
        float a = 0;
        for (float d = .05f; d < .75f; d += .05f) {
            if (!solidpt(w, x + D[k][0] * d, y + D[k][1] * d, h)) { a = d; continue; }
            float b = d;                                                         /* between the last free point and this one: the face of the wall */
            for (int i = 0; i < 6; i++) { const float m = (a + b) * .5f; if (solidpt(w, x + D[k][0] * m, y + D[k][1] * m, h)) b = m; else a = m; }
            mark(w, x + D[k][0] * a, y + D[k][1] * a, h, -D[k][0], -D[k][1], 0, r * (1 - a / .9f), 1);
            break;
        }
    }
}
void decal_soot(const World *w, float x, float y, float z, float r) { soot(w, x, y, z, r); }
static void sparks(World *w, float x, float y, float z, float nx, float ny, float nz, int n)
{
    static const int DUST[5] = { 12, 2, 27, 3, 12 };
    if (!w->fx) return;
    for (int i = 0; i < n; i++) {
        Part *p = padd(w, 0, x + nx * .02f, y + ny * .02f, z + nz * .02f, nx * (1 + frnd() * 2) + srnd() * 1.3f, ny * (1 + frnd() * 2) + srnd() * 1.3f,
                       nz * (1 + frnd()) + frnd() * 1.6f, .25f + frnd() * .5f, .016f, 1);
        p->grav = 5; p->ramp = 1;
    }
    for (int i = 0; i < n / 2; i++) {
        Part *p = padd(w, 1, x + nx * .03f, y + ny * .03f, z + nz * .03f, nx * frnd() + srnd() * .5f, ny * frnd() + srnd() * .5f,
                       nz * frnd() + frnd() * .8f, .5f + frnd() * .6f, .02f, DUST[w->L.style]);
        p->grav = 5;
    }
    padd(w, 2, x + nx * .06f, y + ny * .06f, z + nz * .06f, nx * .25f, ny * .25f, .12f, .7f, .07f, 2)->grow = .22f;
}

void blood(World *w, float x, float y, float z, int n, int c0, int c1)
{
    for (int i = 0; i < n && w->fx; i++)
        padd(w, 1, x, y, z, srnd() * 1.1f, srnd() * 1.1f, frnd() * 1.6f, .7f + frnd() * 1.2f, .014f + frnd() * .016f, frnd() < .5f ? c0 : c1)->grav = 5;
}

void hatch(World *w, int cell)           /* closed egg = object 0, open egg = object 1 */
{
    uint32_t c = w->L.c[cell];
    if ((c & M_AUX) != C_AUX || !hatches(&w->L)) return;
    if (w->L.c2[cell] >> 20 != 0xffd && !mon_add(w, w->L.c2[cell] >> 12 & 255, cell)) return;       /* 0xffd = an empty one */
    setc(w, cell, c | 1u << 28);
    blood(w, cell % AREA % MW + .5f, cell % AREA / MW + .5f, cell / AREA + .3f, 50, 8, 7);
    snd_sfx(SB_FAST, 5, V_BOOM, hearing(w, cell % AREA % MW, cell % AREA / MW, cell / AREA), 360, SP_NONE);
}

static void die(World *w, Char *c)                                            /* $1ac68: the body stays, others can take what it carried */
{
    int who = (int)(c - w->ch), x = (int)floorf(c->x), y = (int)floorf(c->y), z = (int)floorf(c->z + .3f);
    c->dead = true; c->deadt = 0; c->fitness = 0; c->win = WIN_VIEW; c->vx = c->vy = 0; c->poison = 0; c->burst = 0;
    if (c->sex == 1) snd_sfx(SB_EXTRA, 6, vbody(who), 63, 180, SP_NONE);
    blood(w, c->x, c->y, c->z + .4f, 70, 9, 14);
    while (z > 0 && in3(x, y, z) && !(cellat(w, x, y, z) & C_FLOOR) && !(cellat(w, x, y, z - 1) & C_BLOCK)) z--;
    static const int O[9][2] = { {0,0},{0,-1},{1,0},{0,1},{-1,0},{1,-1},{1,1},{-1,1},{-1,-1} };
    for (int k = 0; k < 9; k++) {
        int a = x + O[k][0], b = y + O[k][1];
        uint32_t q = cellat(w, a, b, z);
        if (!in3(a, b, z) || border(q) || (q & (C_BLOCK | C_AUX)) || !((q & C_FLOOR) || blk(cellat(w, a, b, z - 1)) <= 1)) continue;
        items_body(w, who, idx3(a, b, z));
        break;
    }
}
static int s_toll[4];                                /* what the present poisoning has cost each of them */
float g_mark[4];
void hurt(World *w, Char *c, float amount)
{
    if (c->dead || w->monmode == MON_PEACE) return;
    g_mark[c - w->ch] = fminf(255, g_mark[c - w->ch] + floorf(fminf(amount, 65535) / 512) + 1);      /* $1aff4: the harder the hit the longer */
    c->provoked = 3;                                    /* no red view: the original only fills it for mines ($1caf8), never for bites and shots */
    if (amount >= c->fitness) { die(w, c); return; }
    c->fitness -= (int)amount;
    if (c->paint <= 0) {                                                      /* at most one grunt every two seconds */
        c->paint = 2;
        if (c->race == 1 || c->race == 4 || c->sex > 1) snd_sfx(SB_EXTRA, 11, V_PAIN, 63, 128, SP_NORMAL); else snd_sfx(SB_EXTRA, c->sex == 1 ? 7 : 10, V_PAIN, 63, 262, SP_NORMAL);
    }
}

static void rgb12(int col, float *r, float *g, float *b) { float v[3] = { (col >> 8 & 15) / 15.f, (col >> 4 & 15) / 15.f, (col & 15) / 15.f }; *r = v[0] * v[0]; *g = v[1] * v[1]; *b = v[2] * v[2]; }
void boomfx(World *w, float x, float y, float z, float power, int col)            /* what is seen and heard of an explosion */
{
    static const int FIRE[5] = { 1, 22, 13, 25, 12 };
    float lr = 5, lg = 2.7f, lb = 1;
    if (col) { rgb12(col, &lr, &lg, &lb); lr = lr * 4.5f + .8f; lg = lg * 4.5f + .6f; lb = lb * 4.5f + .6f; }
    light(w, x, y, z + .15f, lr, lg, lb, 7.5f, .7f);
    snd_sfx(SB_FAST, 7, V_BOOM, hearing(w, x, y, z), 550, SP_NONE);
    if (power > 1.2f) snd_sfx(SB_EXTRA, 26, V_FIRE, hearing(w, x, y, z), 316, SP_NONE);      /* the big ones burn on */
    if (w->fx) {
        for (int i = 0; i < 130; i++) {
            float a = frnd() * 6.28f, e = srnd(), v = 1 + frnd() * 3.2f, r = sqrtf(1 - e * e);
            Part *p = padd(w, 0, x, y, z + .05f, cosf(a) * r * v, sinf(a) * r * v, e * v + .8f, .3f + frnd() * .7f, .02f + frnd() * .022f, 1);
            p->grav = 3.5f; p->ramp = 1;
        }
        for (int i = 0; i < 46; i++) {
            float a = frnd() * 6.28f, v = frnd() * 1.5f;
            Part *p = padd(w, 2, x, y, z + .1f, cosf(a) * v, sinf(a) * v, srnd() * .8f + .5f, .25f + frnd() * .35f, .1f + frnd() * .1f, FIRE[i % 5]);
            p->grow = .7f; p->ramp = 2;
        }
        for (int i = 0; i < 34; i++) {
            float a = frnd() * 6.28f, v = frnd() * .8f;
            padd(w, 2, x + cosf(a) * .15f, y + sinf(a) * .15f, z + .15f, cosf(a) * v, sinf(a) * v, .3f + frnd() * .6f, 1.2f + frnd() * 1.6f, .12f, i & 1 ? 27 : 31)->grow = .3f;
        }
        for (int i = 0; i < 40; i++)
            padd(w, 1, x, y, z + .1f, srnd() * 2.4f, srnd() * 2.4f, 1 + frnd() * 2.5f, 1.2f + frnd(), .018f + frnd() * .02f, i % 3 ? 12 : 3)->grav = 5;
    }
    for (int i = 0; i < 4; i++) { float d = hypotf(hypotf(w->ch[i].x - x, w->ch[i].y - y), w->ch[i].z - z); if (d < 7) w->ch[i].shake = fmaxf(w->ch[i].shake, (1 - d / 7) * fminf(1, power)); }
}
static void struck(World *w, int x, int y, int z, uint32_t amount, int owner)  /* $1c9a4: whoever stands in this cell; strong bodies lose less */
{
    Monster *m; Sentry *s; int p;
    if (!in3(x, y, z)) return;
    if ((p = player_in(w, x, y, z)) >= 0) player_hurt(w, p, (int)(amount >> 1));
    else if ((m = mon_in(w, x, y, z))) mon_wound(w, m, amount << 1, owner);
    else if ((s = sentry_in(w, x, y, z))) sentry_wound(w, s, amount << 1);
}
void blast(World *w, int x, int y, int z, int owner)
{
    static const uint8_t D[6] = { 0, 2, 1, 3, 5, 4 };
    static const int8_t N[26][3] = { {0,-1,0},{0,1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},                                                                /* the six sides */
        {-1,-1,0},{1,-1,0},{-1,1,0},{1,1,0},{0,-1,1},{-1,0,1},{1,0,1},{0,1,1},{0,-1,-1},{-1,0,-1},{1,0,-1},{0,1,-1},                                    /* twelve edges */
        {-1,-1,1},{1,-1,1},{-1,1,1},{1,1,1},{-1,-1,-1},{1,-1,-1},{-1,1,-1},{1,1,-1} };                                                                  /* eight corners */
    const uint8_t *t = item(27);
    for (int k = 0; k < 6; k++) if (t[274 + k]) ball_put(w, x, y, z, D[k], 1, t[274 + k] - 1, 2, 255, x + .5f, y + .5f, z + .4f);
    struck(w, x, y, z, 240000, owner);
    for (int k = 0; k < 26; k++) struck(w, x + N[k][0], y + N[k][1], z + N[k][2], k < 6 ? 160000 : k < 18 ? 100000 : 60000, owner);
}
void explode(World *w, float x, float y, float z, int kind, int dir, int col, int owner)
{
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    boomfx(w, x, y, z, kind == 3 ? 2.2f : kind == 2 ? 1.6f : 1, col);
    soot(w, x, y, z, kind == 3 ? 1.1f : kind == 2 ? .9f : 1);
    if (!in3(ix, iy, iz)) return;
    if (kind < 2) { blast(w, ix, iy, iz, owner); return; }
    /* rockets and energy: the full force for the one that is hit, and fire that runs on from there ($152f6, $15ad2, $1587c); the original has no blast around them */
    const uint8_t *t = item(kind == 3 ? 1 : 2);
    const uint32_t force = (uint32_t)t[285] * t[265] << 9;
    Monster *m = NULL; Sentry *s; int p; float bd = .5f;
    for (int i = 0; i < w->nmon; i++) { Monster *q = &w->mon[i]; float d = hypotf(q->x - x, q->y - y); if (q->on && d < bd && z > q->z - .1f && z < q->z + 1) { bd = d; m = q; } }
    if (!m) m = mon_in(w, ix, iy, iz);
    if (m) mon_wound(w, m, force, owner);
    else if ((p = player_in(w, ix, iy, iz)) >= 0 && p != owner) player_hurt(w, p, (int)force);
    else if ((s = sentry_in(w, ix, iy, iz))) sentry_wound(w, s, force);
    else hatch(w, idx3(ix, iy, iz));
    for (int k = 0; k < 6; k++) if (t[275 + k] && k < 5) { static const uint8_t TURN[5] = { 0, 2, 1, 3, 0 }; int d = k < 4 ? (dir + TURN[k]) & 3 : 5; ball_put(w, ix, iy, iz, d, 1, t[275 + k] - 1, 1, (d + 2) & 3, x, y, z); }
}

/* ---------------------------------------------------------------- doors, lifts, switches */
static void action(World *w, int act, uint32_t data)
{
    if (act >= 1 && act <= 7) {
        if (data < 27936) return;
        int i = (data - 27936) >> 2;
        if (i >= CELLS) return;
        uint32_t c = w->L.c[i];
        if (act == 7) { hatch(w, i); return; }
        if (act <= 3) {
            bool on = act == 1 || (act == 3 && !(c & C_FLOOR));
            if (on == !!(c & C_FLOOR) || (!on && FLOORT(c) == 2)) return;
            if (on) c |= C_FLOOR; else c &= ~(C_FLOOR | M_AUX);         /* the kind of floor stays, it may come back */
        } else {
            uint32_t u = cell_look(w, NULL, i % AREA % MW, i % AREA / MW, i / AREA);
            bool has = u & C_BLOCK;
            if (has && (BLK(u) == 1 || BLK(u) > 6)) return;
            bool on = act == 4 || (act == 6 && !has);
            if (!on && !has) return;
            for (int k = 0; k < 4; k++) if (on && idx3((int)w->ch[k].x, (int)w->ch[k].y, (int)clampf(w->ch[k].z + .4f, 0, MH - 1)) == i) return;       /* never wall anybody in */
            if (on) c = (c & ~M_BLOCK) | C_BLOCK | C_OPAQUE;            /* a force field becomes a wall, too */
            else c &= ~(M_BLOCK | C_OPAQUE | M_PANEL | 3u << 17);
        }
        w->L.c2[i] |= 0x400;                                        /* the automap shows that something has changed */
        if (c != w->L.c[i]) {
            float x = i % AREA % MW + .5f, y = i % AREA / MW + .5f, z = i / AREA + .5f;
            for (int k = 0; k < 40 && w->fx; k++)
                padd(w, 2, x + srnd() * .5f, y + srnd() * .5f, z + srnd() * .5f, srnd() * .2f, srnd() * .2f, .1f, 1 + frnd(), .1f, 2)->grow = .2f;
            w->relight = true;
            snd_sfx(SB_CHIP, 1, V_MISC, 63, 452, SP_NORMAL);
        }
        setc(w, i, c);
    } else if (act >= 9 && act <= 12 && data >= 9294 && data < 9614) {
        Lift *l = &w->lift[(data - 9294) / 10];
        if (!l->on) return;
        l->dir = act == 9 ? 1 : act == 10 ? 2 : act == 11 ? 0 : l->dir == 1 ? 2 : l->dir == 2 ? 1 : l->z <= l->lo + .01f ? 1 : 2;
        l->pause = 0;
    } else if (act >= 14 && act <= 18 && data >= 9616 && data < 10000) {
        Door *d = &w->door[(data - 9616) / 12];
        if (!d->on) return;
        if (act == 14) d->st = 1;
        else if (act == 15) d->st = 2;
        else if (act == 16) d->st = (d->st == 1 || d->open > .5f) ? 2 : 1;
        else d->locked = act == 17;
    }
}

static void press(World *w, int btn, bool in)
{
    const uint8_t *b = w->L.buttons[btn & 31];
    if (b[0] == 255) action(w, in ? b[1] : b[2], be32(b + (in ? 4 : 8)));
}

void floor_switch(World *w, int cell, bool in) { if (cell >= AREA && (w->L.c[cell] & M_FLOOR) == (C_FLOOR | 1u << 9)) press(w, VARIANT(w->L.c[cell - AREA]), in); }
static void opendoor(World *w, Char *c, int cell, bool force)
{
    Door *d = door_at(w, cell);
    if (!d || d->open > .9f || d->st == 1) return;
    if (d->remote && !force) { c->lockt = 2; c->lockkey = 0; return; }
    if (d->locked && !force) {
        if (!d->key || !items_key(c, d->key)) { c->lockt = 2; c->lockkey = d->key; return; }
        c->usedkey = d->key; c->usedt = 2; c->lockt = 0; c->experience = c->experience > 59985 ? 60000 : c->experience + 15;      /* as in the original */
        snd_sfx(SB_EXTRA, 17, V_MISC, 63, 136, SP_NONE);
    }
    d->locked = false; d->st = 1;
}

static void use(World *w, Char *c, bool force)
{
    float cp = cosf(c->pitch), dx = sinf(c->yaw) * cp, dy = -cosf(c->yaw) * cp, dz = sinf(c->pitch), x = c->x, y = c->y, z = c->z + EYE;
    for (float t = 0; t < 1.5f; t += .03f) {
        x += dx * .03f; y += dy * .03f; z += dz * .03f;
        int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
        if (!in3(ix, iy, iz)) return;
        int i = idx3(ix, iy, iz);
        uint32_t k = w->L.c[i];
        int b = blk(k);
        if (b == 20 || b == 21) { if (w->anim[i][0] >= 215) continue; opendoor(w, c, i, force); return; }       /* through an open door to what is behind it */
        if (b == 0 && (k & C_PANEL) && PANELT(k)) {
            bool in = PANELT(k) == 2;                               /* 2 = out, gets pushed in */
            setc(w, i, (k & ~M_PANEL) | C_PANEL | (in ? 1u : 2u) << 19);
            snd_sfx(SB_CHIP, 7, side(w, c), 63, 182, SP_NORMAL);
            press(w, VARIANT(k), in);
        }
        if (b <= 1) return;
    }
}

static void doors(World *w, float dt)
{
    for (int i = 0; i < 32; i++) {
        Door *d = &w->door[i];
        if (!d->on) continue;
        float o = d->open;
        if (d->st == 1) {
            d->open += dt * 1.7f;
            if (d->open >= 1) { d->open = 1; d->st = 0; d->wait = 0; }
        } else if (d->st == 2 || (d->open >= 1 && d->delay > 0 && (d->wait += dt) > d->delay)) {
            float x = d->cell % AREA % MW + .5f, y = d->cell % AREA / MW + .5f, z = d->cell / AREA;
            bool free = true;
            for (int k = 0; k < 4; k++) if (fabsf(w->ch[k].x - x) < .75f && fabsf(w->ch[k].y - y) < .75f && fabsf(w->ch[k].z - z) < .9f) free = false;
            for (int k = 0; k < w->nmon; k++) if (w->mon[k].on && fabsf(w->mon[k].x - x) < .75f && fabsf(w->mon[k].y - y) < .75f && fabsf(w->mon[k].z - z) < .9f) free = false;
            if (!free) { d->wait = 0; if (d->st == 2) d->st = 1; }
            else { d->st = 2; d->open -= dt * 1.7f; if (d->open <= 0) { d->open = 0; d->st = 0; } }
        }
        float hx = d->cell % AREA % MW, hy = d->cell % AREA / MW, hz = d->cell / AREA;
        if (o != d->open && !d->moving) { d->moving = true; snd_sfx(SB_CHIP, 5, V_DOOR, hearing(w, hx, hy, hz), 428, SP_NONE); }          /* motor, runs in a loop */
        if (d->moving && (d->open <= 0 || d->open >= 1)) { d->moving = false; snd_sfx(SB_CHIP, 4, V_DOOR, hearing(w, hx, hy, hz), 568, SP_NONE); }
        if (o != d->open) { w->anim[d->cell][0] = (uint8_t)(d->open * 255); w->dirty = true; }
    }
}

static bool onlift(const Lift *l, const Char *c, float below, float above)
{
    return (int)floorf(c->x) == l->x && (int)floorf(c->y) == l->y && c->z > l->z - below && c->z < l->z + above;
}

static void carry(World *w, int from, int to)                   /* what stands on the platform goes along to the next cell */
{
    uint32_t c = w->L.c[from];
    if (c & C_MOVES) block_to(w, from, to);
    else if ((c & C_AUX) && !(w->L.c[to] & C_AUX)) {
        w->L.c[to] = (w->L.c[to] & ~M_AUX) | (c & M_AUX); w->L.c[from] &= ~M_AUX;
        w->L.c2[to] = (w->L.c2[to] & 0xFFF) | (w->L.c2[from] & 0xFFFFF000u); w->L.c3[to] = (w->L.c3[to] & 0xFF000000u) | (w->L.c3[from] & 0xFFFFFF);
    }
    Monster *m = mon_in(w, from % AREA % MW, from % AREA / MW, from / AREA);
    if (m) { m->fx = m->x; m->fy = m->y; m->fz = m->z; m->cz = to / AREA; m->t = 0; m->dur = .3f; }
    Sentry *s = sentry_in(w, from % AREA % MW, from % AREA / MW, from / AREA);
    if (s) s->z = to / AREA;
}
static bool barred(World *w, const Lift *l, int z) { return z < MH && (cell_look(w, NULL, l->x, l->y, z) & 0x19FE0Bu); }
static bool burdened(World *w, const Lift *l, int z) { uint32_t c = cell_look(w, NULL, l->x, l->y, z); return (c & C_BLOCK) && BLK(c); }      /* some lifts only go up empty */
static void lifts(World *w, float dt)
{
    bool hum = false;
    for (int i = 0; i < 32; i++) {
        Lift *l = &w->lift[i];
        if (!l->on || (l->pause -= dt) > 0) continue;
        if (!l->dir) {
            bool rider = false;
            for (int k = 0; k < 4; k++) if (onlift(l, &w->ch[k], .2f, .2f)) rider = true;
            int here = idx3(l->x, l->y, (int)floorf(l->z + .0005f));
            if ((w->L.c[here] & C_MOVES) || mon_in(w, l->x, l->y, here / AREA) || sentry_in(w, l->x, l->y, here / AREA)) rider = true;
            if (l->automove && rider) {
                if (l->z <= l->lo + .01f && l->automove != 2) l->dir = 1;
                else if (l->z >= l->hi - .01f && l->automove != 1) l->dir = 2;
                if (l->dir) l->pause = .5f;
            }
            continue;
        }
        int k = (int)floorf(l->z + .0005f), old = idx3(l->x, l->y, k), nk;
        float nz;
        if (l->dir == 1) {
            if (l->z >= l->hi - .0005f) { l->dir = l->nup > 2 ? 0 : l->nup; l->pause = 1; continue; }
            if (l->z - k < .001f && (barred(w, l, k + 1) || (!l->carry && burdened(w, l, k)))) { l->pause = .1f; continue; }
            nz = fminf(l->z + dt * .9f, l->hi);
            nk = (int)floorf(nz + .0005f);
            if (nk != k && nz < l->hi && barred(w, l, nk + 1)) nz = nk;       /* stops below a closed floor */
            if (nk != k) {                                          /* the cell below shows the piston, as in the original */
                int j = idx3(l->x, l->y, nk);
                carry(w, old, j);
                uint32_t c = w->L.c[old];
                setc(w, j, (w->L.c[j] & ~M_FLOOR) | (c & M_FLOOR));
                setc(w, old, (c & ~(M_FLOOR | M_BLOCK)) | C_BLOCK | 7u << 11);
                w->anim[old][1] = 0; old = j; k = nk;
            }
        } else {
            if (l->z <= l->lo + .0005f) { l->dir = l->ndown > 2 ? 0 : l->ndown; l->pause = 1; continue; }
            nz = fmaxf(l->z - dt * .9f, l->lo);
            nk = (int)floorf(nz + .0005f);
            if (nk != k) {
                int j = idx3(l->x, l->y, nk);
                if (w->L.c[j] & C_MOVES) { l->pause = .3f; continue; }
                uint32_t c = w->L.c[old];
                setc(w, j, (w->L.c[j] & ~(M_FLOOR | M_BLOCK | C_OPAQUE)) | (c & M_FLOOR));       /* the piston makes room */
                carry(w, old, j);
                c = w->L.c[old];
                setc(w, old, c & ~M_FLOOR);
                w->anim[old][1] = 0; old = j; k = nk;
            }
        }
        float dz = nz - l->z;
        bool ride[4];
        for (int q = 0; q < 4; q++) ride[q] = onlift(l, &w->ch[q], .05f, .25f) && w->ch[q].vz <= .1f;
        l->z = nz;
        w->anim[old][1] = (uint8_t)clampf((nz - k) * 255 + .5f, 0, 255);
        w->dirty = true;
        for (int q = 0; q < 4; q++) if (ride[q]) { hum = true; w->ch[q].z = dz > 0 ? fmaxf(w->ch[q].z, nz) : nz; w->ch[q].ground = true; w->ch[q].vz = 0; }
    }
    if (hum && !w->liftsound) snd_sfx(SB_EXTRA, 9, V_LIFT, 40, 412, SP_NONE); else if (!hum && w->liftsound) snd_stop(V_LIFT);
    w->liftsound = hum;
}

/* ---------------------------------------------------------------- characters */
static void arrive(World *w, Char *c)           /* events of the cell the character is in */
{
    int ix = (int)floorf(c->x), iy = (int)floorf(c->y), iz = (int)floorf(c->z + .3f);
    if (!in3(ix, iy, iz)) return;
    int i = idx3(ix, iy, iz), o = c->lastcell;
    if (i == o) return;
    uint32_t k = w->L.c[i];
    int b = blk(k);
    c->lastcell = i;
    for (int k = 0; k < w->L.ntrig; k++) if (w->L.trig[k] == (uint32_t)i) {                /* somebody remarks on the place, once */
        int at = w->L.trigat[k];
        w->L.trig[k] = ~0u;
        if (at + 10 < (int)sizeof w->L.story) talk_text(w, w->L.story + at + 8, (int)(c - w->ch));
    }
    w->L.c3[i] &= ~(1u << 29);                                  /* where people have been monsters may follow */
    uint32_t boom = mine_blow(w, i);
    if (boom) { c->flash = 1; c->flashcol[0] = 1; c->flashcol[1] = .15f; c->flashcol[2] = .1f; if (!c->dead) player_hurt(w, (int)(c - w->ch), (int)boom); if (c->dead) return; }
    if (o >= 0 && !(w->L.c[o] & C_MOVES)) floor_switch(w, o, false);       /* a block that has been pulled keeps it down */
    floor_switch(w, i, true);
    if (b == B_HEAL) { c->flash = 1; c->flashcol[0] = .1f; c->flashcol[1] = 1; c->flashcol[2] = .3f; snd_sfx(SB_CHIP, 3, side(w, c), 50, 200, SP_NONE); }
    if (b == B_EXIT && w->goal) {                               /* out of the mission: gone for everybody who is still inside */
        if (!w->nexit++) c->experience = c->experience > 59500 ? 60000 : c->experience + 500;
        c->exited = c->dead = true; c->deadt = 0; c->win = WIN_VIEW; c->vx = c->vy = 0; c->poison = 0; c->burst = 0; c->flash = 1; c->flashcol[0] = .6f; c->flashcol[1] = .8f; c->flashcol[2] = 1;
        for (int n = 0; n < 60 && w->fx; n++) padd(w, 0, c->x + srnd() * .25f, c->y + srnd() * .25f, c->z + frnd(), srnd() * .3f, srnd() * .3f, frnd(), .5f + frnd() * .6f, .02f, n & 1 ? 17 : 1);
        light(w, c->x, c->y, c->z + .5f, 1, 2.2f, 3, 4, .6f); snd_sfx(SB_CHIP, 3, side(w, c), 63, 683, SP_NONE);
        return;
    }
    if (b == B_EXIT) { c->flash = 1; c->flashcol[0] = .6f; c->flashcol[1] = .8f; c->flashcol[2] = 1; snd_sfx(SB_CHIP, 3, side(w, c), 63, 683, SP_NONE); }
    if (b == B_TELEPORT) {
        int t = (w->L.c3[i] & 0xFFFF) >> 2;
        if (t >= CELLS || (w->L.c[t] & C_BLOCK)) return;
        snd_sfx(SB_CHIP, 3, side(w, c), 63, 683, SP_NONE);
        for (int q = 0; q < 2; q++) {
            for (int n = 0; n < 60 && w->fx; n++)
                padd(w, 0, c->x + srnd() * .25f, c->y + srnd() * .25f, c->z + frnd(), srnd() * .3f, srnd() * .3f, frnd(), .5f + frnd() * .6f, .02f, n & 1 ? 17 : 1);
            light(w, c->x, c->y, c->z + .5f, 1, 2.2f, 3, 4, .6f);
            c->x = t % AREA % MW + .5f; c->y = t % AREA / MW + .5f; c->z = t / AREA;
        }
        c->vx = c->vy = 0; c->lastcell = t; c->flash = 1; c->flashcol[0] = .4f; c->flashcol[1] = .8f; c->flashcol[2] = 1;
    }
}

void walk(World *w, Char *c, float wx, float wy, bool jump, float dt)
{
    {                                                       /* a block pushed to the foot of a staircase makes its upper half level ground: whoever stands there goes up with it and does not sink in */
        const int X = (int)floorf(c->x), Y = (int)floorf(c->y), Z = (int)floorf(c->z + .01f);
        const float r = in3(X, Y, Z) ? rampat(w, X, Y, Z, w->L.c[idx3(X, Y, Z)], c->x - X, c->y - Y) : -1;
        if (r > 0 && Z + r > c->z + .34f && blk(cellat(w, X, Y, Z + 1)) > 1) { c->z = Z + r; c->vz = 0; c->ground = true; }
    }
    if (c->ground) c->fallz = c->z;
    float k = 1 - expf(-dt * 12);
    c->vx += (wx - c->vx) * k; c->vy += (wy - c->vy) * k;
    float mx = c->vx * dt, my = c->vy * dt;
    int hit = -1, n = 1 + (int)(hypotf(mx, my) / .08f);
    mx /= n; my /= n;
    for (int i = 0; i < n; i++) {
        int h1 = -1, h2 = -1, sx = -1;
        if (blocked(w, c->x, c->y, c->z, &sx) && sx >= 0) {             /* overlapping an edge, e.g. after stepping off a ledge: slide clear of it */
            float ex = sx % AREA % MW, ey = sx % AREA / MW, dx = c->x - clampf(c->x, ex, ex + 1), dy = c->y - clampf(c->y, ey, ey + 1), d = hypotf(dx, dy);
            if (d < 1e-4f) { dx = c->x - ex - .5f; dy = c->y - ey - .5f; d = hypotf(dx, dy) + 1e-4f; }
            dx /= d; dy /= d;
            float in = mx * dx + my * dy, nx, ny;
            if (in < 0) { mx -= in * dx; my -= in * dy; }
            nx = c->x + mx + dx * 1.6f * dt / n; ny = c->y + my + dy * 1.6f * dt / n;
            if (!solidpt(w, nx, ny, c->z + .33f) && !solidpt(w, nx, ny, c->z + .7f)) { c->x = nx; c->y = ny; }
            hit = sx;
        } else {
            if (!blocked(w, c->x + mx, c->y, c->z, &h1)) c->x += mx; else { c->vx = 0; mx = 0; hit = h1; }
            if (!blocked(w, c->x, c->y + my, c->z, &h2)) c->y += my; else { c->vy = 0; my = 0; hit = h2; }
        }
        float g = world_floor(w, c->x, c->y, c->z + .34f);
        if (c->ground && g >= c->z - .34f) c->z = g;
    }
    for (int i = 0; i < w->nmon; i++) {                     /* nobody walks through a monster */
        const Monster *m = &w->mon[i];
        float dx = c->x - m->x, dy = c->y - m->y, d = hypotf(dx, dy);
        int h;
        if (!m->on || d > .52f || d < 1e-3f || fabsf(m->z - c->z) > .8f) continue;
        float nx = m->x + dx / d * .52f, ny = m->y + dy / d * .52f;
        if (!blocked(w, nx, ny, c->z, &h)) { c->x = nx; c->y = ny; }
    }
    for (int i = 0; i < MAXSENTRY; i++) {
        const Sentry *m = &w->sentry[i];
        float dx = c->x - m->x - .5f, dy = c->y - m->y - .5f, d = hypotf(dx, dy);
        int h;
        if (!m->on || d > .42f || d < 1e-3f || fabsf(m->z - c->z) > .8f) continue;
        float nx = m->x + .5f + dx / d * .42f, ny = m->y + .5f + dy / d * .42f;
        if (!blocked(w, nx, ny, c->z, &h)) { c->x = nx; c->y = ny; }
    }
    c->x = clampf(c->x, .3f, MW - .3f); c->y = clampf(c->y, .3f, MW - .3f);
    if (hit >= 0 && (blk(w->L.c[hit]) == 20 || blk(w->L.c[hit]) == 21)) opendoor(w, c, hit, false);
    float ws = waterz(w, c->x, c->y, c->z + .05f), g = world_floor(w, c->x, c->y, c->z + .34f), depth = ws > 0 ? ws - c->z : 0;
    bool swim = depth > .85f || (jump && depth > .6f && (c->underwater || !c->ground)), climb = false;          /* whoever wants up gets the head out, also where the water is just one cell deep */
    float push = hypotf(wx, wy);
    if (depth > .25f && hit >= 0 && push > .3f && c->pitch > -.35f && !c->dive) {       /* whoever looks down wants to dive */
                  /* in the water in front of an edge that lies below the surface: pull up onto it */
        float tx = c->x + wx / push * .14f, ty = c->y + wy / push * .14f;
        int h;
        for (float o = .05f; o < 1 && c->z + o < ws + .12f && !climb; o += .07f) if (!blocked(w, tx, ty, c->z + o, &h) && !blocked(w, c->x, c->y, c->z + o, &h) && world_floor(w, c->x + wx / push * .36f, c->y + wy / push * .36f, c->z + o + .34f) > c->z + .2f) climb = true;
    }
    if (swim) {                                             /* look down or up to dive or rise, A rises, otherwise sink slowly; on the ground walk as on land */
        float v = hypotf(wx, wy), want = jump ? 1.3f : -.55f;
        if (!jump && v > .3f && fabsf(c->pitch) > .12f) want = sinf(c->pitch) * v * 1.1f;
        if (!jump && hit >= 0 && v > .3f) {                 /* pushed against an edge: slip through an opening a little above or below */
            float tx = c->x + wx / v * .12f, ty = c->y + wy / v * .12f;
            int h;
            for (float o = .1f; o < .75f; o += .1f) {
                if (!blocked(w, tx, ty, c->z - o, &h) && !blocked(w, c->x, c->y, c->z - .06f, &h)) { want = -1.6f; break; }
                if (!blocked(w, tx, ty, c->z + o, &h) && c->z + o + .3f < ws) { want = 1.6f; c->ground = false; break; }
            }
        }
        if (c->ground && want > 0) c->ground = false;
        c->vz += (want - c->vz) * (1 - expf(-dt * 5));
        if (c->vz > .25f && c->z + EYE > ws) c->vz = .25f;
    } else c->vz -= 7 * dt;
    if (c->ground) c->vz = fminf(c->vz, 0);
    if (climb) { c->vz = 1.9f; c->ground = false; }
    float z = c->z + c->vz * dt;
    if (c->vz > 0) {
        uint32_t u = cellat(w, (int)floorf(c->x), (int)floorf(c->y), (int)floorf(z + .88f));
        if (blk(u) <= 1 || ((u & C_FLOOR) && floorf(z + .88f) > floorf(c->z + .88f))) { z = c->z; c->vz = 0; }
    }
    if (c->ground || swim || depth > .7f || c->vz > 0) c->fallz = fmaxf(c->z, z);
    if (g >= 0 && z <= g) {
        if (c->vz < -3.5f) c->shake = fmaxf(c->shake, .4f);
        int levels = (int)(c->fallz - g + .3f);
        if (levels > 0 && !c->ground) gear_fall(w, (int)(c - w->ch), levels, cellat(w, (int)floorf(c->x), (int)floorf(c->y), (int)floorf(g + .3f)));
        c->fallz = g;
        z = g; c->vz = 0; c->ground = true;
    } else if (z > g + .02f) c->ground = false;
    if (z < 0) { z = 0; c->vz = 0; c->ground = true; }
    c->z = z;
    float v = hypotf(c->vx, c->vy);
    if (c->ground) c->stepd += v * dt;
    if (c->stepd > .95f) { c->stepd = 0; snd_sfx(SB_CHIP, 8, side(w, c), 63, c->steptone, SP_NORMAL); }         /* one footstep per cell */
    c->bumpt -= dt; c->paint -= dt;
    if (hit >= 0 && hypotf(wx, wy) > 1.5f && v < .6f) { if (c->bumpt <= 0) snd_sfx(SB_CHIP, 9, side(w, c), 63, 428, SP_NORMAL); c->bumpt = .5f; }
    c->bob += v * dt * 4.2f;
    c->bobamp += ((c->ground ? fminf(v / 2.5f, 1) : 0) - c->bobamp) * (1 - expf(-dt * 8));
    bool uw = ws > 0 && c->z + EYE < ws;
    if (uw != c->underwater && w->fx)
        for (int i = 0; i < 25; i++) padd(w, 1, c->x + srnd() * .2f, c->y + srnd() * .2f, ws, srnd() * .6f, srnd() * .6f, .5f + frnd(), .6f, .016f, 17)->grav = 4;
    c->underwater = uw;
    arrive(w, c);
}

static void impact(World *w, float x, float y, float z, int col)      /* the original impact picture, hung into the world */
{
    Hit *h = &w->hit[w->nhit++ & 15];
    *h = (Hit){ x, y, z, .09f, col, S_HIT + 8 };
}
static void ricochet(const World *w, float x, float y, float z, float dist, bool metal)
{
    int v = 63 - 10 * (int)dist;
    if (v < 8) v = 8;
    (void)w; (void)x; (void)y; (void)z;
    if (frnd() * 65536 <= 20000 && !metal) snd_sfx(SB_EXTRA, 29, V_RICO, v, 128, SP_NORMAL);
    else if (metal) snd_sfx(SB_EXTRA, 11, V_HIT, v, 150, SP_NORMAL);
    else snd_sfx(SB_CHIP, 9, V_HIT, v, 428, SP_NORMAL);
}
static void splash(World *w, float x, float y, float z, float dist, bool casing)        /* a round goes into the water or comes out of it */
{
    static const int DROP[4] = { 1, 17, 17, 17 };
    z += .015f;
    int v = 40 - 7 * (int)dist;
    if (casing) snd_sfx(SB_EXTRA, 4, V_HIT, v < 6 ? 6 : v, 170, SP_NORMAL);
    if (!w->fx) { impact(w, x, y, z, 0x8cf); return; }
    for (int i = 0; i < 12; i++) padd(w, 1, x, y, z, srnd() * .28f, srnd() * .28f, 1.1f + frnd() * 1.7f, .75f, .010f + frnd() * .012f, DROP[i & 3])->grav = 6;      /* a jet */
    for (int i = 0; i < 12; i++) { float a = i * .5236f + frnd() * .3f; padd(w, 1, x + cosf(a) * .03f, y + sinf(a) * .03f, z, cosf(a) * .75f, sinf(a) * .75f, .45f + frnd() * .25f, .35f, .009f, 17)->grav = 4; }     /* and a ring */
    if (!casing) for (int i = 0; i < 3; i++) padd(w, 2, x + srnd() * .04f, y + srnd() * .04f, z + .03f, 0, 0, .35f, .8f, .05f, 17)->grow = .12f;     /* energy weapons make it steam */
}
/* an empty case leaves the gun: kind 0 pistol, 1 rifle, 2 long .44, 3 shot shell, 4 grenade; drop = shaken out while reloading */
void eject(World *w, int who, int kind, bool drop)
{
    const Char *c = &w->ch[who];
    float rx = cosf(c->yaw), ry = sinf(c->yaw), sp = sinf(c->pitch), cq = cosf(c->pitch), fx = sinf(c->yaw) * cq, fy = -cosf(c->yaw) * cq, ux = -sinf(c->yaw) * sp, uy = cosf(c->yaw) * sp;
    float pr = g_hold ? .20f : .03f, pu = g_hold ? -.075f : -.1f, o = drop ? (frnd() - .5f) * .7f : .8f + frnd() * 1.1f, v = drop ? .1f + frnd() * .4f : .1f + frnd() * .5f;
    if (!w->fx) return;
    w->shell[w->nshell++ % MAXSHELL] = (Shell){ true, false, true, c->x + fx * .4f + rx * pr + ux * pu, c->y + fy * .4f + ry * pr + uy * pu, c->z + EYE + sp * .4f + cq * pu - (drop ? .1f : 0),
        rx * o + fx * v + c->vx, ry * o + fy * v + c->vy, drop ? -.2f - frnd() * .4f : 1.1f + frnd() * .6f, frnd() * 6.28f, 9 + frnd() * 14, kind };
}
int facing(float fig, float view)        /* picture number: 0 front, 1 looks left, 2 looks right, 3 back */
{
    static const int IMG[4] = { 3, 2, 0, 1 };
    return IMG[(int)floorf(remainderf(fig - view, 6.2831853f) / 1.5707963f + 4.5f) & 3];
}
int mon_pic(const World *w, const Monster *m, float view)
{
    const int pic = facing(m->yaw, view);
    return m->bite > 0 && !pic && w->L.spr[S_BITE + m->kind].w ? S_BITE + m->kind : S_MON + m->kind * 4 + pic;
}
/* what is seen can be hit: distance of the line from the middle of the picture, which is not always in the middle of the field, and half its width */
static bool across(const World *w, const Monster *m, const Char *c, float x, float y, const Sprite **q, float *off, float *rad)
{
    const Sprite *s = *q = &w->L.spr[mon_pic(w, m, c->yaw)];
    const float u = (s->ox + s->cw * .5f) * FIGS;
    *rad = fmaxf(.16f, s->cw * .5f * FIGS + .02f); *off = hypotf(x - m->x - cosf(c->yaw) * u, y - m->y - sinf(c->yaw) * u);
    return *off < *rad;
}
static bool clear_to(const World *w, float x, float y, float z, float dx, float dy, float dz, float t)       /* nothing solid on the way */
{
    for (float k = .04f; k < t - .05f; k += .04f) if (solidpt(w, x + dx * k, y + dy * k, z + dz * k)) return false;
    return true;
}
bool shot_free(const World *w, float x0, float y0, float z0, float x1, float y1, float z1)      /* would a round get there? the same small steps and the same things in the way as in shoot() */
{
    const float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0, d = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-6f;
    for (float t = .02f; t < d - .16f; t += .02f) {
        const float x = x0 + dx * t / d, y = y0 + dy * t / d, z = z0 + dz * t / d;
        const uint32_t k = cellat(w, (int)floorf(x), (int)floorf(y), (int)floorf(z));
        if (border(k) || solidpt(w, x, y, z) || (blk(k) == B_SCENERY && hypotf(x - floorf(x) - .5f, y - floorf(y) - .5f) < .09f)) return false;
    }
    return true;
}
#define EGGR .27f                                /* closed eggs: as wide and high as their picture */
#define EGGH .55f
void shoot(World *w, int who, float spread, float damage, int col, int round)
{
    const bool casing = round == 1;                              /* sounds and splashes once per shot; holes from every pellet */
    Char *c = &w->ch[who];
    float sa = frnd() * 6.28f, sr = sqrtf(frnd()) * spread;
    float yaw = c->yaw + cosf(sa) * sr, pt = c->pitch + sinf(sa) * sr, cp = cosf(pt), dx = sinf(yaw) * cp, dy = -cosf(yaw) * cp, dz = sinf(pt);
    float ex = c->x, ey = c->y, ez = c->z + EYE, rx = cosf(c->yaw), ry = sinf(c->yaw), lr, lg, lb;
    rgb12(col, &lr, &lg, &lb);
    light(w, ex + dx * .35f, ey + dy * .35f, ez - .05f, .5f + lr * 2.6f, .4f + lg * 2.1f, .2f + lb * 1.9f, 5.5f, .09f);
    if (w->fx) {
        /* where the muzzle and the ejection port of the gun picture are on the screen, half an arm's length ahead */
        float sp = sinf(c->pitch), cq = cosf(c->pitch), fx = sinf(c->yaw) * cq, fy = -cosf(c->yaw) * cq, ux = -sinf(c->yaw) * sp, uy = cosf(c->yaw) * sp;
        float mr = g_hold ? .173f : 0, mu = g_hold ? -.09f : -.02f;
        padd(w, 2, ex + fx * .52f + rx * mr + ux * mu, ey + fy * .52f + ry * mr + uy * mu, ez + sp * .52f + cq * mu, fx * .5f + c->vx, fy * .5f + c->vy, .16f, .5f, .012f, 2)->grow = .07f;
    }
    float tm = 99;
    int hm = -1;
    for (int i = 0; i < w->nmon; i++) {
        Monster *m = &w->mon[i];
        if (!m->on) continue;
        float t = ((m->x - ex) * dx + (m->y - ey) * dy) / (dx * dx + dy * dy + 1e-6f);
        if (t < .1f || t > tm) continue;
        const Sprite *q; float off, rad;
        /* a body is as deep as it is wide: seen from above the flat picture is only a line */
        if (!across(w, m, c, ex + dx * t, ey + dy * t, &q, &off, &rad)) continue;
        float pz = ez + dz * t - m->z, lo = q->oz * FIGS - .04f, hi = (q->oz + q->ch) * FIGS + .04f;
        float dt = sqrtf(rad * rad - off * off) / sqrtf(dx * dx + dy * dy + 1e-6f), a = pz - fabsf(dz) * dt, b = pz + fabsf(dz) * dt;
        if (b > lo && a < hi) { tm = t; hm = i; }
    }
    if (hm < 0 && pt < .2f) {                                     /* in the original everything straight ahead is hit, however flat it is ($15684): a shot that would pass over it goes down to it */
        float down = dz;
        for (int i = 0; i < w->nmon; i++) {
            Monster *m = &w->mon[i];
            if (!m->on || fabsf(m->z - c->z) > .6f) continue;
            const float t = ((m->x - ex) * dx + (m->y - ey) * dy) / (dx * dx + dy * dy + 1e-6f); const Sprite *q; float off, rad;
            if (t < .1f || t > tm || !across(w, m, c, ex + dx * t, ey + dy * t, &q, &off, &rad) || ez + dz * t - m->z < (q->oz + q->ch) * FIGS) continue;
            const float d = (m->z + (q->oz + q->ch * .7f) * FIGS - ez) / t;
            if (clear_to(w, ex, ey, ez, dx, dy, d, t)) { tm = t; hm = i; down = d; }
        }
        for (int z = (int)floorf(c->z + .3f), cell = z * AREA; w->human[who] && hatches(&w->L) && cell < (z + 1) * AREA; cell++) {    /* the same with closed eggs ($156ca); stray rounds of companions open none */
            if ((w->L.c[cell] & M_AUX) != C_AUX) continue;
            const float X = cell % AREA % MW + .5f - ex, Y = cell % AREA / MW + .5f - ey, t = (X * dx + Y * dy) / (dx * dx + dy * dy + 1e-6f);
            if (t < .1f || t > tm || ez + dz * t - z < EGGH || hypotf(dx * t - X, dy * t - Y) >= EGGR) continue;
            const float d = (z + EGGH * .7f - ez) / t;
            if (clear_to(w, ex, ey, ez, dx, dy, d, t - EGGR)) { tm = t; hm = -1; down = d; }
        }
        dz = down;
        if (hm < 0) tm = 99;
    }
    Sentry *hs = NULL;
    for (int i = 0; i < MAXSENTRY; i++) {
        Sentry *s = &w->sentry[i];
        float t = ((s->x + .5f - ex) * dx + (s->y + .5f - ey) * dy) / (dx * dx + dy * dy + 1e-6f), pz = ez + dz * t - s->z;
        if (s->on && t > .1f && t < tm && hypotf(ex + dx * t - s->x - .5f, ey + dy * t - s->y - .5f) < .13f && pz > 0 && pz < .7f) { tm = t; hs = s; hm = -1; }
    }
    int hf = -1;                                                  /* $15ad2: somebody of the team in the way; companions never did it on purpose, so their rounds pass */
    for (int i = 0; i < 4 && g_friendly && w->human[who]; i++) {
        const Char *f = &w->ch[i];
        if (i == who || f->dead || f->exited) continue;
        const float t = ((f->x - ex) * dx + (f->y - ey) * dy) / (dx * dx + dy * dy + 1e-6f), off = hypotf(ex + dx * t - f->x, ey + dy * t - f->y), rad = .17f;
        if (t < .1f || t > tm || off >= rad) continue;
        const float dt = sqrtf(rad * rad - off * off) / sqrtf(dx * dx + dy * dy + 1e-6f), pz = ez + dz * t - f->z;
        if (pz + fabsf(dz) * dt > 0 && pz - fabsf(dz) * dt < FIGS + .04f) { tm = t; hf = i; hm = -1; hs = NULL; }
    }
    float x = ex, y = ey, z = ez;
    const float S = .02f;
    bool wet = waterz(w, ex, ey, ez) > ez, plop = wet;
    for (float t = 0; t < 40; t += S) {
        float ox = x, oy = y, oz = z;
        x += dx * S; y += dy * S; z += dz * S;
        if (hs && t >= tm) { sparks(w, ox, oy, oz, -dx, -dy, 0, 12); if (casing) ricochet(w, x, y, z, t, true); sentry_wound(w, hs, (uint32_t)damage); return; }
        if (hf >= 0 && t >= tm) {
            Char *f = &w->ch[hf];
            const bool mech = f->race == 1 || f->race == 4;
            if (mech) sparks(w, ox, oy, oz, -dx, -dy, 0, 12); else blood(w, x, y, z, 16, 9, 14);
            impact(w, ox - dx * .05f, oy - dy * .05f, oz, col);
            if (casing) ricochet(w, x, y, z, t, mech);
            f->hitdir = atan2f(c->x - f->x, f->y - c->y);
            player_hurt(w, hf, (int)damage);
            if (!f->dead) gear_wear(w, f, (uint32_t)damage);
            return;
        }
        if (hm >= 0 && t >= tm) { blood(w, x, y, z, 16, 9, 14); impact(w, ox - dx * .05f, oy - dy * .05f, oz, col); if (casing) snd_sfx(SB_CHIP, 9, V_HIT, t > 5 ? 13 : 63 - 10 * (int)t, 428, SP_NORMAL); const uint8_t *g = item(c->hand.id); mon_shot(w, &w->mon[hm], (uint32_t)damage, who, g && item_isgun(c->hand.id) ? (c->hand.id == 17 ? 7 : g[265]) : 1); return; }
        int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
        if (!in3(ix, iy, iz)) return;
        uint32_t k = w->L.c[idx3(ix, iy, iz)];
        if (border(k)) return;
        float ax = hypotf(x - ix - .5f, y - iy - .5f);
        if ((k & M_AUX) == C_AUX && hatches(&w->L) && ax < EGGR && z - iz < EGGH) { hatch(w, idx3(ix, iy, iz)); return; }
        bool in = (k & C_WATER) && z - iz < WATERH[WATERT(k)];
        if (in != wet && !solidpt(w, x, y, z)) { wet = in; if (in ? !plop : dz > 0) splash(w, x, y, z, t, casing); plop = true; }      /* once on the way in, however the bottom is stepped */
        if (blk(k) == B_SCENERY && ax < .09f) { sparks(w, ox, oy, oz, -dx, -dy, 0, 6); impact(w, ox, oy, oz, col); return; }
        if (solidpt(w, x, y, z)) {
            float q[3] = { 0, 0, 0 };
            if (!solidpt(w, ox, y, z)) q[0] = dx > 0 ? -1 : 1;
            else if (!solidpt(w, x, oy, z)) q[1] = dy > 0 ? -1 : 1;
            else if (!solidpt(w, x, y, oz) || fabsf(dz) > hypotf(dx, dy)) q[2] = dz > 0 ? -1 : 1;
            else if (fabsf(dx) > fabsf(dy)) q[0] = dx > 0 ? -1 : 1;       /* deep in an inner corner: the wall it came at */
            else q[1] = dy > 0 ? -1 : 1;
            if (wet) { for (int i = 0; i < 5 && w->fx; i++) padd(w, 1, ox + q[0] * .03f, oy + q[1] * .03f, oz + q[2] * .03f, srnd() * .12f, srnd() * .12f, .15f + frnd() * .35f, .5f + frnd() * .6f, .007f + frnd() * .008f, 17)->grav = -.4f; return; }      /* bubbles, no sparks under water */
            if (casing) { int b = blk(k); ricochet(w, x, y, z, t, b == 20 || b == 21); }
            if (ramp(k, x - ix, y - iy) < 0 && blk(k) != 20 && blk(k) != 21) {      /* a hole where the round went in (not on stairs, they slope; not on doors, they move) */
                float a = 0, b = 1;
                for (int i = 0; i < 6; i++) { const float m = (a + b) * .5f; if (solidpt(w, ox + (x - ox) * m, oy + (y - oy) * m, oz + (z - oz) * m)) b = m; else a = m; }
                mark(w, ox + (x - ox) * a, oy + (y - oy) * a, oz + (z - oz) * a, q[0], q[1], q[2], round ? .1f : .14f, round ? 0 : 2);
            }
            sparks(w, ox, oy, oz, q[0], q[1], q[2], 12);
            impact(w, ox + q[0] * .04f, oy + q[1] * .04f, oz + q[2] * .04f, col);
            light(w, ox + q[0] * .1f, oy + q[1] * .1f, oz + q[2] * .1f, .2f + lr, .15f + lg, .05f + lb, 1.8f, .1f);
            return;
        }
    }
}

void launch(World *w, int who, int kind, float v, int col)           /* 0 thrown, 1 launched, 2 rocket, 3 energy ball */
{
    Char *c = &w->ch[who];
    for (int i = 0; i < 16; i++) if (!w->gr[i].on) {
        float a = c->pitch + (kind == 0 ? .18f : kind == 1 ? .05f : 0), cp = cosf(a), k = kind < 2 ? .5f : 0;
        float ox = c->x + sinf(c->yaw) * .1f, oy = c->y - cosf(c->yaw) * .1f, side = kind && g_hold ? .13f : 0;
        if (!solidpt(w, ox + cosf(c->yaw) * side, oy + sinf(c->yaw) * side, c->z + EYE - .12f)) { ox += cosf(c->yaw) * side; oy += sinf(c->yaw) * side; }      /* leaves the barrel beside the eye */
        w->gr[i] = (Grenade){ true, kind, col | (who + 1) << 16, ox, oy, c->z + EYE - .12f, sinf(c->yaw) * cp * v + c->vx * k, -cosf(c->yaw) * cp * v + c->vy * k, sinf(a) * v, kind == 0 ? 1.5f : 4 };
        return;
    }
}

void flame(World *w, int who, float power)                           /* burning stream, hits everything in front up to three cells */
{
    Char *c = &w->ch[who];
    float cp = cosf(c->pitch), dx = sinf(c->yaw) * cp, dy = -cosf(c->yaw) * cp, dz = sinf(c->pitch), rx = cosf(c->yaw), ry = sinf(c->yaw), reach = 1.6f + power * .45f;
    float r0 = g_hold ? .19f : .02f, ex = c->x + dx * .42f + rx * r0, ey = c->y + dy * .42f + ry * r0, ez = c->z + EYE - .12f + dz * .42f;      /* out of the nozzle, towards the middle of the view */
    dx -= rx * r0 * .42f; dy -= ry * r0 * .42f; dz += .04f;
    for (int i = 0; i < (w->fx ? 8 : 4); i++) {
        float v = 4.2f + frnd() * 1.6f;
        Part *p = padd(w, 2, ex, ey, ez, dx * v + srnd() * .55f, dy * v + srnd() * .55f, dz * v + srnd() * .45f + .1f, .4f + frnd() * .28f * power / 4, .03f, 22);
        p->grow = .5f; p->ramp = 2;
    }
    light(w, ex + dx * 1.1f, ey + dy * 1.1f, ez + dz * 1.1f + .1f, 3.4f, 1.7f, .5f, 5.5f, .16f);
    for (int i = 0; i < w->nmon; i++) {
        Monster *m = &w->mon[i];
        float mx = m->x - c->x, my = m->y - c->y, d = hypotf(mx, my);
        if (m->on && d < reach && fabsf(m->z - c->z) < .8f && (d < .5f || (mx * dx + my * dy) / d > .86f) && ray_free(w, c->x, c->y, c->z + .5f, m->x, m->y, m->z + .5f)) mon_wound(w, m, (uint32_t)(14000 * power / 4), who);
    }
    for (int i = 0; i < 4 && g_friendly && w->human[who]; i++) {          /* fire takes four sevenths of what it takes from monsters, like the flying fire of the original */
        const Char *f = &w->ch[i];
        const float mx = f->x - c->x, my = f->y - c->y, d = hypotf(mx, my);
        if (i != who && !f->dead && !f->exited && d < reach && fabsf(f->z - c->z) < .8f && (d < .5f || (mx * dx + my * dy) / d > .86f) && ray_free(w, c->x, c->y, c->z + .5f, f->x, f->y, f->z + .5f)) player_hurt(w, i, (int)(8000 * power / 4));
    }
    for (float t = .3f; t < reach; t += .25f) { int ix = (int)floorf(c->x + dx * t), iy = (int)floorf(c->y + dy * t), iz = (int)floorf(c->z + .3f); if (!in3(ix, iy, iz) || blk(w->L.c[idx3(ix, iy, iz)]) <= 1) break; if (frnd() < .12f) { hatch(w, idx3(ix, iy, iz)); mine_blow(w, idx3(ix, iy, iz)); Sentry *s = sentry_in(w, ix, iy, iz); if (s) sentry_wound(w, s, (uint32_t)(50000 * power / 4)); } }
}

/* automap: every character remembers the cells of its floor it has seen */
static void look(World *w, int who)
{
    Char *c = &w->ch[who];
    int z = (int)floorf(c->z + .35f), m = 1 << (6 + who);
    if (z < 0 || z >= MH) return;
    for (int a = -9; a <= 9; a++) {
        float yaw = c->yaw + a * .085f, dx = sinf(yaw) * .2f, dy = -cosf(yaw) * .2f, x = c->x, y = c->y;
        for (int k = 0; k < 24; k++, x += dx, y += dy) {
            int ix = (int)floorf(x), iy = (int)floorf(y);
            if (!in3(ix, iy, z)) break;
            int i = idx3(ix, iy, z);
            uint32_t q = w->L.c[i];
            w->L.c2[i] |= m;
            if (blk(q) <= 1 || border(q) || ((blk(q) == 20 || blk(q) == 21) && w->anim[i][0] < 128)) break;
        }
    }
}


/* ---------------------------------------------------------------- frame */
static void ambience(World *w, float dt)
{
    static const int FC[7] = { 0, 0, 8, 17, 0, 25, 17 };
    static float acc;
    for (acc += dt * 60; acc > 1; acc -= 1) for (int k = 0; k < 4; k++) {
        Char *c = &w->ch[k];
        float x = c->x + srnd() * 6, y = c->y + srnd() * 6, z = c->z + srnd() * 2 + .6f, f = frnd();
        int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
        if (!in3(ix, iy, iz)) continue;
        int i = idx3(ix, iy, iz);
        uint32_t q = w->L.c[i];
        if ((q & C_BLOCK) || border(q)) continue;
        if (q & C_WATER) { if (c->underwater && f < .5f) padd(w, 0, x, y, z, 0, 0, .3f, 1.5f, .012f, 18); continue; }
        bool sky = (w->L.c3[i] >> 24 & 15) && w->L.sky;
        if (w->L.style == 0 && sky) {
            if (f < .05f) { Part *p = padd(w, 3, x, y, z, srnd() * .15f, srnd() * .15f, srnd() * .08f, 5 + frnd() * 4, .022f, 13); p->rgb[0] = 200; p->rgb[1] = 255; p->rgb[2] = 90; }
        } else if (w->L.style >= 3) {
            if (f < .22f) padd(w, 0, x, y, z, srnd() * .12f, srnd() * .12f, .18f + frnd() * .3f, 3 + frnd() * 2, .012f, f < .11f ? 22 : 9)->ramp = 1;
        } else if (f < .1f) padd(w, 1, x, y, z, srnd() * .06f, srnd() * .06f, -.02f, 5, .008f, 2);
    }
    for (int i = (int)(w->time * 60) % 7; i < CELLS; i += 7) {          /* force fields shed sparks */
        int b = blk(w->L.c[i]);
        if ((b == 2 || b == 3 || b == 5 || b == 6) && frnd() < dt * 40)
            padd(w, 0, i % AREA % MW + frnd(), i % AREA / MW + frnd(), i / AREA + frnd() * .3f, 0, 0, .3f + frnd() * .4f, 1 + frnd(), .014f, FC[b]);
    }
}

static void shells(World *w, float dt)                                  /* fly, hop, and stay where they fall; on a lift they go along */
{
    static int turn;
    turn++;
    for (int i = 0; i < MAXSHELL; i++) {
        Shell *e = &w->shell[i];
        if (!e->on) continue;
        if (e->rest) {
            if ((i + turn) % 16) continue;
            float g = world_floor(w, e->x, e->y, e->z + .2f);
            if (g < 0) e->on = false; else if (g > e->z + .004f) e->z = g; else if (g < e->z - .02f) { e->rest = false; e->vz = 0; }
            continue;
        }
        bool wet = waterz(w, e->x, e->y, e->z) > 0;
        e->vz -= 6 * dt; e->turn += e->spin * dt;
        if (wet) { float k = expf(-dt * 6); e->vx *= k; e->vy *= k; e->vz = fmaxf(e->vz, -.7f); }
        float x = e->x + e->vx * dt, y = e->y + e->vy * dt, z = e->z + e->vz * dt;
        if (solidpt(w, x, e->y, e->z + .02f)) { e->vx *= -.4f; x = e->x; }
        if (solidpt(w, x, y, e->z + .02f)) { e->vy *= -.4f; y = e->y; }
        float g = world_floor(w, x, y, e->z + .12f);
        if (g >= 0 && z <= g) {
            z = g; e->vx *= .55f; e->vy *= .55f; e->spin *= .5f;
            if (e->vz > -.7f || wet) { e->rest = true; e->vx = e->vy = e->vz = 0; } else e->vz *= -.38f;
        }
        if (z < 0 || !in3((int)floorf(x), (int)floorf(y), 0)) { e->on = false; continue; }
        e->x = x; e->y = y; e->z = z;
    }
}
static void particles(World *w, float dt)
{
    for (int i = 0; i < w->npart;) {
        Part *p = &w->part[i];
        if ((p->life -= dt) <= 0) { *p = w->part[--w->npart]; continue; }
        i++;
        p->vz -= p->grav * dt; p->size += p->grow * dt;
        if (p->type == 2) { float k = expf(-dt * 2.2f); p->vx *= k; p->vy *= k; }
        if (p->type == 3) { p->vx += srnd() * dt * .9f; p->vy += srnd() * dt * .9f; p->vz += srnd() * dt * .5f; }
        float x = p->x + p->vx * dt, y = p->y + p->vy * dt, z = p->z + p->vz * dt;
        if (p->type == 2) { if (!solidpt(w, x, y, z)) { p->x = x; p->y = y; p->z = z; } continue; }
        if (solidpt(w, x, p->y, p->z)) { p->vx *= -.4f; x = p->x; }
        if (solidpt(w, x, y, p->z)) { p->vy *= -.4f; y = p->y; }
        if (solidpt(w, x, y, z)) { p->vz *= -.35f; p->vx *= .6f; p->vy *= .6f; z = p->z; }
        p->x = x; p->y = y; p->z = z;
    }
}

static void trail(World *w, const Char *c)
{
    float *t = w->ntrail ? w->trail[w->ntrail - 1] : NULL;
    if (t && hypotf(hypotf(t[0] - c->x, t[1] - c->y), t[2] - c->z) <= .1f) return;
    if (w->ntrail == 4096) {
        memmove(w->trail, w->trail + 2048, 2048 * sizeof w->trail[0]); w->ntrail = 2048;
        for (int q = 0; q < 4; q++) w->ch[q].trail = w->ch[q].trail > 2048 ? w->ch[q].trail - 2048 : 0;
    }
    t = w->trail[w->ntrail++]; t[0] = c->x; t[1] = c->y; t[2] = c->z;
}

void world_visuals(World *w, float dt)
{
    int wet = -1;                                                   /* endless sound of the place, or water as soon as one of the four stands in it; in the original the dead count as well */
    particles(w, dt);
    shells(w, dt);
    for (int i = 0; i < 4 && wet < 0; i++) if (!w->ch[i].dead) { uint32_t c = cellat(w, (int)floorf(w->ch[i].x), (int)floorf(w->ch[i].y), (int)floorf(w->ch[i].z + .3f)); if (!border(c) && (c & C_WATER)) wet = WATERT(c); }
    snd_ambience(w->L.atmos, wet);
}
void world_step(World *w, const Input in[4], const bool human[4], float dt)
{
    if (dt > .05f) dt = .05f;
    for (int i = 0; i < 4; i++) w->human[i] = human[i];
    bool in_use[4] = { false };
    w->time += dt; w->msgt -= dt;
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i];
        c->recoil *= expf(-dt * 14); c->shake = fmaxf(0, c->shake - dt * 1.6f); c->flash = fmaxf(0, c->flash - dt * 2.5f); c->gcool -= dt;
        c->claw = fmaxf(0, c->claw - dt);
        g_mark[i] = c->dead ? 0 : fmaxf(0, g_mark[i] - dt / .08f);
        if (c->exited && w->goal) { c->deadt += dt; continue; }
        if (c->dead) { c->deadt += dt; c->pitch += (.5f - c->pitch) * (1 - expf(-dt * 3)); c->fireshow = 0; continue; }
        /* in the original until something healing is eaten; here (a player) it is over once it has cost half of the life bar */
        int *toll = s_toll;
        if (!c->poison) toll[i] = 0;
        else if ((c->poisont -= dt) <= 0) {
            int q = c->poison;
            c->poisont = c->physique / 50.f;
            if (!g_strict) { if (q > 32768 - toll[i]) q = 32768 - toll[i]; toll[i] += q; }
            if (toll[i] >= 32768) { c->poison = 0; c->poisont = 0; say(w, "DAS GIFT LÄSST NACH"); }
            hurt(w, c, q);
            if (c->dead) continue;
        }
        if ((c->seent -= dt) < 0) { c->seent = .1f; look(w, i); }
        gear_step(w, i, dt);
        if (!human[i] && i != w->active) { companion(w, i, dt); continue; }
        const Input *k = &in[i];
        c->yaw = remainderf(c->yaw + k->lookx, 6.2831853f); c->pitch = clampf(c->pitch + k->looky, -1.35f, 1.35f);
        float m = hypotf(k->mx, k->my), s = (k->run ? 4.f : 2.6f) / (m > 1 ? m : 1), fx = sinf(c->yaw), fy = -cosf(c->yaw), rx = cosf(c->yaw), ry = sinf(c->yaw);
        if (c->underwater) s *= .6f;
        if (c->pullt <= 0) walk(w, c, (fx * k->my + rx * k->mx) * s, (fy * k->my + ry * k->mx) * s, k->jump, dt); else { c->fallz = c->z; arrive(w, c); }
        if (k->use && items_socket(w, i)) { in_use[i] = true; }
        Input own_ = *k;
        int near = k->use ? items_near(w, c) : -1;
        if (near >= 0 && !items_cantake(w, c, near)) near = -1;        /* too heavy or no room: the sign appears, but the key still works on what is in front */
        if (k->use && !in_use[i] && near < 0 && block_push(w, i)) in_use[i] = true;
        if (k->reload && c->win == WIN_VIEW && block_pull(w, i)) own_.reload = false;
        k = &own_;
        bool thing = k->use && !in_use[i] && near >= 0;
        items_step(w, i, k, true, dt);
        if ((k->use && !thing && !in_use[i]) || k->force) use(w, c, k->force);
        if (i == w->active) trail(w, c); else if (human[i]) order_trail(w, i);
    }
    doors(w, dt);
    lifts(w, dt);
    block_step(w, dt);
    mon_step(w, dt);
    for (int i = 0; i < 16; i++) {
        Grenade *g = &w->gr[i];
        if (!g->on) continue;
        if (g->kind < 2) g->vz -= (g->kind ? 3.5f : 6) * dt;
        bool boom = (g->fuse -= dt) <= 0;
        int n = 1 + (int)(hypotf(hypotf(g->vx, g->vy), g->vz) * dt / .05f);
        for (int q = 0; q < n && !boom; q++) {
            float x = g->x + g->vx * dt / n, y = g->y + g->vy * dt / n, z = g->z + g->vz * dt / n;
            if (g->kind) {                                          /* goes off where it hits */
                if (solidpt(w, x, y, z)) { boom = true; break; }
                for (int k = 0; k < w->nmon; k++) { Monster *m = &w->mon[k]; if (m->on && hypotf(m->x - x, m->y - y) < .3f && z > m->z - .05f && z < m->z + .95f) boom = true; }
                for (int k = 0; k < 4; k++) { const Char *c = &w->ch[k]; if (k != (g->col >> 16) - 1 && !c->dead && hypotf(c->x - x, c->y - y) < .3f && z > c->z && z < c->z + .95f) boom = true; }
            } else {
                if (solidpt(w, x, y, z) && hypotf(hypotf(g->vx, g->vy), g->vz) > 1.2f) snd_sfx(SB_EXTRA, 28, V_MISC, hearing(w, x, y, z), 153, SP_NONE);
                if (solidpt(w, x, g->y, g->z)) { g->vx *= -.5f; x = g->x; }
                if (solidpt(w, x, y, g->z)) { g->vy *= -.5f; y = g->y; }
                if (solidpt(w, x, y, z)) { g->vz *= -.4f; g->vx *= .75f; g->vy *= .75f; z = g->z; }
            }
            g->x = x; g->y = y; g->z = z;
            if (!in3((int)floorf(x), (int)floorf(y), (int)floorf(z))) boom = true;
        }
        if (w->fx && frnd() < dt * (g->kind == 2 ? 120 : 40)) {
            Part *p = padd(w, 2, g->x, g->y, g->z, srnd() * .1f, srnd() * .1f, .1f, g->kind == 2 ? 1 : .6f, .03f, g->kind == 3 ? 8 : 2);
            p->grow = g->kind == 2 ? .16f : .08f;
            if (g->kind >= 2) { p = padd(w, 0, g->x, g->y, g->z, srnd() * .5f, srnd() * .5f, srnd() * .5f, .3f, .02f, g->kind == 3 ? 8 : 1); p->ramp = g->kind == 2; }
        }
        if (g->kind >= 2) { float r, gg, b; rgb12(g->col, &r, &gg, &b); light(w, g->x, g->y, g->z, .4f + r * 1.6f, .3f + gg * 1.6f, .2f + b * 1.6f, 3.5f, .05f); }
        if (boom) { g->on = false; explode(w, g->x, g->y, g->z + .05f, g->kind, fabsf(g->vx) > fabsf(g->vy) ? (g->vx > 0 ? 1 : 3) : g->vy > 0 ? 2 : 0, g->kind == 3 ? g->col & 0xFFF : 0, (g->col >> 16) - 1); }
    }
    for (int i = 0; i < 16; i++) w->hit[i].life -= dt;
    for (int i = 0; i < MAXLIGHT; i++) if (w->lt[i].life > 0) w->lt[i].life -= dt;
    if (w->fx) ambience(w, dt);
    world_visuals(w, dt);
    if (frnd() < dt * 10 * 101 / 65536) snd_sfx(SB_EXTRA, 4, V_DRIP, 32, 128, SP_NONE);                                      /* now and then a drop falls */
    if (frnd() < dt * 10 * 101 / 65536) snd_sfx(SB_EXTRA, 16, V_AIR, 30 + (int)(frnd() * 32), 450, SP_WIDE);      /* and thunder rolls */
}

bool world_load(World *w, int map)
{
    memset(s_toll, 0, sizeof s_toll); memset(g_mark, 0, sizeof g_mark);
    static Level tmp;
    tmp = w->L;
    int fx = w->fx, act = w->active, mode = w->monmode;
    bool fol = w->follow;
    if (!level_load(&tmp, map)) { w->L = tmp; return false; }
    memset(w, 0, sizeof *w);
    w->L = tmp; w->monmode = mode; w->fx = fx; w->follow = fol; w->active = act;
    for (int i = 0; i < 32; i++) {
        const uint8_t *d = w->L.doors[i], *l = w->L.lifts[i];
        int p = be16(d);
        if (p && p / 4 < CELLS) {
            Door *o = &w->door[i];
            o->cell = p / 4; o->on = true; o->delay = (int8_t)d[8] > 0 ? d[8] * .12f : 0; o->locked = d[3] == 3; o->remote = d[11] == 255; o->key = d[10];
        }
        p = be16(l);
        if (p && p / 4 < CELLS) {
            Lift *o = &w->lift[i];
            int c = p / 4, z = c / AREA;
            o->on = true; o->x = c % AREA % MW; o->y = c % AREA / MW; o->z = z;
            o->lo = z + l[3] - l[2]; o->hi = z + l[4] - l[2]; o->dir = l[5] > 2 ? 0 : l[5]; o->carry = l[6]; o->nup = l[7]; o->ndown = l[8]; o->automove = l[9];
            if (o->hi > MH - 1) o->hi = MH - 1;
            if (o->lo < 0) o->lo = 0;
        }
    }
    for (int i = 0; i < CELLS; i++) {                                   /* doors without a table entry simply open */
        int b = blk(w->L.c[i]);
        if ((b != 20 && b != 21) || door_at(w, i)) continue;
        for (int k = 0; k < 32; k++) if (!w->door[k].on) { memset(&w->door[k], 0, sizeof w->door[k]); w->door[k].cell = i; w->door[k].on = true; w->door[k].delay = 3; break; }
    }
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i];
        const uint8_t *s = w->L.start[i];
        data_charname(g_team[i], c->name, true); c->x = s[0] + .5f; c->y = s[1] + .5f; c->z = s[2]; c->lastcell = -1; c->ground = true; c->lamp = false;
        float best = -1;
        for (int d = 0; d < 4; d++) {
            float n = 0;
            for (; n < 12; n++) { uint32_t q = cellat(w, s[0] + DX[d] * ((int)n + 1), s[1] + DY[d] * ((int)n + 1), s[2]); if (blk(q) <= 1 || border(q) || blk(q) == 4) break; }
            if (n > best) { best = n; c->yaw = d * 1.5707963f; }
        }
        c->aimyaw = c->yaw; c->turnwait = 2 + i; c->goal = c->foe = -1; c->order = w->follow ? O_FOLLOW : O_HOLD; c->post = idx3(s[0], s[1], s[2]); c->postyaw = c->yaw;
    }
    w->mont = .1f;
    items_start(w);
    memset(g_decal, 0, sizeof g_decal); g_ndecal = 0;
    order_reset();
    snd_quiet();
    w->dirty = true;
    world_bake(w);
    return true;
}

/* ---------------------------------------------------------------- self test: a robot wanders through the map */
bool world_walktest(World *w, char *out, size_t n)
{
    static uint8_t seen[CELLS];
    bool hum[4] = { false, false, false, false };
    Input in[4];
    int cells = 0, zlo = 99, zhi = -1, stuck = 0, inwall = 0, A = w->active;
    float turn = 0, px = 0, py = 0;
    memset(in, 0, sizeof in); memset(seen, 0, sizeof seen); hum[A] = true; w->fx = 0;
    for (int f = 0; f < 60 * 240; f++) {
        Char *c = &w->ch[A];
        Input *k = &in[A];
        k->my = 1; k->run = true; k->jump = f % 400 < 200; k->use = false;
        if (f % 30 == 0) {
            if (hypotf(c->x - px, c->y - py) < .2f) { turn = (frnd() < .5f ? -1 : 1) * (.5f + frnd() * 2.2f) / 30; stuck++; k->use = true; }
            else turn = srnd() * .02f;
            px = c->x; py = c->y;
        }
        k->lookx = turn;
        world_step(w, in, hum, 1 / 60.f);
        for (int i = 0; i < 4; i++) {
            Char *q = &w->ch[i];
            if (!(q->x == q->x) || !(q->z == q->z) || q->z < -.01f || q->z > MH + 1) { snprintf(out, n, "Figur %d kaputt: %.2f %.2f %.2f", i, q->x, q->y, q->z); return false; }
            if (blk(cellat(w, (int)floorf(q->x), (int)floorf(q->y), (int)floorf(q->z + .5f))) <= 1) inwall++;
        }
        int z = (int)clampf(c->z + .1f, 0, MH - 1), i = idx3((int)c->x, (int)c->y, z);
        if (!seen[i]) { seen[i] = 1; cells++; }
        if (z < zlo) zlo = z;
        if (z > zhi) zhi = z;
    }
    snprintf(out, n, "%3d Felder, Ebenen %d-%d, angestossen %d, in der Wand %d", cells, zlo, zhi, stuck, inwall);
    return inwall < 30;
}

#ifdef WORLDTEST
/* every staircase of a map down and up again, dry and under water: how many work, how long do they take */
static void stairtest(World *w, int num, int res[2][2][3], float tim[2][2], bool verbose)
{
    static World keep;
    if (!world_load(w, num)) return;
    w->fx = 0; w->follow = false; keep = *w;
    for (int i = 0; i < CELLS; i++) {
        uint32_t c = keep.L.c[i];
        if (!(c & C_AUX) || AUXT(c) < 8 || AUXT(c) > 11) continue;
        int d = AUXT(c) - 8, x = i % AREA % MW, y = i % AREA / MW, z = i / AREA, wet = (c & C_WATER) && WATERT(c) >= 2;
        #define LOWER(X, Y, Z) ((cellat(&keep, X, Y, Z) & C_AUX) && AUXT(cellat(&keep, X, Y, Z)) == AUXT(c))
        if (LOWER(x - DX[d], y - DY[d], z - 1)) continue;             /* belongs to a longer staircase that is tested as a whole */
        int n = 1;
        while (LOWER(x + n * DX[d], y + n * DY[d], z + n)) n++;
        int tx = x + (n + 1) * DX[d], ty = y + (n + 1) * DY[d];
        bool far = !blocked(w, tx + .5f, ty + .5f, z + n + .02f, &(int){ 0 }) && world_floor(w, tx + .5f, ty + .5f, z + n + .1f) > z + n - .1f;
        res[wet][1][2] += n > 1;
        if (!far) { res[wet][0][2]++; if (verbose) printf("  Karte %d Treppe %d,%d,%d Richtung %d Laenge %d: oben kein Platz, Zellen %x %x\n", num, x, y, z, d, n, cellat(&keep, tx, ty, z + n), cellat(&keep, tx, ty, z + n - 1)); continue; }
        for (int up = 0; up < 2; up++) {
            *w = keep;
            for (int k = 1; k < 4; k++) { w->ch[k].x = 1.5f; w->ch[k].y = 1.5f; }
            Char *q = &w->ch[0];
            q->x = (up ? x : tx) + .5f; q->y = (up ? y : ty) + .5f; q->z = up ? z : z + n; q->ground = true; q->vx = q->vy = q->vz = 0;
            q->yaw = (up ? d : d + 2) * 1.5707963f; q->pitch = 0;
            Input in[4]; bool hum[4] = { true, false, false, false };
            memset(in, 0, sizeof in); in[0].my = 1;
            float t = 0; bool ok = false;
            for (; t < 8 + n && !ok; t += 1 / 60.f) {
                world_step(w, in, hum, 1 / 60.f);
                float s = (q->x - x - .5f) * DX[d] + (q->y - y - .5f) * DY[d];
                ok = up ? s > n + .6f && q->z > z + n - .1f : s < .05f && q->z < z + .1f;
            }
            res[wet][up][ok ? 0 : 1]++; if (ok) tim[wet][up] += t;
            if (!ok && verbose) printf("  Karte %d Treppe %d,%d,%d Richtung %d %s %s: bleibt bei %.2f %.2f %.2f\n", num, x, y, z, d, wet ? "nass" : "trocken", up ? "rauf" : "runter", q->x, q->y, q->z);
        }
    }
}
/* every block of every map pushed and pulled from all four sides the way a player does it */
static int blocktest(World *w, int num, int r[8], bool verbose)
{
    static World keep;
    if (!world_load(w, num)) return 1;
    w->fx = 0; w->follow = false; keep = *w;
    int bad = 0;
    for (int k = 0; k < MAXBLOCK; k++) for (int d = 0; d < 4; d++) for (int pull = 0; pull < 2; pull++) {
        int b = keep.L.blocks[k].cell;
        if (!b) continue;
        int x = b % AREA % MW - DX[d], y = b % AREA / MW - DY[d], z = b / AREA;
        *w = keep;
        if (!in3(x, y, z) || !z || (cell_look(w, NULL, x, y, z) & C_BLOCK) || border(cellat(w, x, y, z)) || !((cellat(w, x, y, z) & C_FLOOR) || (cellat(w, x, y, z - 1) & C_OPAQUE))) continue;
        for (int i = 1; i < 4; i++) { w->ch[i].x = 1.5f; w->ch[i].y = 1.5f; }
        Char *q = &w->ch[0];
        q->x = x + .5f + DX[d] * .15f; q->y = y + .5f + DY[d] * .15f; q->z = z; q->ground = true; q->yaw = d * 1.5707963f; q->pitch = 0; q->lastcell = idx3(x, y, z);
        if ((cellat(w, x, y, z) & M_AUX) || blocked(w, q->x, q->y, q->z, &(int){ 0 })) continue;
        Input in[4]; bool hum[4] = { true, false, false, false };
        memset(in, 0, sizeof in);
        in[0].use = !pull; in[0].reload = pull;
        for (int t = 0; t < 70; t++) {
            world_step(w, in, hum, 1 / 60.f);
            in[0].use = in[0].reload = false;
            int h; if (blocked(w, q->x, q->y, q->z, &h) && h >= 0 && (w->L.c[h] & C_MOVES)) { bad++; if (verbose) printf("  Karte %d Block %d Richtung %d %s: Figur steckt im Block\n", num, k, d, pull ? "ziehen" : "schieben"); break; }
            if (t == 30) in[0].my = pull ? 0 : 1;               /* after it into the empty place */
        }
        int now = w->L.blocks[k].cell, sx = now % AREA % MW - b % AREA % MW, sy = now % AREA / MW - b % AREA / MW, want = pull ? -1 : 1;
        bool moved = now != b, fell = now / AREA < z, far = sx * DX[d] + sy * DY[d] == want && !(sx * DY[d]) && !(sy * DX[d]);
        r[pull * 4 + (moved ? fell ? 2 : 0 : 1)]++;
        if (!moved && q->blockedt <= 0 && w->msgt <= 0) { bool sign = (keep.L.c[b] & C_PANEL) && PANELT(keep.L.c[b]); if (!sign && items_near(&keep, &w->ch[0]) < 0) { bad++; if (verbose) printf("  Karte %d Block %d Richtung %d %s: nichts geschieht\n", num, k, d, pull ? "ziehen" : "schieben"); } }
        if (moved && !fell && !far) { r[3]++; if (verbose) printf("  Karte %d Block %d Richtung %d %s: %d,%d (Teleporter)\n", num, k, d, pull ? "ziehen" : "schieben", sx, sy); }
        float in_ = (q->x - x) * DX[d] + (q->y - y) * DY[d] - .5f * (DX[d] + DY[d]);
        if (moved && !pull && in_ < .5f && !q->dead && q->z > z - .5f && !(cellat(&keep, b % AREA % MW, b % AREA / MW, z + 1) & C_MOVES)) {     /* stacked: the upper one drops into the gap */
            bad++; if (verbose) printf("  Karte %d Block %d Richtung %d: Figur kommt nicht nach (%.2f)\n", num, k, d, in_); }
        int n1 = 0, n2 = 0;
        for (int i = 0; i < CELLS; i++) n1 += !!(w->L.c[i] & C_MOVES);
        for (int i = 0; i < MAXBLOCK; i++) if (w->L.blocks[i].cell) { n2++; if (!(w->L.c[w->L.blocks[i].cell] & C_MOVES)) n2 += 100; }
        if (n1 != n2) { bad++; if (verbose) printf("  Karte %d Block %d Richtung %d: %d Bloecke in der Liste, %d auf der Karte\n", num, k, d, n2, n1); }
    }
    return bad;
}
/* a block on every lift that starts by itself: up and down with it */
static int lifttest(World *w, int num, int r[3], bool verbose)
{
    static World keep;
    if (!world_load(w, num) || !w->L.blocks[0].cell) return 0;
    w->fx = 0; w->follow = false; keep = *w;
    int bad = 0;
    for (int i = 0; i < 32; i++) {
        *w = keep;
        Lift *l = &w->lift[i];
        if (!l->on) continue;
        int at = idx3(l->x, l->y, (int)floorf(l->z + .0005f));
        if ((w->L.c[at] & (C_BLOCK | C_AUX))) continue;
        for (int k = 0; k < 4; k++) { w->ch[k].x = 1.5f; w->ch[k].y = 1.5f; }
        g_strict = true; bool put = block_to(w, w->L.blocks[0].cell, at); g_strict = false;
        if (!put) continue;
        if (!l->automove) l->dir = l->z <= l->lo + .01f ? 1 : 2;
        Input in[4]; bool hum[4] = { true, false, false, false };
        memset(in, 0, sizeof in);
        float lo = 99, hi = -99; int off = 0;
        for (int t = 0; t < 60 * 25; t++) {
            world_step(w, in, hum, 1 / 60.f);
            int b = w->L.blocks[0].cell;
            if (b != idx3(l->x, l->y, (int)floorf(l->z + .0005f))) off++;
            lo = fminf(lo, l->z); hi = fmaxf(hi, l->z);
        }
        bool went = hi - lo > .9f;
        r[went ? 0 : 1]++; if (off > 10) { r[2]++; bad++; }
        if (verbose && (off > 10 || !went)) printf("  Karte %d Aufzug %d (%d,%d, Ebene %d bis %d, Automatik %d): faehrt %.1f bis %.1f, Kiste %d Schritte nicht darauf\n", num, i, l->x, l->y, (int)l->lo, (int)l->hi, l->automove, lo, hi, off);
    }
    return bad;
}
/* the crosshair on a picture point of an egg or a monster that can be seen: does the shot reach it? And straight ahead, when it lies lower than the eye? */
static int hittest(World *w, int num, bool verbose)
{
    static int e[12][2], m[12][2]; static int flat[2][2]; int bad = 0;
    static const int MAPS[] = { 1, 3, 5, 9, 12, 18, 25, 28, 33 };
    for (int q = 0; q < (int)(sizeof MAPS / sizeof *MAPS); q++) {
        if (num && MAPS[q] != num) continue;
        if (!world_load(w, MAPS[q]) || w->L.style == 4) continue;
        Char *c = &w->ch[0]; memset(&c->hand, 0, sizeof c->hand); c->hand.id = 25;
        w->fx = false; w->human[0] = true;
        static uint32_t keep[CELLS]; memcpy(keep, w->L.c, sizeof keep);
        for (int cell = 0; cell < CELLS; cell++) {
            if ((keep[cell] & M_AUX) != C_AUX) continue;
            const int X = cell % AREA % MW, Y = cell % AREA / MW, Z = cell / AREA;
            for (int k = 0; k < 400; k++) {
                const float a = frnd() * 6.2831853f, d = .8f + frnd() * 9; const int kind = k & 1;
                c->x = X + .5f + sinf(a) * d; c->y = Y + .5f - cosf(a) * d; c->z = Z + (k % 8 == 7 ? 1 : 0);
                if (!in3((int)c->x, (int)c->y, (int)c->z) || c->x < 1 || c->y < 1 || solidpt(w, c->x, c->y, c->z + .4f) || solidpt(w, c->x, c->y, c->z + EYE) || world_floor(w, c->x, c->y, c->z + .1f) != c->z) continue;
                for (int i = 0; i < MAXMON; i++) w->mon[i].on = false; w->nmon = 0;
                memcpy(w->L.c, keep, sizeof keep);
                Monster *t = NULL; const Sprite *sp = &w->L.spr[S_AUX]; float f = 1;
                if (kind) { w->L.c[cell] |= 1u << 28; t = mon_add(w, w->L.c2[cell] >> 12 & 255, cell); if (!t) { w->L.c[cell] = keep[cell]; continue; } t->yaw = frnd() * 6.28f; sp = &w->L.spr[mon_pic(w, t, atan2f(X + .5f - c->x, c->y - Y - .5f))]; f = FIGS; t->hp = 60000; }
                int px, py, tries = 0; do { px = (int)(frnd() * sp->w); py = (int)(frnd() * sp->h); } while (!w->L.atlas[((sp->y + py) * ATLAS + sp->x + px) * 4 + 3] && ++tries < 60);
                if (tries >= 60) continue;
                const float u = (sp->ox + (px + .5f) / sp->w * sp->cw) * f, v = (sp->oz + (sp->h - py - .5f) / sp->h * sp->ch) * f, g = atan2f(X + .5f - c->x, c->y - Y - .5f);
                const float tx = X + .5f + cosf(g) * u, ty = Y + .5f + sinf(g) * u, tz = Z + v;
                if (!ray_free(w, c->x, c->y, c->z + EYE, tx, ty, tz)) continue; { bool seen = true; for (float q_ = 0; q_ < 1 && seen; q_ += .004f) { const int ix = (int)floorf(c->x + (tx - c->x) * q_), iy = (int)floorf(c->y + (ty - c->y) * q_), iz = (int)floorf(c->z + EYE + (tz - c->z - EYE) * q_); seen = in3(ix, iy, iz) && !opaque_l(w, ix, iy, iz) && !solidpt(w, c->x + (tx - c->x) * q_, c->y + (ty - c->y) * q_, c->z + EYE + (tz - c->z - EYE) * q_); } if (!seen) continue; }
                c->yaw = atan2f(tx - c->x, c->y - ty); c->pitch = atan2f(tz - c->z - EYE, hypotf(tx - c->x, ty - c->y));
                for (int mode = 0; mode < 2; mode++) {
                    if (mode) { if (k % 8 == 7) break; c->yaw = g; c->pitch = 0; }
                    const uint32_t was = w->L.c[cell]; if (t) t->hp = 60000;
                    shoot(w, 0, 0, 200 * 512, 5, false);
                    const bool hit = kind ? t->hp < 60000 || !t->on : w->L.c[cell] != was;
                    int other = 0; for (int i = 0; i < CELLS && !hit; i++) other += w->L.c[i] != (kind && i == cell ? was : keep[i]);
                    if (other) continue;                  /* another egg lies in front of it and took the round */
                    if (!hit && !mode && verbose) printf("  %s Art %d Karte %d, Abstand %.2f, Ebene %+d, Punkt %.2f seitlich, %.2f hoch; Bild %.2f breit ab %.2f, %.2f hoch ab %.2f\n", kind ? "Monster" : "Ei", kind ? t->kind : 0, MAPS[q], d, (int)(c->z - Z), u, v, sp->cw * f, sp->ox * f, sp->ch * f, sp->oz * f);
                    if (mode) { flat[kind][0]++; flat[kind][1] += hit; } else { int (*o)[2] = kind ? m : e; o[(int)d][0]++; o[(int)d][1] += hit; }
                    if (!kind) { for (int i = 0; i < MAXMON; i++) w->mon[i].on = false; w->nmon = 0; memcpy(w->L.c, keep, sizeof keep); }
                }
            }
        }
    }
    for (int k = 0; k < 2; k++) {
        int (*o)[2] = k ? m : e, n = 0, h = 0;
        printf("%s, Fadenkreuz darauf, Treffer je Entfernung:", k ? "Monster" : "Eier   ");
        for (int d = 0; d < 10; d++) { printf(" %3.0f%%", o[d][0] ? 100.f * o[d][1] / o[d][0] : 0); n += o[d][0]; h += o[d][1]; }
        printf("   zusammen %.1f%% von %d; geradeaus ohne zu zielen %.1f%% von %d\n", n ? 100.f * h / n : 0, n, flat[k][0] ? 100.f * flat[k][1] / flat[k][0] : 0, flat[k][0]);
        if (n && h < n * .97f) bad++; if (flat[k][0] && flat[k][1] < flat[k][0] * .9f) bad++;
    }
    return bad;
}
/* four players who press everything at random, on every map, with every item; after every step the world has to be sound */
void items_weigh(Char *c);
static int monkeytest(World *w, int num, int rounds)
{
    const int *l; int n = data_maps(&l), bad = 0; long steps = 0; static int said[16];
    #define WRONG(K, ...) do { if (said[K]++ < 6) { printf("  Karte %d, Schritt %d, Figur %d: ", l[q], f, i); printf(__VA_ARGS__); printf("\n"); } bad++; } while (0)
    for (int q = 0; q < n; q++) for (int rd = 0; rd < rounds; rd++) {
        if (num && l[q] != num) continue;
        w->monmode = rd % 3 == 2 ? MON_PEACE : MON_ORIG; w->follow = true; w->active = 0; g_friendly = rd & 1; g_autoload = rd & 2;
        if (!world_load(w, l[q])) { printf("Karte %d laedt nicht\n", l[q]); bad++; continue; }
        w->fx = rd & 1; w->goal = 1 + (rd & 1);
        Input in[4]; memset(in, 0, sizeof in); bool hum[4] = { true, rd & 1, rd & 2, rd & 4 }; float wall[4] = { 0 };
        for (int f = 0, i = 0; f < 60 * 90; f++, steps++) {
            for (i = 0; i < 4; i++) {
                Char *c = &w->ch[i]; Input *p = &in[i];
                if (f % 600 == 0) { c->fitness = 65535; for (int k = 0; k < 6; k++) { int b = 0; while (b < BAG && c->bag[b].id) b++; const int id = 1 + (int)(frnd() * 113) % 113; if (b < BAG && item(id)) c->bag[b] = (Slot){ id, 0, 1 + (int)(frnd() * 30), 0 }; } items_weigh(c); }
                if (frnd() < .03f) { p->mx = srnd(); p->my = frnd() < .6f ? 1 : srnd(); p->run = frnd() < .5f; }
                if (frnd() < .05f) { p->lookx = srnd() * .08f; p->looky = srnd() * .03f; }
                if (frnd() < .08f) { p->fire = frnd() < .4f; p->jump = frnd() < .2f; }
                p->use = frnd() < .05f; p->reload = frnd() < .02f; p->load = frnd() < .01f; p->force = frnd() < .01f; p->drop = frnd() < .01f; p->info = frnd() < .01f;
                p->gun = frnd() < .01f ? 1 : 0; p->win = frnd() < .01f ? 1 + (int)(frnd() * 3) % 3 - 2 : frnd() < .005f ? 10 + WIN_STORE : 0; p->bagy = frnd() < .05f ? (frnd() < .5f ? 1 : -1) : 0; p->bagx = frnd() < .03f ? (frnd() < .7f ? 1 : -1) : 0;
            }
            if (frnd() < .02f) { const int by = (int)(frnd() * 4) & 3, what = (int)(frnd() * (O_LOOT + 1)) % (O_LOOT + 1); int cell = (int)(frnd() * CELLS) % CELLS, foe = w->nmon ? (int)(frnd() * w->nmon) % w->nmon : -1, aim = order_aim(w, by, &cell, &foe); if (aim < 0 || cell < 0) { aim = -1; cell = (int)(frnd() * CELLS) % CELLS; }
                if (what != ORDERS && !w->ch[by].dead && (what != O_ATTACK || foe >= 0)) order_give(w, by, frnd() < .5f ? -1 : (by + 1 + (int)(frnd() * 3) % 3) & 3, aim >= 0 && frnd() < .5f ? aim : what, what == O_FIRE ? cell & 1 : cell, foe); }
            world_step(w, in, hum, f % 7 ? 1 / 60.f : .045f);
            int dead = 0;
            for (i = 0; i < 4; i++) {
                const Char *c = &w->ch[i];
                if (c->dead || c->exited) { dead++; continue; }
                if (!isfinite(c->x + c->y + c->z + c->vx + c->vy + c->vz + c->yaw + c->pitch)) { WRONG(0, "keine Zahl: Ort %.2f %.2f %.2f, Tempo %.2f %.2f %.2f, Blick %.2f %.2f", c->x, c->y, c->z, c->vx, c->vy, c->vz, c->yaw, c->pitch); f = 1 << 20; break; }
                if (c->x < 0 || c->y < 0 || c->x >= MW || c->y >= MW || c->z < -.5f || c->z >= MH) { WRONG(1, "ausserhalb der Karte: %.2f %.2f %.2f", c->x, c->y, c->z); f = 1 << 20; break; }
                wall[i] = solidpt(w, c->x, c->y, c->z + .4f) ? wall[i] + 1 : 0; { static float was[4][3], in_[4][3], now[4][3]; static int at_[4]; if (wall[i] == 1) { memcpy(in_[i], was[i], sizeof in_[i]); now[i][0] = c->x; now[i][1] = c->y; now[i][2] = c->z; at_[i] = f; } was[i][0] = c->x; was[i][1] = c->y; was[i][2] = c->z; if (wall[i] == 180) printf("    hinein bei Schritt %d: %.2f %.2f %.2f -> %.2f %.2f %.2f; Befehl %d, Spieler %d, aktiv %d\n", at_[i], in_[i][0], in_[i][1], in_[i][2], now[i][0], now[i][1], now[i][2], c->order, hum[i], w->active); } if (wall[i] == 180) WRONG(2, "steckt drei Sekunden in der Wand: %.2f %.2f %.2f, Block %d", c->x, c->y, c->z, blk(cellat(w, (int)c->x, (int)c->y, (int)(c->z + .4f))));
                if (c->fitness < 0 || c->fitness > 65535) WRONG(3, "Gesundheit %d", c->fitness);
                int last = -1; for (int b = 0; b < BAG; b++) if (c->bag[b].id) { if (last != b - 1) WRONG(4, "Luecke im Inventar vor Platz %d", b); last = b; if (!item(c->bag[b].id)) WRONG(5, "unbekanntes Ding %d", c->bag[b].id); }
                if (c->bagpos < 0 || c->bagpos >= BAG || (c->bagpos > last + 1)) WRONG(6, "Auswahl %d von %d", c->bagpos, last + 1);
                if (c->win < 0 || c->win > 3) WRONG(7, "Fenster %d", c->win);
                if (c->npath < 0 || c->npath > 96 || c->ipath < 0 || c->ipath > 96) WRONG(8, "Weg %d/%d", c->ipath, c->npath);
                if (fabsf(c->pitch) > 1.6f) WRONG(9, "Neigung %.2f", c->pitch);
                if (c->cool > 3 || c->reload > 12 || c->cool < 0) WRONG(10, "Waffe gesperrt: %.2f %.2f", c->cool, c->reload);
                uint32_t g = c->weight; Char t = *c; items_weigh(&t); if (t.weight != g) WRONG(11, "Gewicht %u statt %u", g, t.weight);
            }
            i = -1;
            if (w->nmon < 0 || w->nmon > MAXMON) WRONG(12, "%d Monster", w->nmon);
            for (int k = 0; k < w->nmon; k++) { const Monster *m = &w->mon[k]; if (m->on && (!isfinite(m->x + m->y + m->z) || m->x < 0 || m->y < 0 || m->x >= MW || m->y >= MW || m->z < -1 || m->z >= MH)) { WRONG(13, "Monster %d ausserhalb: %.2f %.2f %.2f", k, m->x, m->y, m->z); break; } }
            if (w->ntrail < 0 || w->ntrail > 4096) WRONG(14, "Spur %d", w->ntrail);
            if (dead == 4) break;
        }
    }
    printf("Zufallsspieler: %ld Schritte, %d Auffaelligkeiten\n", steps, bad);
    return bad;
    #undef WRONG
}
/* every gun fires while its owner runs in circles; counts which sound cuts off which */
#define GUNS(i) ((i) == 33 || (i) == 34 || (i) == 40 || (i) == 41 || ((i) >= 64 + 19 && (i) < 64 + 28))
static int cuttest(World *w)
{
    static int16_t o[2 * 800];
    int shots = 0, cut = 0;
    snd_init(NULL);
    for (int id = 1; id < 114; id++) {
        if (!item_isgun(id)) continue;
        world_load(w, 1);
        Char *c = &w->ch[0];
        w->active = 0; w->follow = true;
        for (int f = 0; f < 60 * 12; f++) {
            Input in[4]; bool hum[4] = { true };
            memset(in, 0, sizeof in);
            c->hand.id = id; c->hand.ammo = 99;
            in[0].my = 1; in[0].lookx = .02f; in[0].run = true; in[0].fire = f % 90 < 60;
            int a = snd_count[SB_FAST][1] + snd_count[SB_FAST][2] + snd_count[SB_FAST][8] + snd_count[SB_FAST][9];
            for (int k = 19; k < 28; k++) a -= -snd_count[SB_EXTRA][k];
            world_step(w, in, hum, 1 / 60.f); snd_render(o, 800, 48000);
            int b = snd_count[SB_FAST][1] + snd_count[SB_FAST][2] + snd_count[SB_FAST][8] + snd_count[SB_FAST][9];
            for (int k = 19; k < 28; k++) b += snd_count[SB_EXTRA][k];
            shots += b - a;
        }
    }
    for (int i = 0; i < 96; i++) for (int k = 0; k < 96; k++) if (snd_cut[i][k]) {
        static const char *B[] = { "Chip", "Fast", "Extra" };
        printf("%s %d abgeschnitten von %s %d: %d mal%s\n", B[i / 32], i % 32, B[k / 32], k % 32, snd_cut[i][k], GUNS(i) && !GUNS(k) ? "   <<< Schuss" : "");
        if (GUNS(i) && !GUNS(k)) cut += snd_cut[i][k];
    }
    int silent = 0, taps = 0;                                        /* quick tapping: every pull that fires must be heard */
    for (int id = 1; id < 114; id++) {
        if (!item_isgun(id)) continue;
        world_load(w, 1);
        Char *c = &w->ch[0];
        for (int f = 0, fired = 0, snd0 = 0; f < 60 * 20; f++) {
            Input in[4]; bool hum[4] = { true };
            static int on, left; int was = on, sum = 0;
            if (--left <= 0) { on = !on; left = 1 + (int)(frnd() * (on ? 9 : 4)); }
            memset(in, 0, sizeof in);
            c->hand.id = id; if (c->hand.ammo < 50) c->hand.ammo = 99;
            for (int b = 1; b < 3; b++) for (int k = 1; k < 32; k++) if (GUNS(b * 32 + k)) sum += snd_count[b][k];
            if (f && on && !was) { if (fired) { taps++; silent += sum == snd0 && item(id)[265] != 2; } fired = 0; snd0 = sum; }
            in[0].fire = on;
            int a = c->hand.ammo;
            world_step(w, in, hum, 1 / 60.f);
            if (c->hand.ammo < a) fired = 1;
        }
    }
    printf("Schnelles Antippen: %d Mal gefeuert, davon ohne Klang %d\n", taps, silent);
    cut += silent;
    printf("Schussklaenge %d, davon von anderen Klaengen abgeschnitten %d\n", shots, cut);
    return cut;
}
/* three minutes on every map with the original rules: the leader wanders about, the others defend themselves */
static int fighttest(World *w)
{
    const int *l; int n = data_maps(&l), bad = 0, kills = 0, dead = 0, wall = 0;
    for (int i = 0; i < n; i++) for (int mode = 0; mode < 2; mode++) {
        w->monmode = mode; w->follow = true; w->active = 0;
        if (!world_load(w, l[i])) return 1;
        w->fx = 0;
        int k = 0, d = 0, most = 0, in_wall = 0; float first = -1;
        static float px, py; float turn = 0;
        for (int f = 0; f < 60 * 180; f++) {
            Input in[4]; bool hum[4] = { true };
            memset(in, 0, sizeof in);
            Char *c = &w->ch[0];
            if (f % 30 == 0) { if (hypotf(c->x - px, c->y - py) < .3f) turn = (1.2f + frnd() * 2) * (frnd() < .5f ? -1 : 1); px = c->x; py = c->y; }
            in[0].my = 1; in[0].lookx = clampf(turn, -.08f, .08f); turn -= in[0].lookx;
            for (int q = 0; q < 4; q++) if (!w->ch[q].dead) { w->active = q; break; }
            if (w->active) hum[0] = false;
            world_step(w, in, hum, 1 / 60.f);
            int on = 0;
            for (int q = 0; q < w->nmon; q++) if (w->mon[q].on) { on++; const Monster *m = &w->mon[q]; if (blk(cellat(w, m->cx, m->cy, m->cz)) <= 1) in_wall++; }
            if (on > most) most = on;
            int dd = 0; for (int q = 0; q < 4; q++) dd += w->ch[q].dead;
            if (dd && first < 0) first = f / 60.f;
            if (dd == 4) { d = 4; break; }
            d = dd;
        }
        for (int q = 0; q < 4; q++) k += w->ch[q].kills;
        if (!mode) printf("Karte %02d: bis zu %2d Monster, erlegt %3d, gefallen %d%s", l[i], most, k, d, ""); else printf("   |  leicht: erlegt %3d, gefallen %d%s\n", k, d, in_wall ? "  MONSTER IN DER WAND" : "");
        if (!mode && first >= 0) printf(" (erster nach %.0f s)", first);
        kills += k; dead += d; wall += in_wall;
    }
    printf("erlegt %d, gefallen %d, Monster in der Wand %d\n", kills, dead, wall);
    return bad + (wall != 0);
}
/* the team stands on dry land, monsters of the map arrive, the player does nothing: do the other three defend themselves? */
static int guardtest(World *w)
{
    const int *l; int n = data_maps(&l), kills = 0, dead = 0, fights = 0, shots = 0, won = 0;
    for (int i = 0; i < n; i++) {
        int k0 = kills, d0 = dead, f0 = fights;
        for (int s = 0; s < 4; s++) {
            w->monmode = MON_ORIG; w->follow = true; w->active = 0;
            if (!world_load(w, l[i])) return 1;
            w->fx = 0;
            int e[700], ne = 0;
            for (int c = 0; c < CELLS && ne < 700; c++) if ((w->L.c[c] & M_AUX) == C_AUX && !(w->L.c[c] & (C_WATER | C_BLOCK))) e[ne++] = c;
            if (!ne || w->L.style == 4) break;
            bool ok = false;
            for (int t = 0; t < 4000 && !ok; t++) {
                int c = e[(int)(frnd() * ne) % ne], x = c % AREA % MW, y = c % AREA / MW, z = c / AREA, d = (int)(frnd() * 4) & 3, r = 3 + (int)(frnd() * 3);
                ok = true;
                for (int q = 1; q <= r && ok; q++) { uint32_t v = cellat(w, x + DX[d] * q, y + DY[d] * q, z); if ((v & (C_BLOCK | C_WATER | C_OPAQUE | C_AUX)) || !((v & C_FLOOR) || blk(cellat(w, x + DX[d] * q, y + DY[d] * q, z - 1)) <= 1)) ok = false; }
                if (!ok) continue;
                for (int q = 0; q < 4; q++) { Char *p = &w->ch[q]; p->x = x + DX[d] * r + .5f + (q & 1 ? .25f : -.25f); p->y = y + DY[d] * r + .5f + (q & 2 ? .25f : -.25f); p->z = z; p->ground = true; p->yaw = (d + 2) * 1.5707963f; p->lastcell = -1; }
                hatch(w, c);
            }
            if (!ok) continue;
            fights++;
            int am[4]; for (int q = 0; q < 4; q++) am[q] = w->ch[q].hand.ammo;
            for (int f = 0; f < 60 * 25; f++) { Input in[4]; bool hum[4] = { true }; memset(in, 0, sizeof in); world_step(w, in, hum, 1 / 60.f); for (int q = 1; q < 4; q++) { if (w->ch[q].hand.ammo < am[q]) shots++; am[q] = w->ch[q].hand.ammo; } }
            int k = 0, d = 0; for (int q = 0; q < 4; q++) { k += w->ch[q].kills; d += w->ch[q].dead; }
            kills += k; dead += d; won += k > 0 && d == 0;
        }
        if (fights > f0) printf("Karte %02d: %d Begegnungen, erlegt %d, gefallen %d\n", l[i], fights - f0, kills - k0, dead - d0);
    }
    printf("%d Begegnungen: %d Schuesse der Begleiter, erlegt %d, gefallen %d, ohne Verlust gewonnen %d\n", fights, shots, kills, dead, won);
    return 0;
}
/* sends a companion to places all over every map and looks whether it gets there; then back to the leader, and fetching things */
static int waytest(World *w, bool verbose)
{
    static int cells[CELLS];
    const int *l; int n = data_maps(&l), sent = 0, there = 0, back = 0, backok = 0, wall = 0, pick = 0, pickok = 0, cut = 0, reach[3] = { 0 };
    for (int i = 0; i < n; i++) {
        int s0 = sent, t0 = there, b0 = back, c0 = backok;
        w->monmode = MON_PEACE; w->follow = true; w->active = 0;
        if (!world_load(w, l[i])) return 1;
        w->fx = 0;
        for (int q = 0; q < 3; q++) { g_nolift = q; reach[q] += order_reach(w, 1, cells, CELLS, 60000); }
        g_nolift = 0;
        for (int round = 0; round < 14; round++) {
            int k = order_reach(w, 1, cells, CELLS, 260);
            if (!k) break;
            int goal = cells[(int)(frnd() * k) % k];
            Char *c = &w->ch[1];
            w->ch[0].fitness = c->fitness = 65535; c->air = 0;
            order_set(w, 1, O_GOTO, goal, -1);
            sent++;
            Input in[4]; bool hum[4] = { true };
            memset(in, 0, sizeof in);
            for (int f = 0; f < 60 * 70 && c->order == O_GOTO; f++) { w->ch[0].fitness = c->fitness = 65535; c->air = 0; world_step(w, in, hum, 1 / 60.f); if (blk(cellat(w, (int)c->x, (int)c->y, (int)(c->z + .5f))) <= 1) wall++; }
            float dx = goal % AREA % MW + .5f - c->x, dy = goal % AREA / MW + .5f - c->y, d = hypotf(dx, dy);
            bool ok = c->order == O_HOLD && d < .8f && fabsf(goal / AREA - c->z) < 1.2f;
            there += ok;
            if (!ok && verbose) printf("  Karte %d Ziel %d,%d,%d steht bei %.2f %.2f %.2f Befehl %d\n", l[i], goal % AREA % MW, goal % AREA / MW, goal / AREA, c->x, c->y, c->z, c->order);
            if (!ok && verbose) { int q = c->ipath < c->npath ? c->path[c->ipath] : -1; printf("    naechstes Feld %d,%d,%d (%d von %d) haengt %.1f Versuch %d kein Weg %.1f, %s", q % AREA % MW, q % AREA / MW, q / AREA, c->ipath, c->npath, c->stuckt, c->tries, c->noway, w->msg); for (int m = 0; m < w->nmon; m++) if (w->mon[m].on && hypotf(w->mon[m].x - c->x, w->mon[m].y - c->y) < 1.6f) printf(", Monster %d,%d,%d", w->mon[m].cx, w->mon[m].cy, w->mon[m].cz); printf("\n"); }
            if (round % 3 == 2) {                                   /* back to the leader */
                order_set(w, 1, O_GATHER, 0, -1); back++;
                for (int f = 0; f < 60 * 60 && c->order == O_GATHER; f++) { w->ch[0].fitness = c->fitness = 65535; c->air = 0; world_step(w, in, hum, 1 / 60.f); }
                backok += c->order == O_FOLLOW;
            }
        }
        int m = order_reach(w, 1, cells, CELLS, 200), tried = 0;
        for (int q = 0; q < m && tried < 4; q++) {
            uint32_t v = w->L.c[cells[q]];
            if (!(v & C_AUX) || AUXT(v) < 2 || AUXT(v) > 6 || !(w->L.c3[cells[q]] & 255)) continue;
            Char *c = &w->ch[1]; Input in[4]; bool hum[4] = { true }; memset(in, 0, sizeof in);
            memset(c->bag, 0, sizeof c->bag); c->heavy = false;
            order_set(w, 1, O_PICK, cells[q], -1); pick++; tried++;
            for (int f = 0; f < 60 * 60 && c->order == O_PICK; f++) { c->fitness = 65535; c->air = 0; world_step(w, in, hum, 1 / 60.f); }
            if (w->L.c3[cells[q]] & 255) {                          /* a switch on the way may have closed the wall behind */
                static int again[CELLS]; int g = order_reach(w, 1, again, CELLS, 60000); bool still = false;
                for (int e = 0; e < g; e++) still |= again[e] == cells[q];
                if (!still) { pick--; cut++; continue; }
            }
            pickok += !(w->L.c3[cells[q]] & 255);
            if ((w->L.c3[cells[q]] & 255) && verbose) printf("  Karte %d Holen %d,%d,%d Art %d Ding %d steht bei %.2f %.2f %.2f Befehl %d, %s\n", l[i], cells[q] % AREA % MW, cells[q] % AREA / MW, cells[q] / AREA, AUXT(v), w->L.c3[cells[q]] & 255, c->x, c->y, c->z, c->order, w->msg);
        }
        printf("Karte %02d: angekommen %2d von %2d, zurueck %d von %d\n", l[i], there - t0, sent - s0, backok - c0, back - b0);
    }
    printf("erreichbare Felder: %d (ohne jeden Aufzug %d, Aufzuege als Boden %d)\n", reach[0], reach[1], reach[2]);
    printf("angekommen %d von %d, zurueck beim Anfuehrer %d von %d, geholt %d von %d (%d unterwegs abgeschnitten), in der Wand %d\n", there, sent, backok, back, pickok, pick, cut, wall);
    return wall != 0;
}
/* one way in detail: worldtest <daten> weg <karte> <x> <y> <z> [start x y z] */
static int wayone(World *w, int ac, char **av)
{
    w->monmode = MON_PEACE; w->follow = true; w->active = 0;
    if (!world_load(w, atoi(av[3]))) return 1;
    w->fx = 0;
    int goal = idx3(atoi(av[4]), atoi(av[5]), atoi(av[6]));
    Char *c = &w->ch[1]; Input in[4]; bool hum[4] = { true }; memset(in, 0, sizeof in);
    if (ac > 9) { c->x = atof(av[7]); c->y = atof(av[8]); c->z = atof(av[9]); }
    order_set(w, 1, O_GOTO, goal, -1);
    for (int f = 0; f < 60 * 40 && c->order == O_GOTO; f++) {
        w->ch[0].fitness = c->fitness = 65535; c->air = 0; world_step(w, in, hum, 1 / 60.f);
        if (f == 1) { printf("Weg %d:", c->npath); for (int k = 0; k < c->npath; k++) printf(" %d,%d,%d[%x]", c->path[k] % AREA % MW, c->path[k] % AREA / MW, c->path[k] / AREA, w->L.c[c->path[k]]); printf("\n"); }
        if (f % 30 == 0) printf("%5.1f s  %.2f %.2f %.2f  v %.2f %.2f %.2f  Blick %.2f %.2f  %d von %d  haengt %.1f Versuch %d kein Weg %.1f\n", f / 60.f, c->x, c->y, c->z, c->vx, c->vy, c->vz, c->yaw, c->pitch, c->ipath, c->npath, c->stuckt, c->tries, c->noway);
    }
    printf("Ende: Befehl %d bei %.2f %.2f %.2f, %s\n", c->order, c->x, c->y, c->z, w->msg);
    for (int i = 0; i < 32; i++) { Door *d = &w->door[i]; if (d->on && hypotf(d->cell % AREA % MW + .5f - c->x, d->cell % AREA / MW + .5f - c->y) < 1.6f && d->cell / AREA == (int)(c->z + .3f)) printf("Tuer %d,%d Stand %d offen %.2f zu %d fern %d Schluessel %d warten %.1f, Feld %x\n", d->cell % AREA % MW, d->cell % AREA / MW, d->st, d->open, d->locked, d->remote, d->key, d->wait, w->L.c[d->cell]); }
    return 0;
}
static void soundcount(void) { for (int b = 0; b < 3; b++) { printf("Klang %d:", b); for (int i = 1; i < 32; i++) if (snd_count[b][i]) printf(" %d:%d", i, snd_count[b][i]); printf("\n"); } }
/* own people in the line of fire: switched off, switched on, behind a wall, with a shield, shot by a companion; a monster stands behind them */
static int friendtest(World *w)
{
    static const struct { const char *n; bool on, human, shield, wall, peace; bool hurt, hit; } T[] = {
        { "aus: Schuss geht durch, Monster getroffen", false, true, false, false, false, false, true }, { "an: Mitstreiter getroffen, Monster nicht", true, true, false, false, false, true, false },
        { "an, mit Schild: ein Achtel", true, true, true, false, false, true, false }, { "an, Schuss eines Mitstreiters: geht durch", true, false, false, false, false, false, true },
        { "an, Wand dazwischen: nichts", true, true, false, true, false, false, false }, { "an, Monster friedlich: kein Schaden", true, true, false, false, true, false, false } };
    int bad = 0; float full = 0;
    world_load(w, 2);
    for (int k = 0; k < 6; k++) {
        memset(w->L.c, 0, sizeof w->L.c); memset(w->human, 0, sizeof w->human);
        for (int i = 0; i < w->nmon; i++) w->mon[i].on = false;
        for (int i = 0; i < 4; i++) { w->ch[i].dead = i > 1; w->ch[i].fitness = 65535; }
        Char *c = &w->ch[0], *f = &w->ch[1];
        c->x = 5.5f; c->y = f->y = 5.5f; f->x = 7.5f; c->z = f->z = 5; c->yaw = 1.5707963f; c->pitch = 0; c->hand.id = 12; f->shield = T[k].shield ? 87 : 0;
        if (T[k].wall) w->L.c[idx3(6, 5, 5)] = C_BLOCK;
        w->human[0] = T[k].human; w->monmode = T[k].peace ? MON_PEACE : MON_ORIG; g_friendly = T[k].on; w->time += 5;
        Monster *m = mon_add(w, 14, idx3(9, 5, 5));
        for (int r = 0; r < 10; r++) shoot(w, 0, 0, 5632, 0, false);
        const float lost = 65535 - f->fitness; const bool hit = !m->on || m->hp < 65535;
        if (k == 1) full = lost;
        const float want = (float)(5632 / f->physique) * 100 * 10;
        const bool ok = (lost > 0) == T[k].hurt && hit == T[k].hit && (k != 1 || fabsf(lost - want) < 1) && (k != 2 || (lost < full * .14f && lost > full * .08f));
        printf("%-44s %s  (%s verliert %.1f %%)\n", T[k].n, ok ? "ok" : "FALSCH", f->name, lost / 655.35f); bad += !ok;
    }
    g_friendly = false;
    printf("Eigenbeschuss: %d Fehler\n", bad);
    return bad != 0;
}
/* every gun against every monster: life lost per round fired must be what the original takes for the whole burst ($15a8a) */
static int bursttest(World *w)
{
    int bad = 0, n = 0, never = 0;
    for (int map = 1; map < 12; map++) if (world_load(w, map)) break;
    for (int k = 0; k < 2; k++) if (!w->L.spr[S_MON + k * 4].w) memcpy(&w->L.spr[S_MON + k * 4], &w->L.spr[S_MON + 4 - k * 4], 4 * sizeof(Sprite));      /* a map with one kind only */
    Char *c = &w->ch[0];
    for (int g = 1; g < 128; g++) {
        const uint8_t *t = item(g);
        if (!t || !item_isgun(g) || !t[285] || t[265] > 20) continue;
        int dur = t[265] ? t[265] : 1, dmg = t[285] * 512;
        for (int k = 0; k < 80; k++) {
            const uint8_t *q = mon_type(k);
            int phys = q[0] << 8 | q[1];
            if (phys < 1 || phys > 20000) continue;
            if (phys < 10) phys = 10;
            for (int i = 0; i < w->nmon; i++) w->mon[i].on = false;
            int x = (int)c->x, y = (int)c->y, z = (int)(c->z + .3f);
            Monster *m = mon_add(w, k, idx3(x, y, z));
            c->yaw = 1.5707963f; c->pitch = -.3f; c->hand.id = g;
            m->x = c->x + .6f; m->y = c->y; m->z = c->z;
            w->time += 5;
            double want = (double)dur * (dmg / (double)phys) * 100, lost = 0; int shots = 0;
            for (int b = 0; b < 60 && m->on; b++) for (int r = 0; r < dur && m->on; r++) { float h = m->hp; shoot(w, 0, 0, dmg, 0, false); w->time += .08f; if (m->on) { lost += h - m->hp; shots++; } }
            if (shots < dur) continue;                          /* dead at once */
            n++;
            double per = lost / shots * dur;
            if (lost == 0) never++;
            if (per < want * .97 - 100. / shots * dur || per > want * 1.03) { if (bad++ < 12) printf("Waffe %d gegen Art %d (Leben %d): %.0f je Salve statt %.0f\n", g, k, phys, per, want); }
        }
    }
    printf("Salven: %d Paare Waffe/Monster, %d falsch, davon %d ganz ohne Wirkung\n", n, bad, never);
    return bad != 0;
}
int main(int ac, char **av)
{
    static World w;
    char b[160];
    w.follow = true;
    if (ac < 2 || !data_init(av[1])) { puts(g_err); return 1; }
    if (getenv("KARTE")) {                                              /* a map of the builder as number 99 (GEN_MAP) */
        GenSet gs;
        if (!gen_decode(getenv("KARTE"), &gs) || !gen_build(&gs)) { printf("KARTE=%s: %s\n", getenv("KARTE"), g_err); return 1; }
        data_extra(GEN_MAP);
    }
    const int *l;
    int n = data_maps(&l), bad = 0;
    if (ac > 2 && !strcmp(av[2], "treppen")) {
        int r[2][2][3] = { { { 0 } } }; float t[2][2] = { { 0 } };
        for (int i = 0; i < n; i++) stairtest(&w, l[i], r, t, ac > 3);
        for (int k = 0; k < 2; k++) for (int u = 0; u < 2; u++) printf("%-8s %-7s ok %d, haengt %d, im Mittel %.2f s (oben kein Platz: %d, lange Treppen: %d)\n", k ? "nass" : "trocken", u ? "rauf" : "runter", r[k][u][0], r[k][u][1], t[k][u] / (r[k][u][0] ? r[k][u][0] : 1), r[k][0][2], r[k][1][2]);
        return 0;
    }
    w.monmode = MON_PEACE;
    if (ac > 2 && !strcmp(av[2], "kisten")) {
        int r[8] = { 0 };
        for (int i = 0; i < n; i++) bad += blocktest(&w, l[i], r, ac > 3);
        int q[3] = { 0 };
        for (int i = 0; i < n; i++) bad += lifttest(&w, l[i], q, ac > 3);
        printf("Aufzuege mit Kiste: %d gefahren, %d stehen geblieben, %d verloren\n", q[0], q[1], q[2]);
        printf("geschoben %d, versperrt %d, gefallen %d; gezogen %d, versperrt %d, gefallen %d; durch Teleporter %d; Fehler %d\n", r[0], r[1], r[2], r[4], r[5], r[6], r[3], bad);
        return bad;
    }
    if (ac > 2 && !strcmp(av[2], "wege")) return waytest(&w, ac > 3);
    if (ac > 2 && !strcmp(av[2], "affe")) return monkeytest(&w, ac > 3 ? atoi(av[3]) : 0, ac > 4 ? atoi(av[4]) : 6);
    if (ac > 2 && !strcmp(av[2], "treffer")) return hittest(&w, ac > 3 ? atoi(av[3]) : 0, ac > 4);
    if (ac > 2 && !strcmp(av[2], "salven")) return bursttest(&w);
    if (ac > 2 && !strcmp(av[2], "eigen")) return friendtest(&w);
    if (ac > 6 && !strcmp(av[2], "weg")) return wayone(&w, ac, av);
    if (ac > 2 && !strcmp(av[2], "abwehr")) return guardtest(&w);
    if (ac > 2 && !strcmp(av[2], "kampf")) return fighttest(&w);
    if (ac > 2 && !strcmp(av[2], "klang")) return cuttest(&w) != 0;
    if (ac > 2 && !strcmp(av[2], "waffen")) { for (int g = 0; g < 2; g++) { g_lang = g; if (!world_load(&w, 5)) return 1; w.fx = 0; bool ok = items_test(b, sizeof b, &w); printf("%s: %s %s\n", g ? "deutsche Tabelle" : "englische Tabelle", ok ? "ok" : "FEHL", b); bad += !ok; } soundcount(); return bad; }
    for (int i = 0; i < n; i++) {
        if (ac > 2 && atoi(av[2]) != l[i]) continue;
        if (!world_load(&w, l[i])) { printf("%d: %s\n", l[i], g_err); bad++; continue; }
        bool ok = world_walktest(&w, b, sizeof b);
        printf("Karte %02d %s %s\n", l[i], ok ? "ok  " : "FEHL", b);
        bad += !ok;
    }
    soundcount();
    printf("Fehler: %d\n", bad);
    return bad;
}
#endif
