/* Monsters. The rules follow the original program step by step ($d592 hatching, $d798 thinking, $dab6 walking, $de22 shooting, $e03a wounds, $e142
 * falling, $1bb84 flying fire); tests/montest.c runs the original code next to these functions. On top of that the display glides between the cells. */
#include "world.h"
#include <math.h>
#include <string.h>

enum { NOWAY, MET, WENT };
uint16_t g_monrnd = 0x4711;                                     /* one random number for everything, as in the original */
#define roll mon_roll
#define look cell_look
#define playerin player_in
#define monin mon_in
int roll(int mul, int bits) { uint16_t v = (uint16_t)(g_monrnd * mul); return g_monrnd = (uint16_t)(v << bits | v >> (16 - bits)); }
const uint8_t *mon_type(int id) { return g_fast.p + 141960 + (id >= 0 && id < 80 ? id : 0) * 22; }

int playerin(const World *w, int x, int y, int z)
{
    for (int i = 0; i < 4; i++) { const Char *c = &w->ch[i]; if (!c->dead && (int)floorf(c->x) == x && (int)floorf(c->y) == y && (int)floorf(c->z + .3f) == z) return i; }
    return -1;
}
Monster *monin(World *w, int x, int y, int z) { for (int i = 0; i < w->nmon; i++) { Monster *m = &w->mon[i]; if (m->on && m->cx == x && m->cy == y && m->cz == z) return m; } return NULL; }
/* a cell the way the original stores it: creatures and closed doors are blocks, an open door leaves nothing */
uint32_t look(World *w, const Monster *self, int x, int y, int z)
{
    uint32_t c = cellat(w, x, y, z);
    int b = blk(c);
    if (b == 20 || b == 21) { if (w->anim[idx3(x, y, z)][0] >= 216) c &= ~(M_BLOCK | C_BLOCK); else return c; }
    if (c & C_BLOCK) return c;
    if (playerin(w, x, y, z) >= 0) return c | C_BLOCK | 32u << 11;
    Monster *m = monin(w, x, y, z);
    if (m && m != self) return c | C_BLOCK | (uint32_t)(8 + m->kind * 4) << 11;
    Sentry *s = sentry_in(w, x, y, z);
    if (s) return c | C_BLOCK | (uint32_t)(24 + s->dir) << 11;
    return c;
}

static struct { uint32_t rest; int lost, n; float t; } s_burst[MAXMON];         /* see mon_shot */
Monster *mon_add(World *w, int type, int cell)
{
    const uint8_t *t = mon_type(type);
    Monster *m = NULL;
    for (int i = 0; i < w->nmon && !m; i++) if (!w->mon[i].on) m = &w->mon[i];
    if (!m) { if (w->nmon >= MAXMON) return NULL; m = &w->mon[w->nmon++]; }
    int stun = g_strict ? m->stun : 0;                          /* the original forgets to clear it when the place of a dead one is used again */
    memset(m, 0, sizeof *m);
    memset(&s_burst[m - w->mon], 0, sizeof s_burst[0]);
    m->stun = stun; m->on = true; m->type = type; m->kind = t[8] == 20 || t[8] == w->L.mons[0] ? 0 : 1;
    m->phys = be16(t) < 10 ? 10 : be16(t); m->hp = 65535;
    m->cx = cell % AREA % MW; m->cy = cell % AREA / MW; m->cz = cell / AREA;
    m->index = 4; m->timer = (int8_t)t[4];
    (void)roll(47, 8); m->dir = 0;                              /* the original rolls a direction and then forgets it */
    m->fx = m->x = m->cx + .5f; m->fy = m->y = m->cy + .5f; m->fz = m->z = m->cz; m->yaw = m->dir * 1.5707963f; m->t = 1;
    return m;
}

