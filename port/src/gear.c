/* Mines, sentries, psionic powers, and what falls, fire and water do to people and their things. The rules follow the original program:
 * $15260 using what is in hand, $1cb0a mines, $1c30a..$1c6f6 sentries, $15c90 the 29 powers, $1b2dc and $1467a wear, $1cc76 falls.
 * tests/montest.c runs the original code next to these functions. Aiming freely instead of in four directions is new. */
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { PSI = 82 };                                              /* first power in the item table */
int g_strict;                                                   /* tests only: with the slips of the original (sentries aim at their own team, look past the edge of the map, a bite always hurts the first sentry, fire hurts by the way a sentry faces) */
static float srnd(void) { return frnd() * 2 - 1; }
static int dir4(const Char *c) { return (int)floorf(remainderf(c->yaw, 6.2831853f) / 1.5707963f + 4.5f) & 3; }
static void cellof(const Char *c, int *x, int *y, int *z) { *x = (int)floorf(c->x); *y = (int)floorf(c->y); *z = (int)floorf(c->z + .3f); }
int gear_front(const Char *c) { int x, y, z, d = dir4(c); cellof(c, &x, &y, &z); x += DX[d]; y += DY[d]; return in3(x, y, z) ? idx3(x, y, z) : -1; }
static void glow(Char *c, int col) { c->flash = 1; for (int k = 0; k < 3; k++) c->flashcol[k] = PAL[col & 31][k] / 255.f; }

/* ---------------------------------------------------------------- wear */
static bool ruin(Slot *s, uint16_t *d0)                         /* $1b31e: one thing takes damage; what breaks stays as a lump of the same size */
{
    const uint8_t *t = item(s->id);
    if (!t || !be16(t + 258)) return false;
    uint32_t v = (uint16_t)((s->dmg << 8) + *d0);
    if (v < (uint32_t)be16(t + 258)) { s->dmg = v >> 8; return false; }
    *d0 = (*d0 & 0xFF00) | t[256];
    s->id = t[256] == 6 ? 52 : t[256] == 5 ? 111 : 22;
    return true;
}
static bool spared(const World *w, const Char *c) { int i = (int)(c - w->ch); return !g_strict && i != w->active && !w->human[i]; }       /* new: companions keep their things, nobody looks after them */
void gear_wear(World *w, Char *c, uint32_t amount)              /* $1b2dc: fire is shared out among everything carried */
{
    int n = c->hand.id != 0;
    for (int i = 0; i < BAG; i++) n += c->bag[i].id != 0;
    if (!n || spared(w, c)) return;
    uint16_t d = (uint16_t)(amount / n);
    ruin(&c->hand, &d);
    for (int i = 0; i < BAG; i++) ruin(&c->bag[i], &d);
    items_weigh(c);
}
int g_softfall, g_softwet;
void gear_soak(World *w, Char *c)                               /* $1467a, once a second in deep water: hand and the first sixteen things */
{
    if (c->aqua == 100 || spared(w, c) || g_softwet > 1) return;
    for (int i = -1; i < 16; i++) {
        Slot *s = i < 0 ? &c->hand : &c->bag[i];
        const uint8_t *t = item(s->id);
        if (!t || !t[257]) continue;
        uint16_t d = (uint16_t)(t[257] << 8 >> (g_softwet == 1));
        ruin(s, &d);
    }
    items_weigh(c);
}
void gear_fall(World *w, int who, int levels, uint32_t cell)    /* $1cd0a: doubles with every floor; water softens the landing */
{
    static const uint16_t LOSS[8] = { 0, 0, 65, 163, 327, 656, 1312, 2624 };      /* the modern way, by blocks, 655 = full health: one is free, then 10, 25, 50 per cent, from five on deadly; the same for everybody, whatever he carries */
    Char *c = &w->ch[who];
    uint32_t d = (uint32_t)(uint16_t)(c->weight / (c->agility ? c->agility : 1) + c->physique) << 5;
    for (int i = 0; i < levels; i++) { d <<= 1; if (d > 0x1000000) d = 0x1000000; }
    if (g_softfall == 1) d = (uint32_t)LOSS[levels < 7 ? levels : 7] * (c->physique ? c->physique : 1);           /* player_hurt() divides by it again */
    if ((cell & C_WATER) && !border(cell)) { if (WATERT(cell) >= 1) return; d >>= 2; }
    if (g_softfall < 2 && d) player_hurt(w, who, (int)d);
    snd_sfx(SB_CHIP, 2, V_LAND + (who & 1), levels > 1 ? 60 : 42, levels > 1 ? 440 : 310, SP_NONE);      /* not in the original: there one hears only the cry; on a voice of its own, so that no footstep cuts it off */
}

