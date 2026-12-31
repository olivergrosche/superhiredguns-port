/* Companions: they never explore on their own, but follow, hold, go where they are told, attack, fetch things and defend themselves.
 * The way is looked for on the cells of the map: level, stairs, doors that can be opened, short drops, water. */
#include "world.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float srnd(void) { return frnd() * 2 - 1; }
static void split(int i, int *x, int *y, int *z) { *x = i % AREA % MW; *y = i % AREA / MW; *z = i / AREA; }

/* ---------------------------------------------------------------- ways */
static bool held(const World *w, int x, int y, int z)            /* something to stand on or to swim in */
{
    uint32_t c = cellat(w, x, y, z);
    if ((c & C_FLOOR) && (FLOORT(c) != 2 || w->anim[idx3(x, y, z)][1] < 45)) return true;
    if ((c & C_WATER) && WATERT(c) >= 2) return true;
    if ((c & C_AUX) && AUXT(c) >= 8 && AUXT(c) <= 11) return true;
    if (z < 1) return true;
    uint32_t u = cellat(w, x, y, z - 1);
    int b = blk(u);
    return carries(b) || (b >= 16 && b <= 19) || border(u);
}
int g_nolift;                                                  /* for the tests: 1 = never over a lift, 2 = lifts are floor */
static int nodeof(World *w, const Char *c);
static uint8_t s_mon[CELLS];                                    /* cells with a monster in them */
static int passcost(World *w, const Char *c, int x, int y, int z, int goal)      /* -1 = no way in */
{
    if (!in3(x, y, z)) return -1;
    int i = idx3(x, y, z), b;
    uint32_t v = w->L.c[i];
    if (border(v) || (mine_at(w, i) && i != nodeof(w, c)) || sentry_in(w, x, y, z)) return -1;
    b = blk(v);
    if (b <= 1 || b == B_REPEL || b == B_PIPE || (b >= 16 && b <= 19) || (b == B_TELEPORT && i != goal)) return -1;
    int k = b == B_EXIT && i != goal ? 12 : 0;
    if (s_mon[i] && i != goal) { if (w->monmode == MON_PEACE) return -1; k += 8; }         /* peaceful ones never move, the others will be shot */
    if (b == 20 || b == 21) {
        Door *d = door_at(w, i);
        if (w->anim[i][0] < 215) { if (!d || d->remote || (d->locked && !items_has(c, d->key))) return -1; k += d->locked ? 6 : 3; }
    }
    if (b == B_SCENERY || b == B_PIPE) {                                           /* a tree or a post in the middle: round it, if there is room */
        #define WALL(X, Y) (blk(cellat(w, X, Y, z)) <= 1 || border(cellat(w, X, Y, z)))
        if (b == B_SCENERY && ((WALL(x - 1, y) && WALL(x + 1, y)) || (WALL(x, y - 1) && WALL(x, y + 1)))) return -1;
        k += 3;
    }
    if (i != goal && !(v & C_WATER)) for (int q = 0; q < 32; q++) {                 /* lifts: those that start by themselves leave an empty shaft behind */
        const Lift *l = &w->lift[q];
        if (!l->on || l->x != x || l->y != y || z < l->lo || z > l->hi) continue;
        if (g_nolift || l->automove || l->dir || (int)floorf(l->z + .0005f) != z) { if (g_nolift != 2) return -1; }
    }
    if ((v & C_FLOOR) && FLOORT(v) == 1 && i != goal) k += 14;                     /* floor switches only when told to */
    if ((v & C_WATER) && WATERT(v) >= 2) k += 2;
    return k;
}
static int nodeof(World *w, const Char *c)                       /* the cell somebody stands in */
{
    int x = (int)floorf(c->x), y = (int)floorf(c->y), z = (int)floorf(c->z + .3f), b = blk(cellat(w, x, y, z));
    if (b >= 16 && b <= 19) z++;
    while (z > 0 && !held(w, x, y, z)) z--;
    return in3(x, y, z) ? idx3(x, y, z) : 0;
}
static uint16_t s_cost[CELLS]; static int16_t s_from[CELLS];
static void spread(World *w, const Char *c, int start, int goal, int limit)        /* costs from start to everywhere, or until goal */
{
    static int16_t q[CELLS * 2]; static bool in[CELLS];
    int h = 0, t = 0;
    const int QN = CELLS * 2;
    memset(s_cost, 255, sizeof s_cost); memset(in, 0, sizeof in); memset(s_mon, 0, sizeof s_mon);
    for (int k = 0; k < w->nmon; k++) if (w->mon[k].on && in3(w->mon[k].cx, w->mon[k].cy, w->mon[k].cz)) s_mon[idx3(w->mon[k].cx, w->mon[k].cy, w->mon[k].cz)] = 1;
    bool shut = (blk(w->L.c[start]) == 20 || blk(w->L.c[start]) == 21) && passcost(w, c, start % AREA % MW, start % AREA / MW, start / AREA, -1) < 0;
    s_cost[start] = 0; s_from[start] = -1; q[t++] = (int16_t)start; in[start] = true;
    #define TRY(X, Y, Z, K) do { int k_ = passcost(w, c, X, Y, Z, goal); if (k_ >= 0) { int n_ = idx3(X, Y, Z), v_ = s_cost[i] + (K) + k_; if (v_ < s_cost[n_] && v_ <= limit && v_ < s_cost[goal]) { s_cost[n_] = (uint16_t)v_; s_from[n_] = (int16_t)i; if (!in[n_]) { in[n_] = true; q[t] = (int16_t)n_; t = (t + 1) % QN; } } } } while (0)
    while (h != t) {
        int i = q[h], x, y, z; h = (h + 1) % QN; in[i] = false;
        split(i, &x, &y, &z);
        uint32_t a = w->L.c[i];
        int up = (a & C_AUX) && AUXT(a) >= 8 && AUXT(a) <= 11 ? (int)AUXT(a) - 8 : -1, under = blk(cellat(w, x, y, z - 1));
        for (int d = 0; d < 4; d++) {
            int X = x + DX[d], Y = y + DY[d];
            if (!in3(X, Y, z)) continue;
            if (i == start && shut && ((d & 1) ? (blk(a) == 21 && (DX[d] > 0) != (c->x - x > .5f)) : (blk(a) == 20 && (DY[d] > 0) != (c->y - y > .5f)))) continue;       /* in front of a closed door: only back, not through */
            if (up == d) { if (blk(cellat(w, X, Y, z)) == 16 + d) { TRY(X, Y, z + 1, 3); continue; } }
            if (under == 16 + ((d + 2) & 3) && z > 0) {
                uint32_t l = cellat(w, X, Y, z - 1);
                if ((l & C_AUX) && AUXT(l) == 8u + ((d + 2) & 3) && passcost(w, c, X, Y, z - 1, goal) >= 0) { TRY(X, Y, z - 1, 3); continue; }
            }
            if (passcost(w, c, X, Y, z, goal) < 0) continue;
            uint32_t v = w->L.c[idx3(X, Y, z)];
            int side = (v & C_AUX) && AUXT(v) >= 8 && AUXT(v) <= 11 && (int)AUXT(v) - 8 != d ? 8 : 0;       /* onto a staircase only from its foot */
            if (held(w, X, Y, z)) { TRY(X, Y, z, 2 + side); continue; }
            for (int k = z - 1; k >= z - 2 && k >= 0 && passcost(w, c, X, Y, k, goal) >= 0; k--) if (held(w, X, Y, k)) { TRY(X, Y, k, 2 + (z - k == 1 ? 12 : 45)); break; }     /* a drop, there is no way back */
        }
        if ((a & C_WATER) && WATERT(a) == 3) {
            if (z + 1 < MH && (cellat(w, x, y, z + 1) & C_WATER)) TRY(x, y, z + 1, 3);
            if (z > 0 && (cellat(w, x, y, z - 1) & C_WATER) && !(a & C_FLOOR)) TRY(x, y, z - 1, 3);
        }
    }
    #undef TRY
}
static bool plan(World *w, Char *c, int goal)
{
    int at = nodeof(w, c), n = 0;
    c->goal = goal; c->npath = c->ipath = 0; c->replan = 1.5f; c->stuckt = 0;
    if (at == goal) return true;
    spread(w, c, at, goal, 900);
    if (s_cost[goal] == 0xFFFF) return false;
    for (int i = goal; i >= 0 && i != at; i = s_from[i]) n++;
    int skip = n > MAXPATH ? n - MAXPATH : 0, k = n;                                /* very long ways are walked in parts */
    for (int i = goal; i >= 0 && i != at; i = s_from[i]) { k--; if (k < MAXPATH) c->path[k] = (int16_t)i; }
    c->npath = n - skip;
    return true;
}
static float post(uint32_t c) { int b = blk(c); return b == B_SCENERY ? .3f : b == B_PIPE ? .26f : 0; }        /* free distance from the middle, as in blocked() */
static void around(World *w, Char *c, float tx, float ty, float *wx, float *wy)        /* bends the step along trees and posts */
{
    int ix = (int)floorf(c->x), iy = (int)floorf(c->y), k = (int)floorf(c->z + .4f), h;
    float best = 9, ox = 0, oy = 0, q = 0;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        float r = post(cellat(w, ix + dx, iy + dy, k)), d = hypotf(c->x - ix - dx - .5f, c->y - iy - dy - .5f);
        if (r > 0 && d - r < best) { best = d - r; q = r; ox = ix + dx + .5f; oy = iy + dy + .5f; }
    }
    if (best > .14f) { c->bend = 0; return; }
    float rx = c->x - ox, ry = c->y - oy, d = hypotf(rx, ry) + 1e-4f, v = hypotf(*wx, *wy);
    rx /= d; ry /= d;
    if (*wx * rx + *wy * ry >= -.05f * v) return;                                   /* already past it */
    float s = -ry * (tx - c->x) + rx * (ty - c->y);
    if (!c->bend) {
        c->bend = s >= 0 ? 1 : -1;
        for (int n = 0; n < 2; n++) {                                               /* the side with more room */
            float a = c->bend * 1.2f, px = ox + (rx * cosf(a) - ry * sinf(a)) * (q + .012f), py = oy + (rx * sinf(a) + ry * cosf(a)) * (q + .012f);
            if (!blocked(w, px, py, c->z + .02f, &h)) break;
            c->bend = -c->bend;
        }
    }
    float out = (q + .012f - d) * 12;
    *wx = -ry * c->bend * v + rx * out; *wy = rx * c->bend * v + ry * out;
}
/* one step of the way: 1 there, 0 on the way, -1 impossible */
static int go(World *w, Char *c, int goal, float speed, float *wx, float *wy, bool *jump, float dt)
{
    int x, y, z;
    c->replan -= dt;
    bool swims = waterz(w, c->x, c->y, c->z + .05f) - c->z > .8f;
    float moved = sqrtf((c->x - c->lx) * (c->x - c->lx) + (c->y - c->ly) * (c->y - c->ly) + (c->z - c->lz) * (c->z - c->lz));       /* what counts is getting ahead, not the speed: a monster in the way only pushes back */
    c->lx = c->x; c->ly = c->y; c->lz = c->z;
    split(goal, &x, &y, &z);
    bool near = hypotf(x + .5f - c->x, y + .5f - c->y) < .75f && fabsf(z - c->z) < (swims ? 1.15f : .8f);
    if (c->goal != goal || (c->ipath >= c->npath && !near && nodeof(w, c) != goal)) { if (c->goal == goal && c->noway > 0) { c->noway -= dt; return -1; } if (!plan(w, c, goal)) { c->noway = 1.2f; return -1; } c->noway = 0; }
    if (c->ipath >= c->npath) { float dx = x + .5f - c->x, dy = y + .5f - c->y, d = hypotf(dx, dy); if (d < .2f || (d < .5f && post(w->L.c[goal]) > 0)) return 1; *wx = dx / d * 1.6f; *wy = dy / d * 1.6f; around(w, c, x + .5f, y + .5f, wx, wy); if ((d < .45f || moved < .3f * dt) && (c->stuckt += dt) > .7f) return 1; return 0; }
    split(c->path[c->ipath], &x, &y, &z);
    float dx = x + .5f - c->x, dy = y + .5f - c->y, d = hypotf(dx, dy), dz = z - c->z;
    if (d < (post(w->L.c[c->path[c->ipath]]) > 0 ? .46f : .24f) && fabsf(dz) < (swims ? 1.1f : .75f)) { c->ipath++; c->stuckt = 0; c->tries = 0; return 0; }
    if (d > .02f) { float v = fminf(speed, 1.2f + d * 6); *wx = dx / d * v; *wy = dy / d * v; around(w, c, x + .5f, y + .5f, wx, wy); }
    bool roof = (cellat(w, x, y, z + 1) & C_FLOOR) || blk(cellat(w, x, y, z + 1)) <= 1;                     /* under an edge: go down first, and do not pull up onto it */
    c->dive = roof && z <= (int)floorf(c->z + .3f) && waterz(w, c->x, c->y, c->z + .05f) > 0;
    if (swims) {                         /* swimming: up and down with the way */
        if (roof && dz < -.1f && dz > -.31f) dz = -.31f;
        if (dz > .3f) *jump = true; else if (dz < -.3f) { if (c->pitch > -.4f) { *wx *= .15f; *wy *= .15f; } c->pitch += (-.7f - c->pitch) * (1 - expf(-dt * 6)); if (d < .1f) { *wx = sinf(c->yaw) * .5f; *wy = -cosf(c->yaw) * .5f; } } else if (fabsf(dz) > .05f && dz > 0) *jump = true;
    }
    if (moved < .3f * dt) c->stuckt += dt; else c->stuckt = fmaxf(0, c->stuckt - dt * .5f);
    if (c->stuckt > 1.3f) { if (++c->tries > 4) { c->tries = 0; c->noway = 1.2f; c->npath = c->ipath = 0; return -1; } c->x += srnd() * .03f; c->y += srnd() * .03f; if (!plan(w, c, goal)) { c->noway = 1.2f; return -1; } }
    return 0;
}