/* ---------------------------------------------------------------- one thought, every fifth of a second */
static int nearest(const World *w, const Monster *m, int *dist)
{
    int best = 0x7FFF, who = -1;
    for (int i = 0; i < 4; i++) {
        const Char *c = &w->ch[i];
        if (c->dead) continue;
        int dx = (int)floorf(c->x) - m->cx, dy = (int)floorf(c->y) - m->cy, dz = 4 * ((int)floorf(c->z + .3f) - m->cz), d = dx * dx + dy * dy + dz * dz;
        if (d <= best) { best = d; who = i; }
    }
    *dist = best;
    return best < 100 ? who : -1;
}
static void setplan(Monster *m, int a, int b, int c, int d) { m->plan[0] = a; m->plan[1] = b; m->plan[2] = c; m->plan[3] = d; }
static void chase(Monster *m, int x, int y, bool flee)
{
    if (m->index < 4) return;
    if (m->index == 5) { setplan(m, 0, 0, 0, 255); m->index = 3; return; }
    m->index = 0;
    int h = x < m->cx ? -1 : x > m->cx, v = y < m->cy ? -1 : y > m->cy;
    static const uint8_t TO[3][3][3] = { { { 0, 3, 1 }, { 3, 0, 2 }, { 3, 2, 0 } }, { { 0, 3, 1 }, { 2, 3, 1 }, { 2, 3, 1 } }, { { 0, 1, 3 }, { 1, 0, 2 }, { 1, 2, 0 } } };
    static const uint8_t AWAY[3][3][3] = { { { 2, 1, 3 }, { 1, 2, 0 }, { 1, 0, 2 } }, { { 2, 1, 3 }, { 0, 1, 3 }, { 0, 1, 3 } }, { { 2, 3, 1 }, { 3, 2, 0 }, { 3, 0, 2 } } };
    const uint8_t *p = (flee ? AWAY : TO)[h + 1][v + 1];
    setplan(m, p[0], p[1], p[2], 5);
}

static int trystep(World *w, Monster *m, const uint8_t *t, int *px, int *py, int *pz)
{
    static const uint32_t UP[4] = { 0x80000020, 0x90000020, 0xa0000020, 0xb0000020 }, DOWN[4] = { 0x9002, 0x9802, 0x8002, 0x8802 };
    int d = m->dir, x = m->cx, y = m->cy, z = m->cz, tx = x + DX[d], ty = y + DY[d], tz = z;
    uint32_t a = look(w, m, x, y, z), b = look(w, m, x, y, z - 1) & 0x1f802;
    if (!(a & 0x601) && !b && (look(w, m, x, y, z - 2) & 0x1f802) != 0x2002 && (a & 0x60004) < 0x40004) return NOWAY;      /* nothing to stand on */
    if ((a & 0xf0000020) == UP[d]) { if (look(w, m, x, y, z + 1) & 0x1fe43) return NOWAY; tz++; }
    else if (b == DOWN[d] && !(look(w, m, tx, ty, tz) & 0x601)) { uint32_t q = look(w, m, tx, ty, tz - 1) & 0x1f842; if (!q || (q >= 0x10002 && q <= 0x17802)) tz--; }
    if (!in3(tx, ty, tz) || w->L.c3[idx3(tx, ty, tz)] >> 29 & 1) return NOWAY;                   /* no monsters beyond this cell */
    uint32_t c = look(w, m, tx, ty, tz), v = c & 0x1f842;
    if (t[9] && (look(w, m, tx, ty, tz + 1) & 0x1fe43)) return NOWAY;                            /* too tall */
    if (t[10] && (c & 0x60004) < 0x60004) return NOWAY;                                         /* lives in deep water */
    *px = tx; *py = ty; *pz = tz;
    if (v) {
        if (v < 0xa002 || v > 0xa802) return MET;
        Door *o = door_at(w, idx3(tx, ty, tz));                                                 /* monsters open every door that has no switch */
        if (o && !o->remote && o->st != 1 && o->open < .85f) { o->st = 1; o->locked = false; }
        return NOWAY;
    }
    uint32_t f = c & 0x601;
    if (!f) {
        uint32_t u = look(w, m, tx, ty, tz - 1) & 0x1f802;
        if (!u || u == 0x2002) return NOWAY;                                                    /* never steps off a ledge */
        if (u >= 0x4002 && u <= 0x17802 && (u <= 0x7802 || u >= 0xb002)) return NOWAY;
    } else if ((t[9] || t[10]) && f == 0x401) return NOWAY;
    return WENT;
}

