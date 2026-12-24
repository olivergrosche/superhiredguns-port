/* Looks for a way through a map: from the start to the exit, with buttons, floor switches, keys, lifts, teleporters and blocks.
 * Works on the real game code; between two actions the robot is simply put where it could walk. loeser <data> [map] [v] */
#include "../src/world.h"
#include "../src/gen.h"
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
typedef struct { uint8_t *z; unsigned n; int parent, depth, novel, pen, cov, got, fell, hole, open; uint8_t *bits; unsigned sig; Act act; uint64_t h; bool done; } Node;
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
static void (*s_live)(int n);                                    /* durchspielen.c: steps with real monsters instead of the empty world */
static void sim(int n) { if (s_live) { s_live(n); return; } for (int i = 0; i < n; i++) { Char *c = &w.ch[0]; c->fitness = 65535; c->air = 0; c->poison = 0; c->noammo = 0; w.eggt = 0; w.nmon = 0; world_step(&w, in, hum, 1 / 60.f); in[0].use = in[0].reload = false; } }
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
/* Maps of the builder and drafts (not those of the original, whose results are written down): a lift that can be called from above and from below may stand anywhere,
 * the search does not tell such states apart; a lock that has opened counts as much as a key; and crates that have no floor switch or hole in line are tried last. */
