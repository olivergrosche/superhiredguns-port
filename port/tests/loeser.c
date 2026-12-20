/* Looks for a way through a map: from the start to the exit, with buttons, floor switches, keys, lifts, teleporters and blocks.
 * Works on the real game code; between two actions the robot is simply put where it could walk. loeser <data> [map] [v] */
#include "../src/world.h"
#include <zlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int psi_dummy;
typedef struct {
    uint32_t c[CELLS], c2[CELLS], c3[CELLS]; uint8_t anim[CELLS][2];
    Char ch[4]; Door door[32]; Lift lift[32]; int cell[32]; int rings, nexit; bool liftsound;
} Save;
enum { PRESS, STEP, GO, RIDE, BOARD, KEYDOOR, PICK, PUSH, PULL, SOCKET, WAITL, LEAVE, CALL, TEAMLIFT, SWAP, FIELD, BRIDGE };
static const char *const NAME[] = { "Knopf", "Schritt", "gehe auf", "fahre", "steige zu", "Schluesseltuer", "hole", "schiebe", "ziehe", "setze Ring", "warte", "stelle Mitstreiter auf", "rufe zurueck", "Mitstreiter drueckt, ich auf Aufzug", "weiter mit Figur", "Kraftfeld aufloesen", "Bruecke legen" };
typedef struct { int kind, a, b, d; } Act;
typedef struct { uint8_t *z; unsigned n; int parent, depth, novel, pen, cov, got, fell, hole; uint8_t *bits; unsigned sig; Act act; uint64_t h; bool done; } Node;
enum { MAXNODE = 400000, MAXT = 4000 };
static World w;
static Save s0, s1, s2;
static Node nd[MAXNODE]; static int nn;
static uint8_t seen[CELLS];
static int s_verbose, s_blocks, s_team, s_duo;
static int X(int i) { return i % AREA % MW; } static int Y(int i) { return i % AREA / MW; } static int Z(int i) { return i / AREA; }