void player_hurt(World *w, int who, int amount)                 /* loss = amount / physique * 100 of 65535 */
{
    Char *c = &w->ch[who];
    if (c->shield == 87) amount >>= 3;
    int q = amount / (c->physique ? c->physique : 1);
    if (q > 65535) q = 65535;
    hurt(w, c, (float)q * 100 / (w->monmode == MON_EASY ? 4 : 1));
}
static void bite(World *w, Monster *m, const uint8_t *t, int who)
{
    Char *c = &w->ch[who];
    if (t[14] | t[15]) snd_sfx(SB_EXTRA, be16(t + 14), V_MON + (who & 1), 63, be16(t + 16), SP_NORMAL);
    if (t[6] && !(c->immunet > 0) && c->sex <= 1 && (roll(33, 5) & 15) <= t[6] && t[6] * 655 > c->poison) { c->poison = t[6] * 655; c->poisont = c->physique / 50.f; }
    m->bite = .34f;
    float dx = c->x - m->x, dy = c->y - m->y, d = hypotf(dx, dy) + 1e-3f, l = fminf(.5f, fmaxf(0, d - .55f));      /* lunges at the victim */
    m->lx = dx / d * l; m->ly = dy / d * l;
    c->hitdir = atan2f(m->x - c->x, c->y - m->y); c->claw = .5f;
    (void)roll(27, 7);
    player_hurt(w, who, be16(t + 2) << 5 & 0xFFFF);                   /* sixteen bits: the strongest ones lose some of it, as in the original */
}
static void walkon(World *w, Monster *m, const uint8_t *t)
{
    int d = m->plan[m->index];
    if (d > 3) d = roll(47, 8) & 3;
    if (m->dir != d) { m->dir = (m->dir ^ d) == 2 ? (d == 0 || d == 2 ? 1 : d == 1 ? 0 : 2) : d; return; }      /* a quarter turn takes a move */
    if (m->timer < 0) return;
    int x = 0, y = 0, z = 0, r = trystep(w, m, t, &x, &y, &z);
    if (r == MET) { int p = playerin(w, x, y, z); if (p >= 0) { bite(w, m, t, p); return; }
        Sentry *s = sentry_in(w, x, y, z);
        if (s) { if (t[14] | t[15]) snd_sfx(SB_EXTRA, be16(t + 14), V_MON + 1, 63, be16(t + 16), SP_NORMAL); m->bite = .34f; m->lx = DX[m->dir] * .3f; m->ly = DY[m->dir] * .3f; if (g_strict) s = &w->sentry[0]; if (s->on) sentry_loss(w, s, be16(t + 2) << 3); return; } }
    if (r != WENT) { m->index++; return; }
    m->cx = x; m->cy = y; m->cz = z; m->index = 4;
    m->fx = m->x; m->fy = m->y; m->fz = m->z; m->t = 0; m->dur = .2f * (t[4] > 0 && t[4] < 100 ? t[4] : 1);
    uint32_t boom = mine_blow(w, idx3(x, y, z));
    if (boom) mon_wound(w, m, boom, -1);
}

