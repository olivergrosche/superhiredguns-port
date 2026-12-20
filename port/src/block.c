/* Blocks that can be pushed and pulled. Rules of the original: $14bfe pushing (whole rows at once), $1685e pulling, $16d30 moving one block with everything
 * that belongs to it, $1ce86 falling, sliding down stairs and crushing what is below. Up to 32 blocks per map, each with its own look ($5130). New: they glide. */
#include "world.h"
#include <math.h>
#include <string.h>

static const uint32_t KEEP = 0xffe606b5u;                       /* what stays in a cell when a block comes or goes */
static int dir4(const Char *c) { return (int)floorf(remainderf(c->yaw, 6.2831853f) / 1.5707963f + 4.5f) & 3; }
static int own(const Char *c) { int x = (int)floorf(c->x), y = (int)floorf(c->y), z = (int)floorf(c->z + .3f); return in3(x, y, z) ? idx3(x, y, z) : -1; }
static uint32_t at(World *w, int i) { return cell_look(w, NULL, i % AREA % MW, i % AREA / MW, i / AREA); }
static int step(int i, int d) { int x = i % AREA % MW + DX[d], y = i % AREA / MW + DY[d]; return in3(x, y, i / AREA) ? i + DX[d] + DY[d] * MW : -1; }
static bool movable(const World *w, int i) { return i >= 0 && (w->L.c[i] & C_MOVES) && blk(w->L.c[i]) <= 1; }
int block_front(const World *w, const Char *c)                 /* the block within reach that can be moved, or -1 */
{
    int o = own(c), d = dir4(c), f = o < 0 ? -1 : step(o, d);
    if (!movable(w, f)) return -1;
    if (g_strict) return f;
    if ((w->L.c[f] & C_PANEL) && PANELT(w->L.c[f])) return -1;  /* a button on it comes first */
    float gap = d == 0 ? c->y - floorf(c->y) : d == 1 ? ceilf(c->x) - c->x : d == 2 ? ceilf(c->y) - c->y : c->x - floorf(c->x);
    return gap < .72f ? f : -1;
}
static bool free_of_things(uint32_t c) { int a = c & C_AUX ? (int)AUXT(c) : -1; return a < 0 || a == 1 || a > 7; }      /* things lying about are in the way */