int order_reach(World *w, int i, int *cells, int max, int limit)         /* for the tests: all cells somebody could walk to */
{
    int n = 0; spread(w, &w->ch[i], nodeof(w, &w->ch[i]), 0, limit);
    for (int k = 0; k < CELLS && n < max; k++) if (s_cost[k] != 0xFFFF && s_cost[k] > 6) cells[n++] = k;
    return n;
}

/* ---------------------------------------------------------------- orders */
int g_leads[4] = { -1, -1, -1, -1 };                            /* with several players: whom this companion follows; -1 = player one */
static int leader(const World *w, int i) { int l = g_leads[i]; return l >= 0 && l != i && !w->ch[l].dead ? l : w->active; }
static float s_way[4][4096][3]; static int s_nway[4];           /* the way that player one went is part of the world, those of the others are kept here */
static float (*way(World *w, int l, int **n))[3] { if (l == w->active) { *n = &w->ntrail; return w->trail; } *n = &s_nway[l]; return s_way[l]; }
void order_reset(void) { memset(s_nway, 0, sizeof s_nway); }
void order_trail(World *w, int l)                               /* a player who is not the first one leaves a trail as well */
{
    int *n; float (*t)[3] = way(w, l, &n); const Char *c = &w->ch[l];
    if (*n && hypotf(hypotf(t[*n - 1][0] - c->x, t[*n - 1][1] - c->y), t[*n - 1][2] - c->z) <= .1f) return;
    if (*n == 4096) { memmove(t, t + 2048, 2048 * sizeof t[0]); *n = 2048; for (int q = 0; q < 4; q++) if (q != l && leader(w, q) == l) w->ch[q].trail = w->ch[q].trail > 2048 ? w->ch[q].trail - 2048 : 0; }
    t[*n][0] = c->x; t[*n][1] = c->y; t[*n][2] = c->z; ++*n;
}
static int aliveai(const World *w, int by) { int n = 0; for (int i = 0; i < 4; i++) n += i != by && leader(w, i) == by && !w->ch[i].dead && !w->human[i]; return n; }
void order_set(World *w, int i, int what, int cell, int foe)
{
    Char *c = &w->ch[i];
    if (what != O_ATTACK && what != O_PICK) c->back = what == O_GOTO ? O_HOLD : what == O_GATHER ? O_FOLLOW : what; else if (c->order != O_ATTACK && c->order != O_PICK) c->back = c->order == O_GOTO ? O_HOLD : c->order == O_GATHER ? O_FOLLOW : c->order;
    if ((what == O_ATTACK || what == O_PICK) && c->order == O_HOLD) c->post0 = c->post; else if (what == O_ATTACK || what == O_PICK) c->post0 = nodeof(w, c);
    c->order = what; c->post = what == O_HOLD ? nodeof(w, c) : cell; c->foe = foe; c->goal = -1; c->npath = c->ipath = 0; c->noway = 0; c->calm = 0; c->postyaw = what == O_HOLD ? c->yaw : w->ch[leader(w, i)].yaw;
    c->cool = 0; c->stuck = 0; c->tries = 0; c->loot = false;
}
/* what is under the crosshair of the leader: a monster, a container, or the floor to walk to */
int order_aim(World *w, int by, int *cell, int *foe)
{
    const Char *c = &w->ch[by];
    float cp = cosf(c->pitch), dx = sinf(c->yaw) * cp, dy = -cosf(c->yaw) * cp, dz = sinf(c->pitch), x = c->x, y = c->y, z = c->z + EYEH;
    int last = -1;
    *foe = -1; *cell = -1;
    for (float t = 0; t < 18; t += .03f) {
        x += dx * .03f; y += dy * .03f; z += dz * .03f;
        for (int k = 0; k < w->nmon; k++) { const Monster *m = &w->mon[k]; if (m->on && hypotf(m->x - x, m->y - y) < .36f && z > m->z - .1f && z < m->z + .95f) { *foe = k; *cell = idx3(m->cx, m->cy, m->cz); return O_ATTACK; } }
        int X = (int)floorf(x), Y = (int)floorf(y), Z = (int)floorf(z);
        if (!in3(X, Y, Z) || border(w->L.c[idx3(X, Y, Z)])) break;
        uint32_t v = w->L.c[idx3(X, Y, Z)];
        if (t > .5f && (v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 7 && (w->L.c3[idx3(X, Y, Z)] & 255) && !mine_at(w, idx3(X, Y, Z)) && z - Z < .5f && hypotf(x - X - .5f, y - Y - .5f) < .38f) { *cell = idx3(X, Y, Z); return O_PICK; }
        if (solidpt(w, x, y, z)) break;
        last = idx3(X, Y, Z);
    }
    if (last < 0) return -1;
    int X, Y, Z; split(last, &X, &Y, &Z);
    if (blk(w->L.c[last]) >= 16 && blk(w->L.c[last]) <= 19) Z++;
    while (Z > 0 && !held(w, X, Y, Z) && blk(cellat(w, X, Y, Z - 1)) > 1) Z--;
    *cell = idx3(X, Y, Z);
    return O_GOTO;
}
static int nextloot(World *w, Char *c, int from)                   /* the nearest container with something in it */
{
    int best = -1, fx, fy, fz;
    split(from, &fx, &fy, &fz);
    spread(w, c, nodeof(w, c), 0, 60);
    for (int k = 0; k < CELLS; k++) {
        uint32_t v = w->L.c[k];
        if (s_cost[k] == 0xFFFF || !(v & C_AUX) || AUXT(v) < 2 || AUXT(v) > 7 || !(w->L.c3[k] & 255) || mine_at(w, k)) continue;
        if (abs(k % AREA % MW - fx) + abs(k % AREA / MW - fy) > 9) continue;
        bool mine = true;
        for (int q = 0; q < 4; q++) if (&w->ch[q] != c && !w->ch[q].dead && w->ch[q].order == O_PICK && w->ch[q].post == k) mine = false;       /* somebody else is after it */
        if (mine && (best < 0 || s_cost[k] < s_cost[best])) best = k;
    }
    return best;
}
/* to one companion or to all (who = -1); says what happens, because the original has no orders and no signs for them. false = nobody can do it */
static const char *const DONE[ORDERS] = { "%s FOLGT", "%s HÄLT DIE STELLUNG", "%s IST UNTERWEGS", "%s GREIFT AN", "%s KOMMT ZU DIR", "%s HOLT ES" };
static void report(World *w, const char *form, const char *name) { char t[96]; snprintf(t, sizeof t, tr(form), name); say(w, t); w->msgt = 2.2f; }
bool order_give(World *w, int by, int who, int what, int cell, int foe)
{
    const char *name = who < 0 ? "TEAM" : w->ch[who].name;
    int done = 0, used[4], nu = 0;
    if (!aliveai(w, by)) { say(w, "NIEMAND DA, DER FOLGEN KÖNNTE"); return false; }
    if (who >= 0 && (w->ch[who].dead || who == by || leader(w, who) != by || w->human[who])) return false;
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i];
        if (i == by || leader(w, i) != by || c->dead || w->human[i] || (who >= 0 && who != i)) continue;
        if (what == O_FIRE) { c->holdfire = cell; done++; continue; }
        if (what == O_HEAL) { if (c->fitness < 60000 || c->poison) done += items_selfheal(w, c); continue; }
        if (what == O_LOOT) {
            int k = nextloot(w, c, nodeof(w, c));
            if (k >= 0) { order_set(w, i, O_PICK, k, -1); c->loot = true; done++; }
            continue;
        }
        if (what == O_PICK && done) break;                                         /* one is enough to fetch it */
        int at = cell;
        if (what == O_GOTO || what == O_PICK) {
            spread(w, c, nodeof(w, c), cell, 900);
            if (what == O_GOTO && nu) {                                             /* the others stand next to the first one */
                spread(w, c, cell, cell, 40);
                int best = -1;
                for (int k = 0; k < CELLS; k++) { bool taken = false; for (int q = 0; q < nu; q++) taken |= used[q] == k; uint32_t v = w->L.c[k]; if (!taken && s_cost[k] != 0xFFFF && k / AREA == cell / AREA && !((v & C_FLOOR) && FLOORT(v) == 1) && !((v & C_AUX) && AUXT(v) >= 8 && AUXT(v) <= 13) && (best < 0 || s_cost[k] < s_cost[best])) best = k; }
                if (best >= 0) at = best;
                spread(w, c, nodeof(w, c), at, 900);
            }
            if (s_cost[at] == 0xFFFF) continue;
            if (what == O_GOTO) used[nu++] = at;
        }
        order_set(w, i, what, at, foe); done++;
    }
    w->follow = false; for (int i = 0; i < 4; i++) if (i != w->active && w->ch[i].order == O_FOLLOW) w->follow = true;
    if (what == O_FIRE) { report(w, cell ? "%s: FEUER EINGESTELLT" : "%s: FEUER FREI", name); return done > 0; }
    if (what == O_HEAL) { report(w, done ? "%s HEILT SICH" : "%s: SCHON GESUND ODER NICHTS ZUM HEILEN DABEI", name); return done > 0; }
    if (what == O_LOOT) { report(w, done ? "%s SAMMELT EIN" : "%s: NICHTS ZU HOLEN IN DER NÄHE", name); return done > 0; }
    if (!done) { report(w, "%s KOMMT DA NICHT HIN", name); return false; }
    if (what == O_PICK) for (int i = 0; i < 4; i++) if (w->ch[i].order == O_PICK && i != by && leader(w, i) == by) name = w->ch[i].name;
    report(w, DONE[what], name);
    return true;
}
const char *order_name(const World *w, int i)
{
    static const char *const N[ORDERS] = { "", "HÄLT", "UNTERWEGS", "GREIFT AN", "KOMMT", "HOLT" };
    const Char *c = &w->ch[i];
    if (c->dead || i == w->active || w->human[i]) return "";
    return tr(c->order == O_FOLLOW && c->holdfire ? "FEUER AUS" : N[c->order]);
}
void order_changed(World *w, int was, int now)                   /* another character leads now: the old leader does what the new one did */
{
    Char *o = &w->ch[was], *n = &w->ch[now];
    int k = n->order == O_FOLLOW || n->order == O_GATHER ? O_FOLLOW : O_HOLD;
    o->cool = n->cool = 0;
    order_set(w, was, k, 0, -1); order_set(w, now, O_FOLLOW, 0, -1);
    if (now != w->active) s_nway[now] = 0;
    for (int i = 0; i < 4; i++) if (i == was || leader(w, i) == was || leader(w, i) == now) w->ch[i].trail = 0;
}