/* ---------------------------------------------------------------- flying fire */
static void burn(World *w, const Ball *b)
{
    if (!in3(b->x, b->y, b->z)) return;
    int i = idx3(b->x, b->y, b->z), p = playerin(w, b->x, b->y, b->z);
    Sentry *s;
    mine_blow(w, i);
    if ((w->L.c[i] & M_AUX) == C_AUX && w->L.style != 4) hatch(w, i);
    if (p >= 0) { int d = (b->dens + 1) * 4000; if (w->ch[p].shield == 86) d >>= 3; player_hurt(w, p, d); if (!w->ch[p].dead) gear_wear(w, &w->ch[p], d); }
    if ((s = sentry_in(w, b->x, b->y, b->z))) sentry_wound(w, s, ((g_strict ? s->dir : b->dens) + 1) * 5500);
    if (b->loose) {                                             /* aimed freely: everybody close to this part of its way */
        for (int k = 0; k < w->nmon; k++) {
            Monster *m = &w->mon[k];
            if (!m->on) continue;
            float mx = m->cx + .5f - b->ox + b->dx, my = m->cy + .5f - b->oy + b->dy, mz = m->cz + .5f - b->oz + b->dz, t = mx * b->dx + my * b->dy + mz * b->dz;
            if (t > .5f && t <= 1.5f && hypotf(hypotf(mx - b->dx * t, my - b->dy * t), mz - b->dz * t) < .5f) mon_wound(w, m, (b->dens + 1) * 7000, -1);
        }
        return;
    }
    Monster *m = monin(w, b->x, b->y, b->z);
    if (m) mon_wound(w, m, (b->dens + 1) * 7000, -1);
}
static bool shut(int style, uint32_t c) { uint32_t k = c & 0x1f800; return c & 0x40 || ((c & 2) && ((k == 0x2000 && style != 0 && style != 2) || (k >= 0x8000 && k <= 0xa800))); }
void ball_put(World *w, int x, int y, int z, int dir, int period, int dens, int mode, int avoid, float fx, float fy, float fz)        /* $1c1d8 */
{
    for (int i = 0; i < MAXBALL; i++) if (!w->ball[i].on) {
        Ball *b = &w->ball[i];
        memset(b, 0, sizeof *b);
        b->on = true; b->x = x; b->y = y; b->z = z; b->dir = dir; b->period = period; b->dens = dens; b->mode = mode; b->avoid = avoid;
        b->px = b->fx = fx; b->py = b->fy = fy; b->pz = b->fz = fz;
        burn(w, b);
        return;
    }
}
static bool barred(World *w, int x, int y, int z)                /* $15946: fire starts in the own cell if the next one is closed */
{
    uint32_t c = look(w, NULL, x, y, z), k = c & 0x1f802;
    return (c & 0x40) || (k == 0x2002 && w->L.style != 0 && w->L.style != 2) || ((k == 0xa002 || k == 0xa802) && w->L.style != 1 && w->L.style != 3);
}
void ball_from(World *w, int x, int y, int z, int dir, int period, int dens, int mode, int way, float fx, float fy, float fz)
{
    int a = x + (dir < 4 ? DX[dir] : 0), b = y + (dir < 4 ? DY[dir] : 0);
    if (barred(w, a, b, z)) { a = x; b = y; }
    ball_put(w, a, b, z, dir, period, dens, mode, (way + 2) & 3, fx, fy, fz);
}
bool ball_in(const World *w, int x, int y, int z) { for (int i = 0; i < MAXBALL; i++) if (w->ball[i].on && w->ball[i].x == x && w->ball[i].y == y && w->ball[i].z == z) return true; return false; }
static int along(World *w, Ball *b, int style, bool first)                   /* one cell further on a free line; 0 = something is in the way, -1 = left the map */
{
    int ix = b->x, iy = b->y, iz = b->z;
    for (int k = 1; k <= 10; k++) {
        float nx = b->ox + b->dx * k * .1f, ny = b->oy + b->dy * k * .1f, nz = b->oz + b->dz * k * .1f;
        int x = (int)floorf(nx), y = (int)floorf(ny), z = (int)floorf(nz);
        if (x == ix && y == iy && z == iz) continue;
        uint32_t c = look(w, NULL, x, y, z);
        if (!in3(x, y, z) || c == 0x40) return -1;
        if ((z < iz && (look(w, NULL, ix, iy, iz) & 1)) || (z > iz && (c & 1)) || (first ? barred(w, x, y, z) : shut(style, c))) { b->x = ix; b->y = iy; b->z = iz; return 0; }
        ix = x; iy = y; iz = z;
    }
    b->ox += b->dx; b->oy += b->dy; b->oz += b->dz; b->x = ix; b->y = iy; b->z = iz;
    return 1;
}
void ball_throw(World *w, int who, int dens)                    /* the fireball of a power; level aim rolls along the floor like the original one */
{
    Char *c = &w->ch[who];
    float p = fabsf(c->pitch) < .44f ? 0 : c->pitch, q = cosf(p);
    Ball t;
    memset(&t, 0, sizeof t);
    t.loose = true; t.dx = sinf(c->yaw) * q; t.dy = -cosf(c->yaw) * q; t.dz = sinf(p); t.ox = c->x; t.oy = c->y; t.oz = c->z + .5f;
    t.x = (int)floorf(t.ox); t.y = (int)floorf(t.oy); t.z = (int)floorf(c->z + .3f);
    int dir = fabsf(t.dz) > .7f ? (t.dz > 0 ? 5 : 4) : fabsf(t.dx) > fabsf(t.dy) ? (t.dx > 0 ? 1 : 3) : t.dy > 0 ? 2 : 0;
    if (along(w, &t, 1, true) <= 0) { ball_put(w, t.x, t.y, t.z, dir, 0, dens, 1, (dir + 2) & 3, c->x, c->y, c->z + .55f); return; }
    for (int i = 0; i < MAXBALL; i++) if (!w->ball[i].on) {
        Ball *b = &w->ball[i];
        *b = t;
        b->on = true; b->dir = dir; b->dens = dens; b->mode = 1; b->avoid = (dir + 2) & 3;
        b->px = b->fx = c->x; b->py = b->fy = c->y; b->pz = b->fz = c->z + .55f;
        burn(w, b);
        return;
    }
}
static void fire(World *w, const Monster *m, const uint8_t *t)
{
    snd_sfx(SB_EXTRA, 8, V_MON + 5, hearing(w, m->x, m->y, m->z), 95, SP_NONE);
    ball_from(w, m->cx, m->cy, m->cz, m->dir, t[18], t[5] - 1, t[19], m->dir, m->x, m->y, m->z + .5f);
}
static bool shootat(World *w, Monster *m, const uint8_t *t)     /* somebody straight ahead? */
{
    for (int i = 1; i <= t[7] + 1; i++) {
        uint32_t c = look(w, m, m->cx + DX[m->dir] * i, m->cy + DY[m->dir] * i, m->cz);
        if (!(c & 2)) continue;
        int b = BLK(c);
        if (b == 4) { if (w->L.style == 0 || w->L.style == 2) continue; return false; }
        if (b == 5 || b == 7) continue;
        if (b < 0x18 || b > 0x2f || (b >= 0x1c && b < 0x20)) return false;
        fire(w, m, t);
        return true;
    }
    return false;
}
void ball_tick(World *w)                                        /* $1bb84 */
{
    static const uint16_t HISS[4] = { 256, 276, 296, 316 };
    bool burnt = false;                                         /* trees stop only the first ball of a round: afterwards the original looks at the wrong address, which is the direction of number 23 */
    for (int i = 0; i < MAXBALL; i++) {
        Ball *b = &w->ball[i];
        if (!b->on || b->period == 255) continue;
        if (b->count < b->period) { b->count++; continue; }
        b->count = 0;
        bool stop = false;
        int style = burnt ? w->ball[23].dir : w->L.style;
        if (b->loose) {
            int k = along(w, b, style, false);
            if (k < 0) { b->on = false; continue; }
            b->fx = b->px; b->fy = b->py; b->fz = b->pz; b->t = 0;
            if (k) { burn(w, b); burnt = true; b->count++; continue; }
            b->loose = false; stop = true;
        }
        int x = b->x + (b->dir < 4 ? DX[b->dir] : 0), y = b->y + (b->dir < 4 ? DY[b->dir] : 0), z = b->z + (b->dir == 4 ? -1 : b->dir == 5);
        uint32_t c = look(w, NULL, x, y, z);
        bool floor = b->dir == 4 ? look(w, NULL, b->x, b->y, b->z) & 1 : b->dir == 5 ? c & 1 : false;
        if (!floor && !stop && c == 0x40) { b->on = false; continue; }
        b->fx = b->px; b->fy = b->py; b->fz = b->pz; b->t = 0;
        if (floor || stop || shut(style, c)) {                              /* rebounds in any direction and gets weaker */
            int r = roll(47, 7) & 7;
            if (r > 5) r >>= 1;
            if (b->mode && r == b->avoid) r = (r + 2) & 3;
            b->dir = r;
            if (b->mode) snd_sfx(SB_EXTRA, 26, V_MON + 2, hearing(w, b->x, b->y, b->z), HISS[b->dens > 1 ? (b->mode == 1 ? b->dens - 1 : b->dens) & 3 : 0], SP_NONE);
            if (b->mode == 1 && --b->dens < 0) { b->on = false; continue; }
            if (b->mode == 2) { b->on = false; continue; }
        } else { b->x = x; b->y = y; b->z = z; }
        burn(w, b);
        burnt = true;
        b->count++;
    }
}