/* ---------------------------------------------------------------- mines */
int mine_at(const World *w, int cell)                           /* an armed one lying there? */
{
    if (cell < 0 || cell >= CELLS) return 0;
    uint32_t c = w->L.c[cell];
    if (!(c & C_AUX) || AUXT(c) < 2 || AUXT(c) > 6) return 0;
    int id = w->L.c3[cell] & 255;
    const uint8_t *t = item(id);
    return t && t[254] == 13 ? id : 0;
}
uint32_t mine_blow(World *w, int cell)                          /* $1cb0a: fire in six directions; returns what it does to whoever stepped on it */
{
    static const uint8_t D[6] = { 0, 2, 1, 3, 5, 4 };
    int id = mine_at(w, cell), x = cell % AREA % MW, y = cell % AREA / MW, z = cell / AREA;
    if (!id) return 0;
    const uint8_t *t = item(id);
    setc(w, cell, w->L.c[cell] & ~(0xF0000000u | C_AUX));
    for (int k = 0; k < 6; k++) if (t[274 + k]) ball_put(w, x, y, z, D[k], 1, t[274 + k] - 1, 1, 255, x + .5f, y + .5f, z + .3f);
    boomfx(w, x + .5f, y + .5f, z + .2f, t[274] > 2 ? 1.6f : 1, 0);
    decal_soot(w, x + .5f, y + .5f, z + .02f, .9f);
    return (uint32_t)be16(t + 274 + 280) << 11;                 /* the original reads its strength from the record of the next thing by mistake: deadly for nearly everybody */
}