bool block_to(World *w, int src, int dst)                       /* $16d30 */
{
    uint32_t d = at(w, dst);
    int k = 0;
    while (k < MAXBLOCK && w->L.blocks[k].cell != src) k++;
    if (k == MAXBLOCK) return false;
    if (d & C_BLOCK) {
        if (BLK(d) != B_TELEPORT) return false;
        dst = (int)((w->L.c3[dst] & 0xFFFFFF) >> 2);
        if (dst >= CELLS || (at(w, dst) & C_BLOCK)) return false;
        snd_sfx(SB_CHIP, 3, V_PLACE, hearing(w, dst % AREA % MW, dst % AREA / MW, dst / AREA), 683, SP_NONE);
    } else if (border(d) && !g_strict) return false;
    floor_switch(w, src, false); floor_switch(w, dst, true);
    int up = src + AREA, over = dst + AREA;
    if (up != dst && (w->L.c[dst] & C_AUX) && (AUXT(w->L.c[dst]) <= 7 || AUXT(w->L.c[dst]) > 13)) w->L.c[dst] &= ~C_AUX;         /* squashed */
    w->L.c[src] &= KEEP; w->L.c[dst] &= KEEP;
    if (up < CELLS && over < CELLS && !(w->L.c[up] & C_FLOOR)) {                              /* what stands on top comes along, if there is room */
        uint32_t o = w->L.c[up] & M_AUX;
        w->L.c[up] &= ~C_AUX;
        if (o && (src - AREA == dst || !(w->L.c[over] & (C_FLOOR | C_OPAQUE)))) {
            w->L.c[over] = (w->L.c[over] & ~C_AUX) | o;
            w->L.c2[over] = (w->L.c2[over] & 0xFFF) | (w->L.c2[up] & 0xFFFFF000u);
            w->L.c3[over] = (w->L.c3[over] & 0xFF000000u) | (w->L.c3[up] & 0xFFFFFF);
        }
    }
    w->L.c3[dst] = (w->L.c3[dst] & ~0x40000000u) | (w->L.c3[src] & 0x40000000u);
    w->L.blocks[k].cell = dst;
    uint32_t v = w->L.blocks[k].look;
    w->L.c[dst] |= v;
    if ((v & 0x1f802) != 0x802 && !(w->L.c3[dst] & 0x40000000u)) { w->L.c3[dst] |= 0x40000000u; w->L.c2[src] |= 0x400; }      /* the automap shows that something has changed */
    w->dirty = w->relight = true;
    Slide *s = NULL;
    for (int i = 0; i < MAXSLIDE && !s; i++) if (!w->slide[i].on) s = &w->slide[i];
    if (s) *s = (Slide){ .on = true, .cell = dst, .look = v, .x = src % AREA % MW, .y = src % AREA / MW, .z = src / AREA, .t = 0 };
    return true;
}
static bool overhead(World *w, int i)                           /* nobody climbs onto somebody's head */
{
    uint32_t u = i >= AREA ? at(w, i - AREA) : 0;
    if (!(u & C_BLOCK)) return false;
    int b = BLK(u);
    return ((b >= 8 && b < 16) || (b > 20 && b <= 47)) && !(w->L.c[i] & C_FLOOR);
}
static void dust(World *w, int i)
{
    for (int k = 0; k < 14 && w->fx; k++) { Part *p = padd(w, 2, i % AREA % MW + frnd(), i % AREA / MW + frnd(), i / AREA + .03f, 0, 0, .12f + frnd() * .12f, .5f + frnd() * .4f, .035f, 3); p->grow = .12f; }
}
bool block_push(World *w, int who)                              /* true = there was one in front, moved or not */
{
    Char *c = &w->ch[who];
    int d = dir4(c), f = block_front(w, c), n, last;
    if (f < 0) return false;
    for (last = f; movable(w, n = step(last, d)); last = n) ;
    if (n < 0 || overhead(w, f) || !free_of_things(w->L.c[n])) { c->blockedt = 1.5f; return true; }
    for (int a = last, b = n; ; b = a, a = step(a, d ^ 2)) {
        if (!block_to(w, a, b)) { c->blockedt = 1.5f; return true; }
        dust(w, b);
        snd_sfx(SB_CHIP, 1, V_BLOCK, 63, 452, SP_NONE);
        if (a == f) break;
    }
    return true;
}
bool block_pull(World *w, int who)                              /* one step back, and the block comes after */
{
    Char *c = &w->ch[who];
    int o = own(c), d = dir4(c), f = block_front(w, c), back = o < 0 ? -1 : step(o, d ^ 2);
    if (f < 0) return false;
    if (back < 0 || overhead(w, back) || (at(w, back) & C_BLOCK) || border(w->L.c[back]) || !free_of_things(w->L.c[o])) { c->blockedt = 1.5f; return true; }
    float x = c->x, y = c->y;
    c->x += DX[d ^ 2]; c->y += DY[d ^ 2];                       /* out of the way first */
    if (!block_to(w, f, o)) { c->x = x; c->y = y; c->blockedt = 1.5f; return true; }
    c->pullx = x - c->x; c->pully = y - c->y; c->pullt = SLIDET; c->vx = c->vy = 0;
    dust(w, o); snd_sfx(SB_CHIP, 1, who & 1 ? V_BLOCK + 1 : V_BLOCK + 2, 63, 452, SP_NONE);       /* on the side of the one who pulls */
    return true;
}
static void thud(World *w, int i)
{
    float x = i % AREA % MW + .5f, y = i % AREA / MW + .5f, z = i / AREA;
    snd_sfx(SB_EXTRA, 28, V_BLOCK, hearing(w, x, y, z), 153, SP_NONE);
    dust(w, i);
    for (int k = 0; k < 4; k++) { float d = hypotf(hypotf(w->ch[k].x - x, w->ch[k].y - y), w->ch[k].z - z); if (d < 5) w->ch[k].shake = fmaxf(w->ch[k].shake, .5f * (1 - d / 5)); }
}
static void crush(World *w, int i, uint32_t c, bool falling)    /* falling on something, or lying on it */
{
    int b = BLK(c), x = i % AREA % MW, y = i % AREA / MW, z = i / AREA;
    if (b >= 8 && b < 16) { Monster *m = mon_in(w, x, y, z); if (m) mon_wound(w, m, falling ? 200u * m->phys : 2500u << 6, -1); }
    else if (b >= 24 && b <= 27) { Sentry *s = sentry_in(w, x, y, z); if (s) { if (falling) sentry_loss(w, s, 20000); else sentry_wound(w, s, 2500); } }
    else if (b >= 32 && b <= 47) { int p = player_in(w, x, y, z); if (p >= 0) { if (falling) hurt(w, &w->ch[p], 20000.f / (w->monmode == MON_EASY ? 4 : 1)); else player_hurt(w, p, 2500); } }
}
void block_fall(World *w)                                       /* $1ce86, every 0.12 seconds one floor */
{
    for (int k = 0; k < MAXBLOCK; k++) {
        int i = w->L.blocks[k].cell;
        if (i < AREA || (w->L.c[i] & C_FLOOR)) continue;
        int low = i - AREA; uint32_t u = at(w, low);
        if ((u & C_BLOCK) && BLK(u) != B_TELEPORT) {
            int b = BLK(u);
            if (b >= 16 && b <= 19) {                           /* slides down the stairs */
                int d = (b - 16) ^ 2, side = step(i, d);
                if (side < 0 || (at(w, side) & (C_BLOCK | C_FLOOR))) continue;
                low = side - AREA;
            } else { crush(w, low, u, false); continue; }
        }
        bool landed = w->L.c[low] & C_FLOOR;
        uint32_t below = low >= AREA ? at(w, low - AREA) : C_OPAQUE;
        if (!block_to(w, i, low)) continue;
        if (landed || (below & C_OPAQUE)) { thud(w, low); continue; }
        if (!(below & C_BLOCK)) continue;
        int b = BLK(below);
        if (b < 8 || b > 47) thud(w, low);
        else if (b < 16 || (b >= 24 && b <= 27) || b >= 32) crush(w, low - AREA, below, true);
        else if (b == 22 || b == 23 || b > 27) thud(w, low);
    }
}
void block_step(World *w, float dt)                             /* what is shown */
{
    for (int i = 0; i < MAXSLIDE; i++) if (w->slide[i].on && (w->slide[i].t += dt / (w->slide[i].z > w->slide[i].cell / AREA ? .12f : SLIDET)) >= 1) { w->slide[i].on = false; w->dirty = true; }
    for (int i = 0; i < 4; i++) w->ch[i].pullt = fmaxf(0, w->ch[i].pullt - dt);
}