void mon_tick(World *w)                                         /* $d798 */
{
    for (int i = 0; i < w->nmon; i++) {
        Monster *m = &w->mon[i];
        if (!m->on) continue;
        const uint8_t *t = mon_type(m->type);
        int speed = (int8_t)t[4], dist;
        if (m->stun) { m->stun--; continue; }
        if (m->timer >= 0) { if (--m->timer) continue; m->timer = speed; }
        int p = nearest(w, m, &dist);
        if (p < 0) continue;
        bool close = speed >= 0 && dist <= 1;
        if (speed < 0 || close) m->index = 4;
        if (!close && t[5] && shootat(w, m, t)) continue;
        chase(m, (int)floorf(w->ch[p].x), (int)floorf(w->ch[p].y), !close && be16(t + 12) > (int)m->hp);
        walkon(w, m, t);
    }
}

void mon_fall(World *w)                                         /* $e142, one floor at a time */
{
    for (int i = 0; i < w->nmon; i++) {
        Monster *m = &w->mon[i];
        if (!m->on) continue;
        uint32_t c = look(w, m, m->cx, m->cy, m->cz);
        if (c & 1) continue;
        uint32_t d = look(w, m, m->cx, m->cy, m->cz - 1), k = d & 0x1f802;
        if (!(d & 2)) {
            if (m->cz < 1 || border(d)) continue;
            m->cz--; m->fx = m->x; m->fy = m->y; m->fz = m->z; m->t = 0; m->dur = .12f;
        } else if (k == 0x3002) {                               /* fell into a teleporter */
            int at = idx3(m->cx, m->cy, m->cz - 1), to = (w->L.c3[at] & 0xFFFF) >> 2;
            if (to < CELLS && !(look(w, m, to % AREA % MW, to % AREA / MW, to / AREA) & 2)) {
                m->cx = to % AREA % MW; m->cy = to % AREA / MW; m->cz = to / AREA; m->fx = m->x = m->cx + .5f; m->fy = m->y = m->cy + .5f; m->fz = m->z = m->cz; m->t = 1;
                snd_sfx(SB_CHIP, 3, V_MISC, hearing(w, m->x, m->y, m->z), 683, SP_NORMAL);
            }
        } else if (k >= 0x4002 && k < 0x8002) { Monster *o = monin(w, m->cx, m->cy, m->cz - 1); if (o) mon_wound(w, o, 2500 << 6, -1); }
        else if (k >= 0xc002 && k <= 0xd802) { Sentry *s = sentry_in(w, m->cx, m->cy, m->cz - 1); if (s) sentry_wound(w, s, 2500); }
        else if (k >= 0x10002 && k <= 0x17802) { int p = playerin(w, m->cx, m->cy, m->cz - 1); if (p >= 0) player_hurt(w, p, 2500); }
    }
}