/* ---------------------------------------------------------------- what they do */
static float mid(const World *w, const Monster *m) { const Sprite *q = &w->L.spr[S_MON + m->kind * 4]; return q->w ? (q->oz + q->ch * .5f) * FIGS : .42f; }       /* middle of its picture */
static bool sees(const World *w, const Char *c, const Monster *m)       /* the quick look first; it steps over edges, pillars and doors, and a companion would fire at them for ever */
{ return ray_free(w, c->x, c->y, c->z + EYEH, m->x, m->y, m->z + mid(w, m)) && shot_free(w, c->x, c->y, c->z + EYEH, m->x, m->y, m->z + mid(w, m)); }
/* turns to the nearest monster in sight, fires, reloads, takes another gun when the rounds are gone and heals */
/* Companions need a moment before they fire at something they have just seen, so that the player gets the first shot. They take aim meanwhile. */
static struct { int foe; float from, last; } s_spot[4];
static bool steady(const World *w, int i, int foe, float d)
{
    const Char *c = &w->ch[i];
    const float now = w->time;
    if (now < s_spot[i].last || now - s_spot[i].last > 2) s_spot[i].from = now + .65f + .12f * ((i * 3 + foe) & 3);      /* first contact */
    else if (foe != s_spot[i].foe) s_spot[i].from = fmaxf(s_spot[i].from, now + .25f);                                  /* the next one */
    if (c->provoked > 0 || d < 1.6f || (c->order == O_ATTACK && c->foe == foe)) s_spot[i].from = fminf(s_spot[i].from, now + .2f);        /* it bites, or somebody gave the order */
    s_spot[i].foe = foe; s_spot[i].last = now;
    return now >= s_spot[i].from;
}
static void fight(World *w, int i, float dt)
{
    Char *c = &w->ch[i];
    Input in;
    memset(&in, 0, sizeof in);
    c->aimt -= dt; c->provoked -= dt;
    if ((c->healt -= dt) <= 0) { c->healt = 1; if (c->fitness < 23000 || c->poison) items_selfheal(w, c); }
    Monster *best = NULL;
    float bd = c->order == O_ATTACK ? 11 : 8.5f;
    bool may = w->monmode != MON_PEACE && (!c->holdfire || c->provoked > 0);
    for (int k = 0; k < w->nmon && may; k++) {
        Monster *m = &w->mon[k];
        float d = hypotf(hypotf(m->x - c->x, m->y - c->y), (m->z - c->z) * 2);
        if (m->on && k == c->foe && c->order == O_ATTACK) d *= .45f;               /* the one that was pointed at comes first */
        if (m->on && d < bd && sees(w, c, m)) { bd = d; best = m; }
    }
    bool armed = item_isgun(c->hand.id);
    const bool calm = best && !steady(w, i, (int)(best - w->mon), bd);
    if (best && armed) {
        const uint8_t *t = item(c->hand.id);
        float dx = best->x - c->x, dy = best->y - c->y, d = hypotf(dx, dy) + 1e-3f, turn = remainderf(atan2f(dx, -dy) - c->yaw, 6.2831853f), tilt = atan2f(best->z + mid(w, best) - c->z - EYEH, d) - c->pitch;
        c->aimt = .8f; c->aimyaw = c->yaw; c->turnwait = 1.5f;
        c->yaw += clampf(turn, -5 * dt, 5 * dt); c->pitch += clampf(tilt, -4 * dt, 4 * dt);
        bool clear = fabsf(turn) < .07f + .12f / d && fabsf(tilt) < .05f + .06f / d, burns = t[254] == 16 || t[254] == 20;      /* launchers: keep a distance */
        for (int k = 0; k < 4 && clear; k++) {                  /* no friend in the line of fire */
            const Char *f = &w->ch[k];
            float fx = f->x - c->x, fy = f->y - c->y, l = (fx * dx + fy * dy) / d;
            if (k != i && !f->dead && l > 0 && l < d && fabsf(fx * dy - fy * dx) / d < .34f && fabsf(f->z - c->z) < .9f) clear = false;
        }
        for (int k = 0; k < 4 && clear && burns; k++) { const Char *f = &w->ch[k]; if (!f->dead && hypotf(hypotf(f->x - best->x, f->y - best->y), f->z - best->z) < 3.2f) clear = false; }      /* a grenade would hurt friends around the target as well */
        if (clear) { const float cp = cosf(c->pitch) * d; clear = shot_free(w, c->x, c->y, c->z + EYEH, c->x + sinf(c->yaw) * cp, c->y - cosf(c->yaw) * cp, c->z + EYEH + sinf(c->pitch) * d); }      /* still turning: not into the edge beside it */
        if (t[254] == 15 && d > 2.2f) clear = false;
        in.fire = clear && !calm && (c->series > 0 || (int)(w->time * 3 + i) % 2 == 0);
        if (!c->hand.ammo && !c->reload && !item_reserve(c)) items_rearm(c);
    } else if (best || (armed && !c->hand.ammo && !item_reserve(c))) items_rearm(c);
    else if (armed && c->hand.ammo * 3 < item(c->hand.id)[284] && !c->reload && item_reserve(c)) items_reload(w, c);              /* quiet: fill the magazine */
    items_step(w, i, &in, true, dt);
}
static void nearesttrail(World *w, Char *c)
{
    int *n; float (*way_)[3] = way(w, leader(w, (int)(c - w->ch)), &n), best = 1e9f;
    for (int k = 0; k < *n; k++) { float *t = way_[k], d = hypotf(hypotf(t[0] - c->x, t[1] - c->y), (t[2] - c->z) * 3); if (d <= best) { best = d; c->trail = k; } }
}
/* behind the leader on the very way it went; false = too far from it, look for a way */
static bool ontrail(World *w, int i, float *wx, float *wy, float dt)
{
    const int lead = leader(w, i);
    Char *c = &w->ch[i], *l = &w->ch[lead];
    int rank = 1, *np; float (*tr)[3] = way(w, lead, &np); const int nt = *np;
    for (int k = 0; k < i; k++) if (k != lead && !w->human[k] && leader(w, k) == lead && w->ch[k].order == O_FOLLOW && !w->ch[k].dead) rank++;
    int goal = nt - 1 - rank * 9;
    if (c->trail > nt) c->trail = 0;
    if (goal <= 0 || c->trail >= goal) return hypotf(c->x - l->x, c->y - l->y) < 5 && fabsf(c->z - l->z) < 1.5f;
    for (int q = 0; q < 4 && c->trail < goal; q++) { float *t = tr[c->trail]; if (hypotf(t[0] - c->x, t[1] - c->y) < .16f) c->trail++; else break; }
    if (c->trail >= goal) return true;
    float *t = tr[c->trail], dx = t[0] - c->x, dy = t[1] - c->y, d = hypotf(dx, dy) + 1e-5f, v = clampf((goal - c->trail) * .5f, 1.2f, 4.2f);
    if (d > 1.3f || fabsf(t[2] - c->z) > 1.4f) return false;
    for (int k = 0; k < 4; k++) {                                   /* the one in front goes first: they walk the same way at the same pace and would end up on one spot */
        const Char *o = &w->ch[k];
        if (k == i || k == lead || o->dead || w->human[k] || o->order != O_FOLLOW || leader(w, k) != lead) continue;
        if (hypotf(o->x - c->x, o->y - c->y) < .38f && fabsf(o->z - c->z) < .8f && (o->trail > c->trail || (o->trail == c->trail && k < i))) { c->stuck = 0; return true; }
    }
    int own = nodeof(w, c);
    for (int k = c->trail; k < c->trail + 14 && k < nt; k++) { float *q = tr[k]; int i = idx3((int)q[0], (int)q[1], (int)(q[2] + .3f)); if (i != own && (mine_at(w, i) || sentry_in(w, (int)q[0], (int)q[1], (int)(q[2] + .3f)))) return false; }       /* the leader laid something down behind it */
    *wx = dx / d * v; *wy = dy / d * v;
    if (hypotf(c->vx, c->vy) < .25f || fabsf(t[2] - c->z) > 1.2f) {
        c->stuck += dt;
        if (c->stuck > 1.2f) { c->stuck = 0; return false; }
    } else c->stuck = 0;
    return true;
}
/* cut off by a lift or something the search does not know: after a while it is simply there again */
static bool airy(const World *w, int i)                         /* can one breathe there, standing or swimming? */
{
    const uint32_t c = w->L.c[i], u = i + AREA < CELLS ? w->L.c[i + AREA] : C_FLOOR;
    return !(c & C_WATER) || WATERT(c) < 3 || !(u & (C_WATER | C_FLOOR | C_BLOCK) || border(u));
}
static bool taken(const World *w, const Char *c, float x, float y, float z)              /* somebody else of the team stands there */
{
    for (int k = 0; k < 4; k++) { const Char *o = &w->ch[k]; if (o != c && !o->dead && hypotf(o->x - x, o->y - y) < .42f && fabsf(o->z - z) < .8f) return true; }
    return false;
}
static void fetchup(World *w, Char *c, float dt)
{
    int h, *np; const int l = leader(w, (int)(c - w->ch)); float (*tr)[3] = way(w, l, &np); const int nt = *np;
    if ((c->lost += dt) < 2.5f) return;
    /* The first point of the leader's way from which one gets on to him, with air for those who breathe, and where nobody else stands: several are often cut off at the same time, by a block for instance. */
    const bool breathes = item_breath(c) < 1 << 19 && c->aqua != 97; int to = -1;
    spread(w, c, nodeof(w, &w->ch[l]), 0, 900);
    for (int pass = 0; pass < 2 && to < 0 && nt > 0; pass++) for (int k = c->trail < nt ? c->trail : nt - 1; k < nt && to < 0; k++) {
        const float *t = tr[k]; const int i = idx3((int)t[0], (int)t[1], (int)(t[2] + .3f));
        if ((!pass && s_cost[i] == 0xFFFF) || (breathes && !airy(w, i)) || mine_at(w, i) || taken(w, c, t[0], t[1], t[2]) || blocked(w, t[0], t[1], t[2] + .02f, &h)) continue;
        to = k;
    }
    float beside[3]; const Char *L = &w->ch[l]; const float *t = NULL;
    if (to >= 0) { t = tr[to]; c->trail = to; }
    else for (int k = 0; k < 16 && !t; k++) {                    /* a leader who has only just come here has no way behind him yet: beside him */
        const float x = L->x + cosf(k * .785f) * (k < 8 ? .5f : .8f), y = L->y + sinf(k * .785f) * (k < 8 ? .5f : .8f), g = world_floor(w, x, y, L->z + .34f);
        if (fabsf(g - L->z) > .3f || (breathes && !airy(w, idx3((int)x, (int)y, (int)(L->z + .3f)))) || taken(w, c, x, y, L->z) || blocked(w, x, y, L->z + .02f, &h) || mine_at(w, idx3((int)x, (int)y, (int)(L->z + .3f))) || !ray_free(w, L->x, L->y, L->z + .5f, x, y, L->z + .5f)) continue;
        beside[0] = x; beside[1] = y; beside[2] = g; t = beside; c->trail = nt > 0 ? nt - 1 : 0;
    }
    if (!t) { c->lost = 2.2f; return; }                          /* no room yet: soon again */
    c->x = t[0]; c->y = t[1]; c->z = t[2] + .02f; c->vz = 0; c->lost = 0; c->lastcell = -1; c->goal = -1;
}
static int hunt(World *w, Char *c)                               /* the monster to go for */
{
    if (c->foe >= 0 && c->foe < w->nmon && w->mon[c->foe].on) return c->foe;
    int best = -1; float bd = 11;
    spread(w, c, nodeof(w, c), 0, 60);
    for (int k = 0; k < w->nmon; k++) {
        const Monster *m = &w->mon[k];
        if (!m->on) continue;
        float d = hypotf(hypotf(m->x - c->x, m->y - c->y), (m->z - c->z) * 2);
        if (d < bd && (sees(w, c, m) || s_cost[idx3(m->cx, m->cy, m->cz)] < 40)) { bd = d; best = k; }
    }
    return c->foe = best;
}
void order_mark(World *w, int cell, float dt)                  /* a ring of sparks on the place that is meant */
{
    int x, y, z; split(cell, &x, &y, &z);
    for (int k = 0; k < 2; k++) if (w->fx && frnd() < dt * 34) { float a = frnd() * 6.28f; Part *p = padd(w, 0, x + .5f + cosf(a) * .34f, y + .5f + sinf(a) * .34f, z + .03f, 0, 0, .25f + frnd() * .25f, .5f + frnd() * .3f, .014f, 8); p->grow = 0; }
}
static int air(World *w, const Char *c)                         /* the nearest place with air, -1 = none to be reached */
{
    int best = -1; spread(w, c, nodeof(w, c), 0, 900);
    for (int k = 0; k < CELLS; k++) if (s_cost[k] != 0xFFFF && (best < 0 || s_cost[k] < s_cost[best]) && !border(w->L.c[k]) && airy(w, k)) best = k;
    return best;
}
void companion(World *w, int i, float dt)
{
    Char *c = &w->ch[i], *l = &w->ch[leader(w, i)];
    if (c->dead) return;
    fight(w, i, dt);
    if (c->dead) return;
    float wx = 0, wy = 0;
    bool jump = false, moves = false;
    c->dive = false;
    int r = 0;
    /* Running out of air: under a ceiling it does not help to go straight up. So back to where there is some, whatever the order was, and then on with it. With two fifths used up there is enough for the same way back. */
    const bool gasp = c->underwater && c->aqua != 97 && c->air > item_breath(c) * .4f; int where = -1;
    if (gasp) {
        where = c->goal >= 0 && c->replan > 0 && airy(w, c->goal) ? c->goal : air(w, c);
        if (where >= 0) { r = go(w, c, where, 4, &wx, &wy, &jump, dt); if (r) jump = true; }
    }
    if (where < 0) switch (c->order) {
    case O_FOLLOW:
        if (ontrail(w, i, &wx, &wy, dt)) {
            c->goal = -1;
            if ((wx != 0 || wy != 0) && hypotf(c->vx, c->vy) < .25f) fetchup(w, c, dt);      /* walks on the way but gets nowhere (the way goes up a lift): in the end fetched like one who has lost it */
            else c->lost = 0;                                    /* before, giving up and trying again set the clock back each time, for ever */
        } else {
            r = go(w, c, c->goal >= 0 && c->replan > 0 ? c->goal : nodeof(w, l), 4, &wx, &wy, &jump, dt);
            if (r < 0) fetchup(w, c, dt); else c->lost = 0;
            if (r == 1 || (hypotf(c->x - l->x, c->y - l->y) < 2.4f && fabsf(c->z - l->z) < .6f && ray_free(w, c->x, c->y, c->z + .5f, l->x, l->y, l->z + .5f))) { nearesttrail(w, c); c->goal = -1; }
            if (c->replan <= 0) c->goal = -1;
        }
        break;
    case O_GATHER:
        if (hypotf(c->x - l->x, c->y - l->y) < 1.3f && fabsf(c->z - l->z) < .6f) { order_set(w, i, O_FOLLOW, 0, -1); nearesttrail(w, c); break; }
        r = go(w, c, c->goal >= 0 && c->replan > 0 ? c->goal : nodeof(w, l), 4, &wx, &wy, &jump, dt);
        if (c->replan <= 0 || r == 1) c->goal = -1;
        if (r < 0) fetchup(w, c, dt);
        break;
    case O_GOTO:
        order_mark(w, c->post, dt);
        r = go(w, c, c->post, 3.6f, &wx, &wy, &jump, dt);
        if (r) { report(w, r > 0 ? "%s IST IN STELLUNG" : "%s KOMMT NICHT WEITER", c->name); float yaw = c->postyaw; int post = c->post; order_set(w, i, O_HOLD, 0, -1); if (r > 0) c->post = post; c->postyaw = yaw; }
        break;
    case O_HOLD: {
        int x, y, z; split(c->post, &x, &y, &z);
        if (hypotf(x + .5f - c->x, y + .5f - c->y) > .75f || abs(nodeof(w, c) / AREA - z) > 1) go(w, c, c->post, 2.6f, &wx, &wy, &jump, dt); else c->goal = -1;
        break; }
    case O_PICK:
        if (!(w->L.c3[c->post] & 255)) { int b = c->back, p = c->post0; order_set(w, i, b, 0, -1); if (b == O_HOLD) c->post = p; break; }
        r = go(w, c, c->post, 3.6f, &wx, &wy, &jump, dt);
        { int x, y, z; split(c->post, &x, &y, &z);
          if (r == 1 || (hypotf(x + .5f - c->x, y + .5f - c->y) < .6f && fabsf(z - c->z) < .6f)) {
            bool ok = items_take(w, c, c->post);
            report(w, ok ? "%s HAT ES" : "%s KANN NICHTS MEHR TRAGEN", c->name); r = -2;
            if (ok && c->loot) { int b = c->back, p = c->post0, k = nextloot(w, c, p); if (k >= 0) { order_set(w, i, O_PICK, k, -1); c->back = b; c->post0 = p; c->loot = true; break; } }
          }
          if (r < 0) { int b = c->back, p = c->post0; order_set(w, i, b, 0, -1); if (b == O_HOLD) c->post = p; } }
        break;
    case O_ATTACK: {
        int k = hunt(w, c);
        if (k < 0 || !item_isgun(c->hand.id)) {
            if ((c->calm += dt) > 2) { int b = c->back, p = c->post0; report(w, "%s: KEIN GEGNER MEHR ZU SEHEN", c->name); order_set(w, i, b, 0, -1); if (b == O_HOLD) c->post = p; }
            break;
        }
        c->calm = 0;
        const Monster *m = &w->mon[k];
        float dx = m->x - c->x, dy = m->y - c->y, d = hypotf(dx, dy) + 1e-3f, want = item(c->hand.id)[254] == 15 ? 1.7f : 5;
        if (sees(w, c, m) && d < want) {
            int h;
            if (d < 1.5f && !blocked(w, c->x - dx / d * .3f, c->y - dy / d * .3f, c->z, &h) && world_floor(w, c->x - dx / d * .5f, c->y - dy / d * .5f, c->z + .3f) > c->z - .4f) { wx = -dx / d * 2; wy = -dy / d * 2; }
            c->goal = -1;
        } else {
            r = go(w, c, c->goal >= 0 && c->replan > 0 ? c->goal : idx3(m->cx, m->cy, m->cz), 3.8f, &wx, &wy, &jump, dt);
            if (c->replan <= 0 || r == 1) c->goal = -1;
            if (r < 0) { if ((c->calm += dt) > 0) c->lost += dt; if (c->lost > 1.5f) { c->lost = 0; c->foe = -1; c->calm = 1.2f; } } else c->lost = 0;
        }
        break; }
    }
    { float v = hypotf(wx, wy);                                 /* never onto an armed mine */
      int own = idx3((int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z + .3f));
      for (float a = .06f; a < .3f && v > 0; a += .08f) { int x = (int)floorf(c->x + wx / v * a), y = (int)floorf(c->y + wy / v * a), z = (int)floorf(c->z + .3f); if (in3(x, y, z) && idx3(x, y, z) != own && mine_at(w, idx3(x, y, z))) { wx = wy = v = 0; } } }
    if (hypotf(wx, wy) < .3f || hypotf(c->vx, c->vy) < .2f) {    /* standing, or stuck, too close to somebody: one step aside, to where there is room (straight away from him may be a wall) */
        float px = 0, py = 0; bool close = false;
        for (int k = 0; k < 4; k++) if (k != i && !w->ch[k].dead) {
            const Char *o = &w->ch[k]; float dx = c->x - o->x, dy = c->y - o->y, d = hypotf(dx, dy); if (d > .34f || fabsf(c->z - o->z) > .8f || (!w->human[k] && k > i)) continue;
            if (d < .02f) { dx = cosf(i * 2.1f); dy = sinf(i * 2.1f); d = 1; }
            px += dx / d; py += dy / d; close = true;
        }
        const float pv = fmaxf(hypotf(px, py), 1e-3f), sv = fmaxf(hypotf(c->vx, c->vy), .5f); float best = -1, bx = 0, by = 0; int h;
        const int own = idx3((int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z + .3f));
        for (int a = 0; a < 16 && close; a++) {
            const float ux = sinf(a * .39269908f), uy = -cosf(a * .39269908f), x = c->x + ux * .35f, y = c->y + uy * .35f;
            const int cx = (int)floorf(x), cy = (int)floorf(y), cz = (int)floorf(c->z + .3f);
            if (!in3(cx, cy, cz) || blocked(w, x, y, c->z + .02f, &h) || world_floor(w, x, y, c->z + .3f) < c->z - .4f || (idx3(cx, cy, cz) != own && mine_at(w, idx3(cx, cy, cz)))) continue;
            float room = 9;
            for (int k = 0; k < 4; k++) if (k != i && !w->ch[k].dead && fabsf(c->z - w->ch[k].z) < .8f) room = fminf(room, hypotf(x - w->ch[k].x, y - w->ch[k].y));
            const float score = room + .25f * (ux * px + uy * py) / pv + .3f * (ux * c->vx + uy * c->vy) / sv;      /* keeps the way it has begun, else it trembles between two gaps */
            if (score > best) { best = score; bx = ux; by = uy; }
        }
        if (best >= 0) { wx += bx; wy += by; }
    }
    moves = wx != 0 || wy != 0;
    if (moves) { if (c->aimt <= 0) { c->yaw += remainderf(atan2f(wx, -wy) - c->yaw, 6.2831853f) * (1 - expf(-dt * 8)); if (!c->underwater) c->pitch *= expf(-dt * 3); } c->turnwait = 1.2f; c->aimyaw = c->yaw; }
    else if (c->aimt <= 0) {                                     /* idle: look around calmly, on guard mostly where it was told to look */
        if ((c->turnwait -= dt) < 0) { c->turnwait = 2.5f + frnd() * 3; c->aimyaw = c->order == O_HOLD ? c->postyaw + srnd() * .9f : atan2f(c->x - l->x, l->y - c->y) + srnd() * 1.3f; }
        c->yaw += remainderf(c->aimyaw - c->yaw, 6.2831853f) * (1 - expf(-dt * 1.6f)); c->pitch *= expf(-dt * 2);
    }
    walk(w, c, wx, wy, jump || (c->underwater && c->air > item_breath(c) * .55f), dt);          /* comes up for air in time */
}