/* ---------------------------------------------------------------- sentries */
Sentry *sentry_in(World *w, int x, int y, int z) { for (int i = 0; i < MAXSENTRY; i++) { Sentry *s = &w->sentry[i]; if (s->on && s->x == x && s->y == y && s->z == z) return s; } return NULL; }
Sentry *sentry_add(World *w, int id, int cell, int dir, int owner)
{
    const uint8_t *t = item(id);
    for (int i = 0; i < MAXSENTRY; i++) if (!w->sentry[i].on) {
        Sentry *s = &w->sentry[i];
        *s = (Sentry){ .on = true, .x = cell % AREA % MW, .y = cell % AREA / MW, .z = cell / AREA, .dir = dir, .id = id, .owner = owner, .arm = be16(t + 274), .hp = 65535, .phys = be16(t + 278),
            .turn = 50, .multi = t[280], .all = t[281], .range = t[282], .dens = t[283], .yaw = dir * 1.5707963f };
        s->fz = s->z;
        return s;
    }
    return NULL;
}
bool sentry_place(World *w, int who)                            /* $153c8 */
{
    Char *c = &w->ch[who];
    int f = gear_front(c), x, y, z;
    if (f < 0) { c->noroom = 3; return false; }
    x = f % AREA % MW; y = f % AREA / MW; z = f / AREA;
    uint32_t v = cell_look(w, NULL, x, y, z), u = cell_look(w, NULL, x, y, z - 1);
    if (border(v) || (v & C_BLOCK)) { c->noroom = 3; return false; }
    int b = u & C_BLOCK ? (int)BLK(u) : B_NONE;                 /* it stands on walls, crates, monsters and stairs; a floor of its own is enough, too (the original looked at the wrong floor) */
    if (!(v & C_FLOOR) && !(u & C_FLOOR) && !((b < 8 && b != B_SCENERY) || (b > 15 && b < 20))) { c->invalidt = 3; return false; }
    if (!sentry_add(w, c->hand.id, f, dir4(c), who + 1)) { c->noroom = 3; return false; }
    snd_sfx(SB_CHIP, 7, V_PLACE, 63, 182, SP_NONE);
    return true;
}
void sentry_loss(World *w, Sentry *s, uint32_t loss)            /* $1c6be */
{
    s->hit = 1;
    if (loss <= (uint32_t)s->hp) { s->hp -= (int)loss; return; }
    s->on = false;
    boomfx(w, s->x + .5f, s->y + .5f, s->z + .4f, .7f, 0);
}
void sentry_wound(World *w, Sentry *s, uint32_t amount) { uint32_t q = amount / (s->phys ? s->phys : 1); sentry_loss(w, s, (q > 65535 ? amount & 0xFFFF : q) * 100); }       /* $1c6ac */
static bool scan(World *w, Sentry *s)                           /* $1c5d4: something alive straight ahead? */
{
    for (int i = 1; i <= s->range + 1; i++) {
        int at = idx3(s->x, s->y, s->z) + (DX[s->dir] + DY[s->dir] * MW) * i;
        uint32_t c = g_strict && at >= 0 && at < CELLS ? cell_look(w, NULL, at % AREA % MW, at % AREA / MW, at / AREA) : cell_look(w, NULL, s->x + DX[s->dir] * i, s->y + DY[s->dir] * i, s->z);
        if (!(c & C_BLOCK)) { if (border(c) && !g_strict) return false; continue; }
        int b = BLK(c);
        if (b == B_SCENERY || b == B_REPEL || b == B_PIPE) continue;
        if (b < 8 || (b > 15 && !s->all)) return false;
        if (b > 15 && (b < 32 || b > 47 || !g_strict)) return false;      /* new: it holds its fire as long as one of the team is in the way */
        snd_sfx(SB_EXTRA, 8, V_MON + 6, hearing(w, s->x, s->y, s->z), 95, SP_NONE);
        ball_from(w, s->x, s->y, s->z, s->dir, 1, s->dens - 1, 1, s->dir, s->x + .5f + DX[s->dir] * .3f, s->y + .5f + DY[s->dir] * .3f, s->z + .52f);
        s->kick = 1;
        return true;
    }
    return false;
}
void sentry_tick(World *w)                                      /* $1c544, every fifth of a second */
{
    for (int i = 0; i < MAXSENTRY; i++) {
        Sentry *s = &w->sentry[i];
        if (!s->on) continue;
        if (s->arm) {
            if ((s->arm -= 10) > 0) continue;
            s->arm = 0;
            if (s->owner) w->ch[s->owner - 1].armedt = 3;
        }
        if (s->multi) { if (!s->turn) { s->dir = (s->dir + 1) & 3; s->turn = 60; } s->turn -= 10; }
        scan(w, s);
    }
}
void sentry_fall(World *w)                                      /* $1c430 */
{
    for (int i = 0; i < MAXSENTRY; i++) {
        Sentry *s = &w->sentry[i];
        if (!s->on || (cellat(w, s->x, s->y, s->z) & C_FLOOR)) continue;
        uint32_t u = cell_look(w, NULL, s->x, s->y, s->z - 1);
        if (!(u & C_BLOCK)) { if (s->z > 0 && (g_strict || !border(u))) s->z--; continue; }
        int b = BLK(u), p;
        Monster *m; Sentry *o;
        if (b >= 8 && b <= 15) { if ((m = mon_in(w, s->x, s->y, s->z - 1))) mon_wound(w, m, 2500 << 6, -1); }
        else if (b >= 24 && b <= 27) { if ((o = sentry_in(w, s->x, s->y, s->z - 1))) sentry_wound(w, o, 2500); }
        else if (b >= 32 && b <= 47) { if ((p = player_in(w, s->x, s->y, s->z - 1)) >= 0) player_hurt(w, p, 2500); }
    }
}
void sentry_step(World *w, float dt)                            /* what is shown */
{
    for (int i = 0; i < MAXSENTRY; i++) {
        Sentry *s = &w->sentry[i];
        if (!s->on) continue;
        s->hit = fmaxf(0, s->hit - dt * 5); s->kick = fmaxf(0, s->kick - dt * 8);
        s->yaw += remainderf(s->dir * 1.5707963f - s->yaw, 6.2831853f) * (1 - expf(-dt * 10));
        s->fz += (s->z - s->fz) * (1 - expf(-dt * 12));
        if (s->arm && w->fx && frnd() < dt * 6) padd(w, 0, s->x + .5f, s->y + .5f, s->fz + .62f, 0, 0, .1f, .25f, .016f, 9);       /* a red lamp blinks until it is armed */
    }
}