/* ---------------------------------------------------------------- wounds and death */
bool mon_wound(World *w, Monster *m, uint32_t amount, int who)
{
    if (!m->on) return false;
    const uint8_t *t = mon_type(m->type);
    uint32_t q = amount / m->phys;
    uint32_t loss = (q > 65535 ? 65535 : q) * 100;
    m->hit = 1;
    if (loss <= (uint32_t)m->hp) {
        m->hp -= loss;
        if (t[21]) m->stun = loss / 5000 > 127 ? 127 : loss / 5000;                              /* staggers */
        return false;
    }
    int i = idx3(m->cx, m->cy, m->cz);
    uint32_t c = w->L.c[i], u = cellat(w, m->cx, m->cy, m->cz - 1);
    m->on = false; m->hp = 0;
    blood(w, m->x, m->y, m->z + .4f, 60, 9, 14);
    if (!(c & C_AUX) && ((c & 1) || ((u & 2) && (u & 0x1f802) <= 0x802))) setc(w, i, (c & ~M_AUX) | C_AUX | (uint32_t)(14 + m->kind) << 28);
    if (who >= 0) { Char *h = &w->ch[who]; h->experience = h->experience + be16(t) / 10 > 60000 ? 60000 : h->experience + be16(t) / 10; h->kills++; }
    return true;
}