static bool s_easy, s_call[32], s_lane[32], s_same[32];              /* s_same: this switch does the same, pressed or pressed again */
static void shortcuts(void)
{
    memset(s_call, 0, sizeof s_call); memset(s_lane, 0, sizeof s_lane); memset(s_same, 0, sizeof s_same); if (!s_easy) return;
    for (int k = 0; k < 32; k++) { const uint8_t *b = w.L.buttons[k]; s_same[k] = b[1] == b[2] && !memcmp(b + 4, b + 8, 4); }
    for (int l = 0; l < 32; l++) if (w.lift[l].on && !w.lift[l].automove) {
        int ends = 0;
        for (int i = 0; i < CELLS; i++) {
            const uint32_t v = w.L.c[i]; const int e = Z(i) == w.lift[l].lo ? 1 : Z(i) == w.lift[l].hi ? 2 : 0; if (!e || blk(v) || !(v & C_PANEL) || !PANELT(v)) continue;
            const uint8_t *b = w.L.buttons[VARIANT(v)]; bool on = false; for (int o = 0; o < 2; o++) on |= b[1 + o] >= 9 && b[1 + o] <= 12 && b[1 + o] != 11 && (b[4 + o * 4] << 24 | b[5 + o * 4] << 16 | b[6 + o * 4] << 8 | b[7 + o * 4]) == 9294 + l * 10;
            for (int d = 0; d < 4 && on; d++) { const int x = X(i) + DX[d], y = Y(i) + DY[d]; if (in3(x, y, Z(i)) && abs(x - w.lift[l].x) + abs(y - w.lift[l].y) <= 3 && kindof(x, y, Z(i)) >= 0 && shaft(idx3(x, y, Z(i))) < 0) ends |= e; }      /* close to the shaft: whoever wants to get in can press it */
        }
        s_call[l] = ends == 3;
    }
    for (int k = 0; k < 32; k++) for (int d = 0; d < 4 && w.L.blocks[k].cell; d++) {
        const int c = w.L.blocks[k].cell; int x = X(c), y = Y(c);
        for (int n = 0; n < 12; n++) { x += DX[d]; y += DY[d]; if (!in3(x, y, Z(c)) || kindof(x, y, Z(c)) < 0) break; const uint32_t v = cellat(&w, x, y, Z(c)); if ((v & M_FLOOR) == (C_FLOOR | 1u << 9) || !held(x, y, Z(c))) { s_lane[k] = true; break; } }
    }
}
static int opened(void)                                          /* locks that are open by now: walls and fields gone, plates come, doors a switch has opened */
{
    int n = 0; for (int i = 0; i < CELLS; i++) { const uint32_t a = s0.c[i], b = w.L.c[i]; if (a == b) continue; n += ((a & C_BLOCK) && !(a & C_MOVES) && !(b & C_BLOCK)) || (!(a & C_FLOOR) && (b & C_FLOOR)); }
    for (int k = 0; k < 32; k++) if (w.door[k].on && w.door[k].remote) n += w.door[k].open > .8f || w.door[k].st == 1;
    return n;
}
static uint64_t hashof(int pos)
{
    uint64_t h = 1;
    for (int k = 1; k < 4; k++) if (s_part[k]) { const Char *c = &w.ch[k]; h = mix(h, partlow(k) + 31337); for (int b = 0; b < BAG; b++) if (iskey(c->bag[b].id)) h += c->bag[b].id * 104729ull + c->bag[b].ammo * 15485863ull * c->bag[b].id; }
    for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i] & ~(M_AUX | M_PANEL | 0x1Fu << 23 | 0x10u); if (v != (s0.c[i] & ~(M_AUX | M_PANEL | 0x1Fu << 23 | 0x10u))) h = mix(h, (uint64_t)v << 16 | (unsigned)i); if ((w.L.c[i] ^ s0.c[i]) & M_PANEL && !(blk(w.L.c[i]) == 0 && s_same[VARIANT(w.L.c[i])])) h = mix(h, i + 77777); }
    for (int i = 0; i < 32; i++) { const Door *d = &w.door[i]; const Lift *l = &w.lift[i]; if (d->on) h = mix(h, (d->open > .8f) | (d->st == 1) | d->locked << 1 | i << 4); if (l->on && (!s_call[i] || l->dir)) h = mix(h, (int)(l->z * 2 + .3f) | l->dir << 8 | i << 12); }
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
    if (s_easy) { q->open = opened(); if (parent >= 0 && q->open > nd[parent].open) q->got++; }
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
        int crate = -1; if (s_blocks == 2) for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == b) crate = e;
        if (s_blocks && (w.L.c[b] & C_MOVES) && blk(w.L.c[b]) <= 1 && !odd && (s_blocks == 1 || (crate >= 0 && s_lane[crate]))) {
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
        if (!hatches(&w.L) && (w.L.c[b] & (0xF0000000u | C_AUX)) == C_AUX && rings() && !pressed[b]) { pressed[b] = 1; TRY(((Act){ SOCKET, b, i, d }), GOTO(i); sim(2); w.ch[0].yaw = d * 1.5707963f; int r0 = w.rings; in[0].use = true; sim(10); if (w.rings == r0) break); }
    }
    if (!odd) for (int j = 0; j < nt; j++) {                     /* one at the button, the other on the platform */
        unpack(q); int t = tg[j].cell, sh = liftat(t, .25f);
        if (sh < 0 || w.lift[sh].dir || s_call[sh]) continue;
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
    memset(in, 0, sizeof in);                                   /* the last replay may have left the stick pushed */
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
    for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i]; if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && !iskey(w.L.c3[i] & 255)) w.L.c[i] &= ~C_AUX; if ((v & C_AUX) && !AUXT(v) && hatches(&w.L)) w.L.c[i] |= 1u << 28; }      /* only what opens something counts; eggs have been shot */
    sim(60); shortcuts();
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
static int s_trace[6000], s_ntrace = -1;                         /* WEG=1: every cell of the replay, one after the other (tools/kartenbogen.py) */
static void stepf(void)
{
    sim(1); s_clock += 1 / 60.f;
    if (s_ntrace >= 0 && s_ntrace < 6000) { const int c = nodecell(); if (!s_ntrace || s_trace[s_ntrace - 1] != c) s_trace[s_ntrace++] = c; }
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
static void press_(int d, bool pull);
static bool callit(int q, int from)                              /* a lift that stands at the other end: press the button for it on this floor, as the search takes for granted (s_call), and come back */
{
    for (int i = Z(from) * AREA; i < (Z(from) + 1) * AREA; i++) {
        const uint32_t v = w.L.c[i]; if (blk(v) || !(v & C_PANEL) || !PANELT(v)) continue; const uint8_t *b = w.L.buttons[VARIANT(v)]; bool on = false;
        for (int o = 0; o < 2; o++) on |= b[1 + o] >= 9 && b[1 + o] <= 12 && b[1 + o] != 11 && (b[4 + o * 4] << 24 | b[5 + o * 4] << 16 | b[6 + o * 4] << 8 | b[7 + o * 4]) == 9294 + q * 10;
        for (int d = 0; d < 4 && on; d++) {
            const int x = X(i) - DX[d], y = Y(i) - DY[d], k = idx3(x, y, Z(i)); if (!in3(x, y, Z(i)) || kindof(x, y, Z(i)) || shaft(k) >= 0 || (k != nodecell() && !walkto(k, 30))) continue;
            press_(d, false); return nodecell() == from || walkto(from, 60);
        }
    }
    return false;
}
static bool enterlift(int cell, int from)                        /* waits beside the shaft until the platform is there, then goes in */
{
    int q = shaft(cell); Char *c = &w.ch[0];
    if (nodecell() != from && platform() < 0 && !walkto(from, 90)) return false;
    int calls = 0;
    for (float t = 0; t < 70; t += 1 / 60.f) {
        const Lift *l = &w.lift[q]; float dz = l->z - c->z;
        memset(in, 0, sizeof in);
        if (platform() == q) return true;
        if (s_call[q] && !l->dir && fabsf(l->z - Z(from)) > .1f && calls < 3 && platform() < 0) { calls++; if (!callit(q, from)) calls = 3; continue; }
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
    static int st[3000]; int n = 0; s_clock = 0; *s_why = 0; s_ntrace = getenv("WEG") ? 0 : -1;
    for (int k = end; k >= 0 && nd[k].parent >= 0 && n < 3000; k = nd[k].parent) st[n++] = k;
    unpack(&nd[0]); s_dirty = true; w.msgt = 0; s_cur = NULL;
    for (int i = 0; i < CELLS && s_easy; i++) if (iskey(s0.c3[i] & 255) && (s0.c[i] & C_AUX) && !(w.L.c[i] & C_AUX)) {        /* the search has them in its pocket from the first moment on: back to where they lie */
        for (int b = 0; b < BAG; b++) if (w.ch[0].bag[b].id == (int)(s0.c3[i] & 255)) { memset(&w.ch[0].bag[b], 0, sizeof(Slot)); break; }
        w.L.c[i] = s0.c[i]; w.L.c3[i] = s0.c3[i]; }
    for (int j = n - 1; j >= 0; j--) {
        static Save keep; (void)keep; static World kw; kw = w; s_cur = NULL; unpack(&nd[st[j]]); int goal = nodecell(), bl[32]; bool dl[32]; for (int e = 0; e < 32; e++) bl[e] = w.L.blocks[e].cell, dl[e] = w.door[e].locked; w = kw; s_cur = NULL; s_alt = -1;
        Act a = nd[st[j]].act; Char *c = &w.ch[0]; bool ok = true; const int d = a.d & 3;
        for (int k = 0; k < CELLS; k++) if ((w.L.c[k] & C_AUX) && AUXT(w.L.c[k]) >= 2 && AUXT(w.L.c[k]) <= 6 && iskey(w.L.c3[k] & 255)) { int at = nodecell(); flood(at); int by = -1; for (int q = 0; q < s_n; q++) if (s_dist[s_list[q]] == 0 && (s_list[q] == k || (Z(k) == Z(s_list[q]) && abs(X(k) - X(s_list[q])) + abs(Y(k) - Y(s_list[q])) == 1)) && (by < 0 || s_step[s_list[q]] < s_step[by])) by = s_list[q];
            if (by < 0) continue;                                /* things in reach: picking up has its own test; on the maps of the builder somebody walks there */
            if (s_easy && platform() < 0 && !oddpos(at) && !walkto(by, 120)) { printf("  Nachspielen: Schluessel %d,%d,%d nicht zu erlaufen: %s\n", X(k), Y(k), Z(k), s_why); return false; }
            grab(k); }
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
    if (s_ntrace >= 0) { printf("Weg:"); for (int k = 0; k < s_ntrace; k++) printf(" %d,%d,%d", X(s_trace[k]), Y(s_trace[k]), Z(s_trace[k])); putchar('\n'); }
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
/* ---- map files, and "siegel": is every lock needed? ----
 * loeser <data> datei <x.map> ...                 solves and replays files (drafts); a number = a map of the original
 * loeser <data> siegel <code | x.map | number> ... or  siegel zufall <n> [from]
 *   Takes one lock after the other out of the map for good (the key is gone, the button or floor switch does nothing) and looks for a way out again,
 *   once as in the original and once with swimming and pulling up, which only this port allows. Locks = keys that a door asks for, dissolver and bridge
 *   items, buttons and floor switches that move walls, floors, doors or fields. Call buttons of lifts are not locks. */
static uint8_t s_mapbuf[GEN_SIZE], s_mapsav[GEN_SIZE];
static bool loadmap(const char *name, char lab[24])
{
    GenSet g; const uint8_t *m = NULL; static Blob b; FILE *f;
    snprintf(lab, 24, "%s", strlen(name) > 22 ? name + strlen(name) - 22 : name);
    if (name[0] >= '0' && name[0] <= '9' && strlen(name) <= 2) { char p[32]; snprintf(p, sizeof p, "Maps/%02d.map", atoi(name)); if (data_file(p, &b) && b.n >= GEN_SIZE) m = b.p; }
    else if (gen_decode(name, &g)) { if (gen_build(&g)) m = g_genmap; }
    else if ((f = fopen(name, "rb"))) { if (fread(s_mapsav, 1, GEN_SIZE, f) == GEN_SIZE) m = s_mapsav; fclose(f); }
    if (!m) { printf("%s: keine Karte\n", name); return false; }
    memmove(s_mapsav, m, GEN_SIZE); memcpy(s_mapbuf, s_mapsav, GEN_SIZE); g_genmap = s_mapbuf; data_extra(GEN_MAP);
    int n = strlen(name) <= 2 ? atoi(name) : 0; s_goalrings = n == 21 ? 4 : 0; s_needring = n == 4 || n == 11 || n == 17 || n == 18; s_easy = !n && !getenv("ALLES");
    return true;
}
enum { SHUT, WAYOUT, UNSURE };
static int attempt(int team, int blocks, int duo, int swim, int *end)       /* is there a way out with these means? */
{
    const int lim = getenv("LIM") ? atoi(getenv("LIM")) : 3000; int r = -1, v = s_verbose;
    s_team = team; s_duo = duo; s_swim = swim; s_verbose = 0;
    for (s_blocks = blocks && s_easy ? 2 : blocks; r < 0; s_blocks = 1) {
        for (s_strat = 0; s_strat < (getenv("ST") ? 1 : s_blocks == 2 ? 2 : 4) && r < 0; s_strat++) { r = solve(GEN_MAP, lim); if (r == -1) break; }
        if (s_blocks < 2 || r >= 0) break;
    }
    s_verbose = v; if (end) *end = r;
    return r >= 0 ? WAYOUT : r == -1 && nn < MAXNODE - 2000 ? SHUT : UNSURE;
}
static bool relaxed(bool swim);
static bool s_fixed;                                             /* relaxed(): nobody touches a block */
/* The series with fewer means ends only when every state has been seen or the limit is reached, which takes long where a block has to be moved. The proof that they cannot be enough takes
 * milliseconds: skip those. On the map of the builder or from a file only. */
static uint8_t s_shut[4];
static void proofs(void) { memset(s_shut, 0, sizeof s_shut); }
static bool skipped(const uint8_t *ph)
{
    const int k = ph[1] | ph[3] << 1; if (getenv("KREUZ") || getenv("ALLES")) return false;
    if (!s_shut[k]) { s_fixed = !ph[1]; s_shut[k] = relaxed(ph[3]) ? 1 : 2; s_fixed = false; }
    return s_shut[k] == 2;
}
static int solvefile(const char *lab)                            /* the same order as the series; >= 0 = end of the solution */
{
    static const uint8_t PH[8][4] = { {0,0,0,0}, {1,0,0,0}, {0,1,0,0}, {1,1,0,0}, {0,0,1,0}, {0,1,1,0}, {0,1,0,1}, {0,1,1,1} }; int r = -1, k = SHUT; proofs();
    for (int ph = getenv("PH") ? atoi(getenv("PH")) : 0; ph < (getenv("BIS") ? atoi(getenv("BIS")) : 8) && r < 0; ph++) if (!skipped(PH[ph])) k = attempt(PH[ph][0], PH[ph][1], PH[ph][2], PH[ph][3], &r);
    printf("%s: %s", lab, r >= 0 ? "geloest" : k == SHUT ? "KEINE LOESUNG" : "Grenze erreicht");
    if (r >= 0) printf(", %d Schritte%s%s%s%s", nd[r].depth, s_duo ? " mit zwei Figuren" : "", s_swim ? " NUR SCHWIMMEND" : "", s_blocks ? " mit Kisten" : "", s_team ? " mit Mitstreitern auf Schaltern" : "");
    putchar('\n');
    return r;
}
/* A proof that something is shut needs no search: what has been opened stays open, a floor that can be there and can be gone is both at once, blocks lie
 * wherever they could be pushed, lifts are on every level. Whoever does not get out with all that does not get out at all; the other way round it says nothing. */
static bool s_all; static uint8_t s_reached[CELLS];              /* relaxed(): do not stop at the exit, keep what has been reached */
static uint8_t s_opt[CELLS];                                     /* 1 = there may be something to stand on, 2 = the floor may be gone */
static bool relaxed(bool swim)
{
    static uint8_t in_[CELLS], box[CELLS], done[32]; static int q[CELLS], start[4]; bool key[256] = { false }, bridge = false, out = false; int ns = 0;
    s_team = s_blocks = s_duo = 0; s_swim = swim; s_strat = 0; solve(GEN_MAP, 0); unpack(&nd[0]); s_dirty = true;
    memset(s_opt, 0, sizeof s_opt); memset(done, 0, sizeof done); memset(box, 0, sizeof box);
    for (int k = 0; k < BAG; k++) key[w.ch[0].bag[k].id] = true; key[0] = false;          /* what lay within reach has been picked up already */
    for (int k = 0; k < 4; k++) start[ns++] = idx3(w.L.start[k][0], w.L.start[k][1], w.L.start[k][2]);
    for (int l = 0; l < 32; l++) if (w.lift[l].on) for (int z = w.lift[l].lo; z <= w.lift[l].hi; z++) { const int i = idx3(w.lift[l].x, w.lift[l].y, z); s_opt[i] |= 3; if (blk(w.L.c[i]) == B_PIPE) w.L.c[i] &= ~(C_BLOCK | C_OPAQUE); }      /* its piston is no obstacle: it goes down with it */
    for (;;) {
        bool more = false; int h = 0, t = 0; memset(in_, 0, sizeof in_);
        #define GET(I) do { int i_ = (I); if (i_ >= 0 && !in_[i_]) { in_[i_] = 1; q[t++] = i_; } } while (0)
        for (int k = 0; k < ns; k++) GET(start[k]);
        while (h < t) {
            const int i = q[h++], x = X(i), y = Y(i), z = Z(i); const uint32_t a = w.L.c[i];
            if (blk(a) == B_EXIT) { out = true; if (!s_all) return true; continue; }
            if (blk(a) == B_TELEPORT) GET((int)(w.L.c3[i] & 0xFFFF) >> 2);
            int sh = shaft(i); if (sh >= 0) for (int k = w.lift[sh].lo; k <= w.lift[sh].hi; k++) GET(idx3(x, y, k));
            if (swim && (a & C_WATER)) { if (WATERT(a) == 3 && z + 1 < MH && kindof(x, y, z + 1) >= 0) GET(i + AREA); if (z && kindof(x, y, z - 1) >= 0) GET(i - AREA); }
            for (int d = -1; d < 4; d++) {
                const int A = d < 0 ? x : x + DX[d], B = d < 0 ? y : y + DY[d]; if (!in3(A, B, z)) continue;
                if (d >= 0) {
                    if (stair(a) && (int)AUXT(a) - 8 == d && blk(cellat(&w, A, B, z)) == 16 + d && z + 1 < MH && kindof(A, B, z + 1) >= 0) GET(idx3(A, B, z + 1));
                    if (z > 0 && blk(cellat(&w, x, y, z - 1)) == 16 + ((d + 2) & 3)) { uint32_t l = cellat(&w, A, B, z - 1); if ((l & C_AUX) && AUXT(l) == 8u + ((d + 2) & 3) && kindof(A, B, z - 1) >= 0) GET(idx3(A, B, z - 1)); }
                    if (swim && (a & C_WATER) && WATERT(a) == 3 && z + 1 < MH && kindof(x, y, z + 1) >= 0 && kindof(A, B, z + 1) >= 0) GET(idx3(A, B, z + 1));
                }
                int air = 0; bool wet = false;
                for (int k = z; k >= 0; k--) {                   /* into the cell and down; d = -1: the floor under the feet goes away */
                    if (kindof(A, B, k) < 0) break;
                    const int c = idx3(A, B, k); const uint32_t v = w.L.c[c];
                    if ((v & C_WATER) && WATERT(v) >= 1) wet = true; else if (k < z) air++;
                    if (air > 3 && !wet) break;
                    const bool st = held(A, B, k); if (st || (s_opt[c] & 1) || bridge || blk(v) == B_TELEPORT || blk(v) == B_EXIT) GET(c);
                    if (st && !(s_opt[c] & 2)) break;
                }
            }
        }
        /* what has come within reach by now */
        #define OPEN(I) do { int i_ = (I); if (blk(w.L.c[i_]) != B_NONE) { w.L.c[i_] &= ~(C_BLOCK | C_OPAQUE); if (i_ + AREA < CELLS) s_opt[i_ + AREA] |= 3; more = true; } } while (0)
        for (int e = 0; e < t; e++) for (int d = -1; d < 4; d++) {
            const int i = q[e], x = X(i) + (d < 0 ? 0 : DX[d]), y = Y(i) + (d < 0 ? 0 : DY[d]); if (!in3(x, y, Z(i))) continue;
            const int c = idx3(x, y, Z(i)); const uint32_t v = w.L.c[c]; int b = -1;
            if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && !key[w.L.c3[c] & 255]) { key[w.L.c3[c] & 255] = true; more = true; }
            if (d >= 0 && blk(v) == 0 && (v & C_PANEL) && PANELT(v)) b = VARIANT(v); if (d < 0 && c >= AREA && (v & M_FLOOR) == (C_FLOOR | 1u << 9)) b = VARIANT(w.L.c[c - AREA]);
            if (d >= 0 && !s_fixed && (v & C_MOVES) && blk(v) >= 0 && !box[c]) {       /* a block: everywhere it could be pushed to there may be something to stand on */
                static int bq[CELLS]; static uint8_t been[CELLS]; int bh = 0, bt = 0; memset(been, 0, sizeof been); box[c] = 1; OPEN(c); w.L.c[c] &= ~C_MOVES; been[c] = 1; bq[bt++] = c;
                while (bh < bt) { int g = bq[bh++]; if (g + AREA < CELLS && !(s_opt[g + AREA] & 1)) { s_opt[g + AREA] |= 3; more = true; } for (int f = 0; f < 5; f++) { int p = X(g) + (f < 4 ? DX[f] : 0), r = Y(g) + (f < 4 ? DY[f] : 0), z = Z(g) - (f == 4); if (!in3(p, r, z)) continue; int n = idx3(p, r, z); if (!been[n] && (kindof(p, r, z) >= 0 || (w.L.c[n] & C_MOVES))) { been[n] = 1; bq[bt++] = n; } } }
            }
            if (b >= 0 && !done[b]) {
                const uint8_t *s = w.L.buttons[b]; done[b] = 1; more = true;
                for (int o = 0; o < 2 && s[0]; o++) {
                    const uint32_t v = (uint32_t)s[4 + o * 4] << 24 | s[5 + o * 4] << 16 | s[6 + o * 4] << 8 | s[7 + o * 4]; const int act = s[1 + o], g = (int)(v - 27936) / 4;
                    if (act >= 1 && act <= 6 && v >= 27936 && g < CELLS) { if (act <= 3) { s_opt[g] |= act == 1 ? 1 : act == 2 ? 2 : 3; } else { if (g + AREA < CELLS) s_opt[g + AREA] |= 3; if (act > 4) OPEN(g); } }
                    if (act >= 14 && act <= 18 && v >= 9616 && v < 10000) { Door *p = &w.door[(v - 9616) / 12]; p->locked = false; p->remote = false; w.anim[p->cell][0] = 255; }
                }
            }
        }
        for (int k = 0; k < 32; k++) if (w.door[k].on && w.door[k].key && w.door[k].locked && key[w.door[k].key & 255]) { w.door[k].locked = false; if (!w.door[k].remote) w.anim[w.door[k].cell][0] = 255; more = true; }
        if (key[91]) for (int i = 0; i < CELLS; i++) if (blk(w.L.c[i]) == B_REPEL) OPEN(i);
        if (key[92] && !bridge) bridge = more = true;
        for (int i = AREA; i < CELLS; i++) if ((s_opt[i] & 2) && (w.L.c[i] & C_FLOOR) && FLOORT(w.L.c[i]) == 0) { w.L.c[i] &= ~C_FLOOR; s_opt[i] |= 1; more = true; }       /* the kind of floor that can vanish must not stop a swimmer either */
        if (!more) { memcpy(s_reached, in_, sizeof s_reached); return out; }
    }
}
typedef struct { int kind, id, cell; } Lock;                     /* kind 0 key, 1 button, 2 floor switch */
static int targets(const Lock *l, int out[8])                    /* what this solution opens: doors, walls, plates of a bridge */
{
    int n = 0; if (!l->kind) { for (int k = 0; k < 32 && n < 8; k++) if (w.door[k].on && w.door[k].key == l->id) out[n++] = w.door[k].cell; return n; }
    const uint8_t *b = w.L.buttons[l->id];
    for (int o = 0; o < 2; o++) { const uint32_t v = (uint32_t)b[4 + o * 4] << 24 | b[5 + o * 4] << 16 | b[6 + o * 4] << 8 | b[7 + o * 4]; const int act = b[1 + o]; if (o && v == ((uint32_t)b[4] << 24 | b[5] << 16 | b[6] << 8 | b[7])) break; if (act >= 1 && act <= 6 && v >= 27936 && (v - 27936) / 4 < CELLS) out[n++] = (int)(v - 27936) / 4; else if (act >= 14 && act <= 18 && v >= 9616 && v < 10000) out[n++] = w.door[(v - 9616) / 12].cell; }
    return n;
}
/* A lock without which there is a way out is a fault, unless something lies behind it (a treasure) or it is a short cut: a switch right beside its own door, on the side one comes to by another way.
 * All this is read from the finished map; what the builder calls a lock does not matter. */
static int s_sum[6];                                             /* of the whole run: locks, needed, treasures, short cuts, got around, unclear */
static int seals(const char *lab)                                /* number of faults */
{
    Lock lk[96]; int n = 0, bad = 0, need = 0, side = 0, cut = 0, round_ = 0, open_ = 0; bool blocks = false; static uint8_t full[CELLS], aux[CELLS];
    memcpy(s_mapbuf, s_mapsav, GEN_SIZE); g_genmap = s_mapbuf;
    int r = solvefile(lab);
    if (r < 0) return 1;
    const bool wet = s_swim; bad += wet; if (wet) printf("%s: NUR SCHWIMMEND zu loesen\n", lab);
    if (getenv("KREUZ")) { s_fixed = !s_blocks; const bool can = relaxed(wet); s_fixed = false; if (!can) { bad++; printf("  %s: WIDERSPRUCH: geloest, der Beweis sagt aber unmoeglich\n", lab); } }
    world_load(&w, GEN_MAP);
    bool have[256] = { false }; for (int i = 0; i < CELLS; i++) { uint32_t v = w.L.c[i]; const bool box = (v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6; aux[i] = box ? 1 : (v & C_AUX) && AUXT(v) <= 1 ? 2 : 0; if (box) have[w.L.c3[i] & 255] = true; blocks |= (v & C_MOVES) != 0; }
    for (int id = 1; id < 256; id++) if (have[id]) { bool asked = id == 91 || id == 92; for (int k = 0; k < 32; k++) asked |= w.door[k].on && w.door[k].locked && w.door[k].key == id; if (!asked && id >= 70 && id <= 76) { printf("  %s: Schluessel %d: KEINE TUER fragt nach ihm\n", lab, id); bad++; } if (asked && n < 90) lk[n++] = (Lock){ 0, id, 0 }; }
    for (int i = 0; i < CELLS && n < 90; i++) {
        uint32_t v = w.L.c[i]; const bool bt = blk(v) == 0 && (v & C_PANEL) && PANELT(v), fs = i >= AREA && (v & M_FLOOR) == (C_FLOOR | 1u << 9); if (!bt && !fs) continue;
        const int k = VARIANT(bt ? v : w.L.c[i - AREA]); const uint8_t *b = w.L.buttons[k]; bool does = false, dup = false;
        for (int o = 1; o < 3; o++) does |= (b[o] >= 1 && b[o] <= 6) || (b[o] >= 14 && b[o] <= 18);
        for (int q = 0; q < n; q++) if (lk[q].kind && lk[q].id == k) dup = true;
        if (does && !dup) lk[n++] = (Lock){ bt ? 1 : 2, k, i };
    }
    for (int k = 0; k < 32; k++) if (w.door[k].on && w.door[k].locked && w.door[k].key != 255 && !have[w.door[k].key & 255]) { printf("  %s: Tuer %d,%d,%d: KEIN SCHLUESSEL auf der Karte (%d)\n", lab, X(w.door[k].cell), Y(w.door[k].cell), Z(w.door[k].cell), w.door[k].key); bad++; }
    s_all = true; relaxed(wet); s_all = false; memcpy(full, s_reached, sizeof full);
    for (int q = 0; q < n; q++) {
        int tg[8], nt = (world_load(&w, GEN_MAP), targets(&lk[q], tg));
        memcpy(s_mapbuf, s_mapsav, GEN_SIZE);
        if (!lk[q].kind) { for (int i = 0; i < CELLS; i++) { uint8_t *c = s_mapbuf + 28478 + i * 4, *c3 = s_mapbuf + 114958 + i * 4; if ((c[3] & C_AUX) && (c[0] >> 4) >= 2 && (c[0] >> 4) <= 6 && c3[3] == lk[q].id) c[3] &= (uint8_t)~C_AUX, c3[3] = 0; } }
        else { uint8_t *b = s_mapbuf + 542 + 8398 + lk[q].id * 28; b[1] = b[2] = 0; }
        g_genmap = s_mapbuf;
        /* the freest player first: if everything has been tried and there is no way, the lesser ones have none either */
        const bool cross = getenv("KREUZ") != NULL;              /* the search has to agree with the proof */
        int all = !relaxed(true) ? SHUT : UNSURE, dry = !relaxed(false) ? SHUT : UNSURE; const int pa = all, pd = dry;
        if (dry == UNSURE || cross) { dry = attempt(1, 0, 0, 0, NULL); if (dry != WAYOUT && blocks) dry = attempt(0, 1, 0, 0, NULL) == WAYOUT ? WAYOUT : dry == SHUT ? SHUT : UNSURE; }
        if (all == UNSURE || cross) { all = dry == WAYOUT ? WAYOUT : attempt(1, 0, 0, 1, NULL); if (all != WAYOUT && blocks) all = attempt(0, 1, 0, 1, NULL) == WAYOUT ? WAYOUT : UNSURE; }
        if ((pa == SHUT && all == WAYOUT) || (pd == SHUT && dry == WAYOUT)) { printf("  WIDERSPRUCH bei Schloss %d: Beweis zu, Suche findet einen Weg\n", lk[q].id); bad++; } else { if (pa == SHUT) all = SHUT; if (pd == SHUT) dry = SHUT; }
        char t[120], res[160]; bool fault = false; const char *what = lk[q].kind == 0 ? "Schluessel" : lk[q].kind == 1 ? "Knopf" : "Bodenschalter";
        if (lk[q].kind) snprintf(t, sizeof t, "%s %d,%d,%d", what, X(lk[q].cell), Y(lk[q].cell), Z(lk[q].cell)); else snprintf(t, sizeof t, "%s %d", what, lk[q].id);
        if (nt) snprintf(t + strlen(t), 40, " fuer %d,%d,%d", X(tg[0]), Y(tg[0]), Z(tg[0]));
        if (all == SHUT) { snprintf(res, sizeof res, "noetig: ohne ihn kein Weg zum Ausgang"); need++; }
        else if (all == UNSURE && dry != WAYOUT) { snprintf(res, sizeof res, "UNKLAR: Grenze erreicht"); open_++; }
        else if (dry == WAYOUT || wet) {
            int cells = 0, things = 0; bool near = false, shut = true; s_all = true; relaxed(wet); s_all = false;
            for (int i = 0; i < CELLS; i++) if (full[i] && !s_reached[i]) { bool own = false; for (int k = 0; k < nt; k++) own |= i == tg[k] || i == tg[k] + AREA; if (own) continue; cells++; bool by = aux[i] == 1; for (int d = 0; d < 4; d++) { int x = X(i) + DX[d], y = Y(i) + DY[d]; by |= in3(x, y, Z(i)) && !full[idx3(x, y, Z(i))] && aux[idx3(x, y, Z(i))] == 1; } things += by; }
            for (int k = 0; k < nt && lk[q].kind; k++) near |= abs(X(tg[k]) - X(lk[q].cell)) + abs(Y(tg[k]) - Y(lk[q].cell)) <= 4 && abs(Z(tg[k]) - Z(lk[q].cell)) < 2;
            for (int k = 0; k < nt && lk[q].kind; k++) shut &= !s_reached[tg[k]];        /* reached although nobody has opened it: it was never shut */
            if (things) { snprintf(res, sizeof res, "Schatz: dahinter %d Felder mit %d Behaeltern", cells, things); side++; }
            else if (near && shut) { snprintf(res, sizeof res, "Abkuerzung: der Schalter liegt neben seiner Tuer"); cut++; }
            else { fault = true; round_++; if (cells) snprintf(res, sizeof res, "UNNUETZ: dahinter %d Felder ohne Behaelter, der Ausgang geht auch so", cells); else snprintf(res, sizeof res, "UMGANGEN: alles dahinter ist auch ohne ihn zu erreichen"); }
        }
        else { snprintf(res, sizeof res, "SCHWIMMEND UMGANGEN%s", dry == SHUT ? ": ohne Schwimmen noetig" : ", ohne Schwimmen unklar"); fault = true; round_++; }
        bad += fault; if (fault || s_verbose || all == UNSURE) printf("  %s: %s: %s\n", lab, t, res);
    }
    memcpy(s_mapbuf, s_mapsav, GEN_SIZE); g_genmap = s_mapbuf;
    if (n && !need && !open_) { printf("  %s: KEIN SCHLOSS NOETIG auf dem Weg zum Ausgang\n", lab); bad++; } else if (!n) { printf("  %s: KEIN SCHLOSS auf der ganzen Karte\n", lab); bad++; }
    printf("%s: %d Schloesser, %d noetig, %d Schatz, %d Abkuerzung, %d umgangen, %d unklar%s\n", lab, n, need, side, cut, round_, open_, bad ? "  FEHLER" : "");
    const int v[6] = { n, need, side, cut, round_, open_ }; for (int k = 0; k < 6; k++) s_sum[k] += v[k];
    return bad;
}
/* Does the test notice a spoilt map? One lock that is needed is opened by hand, or a way is knocked round it: each time there has to be one more fault. */
static int sealprobe(const char *code)
{
    char lab[24]; int missed = 0; static uint8_t good[GEN_SIZE]; if (!loadmap(code, lab)) return 1;
    memcpy(good, s_mapsav, GEN_SIZE); const int b0 = seals(lab);
    if (b0) { printf("%s: hat selbst schon %d Fehler, taugt nicht zur Gegenprobe\n", lab, b0); return 1; }
    for (int k = 0; k < 64; k++) {
        world_load(&w, GEN_MAP); char what[80] = ""; memcpy(s_mapsav, good, GEN_SIZE);
        if (k < 32 && w.door[k].on && w.door[k].locked && w.door[k].key != 255) { s_mapsav[542 + 9616 + k * 12 + 3] = 0; snprintf(what, sizeof what, "Tuer %d,%d,%d aufgeschlossen", X(w.door[k].cell), Y(w.door[k].cell), Z(w.door[k].cell)); }
        else if (k < 32 && w.door[k].on && w.door[k].remote) { uint8_t *d = s_mapsav + 542 + 9616 + k * 12; d[8] = 0x12; d[11] = 0; snprintf(what, sizeof what, "Tuer %d,%d,%d geht von Hand auf", X(w.door[k].cell), Y(w.door[k].cell), Z(w.door[k].cell)); }
        else if (k >= 32) {
            const Lock l = { 1, k - 32, 0 }; int tg[8]; const int nt = targets(&l, tg); bool wall = nt == 1 && blk(w.L.c[tg[0]]) == 0;
            for (int o = 0; o < 2 && wall; o++) { const uint8_t *b = w.L.buttons[k - 32]; wall = b[1 + o] < 7; }
            if (wall) { uint8_t *c = s_mapsav + 28478 + tg[0] * 4; uint32_t v = w.L.c[tg[0]]; v &= ~(M_BLOCK | C_OPAQUE); v |= C_FLOOR; c[0] = v >> 24; c[1] = v >> 16; c[2] = v >> 8; c[3] = v; snprintf(what, sizeof what, "Wand %d,%d,%d fehlt schon", X(tg[0]), Y(tg[0]), Z(tg[0])); }
        }
        if (!*what) continue;
        memcpy(s_mapbuf, s_mapsav, GEN_SIZE); g_genmap = s_mapbuf; const int b = seals(lab); missed += b < 1; printf("Gegenprobe %s: %s: %s\n", lab, what, b < 1 ? "NICHT BEMERKT" : "bemerkt");
    }
    memcpy(s_mapsav, good, GEN_SIZE); return missed;
}
static int sealmode(int ac, char **av)
{
    if (ac > 4 && !strcmp(av[3], "kaputt")) { int m = 0; for (int i = 4; i < ac; i++) m += sealprobe(av[i]); printf("Gegenproben des Siegeltests, die nicht angeschlagen haben: %d\n", m); return m; }
    int bad = 0, maps = 0, faulty = 0; char lab[24];
    if (ac > 3 && !strcmp(av[3], "zufall")) {
        int n = ac > 4 ? atoi(av[4]) : 10, a = ac > 5 ? atoi(av[5]) : 0;
        for (int i = a; i < a + n; i++) { GenSet g; char code[GEN_CODE]; gen_sample(i, &g); gen_encode(&g, code); if (!loadmap(code, lab)) { bad++; continue; } int b = seals(lab); bad += b; faulty += b > 0; maps++; fflush(stdout); }
    } else for (int i = 3; i < ac; i++) if (strcmp(av[i], "v")) { if (!loadmap(av[i], lab)) { bad++; continue; } int b = seals(lab); bad += b; faulty += b > 0; maps++; fflush(stdout); }
    printf("Siegel: %d Karten, %d mit Fehlern; %d Schloesser: %d noetig, %d Schatz, %d Abkuerzung, %d umgangen, %d unklar\n", maps, faulty, s_sum[0], s_sum[1], s_sum[2], s_sum[3], s_sum[4], s_sum[5]);
    return bad;
}
int main(int ac, char **av)
{
    const int *l; int n, bad = 0;
    if (ac < 2 || !data_init(av[1])) { puts(g_err); return 1; }
    s_hn = 1 << 21; s_hash = calloc(s_hn, sizeof *s_hash);
    n = data_maps(&l); s_verbose = (ac > 3) + !!getenv("VIEL");
    if (ac > 3 && !strcmp(av[2], "siegel")) { s_verbose = getenv("VIEL") || !strcmp(av[ac - 1], "v"); return sealmode(ac, av); }
    if (ac > 3 && !strcmp(av[2], "datei")) { char lab[24]; s_verbose = !!getenv("VIEL"); for (int i = 3; i < ac; i++) { int r = loadmap(av[i], lab) ? solvefile(lab) : -1; if (r >= 0 && s_swim) bad++; if (r >= 0) { bool ok = replay(r); printf("%s: nachgespielt %s, %d:%02d Minuten\n", lab, ok ? "bis zum Ausgang" : "NICHT bis zum Ende", (int)s_clock / 60, (int)s_clock % 60); bad += !ok; if (s_verbose) way(r); } bad += r < 0; fflush(stdout); } return bad; }
    if (ac > 3 && !strcmp(av[2], "plan")) { s_verbose = ac > 4; return playplan(av[3]); }
    /* maps of the builder: loeser <data> code <code> [v], loeser <data> zufall <n> [from] (the maps of gentest viele) */
    static GenSet gs[20000]; int ng = 0, swum = 0; const bool gen = ac > 3 && (!strcmp(av[2], "code") || !strcmp(av[2], "zufall"));
    if (gen && !strcmp(av[2], "code")) { if (!gen_decode(av[3], &gs[0])) { printf("%s: kein gueltiger Code\n", av[3]); return 1; } ng = 1; s_verbose = ac > 4 || getenv("VIEL"); }
    if (gen && !strcmp(av[2], "zufall")) { int a = ac > 4 ? atoi(av[4]) : 0; ng = atoi(av[3]); if (ng > 20000) ng = 20000; for (int i = 0; i < ng; i++) gen_sample(a + i, &gs[i]); s_verbose = !!getenv("VIEL"); }
    for (int i = 0; i < (gen ? ng : n); i++) {
        int m = gen ? GEN_MAP : l[i]; char lab[24];
        if (gen) { gen_encode(&gs[i], lab); if (!gen_build(&gs[i])) { printf("%s: nicht gebaut: %s\n", lab, g_err); bad++; continue; } }
        else { snprintf(lab, sizeof lab, "Karte %02d", m); if (ac > 2 && atoi(av[2]) && atoi(av[2]) != m) continue; }
        s_goalrings = m == 21 ? 4 : 0; s_needring = m == 4 || m == 11 || m == 17 || m == 18;
        s_easy = gen && !getenv("ALLES"); if (gen) proofs();
        int r = -1, kd = SHUT; if (getenv("ZIEL")) { int x, y, z; if (sscanf(getenv("ZIEL"), "%d,%d,%d", &x, &y, &z) == 3) s_ziel = idx3(x, y, z); }
        for (int ph = getenv("PH") ? atoi(getenv("PH")) : 0; ph < (getenv("BIS") ? atoi(getenv("BIS")) : 8) && r < 0; ph++) { static const uint8_t PH[8][4] = { {0,0,0,0}, {1,0,0,0}, {0,1,0,0}, {1,1,0,0}, {0,0,1,0}, {0,1,1,0}, {0,1,0,1}, {0,1,1,1} }; if (gen) { if (!skipped(PH[ph])) kd = attempt(PH[ph][0], PH[ph][1], PH[ph][2], PH[ph][3], &r); continue; } s_team = PH[ph][0]; s_blocks = PH[ph][1]; s_duo = PH[ph][2]; s_swim = PH[ph][3]; for (s_strat = getenv("ST") ? atoi(getenv("ST")) : 0; s_strat < 4 && r < 0; s_strat++) { r = solve(m, getenv("LIM") ? atoi(getenv("LIM")) : 3000); if (r == -1 || getenv("ST")) break; } if (r < 0 && s_verbose) printf("  Karte %d ohne Loesung (Kisten %d, Team %d, zwei Figuren %d, schwimmen %d): %d Zustaende, %s\n", m, s_blocks, s_team, s_duo, s_swim, nn, r == -1 ? "alles probiert" : "Grenze erreicht"); if (r < 0 && s_verbose) { int mf = 0, mg = 0, mc = 0; for (int i = 0; i < nn; i++) { if (nd[i].fell > mf) mf = nd[i].fell; if (nd[i].got > mg) mg = nd[i].got; if (nd[i].cov > mc) mc = nd[i].cov; } if (getenv("BEST")) { int b = 0; for (int i = 0; i < nn; i++) if (atoi(getenv("BEST")) ? nd[i].got * 1000 + nd[i].cov > nd[b].got * 1000 + nd[b].cov : nd[i].fell * 100 - nd[i].depth > nd[b].fell * 100 - nd[b].depth) b = i; way(b); unpack(&nd[b]); for (int k = 0; k < 32; k++) if (w.L.blocks[k].cell) printf("      Kiste %d,%d,%d\n", X(w.L.blocks[k].cell), Y(w.L.blocks[k].cell), Z(w.L.blocks[k].cell)); } printf("    am weitesten: Kisten gefallen %d, Schluessel und Tueren %d, Felder %d\n", mf, mg, mc); } }
        int got = 0; for (int k = 0; k < CELLS; k++) got += seen[k];
        printf("%s: %s, %d Zustaende, %d Felder gesehen", lab, r >= 0 ? "geloest" : (gen ? kd == SHUT : r == -1) ? "KEINE LOESUNG" : "abgebrochen", nn, got);
        if (r >= 0) printf(", %d Schritte%s%s%s%s", nd[r].depth, s_duo ? " mit zwei Figuren" : "", s_swim ? " NUR SCHWIMMEND" : "", s_blocks ? " mit Kisten" : "", s_team ? " mit Mitstreitern auf Schaltern" : "");
        printf("\n"); bad += r < 0;
        if (getenv("PROBE")) { int x, y, z; sscanf(getenv("PROBE"), "%d,%d,%d", &x, &y, &z); probe(x, y, z); }
        if (gen && r >= 0 && s_swim) { bad++; swum++; }
        if (r >= 0) { bool ok = replay(r); printf("%s: nachgespielt %s, %d:%02d Minuten\n", lab, ok ? "bis zum Ausgang" : "NICHT bis zum Ende", (int)s_clock / 60, (int)s_clock % 60); bad += !ok; }
        if (s_verbose && r >= 0) way(r); else if (s_verbose) { report(); for (int k = 4; k < ac; k++) planof(atoi(av[k])); }
        fflush(stdout);
    }
    printf("ungeloest: %d%s\n", bad, swum ? " (darunter nur schwimmend geloest)" : "");
    return bad;
}