/* ---------------------------------------------------------------- powers */
static void ring(World *w, float x, float y, float z, int col, float v, int n)
{
    for (int i = 0; i < n && w->fx; i++) { float a = frnd() * 6.28f; Part *p = padd(w, 0, x, y, z, cosf(a) * v, sinf(a) * v, srnd() * .4f, .35f + frnd() * .35f, .02f, i & 1 ? col : 1); p->grow = .01f; }
}
static void halo(World *w, const Char *c, int col)              /* rises around somebody */
{
    for (int i = 0; i < 46 && w->fx; i++) { float a = frnd() * 6.28f; padd(w, 0, c->x + cosf(a) * .3f, c->y + sinf(a) * .3f, c->z + frnd() * .4f, 0, 0, .5f + frnd() * .9f, .5f + frnd() * .5f, .016f, i & 1 ? col : 1); }
    light(w, c->x, c->y, c->z + .5f, PAL[col][0] / 90.f, PAL[col][1] / 90.f, PAL[col][2] / 90.f, 3.5f, .6f);
}
static void bolt(World *w, float x0, float y0, float z0, float x1, float y1, float z1, int n)
{
    for (int k = 0; k < n && w->fx; k++) {
        float ox = 0, oy = 0, oz = 0;
        for (int i = 0; i <= 26; i++) {
            float t = i / 26.f, e = sinf(t * 3.14159f) * .09f;
            ox += (srnd() * e - ox) * .5f; oy += (srnd() * e - oy) * .5f; oz += (srnd() * e - oz) * .5f;
            padd(w, 0, x0 + (x1 - x0) * t + ox, y0 + (y1 - y0) * t + oy, z0 + (z1 - z0) * t + oz, 0, 0, 0, .09f + frnd() * .16f, .014f, i % 3 ? 17 : 1);
        }
    }
    light(w, x1, y1, z1, 1.6f, 2.4f, 4, 4.5f, .18f);
}
static void zap(World *w, int who, int x, int y, int z, uint32_t amount)      /* $15b50: whatever is in this cell */
{
    Char *c = &w->ch[who];
    int p = player_in(w, x, y, z);
    Sentry *s; Monster *m;
    if (p >= 0) { player_hurt(w, p, (int)amount); glow(&w->ch[p], 1); }
    else if ((m = mon_in(w, x, y, z))) mon_wound(w, m, amount, who);
    else if ((s = sentry_in(w, x, y, z))) sentry_wound(w, s, amount);
    else if ((w->L.c[idx3(x, y, z)] & (0xF0000000u | C_AUX)) == C_AUX) hatch(w, idx3(x, y, z));
    (void)c;
}
static void shock(World *w, int who, uint32_t amount, int col)  /* $16264: everything three cells around, through walls, friends too */
{
    Char *c = &w->ch[who];
    int x, y, z; cellof(c, &x, &y, &z);
    for (int dz = -3; dz <= 3; dz++) for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) if ((dx || dy || dz) && in3(x + dx, y + dy, z + dz)) zap(w, who, x + dx, y + dy, z + dz, amount);
    for (int k = 0; k < 3; k++) ring(w, c->x, c->y, c->z + .2f + k * .3f, col, 5 + k, 90);
    light(w, c->x, c->y, c->z + .5f, 4, 4, 3, 9, .5f);
    for (int i = 0; i < 4; i++) w->ch[i].shake = fmaxf(w->ch[i].shake, .6f);
}
static void shocker(World *w, int who, uint32_t amount, int n)  /* $164ca: the first thing in the line of sight, as far as it is */
{
    Char *c = &w->ch[who];
    float q = cosf(c->pitch), dx = sinf(c->yaw) * q, dy = -cosf(c->yaw) * q, dz = sinf(c->pitch), x = c->x, y = c->y, z = c->z + EYEH, ex = x + dx * .3f + cosf(c->yaw) * .1f, ey = y + dy * .3f + sinf(c->yaw) * .1f, ez = z - .14f;
    Monster *m = NULL; Sentry *s = NULL; int p = -1, egg = -1;
    for (float t = 0; t < 24; t += .04f) {
        float nx = x + dx * .04f, ny = y + dy * .04f, nz = z + dz * .04f;
        int X = (int)floorf(nx), Y = (int)floorf(ny), Z = (int)floorf(nz);
        if (!in3(X, Y, Z) || border(w->L.c[idx3(X, Y, Z)]) || solidpt(w, nx, ny, nz)) break;
        x = nx; y = ny; z = nz;
        for (int i = 0; i < w->nmon; i++) if (w->mon[i].on && hypotf(w->mon[i].x - x, w->mon[i].y - y) < .3f && z > w->mon[i].z - .05f && z < w->mon[i].z + 1) m = &w->mon[i];
        for (int i = 0; i < MAXSENTRY; i++) if (w->sentry[i].on && hypotf(w->sentry[i].x + .5f - x, w->sentry[i].y + .5f - y) < .2f && z > w->sentry[i].z && z < w->sentry[i].z + .75f) s = &w->sentry[i];
        for (int i = 0; i < 4; i++) if (i != who && !w->ch[i].dead && hypotf(w->ch[i].x - x, w->ch[i].y - y) < .2f && z > w->ch[i].z && z < w->ch[i].z + .9f) p = i;
        if ((w->L.c[idx3(X, Y, Z)] & M_AUX) == C_AUX && hatches(&w->L) && z - Z < .55f && hypotf(x - X - .5f, y - Y - .5f) < .24f) egg = idx3(X, Y, Z);
        if (m || s || p >= 0 || egg >= 0) break;
    }
    bolt(w, ex, ey, ez, x, y, z, n); ring(w, x, y, z, 17, 1.5f, 30);
    if (m) mon_wound(w, m, amount, who); else if (p >= 0) { player_hurt(w, p, (int)amount); glow(&w->ch[p], 1); } else if (s) sentry_wound(w, s, amount); else if (egg >= 0) hatch(w, egg);
}
static bool empty(World *w, int cell)                           /* nobody and nothing in it */
{
    int x = cell % AREA % MW, y = cell % AREA / MW, z = cell / AREA;
    return cell >= 0 && (g_strict || !border(w->L.c[cell])) && !(cell_look(w, NULL, x, y, z) & C_BLOCK);
}
static void sparkle(World *w, int cell, int col)
{
    for (int i = 0; i < 60 && w->fx; i++) padd(w, 0, cell % AREA % MW + frnd(), cell % AREA / MW + frnd(), cell / AREA + frnd(), 0, 0, .1f + frnd() * .4f, .3f + frnd() * .6f, .018f, i & 1 ? col : 1);
    light(w, cell % AREA % MW + .5f, cell % AREA / MW + .5f, cell / AREA + .5f, PAL[col][0] / 80.f, PAL[col][1] / 80.f, PAL[col][2] / 80.f, 3.5f, .5f);
}
static void cure(Char *c) { c->poison = 0; c->poisont = 0; }