/* The original takes the damage of a whole burst at once ($15a8a) and then divides by the strength of the monster. Here the rounds fly one by one: what is lost in each division is
 * kept for the next round, otherwise small rounds do nothing at all to the strongest ones. A burst also staggers as a whole. */
bool mon_shot(World *w, Monster *m, uint32_t amount, int who, int series)
{
    int i = (int)(m - w->mon);
    if (w->time - s_burst[i].t > .6f || w->time < s_burst[i].t) memset(&s_burst[i], 0, sizeof s_burst[i]);
    s_burst[i].t = w->time;
    amount += s_burst[i].rest;
    uint32_t q = amount / m->phys;
    s_burst[i].rest = amount - q * m->phys;
    const int stun = m->stun;
    bool dead = mon_wound(w, m, q * m->phys, who);
    if (dead) { memset(&s_burst[i], 0, sizeof s_burst[i]); return true; }
    s_burst[i].lost += (int)(q > 65535 ? 65535 : q) * 100;
    if (mon_type(m->type)[21]) { int k = s_burst[i].lost / 5000; if (k > 127) k = 127; m->stun = k > stun ? k : stun; }
    if (++s_burst[i].n >= (series > 0 ? series : 1)) s_burst[i].n = s_burst[i].lost = 0;
    return false;
}

/* ---------------------------------------------------------------- eggs: the original looks at one row of the map every tenth of a second */
static void eggs(World *w)
{
    if (w->eggz < 1) w->eggz = 1;
    uint32_t clock = (uint32_t)(w->time * 50) & 0xFFFF;
    for (int x = 0; x < MW; x++) {
        int i = idx3(x, w->eggy, w->eggz);
        uint32_t c = w->L.c[i], t = w->L.c2[i] >> 20;
        if ((c & M_AUX) != C_AUX || t == 0xffd || t == 0xfff) continue;
        if (t == 0xffe) t = g_monrnd & 0xfff;
        if (((t * 1000) & 0xFFFF) > clock || (look(w, NULL, x, w->eggy, w->eggz) & 2)) continue;
        hatch(w, i);
        if (w->L.c3[i] >> 28 & 1 && (w->L.c[i] & M_AUX) != C_AUX) setc(w, i, w->L.c[i] & ~M_AUX);       /* leaves no shell */
    }
    if (++w->eggy >= MW) { w->eggy = 1; if (++w->eggz >= MH) w->eggz = 1; }
}