/* ---- states ---- */
static void pack(Node *q)
{
    static uint8_t tmp[sizeof(Save) + 4096];
    memset(&s1, 0, sizeof s1);
    memcpy(s1.c, w.L.c, sizeof s1.c); memcpy(s1.c2, w.L.c2, sizeof s1.c2); memcpy(s1.c3, w.L.c3, sizeof s1.c3); memcpy(s1.anim, w.anim, sizeof s1.anim);
    memcpy(s1.ch, w.ch, sizeof s1.ch); memcpy(s1.door, w.door, sizeof s1.door); memcpy(s1.lift, w.lift, sizeof s1.lift);
    for (int i = 0; i < 32; i++) s1.cell[i] = w.L.blocks[i].cell;
    s1.rings = w.rings; s1.nexit = w.nexit; s1.liftsound = w.liftsound;
    uint32_t *a = (uint32_t *)&s1, *b = (uint32_t *)&s0; for (size_t i = 0; i < sizeof(Save) / 4; i++) a[i] ^= b[i];
    uLongf n = sizeof tmp; compress2(tmp, &n, (const Bytef *)&s1, sizeof s1, 1);
    q->z = malloc(n); memcpy(q->z, tmp, n); q->n = n;
}
static const Node *s_cur; static bool s_dirty;
static void unpack(const Node *q)
{
    if (s_cur == q && !s_dirty) return;
    if (s_cur != q) {
        uLongf n = sizeof s2; uncompress((Bytef *)&s2, &n, q->z, q->n);
        uint32_t *a = (uint32_t *)&s2, *b = (uint32_t *)&s0; for (size_t i = 0; i < sizeof(Save) / 4; i++) a[i] ^= b[i];
    }
    s_cur = q; s_dirty = false;
    memcpy(w.L.c, s2.c, sizeof s2.c); memcpy(w.L.c2, s2.c2, sizeof s2.c2); memcpy(w.L.c3, s2.c3, sizeof s2.c3); memcpy(w.anim, s2.anim, sizeof s2.anim);
    memcpy(w.ch, s2.ch, sizeof s2.ch); memcpy(w.door, s2.door, sizeof s2.door); memcpy(w.lift, s2.lift, sizeof s2.lift);
    for (int i = 0; i < 32; i++) w.L.blocks[i].cell = s2.cell[i];
    w.rings = s2.rings; w.nexit = s2.nexit; w.liftsound = s2.liftsound;
    memset(w.slide, 0, sizeof w.slide);
}
/* ---- the robot ---- */
static Input in[4]; static const bool hum[4] = { true, false, false, false };
static void sim(int n) { for (int i = 0; i < n; i++) { Char *c = &w.ch[0]; c->fitness = 65535; c->air = 0; c->poison = 0; c->noammo = 0; w.eggt = 0; w.nmon = 0; world_step(&w, in, hum, 1 / 60.f); in[0].use = in[0].reload = false; } }
static int nodecell(void)
{
    const Char *c = &w.ch[0];
    int x = (int)floorf(c->x), y = (int)floorf(c->y), z = (int)floorf(c->z + .3f), b = blk(cellat(&w, x, y, z));
    if (b >= 16 && b <= 19) z++;
    return in3(x, y, z) ? idx3(x, y, z) : 0;
}
static void put(int i)
{
    Char *c = &w.ch[0];
    c->x = X(i) + .5f; c->y = Y(i) + .5f;
    uint32_t v = w.L.c[i]; int b = blk(v), u = Z(i) ? blk(w.L.c[i - AREA]) : B_NONE;
    if (b == B_SCENERY || b == B_PIPE) c->x += .33f, c->y += .33f;
    c->z = Z(i);
    if (u >= 16 && u <= 19) c->z = Z(i) - .24f;
    else if ((v & C_AUX) && AUXT(v) >= 8 && AUXT(v) <= 11) c->z = Z(i) + .24f;
    else if ((v & C_FLOOR) && FLOORT(v) == 2) c->z = Z(i) + w.anim[i][1] / 255.f;
    c->vx = c->vy = c->vz = 0; c->ground = true; c->fallz = c->z; c->pullt = 0;
}
static int liftat(int i, float tol) { for (int q = 0; q < 32; q++) { const Lift *l = &w.lift[q]; if (l->on && l->x == X(i) && l->y == Y(i) && fabsf(l->z - Z(i)) < tol) return q; } return -1; }
static int platform(void) { const Char *c = &w.ch[0]; for (int q = 0; q < 32; q++) { const Lift *l = &w.lift[q]; if (l->on && l->x == (int)floorf(c->x) && l->y == (int)floorf(c->y) && fabsf(l->z - c->z) < .12f) return q; } return -1; }       /* the lift the robot stands on */
static int shaft(int i) { for (int q = 0; q < 32; q++) { const Lift *l = &w.lift[q]; if (l->on && l->x == X(i) && l->y == Y(i) && Z(i) >= l->lo && Z(i) <= l->hi) return q; } return -1; }
static bool isring(int id) { return id == 29 || (id >= 67 && id <= 69); }
static bool s_opens[256];                                       /* whatever a door of this map asks for */
static bool iskey(int id) { return id && (s_opens[id & 255] || (id >= 70 && id <= 76) || isring(id) || id == 91 || id == 92); }
static bool stair(uint32_t v) { return (v & C_AUX) && AUXT(v) >= 8 && AUXT(v) <= 11; }
static bool s_plan;                                              /* people change places when they meet */
/* -1 closed, 0 plain, 1 something happens here */
static int kindof(int x, int y, int z)
{
    if (!in3(x, y, z)) return -1;
    int i = idx3(x, y, z); uint32_t v = w.L.c[i]; int b = blk(v);
    if (border(v) || b <= 1 || b == B_REPEL || (b >= 16 && b <= 19)) return -1;
    if (b == B_PIPE || b == B_SCENERY) return -1;
    for (int k = 1; k < 4 && !s_plan; k++) if (!w.ch[k].exited && idx3((int)w.ch[k].x, (int)w.ch[k].y, (int)(w.ch[k].z + .3f)) == i) return -1;
    if (b == 20 || b == 21) { const Door *d = door_at(&w, i); if (w.anim[i][0] < 215 && (!d || d->remote || d->locked)) return -1; }
    if (b == B_TELEPORT || b == B_EXIT) return 1;
    if ((v & C_FLOOR) && FLOORT(v) == 1) return 1;
    if (liftat(i, .25f) >= 0) return 1;
    if (mine_at(&w, i)) return -1;
    return 0;
}
static int s_swim;                                               /* 1 = may swim, which the original cannot: there everybody walks on the ground */
static bool held(int x, int y, int z)
{
    uint32_t c = cellat(&w, x, y, z);
    if ((c & C_FLOOR) && (FLOORT(c) != 2 || shaft(idx3(x, y, z)) < 0)) return true;
    if (liftat(idx3(x, y, z), .25f) >= 0) return true;
    if (s_swim && (c & C_WATER) && WATERT(c) >= 2) return true;
    if (stair(c)) return true;
    if (z < 1) return true;
    uint32_t u = cellat(&w, x, y, z - 1); int b = blk(u);
    return (carries(b) && shaft(idx3(x, y, z - 1)) < 0) || (b >= 16 && b <= 19) || border(u);
}
typedef struct { int cell, from, drops, d; } Target;             /* cells where something happens */
static int s_dist[CELLS], s_from[CELLS], s_list[CELLS], s_n;
static Target s_tg[MAXT]; static int s_nt;
static int neighbour(int i, int d, int *drop)                     /* where a step leads to, -1 = nowhere */
{
    int x = X(i), y = Y(i), z = Z(i), A = x + DX[d], B = y + DY[d];
    uint32_t a = w.L.c[i];
    *drop = 0;
    if (!in3(A, B, z)) return -1;
    if (stair(a) && (int)AUXT(a) - 8 == d && blk(cellat(&w, A, B, z)) == 16 + d) return z + 1 < MH && kindof(A, B, z + 1) >= 0 ? idx3(A, B, z + 1) : -1;
    if (z > 0 && blk(cellat(&w, x, y, z - 1)) == 16 + ((d + 2) & 3)) { uint32_t l = cellat(&w, A, B, z - 1); if ((l & C_AUX) && AUXT(l) == 8u + ((d + 2) & 3) && kindof(A, B, z - 1) >= 0) return idx3(A, B, z - 1); }      /* unless a block lies on the stairs: then over it */
    if (kindof(A, B, z) < 0) {
        if (s_swim && (a & C_WATER) && WATERT(a) == 3 && z + 1 < MH && kindof(x, y, z + 1) >= 0 && !(cellat(&w, x, y, z + 1) & C_FLOOR) && kindof(A, B, z + 1) >= 0 && held(A, B, z + 1)) return idx3(A, B, z + 1);
        return -1;
    }
    if (blk(cellat(&w, A, B, z)) == B_EXIT) return idx3(A, B, z);
    int air = 0; bool wet = false;
    for (int k = z; k >= 0; k--) {
        if (kindof(A, B, k) < 0) return -1;
        uint32_t v = cellat(&w, A, B, k);
        if (blk(v) == B_TELEPORT) { *drop = z - k; return idx3(A, B, k); }
        if (v & C_WATER) { if (WATERT(v) >= 1) wet = true; } else if (k < z) air++;
        if (held(A, B, k)) { if (air > 3 && !wet) return -1; *drop = z - k; return idx3(A, B, k); }
    }
    return -1;
}
static bool oddpos(int i) { return kindof(X(i), Y(i), Z(i)) == 1 || platform() >= 0; }
static int s_step[CELLS];                                       /* cells walked to get there */
static bool doorshut(int i, int steps)                          /* opened by a switch for a moment: closed again before one arrives? */
{
    int b = blk(w.L.c[i]); if (b != 20 && b != 21) return false;
    const Door *d = door_at(&w, i);
    if (!d || !d->remote || d->delay <= 0) return false;
    float left = d->st == 2 ? 0 : d->st == 1 ? d->delay + .6f : d->delay - d->wait + .2f;
    return steps / 3.6f > left;
}
static void flood(int start)
{
    static int qa[CELLS], qb[CELLS]; int *q = qa, *next = qb, h = 0, t = 0, nt = 0, drops = 0;
    for (int i = 0; i < CELLS; i++) s_dist[i] = 1 << 20;
    s_n = s_nt = 0; s_dist[start] = 0; s_step[start] = 0; s_from[start] = -1; q[t++] = start;
    bool odd = oddpos(start), between = odd && platform() >= 0 && fabsf(w.lift[platform()].z - Z(start)) > .3f;
    if (between) { s_list[s_n++] = start; return; }
    static uint8_t done[CELLS]; memset(done, 0, sizeof done);
    for (;;) {
        if (h == t) { if (!nt) return; int *o = q; q = next; next = o; h = 0; t = nt; nt = 0; drops++; continue; }
        int i = q[h++];
        if (done[i]) continue;
        done[i] = 1; s_list[s_n++] = i;
        for (int d = 0; d < 6; d++) {
            int drop = 0, n;
            if (d < 4) n = neighbour(i, d, &drop);
            else {
                uint32_t a = w.L.c[i];
                if (!s_swim || !(a & C_WATER) || WATERT(a) < (d == 4 ? 3 : 2)) continue;
                int z = Z(i) + (d == 4 ? 1 : -1); if (z < 0 || z >= MH || (!(cellat(&w, X(i), Y(i), z) & C_WATER) && (d == 4 || !held(X(i), Y(i), z))) || kindof(X(i), Y(i), z) < 0) continue;
                if (d == 4 ? (cellat(&w, X(i), Y(i), z) & C_FLOOR) != 0 : (a & C_FLOOR) != 0) continue;
                n = idx3(X(i), Y(i), z);
            }
            if (n < 0 || done[n] || doorshut(n, s_step[i] + 1)) continue;
            if (odd || kindof(X(n), Y(n), Z(n)) == 1) {
                bool dup = false; for (int k = 0; k < s_nt; k++) if (s_tg[k].cell == n) dup = true;
                if (!dup && s_nt < MAXT) { s_tg[s_nt++] = (Target){ n, i, drops + (drop > 0), d }; s_step[n] = s_step[i] + 1; }
                continue;
            }
            if (s_dist[n] <= drops + (drop > 0)) continue;
            s_dist[n] = drops + (drop > 0); s_from[n] = i; s_step[n] = s_step[i] + 1;
            if (drop) { if (nt < CELLS) next[nt++] = n; } else if (t < CELLS) q[t++] = n;
        }
        if (odd) return;
    }
}
static bool busy(void)
{
    for (int i = 0; i < 32; i++) { if (w.lift[i].on && w.lift[i].dir) return true; const Door *d = &w.door[i]; if (d->on && (d->st || (d->open > 0 && d->delay > 0))) return true; }
    return false;
}
static uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdull; }
static bool s_part[4];
static int partlow(int k)                                        /* the area a team mate stands in, as its lowest cell */
{
    Char a = w.ch[0], b = w.ch[k];
    w.ch[0].x = b.x; w.ch[0].y = b.y; w.ch[0].z = b.z;
    int pos = nodecell(), low = pos; flood(pos);
    if (oddpos(pos)) low = pos + 1000000; else for (int q = 0; q < s_n; q++) if (s_dist[s_list[q]] == 0 && s_list[q] < low) low = s_list[q];
    w.ch[0].x = a.x; w.ch[0].y = a.y; w.ch[0].z = a.z;
    return low;
}
static uint64_t hashof(int pos)
{
    uint64_t h = 1;
    for (int k = 1; k < 4; k++) if (s_part[k]) { const Char *c = &w.ch[k]; h = mix(h, partlow(k) + 31337); for (int b = 0; b < BAG; b++) if (iskey(c->bag[b].id)) h += c->bag[b].id * 104729ull + c->bag[b].ammo * 15485863ull * c->bag[b].id; }
    for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i] & ~(M_AUX | M_PANEL | 0x1Fu << 23 | 0x10u); if (v != (s0.c[i] & ~(M_AUX | M_PANEL | 0x1Fu << 23 | 0x10u))) h = mix(h, (uint64_t)v << 16 | (unsigned)i); if ((w.L.c[i] ^ s0.c[i]) & M_PANEL) h = mix(h, i + 77777); }
    for (int i = 0; i < 32; i++) { const Door *d = &w.door[i]; const Lift *l = &w.lift[i]; if (d->on) h = mix(h, (d->open > .8f) | (d->st == 1) | d->locked << 1 | i << 4); if (l->on) h = mix(h, (int)(l->z * 2 + .3f) | l->dir << 8 | i << 12); }
    const Char *c = &w.ch[0]; uint64_t sum = 0;
    for (int k = 0; k < BAG; k++) if (iskey(c->bag[k].id)) sum += c->bag[k].id * 7919ull + c->bag[k].ammo * 1299709ull * c->bag[k].id;
    h = mix(h, sum);
    for (int k = 1; k < 4; k++) if (!w.ch[k].exited) h = mix(h, idx3((int)w.ch[k].x, (int)w.ch[k].y, (int)w.ch[k].z) + 99999);
    h = mix(h, w.rings);
    return mix(h, pos);
}
static uint64_t projof(int low)
{
    uint64_t h = 5; const uint32_t M = C_BLOCK | M_BLOCK | C_FLOOR;
    for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i] & M; if (blk(w.L.c[i]) == B_PIPE || FLOORT(w.L.c[i]) == 2) continue; if (v != (s0.c[i] & M)) h = mix(h, (uint64_t)v << 16 | (unsigned)i); }
    for (int i = 0; i < 32; i++) if (w.door[i].on) h = mix(h, w.door[i].locked | i << 4);
    const Char *c = &w.ch[0]; for (int k = 0; k < BAG; k++) if (iskey(c->bag[k].id)) h += c->bag[k].id * 7919;
    return mix(h, low + 5);
}
static struct { uint64_t h; int n; } s_proj[1 << 18];
static int visits(uint64_t h) { for (uint64_t k = h & 0x3FFFF;; k = (k + 1) & 0x3FFFF) { if (s_proj[k].h == h) return ++s_proj[k].n; if (!s_proj[k].h) { s_proj[k].h = h; return s_proj[k].n = 1; } } }
static uint8_t seenk[CELLS];
static int rings(void) { int n = 0; for (int k = 0; k < BAG; k++) n += isring(w.ch[0].bag[k].id); return n; }
static int s_got;
static bool grab(int cell)                                        /* keys cost nothing: always taken along */
{
    Char *c = &w.ch[0]; uint32_t v = w.L.c[cell];
    if (!(v & C_AUX) || AUXT(v) < 2 || AUXT(v) > 6 || !iskey(w.L.c3[cell] & 255)) return false;
    for (int k = 0; k < BAG; k++) if (!c->bag[k].id) { { int id = w.L.c3[cell] & 255; c->bag[k] = (Slot){ id, 0, id >= 90 ? w.L.c3[cell] >> 16 & 255 : 1, 0 }; } w.L.c3[cell] &= ~0xFFFFFFu; w.L.c[cell] &= ~C_AUX; s_got++; return true; }
    return false;
}
static int s_ziel, s_hit; static float s_clock;
static uint64_t *s_hash; static int s_hn;
static bool known(uint64_t h) { for (uint64_t k = h & (s_hn - 1);; k = (k + 1) & (s_hn - 1)) { if (s_hash[k] == h) return true; if (!s_hash[k]) { s_hash[k] = h; return false; } } }
/* how far the nearest block is from a hole or a floor switch it could be pushed to */
static int holedist(void)
{
    static int d[CELLS], q[CELLS]; int h = 0, t = 0, best = 40;
    for (int i = 0; i < CELLS; i++) {
        d[i] = 99; uint32_t v = w.L.c[i]; int b = blk(v);
        if (b != B_NONE || border(v) || !Z(i)) continue;
        bool sw = (v & M_FLOOR) == (C_FLOOR | 1u << 9), hole = !(v & C_FLOOR) && blk(w.L.c[i - AREA]) == B_NONE && !border(w.L.c[i - AREA]) && shaft(i) < 0;
        if (sw || hole) { bool by = false; for (int k = 0; k < 4; k++) { int x = X(i) + DX[k], y = Y(i) + DY[k]; by |= in3(x, y, Z(i)) && s_dist[idx3(x, y, Z(i))] == 0; } if (by) { d[i] = 0; q[t++] = i; } }
    }
    while (h < t) { int i = q[h++]; for (int k = 0; k < 4; k++) { int x = X(i) + DX[k], y = Y(i) + DY[k]; if (!in3(x, y, Z(i))) continue; int n = idx3(x, y, Z(i)); uint32_t v = w.L.c[n]; if (d[n] != 99 || (blk(v) != B_NONE && !(v & C_MOVES)) || border(v)) continue; d[n] = d[i] + 1; q[t++] = n; } }
    for (int k = 0; k < 32; k++) { int c = w.L.blocks[k].cell; bool by = false; for (int e = 0; e < 4 && c; e++) { int x = X(c) + DX[e], y = Y(c) + DY[e]; by |= in3(x, y, Z(c)) && s_dist[idx3(x, y, Z(c))] == 0; } if (c && by && Z(c) == Z(s0.cell[k]) && d[c] > 0 && d[c] < best) best = d[c]; }
    return best;
}
/* the world as it is becomes a state, if it is new */
static int add(int parent, Act a)
{
    if (nn >= MAXNODE) return -1;
    if (!w.ch[0].exited) {                                       /* nobody stays in the air or on the water: down to the ground */
        int at = nodecell(), air = 0; bool wet = false;
        if (platform() < 0) while (Z(at) > 0 && !held(X(at), Y(at), Z(at)) && kindof(X(at), Y(at), Z(at) - 1) >= 0) { at -= AREA; if (w.L.c[at] & C_WATER && WATERT(w.L.c[at]) >= 1) wet = true; else if (!wet) air++; }
        if (air > 3 && !wet) return -1;                           /* would not survive that */
        if (at != nodecell()) { put(at); sim(3); }
    }
    int pos = nodecell(); s_got = 0;
    for (bool more = true; more;) {
        more = false; flood(pos);
        for (int k = 0; k < s_n; k++) {
            int i = s_list[k];
            if (s_dist[i] == 0) {
                if (grab(i)) more = true;
                for (int d = 0; d < 4; d++) { int x = X(i) + DX[d], y = Y(i) + DY[d]; if (in3(x, y, Z(i)) && blk(cellat(&w, x, y, Z(i))) > 1 && blk(cellat(&w, x, y, Z(i))) != 20 && blk(cellat(&w, x, y, Z(i))) != 21 && grab(idx3(x, y, Z(i)))) more = true; }
            }
        }
    }
    bool odd = oddpos(pos); int low = pos;
    if (!odd) for (int k = 0; k < s_n; k++) if (s_dist[s_list[k]] == 0) {                /* the same area = the same state; only cells one can come back from */
        if (s_list[k] < low) low = s_list[k];
    }
    bool hit = s_ziel >= 0 && !odd && s_dist[s_ziel] < 1 << 20 && (!getenv("MIT") || items_has(&w.ch[0], atoi(getenv("MIT"))));
    uint64_t h = hashof(odd ? pos + 1000000 : low); if (s_duo || s_part[1] || s_part[2] || s_part[3]) flood(pos);
    if (known(h)) return -1;
    int novel = 0;
    for (int k = 0; k < s_n; k++) if (!seen[s_list[k]]) { seen[s_list[k]] = 1; novel++; }
    for (int k = 0; k < s_nt; k++) if (!seen[s_tg[k].cell]) { seen[s_tg[k].cell] = 1; novel++; }
    int extra = 0;
    for (int k = 0; k < 32; k++) { int b = w.L.blocks[k].cell; if (!b || seenk[b]) continue; seenk[b] = 1; if (nn) extra += 3 + ((w.L.c[b] & M_FLOOR) == (C_FLOOR | 1u << 9) ? 25 : 0) + (Z(b) < Z(s0.cell[k]) ? 15 : 0); }
    Node *q = &nd[nn];
    memset(q, 0, sizeof *q); pack(q);
    q->bits = calloc(1, CELLS / 8 + 1); if (parent >= 0) memcpy(q->bits, nd[parent].bits, CELLS / 8 + 1);
    for (int k = 0; k < s_n; k++) q->bits[s_list[k] >> 3] |= 1 << (s_list[k] & 7);
    for (int k = 0; k < s_nt; k++) q->bits[s_tg[k].cell >> 3] |= 1 << (s_tg[k].cell & 7);
    for (int k = 0; k <= CELLS / 8; k++) q->cov += __builtin_popcount(q->bits[k]);
    for (int k = 0; k < 32; k++) if (w.L.blocks[k].cell) { int dz = Z(s0.cell[k]) - Z(w.L.blocks[k].cell); if (dz > 0) q->fell += dz > 3 ? 1 : 4 - dz; }      /* the higher they pile up, the better */
    q->hole = s_blocks ? holedist() : 0;
    q->got = (parent >= 0 ? nd[parent].got : 0) + s_got + (a.kind == KEYDOOR) + (a.kind == SOCKET) + (a.kind == FIELD);
    if (a.kind == BRIDGE) q->pen += novel <= 1 ? 70 : 10; if (a.kind == BRIDGE && novel <= 1) q->novel = 0;
    if (parent >= 0 && a.kind != BRIDGE) for (int k = parent; k > 0; k = nd[k].parent) if (nd[k].act.kind == BRIDGE) q->pen += 12;       /* they are few: spare them */                        /* a bridge to nowhere */
    q->sig = (unsigned)((q->cov * 31 + q->got * 1009 + q->fell * 4001) & 0xFFFF); q->parent = parent; q->depth = parent >= 0 ? nd[parent].depth + 1 : 0; q->novel = novel; q->pen = 5 * (visits(projof(odd ? pos + CELLS : low)) - 1) - extra; q->act = a; q->h = h;
    if (hit && s_hit < 0) s_hit = nn;
    return nn++;
}
static void show(const Act *a) { printf("%s %d,%d,%d", NAME[a->kind], X(a->a), Y(a->a), Z(a->a)); if (a->kind == RIDE) printf(" bis Ebene %d", a->b); else if (a->kind == SWAP) printf(" wechsle zu Figur %d", a->b + 1); else if (a->kind == PRESS || a->kind == BOARD || a->kind == KEYDOOR || a->kind == STEP || a->kind == GO || a->kind == PUSH || a->kind == PULL || a->kind == TEAMLIFT || a->kind == LEAVE || a->kind == FIELD || a->kind == BRIDGE) { printf(" von %d,%d,%d", X(a->b), Y(a->b), Z(a->b)); if (a->kind == PUSH || a->kind == PULL) printf(" %d Feld%s nach %s", a->d >> 4, a->d >> 4 > 1 ? "er" : "", (const char *[]){ "Norden", "Osten", "Sueden", "Westen" }[(a->d & 3) ^ (a->kind == PULL ? 2 : 0)]); } }
static void way(int k) { int st[2000], n = 0; for (; k >= 0 && nd[k].parent >= 0 && n < 2000; k = nd[k].parent) st[n++] = k; for (int i = n - 1; i >= 0; i--) { printf("     "); show(&nd[st[i]].act); printf("\n"); } }
static bool s_part[4];                                           /* team mates who start somewhere else and are played in turn */
static int s_goalrings; static bool s_needring;
static int s_ziel = -1;                                         /* tests of a part: this cell is the goal */
static bool finished(void) { if (s_ziel >= 0) return false; return w.ch[0].exited && (!s_needring || rings() > 0) && (!s_goalrings || w.rings >= s_goalrings); }
/* lifts that run to one end and stop: wait for them, so that the state does not depend on fractions of a second */
static void settle(void)
{
    for (int f = 0; f < 60 * 25; f++) {
        bool run = false;
        for (int q = 0; q < 32; q++) { const Lift *l = &w.lift[q]; if (l->on && l->dir && !(l->nup == 2 && l->ndown == 1)) run = true; }
        if (!run) return;
        memset(in, 0, sizeof in); sim(1); s_clock += 1 / 60.f;
    }
}
/* all that can be done in state k; returns the state that is the end, or -1 */
static int expand(int k)
{
    static Target tg[MAXT]; static int list[CELLS], dist[CELLS], step[CELLS]; int nt, n, r;
    Node *q = &nd[k];
    unpack(q); int pos = nodecell(); flood(pos);
    bool odd = oddpos(pos); const int plat = platform();
    nt = s_nt; n = s_n; memcpy(tg, s_tg, sizeof(Target) * nt); memcpy(list, s_list, sizeof(int) * n); for (int i = 0; i < n; i++) dist[i] = s_dist[list[i]]; memcpy(step, s_step, sizeof step);
    #define GOTO(C) do { if (!odd) { for (int f_ = step[C] * 22; f_ > 0 && busy(); f_--) sim(1); put(C); } } while (0)
    #define TRY(A, CODE) do { Act act = A; unpack(q); s_dirty = true; memset(in, 0, sizeof in); CODE; r = finished() ? -2 : add(k, act); if (r == -2) { memset(&nd[nn], 0, sizeof nd[nn]); pack(&nd[nn]); nd[nn].parent = k; nd[nn].depth = q->depth + 1; nd[nn].act = act; return nn++; } } while (0)
    static uint8_t pressed[CELLS]; memset(pressed, 0, sizeof pressed);
    for (int j = 0; j < n; j++) for (int d = 0; d < 4; d++) {
        int i = list[j], x = X(i) + DX[d], y = Y(i) + DY[d], z = Z(i);
        if (!in3(x, y, z)) continue;
        int b = idx3(x, y, z); unpack(q);
        uint32_t v = w.L.c[b];
        if (blk(v) == 0 && (v & C_PANEL) && PANELT(v) && !pressed[b]) {
            pressed[b] = 1;
            TRY(((Act){ PRESS, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; w.ch[0].pitch = 0; in[0].use = true; sim(50); if (plat < 0) settle());
        }
        if ((blk(v) == 20 || blk(v) == 21) && !pressed[b]) {
            Door *o = door_at(&w, b);
            if (o && o->locked && !o->remote && w.anim[b][0] < 215 && o->key && items_has(&w.ch[0], o->key)) {
                pressed[b] = 1;
                TRY(((Act){ KEYDOOR, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; w.ch[0].pitch = 0; in[0].use = true; sim(50); if (door_at(&w, b)->locked) break);
            }
        }
        unpack(q);
        int sh = shaft(b);
        if (sh >= 0 && w.lift[sh].dir && liftat(b, .25f) < 0) {                          /* a lift comes by */
            TRY(((Act){ BOARD, b, i, d }), GOTO(i); sim(1); int f = 0; for (; f < 60 * 60 && fabsf(w.lift[sh].z - z) > .04f; f++) sim(1); if (f >= 60 * 60) continue; put(b); sim(2));
        }
        if (s_blocks && (w.L.c[b] & C_MOVES) && blk(w.L.c[b]) <= 1 && !odd) {
            for (int pull = 0; pull < 2; pull++) {                                        /* the same block several cells in a row counts as one step */
                unpack(q); s_dirty = true; memset(in, 0, sizeof in); GOTO(i);
                int at = i, box = b;
                for (int rep = 1; rep < 12; rep++) {
                    put(at); sim(2); w.ch[0].x += DX[d] * .2f; w.ch[0].y += DY[d] * .2f; w.ch[0].yaw = d * 1.5707963f;
                    if (pull) in[0].reload = true; else in[0].use = true;
                    int k0 = -1; for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == box) k0 = e;
                    sim(1);
                    if (k0 < 0 || w.L.blocks[k0].cell == box) break;
                    sim(pull ? 22 : 45);
                    int bx = w.L.blocks[k0].cell, want = box + (pull ? -1 : 1) * (DX[d] + DY[d] * MW);
                    static World kw; kw = w; r = add(k, (Act){ pull ? PULL : PUSH, b, i, d | rep << 4 }); w = kw;
                    if (bx != want) break;                       /* it fell or went somewhere else */
                    if (pull) { at = nodecell(); if (Z(at) != Z(i) || !held(X(at), Y(at), Z(at))) break; } else { at = box; if (kindof(X(at), Y(at), Z(at)) != 0 || !held(X(at), Y(at), Z(at))) break; }
                    box = bx;
                }
            }
        }
        unpack(q);
        if (blk(w.L.c[b]) == B_REPEL && items_has(&w.ch[0], 91) && !pressed[b]) { pressed[b] = 1; TRY(((Act){ FIELD, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; psi_bag(&w, 0, 91); sim(10)); }
        unpack(q);
        if (items_has(&w.ch[0], 92) && kindof(x, y, z) == 0 && shaft(b) < 0 && !held(x, y, z) && !pressed[b] && !(w.L.c[b - AREA] & C_OPAQUE)) { pressed[b] = 1; TRY(((Act){ BRIDGE, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; psi_bag(&w, 0, 92); sim(10)); }
        unpack(q);
        if (w.L.style == 4 && (w.L.c[b] & (0xF0000000u | C_AUX)) == C_AUX && rings() && !pressed[b]) { pressed[b] = 1; TRY(((Act){ SOCKET, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; int r0 = w.rings; in[0].use = true; sim(10); if (w.rings == r0) break); }
    }
    if (!odd) for (int j = 0; j < nt; j++) {                     /* one at the button, the other on the platform */
        unpack(q); int t = tg[j].cell, sh = liftat(t, .25f);
        if (sh < 0 || w.lift[sh].dir) continue;
        static uint8_t twice[CELLS]; memset(twice, 0, sizeof twice);
        for (int m = 0; m < n; m++) for (int d = 0; d < 4; d++) {
            int x = X(list[m]) + DX[d], y = Y(list[m]) + DY[d]; if (!in3(x, y, Z(list[m]))) continue;
            int b = idx3(x, y, Z(list[m])); unpack(q); uint32_t v = w.L.c[b];
            if (blk(v) || !(v & C_PANEL) || !PANELT(v) || twice[b]) continue;
            twice[b] = 1; const uint8_t *bt = w.L.buttons[VARIANT(v)]; int ac = PANELT(v) == 2 ? bt[1] : bt[2]; if (ac < 9 || ac > 12 || (int)((unsigned)(bt[PANELT(v) == 2 ? 6 : 10] << 8 | bt[PANELT(v) == 2 ? 7 : 11]) - 9294) / 10 != sh) continue;       /* only the lift one stands on */
            TRY(((Act){ TEAMLIFT, b, t, d }), put(list[m]); sim(2); w.ch[0].yaw = d * 1.5707963f; w.ch[0].pitch = 0; in[0].use = true; sim(1); put(t); sim(20));
        }
        for (int m = 0; m < nt; m++) if (m != j) {               /* or on the floor switch that moves it */
            unpack(q); int f = tg[m].cell; if ((w.L.c[f] & M_FLOOR) != (C_FLOOR | 1u << 9) || f < AREA) continue;
            const uint8_t *bt = w.L.buttons[VARIANT(w.L.c[f - AREA])]; if ((bt[1] < 9 || bt[1] > 12) && (bt[2] < 9 || bt[2] > 12)) continue;
            TRY(((Act){ TEAMLIFT, f, t, 9 }), put(f); sim(2); put(t); sim(20));
        }
    }
    for (int m = 1; m < 4; m++) if (s_part[m]) TRY(((Act){ SWAP, pos, m, 0 }), Char o = w.ch[m]; w.ch[m] = w.ch[0]; w.ch[0] = o; w.ch[m].dead = w.ch[m].exited = true; w.ch[0].dead = w.ch[0].exited = false; sim(2));
    if (s_team && !odd) {
        int free_ = 0; for (int m = 1; m < 4; m++) if (w.ch[m].exited && !s_part[m]) free_ = m;
        for (int j = 0; j < nt && free_; j++) {
            unpack(q); int f = tg[j].cell; if ((w.L.c[f] & M_FLOOR) != (C_FLOOR | 1u << 9)) continue;
            TRY(((Act){ LEAVE, f, tg[j].from, 0 }), put(f); sim(2); Char *o = &w.ch[free_]; o->dead = o->exited = false; o->x = X(f) + .5f; o->y = Y(f) + .5f; o->z = Z(f); o->lastcell = f; o->order = O_HOLD; o->post = f; o->goal = -1; o->ground = true; o->fallz = Z(f); w.ch[0].lastcell = -1; put(tg[j].from); sim(20));
        }
        for (int m = 1; m < 4; m++) { unpack(q); Char *o = &w.ch[m]; if (o->exited) continue; int f = o->lastcell;
            TRY(((Act){ CALL, f, 0, 0 }), Char *o = &w.ch[m]; o->dead = o->exited = true; o->x = o->y = .5f; o->z = 0; floor_switch(&w, f, false); sim(20)); }
    }
    for (int j = 0; j < nt; j++) {
        int t = tg[j].cell;
        TRY(((Act){ odd ? STEP : GO, t, tg[j].from, tg[j].drops }), if (!odd) GOTO(tg[j].from); int l_ = shaft(t); if (l_ >= 0 && w.lift[l_].dir) { int f = 0; for (; f < 60 * 60 && fabsf(w.lift[l_].z - Z(t)) > .06f; f++) sim(1); if (f >= 60 * 60) break; } put(t); sim(12); if (!w.ch[0].exited) sim(30));
    }
    for (int j = 0; j < n; j++) if (dist[j] > 0) {                                       /* keys behind a drop */
        unpack(q); uint32_t v = w.L.c[list[j]];
        if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && iskey(w.L.c3[list[j]] & 255)) TRY(((Act){ PICK, list[j], pos, 0 }), put(list[j]); sim(2));
    }
    if (n && !odd) for (int j = 0; j < n; j++) if (dist[j] > 0 && (j == 0 || dist[j] != dist[j - 1])) TRY(((Act){ GO, list[j], pos, 1 }), put(list[j]); sim(2));
    unpack(q);
    int sh = plat;
    if (sh >= 0) { s_dirty = true;                                       /* on a platform: let it take you along, every floor it passes is a place to get off */
        int last = Z(pos); uint32_t been = 1u << last;
        for (int f = 0; f < 60 * 70; f++) {
            sim(1);
            const Lift *l = &w.lift[sh]; int z = (int)floorf(l->z + .5f);
            if (f > 60 * 3 && !l->dir) break;
            if (fabsf(l->z - z) < .02f && !(been >> z & 1) && nodecell() / AREA == z) {
                been |= 1u << z;
                static Save keep; static World kw; (void)keep;
                kw = w; Act a = { RIDE, pos, z, 0 }; r = add(k, a); (void)r; w = kw;
            }
        }
    }
    return -1;
}
static struct { float v; int k; } s_heap[MAXNODE + 8]; static int s_hp; static int group[65536];
static const float W[4][6] = {                                   /* what a state is worth: cells, keys, blocks in holes, blocks near holes, tried too often, new ground */
    { .3f, 40, 12, 1.5f, .3f, 20 }, { .3f, 40, 0, 0, .3f, 40 }, { .3f, 60, 60, 4, .1f, 30 }, { .1f, 30, 60, 6, .05f, 60 } };
static int s_strat;
static float value(int i) { const float *t = W[s_strat]; const Node *q = &nd[i]; return 2 * q->depth + q->pen - q->cov * t[0] - t[1] * q->got - t[2] * q->fell + t[3] * q->hole + t[4] * group[q->sig] - (q->novel > 0 ? t[5] + (s_strat == 1 ? fminf(40, q->novel) : 0) : 0); }
static void heap_in(float v, int k) { int i = s_hp++; while (i && s_heap[(i - 1) / 2].v > v) { s_heap[i] = s_heap[(i - 1) / 2]; i = (i - 1) / 2; } s_heap[i].v = v; s_heap[i].k = k; }
static int heap_out(float *v) { int k = s_heap[0].k, i = 0; *v = s_heap[0].v; float x = s_heap[--s_hp].v; int y = s_heap[s_hp].k; for (int c; (c = 2 * i + 1) < s_hp; i = c) { if (c + 1 < s_hp && s_heap[c + 1].v < s_heap[c].v) c++; if (s_heap[c].v >= x) break; s_heap[i] = s_heap[c]; } s_heap[i].v = x; s_heap[i].k = y; return k; }
static int solve(int map, int limit)
{
    for (int i = 0; i < nn; i++) free(nd[i].z), free(nd[i].bits);
    nn = 0; s_hit = -1; s_cur = NULL; memset(seen, 0, sizeof seen); memset(seenk, 0, sizeof seenk); memset(s_proj, 0, sizeof s_proj); memset(s_hash, 0, sizeof *s_hash * s_hn);
    w.monmode = MON_PEACE; w.follow = false; w.active = 0;
    if (!world_load(&w, map)) return -1;
    w.fx = 0; w.goal = 1; w.L.ntrig = 0; w.nmon = 0;
    memset(s_opens, 0, sizeof s_opens); for (int k = 0; k < 32; k++) if (w.door[k].on && w.door[k].key) s_opens[w.door[k].key & 255] = true;
    memset(w.sentry, 0, sizeof w.sentry);
    for (int k = 0; k < 4; k++) memset(w.ch[k].bag, 0, sizeof w.ch[k].bag), memset(&w.ch[k].hand, 0, sizeof(Slot));
    memset(s_part, 0, sizeof s_part);
    for (int k = 1; k < 4; k++) { w.ch[k].dead = w.ch[k].exited = true; w.ch[k].lastcell = idx3((int)w.ch[k].x, (int)w.ch[k].y, (int)w.ch[k].z); }
    for (int k = 1; k < 4; k++) {                                /* cut off from everybody before? */
        int at = w.ch[k].lastcell; bool same = false;
        for (int j = 0; j < k && !same; j++) if (!j || s_part[j]) { int o = idx3((int)w.ch[j].x, (int)w.ch[j].y, (int)w.ch[j].z); flood(o); for (int q = 0; q < s_n; q++) same |= s_list[q] == at; for (int q = 0; q < s_nt; q++) same |= s_tg[q].cell == at; }
        if (s_duo && k == 1) same = false;
        s_part[k] = !same; if (same) { w.ch[k].x = w.ch[k].y = .5f; w.ch[k].z = 0; } else if (s_verbose) printf("  Figur %d startet getrennt bei %d,%d,%d\n", k + 1, X(at), Y(at), Z(at));
    }
    w.ch[0].lastcell = nodecell();
    if (s_goalrings) { static const int R[4] = { 29, 67, 68, 69 }; for (int k = 0; k < 4; k++) w.ch[0].bag[k] = (Slot){ R[k], 0, 1, 0 }; }
    for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i]; if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && !iskey(w.L.c3[i] & 255)) w.L.c[i] &= ~C_AUX; if ((v & C_AUX) && !AUXT(v) && w.L.style != 4) w.L.c[i] |= 1u << 28; }      /* only what opens something counts; eggs have been shot */
    sim(60);
    memset(&s0, 0, sizeof s0); Node first = { 0 }; memset(&nd[0], 0, sizeof nd[0]);
    memcpy(s0.c, w.L.c, sizeof s0.c); memcpy(s0.c2, w.L.c2, sizeof s0.c2); memcpy(s0.c3, w.L.c3, sizeof s0.c3); for (int i = 0; i < 32; i++) s0.cell[i] = w.L.blocks[i].cell; (void)first;
    add(-1, (Act){ 0 });
    memset(group, 0, sizeof group); s_hp = 0; int in_ = 0;
    for (int round = 0; round < limit; round++) {
        for (; in_ < nn; in_++) heap_in(value(in_), in_);
        int best = -1;
        while (s_hp) { float v; int k = heap_out(&v); float now = value(k); if (now > v + .01f && s_hp) { heap_in(now, k); continue; } best = k; break; }
        if (best < 0) return -1;
        nd[best].done = true; group[nd[best].sig]++;
        int r = expand(best); if (s_hit >= 0) return s_hit;
        if (r >= 0) return r;
        if (nn >= MAXNODE - 2000) return -1;
    }
    return -2;
}
static void planof(int z)                                       /* a level as text, * = reached */
{
    unpack(&nd[0]); printf("   Ebene %d\n      ", z); for (int x = 0; x < MW; x++) printf("%2d", x % 100); printf("\n");
    for (int y = 0; y < MW; y++) {
        printf("   %2d ", y);
        for (int x = 0; x < MW; x++) {
            int i = idx3(x, y, z), b = blk(w.L.c[i]); uint32_t v = w.L.c[i]; char c = ' ';
            if (border(v)) c = ' '; else if (b == 0) c = (v & C_PANEL) && PANELT(v) ? 'B' : v & C_MOVES ? 'c' : '#'; else if (b == 1) c = v & C_MOVES ? 'k' : 'K'; else if (b == B_EXIT) c = 'X'; else if (b == B_TELEPORT) c = 'T'; else if (b == B_REPEL) c = 'F'; else if (b == B_PIPE) c = '|'; else if (b == B_SCENERY) c = 'Y';
            else if (b >= 16 && b <= 19) c = "NOSW"[b - 16]; else if (b == 20 || b == 21) c = 'D'; else if (stair(v)) c = "nosw"[AUXT(v) - 8]; else if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && iskey(w.L.c3[i] & 255)) c = '$';
            else if ((v & M_FLOOR) == (C_FLOOR | 1u << 9)) c = 's'; else if (shaft(i) >= 0) c = liftat(i, .25f) >= 0 ? 'L' : 'l'; else if (v & C_FLOOR) c = '_'; else if (v & C_WATER) c = "1234"[WATERT(v)]; else if (z && blk(w.L.c[i - AREA]) <= 1) c = '.'; else c = 'o';
            printf("%c%c", c, seen[i] ? '*' : ' ');
        }
        printf("\n");
    }
}
static void probe(int x, int y, int z) { unpack(&nd[0]); for (int d = 0; d < 4; d++) { int dr, n = neighbour(idx3(x, y, z), d, &dr); printf("   von %d,%d,%d Richtung %d: %d (%d,%d,%d) tief %d, Art %d\n", x, y, z, d, n, X(n), Y(n), Z(n), dr, n >= 0 ? kindof(X(n), Y(n), Z(n)) : -9); } }
static void report(void)                                         /* what has never been reached */
{
    unpack(&nd[0]);
    #define NEAR(i) (seen[i] || (X(i) && seen[i - 1]) || (X(i) < MW - 1 && seen[i + 1]) || (Y(i) && seen[i - MW]) || (Y(i) < MW - 1 && seen[i + MW]))
    for (int i = 0; i < CELLS; i++) {
        uint32_t v = w.L.c[i]; int b = blk(v);
        if (b == B_EXIT && !seen[i]) printf("   Ausgang nicht erreicht %d,%d,%d\n", X(i), Y(i), Z(i));
        if (b == 0 && (v & C_PANEL) && PANELT(v) && !NEAR(i)) printf("   Knopf nicht erreicht %d,%d,%d (Nr. %d: %d %d)\n", X(i), Y(i), Z(i), VARIANT(v), w.L.buttons[VARIANT(v)][1], w.L.buttons[VARIANT(v)][2]);
        if ((v & M_FLOOR) == (C_FLOOR | 1u << 9) && i >= AREA && !seen[i]) printf("   Bodenschalter nicht erreicht %d,%d,%d (Nr. %d)\n", X(i), Y(i), Z(i), VARIANT(w.L.c[i - AREA]));
        if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && iskey(w.L.c3[i] & 255) && !NEAR(i)) printf("   Schluessel %d nicht erreicht %d,%d,%d\n", w.L.c3[i] & 255, X(i), Y(i), Z(i));
        if ((b == 20 || b == 21) && !seen[i]) { Door *d = door_at(&w, i); printf("   Tuer nie offen %d,%d,%d Schluessel %d%s%s%s\n", X(i), Y(i), Z(i), d ? d->key : 0, d && d->locked ? " verschlossen" : "", d && d->remote ? " nur Schalter" : "", NEAR(i) ? ", davor gestanden" : ""); }
    }
    for (int q = 0; q < 32; q++) if (w.lift[q].on) { const Lift *o = &w.lift[q]; bool any = false; for (int z = o->lo; z <= o->hi; z++) any |= seen[idx3(o->x, o->y, z)]; if (!any) printf("   Aufzug nie benutzt %d,%d Ebene %d bis %d Automatik %d\n", o->x, o->y, o->lo, o->hi, o->automove); }
}
/* ---- the same solution once more, but walked with the stick like a player does it ---- */
static char s_why[200];
static void stepf(void)
{
    sim(1); s_clock += 1 / 60.f;
    if ((int)(s_clock * 60) % 6) return;
    int at = nodecell(); grab(at);                                  /* keys beside the way: picking things up has its own test */
    for (int d = 0; d < 4; d++) { int x = X(at) + DX[d], y = Y(at) + DY[d]; if (in3(x, y, Z(at))) { int b = blk(cellat(&w, x, y, Z(at))); if (b > 1 && b != 20 && b != 21) grab(idx3(x, y, Z(at))); } }
}
static void turn(float yaw) { in[0].lookx = remainderf(yaw - w.ch[0].yaw, 6.2831853f); in[0].looky = -w.ch[0].pitch; }
static int s_path[CELLS], s_np;
static bool pathto(int to)                                       /* the shortest way, drops only where there is no other */
{
    static int cost[CELLS], from[CELLS], q[CELLS * 2]; static bool inq[CELLS]; int h = 0, t = 0, at = nodecell();
    for (int i = 0; i < CELLS; i++) cost[i] = 1 << 28, inq[i] = false;
    cost[at] = 0; from[at] = -1; q[t++] = at; s_np = 0;
    while (h != t) {
        int i = q[h]; h = (h + 1) % (CELLS * 2); inq[i] = false;
        if (i != at && (kindof(X(i), Y(i), Z(i)) == 1)) continue;                    /* not across something that does something */
        for (int d = 0; d < 6; d++) {
            int drop = 0, n;
            if (d < 4) n = neighbour(i, d, &drop);
            else { uint32_t a = w.L.c[i]; int z = Z(i) + (d == 4 ? 1 : -1); if (!s_swim || !(a & C_WATER) || WATERT(a) < (d == 4 ? 3 : 2) || z < 0 || z >= MH || !(cellat(&w, X(i), Y(i), z) & C_WATER) || kindof(X(i), Y(i), z) < 0) continue; n = idx3(X(i), Y(i), z); }
            if (n < 0 || (n != to && kindof(X(n), Y(n), Z(n)) == 1)) continue;
            int v = cost[i] + 1 + (drop ? 40 * drop : 0);
            if (v < cost[n]) { cost[n] = v; from[n] = i; if (!inq[n]) { inq[n] = true; q[t] = n; t = (t + 1) % (CELLS * 2); } }
        }
    }
    if (cost[to] >= 1 << 28) return false;
    for (int i = to; i >= 0; i = from[i]) s_path[s_np++] = i;
    return true;
}
static int s_alt = -1;                                          /* where the step really ends, e.g. behind a teleporter */
static bool walkto(int to, float limit)
{
    float stuck = 0, lx = 0, ly = 0, t = 0, wait = 0; int last = -1; s_np = 0;
    for (; t < limit; t += 1 / 60.f) {
        Char *c = &w.ch[0]; int at = nodecell();
        if (c->exited) return true;
        if (s_alt >= 0 && s_alt != to && c->ground && X(at) == X(s_alt) && Y(at) == Y(s_alt) && abs(Z(at) - Z(s_alt)) < 2) { memset(in, 0, sizeof in); stepf(); return true; }
        float dx = X(to) + .5f - c->x, dy = Y(to) + .5f - c->y;
        memset(in, 0, sizeof in);
        if (at == to && hypotf(dx, dy) < .18f && c->ground) { stepf(); return true; }
        int above = -1; for (int k = 0; k < s_np; k++) if (X(s_path[k]) == X(at) && Y(s_path[k]) == Y(at) && Z(at) > Z(s_path[k]) && Z(at) - Z(s_path[k]) < 8) { above = k; break; }
        bool on = false; for (int k = 0; k < s_np; k++) on |= s_path[k] == at;
        if (on || stuck > 1.5f) above = -1;                      /* over the edge: on to the middle of the cell one falls into */
        if (above < 0 && (!s_np ? at != last || (int)(t * 60) % 30 == 29 : !on || (stuck > 2 && (int)(t * 60) % 30 == 29))) {
            if (at != to) { bool was = s_np > 0; if (pathto(to)) { if (!was) stuck = 0; wait = 0; } else { s_np = 0; if (c->ground && (wait += .5f) > 45) { snprintf(s_why, sizeof s_why, "kein Weg von %d,%d,%d nach %d,%d,%d", X(at), Y(at), Z(at), X(to), Y(to), Z(to)); return false; } } }
            if (at != last) stuck = 0;
            last = at;
        }
        int nx = to;
        if (above >= 0) nx = s_path[above];
        else if (at != to) { nx = -1; for (int k = 0; k < s_np; k++) if (s_path[k] == at) nx = k ? s_path[k - 1] : to; if (nx < 0) nx = s_np > 1 ? s_path[s_np - 2] : at; }
        dx = X(nx) + .5f - c->x; dy = Y(nx) + .5f - c->y;
        float d = hypotf(dx, dy);
        if (d > .03f) { turn(atan2f(dx, -dy)); in[0].my = d < .25f && nx == to ? .4f : above >= 0 ? fminf(1, d * 1.4f) : Z(nx) < Z(at) && !stair(w.L.c[nx]) && blk(Z(at) ? w.L.c[at - AREA] : 0) < 16 ? .45f : 1; }      /* carefully over an edge, or one lands a cell too far */
        uint32_t v = w.L.c[nx]; int b = blk(v);
        if ((b == 20 || b == 21) && w.anim[nx][0] < 215) { in[0].my = d > .95f ? 1 : 0; if ((int)(t * 60) % 20 == 0) in[0].use = true; }
        int bh = blk(w.L.c[at]);
        (void)bh;
        stepf(); if (getenv("SPUR") && (int)(t * 60) % 30 == 0) printf("   %.1f s bei %.2f %.2f %.2f (%d) nach %d,%d,%d yaw %.2f my %.1f v %.2f %.2f tot %d\n", t, c->x, c->y, c->z, at, X(nx), Y(nx), Z(nx), c->yaw, in[0].my, c->vx, c->vy, c->dead);
        if (hypotf(c->x - lx, c->y - ly) < .004f) stuck += 1 / 60.f; lx = c->x; ly = c->y;
        if (stuck > 4 && s_np) { snprintf(s_why, sizeof s_why, "haengt bei %.2f %.2f %.2f auf dem Weg nach %d,%d,%d (naechstes Feld %d,%d,%d)", c->x, c->y, c->z, X(to), Y(to), Z(to), X(nx), Y(nx), Z(nx)); return false; }
    }
    snprintf(s_why, sizeof s_why, "Zeit um auf dem Weg nach %d,%d,%d", X(to), Y(to), Z(to));
    return false;
}
static bool enterlift(int cell, int from)                        /* waits beside the shaft until the platform is there, then goes in */
{
    int q = shaft(cell); Char *c = &w.ch[0];
    if (nodecell() != from && platform() < 0 && !walkto(from, 90)) return false;
    for (float t = 0; t < 70; t += 1 / 60.f) {
        const Lift *l = &w.lift[q]; float dz = l->z - c->z;
        memset(in, 0, sizeof in);
        if (platform() == q) return true;
        float dx = l->x + .5f - c->x, dy = l->y + .5f - c->y;
        bool now = (dz < .2f && dz > -1.2f) || (dz <= -1.2f && !l->dir) || hypotf(dx, dy) < .6f;
        if (now && hypotf(dx, dy) > .03f) { turn(atan2f(dx, -dy)); in[0].my = hypotf(dx, dy) < .2f ? .4f : 1; }
        stepf();
    }
    snprintf(s_why, sizeof s_why, "kommt nicht auf den Aufzug (Aufzug %.2f, Figur %.2f %.2f %.2f)", w.lift[q].z, c->x, c->y, c->z);
    return false;
}
static void still(int n) { for (int k = 0; k < n; k++) { memset(in, 0, sizeof in); stepf(); } }
static void press_(int d, bool pull) { for (int k = 0; k < 12; k++) { memset(in, 0, sizeof in); turn(d * 1.5707963f); stepf(); } memset(in, 0, sizeof in); if (pull) in[0].reload = true; else in[0].use = true; stepf(); still(2); }
static bool replay(int end)
{
    static int st[3000]; int n = 0; s_clock = 0; *s_why = 0;
    for (int k = end; k >= 0 && nd[k].parent >= 0 && n < 3000; k = nd[k].parent) st[n++] = k;
    unpack(&nd[0]); s_dirty = true; w.msgt = 0; s_cur = NULL;
    for (int j = n - 1; j >= 0; j--) {
        static Save keep; (void)keep; static World kw; kw = w; s_cur = NULL; unpack(&nd[st[j]]); int goal = nodecell(), bl[32]; bool dl[32]; for (int e = 0; e < 32; e++) bl[e] = w.L.blocks[e].cell, dl[e] = w.door[e].locked; w = kw; s_cur = NULL; s_alt = -1;
        Act a = nd[st[j]].act; Char *c = &w.ch[0]; bool ok = true; const int d = a.d & 3;
        for (int k = 0; k < CELLS; k++) if ((w.L.c[k] & C_AUX) && AUXT(w.L.c[k]) >= 2 && AUXT(w.L.c[k]) <= 6 && iskey(w.L.c3[k] & 255)) { int at = nodecell(); flood(at); bool by = false; for (int q = 0; q < s_n; q++) if (s_dist[s_list[q]] == 0 && (s_list[q] == k || (Z(k) == Z(s_list[q]) && abs(X(k) - X(s_list[q])) + abs(Y(k) - Y(s_list[q])) == 1))) by = true; if (by) grab(k); }        /* things in reach: picking up has its own test */
        switch (a.kind) {
        case PRESS: case KEYDOOR: case FIELD: case BRIDGE: case SOCKET:
            if (nodecell() != a.b && platform() < 0) ok = walkto(a.b, 90);
            if (!ok) break;
            if (platform() >= 0) { int f = 0; for (; f < 60 * 40 && platform() >= 0 && fabsf(w.lift[platform()].z - Z(a.a)) > .08f; f++) still(1); }      /* the button is only there on its floor */
            if (a.kind == FIELD || a.kind == BRIDGE) { for (int k = 0; k < 12; k++) { memset(in, 0, sizeof in); turn(d * 1.5707963f); stepf(); } ok = psi_bag(&w, 0, a.kind == FIELD ? 91 : 92); still(5); if (!ok) snprintf(s_why, sizeof s_why, "Kraft wirkt nicht"); }
            else if (a.kind == PRESS && !(blk(w.L.c[a.a]) == 0 && (w.L.c[a.a] & C_PANEL))) ok = true;      /* has gone already */
            else { uint32_t was = w.L.c[a.a]; bool lock = a.kind == KEYDOOR && door_at(&w, a.a)->locked; int r0 = w.rings; press_(d, false); still(45); if (a.kind == PRESS && platform() < 0) settle();
                ok = a.kind == PRESS ? (w.L.c[a.a] != was) : a.kind == KEYDOOR ? lock && !door_at(&w, a.a)->locked : w.rings > r0; if (!ok) snprintf(s_why, sizeof s_why, "Druecken wirkt nicht (bei %.2f %.2f %.2f)", c->x, c->y, c->z); }
            break;
        case STEP: case GO: case PICK: s_alt = goal; ok = shaft(a.a) >= 0 && !(w.lift[shaft(a.a)].automove == 0 && !w.lift[shaft(a.a)].dir && fabsf(w.lift[shaft(a.a)].z - Z(a.a)) < .1f) ? enterlift(a.a, a.b) : walkto(a.a, 90); s_alt = -1; if (ok && a.kind == PICK) grab(a.a); if (ok && !c->exited) still(4); break;
        case RIDE: { int q = platform(); if (q < 0) { still(30); q = platform(); } if (q < 0) { ok = false; snprintf(s_why, sizeof s_why, "steht auf keinem Aufzug (%.2f %.2f %.2f)", c->x, c->y, c->z); break; } int f = 0; for (; f < 60 * 70 && fabsf(w.lift[q].z - a.b) > .04f; f++) still(1); ok = f < 60 * 70; if (!ok) snprintf(s_why, sizeof s_why, "Aufzug kommt nicht zur Ebene %d", a.b); break; }
        case BOARD: { if (nodecell() != a.b) ok = walkto(a.b, 90); if (!ok) break; ok = enterlift(a.a, a.b); break; }
        case TEAMLIFT: { if (nodecell() != a.b && platform() < 0) ok = shaft(a.b) >= 0 && w.lift[shaft(a.b)].automove ? enterlift(a.b, a.b) : walkto(a.b, 90); if (!ok) break; if (a.d == 9) { floor_switch(&w, a.a, true); floor_switch(&w, a.a, false); } else { Char was = *c; put(a.a - DX[d] - DY[d] * MW); c->yaw = d * 1.5707963f; c->pitch = 0; float kx = c->x, ky = c->y, kz = c->z; (void)kx; (void)ky; (void)kz; c->lastcell = nodecell(); memset(in, 0, sizeof in); in[0].use = true; sim(1); *c = was; } still(2); break; }
        case PUSH: case PULL: {
            int rep = a.d >> 4;
            if (nodecell() != a.b) ok = walkto(a.b, 90); if (!ok) break;
            int box = a.a, k0 = -1; for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == box) k0 = e;
            for (int r = 0; r < rep && ok; r++) {
                if (a.kind == PUSH && r) { ok = walkto(box, 10); if (!ok) break; box = w.L.blocks[k0].cell; }
                int was = k0 < 0 ? -1 : w.L.blocks[k0].cell; box = was;
                for (int k = 0; k < 40; k++) { memset(in, 0, sizeof in); turn(d * 1.5707963f); in[0].my = k > 10 ? .5f : 0; stepf(); }
                press_(d, a.kind == PULL); still(a.kind == PULL ? 22 : 24);
                ok = was >= 0 && w.L.blocks[k0].cell != was; if (!ok) snprintf(s_why, sizeof s_why, "Kiste %d,%d,%d bewegt sich nicht", X(was), Y(was), Z(was));
            }
            still(25); break; }
        case LEAVE: { ok = walkto(a.a, 90); if (!ok) break; int f = 1; for (int m = 1; m < 4; m++) if (w.ch[m].exited && !s_part[m]) f = m; Char *o = &w.ch[f]; *o = *c; o->order = O_HOLD; o->post = a.a; o->goal = -1; c->lastcell = -1; put(a.b); still(10); break; }
        case CALL: for (int m = 1; m < 4; m++) if (!w.ch[m].exited && w.ch[m].lastcell == a.a) { Char *o = &w.ch[m]; o->dead = o->exited = true; o->x = o->y = .5f; o->z = 0; floor_switch(&w, a.a, false); } still(10); break;
        case SWAP: { Char o = w.ch[a.b]; w.ch[a.b] = *c; *c = o; w.ch[a.b].dead = w.ch[a.b].exited = true; c->dead = c->exited = false; still(2); break; }
        default: break;
        }
        if (s_verbose > 1) { printf("     %3d ", n - j); show(&a); printf("  -> %.2f %.2f %.2f\n", w.ch[0].x, w.ch[0].y, w.ch[0].z); }
        static bool told; if (j == n - 1) told = false;
        for (int e = 0; e < 32 && !told; e++) if (bl[e] != w.L.blocks[e].cell || dl[e] != w.door[e].locked) { told = true; printf("  weicht ab nach Schritt %d: ", n - j); show(&a); if (bl[e] != w.L.blocks[e].cell) printf("; Kiste %d bei %d,%d,%d statt %d,%d,%d\n", e, X(w.L.blocks[e].cell), Y(w.L.blocks[e].cell), Z(w.L.blocks[e].cell), X(bl[e]), Y(bl[e]), Z(bl[e])); else printf("; Tuer %d\n", e); }
        if (!ok && getenv("SPUR")) { int at = nodecell(); for (int q = 1; q >= -2; q--) { printf("   Ebene %d", Z(at) + q); for (int d = 0; d < 4; d++) for (int e = 0; e < 4; e++) { int i = at + q * AREA + (DX[d] + DY[d] * MW) * e; if ((e || !d) && i >= 0 && i < CELLS) printf(" %d,%d:%x/%d%s", X(i), Y(i), w.L.c[i], kindof(X(i), Y(i), Z(i)), held(X(i), Y(i), Z(i)) ? "h" : ""); } printf("\n"); } }
        if (!ok) { printf("  Nachspielen scheitert bei Schritt %d von %d: ", n - j, n); show(&a); printf("; %s\n", s_why); return false; }
    }
    if (s_ziel >= 0) return walkto(s_ziel, 90);
    return finished();
}

/* a solution written down by hand, for what four people have to do together: every step is checked, done by the game and checked again */
static int playplan(const char *file)
{
    FILE *f = fopen(file, "r"); char line[200]; int map = 0, n = 0, who = 0;
    static Char man[4];
    if (!f || !fgets(line, sizeof line, f) || sscanf(line, "karte %d", &map) != 1) { puts("Plan fehlt"); return 1; }
    solve(map, 0);
    for (int k = 0; k < 4; k++) { man[k] = w.ch[0]; man[k].x = w.L.start[k][0] + .5f; man[k].y = w.L.start[k][1] + .5f; man[k].z = w.L.start[k][2]; }
    memset(s_part, 0, sizeof s_part); s_plan = true;
    while (fgets(line, sizeof line, f)) {
        char cmd[20]; int x, y, z, c, m = 1; char dir = 'N';
        n++; if (line[0] == '#' || line[0] < ' ') continue;
        if (sscanf(line, "%d %19s %d,%d,%d %c %d", &c, cmd, &x, &y, &z, &dir, &m) < 5) { printf("Zeile %d unklar: %s", n + 1, line); return 1; }
        man[who] = w.ch[0]; who = c - 1; w.ch[0] = man[who];
        for (int k = 1, o = 0; k < 4; k++, o++) { if (o == who) o++; w.ch[k] = man[o]; w.ch[k].dead = true; w.ch[k].exited = man[o].exited; }      /* the others stand where they are: they hold switches and are in the way */
        w.ch[0].dead = false;
        int t = idx3(x, y, z), d = dir == 'N' ? 0 : dir == 'O' ? 1 : dir == 'S' ? 2 : 3, pos = nodecell(); bool ok = false;
        memset(in, 0, sizeof in);
        if (!strcmp(cmd, "setze")) { put(t); w.ch[0].lastcell = -1; sim(5); ok = true; }                         /* the way there has been proved elsewhere */
        else if (!strcmp(cmd, "steig")) {                          /* onto a lift that goes up and down, from the cell beside it */
            int q = shaft(t), f = 0; if (q < 0 || abs(X(pos) - x) + abs(Y(pos) - y) != 1) { printf("Zeile %d: kein Aufzug daneben (%d,%d,%d)\n", n + 1, X(pos), Y(pos), Z(pos)); return 1; }
            for (; f < 60 * 40 && fabsf(w.lift[q].z - z) > .06f; f++) sim(1); if (f >= 60 * 40) { printf("Zeile %d: Aufzug kommt nicht\n", n + 1); return 1; }
            put(t); sim(2); ok = true;
        }
        else if (!strcmp(cmd, "kisten")) ok = true;
        else if (!strcmp(cmd, "gib")) { for (int b = 0; b < BAG; b++) if (!w.ch[0].bag[b].id) { w.ch[0].bag[b] = (Slot){ x, 0, y, 0 }; break; } ok = true; }       /* found on the way here */
        else {
            flood(pos); for (int k = 0; k < s_n; k++) ok |= s_list[k] == t; for (int k = 0; k < s_nt; k++) ok |= s_tg[k].cell == t; ok |= pos == t; if (!strcmp(cmd, "fahr")) ok = true, t = pos;
            if (!ok && oddpos(pos)) {                            /* off the switch or the platform first */
                int nb[8], nn_ = 0; for (int k = 0; k < s_nt && nn_ < 8; k++) nb[nn_++] = s_tg[k].cell;
                static World kw; kw = w;
                for (int e = 0; e < nn_ && !ok; e++) { w = kw; put(nb[e]); sim(4); flood(nodecell()); for (int k = 0; k < s_n; k++) ok |= s_list[k] == t; for (int k = 0; k < s_nt; k++) ok |= s_tg[k].cell == t; }
                if (!ok) w = kw;
            }
            if (!ok) { printf("Zeile %d: Figur %d bei %d,%d,%d kommt nicht nach %d,%d,%d\n", n + 1, c, X(pos), Y(pos), Z(pos), x, y, z); return 1; }
            if (pos != t) { put(t); sim(!strcmp(cmd, "geh") ? 40 : 4); }
            if (!strcmp(cmd, "schieb") || !strcmp(cmd, "zieh")) for (int r = 0; r < m && ok; r++) {
                bool pull = cmd[0] == 'z'; int at = nodecell(), b = at + DX[d] + DY[d] * MW, k0 = -1;
                if (pull) b = at - DX[d] - DY[d] * MW;                                                       /* the direction is where it goes */
                int face = pull ? (d + 2) & 3 : d;
                for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == b) k0 = e;
                if (shaft(b) >= 0 && r == 0) for (int f = 0; f < 60 * 30; f++) {      /* a block on a lift that goes up and down: take it when the lift is about to leave */
                    const Lift *l = &w.lift[shaft(b)]; k0 = -1; for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == b) k0 = e;
                    if (k0 >= 0 && (!l->automove || (l->dir == 2 && l->z > Z(b) - .01f && l->pause > .2f))) break; sim(1);
                }
                if (k0 < 0) { printf("Zeile %d: keine Kiste bei %d,%d,%d\n", n + 1, X(b), Y(b), Z(b)); return 1; }
                put(at); sim(1); w.ch[0].x += DX[face] * .2f; w.ch[0].y += DY[face] * .2f; w.ch[0].yaw = face * 1.5707963f; if (pull) in[0].reload = true; else in[0].use = true;
                sim(1); if (w.L.blocks[k0].cell == b) { printf("Zeile %d: Kiste %d,%d,%d bewegt sich nicht (%d von %d)\n", n + 1, X(b), Y(b), Z(b), r, m); return 1; }
                sim(pull ? 22 : 45);
                if (!pull && r + 1 < m) { int to = b; if (kindof(X(to), Y(to), Z(to)) < 0 || !held(X(to), Y(to), Z(to))) { printf("Zeile %d: kann nicht nachruecken\n", n + 1); return 1; } put(to); sim(4); }
            }
            else if (!strcmp(cmd, "warte")) sim(m * 60);
            else if (!strcmp(cmd, "zehntel")) sim(m * 6);
            else if (!strcmp(cmd, "nimm")) { if (!grab(t)) { printf("Zeile %d: hier liegt nichts\n", n + 1); return 1; } }
            else if (!strcmp(cmd, "bruecke")) { sim(2); w.ch[0].yaw = d * 1.5707963f; if (!psi_bag(&w, 0, 92)) { printf("Zeile %d: Bruecke geht hier nicht\n", n + 1); return 1; } sim(10); }
            else if (!strcmp(cmd, "tipp")) { w.ch[0].yaw = d * 1.5707963f; w.ch[0].pitch = 0; in[0].use = true; sim(4); }      /* and on at once */
            else if (!strcmp(cmd, "drueck")) { w.ch[0].yaw = d * 1.5707963f; w.ch[0].pitch = 0; in[0].use = true; sim(60); }
            else if (!strcmp(cmd, "fahr")) { int q = platform(); if (q < 0) { printf("Zeile %d: steht auf keinem Aufzug\n", n + 1); return 1; } int fr = 0; for (; fr < 60 * 60 && fabsf(w.lift[q].z - m) > .03f; fr++) sim(1); ok = fr < 60 * 60; if (!ok) { printf("Zeile %d: Aufzug kommt nicht nach %d\n", n + 1, m); return 1; } }
        }
        pos = nodecell(); printf("  %s", line); if (line[strlen(line) - 1] != '\n') printf("\n");
        if (!strcmp(cmd, "kisten")) { for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell) printf(" %d,%d,%d", X(w.L.blocks[e].cell), Y(w.L.blocks[e].cell), Z(w.L.blocks[e].cell)); printf("\n"); }
        if (s_verbose) printf("        jetzt %d,%d,%d%s\n", X(pos), Y(pos), Z(pos), w.ch[0].exited ? " DRAUSSEN" : "");
        fflush(stdout);
    }
    printf("Plan fuer Karte %d: alle Schritte gehen, draussen %d\n", map, w.nexit);
    return w.nexit ? 0 : 1;
}
int main(int ac, char **av)
{
    const int *l; int n, bad = 0;
    if (ac < 2 || !data_init(av[1])) { puts(g_err); return 1; }
    s_hn = 1 << 21; s_hash = calloc(s_hn, sizeof *s_hash);
    n = data_maps(&l); s_verbose = (ac > 3) + !!getenv("VIEL");
    if (ac > 3 && !strcmp(av[2], "plan")) { s_verbose = ac > 4; return playplan(av[3]); }
    for (int i = 0; i < n; i++) {
        int m = l[i]; if (ac > 2 && atoi(av[2]) && atoi(av[2]) != m) continue;
        s_goalrings = m == 21 ? 4 : 0; s_needring = m == 4 || m == 11 || m == 17 || m == 18;
        int r = -1; if (getenv("ZIEL")) { int x, y, z; if (sscanf(getenv("ZIEL"), "%d,%d,%d", &x, &y, &z) == 3) s_ziel = idx3(x, y, z); }
        for (int ph = getenv("PH") ? atoi(getenv("PH")) : 0; ph < (getenv("BIS") ? atoi(getenv("BIS")) : 8) && r < 0; ph++) { static const uint8_t PH[8][4] = { {0,0,0,0}, {1,0,0,0}, {0,1,0,0}, {1,1,0,0}, {0,0,1,0}, {0,1,1,0}, {0,1,0,1}, {0,1,1,1} }; s_team = PH[ph][0]; s_blocks = PH[ph][1]; s_duo = PH[ph][2]; s_swim = PH[ph][3]; for (s_strat = getenv("ST") ? atoi(getenv("ST")) : 0; s_strat < 4 && r < 0; s_strat++) { r = solve(m, getenv("LIM") ? atoi(getenv("LIM")) : 3000); if (r == -1 || getenv("ST")) break; } if (r < 0 && s_verbose) printf("  Karte %d ohne Loesung (Kisten %d, Team %d, zwei Figuren %d, schwimmen %d): %d Zustaende, %s\n", m, s_blocks, s_team, s_duo, s_swim, nn, r == -1 ? "alles probiert" : "Grenze erreicht"); if (r < 0 && s_verbose) { int mf = 0, mg = 0, mc = 0; for (int i = 0; i < nn; i++) { if (nd[i].fell > mf) mf = nd[i].fell; if (nd[i].got > mg) mg = nd[i].got; if (nd[i].cov > mc) mc = nd[i].cov; } if (getenv("BEST")) { int b = 0; for (int i = 0; i < nn; i++) if (atoi(getenv("BEST")) ? nd[i].got * 1000 + nd[i].cov > nd[b].got * 1000 + nd[b].cov : nd[i].fell * 100 - nd[i].depth > nd[b].fell * 100 - nd[b].depth) b = i; way(b); unpack(&nd[b]); for (int k = 0; k < 32; k++) if (w.L.blocks[k].cell) printf("      Kiste %d,%d,%d\n", X(w.L.blocks[k].cell), Y(w.L.blocks[k].cell), Z(w.L.blocks[k].cell)); } printf("    am weitesten: Kisten gefallen %d, Schluessel und Tueren %d, Felder %d\n", mf, mg, mc); } }
        int got = 0; for (int k = 0; k < CELLS; k++) got += seen[k];
        printf("Karte %02d: %s, %d Zustaende, %d Felder gesehen", m, r >= 0 ? "geloest" : r == -1 ? "KEINE LOESUNG" : "abgebrochen", nn, got);
        if (r >= 0) printf(", %d Schritte%s%s%s%s", nd[r].depth, s_duo ? " mit zwei Figuren" : "", s_swim ? " NUR SCHWIMMEND" : "", s_blocks ? " mit Kisten" : "", s_team ? " mit Mitstreitern auf Schaltern" : "");
        printf("\n"); bad += r < 0;
        if (getenv("PROBE")) { int x, y, z; sscanf(getenv("PROBE"), "%d,%d,%d", &x, &y, &z); probe(x, y, z); }
        if (r >= 0) { bool ok = replay(r); printf("Karte %02d: nachgespielt %s, %d:%02d Minuten\n", m, ok ? "bis zum Ausgang" : "NICHT bis zum Ende", (int)s_clock / 60, (int)s_clock % 60); bad += !ok; }
        if (s_verbose && r >= 0) way(r); else if (s_verbose) { report(); for (int k = 4; k < ac; k++) planof(atoi(av[k])); }
        fflush(stdout);
    }
    printf("ungeloest: %d\n", bad);
    return bad;
}