bool psi_cast(World *w, int who, int id)                        /* false = not possible here, costs nothing */
{
    Char *c = &w->ch[who];
    int x, y, z, f = gear_front(c), k = id - PSI;
    cellof(c, &x, &y, &z);
    if (!in3(x, y, z)) return false;
    const int own = idx3(x, y, z);
    switch (k) {
    case 0: case 1: ball_throw(w, who, k ? 3 : 1); break;                                       /* fireball, inferno */
    case 2: for (int d = 3; d >= 0; d--) ball_from(w, x, y, z, d, 0, 1, 1, 3, c->x, c->y, c->z + .5f); break;        /* blast: four directions */
    case 3: for (int d = 3; d >= 0; d--) ball_from(w, x, y, z, d, 0, 3, 0, 3, c->x, c->y, c->z + .5f); break;        /* devastate: these never lose strength while bouncing */
    case 4: case 5: c->shieldt = 60; c->shield = id; halo(w, c, k == 4 ? 22 : 17); break;
    case 6: case 7:                                                                             /* granite and titanium strength */
        c->physique -= c->strong; c->strong = k == 6 ? c->physique / 2 : c->physique;
        if (c->strong > 65535 - c->physique) c->strong = 65535 - c->physique;
        c->physique += c->strong; c->strongt = 60; items_weigh(c); halo(w, c, 13); break;
    case 8:                                                                                     /* a wall of force */
        if (!empty(w, f)) { c->invalidt = 3; return false; }
        setc(w, f, (w->L.c[f] & ~(M_BLOCK | C_BLOCK)) | C_BLOCK | (uint32_t)B_REPEL << 11); w->relight = true; sparkle(w, f, 17); break;
    case 9:
        if (f < 0 || blk(w->L.c[f]) != B_REPEL) { c->invalidt = 3; return false; }
        setc(w, f, w->L.c[f] & ~(M_BLOCK | C_BLOCK)); w->relight = true; sparkle(w, f, 17); break;
    case 10:                                                                                    /* a piece of floor over an abyss */
        if (f < AREA || (w->L.c[f] & C_FLOOR) || (w->L.c[f - AREA] & C_OPAQUE) || (!g_strict && (border(w->L.c[f]) || blk(w->L.c[f]) <= 1))) { c->invalidt = 3; return false; }
        setc(w, f, (w->L.c[f] & ~M_FLOOR) | C_FLOOR | 2u << 9); w->anim[f][1] = 0; sparkle(w, f, 13); break;
    case 11: case 12: c->feathert = 240; items_weigh(c); halo(w, c, 1); break;
    case 13: case 14: shock(w, who, k == 13 ? 20000 : 40000, k == 13 ? 13 : 17); break;
    case 15: case 18: c->aquat = 240; c->aqua = id; halo(w, c, 17); break;
    case 16: {                                                                                  /* parts the water ahead, as high as it stands */
        int d = dir4(c); bool any = false;
        for (int a = x, b = y, n = 0; in3(a, b, z); a += DX[d], b += DY[d], n++) {                /* the cell you stand in may be dry */
            if (!(w->L.c[idx3(a, b, z)] & 0x60004u)) { if (n) break; continue; }
            for (int q = z; q < MH && ((w->L.c[idx3(a, b, q)] & C_WATER) || (w->L.c2[idx3(a, b, q)] >> 11 & 1)); q++) { int i = idx3(a, b, q); setc(w, i, w->L.c[i] & ~0x60004u); w->L.c2[i] &= ~0x800u; if (!(q & 1) || q == z) sparkle(w, i, 17); }
            any = true;
        }
        if (!any) { c->invalidt = 3; return false; }
        break; }
    case 17:                                                                                    /* quench: the water you stand in becomes a bottle of it */
        if (!(w->L.c[own] & C_WATER) || (w->L.c[own] & C_AUX) || !((w->L.c[own] & C_FLOOR) || (z && (w->L.c[own - AREA] & C_OPAQUE)))) { c->invalidt = 3; return false; }
        setc(w, own, (w->L.c[own] & ~(0xF0000000u | C_AUX)) | C_AUX | 3u << 28); w->L.c3[own] = (w->L.c3[own] & 0xFF000000u) | 56; w->dirty = true; halo(w, c, 17); break;
    case 19: case 20: case 21: shocker(w, who, k == 19 ? 10000 : k == 20 ? 30000 : 60000, k - 17); break;
    case 22: for (int i = 0; i < AREA; i++) w->L.c2[z * AREA + i] |= 1u << (6 + who); halo(w, c, 13); break;
    case 23: {                                                                                  /* teleport: any free place of the map */
        int n = 0, a = 0, b = 0, e = 0;
        for (; n < 101; n++) {
            a = mon_roll(67, 3) % 23; b = mon_roll(47, 6) % 23; e = mon_roll(77, 5) % 20;
            uint32_t v = cell_look(w, NULL, a, b, e), u = e ? w->L.c[idx3(a, b, e - 1)] : 0;
            if ((v & (C_BLOCK | C_OPAQUE)) || ball_in(w, a, b, e)) continue;
            if ((v & C_FLOOR) || ((u & C_OPAQUE) && (u & C_BLOCK))) break;
        }
        if (n == 101) { c->misst = 3; return false; }
        for (int q = 0; q < 2; q++) { halo(w, c, 17); if (!q) { c->x = a + .5f; c->y = b + .5f; c->z = e; c->vx = c->vy = c->vz = 0; c->ground = true; c->lastcell = -1; } }
        snd_sfx(SB_CHIP, 3, vbody(who), 63, 683, SP_NONE); glow(c, 17); break; }
    case 24: case 25: cure(c); halo(w, c, 8); break;
    case 26: c->fitness = 65535; cure(c); halo(w, c, 8); break;
    case 27: {                                                                                  /* turns the thing in the middle of the bag into something to eat */
        Slot *s = &c->bag[c->bagpos];
        if (!s->id) { c->invalidt = 3; return false; }
        *s = (Slot){ 54 + mon_roll(77, 5) % 11, 0, 0, 1 }; items_weigh(c); halo(w, c, 13);
        break; }
    case 28: return psi_cast(w, who, PSI + mon_roll(77, 5) % 28);                               /* miracle: one of the others */
    default: return false;
    }
    c->experience = c->experience > 59995 ? 60000 : c->experience + 5;
    return true;
}
bool psi_bag(World *w, int who, int id)                         /* companions take a power right out of the bag */
{
    Char *c = &w->ch[who];
    for (int i = -1; i < BAG; i++) {
        Slot *s = i < 0 ? &c->hand : &c->bag[i];
        if (s->id != id || !s->ammo) continue;
        if (!psi_cast(w, who, id)) return false;
        if (!--s->ammo) { if (i < 0) memset(s, 0, sizeof *s); else items_take1(c, i); }
        items_weigh(c);
        return true;
    }
    return false;
}