static float ahead(World *w, const Ball *b)                     /* how much of the next cell is free, for the eye */
{
    if (b->period == 255) return 0;
    if (b->loose) { for (int k = 1; k <= 10; k++) if (solidpt(w, b->ox + b->dx * k * .1f, b->oy + b->dy * k * .1f, b->oz + b->dz * k * .1f)) return (k - 1) * .1f; return 1; }
    const int x = b->x + (b->dir < 4 ? DX[b->dir] : 0), y = b->y + (b->dir < 4 ? DY[b->dir] : 0), z = b->z + (b->dir == 4 ? -1 : b->dir == 5);
    const uint32_t c = look(w, NULL, x, y, z);
    const bool floor = b->dir == 4 ? look(w, NULL, b->x, b->y, b->z) & 1 : b->dir == 5 ? c & 1 : false;
    return floor || shut(w->L.style, c) ? .38f : 1;
}
void mon_step(World *w, float dt)                               /* called for every picture */
{
    if (w->L.style != 4) { w->eggt += dt; while (w->eggt >= .1f) { w->eggt -= .1f; eggs(w); } }
    w->mont += dt; while (w->mont >= .2f) { w->mont -= .2f; sentry_tick(w); if (w->monmode != MON_PEACE) mon_tick(w); }
    w->ballt += dt; while (w->ballt >= .22f) { w->ballt -= .22f; ball_tick(w); }
    w->fallt += dt; while (w->fallt >= .12f) { w->fallt -= .12f; block_fall(w); mon_fall(w); sentry_fall(w); }
    sentry_step(w, dt);
    for (int i = 0; i < w->nmon; i++) {
        Monster *m = &w->mon[i];
        if (!m->on) continue;
        m->hit = fmaxf(0, m->hit - dt * 5); m->bite = fmaxf(0, m->bite - dt);
        m->t = fminf(1, m->t + dt / fmaxf(m->dur, .01f));
        float gx = m->cx + .5f, gy = m->cy + .5f, gz = m->cz, k = m->t;
        m->lx *= expf(-dt * 9); m->ly *= expf(-dt * 9);
        m->x = m->fx + (gx - m->fx) * k + m->lx * fminf(1, (.34f - m->bite) * 12) * (m->bite > 0); m->y = m->fy + (gy - m->fy) * k + m->ly * fminf(1, (.34f - m->bite) * 12) * (m->bite > 0);
        m->z = m->fz + (gz - m->fz) * k + (k < 1 && m->dur > .13f ? fabsf(sinf(k * 6.2831853f)) * .03f : 0);
        m->yaw += remainderf(m->dir * 1.5707963f - m->yaw, 6.2831853f) * (1 - expf(-dt * 14));
    }
    for (int i = 0; i < MAXBALL; i++) {
        Ball *b = &w->ball[i];
        if (!b->on) continue;
        float per = .22f * (b->period ? b->period : 1);
        b->t = fminf(1, b->t + dt / per);
        const float gx = b->loose ? b->ox : b->x + .5f, gy = b->loose ? b->oy : b->y + .5f, gz = b->loose ? b->oz + .05f : b->z + .5f;
        /* it burns a cell the moment it gets there, so the picture must be there as well: from the cell it is in towards the next one. What it was off (muzzle, rebound) fades quickly. */
        const float go = b->t * ahead(w, b), late = expf(-b->t * per * 14);
        b->px = gx + (b->loose ? b->dx : b->dir < 4 ? DX[b->dir] : 0) * go + (b->fx - gx) * late; b->py = gy + (b->loose ? b->dy : b->dir < 4 ? DY[b->dir] : 0) * go + (b->fy - gy) * late;
        b->pz = gz + (b->loose ? b->dz : b->dir == 4 ? -1 : b->dir == 5) * go + (b->fz - gz) * late;
        float s = .06f + .05f * b->dens;
        light(w, b->px, b->py, b->pz, 2.6f, 1.3f, .4f, 3 + b->dens, .06f);
        for (int q = 0; q < (w->fx ? 3 : 1); q++) if (frnd() < dt * 60) {
            Part *p = padd(w, 2, b->px + (frnd() - .5f) * s, b->py + (frnd() - .5f) * s, b->pz + (frnd() - .5f) * s, (frnd() - .5f) * .5f, (frnd() - .5f) * .5f, .2f + frnd() * .4f, .22f + frnd() * .2f, s, 22);
            p->grow = .25f; p->ramp = 2;
            if (q == 0) { p = padd(w, 0, b->px, b->py, b->pz, (frnd() - .5f) * 1.4f, (frnd() - .5f) * 1.4f, frnd(), .3f + frnd() * .3f, .016f, 1); p->ramp = 1; p->grav = 2; }
        }
    }
}