void gear_step(World *w, int who, float dt)                     /* what runs out, for everybody alive */
{
    Char *c = &w->ch[who];
    if (c->strong && (c->strongt -= dt) <= 0) { c->physique -= c->strong; c->strong = 0; items_weigh(c); }
    if (c->shield && (c->shieldt -= dt) <= 0) c->shield = 0;
    if (c->feathert > 0 && (c->feathert -= dt) <= 0) { c->feathert = 0; items_weigh(c); }
    if (c->aqua && (c->aquat -= dt) <= 0) c->aqua = 0;
    c->immunet = fmaxf(0, c->immunet - dt); c->armedt = fmaxf(0, c->armedt - dt); c->misst = fmaxf(0, c->misst - dt);
    uint32_t v = cellat(w, (int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z + .3f));
    if (!border(v) && (v & C_WATER) && WATERT(v) >= 2) { if ((c->soakt += dt) >= 1) { c->soakt -= 1; gear_soak(w, c); } } else c->soakt = 0;
    if (c->shield && w->fx && frnd() < dt * 14) { float a = frnd() * 6.28f; padd(w, 0, c->x + cosf(a) * .34f, c->y + sinf(a) * .34f, c->z + frnd() * .8f, 0, 0, .2f, .4f, .013f, c->shield == 86 ? 22 : 17); }
    if (w->human[who] && c->win == WIN_VIEW && c->hand.id) {    /* shows which cell is meant */
        int id = c->hand.id, k = item(id) ? item(id)[254] : -1, f = gear_front(c);
        if (f >= 0 && (k == 23 || (id >= 90 && id <= 92))) order_mark(w, f, dt);
    }
}
