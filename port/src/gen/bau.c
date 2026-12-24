/* The building kit of the map builder. What it offers and how a place uses it: bau.h. Part of gen.c (one translation unit).
 * The places draw straight into C1..C3, the three layers of the original format; everything that has a table in the original (doors, switches, lifts, crates)
 * is kept in lists of its own until the map is turned and written. The rules of movement in the check are those of world.c and block.c. */
#include "bau.h"

/* ================================================================ state of one attempt */
static uint32_t C1[CELLS], C2[CELLS], C3[CELLS];
enum { F_IN = 1, F_SKY = 2, F_KEEP = 4, F_FIX = 8, F_HOLLOW = 16, F_TAKEN = 32, F_SHUT = 64 };      /* needs a roof; never gets one; stays empty; part of a device; meant to be closed; something stands here; lies behind a lock */
static uint8_t s_fl[CELLS], s_sg[CELLS], s_lk[CELLS], s_ow[CELLS], s_lf[CELLS];         /* flags, sign, lock + 1, one way door: direction + 1, lift + 1 */
static uint8_t s_rm[CELLS];                                                             /* room, 0 = none */
static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
static Rng s_rng;
static bool s_gate; static int s_misfit;                                                /* gen_build(): has the map to keep to the figures of the plan? by how much this one does not */
static const char *s_bad;                                                               /* the first call that could not be carried out */

typedef struct { int beat, task, grp, z, x0, y0, x1, y1, h, n, eggs, items, area, type; bool sky, way, alone, wet, start; int off; } Room;
typedef struct { const char *name; int fight, stock; } Beat;
typedef struct { int what, d, by, n, sol, key, sw, also, alsoc; int cell[2]; bool extra; } Lock;                /* sw: the switch that works it, also, alsoc: what else it sets off, where */
typedef struct { int x, y, z0, z1, d0, d1; } LiftT;
typedef struct { int cell, lock; bool remote; } DoorT;
typedef struct { int act[2], kind[2], arg[2]; } SwitchT;                                /* what happens when it goes in and when it comes out; kind: 0 cell, 1 lift, 2 door */
enum { BY_NONE, BY_KEY, BY_BUTTON, BY_PLATE, BY_CRATES };
enum { MAXROOM = 250, MAXLOCK = 12, MAXDEV = 32, MAXBEAT = 14 };
static Room s_room[MAXROOM + 1]; static int s_nroom, s_newest;
static Beat s_beat[MAXBEAT]; static int s_nbeat, s_now;
static Lock s_lock[MAXLOCK]; static int s_nlock, s_nkey;
static LiftT s_lift[MAXDEV]; static int s_nlift;
static DoorT s_door[MAXDEV]; static int s_ndoor;
static SwitchT s_sw[MAXDEV]; static int s_nsw;
static int s_crate[MAXDEV], s_ncrate, s_tele[MAXDEV][2], s_ntele;
static struct { int room, q; } s_flood[32]; static int s_nflood;
static struct { int under, sw; } s_plate[MAXDEV]; static struct { int cell, sw; } s_btn[MAXDEV * 4]; static int s_nplate, s_nbtn;
static struct { int cell, fight; } s_egg1[64]; static int s_negg1;
static int s_startc[4], s_startd, s_exitc, s_weak, s_strong, s_nstairs, s_neggs, s_nbox;

static int  b_rn(int n) { return rn(&s_rng, n); }
static int  b_span(int a, int b) { return a + b_rn(b - a + 1); }
static bool b_pct(int p) { return b_rn(100) < p; }
static void b_mix(int *v, int n) { for (int i = n - 1; i > 0; i--) { int j = b_rn(i + 1), t = v[i]; v[i] = v[j]; v[j] = t; } }
static int  b_by(int a, int b, int c, int v) { return v <= 0 ? a : v == 1 ? b : c; }

/* ================================================================ cells */
static int cx(int i) { return i % AREA % MW; }
static int cy(int i) { return i % AREA / MW; }
static int cz(int i) { return i / AREA; }
static int ci(int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < MW && y < MW && z < MH ? idx3(x, y, z) : -1; }
static char s_why[200];
static const char *whyat(const char *t, int i) { snprintf(s_why, sizeof s_why, "%s bei %d,%d,%d", t, cx(i), cy(i), cz(i)); return s_why; }
static void bad(const char *why) { if (!s_bad) s_bad = why; }
static void badat(const char *why, int i) { if (!s_bad) s_bad = i < 0 ? why : whyat(why, i); }
static int16_t s_next[CELLS + 1][4];                                                     /* the four neighbours of cell i - 1 on its level, -1 = edge of the map; b_reset() fills it in: this is asked millions of times */
static int stepc(int i, int d) { return s_next[i + 1][d & 3]; }
static int kind(int i) { return C1[i] & C_BLOCK ? (int)BLK(C1[i]) : -1; }
static int thing_(int i) { return C1[i] & C_AUX ? (int)AUXT(C1[i]) : -1; }
static bool hard(int i) { return i < 0 || kind(i) == B_WALL; }                          /* wall, rock or outside */
static bool airy(int i) { return i >= 0 && !(C1[i] & C_BLOCK); }
static bool wetc(int i) { return C1[i] & C_WATER; }
static bool carry1(int b) { return (b >= 0 && b <= 3) || b == 5 || b == 7 || (b >= 16 && b <= 21); }
static bool stands(int i) { return (C1[i] & C_FLOOR) || i < AREA || carry1(kind(i - AREA)); }
static bool stairlo(int i) { int a = thing_(i); return a >= 8 && a <= 11; }
static void wall_(int i) { if (s_fl[i] & F_FIX) return; C1[i] = C_BLOCK | C_OPAQUE; s_fl[i] = 0; s_rm[i] = 0; s_sg[i] = 0; }
static void uncover(int i)                                                              /* wall i goes away: whoever walked on it needs a plate now */
{
    const int u = i + AREA;
    if (u < CELLS && !(C1[u] & (C_BLOCK | C_FLOOR)) && (s_fl[u] & (F_IN | F_SKY))) C1[u] |= C_FLOOR;
    if (u < CELLS && kind(u) >= 16 && kind(u) <= 19) C1[u] |= C_FLOOR;                  /* the upper half of a stair shows a slab from below */
}
static void dig(int i)                                                                  /* a cell becomes free, with a roof if it was inside something */
{
    if (i < 0 || (s_fl[i] & F_FIX)) return;
    if (cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21 || cz(i) < 1 || cz(i) > 18) { if (hard(i)) badat("ausserhalb der Karte", i); return; }
    if (hard(i)) { uncover(i); C1[i] = 0; if (cz(i) < GROUND || hard(i + AREA) || (C1[i + AREA] & C_FLOOR)) s_fl[i] |= F_IN; }
}
static void closed(int i) { if (i >= 0 && !hard(i)) { if (s_fl[i] & F_FIX) badat("Mauer verstellt ein Bauteil", i); else wall_(i); } }
static void keepc(int i) { if (i >= 0) s_fl[i] |= F_KEEP; }

/* ================================================================ sites and symmetry */
typedef struct { int ax, bx, cx, ay, by, cy, t; bool m; } Img;                          /* x' = ax x + bx y + cx ...; directions: mirrored first, then t quarter turns */
typedef struct { int w, h, sym; Img at; } Site;
enum { MAXSITE = 7, MAXIMG = 32 };
static Site s_site[MAXSITE]; static int s_nsite;
static Img s_im[MAXIMG]; static int s_nim;
static Img over(Img o, Img i)                                                           /* first i, then o */
{
    Img r = { o.ax * i.ax + o.bx * i.ay, o.ax * i.bx + o.bx * i.by, o.ax * i.cx + o.bx * i.cy + o.cx,
              o.ay * i.ax + o.by * i.ay, o.ay * i.bx + o.by * i.by, o.ay * i.cx + o.by * i.cy + o.cy, 0, (bool)(i.m ^ o.m) };
    r.t = ((o.m ? -i.t : i.t) + o.t) & 3;
    return r;
}
static bool same(const Img *a, const Img *b) { return a->ax == b->ax && a->bx == b->bx && a->cx == b->cx && a->ay == b->ay && a->by == b->by && a->cy == b->cy; }
static void images(void)                                                                /* all the places where a point of the innermost site appears */
{
    static const Img ONE = { 1, 0, 0, 0, 1, 0, 0, false };
    s_im[0] = ONE; s_nim = 1;
    for (int k = s_nsite - 1; k >= 0; k--) {
        const Site *s = &s_site[k]; const int w = s->w - 1, h = s->h - 1; Img op[4] = { ONE, ONE, ONE, ONE }, out[MAXIMG]; int no = 1, n = 0;
        const Img X = { -1, 0, w, 0, 1, 0, 0, true }, Y = { 1, 0, 0, 0, -1, h, 2, true }, H = { -1, 0, w, 0, -1, h, 2, false };
        switch (s->sym) {
        case SYM_X: op[1] = X; no = 2; break;
        case SYM_Y: op[1] = Y; no = 2; break;
        case SYM_180: op[1] = H; no = 2; break;
        case SYM_XY: op[1] = X; op[2] = Y; op[3] = H; no = 4; break;
        case SYM_4: if (w != h) { bad("SYM_4 nur auf Quadraten"); break; } op[1] = (Img){ 0, -1, h, 1, 0, 0, 1, false }; op[2] = H; op[3] = (Img){ 0, 1, 0, -1, 0, w, 3, false }; no = 4; break;
        }
        for (int o = 0; o < no; o++) for (int i = 0; i < s_nim; i++) {
            Img r = over(s->at, over(op[o], s_im[i])); bool old = false;
            for (int q = 0; q < n; q++) old |= same(&out[q], &r);
            if (!old && n < MAXIMG) out[n++] = r;
        }
        memcpy(s_im, out, sizeof *out * (size_t)n); s_nim = n;
    }
}
static void b_site(int x, int y, int w, int h, int turn, bool mirror)
{
    Img a = { 1, 0, 0, 0, 1, 0, 0, false }; int H = h, W = w;
    if (s_nsite >= MAXSITE) { bad("zu viele Bauplaetze"); return; }
    if (mirror) a = (Img){ -1, 0, w - 1, 0, 1, 0, 0, true };
    for (int k = 0; k < (turn & 3); k++) { a = over((Img){ 0, -1, H - 1, 1, 0, 0, 1, false }, a); int t = W; W = H; H = t; }
    a.cx += x; a.cy += y;
    s_site[s_nsite++] = (Site){ w, h, SYM_NONE, a }; images();
}
static void b_end(void) { if (s_nsite > 1) { s_nsite--; images(); } else bad("b_end ohne b_site"); }
static void b_sym(int sym) { s_site[s_nsite - 1].sym = sym; images(); }
static int at(int k, int x, int y, int z) { const Img *m = &s_im[k]; return ci(m->ax * x + m->bx * y + m->cx, m->ay * x + m->by * y + m->cy, z); }
static bool rock(int k, int x, int y, int z) { const int i = at(k, x, y, z); return i >= 0 && hard(i) && !(s_fl[i] & F_FIX); }                  /* solid, and no device in it */
static int dirof(int k, int d) { const Img *m = &s_im[k]; return ((m->m ? 4 - d : d) + m->t) & 3; }
static int b_abs(int x, int y, int z) { return at(0, x, y, z); }
typedef struct { int x0, y0, x1, y1; } Box;
static Box boxof(int k, int x0, int y0, int x1, int y1)                                 /* corners in order, may lie outside the map */
{
    const Img *m = &s_im[k]; Box b = { m->ax * x0 + m->bx * y0 + m->cx, m->ay * x0 + m->by * y0 + m->cy, m->ax * x1 + m->bx * y1 + m->cx, m->ay * x1 + m->by * y1 + m->cy }; int t;
    if (b.x0 > b.x1) { t = b.x0; b.x0 = b.x1; b.x1 = t; }
    if (b.y0 > b.y1) { t = b.y0; b.y0 = b.y1; b.y1 = t; }
    return b;
}
#define EACH(x0, y0, x1, y1, z0, z1, i) \
    for (int k_ = 0; k_ < s_nim; k_++) for (int z_ = (z0); z_ <= (z1); z_++) for (int y_ = (y0); y_ <= (y1); y_++) for (int x_ = (x0), i; x_ <= (x1); x_++) if ((i = at(k_, x_, y_, z_)) >= 0)

/* ================================================================ questions */
static bool b_open(int x, int y, int z) { int i = b_abs(x, y, z); return i >= 0 && !(C1[i] & (C_BLOCK | C_OPAQUE)); }
static bool b_solid(int x, int y, int z) { return hard(b_abs(x, y, z)); }
static bool b_stand(int x, int y, int z) { return b_open(x, y, z) && stands(b_abs(x, y, z)); }
static int b_cells(void)
{
    int n = 0;
    for (int i = AREA; i < CELLS; i++) n += (s_rm[i] || (s_fl[i] & F_FIX)) && ((airy(i) && stands(i)) || kind(i) >= B_DOOR);
    return n;
}
/* open spaces: cells that belong to an open square of 2 x 2, joined; a tree or a pipe in it does not cut it. s_hall = number of the space, 0 = a way one cell wide */
static uint16_t s_hall[CELLS];
static int halls(void)                                                                  /* returns the size of the largest */
{
    static int q[AREA]; int num = 0, most = 0;
    memset(s_hall, 0, sizeof s_hall);
    #define WIDE_(j) ((s_rm[j] || (s_fl[j] & F_FIX)) && ((airy(j) && stands(j)) || kind(j) == B_PIPE || kind(j) == B_SCENERY || (C1[j] & C_MOVES)))
    #define PART 65535
    static uint8_t w[CELLS]; for (int i = AREA; i < CELLS; i++) w[i] = WIDE_(i);
    for (int z = 1; z < MH; z++) for (int y = 0; y < MW - 1; y++) for (int i = z * AREA + y * MW, e = i + MW - 1; i < e; i++) if (w[i] && w[i + 1] && w[i + MW] && w[i + MW + 1]) s_hall[i] = s_hall[i + 1] = s_hall[i + MW] = s_hall[i + MW + 1] = PART;
    for (int i = AREA; i < CELLS; i++) if (s_hall[i] == PART) {
        int h = 0, t = 0; s_hall[i] = (uint16_t)++num; q[t++] = i;
        while (h < t) { const int c = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(c, d); if (j >= 0 && s_hall[j] == PART) { s_hall[j] = (uint16_t)num; q[t++] = j; } } }
        if (t > most) most = t;
    }
    return most;
}
static int b_hall(void) { return halls(); }
static int b_narrow(void)
{
    int all = 0, thin = 0; halls();
    for (int i = AREA; i < CELLS; i++) if (WIDE_(i)) { all++; thin += !s_hall[i]; }
    return all ? thin * 100 / all : 0;
}
static int b_levels(void)
{
    int all = 0;
    for (int z = 1; z < MH; z++) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += (s_rm[i] || (s_fl[i] & F_FIX)) && airy(i) && stands(i); all += n >= 6; }
    return all;
}
static void b_range(int *lo, int *hi) { *lo = b_by(350, 550, 800, want.size); *hi = b_by(600, 900, 1300, want.size); }

/* ================================================================ masses and spaces */
static void b_fill(int x0, int y0, int x1, int y1, int z0, int z1) { EACH(x0, y0, x1, y1, z0, z1, i) wall_(i); }
static void b_clear(int x0, int y0, int x1, int y1, int z0, int z1)
{
    EACH(x0, y0, x1, y1, z0, z1, i) if (!(s_fl[i] & F_FIX)) { if (hard(i) && z_ < GROUND) dig(i); else if (z_ >= GROUND && !(s_fl[i] & F_IN)) s_fl[i] |= F_SKY; C1[i] = 0; s_sg[i] = 0; }
}
static void b_floor(int x0, int y0, int x1, int y1, int z) { EACH(x0, y0, x1, y1, z, z, i) if (!(C1[i] & C_BLOCK) && !(s_fl[i] & F_FIX)) C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR; }
static void b_stain(int x0, int y0, int x1, int y1, int z) { EACH(x0, y0, x1, y1, z, z, i) if (!(C1[i] & C_BLOCK) && !(s_fl[i] & F_FIX)) C1[i] |= C_FLOOR | 3u << 9; }
static int newroom(int z, int h, bool sky, bool way)
{
    if (s_nroom >= MAXROOM) { bad("zu viele Raeume"); return MAXROOM; }
    if (!s_nbeat) b_beat("", 0, 1);
    s_nroom++; s_room[s_nroom] = (Room){ .beat = s_now, .task = way ? T_WAY : T_NONE, .grp = s_nroom, .z = z, .h = h, .x0 = 99, .y0 = 99, .sky = sky, .way = way };
    return s_nroom;
}
static void roomcell(int r, int i, unsigned how)                                        /* cell i of the lowest or a higher level becomes part of room r */
{
    Room *q = &s_room[r]; const int x = cx(i), y = cy(i);
    if (x < 1 || y < 1 || x > 21 || y > 21 || cz(i) < 1 || cz(i) > 18) { badat("Raum ausserhalb der Karte", i); return; }
    if (x < q->x0) q->x0 = x;
    if (y < q->y0) q->y0 = y;
    if (x > q->x1) q->x1 = x;
    if (y > q->y1) q->y1 = y;
    if (s_fl[i] & F_FIX) { if (C1[i] & C_PANEL) badat("Knopf im Weg", i); else if (!s_rm[i] && !(C1[i] & C_BLOCK)) s_rm[i] = (uint8_t)r; return; }
    if (hard(i)) uncover(i);
    if (hard(i) || !(how & R_PLATE)) C1[i] = 0;
    s_rm[i] = (uint8_t)r; s_sg[i] = 0;
    s_fl[i] = (uint8_t)((s_fl[i] & F_KEEP) | (how & R_SKY ? F_SKY : F_IN));
    if (cz(i) == q->z && ((how & R_PLATE) || !stands(i))) C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR;
}
static int b_room(int x0, int y0, int x1, int y1, int z, int h, unsigned how)
{
    int first = 0; Box done[MAXIMG]; int num[MAXIMG], cut = how & R_ROUND ? (x1 - x0 < 6 || y1 - y0 < 6 ? 1 : 2) : 0;
    for (int k = 0; k < s_nim; k++) {
        Box b = boxof(k, x0, y0, x1, y1); int r = 0;
        for (int q = 0; q < k && !r; q++) if (b.x0 <= done[q].x1 && b.x1 >= done[q].x0 && b.y0 <= done[q].y1 && b.y1 >= done[q].y0) r = num[q];
        if (!r && (how & R_ADD) && s_newest) r = s_newest + k <= s_nroom && s_room[s_newest + k].grp == s_room[s_newest].grp ? s_newest + k : s_newest;
        if (!r) { r = newroom(z, h, how & R_SKY, false); if (first) s_room[r].grp = first; }
        if (!first) first = r;
        done[k] = b; num[k] = r;
        for (int l = 0; l < h; l++) for (int y = b.y0; y <= b.y1; y++) for (int x = b.x0; x <= b.x1; x++) {
            int ex = x - b.x0 < b.x1 - x ? x - b.x0 : b.x1 - x, ey = y - b.y0 < b.y1 - y ? y - b.y0 : b.y1 - y, i = ci(x, y, z + l);
            if (ex + ey < cut) continue;
            if (i < 0) { badat("Raum ausserhalb der Karte", i); continue; }
            roomcell(r, i, how);
        }
        if (how & R_WALLS) for (int l = 0; l < h; l++) for (int y = b.y0 - 1; y <= b.y1 + 1; y++) for (int x = b.x0 - 1; x <= b.x1 + 1; x++) {
            int i = ci(x, y, z + l);
            if (i >= 0 && !s_rm[i] && airy(i) && !(s_fl[i] & (F_FIX | F_KEEP))) wall_(i);
        }
    }
    s_newest = first;
    return first;
}
static int b_way(int x0, int y0, int x1, int y1, int z, unsigned how)
{
    int first = 0;
    for (int k = 0; k < s_nim; k++) {
        int r = 0, x = x0, y = y0;
        if ((how & R_ADD) && s_newest) r = first = s_newest + k <= s_nroom && s_room[s_newest + k].grp == s_room[s_newest].grp ? s_newest + k : s_newest;
        for (;;) {
            int i = at(k, x, y, z);
            if (i < 0) { bad("Weg ausserhalb der Karte"); break; }
            if (!s_rm[i]) { if (!r) { r = newroom(z, 1, how & R_SKY, true); if (first) s_room[r].grp = first; else first = r; } roomcell(r, i, how & ~(unsigned)R_ADD); }
            if (x == x1 && y == y1) break;
            if (x != x1) x += x1 > x ? 1 : -1; else y += y1 > y ? 1 : -1;
        }
    }
    if (how & R_ADD) return s_newest;
    if (first) s_newest = first;
    return first;
}
static bool backof(int i);
static bool shaftat(int i)                                                              /* rock that holds a lift: beside its shaft or below its lowest station */
{
    if (i + AREA < CELLS && s_lf[i + AREA] && !s_lf[i]) return true;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && s_lf[j]) return true; }
    return false;
}
static bool b_join(int x, int y, int z)                                                 /* the way from x, y through the rock to the nearest thing that is open and not connected with it yet; as straight as it gets, not along other rooms */
{
    static uint8_t mine[AREA]; static int dist[AREA * 4], from[AREA * 4], q[AREA * 64]; const int s = b_abs(x, y, z); int h = 0, t = 0, best = -1;
    if (s < AREA) { bad("b_join ausserhalb der Karte"); return false; }
    bool one = true, more = false, tied = false; for (int a = z * AREA; a < (z + 1) * AREA && s_rm[s]; a++) one &= a == s || s_rm[a] != s_rm[s];       /* only this cell so far: the foot of a stair or lift */
    dig(s); if (!stands(s)) C1[s] |= C_FLOOR;
    if (!s_rm[s]) roomcell(newroom(z, 1, false, true), s, R_PLATE);
    memset(mine, 0, sizeof mine); mine[s % AREA] = 1; q[t++] = s;
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !mine[j % AREA] && !hard(j)) { mine[j % AREA] = 1; q[t++] = j; } } }
    for (int k = 0; k < t; k++) tied |= s_rm[q[k]] && s_rm[q[k]] != s_rm[s] && stands(q[k]);
    if (one && tied) return true;                                                       /* it is connected already */
    for (int a = 0; a < AREA; a++) { const int i = z * AREA + a; more |= !mine[a] && s_rm[i] && airy(i) && stands(i) && !(s_fl[i] & (F_FIX | F_SHUT)); }
    if (!more) return tied;                                                             /* a part of several rooms, and nothing else on this level */
    for (int k = 0; k < AREA * 4; k++) dist[k] = 1 << 28;
    const int n = t; h = 0; t = 0;
    int first[AREA]; for (int k = 0; k < n; k++) first[k] = q[k];
    for (int k = 0; k < n; k++) for (int d = 0; d < 4; d++) if (stands(first[k]) && !(s_fl[first[k]] & F_FIX) && airy(first[k])) { dist[first[k] % AREA * 4 + d] = 0; from[first[k] % AREA * 4 + d] = -1; q[t++] = first[k] % AREA * 4 + d; }
    while (h < t) {
        const int st = q[h++], i = z * AREA + st / 4, d0 = st & 3;
        if (!mine[st / 4] && !hard(i)) continue;
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); if (j < 0 || mine[j % AREA] || cx(j) < 1 || cy(j) < 1 || cx(j) > 21 || cy(j) > 21) continue;
            const bool goal = !hard(j); int c = 2 + (d != d0 ? 3 : 0);
            if (goal ? !airy(j) || !stands(j) || (s_fl[j] & (F_FIX | F_SHUT)) || wetc(j) : (s_fl[j] & F_FIX) || backof(j) || shaftat(j) || (j >= AREA && (s_fl[j - AREA] & F_FIX) && !hard(j - AREA)) || s_sg[j] || (!hard(j + AREA) && !(C1[j + AREA] & C_FLOOR))) continue;
            if (!goal) for (int e = 0; e < 4; e++) { const int a = stepc(j, e); if (a >= 0 && a != i && !hard(a)) c += mine[a % AREA] ? 8 : 1; }
            const int nk = j % AREA * 4 + d;
            if (dist[st] + c >= dist[nk] || t >= AREA * 64) continue;
            dist[nk] = dist[st] + c; from[nk] = st; q[t++] = nk;
            if (goal && (best < 0 || dist[nk] < dist[best])) best = nk;
        }
    }
    if (best < 0) return false;
    int r = 0;
    for (int k = from[best]; k >= 0 && !mine[k / 4]; k = from[k]) { if (!r) r = newroom(z, 1, false, true); roomcell(r, z * AREA + k / 4, R_PLATE); }
    return true;
}
static void b_keep(int x, int y, int z) { EACH(x, y, x, y, z, z, i) keepc(i); }
static void b_shut(int x0, int y0, int x1, int y1, int z) { EACH(x0, y0, x1, y1, z, z, i) if (!hard(i)) s_fl[i] |= F_SHUT; }
static void b_hollow(int x0, int y0, int x1, int y1, int z0, int z1) { EACH(x0, y0, x1, y1, z0, z1, i) s_fl[i] |= F_HOLLOW; }

/* ================================================================ things that stand */
static void b_put(int x, int y, int z, int h, int what)
{
    if (what == P_STATUE) h = 1;
    for (int k = 0; k < s_nim; k++) for (int l = 0; l < h; l++) {
        const int i = at(k, x, y, z + l);
        if (i < 0 || (s_fl[i] & (F_FIX | F_KEEP)) || (C1[i] & (C_BLOCK | C_AUX))) break;      /* nothing on top of what cannot stand */
        if (what == P_STONE) { uint8_t f = s_fl[i]; wall_(i); s_fl[i] = f & F_IN; }
        else C1[i] = (C1[i] & (M_FLOOR | C_WATER | 3u << 17)) | C_BLOCK | (what == P_STATUE ? C_FLOOR | (uint32_t)B_SCENERY << 11 : what == P_PIPE ? (uint32_t)B_PIPE << 11 : (uint32_t)B_REPEL << 11);
    }
}
static int grid(int a, int b, int step, int *out)                                       /* positions from both ends towards the middle */
{
    int n = 0;
    for (int k = 0; a + k <= b - k; k += step) { if (a + k == b - k || b - a - 2 * k >= 2) { out[n++] = a + k; if (a + k != b - k) out[n++] = b - k; } }
    return n;
}
static void b_pillars(int x0, int y0, int x1, int y1, int z, int h, int step, int what)
{
    int gx[2 * MW], gy[2 * MW], nx = grid(x0, x1, step, gx), ny = grid(y0, y1, step, gy);
    for (int b = 0; b < ny; b++) for (int a = 0; a < nx; a++) b_put(gx[a], gy[b], z, h, what);
}
static void b_fence(int x0, int y0, int x1, int y1, int z, int h, int what)
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (x == x0 || x == x1 || y == y0 || y == y1) b_put(x, y, z, h, what);
}

/* ================================================================ water */
static uint32_t wetness(int q) { return C_WATER | (uint32_t)((q > 4 ? 4 : q) - 1) << 17; }
static int s_poolr, s_poolz, s_poolq;                                                    /* the pool made last: its first room, the floor at its edge, its depth */
static void poolcell(int r, int i, int q)                                               /* the floor cell i goes, water below it */
{
    const int deep = (q + 3) / 4;
    if (i < (deep + 1) * AREA) { bad("Becken ausserhalb der Karte"); return; }
    if (s_fl[i] & F_FIX) return;
    for (int l = 1; l <= deep; l++) { int j = i - l * AREA; if (s_fl[j] & F_FIX) continue; roomcell(r, j, R_SKY); C1[j] = wetness(q - 4 * (deep - l)); C1[j + AREA] &= ~M_FLOOR; }
    C1[i] &= ~M_FLOOR; s_fl[i] |= F_KEEP;
}
static int b_pool(int x0, int y0, int x1, int y1, int z, int q)
{
    const int deep = (q + 3) / 4; int first = 0;
    if (q < 1 || q > 12) { bad("Beckentiefe"); return 1; }
    for (int k = 0; k < s_nim; k++) {
        Box b = boxof(k, x0, y0, x1, y1); int r = newroom(z - deep, deep, true, false);
        if (first) s_room[r].grp = first; else first = r;
        s_room[r].wet = true;
        for (int y = b.y0; y <= b.y1; y++) for (int x = b.x0; x <= b.x1; x++) poolcell(r, ci(x, y, z), q);
    }
    s_newest = s_poolr = first; s_poolz = z; s_poolq = q;
    return first;
}
static void b_pooladd(int x0, int y0, int x1, int y1)
{
    if (!s_poolr) { bad("b_pooladd ohne b_pool"); return; }
    for (int k = 0; k < s_nim; k++) {
        const int r = s_poolr + k <= s_nroom && s_room[s_poolr + k].grp == s_poolr ? s_poolr + k : s_poolr; const Box b = boxof(k, x0, y0, x1, y1);
        for (int y = b.y0; y <= b.y1; y++) for (int x = b.x0; x <= b.x1; x++) { const int i = ci(x, y, s_poolz); if (i >= AREA && wetc(i - AREA) && !hard(i - AREA)) continue; poolcell(r, i, s_poolq); }      /* wet already: the first rectangle */
    }
}
static void b_flood(int room, int q)
{
    if (room < 1 || room > s_nroom || s_nflood > 24) { bad("b_flood"); return; }
    for (int r = room; r <= s_nroom && (r == room || s_room[r].grp == s_room[room].grp) && s_nflood < 32; r++) { s_flood[s_nflood].room = r; s_flood[s_nflood++].q = q; }
}
static bool floods(void)                                                                /* the water spreads over everything that is open on its level: stairs, niches, neighbours */
{
    static int q[AREA];
    for (int f = 0; f < s_nflood; f++) for (int l = 0; l * 4 < s_flood[f].q; l++) {
        const uint32_t w = wetness(s_flood[f].q - 4 * l); int h = 0, t = 0, z = s_room[s_flood[f].room].z + l;
        for (int i = z * AREA; i < (z + 1) * AREA; i++) if (s_rm[i] == s_flood[f].room && !hard(i) && !(C1[i] & C_WATER)) { C1[i] |= w; q[t++] = i; }
        while (h < t) { int i = q[h++]; for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j < 0 || hard(j) || (C1[j] & C_WATER) || kind(j) >= B_DOOR) continue; if (t >= AREA) FAIL("Flut"); C1[j] |= w; q[t++] = j; } }
    }
    return true;
}

/* ================================================================ stairs */
static void flight(int lo, int d)                                                       /* one level: lo = cell of the lower half */
{
    int up = stepc(lo, d);
    if (lo < AREA || up < 0 || cz(lo) > 17) { badat("Treppe ausserhalb der Karte", lo); return; }
    if (((s_fl[lo] | s_fl[up]) & F_FIX) || cx(up) < 1 || cy(up) < 1 || cx(up) > 21 || cy(up) > 21) { badat("Treppe trifft ein Bauteil", lo); return; }
    const uint32_t wlo = C1[lo] & (C_WATER | 3u << 17), wup = C1[up] & (C_WATER | 3u << 17);
    if (!stands(lo)) { if ((s_fl[lo - AREA] & F_FIX) || hard(lo)) C1[lo] |= C_FLOOR; else wall_(lo - AREA); }     /* in the open a block goes below; dug into rock above a hollow the stair has a plate and the hollow stays */
    dig(lo); dig(lo + AREA); dig(up + AREA);
    C1[lo] = (stands(lo) && carry1(kind(lo - AREA)) ? 0 : C_FLOOR) | C_AUX | (uint32_t)(8 + d) << 28 | (hard(lo) ? 0 : wlo);
    C1[up] = C_BLOCK | (uint32_t)(16 + d) << 11 | (wup & (hard(up) ? 0 : ~0u)) | (up >= AREA && airy(up - AREA) ? C_FLOOR : 0);
    C1[lo + AREA] &= ~M_FLOOR; C1[up + AREA] &= ~M_FLOOR;
    s_fl[lo] = (uint8_t)((s_fl[lo] & (F_IN | F_SKY)) | F_FIX | F_KEEP); s_fl[up] = F_FIX | F_KEEP; s_sg[up] = 0; s_rm[up] = 0;
    s_fl[lo + AREA] |= F_KEEP | F_FIX; s_fl[up + AREA] |= F_KEEP | F_FIX;
}
static void under(int i, int n)                                                         /* the open space below cell i, n levels at most, becomes stone: only down to the next floor, what lies below that is another room */
{
    for (; n > 0 && i >= AREA && !hard(i) && !(C1[i] & C_FLOOR); n--) { i -= AREA; if (!airy(i) || (s_fl[i] & F_FIX)) return; const uint32_t c = C1[i]; wall_(i); if (c & C_FLOOR) return; }
}
static void b_stairs(int x, int y, int z, int d, int n)
{
    for (int k = 0; k < s_nim; k++) {
        int e = dirof(k, d), i = at(k, x, y, z), foot = i < 0 ? -1 : stepc(i, (e + 2) & 3);
        if (i >= 0 && (thing_(i) == 8 + e)) continue;                                   /* two images in the same place */
        for (int f = 0; f < n; f++) {
            if (i < 0 || i >= CELLS - 2 * AREA) { badat("Treppe ausserhalb der Karte", i); break; }
            under(i, f); under(stepc(i, e), f);
            flight(i, e); s_nstairs++;
            i = stepc(i, e); if (i >= 0) i = stepc(i, e);
            if (i >= 0) i += AREA;
        }
        if (i >= 0 && i < CELLS) { dig(i); keepc(i); }
        if (foot >= 0) { dig(foot); keepc(foot); }
    }
}
static void b_steps(int x0, int y0, int x1, int y1, int z, int d, int n) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) b_stairs(x, y, z, d, n); }
static void b_poolsteps(int x, int y, int z, int d)
{
    int deep = 0, i = b_abs(x - DX[d], y - DY[d], z - 1);
    while (i >= AREA && (C1[i] & C_WATER)) { deep++; i -= AREA; }
    if (!deep) { bad("Beckentreppe ohne Becken"); return; }
    b_stairs(x - 2 * deep * DX[d], y - 2 * deep * DY[d], z - deep, d, deep);
}
static bool b_shore(int x, int y, int z)                                                /* steps from the bottom of a pool or a natural lake up to its edge */
{
    int n = 0, bx = 0, by = 0, bd = 0;
    for (int b = -7; b <= 7; b++) for (int a = -7; a <= 7; a++) for (int d = 0; d < 4; d++) {
        const int X = x + a, Y = y + b, e = b_abs(X, Y, z); int deep = 0; bool ok = e >= AREA && airy(e) && stands(e) && !(s_fl[e] & (F_FIX | F_TAKEN)) && !(C1[e] & (C_AUX | C_WATER));
        for (int i = b_abs(X - DX[d], Y - DY[d], z - 1); ok && i >= AREA && wetc(i); i -= AREA) deep++;
        ok = ok && deep;
        for (int q = 1; q <= 2 * deep + 1 && ok; q++) for (int l = 1; l <= deep && ok; l++) { const int i = b_abs(X - q * DX[d], Y - q * DY[d], z - l); ok = i >= AREA && wetc(i) && airy(i) && !(s_fl[i] & F_FIX); }
        if (ok && (want.safe ? !n : b_rn(n + 1) == 0)) { bx = X; by = Y; bd = d; }
        n += ok;
    }
    if (n) b_poolsteps(bx, by, z, bd);
    return n > 0;
}
static void b_spiral(int x, int y, int z, int n, int *tx, int *ty)
{
    static const int PX[8] = { 0, 1, 2, 2, 2, 1, 0, 0 }, PY[8] = { 0, 0, 0, 1, 2, 2, 2, 1 };
    for (int l = 0; l <= n; l++) for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) EACH(x + a, y + b, x + a, y + b, z + l, z + l, i) if (!(l == n && a == PX[n * 2 % 8] && b == PY[n * 2 % 8])) wall_(i);
    for (int f = 0; f < n; f++) for (int k = 0; k < s_nim; k++) {
        int i = at(k, x + PX[f * 2 % 8], y + PY[f * 2 % 8], z + f), e = dirof(k, (f + 1) & 3);
        if (i < 0) { bad("Wendeltreppe ausserhalb der Karte"); return; }
        if (thing_(i) == 8 + e) continue;
        flight(i, e); s_nstairs++;
    }
    *tx = x + PX[n * 2 % 8]; *ty = y + PY[n * 2 % 8];
    EACH(*tx, *ty, *tx, *ty, z + n, z + n, i) { dig(i); keepc(i); }
}

/* ================================================================ doors, lifts, teleporters */
static void neck(int i, int d, bool floor)                                              /* the opening i becomes the only way through: walls beside it and above it, free cells before and behind */
{
    const int f = stepc(i, d), b = stepc(i, (d + 2) & 3), l = stepc(i, (d + 3) & 3), r = stepc(i, (d + 1) & 3);
    if (f < 0 || b < 0 || l < 0 || r < 0 || i + AREA >= CELLS) { badat("Tuer am Kartenrand", i); return; }
    if (!hard(l) && !(s_fl[l] & (F_FIX | F_KEEP))) wall_(l);
    if (!hard(r) && !(s_fl[r] & (F_FIX | F_KEEP))) wall_(r);
    if (!hard(l) || !hard(r)) { badat("Tuer ohne Mauern daneben", i); return; }         /* what is kept free is not walled up */
    if (!hard(i + AREA) && !(s_fl[i + AREA] & F_FIX) && !(s_rm[i + AREA] && ((C1[i + AREA] & C_FLOOR) || hard(i)))) wall_(i + AREA);      /* a lintel, or the floor of the room above: that one stays a room, dig() gives it its plate */
    dig(i); dig(f); dig(b); keepc(f); keepc(b);
    if (floor && !stands(i)) C1[i] |= C_FLOOR;
}
static int doorat(int i, int d, int lock, bool remote)
{
    if (s_fl[i] & F_FIX) { badat("Tuer trifft ein Bauteil", i); return 0; }
    if (s_ndoor >= MAXDEV) { bad("zu viele Tueren"); return 0; }
    neck(i, d, true);
    C1[i] = (C1[i] & C_FLOOR) | (d & 1 ? 0xD000A822u : 0xC000A022u); s_fl[i] = F_FIX | F_KEEP; s_rm[i] = 0;      /* the plate stays: there may be a hollow below */
    s_door[s_ndoor] = (DoorT){ i, lock, remote };
    return s_ndoor++;
}
static void b_door(int x, int y, int z, int d)
{
    for (int k = 0; k < s_nim; k++) { int i = at(k, x, y, z); if (i < 0) { bad("Tuer ausserhalb der Karte"); continue; } if (kind(i) >= B_DOOR) continue; doorat(i, dirof(k, d), -1, false); }
}
static void b_arch(int x, int y, int z, int d)
{
    for (int k = 0; k < s_nim; k++) {
        int i = at(k, x, y, z), e = dirof(k, d); if (i < 0) { bad("Durchgang ausserhalb der Karte"); continue; }
        if (s_fl[i] & F_FIX) continue;
        neck(i, e, true); C1[i] = (C1[i] & (M_FLOOR | C_WATER | 3u << 17)) | C_AUX | (e & 1 ? 13u : 12u) << 28; s_fl[i] = (uint8_t)((s_fl[i] & (F_IN | F_SKY)) | F_FIX | F_KEEP);
    }
}
static int newswitch(int a0, int a1, int kind_, int arg0, int arg1)
{
    if (s_nsw >= MAXDEV) { bad("zu viele Schalter"); return 0; }
    s_sw[s_nsw] = (SwitchT){ { a0, a1 }, { kind_, kind_ }, { arg0, arg1 } };
    return s_nsw++;
}
static bool buttonat(int i, int sw)
{
    if (i < 0 || !hard(i) || (s_fl[i] & F_FIX) || s_nbtn >= MAXDEV * 4) return false;
    C1[i] = C_BLOCK | C_OPAQUE | C_PANEL | 2u << 19; s_fl[i] = F_FIX; s_sg[i] = 0;
    s_btn[s_nbtn].cell = i; s_btn[s_nbtn++].sw = sw;
    return true;
}
static void plateat(int i, int sw)
{
    if (i < AREA || (C1[i] & C_BLOCK) || (s_fl[i] & F_FIX) || s_nplate >= MAXDEV) { badat("Bodenschalter passt nicht", i); return; }
    C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR | 1u << 9; s_fl[i] |= F_KEEP | F_FIX;
    if (airy(i - AREA)) badat("Bodenschalter ohne Boden", i);
    s_plate[s_nplate].under = i - AREA; s_plate[s_nplate++].sw = sw;
}
static void b_oneway(int x, int y, int z, int d)
{
    for (int k = 0; k < s_nim; k++) {
        int i = at(k, x, y, z), e = dirof(k, d); if (i < 0) { bad("Tuer ausserhalb der Karte"); continue; }
        if (kind(i) >= B_DOOR) continue;
        int b = stepc(i, (e + 2) & 3), n = doorat(i, e, -1, true);
        if (s_bad) return;
        s_ow[i] = (uint8_t)(e + 1);
        for (int s = 1; s < 4; s += 2) { int j = stepc(b, (e + s) & 3); if (j >= 0 && !hard(j) && !(s_fl[j] & F_FIX)) wall_(j); }       /* nobody gets round the switch */
        if (!stands(b)) C1[b] |= C_FLOOR;
        plateat(b, newswitch(14, 0, 2, n, n));
    }
}
static bool canbutton(int i) { return i >= 0 && hard(i) && !(s_fl[i] & F_FIX); }
static bool panels(int i, int d, int sw)                                                /* the buttons at one end of a shaft; sw < 0: only ask whether there is room for them */
{
    const int front = stepc(i, d); bool out = false, in = false;
    for (int s = 1; s < 4; s += 2) {                                                    /* a panel in the jamb is reached from inside and, if there is room beside the door, from outside as well */
        const int jamb = stepc(i, (d + s) & 3), side = stepc(front, (d + s) & 3);
        if (!out && side >= 0 && airy(side) && !(C1[side] & C_OPAQUE) && canbutton(jamb)) { out = in = true; if (sw >= 0) { buttonat(jamb, sw); keepc(side); } }
    }
    for (int s = 1; s < 4 && !in; s += 2) { const int j = stepc(i, (d + s) & 3); if (canbutton(j)) { in = true; if (sw >= 0) buttonat(j, sw); } }
    for (int s = 1; s < 5 && !out; s += s == 3 ? 1 : 2) { const int j = stepc(front, (d + (s == 4 ? 0 : s)) & 3); if (canbutton(j)) { out = true; if (sw >= 0) buttonat(j, sw); } }
    return in && out;
}
static int b_lift(int x, int y, int z0, int z1, int d0, int d1)
{
    int first = -1;
    for (int k = 0; k < s_nim; k++) {
        const int c = at(k, x, y, z0), e0 = dirof(k, d0), e1 = dirof(k, d1);
        if (c < 0 || z1 <= z0 || z1 > 17 || z0 < 1 || cx(c) < 1 || cy(c) < 1 || cx(c) > 21 || cy(c) > 21) { bad("Aufzug ausserhalb der Karte"); return 0; }
        if (s_lf[c]) continue;
        if (s_nlift >= MAXDEV) { bad("zu viele Aufzuege"); return 0; }
        const int sw = newswitch(12, 12, 1, s_nlift, s_nlift);
        for (int z = z0; z <= z1; z++) {
            int i = c + (z - z0) * AREA;
            if (s_fl[i] & F_FIX) { badat("Aufzug trifft ein Bauteil", i); return 0; }
            C1[i] = 0; s_fl[i] = F_FIX | F_KEEP | F_IN; s_rm[i] = 0; s_sg[i] = 0; s_lf[i] = (uint8_t)(s_nlift + 1);
            for (int d = 0; d < 4; d++) {
                int j = stepc(i, d);
                if ((z == z0 && d == e0) || (z == z1 && d == e1)) { dig(j); if (!stands(j)) C1[j] |= C_FLOOR; keepc(j); }
                else if (!hard(j)) { if (s_fl[j] & F_FIX) { badat("Aufzugschacht nicht geschlossen", j); return 0; } wall_(j); }
            }
        }
        if (airy(c - AREA) && !(s_fl[c - AREA] & F_FIX)) wall_(c - AREA);
        C1[c] = C_FLOOR | 2u << 9;
        if (airy(c + (z1 - z0 + 1) * AREA) && !(s_fl[c + (z1 - z0 + 1) * AREA] & F_FIX)) wall_(c + (z1 - z0 + 1) * AREA);
        for (int e = 0; e < 2; e++) { const int i = e ? c + (z1 - z0) * AREA : c; if (!panels(i, e ? e1 : e0, sw)) badat("Aufzug ohne Platz fuer Knoepfe", i); }
        s_lift[s_nlift] = (LiftT){ cx(c), cy(c), z0, z1, e0, e1 };
        if (first < 0) first = s_nlift;
        s_nlift++;
    }
    return first < 0 ? 0 : first;
}
static void b_teleport(int x, int y, int z, int tx, int ty, int tz)
{
    for (int k = 0; k < s_nim; k++) {
        int i = at(k, x, y, z), t = at(k, tx, ty, tz);
        if (i < 0 || t < 0 || s_ntele >= MAXDEV || (s_fl[i] & F_FIX)) { badat("Teleporter passt nicht", i); continue; }
        dig(i); C1[i] = (C1[i] & C_FLOOR) | C_BLOCK | (uint32_t)B_TELEPORT << 11; s_fl[i] |= F_FIX | F_KEEP; keepc(t);
        s_tele[s_ntele][0] = i; s_tele[s_ntele++][1] = t;
    }
}

/* ================================================================ locks */
static int b_lock(int what, int x, int y, int z, int d)
{
    const int i = b_abs(x, y, z), e = dirof(0, d);
    if (s_nlock >= MAXLOCK || i < AREA) { bad("Schloss passt nicht"); return 0; }
    Lock *l = &s_lock[s_nlock];
    *l = (Lock){ .what = what, .d = e, .n = 1, .sol = -1, .sw = -1, .also = -1, .cell = { i, -1 } };
    if (what == LK_KEY || what == LK_SWITCH) { if (what == LK_KEY && s_nkey >= 6) bad("zu viele Schluesseltueren"); l->key = what == LK_KEY ? 71 + s_nkey++ : 0; doorat(i, e, s_nlock, what == LK_SWITCH); }
    else if (what == LK_WALL || what == LK_FIELD) {
        if (s_fl[i] & F_FIX) badat("Schloss trifft ein Bauteil", i);
        neck(i, e, true);
        C1[i] = what == LK_WALL ? C_BLOCK | C_OPAQUE | (C1[i] & C_FLOOR) : (C1[i] & C_FLOOR) | C_BLOCK | (uint32_t)B_REPEL << 11;
        s_fl[i] = F_FIX | F_KEEP; s_rm[i] = 0; s_sg[i] = 0;
    } else if (what == LK_FLOOR) {
        l->cell[1] = stepc(i, e); l->n = 2;
        for (int k = 0; k < 2; k++) { int j = l->cell[k]; if (j < AREA) { bad("Bruecke ausserhalb der Karte"); break; } dig(j); C1[j] &= ~M_FLOOR; if (carry1(kind(j - AREA))) badat("Bruecke ohne Luecke", i); s_fl[j] |= F_KEEP | F_FIX; }
    } else for (int k = 0; k < 2; k++) { const int j = k < s_nim ? at(k, x, y, z) : -1; if (j < 0 || (k && j == i)) continue; dig(j); s_fl[j] |= F_KEEP | F_TAKEN; l->cell[k] = j; l->n = k + 1; }
    for (int k = 0; k < l->n; k++) if (l->cell[k] >= 0 && what != LK_EGG) s_lk[l->cell[k]] = (uint8_t)(s_nlock + 1);
    if (what == LK_EGG) l->extra = true;
    return s_nlock++;
}
static void b_extra(int lock) { if (lock >= 0 && lock < s_nlock) s_lock[lock].extra = true; }
static Lock *solve(int lock, int by, int i)
{
    if (lock < 0 || lock >= s_nlock || i < 0) { bad("Loesung ohne Schloss"); return NULL; }
    Lock *l = &s_lock[lock];
    if (l->by || (l->what == LK_KEY) != (by == BY_KEY)) { bad("Schloss hat schon eine andere Loesung"); return NULL; }
    l->by = by; l->sol = i;
    return l;
}
static int lockswitch(int lock)
{
    Lock *l = &s_lock[lock]; const int a = l->what == LK_SWITCH ? 14 : l->what == LK_FLOOR ? 1 : l->what == LK_EGG ? 7 : 5; int n = -1;
    if (l->what != LK_SWITCH) n = newswitch(a, a, 0, l->cell[0], l->n > 1 ? l->cell[1] : l->cell[0]);
    else for (int k = 0; k < s_ndoor && n < 0; k++) if (s_door[k].lock == lock) n = newswitch(a, a, 2, k, k);
    if (n < 0) { bad("Schloss ohne Tuer"); return 0; }
    l->sw = n;
    if (l->also >= 0) { s_sw[n].act[1] = l->also == LK_FLOOR ? 1 : l->also == LK_EGG ? 7 : 5; s_sw[n].kind[1] = 0; s_sw[n].arg[1] = l->alsoc; }
    return n;
}
static void b_also(int lock, int what, int x, int y, int z)
{
    const int i = b_abs(x, y, z);
    if (lock < 0 || lock >= s_nlock || i < AREA || s_lock[lock].n > 1 || s_lock[lock].also >= 0 || s_lock[lock].what == LK_KEY || s_lock[lock].by) { badat("b_also passt nicht", i); return; }
    if ((s_fl[i] & F_FIX) || (what != LK_WALL && what != LK_FIELD && what != LK_FLOOR && what != LK_EGG)) { badat("b_also trifft ein Bauteil", i); return; }
    Lock *l = &s_lock[lock]; l->also = what; l->alsoc = i;
    if (what == LK_EGG) { dig(i); s_fl[i] |= F_KEEP | F_TAKEN; return; }
    if (what == LK_FLOOR) { dig(i); C1[i] &= ~M_FLOOR; if (carry1(kind(i - AREA))) badat("Platte ohne Luecke", i); }
    else C1[i] = what == LK_WALL ? C_BLOCK | C_OPAQUE | (C1[i] & C_FLOOR) : (C1[i] & (C_FLOOR | C_WATER | 3u << 17)) | C_BLOCK | (uint32_t)B_REPEL << 11;
    s_fl[i] |= F_FIX | F_KEEP; s_sg[i] = 0; s_lk[i] = (uint8_t)(lock + 1);
}
static void boxat(int i, int id, int n, int pic) { C1[i] |= C_AUX | (uint32_t)pic << 28; C3[i] = (C3[i] & 0xFF000000u) | (uint32_t)(id & 255) | (uint32_t)(n & 255) << 16; s_fl[i] |= F_TAKEN; s_nbox++; }
static void b_key(int lock, int x, int y, int z)
{
    const int i = b_abs(x, y, z); Lock *l = solve(lock, BY_KEY, i);
    if (!l) return;
    if ((C1[i] & (C_BLOCK | C_AUX)) || (s_fl[i] & F_FIX)) { badat("Schluesselplatz belegt", i); return; }
    boxat(i, l->key, 0, 5);
}
static void b_button(int lock, int x, int y, int z)
{
    const int i = b_abs(x, y, z);
    if (!solve(lock, BY_BUTTON, i)) return;
    if (!buttonat(i, lockswitch(lock))) { badat("Knopf braucht eine freie Mauer", i); return; }
    for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j >= 0 && airy(j) && !(C1[j] & C_OPAQUE)) keepc(j); }
}
static bool b_press(int lock, int x, int y, int z, int d)                               /* a button before the nose of whoever stands at x, y and looks to d, or beside him: where nobody can press it from behind */
{
    static const int TURN[3] = { 0, 1, 3 };
    for (int k = 0; k < 3; k++) {
        const int e = (d + TURN[k]) & 3, X = x + DX[e], Y = y + DY[e]; bool ok = rock(0, X, Y, z);
        for (int q = 0; q < 4 && ok; q++) if (q != ((e + 2) & 3)) ok = hard(b_abs(X + DX[q], Y + DY[q], z));
        if (ok) { b_button(lock, X, Y, z); return true; }
    }
    const int i = b_abs(x, y, z);                                                       /* thin walls everywhere: a block of stone before the wall takes the button */
    if (!b_stand(x - DX[d], y - DY[d], z) || i < 0 || !airy(i) || (C1[i] & C_AUX) || (s_fl[i] & (F_FIX | F_TAKEN))) { badat("Knopf waere von hinten zu druecken", i); return false; }
    wall_(i); b_button(lock, x, y, z);
    return true;
}
static void b_plate(int lock, int x, int y, int z) { const int i = b_abs(x, y, z); if (solve(lock, BY_PLATE, i)) plateat(i, lockswitch(lock)); }
static void crateat(int i)
{
    if (i < AREA || s_ncrate >= MAXDEV || (C1[i] & (C_BLOCK | C_AUX)) || (s_fl[i] & F_FIX)) { badat("Kiste passt nicht", i); return; }
    C1[i] = (C1[i] & (M_FLOOR | C_WATER | 3u << 17)) | C_BLOCK | C_OPAQUE | C_MOVES | (uint32_t)B_CRATE << 11; s_fl[i] |= F_KEEP | F_TAKEN;
    s_crate[s_ncrate++] = i;
}
static void b_crate(int x, int y, int z) { for (int k = 0; k < s_nim; k++) { int i = at(k, x, y, z); if (i >= 0 && !(C1[i] & C_MOVES)) crateat(i); } }
static void b_crates(int lock, int x, int y, int z, int d, int n)
{
    const int s = b_abs(x, y, z), e = dirof(0, d); int i = s;
    if (n < 2 || !solve(lock, BY_CRATES, s)) { bad("Kistenbahn"); return; }
    if (s_lock[lock].what == LK_FLOOR) { bad("Kiste schiebt nur ein Brueckenstueck"); return; }
    dig(s); keepc(s);
    for (int k = 1; k <= n + 1; k++) {
        i = stepc(i, e); if (i < 0) { bad("Kistenbahn ausserhalb der Karte"); return; }
        dig(i); if (!stands(i)) C1[i] |= C_FLOOR;
        keepc(i);
        for (int q = 1; q < 4; q += 2) closed(stepc(i, (e + q) & 3));
        if (k > 1 && !s_rm[i]) s_rm[i] = s_rm[s];
    }
    closed(stepc(i, e));
    plateat(i, lockswitch(lock)); s_lock[lock].key = i;                                 /* the cell of the switch */
    crateat(stepc(s, e));
}

/* ================================================================ signs, start, exit */
static uint16_t s_sgid[CELLS]; static int s_sgn; static bool s_sgsame;                   /* which signs were hung by one call: they stay or go together */
static bool b_sign(int x, int y, int z, int what)
{
    bool ok = false; if (!s_sgsame) s_sgn++;
    EACH(x, y, x, y, z, z, i) if (hard(i) && !(C1[i] & C_PANEL)) { s_sg[i] = (uint8_t)(s_im[k_].m && what == SG_EXITL ? SG_EXITR : s_im[k_].m && what == SG_EXITR ? SG_EXITL : what); s_sgid[i] = (uint16_t)s_sgn; ok = true; }
    return ok;
}
static void b_beside(int x, int y, int z, int d, int what)
{
    s_sgn++; s_sgsame = true; b_sign(x + DX[(d + 3) & 3], y + DY[(d + 3) & 3], z, what); b_sign(x + DX[(d + 1) & 3], y + DY[(d + 1) & 3], z, what); s_sgsame = false;
}
static void b_start(int x0, int y0, int x1, int y1, int z, int d)
{
    s_startc[0] = b_abs(x0, y0, z); s_startc[1] = b_abs(x1, y0, z); s_startc[2] = b_abs(x0, y1, z); s_startc[3] = b_abs(x1, y1, z); s_startd = dirof(0, d);
    for (int k = 0; k < 4; k++) { if (s_startc[k] < 0) { bad("Start ausserhalb der Karte"); s_startc[k] = 0; } else keepc(s_startc[k]); }
}
static void b_exit(int x, int y, int z, int d)
{
    const int i = b_abs(x, y, z), e = dirof(0, d);
    if (i < AREA || (s_fl[i] & F_FIX) || s_exitc >= 0) { badat("Ausgang passt nicht", i); return; }
    neck(i, e, true); C1[i] = (C1[i] & C_FLOOR) | C_BLOCK | (uint32_t)B_EXIT << 11; s_fl[i] = F_FIX | F_KEEP; s_rm[i] = 0; s_exitc = i;
    closed(stepc(i, (e + 2) & 3));
    b_beside(x, y, z, (d + 2) & 3, SG_EXIT);
}

/* ================================================================ finding room for something */
static bool backof(int i) { for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && (C1[j] & C_PANEL)) return true; } return false; }       /* rock beside the wall of a button: from there it could be pressed as well */
static bool diggable(int k, int x, int y, int z)                                        /* rock that can be taken away without anything losing its floor */
{
    const int i = at(k, x, y, z);
    if (i >= 0 && (backof(i) || shaftat(i) || (i >= AREA && (s_fl[i - AREA] & F_FIX) && !hard(i - AREA)))) return false;       /* nor the lintel of a door or the roof of the exit, nor what holds a lift */
    return i >= 0 && hard(i) && !(s_fl[i] & F_FIX) && !s_sg[i] && cx(i) > 0 && cy(i) > 0 && cx(i) < 22 && cy(i) < 22 && z > 0 && (hard(i + AREA) || (C1[i + AREA] & C_FLOOR));
}
static bool standsat(int k, int x, int y, int z) { const int i = at(k, x, y, z); return i >= AREA && airy(i) && !(C1[i] & (C_OPAQUE | C_WATER)) && !(s_fl[i] & (F_FIX | F_SHUT)) && stands(i); }
static bool lot(int *n) { return want.safe ? (*n)++ == 0 : b_rn(++*n) == 0; }           /* is this one taken? The last one taken of n is one of n by even chances */
static int inbox(int (*sum)[MW + 1], Box b) { return b.x0 < 0 || b.y0 < 0 || b.x1 >= MW || b.y1 >= MW ? -1 : sum[b.y1 + 1][b.x1 + 1] - sum[b.y0][b.x1 + 1] - sum[b.y1 + 1][b.x0] + sum[b.y0][b.x0]; }
static bool b_spot(int x0, int y0, int x1, int y1, int z, int w, int h, Spot *s)
{
    static int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; int n = 0;                       /* how many cells of rock, and of rock that can be taken away, lie to the north west of a corner */
    const Img own = s_im[0]; const int nim = s_nim;
    s_im[0] = (Img){ 1, 0, 0, 0, 1, 0, 0, false };
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + rock(0, x, y, z); dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + diggable(0, x, y, z); }
    s_im[0] = own;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int d = 0; d < 4; d++) {
        const int e = (d + 1) & 3; bool ok = standsat(0, x - DX[d], y - DY[d], z);
        for (int k = 0; k < nim && ok; k++) ok = standsat(k, x - DX[d], y - DY[d], z) && !(s_fl[at(k, x - DX[d], y - DY[d], z)] & F_KEEP) && diggable(k, x, y, z);
        for (int side = 0; side < w && ok; side++) {                                    /* the opening may lie anywhere along the front */
            const int ax = x + DX[d] - DX[e] * side, ay = y + DY[d] - DY[e] * side, bx = ax + DX[d] * (h - 1) + DX[e] * (w - 1), by = ay + DY[d] * (h - 1) + DY[e] * (w - 1), ex = DX[d] + DX[e], ey = DY[d] + DY[e];
            Box room[MAXIMG], all[MAXIMG]; bool fit = true;
            for (int k = 0; k < nim && fit; k++) {
                room[k] = boxof(k, ax, ay, bx, by); all[k] = boxof(k, ax - ex, ay - ey, bx + ex, by + ey);
                fit = inbox(dg, room[k]) == w * h && inbox(rk, all[k]) == (w + 2) * (h + 2);
                for (int m = 0; m < k && fit; m++) fit = room[k].x1 < all[m].x0 || room[k].x0 > all[m].x1 || room[k].y1 < all[m].y0 || room[k].y0 > all[m].y1;
            }
            if (fit && lot(&n)) *s = (Spot){ x, y, z, d, ax < bx ? ax : bx, ay < by ? ay : by, ax < bx ? bx : ax, ay < by ? by : ay, w };
        }
    }
    return n > 0;
}
static int b_high(int x0, int y0, int x1, int y1, int z, int most)                      /* how many levels a room may have here before it breaks into something above it */
{
    int h = 1;
    for (; h < most; h++) for (int k = 0; k < s_nim; k++) for (int y = y0 - 1; y <= y1 + 1; y++) for (int x = x0 - 1; x <= x1 + 1; x++) if (!rock(k, x, y, z + h) || s_sg[at(k, x, y, z + h)]) return h;
    return h;
}
static int b_spotsite(const Spot *s)                                                    /* own coordinates for the free rectangle: rows 0 .. h-1, the opening in row h */
{
    const int d = s->d, h = d & 1 ? s->x1 - s->x0 + 1 : s->y1 - s->y0 + 1;
    b_site(s->x0 - (d == 1), s->y0 - (d == 2), s->w, h + 1, d, false);
    return d == 0 ? s->x - s->x0 : d == 1 ? s->y - s->y0 : d == 2 ? s->x1 - s->x : s->y1 - s->y;
}
static bool b_findclimb(int x0, int y0, int x1, int y1, int zlow, int zhigh, unsigned how, int *lx, int *ly, int *hx, int *hy)
{
    const int fl = zhigh - zlow, top = how & CL_OPEN ? 2 * fl - 2 : 2 * fl; int n = 0, bx = 0, by = 0, bd = 0;
    if (fl < 1) { bad("Treppe ohne Hoehe"); return false; }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int d = 0; d < 4; d++) {
        const int e = (d + 1) & 3; bool ok = true;
        #define P_(q, side) X0 + DX[d] * (q) + DX[e] * (side), Y0 + DY[d] * (q) + DY[e] * (side)
        for (int k = 0; k < s_nim && ok; k++) {
            const int X0 = x + DX[d], Y0 = y + DY[d];                                   /* cell q of the flight; -1 = its foot, 2 fl = its head */
            ok = (standsat(k, x, y, zlow) || ((how & CL_LOW) && diggable(k, x, y, zlow))) && (standsat(k, P_(2 * fl, 0), zhigh) || ((how & CL_HIGH) && diggable(k, P_(2 * fl, 0), zhigh)));
            if (how & CL_OPEN) ok = ok && standsat(k, P_(top - 1, 0), zhigh);
            for (int q = 0; q < 2 * fl && ok; q++) {
                const int z = zlow + q / 2, u = at(k, P_(q, 0), z + 1);
                ok = u >= 0 && rock(k, P_(q, 0), z) && (z == 0 || rock(k, P_(q, 0), z - 1) || q < 2) && (q < top ? diggable(k, P_(q, 0), z + 1) : standsat(k, P_(q, 0), z + 1) && !(s_fl[u] & F_KEEP));
                for (int s = -1; s < 2 && ok; s += 2) ok = rock(k, P_(q, s), z) && (q < top ? rock(k, P_(q, s), z + 1) : standsat(k, P_(q, s), z + 1));
            }
        }
        #undef P_
        if (ok && lot(&n)) { bx = x; by = y; bd = d; }
    }
    if (!n) return false;
    const int X = bx + DX[bd] * (2 * fl + 1), Y = by + DY[bd] * (2 * fl + 1);
    if (lx) { *lx = bx; *ly = by; }
    if (hx) { *hx = X; *hy = Y; }
    if (how & CL_LOW) b_way(bx, by, bx, by, zlow, R_PLATE);
    if (how & CL_HIGH) b_way(X, Y, X, Y, zhigh, R_PLATE);
    b_stairs(bx + DX[bd], by + DY[bd], zlow, bd, fl);
    return true;
}
static bool b_findstairs(int x0, int y0, int x1, int y1, int zlow, int zhigh, int *lx, int *ly) { return b_findclimb(x0, y0, x1, y1, zlow, zhigh, lx ? CL_LOW : 0, lx, ly, NULL, NULL); }
static bool b_findshaft(int x0, int y0, int x1, int y1, int z0, int z1, unsigned how, int *lx, int *ly, int *hx, int *hy)
{
    int n = 0, bx = 0, by = 0, b0 = 0, b1 = 0;
    if (z1 <= z0 || z0 < 1) { bad("Aufzug ohne Hoehe"); return false; }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int d0 = 0; d0 < 4; d0++) for (int d1 = 0; d1 < 4; d1++) {
        bool ok = true;
        for (int k = 0; k < s_nim && ok; k++) {
            ok = (standsat(k, x + DX[d0], y + DY[d0], z0) || ((how & CL_LOW) && diggable(k, x + DX[d0], y + DY[d0], z0))) && (standsat(k, x + DX[d1], y + DY[d1], z1) || ((how & CL_HIGH) && diggable(k, x + DX[d1], y + DY[d1], z1))) && rock(k, x, y, z0 - 1);
            for (int z = z0; z <= z1 && ok; z++) {
                ok = rock(k, x, y, z) && (z < z1 || diggable(k, x, y, z));
                for (int d = 0; d < 4 && ok; d++) if (!(z == z0 && d == d0) && !(z == z1 && d == d1)) ok = rock(k, x + DX[d], y + DY[d], z);
            }
            ok = ok && panels(at(k, x, y, z0), dirof(k, d0), -1) && panels(at(k, x, y, z1), dirof(k, d1), -1);
        }
        if (ok && lot(&n)) { bx = x; by = y; b0 = d0; b1 = d1; }
    }
    if (!n) return false;
    const int LX = bx + DX[b0], LY = by + DY[b0], HX = bx + DX[b1], HY = by + DY[b1];
    if (lx) { *lx = LX; *ly = LY; }
    if (hx) { *hx = HX; *hy = HY; }
    if (how & CL_LOW) b_way(LX, LY, LX, LY, z0, R_PLATE);
    if (how & CL_HIGH) b_way(HX, HY, HX, HY, z1, R_PLATE);
    b_lift(bx, by, z0, z1, b0, b1);
    return true;
}
static bool b_findlift(int x0, int y0, int x1, int y1, int z0, int z1, int *lx, int *ly) { return b_findshaft(x0, y0, x1, y1, z0, z1, lx ? CL_LOW : 0, lx, ly, NULL, NULL); }
static bool b_niche(int x, int y, int z, int d, int sign)
{
    const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
    for (int k = 0; k < s_nim; k++) {                                                   /* at every image, and no two niches side by side */
        if (!diggable(k, X, Y, z) || !rock(k, X + DX[d], Y + DY[d], z) || !rock(k, X + DX[e], Y + DY[e], z) || !rock(k, X - DX[e], Y - DY[e], z) || !standsat(k, x, y, z)) return false;
        const int i = at(k, X, Y, z); for (int m = 0; m < k; m++) { const int j = at(m, X, Y, z); if (i != j && abs(cx(i) - cx(j)) + abs(cy(i) - cy(j)) == 1) return false; }
    }
    for (int k = 0; k < s_nim; k++) { const int i = at(k, X, Y, z), j = at(k, x, y, z); if (i >= 0 && j >= 0 && hard(i) && diggable(k, X, Y, z)) roomcell(s_rm[j] ? s_rm[j] : newroom(z, 1, false, true), i, 0); }
    b_sign(X + DX[d], Y + DY[d], z, sign);
    return true;
}
static int b_niches(int longest, int sign)                                              /* in the coordinates of the whole map */
{
    int n = 0;
    #define FREE_(x, y) ((i = ci(x, y, z)) >= 0 && airy(i) && stands(i) && (s_rm[i] || (s_fl[i] & F_FIX)))
    #define THIN_(x, y) (FREE_(x, y) && !s_hall[i] && !FREE_((x) + dir, (y) + !dir) && !FREE_((x) - dir, (y) - !dir))
    halls();
    for (int z = 1; z < MH - 1; z++) for (int dir = 0; dir < 2; dir++) for (int a = 1; a < MW - 1; a++) for (int b = 1, i; b < MW - 1; b++) {
        int run = 0; while (b + run < MW - 1 && THIN_(dir ? a : b + run, dir ? b + run : a)) run++;
        for (int off = 0; run > longest && off < 2 * (run - 5); off++) {                /* the middle first, then away from it; both sides */
            const int q = b + run / 2 + ((off >> 1) & 1 ? (off + 2) / 4 : -(off + 2) / 4), d = dir ? (off & 1 ? 1 : 3) : (off & 1 ? 2 : 0), x = dir ? a : q, y = dir ? q : a;
            if (q < b + 2 || q >= b + run - 2 || (s_fl[ci(x, y, z)] & (F_FIX | F_SHUT)) || !b_niche(x, y, z, d, sign)) continue;
            n++; run = q - b; break;                                                    /* what lies behind the niche is looked at next */
        }
        b += run;
    }
    return n;
}

/* ================================================================ natural shapes */
static bool untouched(int i) { return i >= 0 && (!s_rm[i] || (s_fl[i] & F_SKY)) && !(s_fl[i] & (F_FIX | F_KEEP)); }
static void b_rim(int what, int depth, int top)
{
    static uint8_t m[AREA], g[AREA]; const int W = s_site[s_nsite - 1].w, H = s_site[s_nsite - 1].h; int t = 1 + b_rn(depth), n = 2 * (W + H);
    memset(m, 0, sizeof m);
    for (int k = 0; k < n; k++) {                                                       /* once round the site; the thickness wanders like something grown */
        int x = k < W ? k : k < W + H ? W - 1 : k < 2 * W + H ? 2 * W + H - 1 - k : 0, y = k < W ? 0 : k < W + H ? k - W : k < 2 * W + H ? H - 1 : n - 1 - k, s = k < W ? 2 : k < W + H ? 3 : k < 2 * W + H ? 0 : 1;
        if (b_pct(45)) { t += b_pct(50) ? 1 : -1; if (t < 1) t = 1; if (t > depth) t = depth; }
        for (int q = 0; q < t; q++) { int X = x + DX[s] * q, Y = y + DY[s] * q; if (X < W && Y < H && X >= 0 && Y >= 0 && m[Y * W + X] < t - q) m[Y * W + X] = (uint8_t)(t - q); }
    }
    memset(g, 0, sizeof g);
    for (int k = 0; k < s_nim; k++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (m[y * W + x]) { int i = at(k, x, y, 0); if (i >= 0 && g[i] < m[y * W + x]) g[i] = m[y * W + x]; }
    for (int a = 0; a < AREA; a++) if (g[a]) {
        int high = GROUND + g[a] - 1 > top ? top : GROUND + g[a] - 1;
        if (what == P_STATUE) { int i = GROUND * AREA + a; if (untouched(i) && airy(i) && !wetc(i)) C1[i] = C_BLOCK | C_FLOOR | (uint32_t)B_SCENERY << 11; continue; }
        if (a % MW == 0 || a / MW == 0 || a % MW == MW - 1 || a / MW == MW - 1) high = top;
        for (int z = GROUND; z <= high; z++) { int i = z * AREA + a; if (!untouched(i) || !airy(i)) break; wall_(i); }
    }
}
static int shape(const uint8_t *m, int x0, int y0, int w, int h, int z, int high, bool way)       /* the marked cells become a room, at every image */
{
    int first = 0;
    for (int k = 0; k < s_nim; k++) {
        int r = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (m[y * MW + x]) for (int l = 0; l < high; l++) {
            int i = at(k, x0 + x, y0 + y, z + l);
            if (i < 0) { bad("Hoehle ausserhalb der Karte"); return 1; }
            if (s_rm[i] || (s_fl[i] & (F_FIX | F_KEEP))) continue;
            if (!r) { r = newroom(z, high, false, way); if (first) s_room[r].grp = first; else first = r; }
            roomcell(r, i, 0);
        }
    }
    s_newest = first ? first : s_newest;
    return first ? first : 1;
}
static int b_cave(int x0, int y0, int x1, int y1, int z, int h, int full)
{
    static uint8_t m[AREA], t[AREA]; static int q[AREA]; const int w = x1 - x0 + 1, H = y1 - y0 + 1; int hd = 0, tl = 0, c = H / 2 * MW + w / 2;
    if (w > MW || H > MW || w < 3 || H < 3) { bad("Hoehle zu klein"); return 1; }
    memset(m, 0, sizeof m);
    for (int y = 0; y < H; y++) for (int x = 0; x < w; x++) { bool edge = x == 0 || y == 0 || x == w - 1 || y == H - 1, r = b_pct(full); m[y * MW + x] = !(r || (edge && ((x + y) & 1))); }
    for (int p = 0; p < 3; p++) {
        memcpy(t, m, sizeof t);
        for (int y = 0; y < H; y++) for (int x = 0; x < w; x++) { int n = 0; for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) n += (a || b) && x + a >= 0 && y + b >= 0 && x + a < w && y + b < H && t[(y + b) * MW + x + a]; m[y * MW + x] = n >= (t[y * MW + x] ? 3 : 5); }
    }
    for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) m[c + b * MW + a] = 1;
    memset(t, 0, sizeof t); t[c] = 1; q[tl++] = c;
    while (hd < tl) { int a = q[hd++]; for (int d = 0; d < 4; d++) { int x = a % MW + DX[d], y = a / MW + DY[d]; if (x < 0 || y < 0 || x >= w || y >= H || !m[y * MW + x] || t[y * MW + x]) continue; t[y * MW + x] = 1; q[tl++] = y * MW + x; } }
    return shape(t, x0, y0, w, H, z, h, false);
}
static int b_tunnel(int x0, int y0, int x1, int y1, int z, int bend)
{
    static uint8_t m[AREA]; const int W = s_site[s_nsite - 1].w, H = s_site[s_nsite - 1].h; int x = x0, y = y0;
    memset(m, 0, sizeof m); m[y * MW + x] = 1;
    for (int k = 0; k < 400 && (x != x1 || y != y1); k++) {
        int dx = (x1 > x) - (x1 < x), dy = (y1 > y) - (y1 < y), X = x, Y = y, ax = abs(x1 - x), ay = abs(y1 - y);
        if (k < 300 && b_pct(bend / 2)) { int d = b_rn(4); X += DX[d]; Y += DY[d]; } else if (dx && (!dy || b_rn(ax + ay) < ax)) X += dx; else Y += dy;
        if (X < 1 || Y < 1 || X >= W - 1 || Y >= H - 1) continue;
        x = X; y = Y; m[y * MW + x] = 1;
    }
    return shape(m, 0, 0, W, H, z, 1, true);
}
static uint8_t s_patch[MW][MW];
static void patch(int bx, int by, int rx, int ry, int z, bool lake)                     /* a ragged ellipse; a lake is one piece without tips and keeps away from what is kept free. 2 = belongs to it */
{
    uint8_t (*m)[MW] = s_patch; static int stk[AREA]; int n = 0, near = 999, s = -1;
    memset(s_patch, 0, sizeof s_patch);
    for (int y = by - ry; y <= by + ry; y++) for (int x = bx - rx; x <= bx + rx; x++) {
        int rough = b_rn(31), q = (rx ? (x - bx) * (x - bx) * 100 / (rx * rx) : 0) + (ry ? (y - by) * (y - by) * 100 / (ry * ry) : 0); const int i = b_abs(x, y, z);
        if (q > 85 + rough || x < 0 || y < 0 || x >= MW || y >= MW) continue;
        if (lake && (i < 0 || (s_fl[i] & (F_FIX | F_KEEP)) || (C1[i] & (C_BLOCK | C_AUX)))) continue;
        m[y][x] = lake ? 1 : 2; if (lake && q < near) { near = q; s = y * MW + x; }
    }
    if (s >= 0) { m[s / MW][s % MW] = 2; stk[n++] = s; }
    while (n) { const int c = stk[--n]; for (int d = 0; d < 4; d++) { const int x = c % MW + DX[d], y = c / MW + DY[d]; if (x >= 0 && y >= 0 && x < MW && y < MW && m[y][x] == 1) { m[y][x] = 2; stk[n++] = y * MW + x; } } }
    for (int pass = 0; lake && pass < 2; pass++) for (int y = 1; y < MW - 1; y++) for (int x = 1; x < MW - 1; x++) if (m[y][x] == 2 && (m[y - 1][x] == 2) + (m[y + 1][x] == 2) + (m[y][x - 1] == 2) + (m[y][x + 1] == 2) == 1) m[y][x] = 0;
}
static bool lakebed(int i, int deep)                                                    /* may the ground below floor cell i become water? */
{
    if (cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21) return false;
    for (int l = 1; l <= deep; l++) { const int j = i - l * AREA; if (j <= AREA || !(hard(j) || wetc(j)) || (s_fl[j] & F_FIX)) return false; }
    return true;
}
static void b_blot(int bx, int by, int rx, int ry, int z, int what)
{
    const int deep = what == BL_DEEP ? 2 : 1;
    patch(bx, by, rx, ry, z, what >= BL_LAKE);
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) for (int k = 0; k < s_nim && s_patch[y][x] == 2; k++) {
        int i = at(k, x, y, z); if (i < 0 || (s_fl[i] & (F_FIX | F_KEEP)) || (C1[i] & (C_BLOCK | C_AUX))) continue;
        if (what == BL_ROCK) wall_(i);
        else if (what == BL_TREES) { if (!wetc(i)) C1[i] = C_BLOCK | C_FLOOR | (uint32_t)B_SCENERY << 11; }
        else if (what == BL_PLATES) C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR;
        else if (what == BL_STAINS) C1[i] |= C_FLOOR | 3u << 9;
        else if (lakebed(i, deep)) {
            C1[i] &= ~M_FLOOR; s_fl[i] |= F_KEEP;
            for (int l = 1; l <= deep; l++) { C1[i - l * AREA] = wetness(4); s_fl[i - l * AREA] = F_SKY; }
        }
    }
}
static int b_lake(int bx, int by, int rx, int ry, int z, int q)
{
    int first = 0; const int deep = (q + 3) / 4;
    if (q < 1 || q > 12) { bad("Beckentiefe"); return 0; }
    patch(bx, by, rx, ry, z, true);
    for (int k = 0; k < s_nim; k++) {
        int r = 0;
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) if (s_patch[y][x] == 2) {
            const int i = at(k, x, y, z); if (i < 0 || (s_fl[i] & (F_FIX | F_KEEP)) || (C1[i] & (C_BLOCK | C_AUX)) || !lakebed(i, deep) || wetc(i - AREA)) continue;
            if (!r) { r = newroom(z - deep, deep, true, false); s_room[r].wet = true; if (first) s_room[r].grp = first; else first = r; }
            poolcell(r, i, q);
        }
    }
    if (first) { s_newest = s_poolr = first; s_poolz = z; s_poolq = q; }
    return first;
}

/* ================================================================ beats and tasks */
static void b_beat(const char *name, int fight, int stock)
{
    for (int k = 0; k < s_nbeat; k++) if (*name && !strcmp(s_beat[k].name, name)) { s_now = k; return; }
    if (s_nbeat >= MAXBEAT) { bad("zu viele Takte"); return; }
    s_now = s_nbeat; s_beat[s_nbeat++] = (Beat){ name, fight < 0 ? 0 : fight > 4 ? 4 : fight, stock < 0 ? 0 : stock > 3 ? 3 : stock };
}
static void b_use(int room, int task)
{
    if (room < 1 || room > s_nroom) { bad("b_use ohne Raum"); return; }
    s_room[room].task = task;
    if (s_room[room].grp == room) for (int r = room + 1; r <= s_nroom && s_room[r].grp == room; r++) s_room[r].task = task;
}
static void b_alone(int room) { if (room > 0 && room <= s_nroom) s_room[room].alone = true; }
static void b_family(int weak, int strong) { s_weak = weak; s_strong = strong; }

/* ================================================================ who gets where: the rules of world.c and block.c */
/* DRY   what the mission has to be possible with: no diving, falls of two levels at most, crates stay where they are
 * WADE  as the original: one walks on the ground of the water, falls of three levels
 * WIDE  everything somebody could try: swimming, climbing out, any fall, jumping over gaps at a run, squeezing past trees and single pipes, crates pushed to wherever they go
 * COUNT what counts as walkable in the figures, exactly as in tests/gentest.c: like WADE, but crates are no obstacle, doors open both ways and every level of a shaft is a cell */
enum { DRY, WADE, WIDE, COUNT };
static int8_t s_kb[CELLS];                      /* kind of block, -1 = none */
static uint8_t s_pass[CELLS], s_held[CELLS], s_gap[CELLS], s_piece[CELLS], s_cr[CELLS];     /* a body fits; something carries; a pipe one gets past; bridge piece of a lock; a crate can come to rest here (how many on top of each other) */
static int s_vis[CELLS], s_q[CELLS], s_qn;      /* steps from the start, -1 = not reached; in the order of reaching */
static int s_from[CELLS];                       /* the cell from where each was reached first */
static int s_dist[CELLS];                       /* the same with every lock open, WADE: kept for furnishing */
enum { MAXARC = 60000 };
static struct { int a, b; } s_arc[MAXARC]; static int s_narc; static bool s_keeparcs;
static bool rimc(int i) { return (C1[i] & (C_BLOCK | C_OPAQUE)) == C_OPAQUE; }
static void kinds(void)
{
    memset(s_piece, 0, sizeof s_piece); memset(s_gap, 0, sizeof s_gap);
    for (int i = 0; i < CELLS; i++) s_kb[i] = (int8_t)kind(i);
    for (int l = 0; l < s_nlock; l++) { if (s_lock[l].what == LK_FLOOR) for (int k = 0; k < 2; k++) s_piece[s_lock[l].cell[k]] = 1; if (s_lock[l].also == LK_FLOOR) s_piece[s_lock[l].alsoc] = 1; }
    for (int i = 0; i < CELLS; i++) if (s_kb[i] == B_PIPE) { int n = 0; for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) if (a || b) { int j = ci(cx(i) + a, cy(i) + b, cz(i)); n += j >= 0 && s_kb[j] == B_PIPE; } s_gap[i] = n < 2; }
}
static bool lockopen(int i, uint32_t mask) { return s_lk[i] && (mask >> (s_lk[i] - 1) & 1); }
static void open_(uint32_t mask, int mode)
{
    for (int i = 0; i < CELLS; i++) {
        const int b = s_kb[i]; bool p;
        if (b == B_WALL && !s_lk[i]) { s_pass[i] = false; s_held[i] = true; continue; }        /* most of the map; nobody asks what carries inside of rock */
        if (b < 0) p = !(C1[i] & C_OPAQUE);
        else if (b == B_WALL || b == B_REPEL) p = lockopen(i, mask);
        else if (b == B_EXIT || b == B_TELEPORT) p = true;
        else if (b >= B_DOOR) p = !s_lk[i] || lockopen(i, mask);
        else if (mode == COUNT) p = b == B_CRATE && (C1[i] & C_MOVES);
        else p = mode == WIDE && (b == B_SCENERY || (b == B_PIPE && s_gap[i]) || (b == B_CRATE && (C1[i] & C_MOVES)));
        s_pass[i] = p;
        bool h = ((C1[i] & C_FLOOR) && FLOORT(C1[i]) != 2) || i < AREA || stairlo(i) || (s_piece[i] && lockopen(i, mask));
        if (s_lf[i]) { const LiftT *l = &s_lift[s_lf[i] - 1]; h = mode >= WIDE || cz(i) == l->z0 || cz(i) == l->z1; }
        else if (!h) { const int u = i - AREA, k = s_kb[u]; h = (carry1(k) && (mode == COUNT || !((k == B_WALL || k == B_REPEL) && lockopen(u, mask)))) || rimc(u); if (!h && mode == WIDE && s_cr[u]) { s_held[i] = 2; continue; } }       /* 2: only if somebody has pushed a crate there */
        s_held[i] = h;
    }
}
static void visit(int i, int from) { if (s_vis[i] < 0) { s_vis[i] = from < 0 ? 0 : s_vis[from] + 1; s_from[i] = from; s_q[s_qn++] = i; } if (s_keeparcs && from >= 0 && s_narc < MAXARC) { s_arc[s_narc].a = from; s_arc[s_narc++].b = i; } }
static int land(int j, int mode)                                                        /* where one comes to rest who steps into cell j, -1 = nobody does that */
{
    int air = 0; bool wet = false;
    for (int k = j; k >= 0; k -= AREA) {
        if (!s_pass[k]) return -1;
        if (s_kb[k] == B_TELEPORT || s_kb[k] == B_EXIT) return k;
        if (wetc(k)) { if (mode == DRY && WATERT(C1[k]) == 3) return -1; wet = true; } else if (k < j) air++;
        if (s_held[k]) return air > (mode == DRY ? 2 : 3) && !wet && mode != WIDE ? -1 : k;
    }
    return -1;
}
static void jumps(int i)                                                                /* off an edge at a run: 4 cells a second, one lands where one has sunk less than a third of a cell below the ground there */
{
    static const int FAR[4] = { 156, 610, 1070, 1521 };                                 /* (width of the gap in cells)^2 * 100 for 0 .. 3 levels down */
    static int8_t line[9][9][16][2]; static bool drawn;                                 /* the cells below the straight line over (dx, dy), a quarter of a cell per step; counted from the first one */
    if (!drawn) { drawn = true; for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) { const int n = 4 * (abs(dx) > abs(dy) ? abs(dx) : abs(dy)); for (int s = 1; s <= n; s++) {
        line[dy + 4][dx + 4][s - 1][0] = (int8_t)((10 * n + n + 2 * dx * s) / (2 * n) - 5); line[dy + 4][dx + 4][s - 1][1] = (int8_t)((10 * n + n + 2 * dy * s) / (2 * n) - 5); } } }
    const int x = cx(i), y = cy(i), z = cz(i); bool edge = false;
    for (int b = -1; b < 2 && !edge; b++) for (int a = -1; a < 2; a++) { int j = ci(x + a, y + b, z); if (j >= 0 && s_pass[j] && !s_held[j]) { edge = true; break; } }
    if (!edge) return;
    for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) {
        const int gx = abs(dx) > 1 ? abs(dx) - 1 : 0, gy = abs(dy) > 1 ? abs(dy) - 1 : 0, g = (gx * gx + gy * gy) * 100, n = 4 * (abs(dx) > abs(dy) ? abs(dx) : abs(dy));
        if (abs(dx) + abs(dy) < 2 || g > FAR[3]) continue;
        for (int k = 0; k < 4; k++) {
            int t = ci(x + dx, y + dy, z - k), px = x, py = y; unsigned at_ = 1;           /* bit m: he may be m levels lower by now */
            if (g > FAR[k] || t < 0 || !s_pass[t] || !(s_held[t] || wetc(t)) || (s_vis[t] >= 0 && !s_keeparcs)) continue;
            for (int s = 1; s <= n && at_; s++) {
                const int X = x + line[dy + 4][dx + 4][s - 1][0], Y = y + line[dy + 4][dx + 4][s - 1][1];
                for (int m = 0; m <= k; m++) {
                    const int c = ci(X, Y, z - m); const bool fit = c >= 0 && s_pass[c] && ((X == px || Y == py) || s_pass[ci(px, Y, z - m)] || s_pass[ci(X, py, z - m)]);
                    if (!fit) at_ &= ~(1u << m); else if ((at_ >> m & 1) && m < k && !(C1[c] & C_FLOOR) && s_pass[c - AREA]) at_ |= 2u << m;
                }
                px = X; py = Y;
            }
            if (at_ >> k & 1) visit(t, i);
        }
    }
}
static void spread_(int from, int mode)                                                 /* works through the queue from entry `from` on */
{
    for (int h = from; h < s_qn; h++) {
        const int i = s_q[h];
        if (s_kb[i] == B_EXIT) continue;
        if (s_kb[i] == B_TELEPORT) { for (int k = 0; k < s_ntele; k++) if (s_tele[k][0] == i) { int t = land(s_tele[k][1], mode); if (t >= 0) visit(t, i); } continue; }
        if (s_lf[i]) { const LiftT *l = &s_lift[s_lf[i] - 1]; for (int z = l->z0; z <= l->z1; z++) if (z != cz(i) && (mode >= WIDE || z == l->z0 || z == l->z1)) visit(ci(l->x, l->y, z), i); }
        for (int d = 0; d < 4; d++) {
            int j = stepc(i, d); if (j < 0) continue;
            if (thing_(i) == 8 + d && s_kb[j] == 16 + d) { if (s_pass[j + AREA]) visit(j + AREA, i); continue; }
            if (i >= AREA && s_kb[i - AREA] == 16 + ((d + 2) & 3) && thing_(j - AREA) == 8 + ((d + 2) & 3)) { if (s_pass[j - AREA]) visit(j - AREA, i); continue; }
            if (s_ow[j] && s_ow[j] != d + 1 && mode != COUNT) continue;
            if (!s_pass[j]) { if (mode == WIDE && wetc(i) && WATERT(C1[i]) >= 2 && i + AREA < CELLS && s_pass[i + AREA] && !(C1[i + AREA] & C_FLOOR) && s_pass[j + AREA] && s_held[j + AREA]) visit(j + AREA, i); continue; }
            int f = land(j, mode); if (f >= 0) visit(f, i);
            if (mode == WIDE && wetc(j) && f != j) visit(j, i);
        }
        if (mode == WIDE) {
            if (s_held[i] == 2) { int f = land(i - AREA, mode); if (f >= 0) visit(f, i); }
            if (wetc(i)) {
                if (i + AREA < CELLS && wetc(i + AREA) && s_pass[i + AREA] && !(C1[i + AREA] & C_FLOOR)) visit(i + AREA, i);
                if (i >= AREA && s_pass[i - AREA] && wetc(i - AREA) && !(C1[i] & C_FLOOR)) visit(i - AREA, i);
            }
            if (s_held[i]) jumps(i);
        }
    }
}
static void reach(uint32_t mask, int mode)
{
    open_(mask, mode); s_qn = 0; s_narc = 0; memset(s_vis, -1, sizeof s_vis);
    for (int k = 0; k < 4; k++) visit(s_startc[k], -1);
    spread_(0, mode);
}
/* ---- from where the solution of a lock can be worked */
static uint8_t s_near[MAXLOCK][CELLS / 8 + 1];                                          /* WIDE: a button is pressed over 1.5 cells, also through floors and force fields; a key is taken over 1.15 cells */
static void nearlock(int l)
{
    const Lock *k = &s_lock[l]; const int B = k->sol, bx = cx(B), by = cy(B), bz = cz(B); uint8_t *o = s_near[l];
    memset(o, 0, sizeof s_near[0]);
    #define MARK(i) (o[(i) >> 3] |= (uint8_t)(1 << ((i) & 7)))
    if (k->by != BY_BUTTON) { for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) { int i = ci(bx + a, by + b, bz); if (i >= 0 && (k->by == BY_KEY || (!a && !b) || (k->by == BY_CRATES && !(a && b)))) MARK(i); } return; }
    for (int dz = -1; dz <= 2; dz++) for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) {
        const int i = ci(bx + a, by + b, bz - dz); bool ok = false;
        if (i < 0 || hard(i) || (!a && !b)) continue;
        for (int e = 0; e < 27 && !ok; e++) {
            static const int OFF[3] = { 22, 50, 78 }, EYE_[3] = { 76, 30, 120 };
            if (e >= 9 && !(wetc(i) || stairlo(i))) break;
            const int ex = cx(i) * 100 + OFF[e % 3], ey = cy(i) * 100 + OFF[e / 3 % 3], ez = cz(i) * 100 + EYE_[e / 9];
            for (int f = 0; f < 36 && !ok; f++) {
                const int s = f / 9, u = 10 + 40 * (f % 3), v = 5 + 45 * (f / 3 % 3), tx = bx * 100 + (s == 1 ? 98 : s == 3 ? 2 : u), ty = by * 100 + (s == 0 ? 2 : s == 2 ? 98 : u), tz = bz * 100 + v;
                const int X = tx - ex, Y = ty - ey, Z = tz - ez;
                if (X * X + Y * Y + Z * Z > 150 * 150 || hard(stepc(B, s))) continue;
                ok = true;
                for (int q = 1; q < 24 && ok; q++) { int c = ci((ex + X * q / 24) / 100, (ey + Y * q / 24) / 100, (ez + Z * q / 24) / 100); if (c == B) break; ok = c >= 0 && !((s_kb[c] == B_WALL && !s_lk[c]) || s_kb[c] == B_CRATE); }
            }
        }
        if (ok) MARK(i);
    }
    #undef MARK
}
static bool worked(int l, int mode)                                                     /* is somebody where lock l is solved? */
{
    const Lock *k = &s_lock[l];
    if (mode == WIDE) {
        if ((k->by == BY_PLATE && s_cr[k->sol]) || (k->by == BY_CRATES && s_vis[k->key] >= 0)) return true;
        for (int n = 0; n < s_qn; n++) if (s_near[l][s_q[n] >> 3] >> (s_q[n] & 7) & 1) return true;
        return false;
    }
    if (k->by != BY_BUTTON) return s_vis[k->sol] >= 0;
    for (int d = 0; d < 4; d++) { int j = stepc(k->sol, d); if (j >= 0 && s_vis[j] >= 0 && s_held[j]) return true; }
    return false;
}
static uint32_t solveall(int mode, int without)                                         /* opens what can be opened, one after the other; returns the open locks, s_vis = everything reached in the end */
{
    uint32_t mask = 0, old;
    do {
        reach(mask, mode); old = mask;
        for (int l = 0; l < s_nlock; l++) if (l != without && !(mask >> l & 1) && worked(l, mode)) mask |= 1u << l;
    } while (mask != old);
    return mask;
}
static void crates(void)                                                                /* wherever a crate could end up, whoever pushes it from wherever */
{
    static int q[CELLS]; int h = 0, t = 0;
    memset(s_cr, 0, sizeof s_cr);
    for (int k = 0; k < s_ncrate; k++) if (!s_cr[s_crate[k]]) { s_cr[s_crate[k]] = 1; q[t++] = s_crate[k]; }
    while (h < t) {
        const int c = q[h++];
        for (int d = 0; d < 4; d++) {
            int j = stepc(c, d), n = 1;
            if (j < 0 || rimc(j)) continue;
            if (s_kb[j] == B_TELEPORT) { for (int k = 0; k < s_ntele; k++) if (s_tele[k][0] == j) j = s_tele[k][1]; }
            if (s_kb[j] >= 0 && !(C1[j] & C_MOVES) && !((s_kb[j] == B_WALL || s_kb[j] == B_REPEL) && s_lk[j])) continue;
            if (s_lf[j]) { const LiftT *l = &s_lift[s_lf[j] - 1]; for (int z = l->z0; z <= l->z1; z++) { int e = ci(l->x, l->y, z); if (!s_cr[e]) { s_cr[e] = 1; q[t++] = e; } } continue; }
            while (j >= AREA && !(C1[j] & C_FLOOR)) {
                int u = j - AREA, b = s_kb[u];
                if (b >= 16 && b <= 19) { int s = stepc(j, (b - 16) ^ 2); if (s < 0 || s_kb[s] >= 0) break; j = s - AREA; break; }
                if (s_cr[u]) { if (s_cr[u] < s_ncrate) { n = s_cr[u] + 1; break; } j = -1; break; }
                if ((b >= 0 && !(C1[u] & C_MOVES)) || rimc(u)) break;
                j = u;
            }
            if (j >= 0 && !s_cr[j]) { s_cr[j] = (uint8_t)n; q[t++] = j; }
        }
    }
}
static void trail(int i, uint32_t mask, int mode)                                       /* GENWHY=2: the way from the start to cell i, only its corners */
{
    static int way[CELLS]; int n = 0; const char *e = getenv("GENWHY");
    if (!e || *e != '2') return;
    s_keeparcs = true; reach(mask, mode); s_keeparcs = false;
    while (i >= 0 && s_vis[i] >= 0 && n < CELLS) { way[n++] = i; int p = -1; for (int k = 0; k < s_narc && p < 0; k++) if (s_arc[k].b == i && s_vis[s_arc[k].a] == s_vis[i] - 1) p = s_arc[k].a; i = p; }
    fprintf(stderr, "    Schloesser offen %x, Weg:", mask);
    for (int k = n - 1; k >= 0; k--) if (k == 0 || k == n - 1 || way[k] - way[k + 1] != way[k - 1] - way[k]) fprintf(stderr, " %d,%d,%d", cx(way[k]), cy(way[k]), cz(way[k]));
    fprintf(stderr, "\n");
}
static bool goeson(uint32_t mask, uint32_t mains, int mode, uint32_t *found)            /* from every cell that is reached with these locks open one gets to the next solution or to the exit */
{
    static int first[CELLS + 1], pos[CELLS], back[MAXARC]; static uint8_t ok[CELLS]; static int q[CELLS]; int h = 0, t = 0;
    s_keeparcs = true; reach(mask, mode); s_keeparcs = false;
    if (s_narc >= MAXARC) return true;                                                  /* too large to say; never seen */
    memset(first, 0, sizeof first); memset(ok, 0, sizeof ok); *found = 0;
    for (int k = 0; k < s_narc; k++) first[s_arc[k].b + 1]++;
    for (int i = 0; i < CELLS; i++) first[i + 1] += first[i];
    memcpy(pos, first, sizeof pos);
    for (int k = 0; k < s_narc; k++) back[pos[s_arc[k].b]++] = s_arc[k].a;                 /* from where one comes to b: back[first[b]] .. back[first[b + 1] - 1] */
    for (int l = 0; l < s_nlock; l++) if (mains >> l & 1 && !(mask >> l & 1) && worked(l, mode)) *found |= 1u << l;
    for (int n = 0; n < s_qn; n++) {
        const int i = s_q[n]; bool goal = s_kb[i] == B_EXIT;
        for (int l = 0; l < s_nlock && !goal; l++) if (*found >> l & 1) {
            if (mode == WIDE) goal = s_near[l][i >> 3] >> (i & 7) & 1;
            else if (s_lock[l].by != BY_BUTTON) goal = i == s_lock[l].sol;
            else for (int d = 0; d < 4; d++) goal |= stepc(s_lock[l].sol, d) == i && s_held[i];
        }
        if (goal) { ok[i] = 1; q[t++] = i; }
    }
    while (h < t) { const int i = q[h++]; for (int k = first[i]; k < first[i + 1]; k++) if (!ok[back[k]]) { ok[back[k]] = 1; q[t++] = back[k]; } }
    for (int n = 0; n < s_qn; n++) if (!ok[s_q[n]]) { const int i = s_q[n]; trail(i, mask, mode); g_genwhy = whyat(mode == WIDE ? "Falle fuer Schwimmer" : "Falle", i); return false; }
    return true;
}
static bool solvable(void)
{
    uint32_t mains = 0, extras = 0, all = s_nlock ? (1u << s_nlock) - 1 : 0; static uint8_t known[1 << MAXLOCK]; static int todo[1 << MAXLOCK]; int h = 0, t = 0;
    for (int l = 0; l < s_nlock; l++) { if (!s_lock[l].by) FAIL("Schloss ohne Loesung"); if (s_lock[l].extra) extras |= 1u << l; else mains |= 1u << l; nearlock(l); }
    crates();
    if (solveall(DRY, -1) != all) FAIL("trockenen Fusses nicht alles zu oeffnen");
    if (s_vis[s_exitc] < 0) FAIL("trockenen Fusses kein Weg zum Ausgang");
    for (int l = 0; l < s_nlock; l++) if (mains >> l & 1) { const uint32_t m = solveall(WIDE, l); if (s_vis[s_exitc] >= 0) { trail(s_exitc, m, WIDE); for (int q = 0; q < s_nlock; q++) if (mains >> q & 1 && q != l) { solveall(WIDE, l); for (int n = 0; n < s_qn; n++) if (s_near[q][s_q[n] >> 3] >> (s_q[n] & 7) & 1) { trail(s_q[n], m, WIDE); break; } } snprintf(s_why, sizeof s_why, "Siegel %d (Art %d) wird nicht gebraucht", l, s_lock[l].what); FAIL(s_why); } }
    for (int l = 0; l < s_nlock; l++) if ((extras >> l & 1) && s_lock[l].what != LK_EGG) {      /* a treasure behind a lock that somebody can swim or jump round; nothing behind it that is not reached on foot anyway: a short cut, that is allowed */
        static uint8_t in[CELLS]; int n = 0; reach(all & ~(1u << l), WADE);
        for (int i = 0; i < CELLS; i++) n += in[i] = s_dist[i] >= 0 && s_vis[i] < 0 && s_rm[i] && s_held[i] && i != s_lock[l].cell[0] && i != s_lock[l].cell[1];
        if (!n) continue;
        const uint32_t m = solveall(WIDE, l); for (int k = 0; k < s_qn; k++) if (in[s_q[k]]) { trail(s_q[k], m, WIDE); snprintf(s_why, sizeof s_why, "Schatzschloss %d (Art %d) ist zu umgehen", l, s_lock[l].what); FAIL(s_why); }
    }
    memset(known, 0, (size_t)1 << s_nlock); todo[t++] = 0; known[0] = 1;
    while (h < t) {
        const uint32_t m = (uint32_t)todo[h++]; uint32_t f, g;
        if (!goeson(m, mains, WADE, &f)) return false;
        if (extras && !goeson(m | extras, mains, WADE, &g)) return false;
        for (int l = 0; l < s_nlock; l++) if (f >> l & 1 && !known[m | 1u << l]) { known[m | 1u << l] = 1; todo[t++] = (int)(m | 1u << l); }
    }
    uint32_t f; return goeson(0, mains, WIDE, &f) && goeson(all, mains, WIDE, &f);
}

/* ================================================================ is it built properly? */
static void roofs(void)                                                                 /* whatever is inside gets a ceiling */
{
    for (int i = AREA; i < CELLS - AREA; i++) {
        if (!(s_fl[i] & F_IN) || hard(i) || kind(i) == B_WALL) continue;
        int u = i + AREA;
        if (hard(u) || (s_fl[u] & (F_IN | F_SKY)) || (C1[u] & C_FLOOR) || kind(u) >= 0) continue;
        if (s_fl[u] & F_FIX) continue;
        C1[u] |= C_FLOOR;
    }
}
static bool masonry(void)
{
    static uint8_t held[CELLS]; static int q[CELLS]; int h = 0, t = 0;
    for (int i = AREA; i < CELLS; i++) {
        const int x = cx(i), y = cy(i), z = cz(i), b = kind(i);
        if ((x == 0 || y == 0 || x == 22 || y == 22) && z < GROUND && !hard(i)) FAIL(whyat("offen am Kartenrand", i));
        if (wetc(i) && !hard(i)) {
            if (b < 0 && !(C1[i] & C_FLOOR) && !carry1(kind(i - AREA)) && !wetc(i - AREA)) FAIL(whyat("Wasser schwebt", i));
            for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j < 0 || hard(j) || kind(j) == B_CRATE) continue; if (!wetc(j) || WATERT(C1[j]) != WATERT(C1[i])) FAIL(whyat("Wasser offen oder ungleich hoch", i)); }
        }
        if (stairlo(i)) {
            int d = thing_(i) - 8, up = stepc(i, d);
            if (up < 0 || kind(up) != 16 + d || !airy(up + AREA) || !airy(i + AREA) || (C1[i + AREA] & C_FLOOR) || (C1[up + AREA] & C_FLOOR)) FAIL(whyat("Treppe ohne Kopf oder Platz", i));
        } else if (b >= 16 && b <= 19) { int lo = stepc(i, (b - 16 + 2) & 3); if (lo < 0 || thing_(lo) != 8 + b - 16) FAIL(whyat("Treppe ohne Fuss", i)); }
        if (b >= B_DOOR) {
            int e = b - B_DOOR, l = stepc(i, e ? 0 : 3), r = stepc(i, e ? 2 : 1), f = stepc(i, e), g = stepc(i, e + 2);
            if (!hard(l) || !hard(r) || (!hard(i + AREA) && !(C1[i + AREA] & C_FLOOR)) || hard(f) || hard(g)) FAIL(whyat("Tuer nicht zwischen Mauern", i));
        }
        if (s_lf[i] && ((C1[i] & C_BLOCK) || (airy(i) && (C1[i] & C_FLOOR) && FLOORT(C1[i]) != 2))) FAIL(whyat("Aufzugschacht verstellt", i));
        if (b < 0 && thing_(i) >= 0 && thing_(i) < 8 && !stands(i) && !wetc(i)) FAIL(whyat("Ding schwebt", i));
    }
    for (int k = 0; k < s_nlift; k++) {                                                 /* closed all the way, and ground below it: the platform may be somewhere else */
        const LiftT *l = &s_lift[k]; const int c = ci(l->x, l->y, l->z0);
        if (!hard(c - AREA)) FAIL(whyat("Aufzug ohne Grund", c));
        for (int z = l->z0; z <= l->z1; z++) for (int d = 0; d < 4; d++) if (!hard(stepc(ci(l->x, l->y, z), d)) && !(z == l->z0 && d == l->d0) && !(z == l->z1 && d == l->d1)) FAIL(whyat("Aufzugschacht offen", ci(l->x, l->y, z)));
    }
    for (int k = 0; k < s_ntele; k++) if (!airy(s_tele[k][1]) || !stands(s_tele[k][1])) FAIL("Teleporterziel nicht frei");
    /* everything of stone or plate hangs together with the ground */
    memset(held, 0, sizeof held);
    for (int i = 0; i < AREA; i++) { held[i] = 1; q[t++] = i; }
    while (h < t) {
        const int i = q[h++], n[6] = { stepc(i, 0), stepc(i, 1), stepc(i, 2), stepc(i, 3), i + AREA < CELLS ? i + AREA : -1, i - AREA };
        for (int k = 0; k < 6; k++) { int j = n[k]; if (j < 0 || held[j] || !(kind(j) >= 0 || (C1[j] & C_FLOOR) || s_lf[j]) || rimc(j)) continue; held[j] = 1; q[t++] = j; }
        /* the plate at the edge of a wall one level lower rests on it */
        for (int d = 0; d < 4 && i + AREA < CELLS && hard(i); d++) { int j = stepc(i + AREA, d); if (j >= 0 && !held[j] && (C1[j] & C_FLOOR)) { held[j] = 1; q[t++] = j; } }
    }
    for (int i = 0; i < CELLS; i++) if (!held[i] && !rimc(i) && (kind(i) >= 0 || (C1[i] & C_FLOOR))) FAIL(whyat("etwas schwebt", i));
    return true;
}
static bool pockets(void)                                                               /* open ground that the rim has cut off, or that lies behind a building, becomes rock as high as what is around it */
{
    bool any = false;
    for (int a = 0; a < AREA; a++) for (int i = GROUND * AREA + a; i < CELLS - AREA; i += AREA) {
        if (s_vis[i] >= 0 || rimc(i) || !airy(i) || !stands(i) || (C1[i] & (C_FLOOR | C_AUX)) || (s_fl[i] & (F_FIX | F_IN | F_TAKEN))) break;
        bool shut = true; for (int d = 0; d < 4 && shut; d++) { const int j = stepc(i, d); shut = j < 0 || hard(j) || rimc(j) || (cz(i) == GROUND && s_vis[j] < 0); }
        if (!shut) break;
        wall_(i); any = true;
    }
    return any;
}
static bool cavities(void)                                                              /* what nobody can enter is rock again, unless it is meant to be seen */
{
    static uint8_t in[CELLS]; static int q[CELLS]; int h = 0, t = 0;
    memset(in, 0, sizeof in);
    for (int n = 0; n < s_qn; n++) { in[s_q[n]] = 1; q[t++] = s_q[n]; }
    for (int a = 0; a < AREA; a++) { int i = (MH - 1) * AREA + a; if (airy(i) && !in[i]) { in[i] = 1; q[t++] = i; } }       /* the sky */
    while (h < t) {
        const int i = q[h++];
        for (int k = 0; k < 6; k++) {
            const int j = k < 4 ? stepc(i, k) : k == 4 ? (i + AREA < CELLS && !(C1[i + AREA] & C_FLOOR) ? i + AREA : -1) : i >= AREA && !(C1[i] & C_FLOOR) ? i - AREA : -1;
            if (j < 0 || in[j] || kind(j) == B_WALL || rimc(j)) continue;
            in[j] = 1; q[t++] = j;
        }
    }
    for (int i = 0; i < CELLS; i++) {
        if (in[i] || hard(i) || rimc(i) || (s_fl[i] & F_HOLLOW)) continue;
        if ((s_fl[i] & F_FIX) || kind(i) >= 0) FAIL(whyat("Bauteil unerreichbar", i));
        if (s_rm[i] && stands(i) && !s_room[s_rm[i]].wet) FAIL(whyat("Raum unerreichbar", i));
        C1[i] = C_BLOCK | C_OPAQUE; s_fl[i] = 0; s_rm[i] = 0;
    }
    return true;
}
static int sight(int i, int d)                                                          /* how far one sees from the start cell i: the rule of world_load() */
{
    int n = 0;
    for (; n < 12; n++) { i = stepc(i, d); if (i < 0) break; const int x = cx(i), y = cy(i), b = kind(i); if ((b >= 0 && b <= 1) || b == B_SCENERY || rimc(i) || ((x == 0 || y == 0 || x == 22 || y == 22) && !C1[i])) break; }
    return n;
}
static bool cuts(int i)                                                                 /* would something that stands in this cell part what lies around it? */
{
    static const int RX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, RY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 }; bool o[8]; int parts = 0;
    for (int k = 0; k < 8; k++) { const int j = ci(cx(i) + RX[k], cy(i) + RY[k], cz(i)); o[k] = j >= 0 && airy(j) && !rimc(j) && stands(j); }
    for (int k = 0; k < 8; k += 2) parts += o[k] && !(o[k + 1] && o[(k + 2) & 7]);      /* ways round to the next side that are interrupted */
    return parts > 1;
}
static bool firstlook(void)                                                             /* the game turns everybody to where the view is longest: things that stand beside the four see to it that it is the right way */
{
    for (int k = 0; k < 4; k++) for (int d = 0; d < 4; d++) {
        const int far = sight(s_startc[k], s_startd); int i = s_startc[k], best = -1, score = 99;
        if (d == s_startd || sight(i, d) < far) continue;
        for (int n = 1; n <= far; n++) { i = stepc(i, d); if (i >= 0 && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && !(C1[i] & (C_BLOCK | C_AUX | C_WATER)) && stands(i)) { const int v = abs(n - 3) + (cuts(i) ? 20 : 0); if (v < score) { score = v; best = i; } } }
        if (best < 0) { snprintf(s_why, sizeof s_why, "Startblick von %d,%d geht nach %d", cx(s_startc[k]), cy(s_startc[k]), d); FAIL(s_why); }
        C1[best] = C_BLOCK | C_FLOOR | (uint32_t)B_SCENERY << 11;
    }
    return true;
}

/* ================================================================ what is in the rooms */
static const uint8_t AMMO[][2] = { { 40, 250 }, { 47, 150 }, { 38, 250 }, { 39, 150 }, { 50, 100 }, { 49, 50 }, { 51, 200 }, { 45, 90 }, { 46, 50 }, { 41, 40 }, { 48, 64 } };
static const uint8_t HEAL[] = { 64, 64, 64, 54, 55, 57, 58, 59, 61, 63, 66, 65 };
static const uint8_t GUNS[][2] = { { 16, 6 }, { 11, 54 }, { 7, 54 }, { 10, 54 }, { 17, 2 }, { 14, 54 }, { 20, 32 }, { 19, 50 }, { 25, 65 }, { 5, 100 }, { 13, 128 }, { 8, 40 }, { 3, 200 } };
static const uint8_t PSI[][2] = { { 87, 5 }, { 107, 3 }, { 108, 3 }, { 86, 5 }, { 100, 5 }, { 85, 5 }, { 97, 3 } };        /* never 91 and 92: they undo force fields and build bridges */
enum { G_AMMO, G_HEAL, G_GUN, G_PSI, G_GRENADE };
static void ware(int what, int depth, int *id, int *n, int *pic)                        /* depth 0..3: the later in the mission, the better the guns */
{
    int k;
    switch (what) {
    case G_HEAL: *id = HEAL[b_rn((int)sizeof HEAL)]; *n = 0; *pic = 3; break;
    case G_GUN: k = b_rn(4 + 3 * depth); if (k > 12) k = 12; *id = GUNS[k][0]; *n = GUNS[k][1]; *pic = 6; break;
    case G_PSI: k = b_rn((int)(sizeof PSI / sizeof *PSI)); *id = PSI[k][0]; *n = PSI[k][1]; *pic = 5; break;
    case G_GRENADE: k = b_pct(75); *id = k ? 27 : 26; *n = k ? 6 : 3; *pic = 2; break;
    default: k = b_rn((int)(sizeof AMMO / sizeof *AMMO)); *id = AMMO[k][0]; *n = AMMO[k][1]; *pic = 2; break;
    }
}
static int goods(void) { const int k = b_rn(100), m = 3 * want.monsters; return k < 42 + m ? G_AMMO : k < 72 + 2 * m ? G_HEAL : k < 86 + m ? G_GUN : k < 92 + m / 2 ? G_PSI : G_GRENADE; }        /* the more monsters, the more of it is ammunition and medicine */
static void b_box(int x, int y, int z, int id, int n)
{
    const int i = b_abs(x, y, z); int a = id, b = n, pic = 5, k;
    if (i < 0 || (C1[i] & (C_BLOCK | C_AUX)) || (s_fl[i] & F_FIX)) { badat("Behaelter passt nicht", i); return; }
    if (!id) { k = goods(); ware(k, 1, &a, &b, &pic); }
    boxat(i, a, b, pic);
}
static void b_egg(int x, int y, int z, int fight)
{
    const int i = b_abs(x, y, z);
    if (i < 0 || s_negg1 >= 64 || (C1[i] & (C_BLOCK | C_AUX)) || (s_fl[i] & F_FIX)) { badat("Ei passt nicht", i); return; }
    s_fl[i] |= F_TAKEN; s_egg1[s_negg1].cell = i; s_egg1[s_negg1++].fight = fight;
}
static int s_rc[CELLS], s_rc0[MAXROOM + 2], s_in[CELLS];                                /* the cells of every room, one room after the other; steps from its entrances */
static bool vacant(int i, bool deep)
{
    return s_dist[i] >= 0 && !(C1[i] & (C_BLOCK | C_AUX | C_OPAQUE)) && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && stands(i) && FLOORT(C1[i]) != 1 && FLOORT(C1[i]) != 2 && (deep || !wetc(i) || WATERT(C1[i]) < 2);
}
static void byroom(void)
{
    static int q[CELLS]; int n[MAXROOM + 2] = { 0 };
    for (int i = 0; i < CELLS; i++) n[s_rm[i] + 1 <= MAXROOM + 1 ? s_rm[i] + 1 : 0]++;
    s_rc0[0] = 0; for (int r = 1; r <= MAXROOM + 1; r++) s_rc0[r] = s_rc0[r - 1] + n[r];
    int p[MAXROOM + 2]; memcpy(p, s_rc0, sizeof p);
    for (int i = 0; i < CELLS; i++) s_rc[p[s_rm[i]]++] = i;
    for (int i = 0; i < CELLS; i++) s_in[i] = -1;
    for (int r = 1; r <= s_nroom; r++) {
        int h = 0, t = 0;
        int low = -1;
        for (int k = s_rc0[r]; k < s_rc0[r + 1]; k++) { int i = s_rc[k]; if (s_dist[i] < 0) continue; if (low < 0 || s_dist[i] < s_dist[low]) low = i; if (stairlo(i) && s_in[i] < 0) { s_in[i] = 0; q[t++] = i; } for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j >= 0 && s_rm[j] != r && s_dist[j] >= 0) { if (s_in[i] < 0) { s_in[i] = 0; q[t++] = i; } } } }
        if (!t && low >= 0) { s_in[low] = 0; q[t++] = low; }
        while (h < t) { int i = q[h++]; for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j >= 0 && s_rm[j] == r && s_dist[j] >= 0 && s_in[j] < 0) { s_in[j] = s_in[i] + 1; q[t++] = j; } } }
    }
}
static int walls_(int i) { int n = 0; for (int d = 0; d < 4; d++) { int j = stepc(i, d); n += j < 0 || (C1[j] & C_BLOCK) || rimc(j); } return n; }
static void furniture(void)                                                             /* what a task brings along; always two cells apart, so that no way is closed */
{
    for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int w = q->x1 - q->x0 + 1, h = q->y1 - q->y0 + 1;
        if (q->way || w < 3 || h < 3 || (q->task != T_GARDEN && q->task != T_GRAVES && q->task != T_GEAR)) continue;
        for (int y = q->y0; y <= q->y1; y++) for (int x = q->x0; x <= q->x1; x++) {
            const int i = ci(x, y, q->z), ex = x - q->x0 < q->x1 - x ? x - q->x0 : q->x1 - x, ey = y - q->y0 < q->y1 - y ? y - q->y0 : q->y1 - y;
            if (s_rm[i] != r || (C1[i] & (C_BLOCK | C_AUX)) || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) || !stands(i)) continue;
            if (q->task == T_GEAR) { if (((ex == 0) ^ (ey == 0)) && ((ex + ey) & 1) && walls_(i) == 1) { C1[i] |= C_BLOCK | (uint32_t)B_PIPE << 11; if (q->h > 1 && airy(i + AREA)) C1[i + AREA] = C_BLOCK | (uint32_t)B_PIPE << 11; } continue; }
            if (!(ex & 1) || !(ey & 1)) continue;
            if (q->task == T_GARDEN) C1[i] = (C1[i] & (C_WATER | 3u << 17)) | C_BLOCK | C_FLOOR | (uint32_t)B_SCENERY << 11;
            else C1[i] |= C_AUX | (uint32_t)(((x + y) >> 1) & 1 ? 14 : 15) << 28;       /* old bones */
        }
    }
}
static int mirrored(const Room *q, int i, int how) { return ci(how & 1 ? q->x0 + q->x1 - cx(i) : cx(i), how & 2 ? q->y0 + q->y1 - cy(i) : cy(i), cz(i)); }
static int towards(int i, int j) { int a = abs(cx(i) - cx(j)), b = abs(cy(i) - cy(j)); return cz(i) != cz(j) ? 9 : a > b ? a : b; }
static int solutionin(int r) { for (int l = 0; l < s_nlock; l++) if (s_lock[l].sol >= 0) { int i = s_lock[l].sol; if (s_rm[i] == r) return i; for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j >= 0 && s_rm[j] == r) return j; } } return -1; }
/* the best cells of a room for n eggs or containers. The score is the same on both sides of the room, and what is chosen is chosen on both sides: formations, never scattered */
static int choose(int r, int n, bool eggs, int *out)
{
    static int sc[CELLS]; static uint8_t by[CELLS]; const Room *q = &s_room[r]; const bool lone = q->way && q->task == T_WAY; const int sol = eggs && q->task == T_GUARD ? solutionin(r) : -1, twist = b_rn(2), axis = q->x1 - q->x0 >= q->y1 - q->y0 ? 1 : 2; int m = 0;
    for (int k = s_rc0[r]; k < s_rc0[r + 1]; k++) {
        const int i = s_rc[k], ex = cx(i) - q->x0 < q->x1 - cx(i) ? cx(i) - q->x0 : q->x1 - cx(i), ey = cy(i) - q->y0 < q->y1 - cy(i) ? cy(i) - q->y0 : q->y1 - cy(i), w = walls_(i), in = s_in[i] < 0 ? 0 : s_in[i] > 9 ? 9 : s_in[i];
        sc[i] = -1000;
        if (!vacant(i, q->wet) || s_dist[i] < (eggs ? 8 : 7) || (eggs && in < 1 && !lone)) continue;
        int s = 0;
        if (eggs) switch (q->task) {
        case T_NEST: s = in * 6 + (((ex + ey + twist) & 1) ? 0 : 9); break;
        case T_GUARD: s = sol >= 0 ? 60 - 7 * towards(i, sol) + (((ex + ey) & 1) == twist ? 6 : 0) - (i == sol ? 90 : 0) : in * 5 + (((ex + ey) & 1) ? 0 : 6); break;
        case T_CELLS: s = w * 12 + in; break;
        case T_WAY: s = w * 8 + in; break;
        case T_GARDEN: case T_GRAVES: s = ((ex + ey) & 1 ? 14 : 0) + in * 2; break;
        default: s = (w ? 16 : 0) + (((ex + ey) & 1) == twist ? 10 : 0) + in * 2; break;
        } else {
            s = w * 10 + (w >= 3 ? 25 : 0) + in * 2;
            if (q->task == T_STORE) s = (ey & 1 ? 0 : 14) + (w ? 6 : 0) + in;
            if (q->task == T_GRAVES) s = (ey & 1 ? 12 : 0) + w * 3 + in;
        }
        sc[i] = s * 8;
    }
    if (eggs) memset(by, 0, sizeof by);
    while (m < n) {
        int best = -1;
        for (int k = s_rc0[r]; k < s_rc0[r + 1]; k++) { const int i = s_rc[k]; if (sc[i] > -1000 && (best < 0 || sc[i] > sc[best])) best = i; }
        if (best < 0) break;
        const int two[2] = { best, mirrored(q, best, axis) };
        for (int k = 0; k < 2 && m < n; k++) {
            const int c = two[k]; if (c < 0 || (k && c == best) || s_rm[c] != r || sc[c] == -1000) continue;
            if (k && (sc[c] < sc[best] - 40 || (eggs && !lone && n < 6 && towards(c, best) > 2))) continue;       /* few eggs stay together */
            out[m++] = c; sc[c] = -1000;
            for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) {              /* the next one: at the right distance */
                const int j = ci(cx(c) + a, cy(c) + b, cz(c)); if (j < 0 || s_rm[j] != r || sc[j] == -1000) continue;
                const int far = abs(a) > abs(b) ? abs(a) : abs(b);
                if (lone) sc[j] -= eggs ? 200 : 90;
                else if (eggs) { if (!by[j]) { by[j] = 1; sc[j] += 600; } sc[j] += far == 2 ? 30 : (q->task == T_NEST || abs(a) + abs(b) == 2) ? 14 : -50; }
                else if (q->task == T_STORE) sc[j] += far == 1 && !b ? 24 : 0;
                else sc[j] -= far == 1 ? 30 : 10;
            }
        }
    }
    return m;
}
/* how much life there may be while the eggs are being laid: decides only how many packs of the strong family there are and the sharks; how strong everything is in the end, temper() says */
static const int LIVES[3][3] = { { 3000, 7000, 12000 }, { 5000, 11000, 18000 }, { 7000, 16000, 25000 } };
static int s_eggc[256];                                                                 /* where they lie */
static int s_life;                                                                      /* of those that are there already */
static int lifeof(int type) { const uint8_t *q = g_fast.p + 141960 + type * 22; return q[0] << 8 | q[1]; }
enum { SWIMMERS = 17 };                                                                 /* the family that lives in deep water and nowhere else */
static int onland(bool strong) { const int a = strong ? s_strong : s_weak, b = strong ? s_weak : s_strong; return a == SWIMMERS ? b : a; }
static int kindfor(int family, int fight, int n, int life)                              /* as strong as this beat wants it, but n of them must not have more life together */
{
    const int stage = want.monsters + (family != onland(false) ? -(fight < 4) : (fight >= 4) + (fight == 2) - (fight <= 1)); int t = (family - 1) * 4 + (stage < 0 ? 0 : stage > 3 ? 3 : stage);
    while (t % 4 && lifeof(t) * n > life) t--;
    return t;
}
static int montypeof(int fight) { return fight <= 2 ? kindfor(onland(false), fight, 1, 9999) : kindfor(onland(true), fight, 6, LIVES[want.size][want.monsters]); }
static void eggat(int i, int type, unsigned hatch, bool shell)
{
    C1[i] |= C_AUX; C2[i] = (uint32_t)type << 12 | hatch << 20; if (!shell) C3[i] |= 1u << 28;
    s_fl[i] |= F_TAKEN; if (s_neggs < 256) s_eggc[s_neggs] = i; s_neggs++; s_life += lifeof(type);
}
/* shares of a number by weight: whoever has least for its weight gets the next; what comes as a group begins with three */
static int deal(int left, const int *w, const int *cap, const int *least, int *got, int n)
{
    while (left > 0) {
        int b = 0; int64_t best = 0;
        for (int r = 1; r <= n; r++) { const int more = got[r] ? 1 : least[r]; if (w[r] <= 0 || got[r] + more > cap[r] || more > left) continue; const int64_t v = (int64_t)w[r] * 100000 / (got[r] + more); if (v > best) { best = v; b = r; } }
        if (!b) break;
        const int more = got[b] ? 1 : least[b]; got[b] += more; left -= more;
    }
    return left;
}
static bool deadend(int i)                                                              /* one way in, walls on the other sides */
{
    int n = 0;
    if (s_dist[i] < 0 || !stands(i)) return false;
    for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j < 0) continue; if (s_dist[j] >= 0) n++; else if (kind(j) == B_SCENERY || kind(j) == B_PIPE || (airy(j) && !rimc(j))) return false; }
    return n == 1;
}
static bool somethingat(int i)
{
    if (i < 0) return false;
    const int b = kind(i), a = thing_(i);
    return b == B_EXIT || b == B_TELEPORT || b == B_REPEL || b >= 16 || s_lf[i] || (b < 0 && a >= 0 && a <= 11) || (C1[i] & C_MOVES) || (b == B_WALL && ((C1[i] & C_PANEL) || s_sg[i])) || (b < 0 && (C1[i] & C_FLOOR) && FLOORT(C1[i]) == 1);
}
/* ---- the way of the mission: from the start to the nearest solution, from there to the next one and at last to the exit */
static int s_off[CELLS];                                                                /* steps off this way */
enum { NEAR = 6 };                                                                      /* so near to it a room is entered: for what lies in it, or because its monsters come */
static int s_walk[CELLS], s_walked;                                                     /* how many cells of this way lie before a cell (off the way: before the place where one leaves it), -1 = never reached */
static uint8_t s_onway[CELLS];
static void mission(void)
{
    const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0; uint32_t mask = 0; int at = -1; static int way[CELLS];
    memset(s_onway, 0, sizeof s_onway); memset(s_walk, -1, sizeof s_walk); s_walked = 0;
    for (int leg = 0; leg <= s_nlock; leg++) {
        int goal = -1, by = -1, n = 0;
        open_(mask, WADE); s_qn = 0; memset(s_vis, -1, sizeof s_vis);
        if (at < 0) for (int k = 0; k < 4; k++) visit(s_startc[k], -1); else visit(at, -1);
        spread_(0, WADE);
        if (s_vis[s_exitc] >= 0) goal = s_exitc;
        else for (int l = 0; l < s_nlock; l++) if (!s_lock[l].extra && !(mask >> l & 1)) {
            const int B = s_lock[l].sol;
            for (int d = s_lock[l].by == BY_BUTTON ? 0 : 4; d < 5; d++) { const int j = d < 4 ? stepc(B, d) : B; if (j >= 0 && s_vis[j] >= 0 && (d == 4 || s_held[j]) && (goal < 0 || s_vis[j] < s_vis[goal])) { goal = j; by = l; } }
        }
        if (goal < 0) break;
        for (int i = goal; i >= 0 && n < CELLS; i = s_from[i]) way[n++] = i;
        while (n > 0) { const int i = way[--n]; if (!s_onway[i]) { s_onway[i] = 1; s_walk[i] = s_walked++; } }
        if (by < 0) break;
        mask |= 1u << by; at = goal;
    }
    reach(all, WADE);
    for (int n = 0; n < s_qn; n++) { const int i = s_q[n]; s_off[i] = 0; if (!s_onway[i]) { s_walk[i] = s_from[i] < 0 ? 0 : s_walk[s_from[i]]; s_off[i] = s_from[i] < 0 ? 1 : s_off[s_from[i]] + 1; } }
}
/* What one of them costs four people who have to get past it, in hundredths of the full bar of one: played with every kind on the same 28 maps, two of each place (life alone says little: a skeleton
 * of 150 runs away, a white alien of 400 shoots three balls at once). Everything together over 700 is the end of the four. Family 17 stands for itself, its number is guessed */
static const uint16_t HARM[19][4] = {
    { 2, 4, 8, 90 }, { 50, 130, 300, 600 }, { 290, 440, 600, 150 }, { 1, 1, 2, 4 }, { 14, 29, 63, 104 }, { 70, 373, 633, 1484 }, { 28, 125, 210, 300 }, { 3, 4, 4, 12 }, { 3, 10, 15, 39 }, { 2, 1, 2, 5 }, { 7, 17, 21, 25 }, { 1, 2, 3, 2 }, { 11, 26, 59, 20 }, { 430, 749, 1329, 1500 }, { 54, 105, 160, 235 }, { 2, 2, 3, 11 }, { 30, 30, 30, 30 }, { 2, 3, 4, 7 }, { 16, 35, 56, 126 } };
static int harmof(int type) { return type < 76 ? HARM[type >> 2][type & 3] : 999; }
/* how much of that lies on the way of the mission: the slider for monsters. Tuned so that the player of tests/durchspielen.c gets through maps of middle size in about 90, 60 and 40 of 100 runs,
 * with easy monsters in 98, 95 and 80; the kinds, the strength and the size of the packs follow from it, the number of eggs does not */
static const int HARMS[3][3] = { { 600, 1250, 1900 }, { 750, 1700, 2400 }, { 850, 1900, 2700 } }, FIGHTS[3] = { 105, 295, 470 };       /* all together, and percent for the hardest single fight */
enum { WORST = 600 };                                                                   /* and no single one is worse than this: 700 is the end of the four */
static const uint8_t MEETS[15] = { 97, 110, 125, 97, 72, 90, 100, 80, 105, 120, 122, 97, 98, 95, 90 };      /* percent: in some places more of it stays behind walls and doors nobody opens */
typedef struct { int n, awake, walk, want, cap, pick; bool way, guard, strong, wild, swim; } Pack;     /* wild: may be of the strong family */
static void temper(void)                                                                /* how strong every group is: more from the arrival to the exit, most where something is guarded, together what the slider asks for */
{
    static Pack p[256]; static uint8_t mark[CELLS]; static int stk[CELLS], num[CELLS]; int np = 0, kinds_[8], nk = 0, sum = 0, all = 0, from = 20, most = 8; const int goal = HARMS[want.size][want.monsters] * MEETS[want.env * 3 + want.place] / 100, weak = onland(false), strong = onland(true);
    /* groups: what lies at most two cells apart, also in two rooms; each of one kind */
    memset(p, 0, sizeof p); memset(mark, 0, sizeof mark); memset(num, -1, sizeof num);
    for (int e = 0; e < s_neggs && e < 256; e++) if (!mark[s_eggc[e]]) {
        Pack *g = &p[np]; int h = 0, n = 0, swims = 0, hard_ = 0; g->walk = 100; mark[s_eggc[e]] = 1; stk[n++] = s_eggc[e];
        while (h < n) {
            const int c = stk[h++], r = s_rm[c], type = C2[c] >> 12 & 255; num[c] = np; swims += (type >> 2) + 1 == SWIMMERS; hard_ += (type >> 2) + 1 == strong && strong != weak; g->n++;
            bool woken = false; for (int l = 0; l < s_nlock; l++) woken |= (s_lock[l].what == LK_EGG && (c == s_lock[l].cell[0] || (s_lock[l].n > 1 && c == s_lock[l].cell[1]))) || (s_lock[l].also == LK_EGG && c == s_lock[l].alsoc);
            g->awake += woken || C2[c] >> 20 != 0xFFF; g->guard |= woken || (r && solutionin(r) >= 0); g->way |= woken || s_onway[c]; g->wild |= woken || (r && s_beat[s_room[r].beat].fight >= 2 && !(s_room[r].way && s_room[r].task == T_WAY));
            const int k = s_walk[c] < 0 || !s_walked ? 50 : s_walk[c] * 100 / s_walked, far = s_dist[c] < 20 ? 0 : s_dist[c] < 30 ? 20 : 100, m = k < far ? k : far; if (m < g->walk) g->walk = m;      /* nor is anything strong a few steps from the arrival, however short the way */
            if (r) g->way |= s_room[r].off <= NEAR;
            for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) { const int j = ci(cx(c) + a, cy(c) + b, cz(c)); if (j >= 0 && !mark[j] && thing_(j) == 0 && !(C1[j] & C_BLOCK)) { mark[j] = 1; stk[n++] = j; } }
        }
        g->swim = swims * 2 > g->n; g->strong = hard_ * 2 > g->n; np++;
    }
    /* the eight kinds of the two families, the mildest first */
    for (int k = 0; k < (strong == weak ? 4 : 8); k++) { const int t = ((k < 4 ? weak : strong) - 1) * 4 + (k & 3); int q = nk++; while (q > 0 && harmof(kinds_[q - 1]) > harmof(t)) { kinds_[q] = kinds_[q - 1]; q--; } kinds_[q] = t; }
    for (int g = 0; g < np; g++) if (!p[g].swim) { p[g].want = p[g].awake * (40 + p[g].walk) * (p[g].guard ? 3 : 2); if (p[g].way) all += p[g].want; }
    if (all < 1) all = 1;
    #define MAY(g, k) (p[g].strong || (kinds_[k] >> 2) + 1 == weak || (p[g].wild && p[g].walk >= from && p[g].n <= most))
    #define COST(g, k) (p[g].awake * harmof(kinds_[k]) * (20 + p[g].awake) / 25)              /* twenty at once are worse than four times five */
    for (int g = 0; g < np; g++) if (!p[g].swim) {
        Pack *q = &p[g]; q->want = (int)((int64_t)goal * q->want / all); q->cap = q->walk < 12 ? 30 + 10 * want.monsters : (q->walk < 30 ? 110 : q->walk < 50 ? 170 : q->guard || q->walk > 80 ? 300 : 230) * FIGHTS[want.monsters] / 100 * MEETS[want.env * 3 + want.place] / 100; if (q->cap > WORST) q->cap = WORST;
        for (int k = 1; k < nk; k++) if (MAY(g, k) && COST(g, k) <= q->cap && (!MAY(g, q->pick) || abs(COST(g, k) - q->want) < abs(COST(g, q->pick) - q->want))) q->pick = k;
        if (q->way) sum += COST(g, q->pick);
    }
    for (int turn = 0, wide = 0; turn < 200; turn++) {                                  /* one step up or down at a time, where it is missing most */
        int b = -1, bk = 0, bs = 0, many = 0, wilds = 0; const bool up = sum < goal;
        for (int g = 0; g < np; g++) if (!p[g].swim) { many += p[g].n; if ((kinds_[p[g].pick] >> 2) + 1 != weak) wilds += p[g].n; }
        for (int g = 0; g < np; g++) if (!p[g].swim && p[g].way && p[g].awake) {
            int k = p[g].pick; do k += up ? 1 : -1; while (k >= 0 && k < nk && (!MAY(g, k) || harmof(kinds_[k]) == harmof(kinds_[p[g].pick])));
            if (k < 0 || k >= nk || (up && COST(g, k) > p[g].cap)) continue;
            if (up && (kinds_[k] >> 2) + 1 != weak && (kinds_[p[g].pick] >> 2) + 1 == weak && wilds + p[g].n > many / 2) continue;       /* the weak family stays the larger one */
            const int to = sum + COST(g, k) - COST(g, p[g].pick), s = up ? p[g].want * 100 / (COST(g, k) + 1) : COST(g, p[g].pick) * 100 / (p[g].want + 1);
            if (abs(to - goal) < abs(sum - goal) && (b < 0 || s > bs)) { b = g; bk = k; bs = s; }
        }
        if (b < 0) {                                                                    /* still far too harmless: larger groups may be of the strong family, too, and the fights harder */
            if (sum * 10 > goal * 9 || wide++ > 2) break;
            from = 12; most += 5; for (int g = 0; g < np; g++) if (p[g].walk >= 12) { p[g].cap += p[g].cap / 8; if (p[g].cap > WORST) p[g].cap = WORST; }
            continue;
        }
        sum += COST(b, bk) - COST(b, p[b].pick); p[b].pick = bk;
    }
    #undef MAY
    #undef COST
    s_life = 0;
    for (int e = 0; e < s_neggs && e < 256; e++) { const int c = s_eggc[e], g = num[c]; int t = C2[c] >> 12 & 255; if (!p[g].swim) t = kinds_[p[g].pick]; else if ((t >> 2) + 1 != SWIMMERS) t = (SWIMMERS - 1) * 4; C2[c] = (C2[c] & ~(255u << 12)) | (uint32_t)t << 12; s_life += lifeof(t); }
}
static bool lacks(int off) { if (s_gate) { s_misfit = 50 + off; g_genwhy = s_why; } return s_gate; }       /* too little room for what the sliders want: while other dice may do better the attempt fails, then the map takes what fits */
static bool furnish(void)
{
    static const int EGGS[3][3][2] = { { { 12, 20 }, { 22, 35 }, { 38, 55 } }, { { 18, 28 }, { 34, 50 }, { 55, 75 } }, { { 25, 38 }, { 45, 65 }, { 72, 95 } } };
    static const int BOXES[3][3][2] = { { { 12, 18 }, { 20, 30 }, { 32, 45 } }, { { 16, 24 }, { 28, 40 }, { 44, 60 } }, { { 22, 32 }, { 38, 52 }, { 58, 80 } } };
    static const int FIGHT[5] = { 0, 2, 4, 7, 11 }, STOCK[4] = { 0, 3, 7, 14 };
    int w[MAXROOM + 1] = { 0 }, cap[MAXROOM + 1] = { 0 }, least[MAXROOM + 1] = { 0 }, got[MAXROOM + 1] = { 0 }, cell[200];
    const int *re = EGGS[want.size][want.monsters], *rb = BOXES[want.size][want.gear], eggs = b_span(re[0] + 1, re[1] - 1), boxes = b_span(rb[0] + 1, rb[1] - 1);
    byroom();
    for (int r = 1; r <= s_nroom; r++) { Room *q = &s_room[r]; q->area = 0; q->start = false; for (int k = s_rc0[r]; k < s_rc0[r + 1]; k++) { q->area += vacant(s_rc[k], q->wet) && s_dist[s_rc[k]] >= 8; q->start |= s_dist[s_rc[k]] == 0; } }
    mission(); for (int r = 1; r <= s_nroom; r++) { s_room[r].off = 99; for (int k = s_rc0[r]; k < s_rc0[r + 1]; k++) if (s_walk[s_rc[k]] >= 0 && s_off[s_rc[k]] < s_room[r].off) s_room[r].off = s_off[s_rc[k]]; }
    /* eggs: those the place has set, then the lonely ones, then shares */
    for (int k = 0; k < s_negg1; k++) { eggat(s_egg1[k].cell, montypeof(s_egg1[k].fight), 0, true); }
    for (int l = 0; l < s_nlock; l++) { if (s_lock[l].what == LK_EGG) for (int k = 0; k < s_lock[l].n; k++) eggat(s_lock[l].cell[k], montypeof(4), 0xFFF, true); if (s_lock[l].also == LK_EGG) eggat(s_lock[l].alsoc, montypeof(4), 0xFFF, true); }
    /* the strong family in small packs, those that guard something first, as long as the map may have so much life; everything else is of the weak one */
    const int budget = LIVES[want.size][want.monsters], weak = onland(false), strong = onland(true); int left = 0; bool pack[MAXROOM + 1] = { false };
    for (int r = 1; r <= s_nroom && (s_weak == SWIMMERS || s_strong == SWIMMERS); r++) if (s_room[r].task == T_POOL && s_room[r].wet && s_room[r].area >= 4) {
        int n = 1 + want.monsters + (s_room[r].area > 20); if (n > s_room[r].area / 3) n = s_room[r].area / 3; if (n > eggs / 4) n = eggs / 4; if (n > 2 && s_walk[s_rc[s_rc0[r]]] * 100 < s_walked * 12) n = 2;
        const int m = choose(r, n, true, cell), type = kindfor(SWIMMERS, 3, n, budget / 4);
        for (int k = 0; k < m; k++) eggat(cell[k], type, b_rn(3) ? 0 : 0xFFE, true);
        s_room[r].eggs += m; pack[r] = true;
    }
    const int crowd = eggs - s_neggs; int lone = 0;                                     /* eggs that lie by themselves: those in the ways */
    for (int round = 0; round < 4; round++) for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int f = s_beat[q->beat].fight, t = q->task;
        if (pack[r] || q->alone || q->way || q->wet || q->area < 6 || q->area > 45 || f != 4 - round / 2 || (t == T_GUARD) != !(round & 1) || t == T_NONE || t == T_REST || t == T_STORE || t == T_POOL) continue;
        int n = 3 + (b_rn(3) < want.monsters) + (want.monsters > 1); if (n > q->area / 2) n = q->area / 2;
        const int rest = budget - s_life - crowd * lifeof(kindfor(weak, 2, crowd, budget / 2)), type = kindfor(strong, f, n, rest);
        if (strong == weak || lifeof(type) * n > rest || n > eggs - s_neggs) continue;
        const int m = choose(r, n, true, cell);
        for (int k = 0; k < m; k++) { const int h = b_rn(100), shut = b_rn(2); eggat(cell[k], type, h < 82 ? 0 : h < 92 ? 0xFFE : 0xFFF, shut); }
        s_room[r].eggs += m; pack[r] = true;
    }
    for (int pass = 0; pass < 3 && s_neggs < eggs; pass++) {
    left = eggs - s_neggs; memset(w, 0, sizeof w); memset(cap, 0, sizeof cap); memset(got, 0, sizeof got);
    for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int f = s_beat[q->beat].fight, a = q->area, t = q->task;
        if (!f || !a || pack[r] || t == T_NONE || t == T_REST || t == T_STORE || t == T_POOL || q->wet) continue;
        if (q->alone) { if (!pass) { got[r] = 1; left--; } continue; }
        if (q->way && t == T_WAY) { w[r] = a >= 5 ? FIGHT[1] * (1 + (want.monsters > 0)) * (a < 12 ? a : 12) * 3 / 4 : 0; cap[r] = a / 6; least[r] = 1; continue; }
        if (a < 5) continue;
        w[r] = FIGHT[f] * (6 + (a < 40 ? a : 40)) * (q->off <= 1 ? 2 : 1); least[r] = f > 1 ? 3 : 1;
        cap[r] = t == T_NEST || t == T_CELLS ? a / 2 : t == T_GUARD ? a * 2 / 5 : a / 3;
        if (cap[r] > 8 + 4 * want.monsters + f) cap[r] = 8 + 4 * want.monsters + f;
        if (f <= 1 && cap[r] > 2 + want.monsters) cap[r] = 2 + want.monsters;
        if (pass) { cap[r] += cap[r] / 2 - q->eggs; least[r] = 1; }                    /* what found no place where it should have stood */
    }
    left = deal(left, w, cap, least, got, s_nroom);
    if (left > 0) { for (int r = 1; r <= s_nroom; r++) cap[r] += cap[r] / 2 + (cap[r] > 2); left = deal(left, w, cap, least, got, s_nroom); }
    if (pass < 2) {                                                                     /* more than a third of them alone is no plan: the rest goes to the groups */
        int one = lone, most = eggs * 36 / 100;
        #define LONE_(r) (got[r] && ((s_room[r].way && s_room[r].task == T_WAY) || got[r] < 3) && !s_room[r].eggs && !s_room[r].alone)
        for (int r = 1; r <= s_nroom; r++) if (LONE_(r)) one += got[r];
        while (one > most) { int b = 0; for (int r = 1; r <= s_nroom; r++) if (LONE_(r) && (!b || got[r] > got[b])) b = r; if (!b) break; got[b]--; cap[b] = got[b]; one--; left++; if (!got[b]) w[b] = 0; }
        left = deal(left, w, cap, least, got, s_nroom);
        for (int r = 1; r <= s_nroom; r++) if (LONE_(r)) lone += got[r];
    }
    for (int r = 1; r <= s_nroom; r++) if (got[r]) {
        const int f = s_beat[s_room[r].beat].fight, m = choose(r, got[r], true, cell), type = kindfor(weak, s_room[r].way && s_room[r].task == T_WAY && f > 2 ? 2 : f, crowd, budget * 3 / 5);
        for (int k = 0; k < m; k++) { const int h = b_rn(100), s = b_rn(2); eggat(cell[k], type, s_room[r].alone || h < 82 ? 0 : h < 92 ? 0xFFE : 0xFFF, s); }
        s_room[r].eggs += m;
    }
    }
    if (s_neggs < re[0]) { snprintf(s_why, sizeof s_why, "nur Platz fuer %d von %d Eiern", s_neggs, eggs); if (lacks(100 - s_neggs * 100 / re[0])) return false; }
    temper();
    /* containers: at the start, at the ends of the ways, then shares */
    int near = 0, id, num, pic; bool unit = want.gear == 0;
    for (int i = 0; i < CELLS; i++) near += thing_(i) >= 2 && thing_(i) <= 6 && !(C1[i] & C_BLOCK) && s_dist[i] >= 0 && s_dist[i] <= 6;
    for (int tries = 0; near < 3 && tries < 6; tries++) {
        int b = -1, bs = -1;
        for (int i = 0; i < CELLS; i++) { if (s_dist[i] < 1 || s_dist[i] > 5 || !vacant(i, false)) continue; int s = walls_(i) * 5 + b_rn(5) + (s_dist[i] > 1 ? 4 : 0); if (s > bs) { bs = s; b = i; } }
        if (b < 0) break;
        if (!unit) { id = 79; num = 0; pic = 5; unit = true; } else { const int g = near & 1 ? G_AMMO : G_HEAL; ware(g, 0, &id, &num, &pic); }      /* 79 draws the automap */
        boxat(b, id, num, pic); near++;
    }
    if (near < 2 || near > 4) { snprintf(s_why, sizeof s_why, "%d Behaelter an der Ankunft", near); FAIL(s_why); }
    int ends = 0; left = boxes - s_nbox;
    for (int l = 0; l < s_nlock; l++) if (s_lock[l].extra && s_lock[l].what != LK_EGG) {                                  /* what lies behind a treasure lock is worth opening it */
        int have = 0; reach(((1u << s_nlock) - 1) & ~(1u << l), WADE);
        for (int i = 0; i < CELLS; i++) have += s_vis[i] < 0 && s_dist[i] >= 0 && thing_(i) >= 2 && thing_(i) <= 6 && !(C1[i] & C_BLOCK);
        for (; have < 1 + (want.gear > 0); have++) {
            int b = -1; for (int i = 0; i < CELLS; i++) if (s_vis[i] < 0 && s_dist[i] >= 0 && vacant(i, false) && (b < 0 || s_dist[i] > s_dist[b])) b = i;
            if (b < 0) break;
            const int g = goods(); ware(g, 3, &id, &num, &pic); boxat(b, id, num, pic); left--;
        }
    }
    for (int i = 0; i < CELLS && left > 0; i++) {
        if (!deadend(i)) continue;
        if (s_dist[i] < 7) {                                                            /* no more finds where one arrives: in the open a tree stands there */
            bool busy = somethingat(i) || !s_dist[i]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); busy |= j >= 0 && (somethingat(j) || !s_dist[j]); }
            if (!busy && (s_fl[i] & F_SKY) && !(s_fl[i] & (F_FIX | F_TAKEN)) && !(C1[i] & (C_AUX | C_WATER))) C1[i] = C_BLOCK | C_FLOOR | (uint32_t)B_SCENERY << 11;
            continue;
        }
        bool paid = somethingat(i); int spot = vacant(i, true) ? i : -1;             /* also at the bottom of the water */
        for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j < 0) continue; paid |= somethingat(j); if (spot < 0 && s_dist[j] >= 7 && vacant(j, true)) spot = j; }
        if (paid || spot < 0) continue;
        const int dp = s_dist[spot] / 25, g = goods(); ware(g, dp > 3 ? 3 : dp, &id, &num, &pic); boxat(spot, id, num, pic); ends++; left--;
    }
    if (ends > boxes * 3 / 4) { snprintf(s_why, sizeof s_why, "zu viele Sackgassen: %d bei %d Behaeltern", ends, boxes); if (lacks(ends * 100 / boxes - 75)) return false; }
    memset(got, 0, sizeof got); memset(w, 0, sizeof w);
    for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int st = STOCK[s_beat[q->beat].stock], t = q->task; int a = q->area - q->eggs;
        if (a < 1 || q->start) continue;
        w[r] = t == T_STORE ? (st + 12) * (8 + (a < 24 ? a : 24)) : t == T_NONE ? st : q->way ? st * (a < 8 ? a : 8) / 4 : st * (6 + (a < 16 ? a : 16)); least[r] = 1;
        if (t == T_REST) w[r] = w[r] * 2 + 20;
        cap[r] = t == T_STORE ? a / 2 : q->way ? a / 9 : a / 6 + 1;
    }
    left = deal(left, w, cap, least, got, s_nroom);
    if (left > 0) { for (int r = 1; r <= s_nroom; r++) cap[r] += cap[r] / 2 + (cap[r] > 2); left = deal(left, w, cap, least, got, s_nroom); }
    for (int r = 1; r <= s_nroom; r++) if (got[r]) {
        const int m = choose(r, got[r], false, cell), dp = s_nbeat > 1 ? s_room[r].beat * 4 / s_nbeat : 0; int g = 0;
        for (int k = 0; k < m; k++) {
            if (k % 3 == 0 || s_room[r].task != T_STORE) { g = goods(); if (s_room[r].task == T_STORE && g == G_PSI) g = G_AMMO; ware(g, dp > 3 ? 3 : dp, &id, &num, &pic); }        /* the same thing side by side, as somebody would put it there */
            boxat(cell[k], id, num, pic);
        }
        s_room[r].items = m;
    }
    if (s_nbox < rb[0]) { snprintf(s_why, sizeof s_why, "nur Platz fuer %d von %d Behaeltern", s_nbox, boxes); if (lacks(100 - s_nbox * 100 / rb[0])) return false; }
    /* barriers: no monster leaves its room before somebody has stood in its door; a room that narrows in between counts as two */
    halls();
    static uint8_t any[MAXROOM + 1], anyh[CELLS]; memset(any, 0, sizeof any); memset(anyh, 0, sizeof anyh);
    for (int i = AREA; i < CELLS; i++) if (thing_(i) == 0 && !(C1[i] & C_BLOCK)) { any[s_rm[i]] = 1; if (s_hall[i]) anyh[s_hall[i]] = 1; }
    for (int i = AREA; i < CELLS; i++) {
        if (s_dist[i] < 0 || !s_rm[i] || !(any[s_rm[i]] || (s_hall[i] && anyh[s_hall[i]]))) continue;
        for (int d = 0; d < 4; d++) {
            int j = stepc(i, d); if (j < 0) continue;
            const bool out = any[s_rm[i]] && s_rm[j] != s_rm[i], outh = s_hall[i] && anyh[s_hall[i]] && s_hall[j] != s_hall[i];
            if (!out && !outh) continue;
            if (thing_(i) == 8 + d) j += AREA; else if (i >= AREA && kind(i - AREA) == 16 + ((d + 2) & 3)) j -= AREA;
            if (!hard(j) && !rimc(j)) C3[j] |= 1u << 29;
        }
    }
    return true;
}

/* ================================================================ trying something out: save, build, look, take back */
#define STATE(F) F(C1) F(C2) F(C3) F(s_fl) F(s_sg) F(s_sgid) F(s_lk) F(s_ow) F(s_lf) F(s_rm) F(s_room) F(s_beat) F(s_lock) F(s_lift) F(s_door) F(s_sw) F(s_crate) F(s_tele) F(s_flood) F(s_plate) F(s_btn) F(s_egg1) F(s_startc) F(s_site) \
    F(s_nroom) F(s_newest) F(s_nbeat) F(s_now) F(s_nlock) F(s_nkey) F(s_nlift) F(s_ndoor) F(s_nsw) F(s_ncrate) F(s_ntele) F(s_nflood) F(s_nplate) F(s_nbtn) F(s_negg1) F(s_startd) F(s_exitc) F(s_weak) F(s_strong) F(s_nstairs) \
    F(s_neggs) F(s_nbox) F(s_nsite) F(s_sgn) F(s_poolr) F(s_poolz) F(s_poolq) F(s_bad)         /* everything a call of the kit can change, but not the dice. New counters belong in here */
#define FIELD_(v) __typeof__(v) m_##v;
#define PUT_(v) memcpy(&s_old[slot].m_##v, &v, sizeof v);
#define GET_(v) memcpy(&v, &s_old[slot].m_##v, sizeof v);
static struct { STATE(FIELD_) } s_old[SLOTS]; static bool s_oldthere[SLOTS];
static void b_save(int slot) { if (slot < 0 || slot >= SLOTS) { bad("b_save: Platz 0 bis 3"); return; } STATE(PUT_) s_oldthere[slot] = true; }
static void b_undo(int slot) { if (slot < 0 || slot >= SLOTS || !s_oldthere[slot]) { bad("b_undo ohne b_save"); return; } STATE(GET_) images(); }
static bool ground(void)                                                                /* water and roofs as at the end, then kinds() */
{
    if (s_nsite != 1) FAIL("b_site ohne b_end");
    if (!s_startc[0]) FAIL("kein Start");
    if (!floods()) return false;
    roofs(); kinds();
    return true;
}
static bool sound_(void)
{
    const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0; uint32_t f;
    if (!ground() || !masonry()) return false;
    reach(all, DRY);
    for (int i = AREA; i < CELLS; i++) if (s_rm[i] && s_vis[i] < 0 && airy(i) && stands(i) && !s_room[s_rm[i]].wet && !(s_fl[i] & F_HOLLOW)) FAIL(whyat("nicht erreicht", i));
    for (int k = 0; k < s_nlift; k++) if (s_vis[ci(s_lift[k].x, s_lift[k].y, s_lift[k].z0)] < 0) FAIL("Aufzug nicht erreicht");
    if (s_exitc < 0) return true;
    if (s_vis[s_exitc] < 0) FAIL("Ausgang nicht erreicht");
    return goeson(all, 0, WADE, &f);
}
static bool b_sound(void) { static uint32_t c[CELLS]; if (s_bad) { g_genwhy = s_bad; return false; } memcpy(c, C1, sizeof c); const bool ok = sound_(); memcpy(C1, c, sizeof c); return ok; }
static bool b_solved(void)
{
    static uint32_t c[CELLS]; if (s_bad) { g_genwhy = s_bad; return false; }
    if (s_exitc < 0) FAIL("kein Ausgang");
    memcpy(c, C1, sizeof c); bool ok = ground();
    if (ok) { reach(s_nlock ? (1u << s_nlock) - 1 : 0, WADE); memcpy(s_dist, s_vis, sizeof s_dist); ok = solvable(); }
    memcpy(C1, c, sizeof c);
    return ok;
}

/* ================================================================ signs: which picture, and how many */
static const uint8_t SIGN[][5] = {                                                      /* pictures of the five donor maps: forest, ruins, station, alien, spaceport; 255 = none that fits. Never 31, the name of a computer; knife and fork only where people work */
    [SG_NONE] = { 255, 255, 255, 255, 255 }, [SG_EXIT] = { 7, 7, 7, 8, 7 }, [SG_EXITL] = { 8, 8, 8, 18, 8 }, [SG_EXITR] = { 9, 9, 9, 17, 9 }, [SG_LOCK] = { 24, 24, 24, 4, 24 }, [SG_OPEN] = { 25, 25, 25, 255, 255 },
    [SG_WARN] = { 17, 17, 17, 3, 17 }, [SG_RAYS] = { 20, 20, 20, 6, 20 }, [SG_FOOD] = { 255, 255, 14, 255, 255 }, [SG_HOLD] = { 6, 6, 6, 4, 6 }, [SG_LASER] = { 255, 255, 21, 22, 21 }, [SG_FUSION] = { 255, 255, 16, 6, 5 },
    [SG_PUSH] = { 23, 23, 23, 23, 23 }, [SG_WHIRL] = { 19, 19, 19, 24, 19 }, [SG_EYE] = { 17, 18, 18, 24, 30 }, [SG_WATER] = { 17, 26, 26, 20, 26 }, [SG_MONSTER] = { 17, 15, 15, 22, 15 }, [SG_ASK] = { 29, 28, 28, 24, 29 },
    [SG_STORE] = { 255, 255, 255, 7, 6 }, [SG_NO0] = { 0, 0, 0, 255, 0 }, [SG_NO1] = { 1, 1, 1, 13, 1 }, [SG_NO2] = { 2, 2, 2, 12, 2 }, [SG_NO3] = { 3, 3, 3, 11, 3 }, [SG_NO4] = { 4, 4, 4, 255, 4 } };
enum { SIGNS = 20 };                                                                    /* on a map of the original; more of them, and none of them leads anybody anywhere */
static int signclass(int i)                                                             /* 0 stays whatever happens: exit, locks, numbers, buttons; 1 says something about the room or the lock beside it; 2 breaks up a way one cell wide, 3 is only for the eye */
{
    const int g = s_sg[i];
    if (g == SG_EXIT || g == SG_EXITL || g == SG_EXITR || g == SG_LOCK || g == SG_OPEN || g == SG_PUSH || g == SG_HOLD || (g >= SG_NO0 && g <= SG_NO4)) return 0;
    if (g == SG_STORE || g == SG_FOOD || g == SG_MONSTER || g == SG_WATER) return 1;
    for (int l = 0; l < s_nlock; l++) if ((s_lock[l].cell[0] >= 0 && towards(i, s_lock[l].cell[0]) <= 2) || (s_lock[l].sol >= 0 && towards(i, s_lock[l].sol) <= 2)) return 1;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && s_dist[j] >= 0 && !s_hall[j]) return 2; }
    return 3;
}
static void signs(void)                                                                 /* after s_dist: takes away what has no picture or hangs where nobody sees it, then what is too much, evenly over the map */
{
    static struct { int cell, id, n, kind; bool in; } g[CELLS / 8]; int ng = 0, left = SIGNS; halls();
    for (int i = 0; i < CELLS; i++) if (s_sg[i]) {
        bool seen = false; for (int d = 0; d < 4 && hard(i); d++) { const int j = stepc(i, d); seen |= j >= 0 && !hard(j) && !rimc(j); }
        if (!seen || (C1[i] & C_PANEL) || SIGN[s_sg[i]][want.env] > 31) { s_sg[i] = 0; continue; }
        const int c = signclass(i); if (!c) { left--; continue; }
        int k = 0; while (k < ng && !(s_sgid[i] && g[k].id == s_sgid[i])) k++;
        if (k == ng) { if (ng >= CELLS / 8) { s_sg[i] = 0; continue; } g[ng].cell = i; g[ng].id = s_sgid[i]; g[ng].n = 0; g[ng].kind = c; g[ng++].in = false; }
        g[k].n++; if (c < g[k].kind) g[k].kind = c;
    }
    if (left < SIGNS * 3 / 10) left = SIGNS * 3 / 10;                                   /* a few always */
    for (int c = 1; c < 4; c++) for (;;) {                                              /* always the one farthest from those that stay */
        int b = -1, far = -1;
        for (int k = 0; k < ng; k++) if (!g[k].in && g[k].kind == c && g[k].n <= left) { int v = 99; for (int m = 0; m < ng; m++) if (g[m].in) { const int w = abs(cx(g[k].cell) - cx(g[m].cell)) + abs(cy(g[k].cell) - cy(g[m].cell)) + 6 * abs(cz(g[k].cell) - cz(g[m].cell)); if (w < v) v = w; } if (v > far) { far = v; b = k; } }
        if (b < 0) break;
        g[b].in = true; left -= g[b].n;
    }
    for (int i = 0; i < CELLS; i++) if (s_sg[i] && signclass(i)) {
        bool stay = false; for (int k = 0; k < ng && !stay; k++) stay = g[k].in && (g[k].id ? g[k].id == s_sgid[i] : g[k].cell == i);
        if (!stay) s_sg[i] = 0xFF;
    }
    for (int i = 0; i < CELLS; i++) if (s_sg[i] == 0xFF) {                              /* a niche without its sign gets something that stands in it */
        s_sg[i] = 0;
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); bool bare = j >= 0 && deadend(j) && s_dist[j] >= 7 && !(s_fl[j] & (F_FIX | F_KEEP | F_TAKEN)) && !(C1[j] & (C_BLOCK | C_AUX | C_WATER)) && !somethingat(j) && kind(stepc(j, d)) != B_WALL;
            for (int e = 0; e < 4 && bare; e++) { const int k = stepc(j, e); bare = k < 0 || !hard(k) || !s_sg[k]; }
            if (!bare) continue;
            C1[j] = (C1[j] & M_FLOOR) | C_BLOCK | (want.env ? C_FLOOR | (uint32_t)B_SCENERY << 11 : (uint32_t)B_PIPE << 11); s_dist[j] = -1;
        }
    }
}

/* ================================================================ from the first line of a place to the finished buffer */
static void b_reset(void)                                                               /* solid rock below, air above */
{
    if (!s_next[0][0]) for (int i = -1; i < CELLS; i++) for (int d = 0; d < 4; d++) s_next[i + 1][d] = (int16_t)(i < 0 ? -1 : ci(cx(i) + DX[d], cy(i) + DY[d], cz(i)));
    memset(C1, 0, sizeof C1); memset(C2, 0, sizeof C2); memset(C3, 0, sizeof C3);
    memset(s_fl, 0, sizeof s_fl); memset(s_sg, 0, sizeof s_sg); memset(s_lk, 0, sizeof s_lk); memset(s_ow, 0, sizeof s_ow); memset(s_lf, 0, sizeof s_lf); memset(s_rm, 0, sizeof s_rm); memset(s_cr, 0, sizeof s_cr);
    for (int i = 0; i < GROUND * AREA; i++) C1[i] = C_BLOCK | C_OPAQUE;
    s_nroom = s_newest = s_nbeat = s_nlock = s_nkey = s_nlift = s_ndoor = s_nsw = s_ncrate = s_ntele = s_nflood = s_nplate = s_nbtn = s_negg1 = s_nstairs = s_neggs = s_nbox = 0;
    s_poolr = 0; memset(s_oldthere, 0, sizeof s_oldthere); memset(s_beat, 0, sizeof s_beat); s_sgn = 0; s_sgsame = false; memset(s_sgid, 0, sizeof s_sgid);
    s_exitc = -1; for (int k = 0; k < 4; k++) s_startc[k] = 0;
    s_startd = 0; s_weak = s_map[530]; s_strong = s_map[531]; s_bad = NULL; s_misfit = 0; s_life = 0; g_genwhy = NULL;
    s_site[0] = (Site){ MW, MW, SYM_NONE, { 1, 0, 0, 0, 1, 0, 0, false } }; s_nsite = 1; images();
}
static bool b_ok(void) { if (s_bad) { g_genwhy = s_bad; return false; } return true; }
/* ---- the figures of docs/kartenorte.md, counted cell by cell as tests/gentest.c counts them on the finished map */
enum { SYM_SKIP, SYM_ENOUGH, SYM_EXACT };
static int surface(int i)                                                               /* water one sees: nothing wet above it, somebody can stand in it or at its edge. Returns how many quarters deep it is there, 0 = none */
{
    if (!wetc(i) || hard(i) || kind(i) == B_CRATE || (i + AREA < CELLS && wetc(i + AREA) && !hard(i + AREA))) return 0;
    bool near = s_vis[i] >= 0 || (i + AREA < CELLS && s_vis[i + AREA] >= 0); int q = 0;
    for (int d = 0; d < 4 && !near; d++) { const int j = stepc(i, d); near = j >= 0 && (s_vis[j] >= 0 || (j + AREA < CELLS && s_vis[j + AREA] >= 0)); }
    for (; near && i >= 0 && wetc(i) && !hard(i); i -= AREA) q += (int)WATERT(C1[i]) + 1;
    return q;
}
static void tally(Figures *F, int sym, bool things)                                     /* kinds() has to be up to date; things: eggs and containers are there already. Leaves in s_vis what is reached (COUNT) */
{
    static uint8_t S[MH][AREA], P[AREA], W[AREA], done[AREA], egg[CELLS]; static int rm[CELLS], q[CELLS], size[CELLS / 4 + 2], col[CELLS / 4 + 2], row[CELLS / 4 + 2], pil[AREA], pc[AREA]; int nr = 0, area = 0, cor = 0, runs = 0, good = 0, n[MH] = { 0 }, doors = 0, big = 0;
    #define IN_(A, x, y) ((x) >= 0 && (y) >= 0 && (x) < MW && (y) < MW && (A)[(y) * MW + (x)])
    #define THING_(i) (kind(i) == B_EXIT || kind(i) == B_TELEPORT || kind(i) == B_REPEL || s_lf[i] || (airy(i) && thing_(i) >= 0 && thing_(i) <= 11) || kind(i) >= 16 || (C1[i] & C_MOVES) || (hard(i) && ((C1[i] & C_PANEL) || s_sg[i])) || (airy(i) && (C1[i] & C_FLOOR) && FLOORT(C1[i]) == 1))
    memset(F, 0, sizeof *F); reach(s_nlock ? (1u << s_nlock) - 1 : 0, COUNT);
    for (int i = 0; i < CELLS; i++) { const int z = cz(i); rm[i] = 0; S[z][i % AREA] = s_vis[i] >= 0; n[z] += s_vis[i] >= 0; doors += kind(i) >= B_DOOR; F->crates += (C1[i] & C_MOVES) != 0; const int w = surface(i); F->pond += w > 0; F->water += w; }
    for (int z = 0; z < MH; z++) {
        const uint8_t *s = S[z]; const int o = z * AREA; int np = 0, e = 0, f = 0, parts = 0; const bool count = n[z] >= 6;
        F->cells += n[z]; if (!n[z]) continue;
        for (int a = 0; a < AREA; a++) { const int k = kind(o + a), x = a % MW, y = a / MW; P[a] = s[a]; if ((k == B_SCENERY || k == B_PIPE) && (IN_(s, x + 1, y) || IN_(s, x - 1, y) || IN_(s, x, y + 1) || IN_(s, x, y - 1))) P[a] = 1; if (k >= B_DOOR) P[a] = 0; }
        memset(W, 0, sizeof W);
        for (int y = 0; y < MW - 1; y++) for (int x = 0; x < MW - 1; x++) { const int a = y * MW + x; if (P[a] && P[a + 1] && P[a + MW] && P[a + MW + 1]) W[a] = W[a + 1] = W[a + MW] = W[a + MW + 1] = 1; }
        if (count) for (int a = 0; a < AREA; a++) { area += P[a] || (s[a] && kind(o + a) >= B_DOOR); cor += P[a] && !W[a]; }
        for (int a = 0; a < AREA; a++) if (W[a] && !rm[o + a]) {                        /* open spaces */
            int h = 0, t = 0; rm[o + a] = ++nr; q[t++] = a;
            while (h < t) { const int p = q[h++]; for (int d = 0; d < 4; d++) { const int x = p % MW + DX[d], y = p / MW + DY[d]; if (IN_(W, x, y) && !rm[o + y * MW + x]) { rm[o + y * MW + x] = nr; q[t++] = y * MW + x; } } }
            size[nr] = t; col[nr] = row[nr] = 0; if (!big || t > size[big]) big = nr;
        }
        memset(done, 0, sizeof done);                                                   /* columns: up to four cells with the same space all around */
        for (int a = 0; a < AREA; a++) if (!done[a] && !s[a] && !rimc(o + a)) {
            int h = 0, t = 0, id = 0; bool ok = true, air = true; done[a] = 1; q[t++] = a;
            while (h < t) {
                const int p = q[h++]; air = air && kind(o + p) < 0;
                for (int d = 0; d < 4; d++) {
                    const int x = p % MW + DX[d], y = p / MW + DY[d], j = y * MW + x; if (x < 0 || y < 0 || x >= MW || y >= MW) { ok = false; continue; }
                    if (s[j]) { if (!rm[o + j] || (id && rm[o + j] != id)) ok = false; id = rm[o + j]; } else if (!done[j]) { if (rimc(o + j)) ok = false; done[j] = 1; q[t++] = j; }
                }
            }
            if (ok && id && t <= 4 && !air) { pil[np] = q[0]; pc[np++] = id; col[id]++; }
        }
        for (int i = 0; i < np; i++) { bool ok = false; for (int j = 0; j < np && !ok; j++) if (i != j && pc[i] == pc[j]) { const int dx = abs(pil[i] % MW - pil[j] % MW), dy = abs(pil[i] / MW - pil[j] / MW); ok = (!dx && dy <= 7) || (!dy && dx <= 7); } row[pc[i]] += ok; }
        for (int dir = 0; dir < 2; dir++) for (int a = 0; a < MW; a++) for (int b = 0, run = 0; b <= MW; b++) {
            const int x = dir ? a : b, y = dir ? b : a;
            if (b < MW && IN_(P, x, y) && !W[y * MW + x] && !IN_(s, x + dir, y + !dir) && !IN_(s, x - dir, y - !dir)) run++; else { if (run >= 3) { runs++; good += run <= 5; } run = 0; }
        }
        if (!count) continue;
        F->levels++; if (n[z] > n[F->main]) F->main = z;
        memset(done, 0, sizeof done);
        for (int a = 0; a < AREA; a++) if (s[a]) {
            const int x = a % MW, y = a / MW; e += IN_(s, x + 1, y) + IN_(s, x, y + 1); f += IN_(s, x + 1, y) && IN_(s, x, y + 1) && IN_(s, x + 1, y + 1);
            if (done[a]) continue;
            int h = 0, t = 0; parts++; done[a] = 1; q[t++] = a;
            while (h < t) { const int p = q[h++]; for (int d = 0; d < 4; d++) { const int X = p % MW + DX[d], Y = p / MW + DY[d]; if (IN_(s, X, Y) && !done[Y * MW + X]) { done[Y * MW + X] = 1; q[t++] = Y * MW + X; } } }
        }
        F->loops += parts - (n[z] - e + f);
        for (int a = 0; a < AREA && things; a++) if (s[a]) {                            /* dead ends, and whether anything is there */
            const int i = o + a; int ways = 0; bool skip = false, pay = THING_(i) || (i + AREA < CELLS && s_vis[i + AREA] >= 0);
            for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j < 0) continue; if (s_vis[j] >= 0) ways++; else skip |= kind(j) == B_SCENERY || kind(j) == B_PIPE || (airy(j) && !rimc(j)); pay |= THING_(j); }
            if (ways == 1 && !skip) { F->ends++; F->paid += pay; }
        }
    }
    for (int k = 1; k <= nr; k++) if ((size[k] >= 45 || k == big) && row[k] > F->pillars) F->pillars = row[k];
    for (int a = 0; a < MH; a++) for (int b = a + 1; b < MH; b++) if (n[a] >= 40 && n[b] >= 40) { int k = 0, u = 0; for (int i = 0; i < AREA; i++) { k += S[a][i] && S[b][i]; u += S[a][i] || S[b][i]; } if (k * 100 / u > F->alike) F->alike = k * 100 / u; }
    F->hall = big ? size[big] : 0; F->narrow = area ? cor * 100 / area : 0; F->straight = runs ? good * 100 / runs : 100; F->doors = F->cells ? doors * 1000 / F->cells : 0; F->lifts = s_nlift;
    if (things) {                                                                       /* eggs that lie at most two cells from the next one of three or more */
        memset(egg, 0, sizeof egg);
        for (int i = 0; i < CELLS; i++) if (airy(i) && thing_(i) == 0) { F->eggs++; if (egg[i]) continue; int h = 0, t = 0; egg[i] = 1; q[t++] = i; while (h < t) { const int c = q[h++]; for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) { const int j = ci(cx(c) + a, cy(c) + b, cz(c)); if (j >= 0 && !egg[j] && airy(j) && thing_(j) == 0) { egg[j] = 1; q[t++] = j; } } } if (t >= 3) F->grouped += t; }
    }
    if (sym && n[F->main]) {                                                            /* the axes of the largest level: mirrored, turned by half, turned by a quarter */
        const uint8_t *s = S[F->main]; const int most = n[F->main], stop = sym == SYM_EXACT ? most + 1 : (80 * most + 99) / 100; int best = 0;
        for (int a = 10; a <= 34; a++) for (int m = 0; m < 2; m++) { int k = 0; for (int i = 0; i < AREA; i++) if (s[i]) { const int x = m ? i % MW : a - i % MW, y = m ? a - i / MW : i / MW; k += IN_(s, x, y); } if (k > best) best = k; }
        for (int a = 12; a <= 32 && best < stop; a++) for (int b = 12; b <= 32; b++) {
            int k = 0, r = 0; const bool turn = !((a + b) & 1);
            for (int i = 0; i < AREA; i++) if (s[i]) { const int x = i % MW, y = i / MW; k += IN_(s, a - x, b - y); if (turn) r += IN_(s, (a + b) / 2 - y, (b - a) / 2 + x); }
            if (k > best) best = k;
            if (r > best) best = r;
        }
        F->symmetry = best * 100 / most;
    }
    #undef THING_
}
static void b_figures(Figures *F) { static uint32_t old[CELLS]; memcpy(old, C1, sizeof old); if (floods()) { kinds(); tally(F, SYM_EXACT, true); } memcpy(C1, old, sizeof old); }
static int pondmin(void) { return want.water == 1 ? b_by(8, 10, 12, want.size) : want.water == 2 ? b_by(16, 20, 24, want.size) : 0; }
/* does the map keep to them? 0 = yes, else how far it is off, in percent of the limits, and s_why names them. things: furnished already */
static int misfit(bool things)
{
    const int place = want.env * 3 + want.place; const bool wild = place == 1 || place == 4 || place == 5 || place == 9; int lo, hi, sum = 0; char *o = s_why; const char *const end = s_why + sizeof s_why; Figures F;
    b_range(&lo, &hi); tally(&F, wild ? SYM_SKIP : SYM_ENOUGH, things);
    #define SAY_(name, v, l, h) do { const int v_ = (v), l_ = (l), h_ = (h), off = v_ < l_ ? (l_ - v_) * 100 / (l_ ? l_ : 1) + 1 : v_ > h_ ? (v_ - h_) * 100 / (h_ ? h_ : 1) + 1 : 0; if (off) { sum += off; if (o < end) o += snprintf(o, (size_t)(end - o), "%s%s %d (%d-%d)", o == s_why ? "Mass: " : ", ", name, v_, l_, h_); } } while (0)
    SAY_("Felder", F.cells, lo, hi); SAY_("Ebenen", F.levels, b_by(3, 5, 7, want.levels), b_by(4, 6, 10, want.levels)); SAY_("Wege", F.narrow, 30, 45); SAY_("gerade", F.straight, 50, 100);
    SAY_("Halle", F.hall, want.size ? 80 : 45, AREA); SAY_("Rundwege", F.loops, 6, 999); SAY_("Saeulen", F.pillars, 4, 999); SAY_("Deckung", F.alike, 0, 60); SAY_("Tueren", F.doors, 0, 30);
    SAY_("Aufzuege", F.lifts, 1, 6); SAY_("Kisten", F.crates, want.puzzles > 0, 999); SAY_("Wasser", F.pond, pondmin(), want.water ? 9999 : 0); if (want.water == 2) SAY_("Wassertiefe", F.water, 2 * pondmin(), 9999);
    if (!wild) SAY_("Symmetrie", F.symmetry, 80, 100);
    if (things) { SAY_("Sackgassen mit Inhalt", F.ends ? F.paid * 100 / F.ends : 100, 80, 100); SAY_("Eier in Gruppen", F.eggs ? F.grouped * 100 / F.eggs : 100, 55, 100); }
    return sum;
}
/* ---- water where the slider asks for it and the place has made none or too little */
static int b_wet(int q)
{
    static uint8_t seen[CELLS]; static int st[CELLS], best[AREA]; const int need = pondmin(); int bn = 0, bs = 1 << 20, all = 0;
    kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, COUNT); memset(seen, 0, sizeof seen);
    for (int i = 0; i < CELLS; i++) all += surface(i) > 0;
    for (int i = AREA; i < GROUND * AREA; i++) {
        if (seen[i] || s_vis[i] < 0 || !airy(i)) continue;
        int h = 0, t = 0, n = 0, glass = 0; bool ok = true; seen[i] = 1; st[t++] = i;
        while (h < t) {                                                                 /* everything open on this level that hangs together; it has to be tight */
            const int c = st[h++], k = kind(c); n += k < 0 && s_vis[c] >= 0;
            if (wetc(c) || rimc(c) || (k < 0 && !stands(c)) || k == B_EXIT || k == B_TELEPORT || !s_vis[c] || s_lk[c + AREA] || s_lk[c - AREA] || (kind(c + AREA) >= B_DOOR)) ok = false;
            glass += kind(c - AREA) == B_REPEL;
            for (int d = 0; d < 4; d++) { const int j = stepc(c, d); if (j < 0) ok = false; else if ((!hard(j) || s_lk[j]) && !seen[j]) { seen[j] = 1; st[t++] = j; } }     /* doors and walls that vanish stand in the water: both sides are wet */
        }
        if (!ok) continue;
        const int v = n < need ? 10000 - n : abs(n - 2 * need) + 4 * cz(i) + (glass ? 400 : 0); if (v < bs) { bs = v; bn = t; memcpy(best, st, (size_t)t * sizeof *st); }
    }
    for (int k = 0; k < bn; k++) C1[best[k]] |= wetness(q);
    return bn ? all + bn : 0;
}

static bool b_finish(void)                                                              /* water, roofs, checks, furnishing */
{
    if (s_nsite != 1) FAIL("b_site ohne b_end");
    if (s_exitc < 0) FAIL("kein Ausgang");
    if (!s_startc[0]) FAIL("kein Start");
    if (!floods()) return false;
    for (int k = 0, n = want.water ? 1 : 0; n && k < 4; k++) { if (!k) { kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, COUNT); n = 0; for (int i = 0; i < CELLS; i++) n += surface(i) > 0; } if (n >= pondmin()) break; n = b_wet(want.water); }
    if (!firstlook()) return false;
    furniture(); roofs();
    if (!masonry()) return false;
    for (int z = GROUND; z < MH; z++) for (int a = 0; a < AREA; a++) if ((a % MW == 0 || a / MW == 0 || a % MW == MW - 1 || a / MW == MW - 1) && !C1[z * AREA + a]) C1[z * AREA + a] = C_OPAQUE;       /* the rim of the map shows sky */
    for (int k = 0; k < 4; k++) if (!airy(s_startc[k]) || !stands(s_startc[k]) || rimc(s_startc[k])) FAIL("Startfeld nicht frei");
    for (int k = 0; k < s_nplate; k++) if (C1[s_plate[k].under] & C_PANEL || s_sg[s_plate[k].under]) FAIL("Tafel unter einem Bodenschalter");
    const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0;
    kinds(); reach(all, WADE); if (pockets()) { kinds(); reach(all, WADE); } memcpy(s_dist, s_vis, sizeof s_dist);
    if (s_vis[s_exitc] < 0) FAIL("kein Weg zum Ausgang");
    for (int k = 0; k < s_nlift; k++) { const int i = ci(s_lift[k].x, s_lift[k].y, s_lift[k].z0); if (s_vis[i] < 0) FAIL(whyat("Aufzug unerreichbar", i)); }
    for (int k = 0; k < s_nlift; k++) for (int e = 0; e < 2; e++) {                      /* the button that calls it: somebody has to stand before it from outside, not where a staircase begins */
        const LiftT *l = &s_lift[k]; const int i = ci(l->x, l->y, e ? l->z1 : l->z0), front = stepc(i, e ? l->d1 : l->d0); bool ok = false;
        for (int b = 0; b < s_nbtn && !ok; b++) for (int d = 0; d < 4 && !ok; d++) {
            const int f = stepc(s_btn[b].cell, d); if (f < 0 || f == i || s_vis[f] < 0 || (thing_(f) >= 8 && thing_(f) <= 11)) continue;
            ok = f == front; for (int g = 0; g < 4 && !ok; g++) ok = stepc(s_btn[b].cell, g) == i;
        }
        if (!ok) FAIL(whyat("Rufknopf des Aufzugs verbaut", i));
    }
    if (!cavities()) return false;
    signs(); kinds();
    if (s_gate && (s_misfit = misfit(false))) FAIL(s_why);
    if (!solvable() || !furnish()) return false;
    kinds();
    if (s_gate && (s_misfit = misfit(true))) FAIL(s_why);                               /* what the furnishing has made of it */
    return true;
}
static void tiles(void)                                                                 /* the pictures of the automap, as the original sets them */
{
    static const uint8_t WALL[16] = { 23, 30, 37, 5, 29, 28, 3, 4, 38, 21, 27, 13, 19, 20, 11, 12 }, OPEN[3] = { 26, 33, 6 }, WET[3] = { 9, 2, 16 };
    for (int i = 0; i < CELLS; i++) {
        const uint32_t c = C1[i]; const int x = cx(i), y = cy(i), b = kind(i); int t = 0;
        if (b == B_WALL) {
            int p = 0;
            for (int d = 0; d < 4; d++) { int j = stepc(i, d); if (j < 0 || kind(j) == B_WALL || rimc(j)) p |= 8 >> d; }
            t = WALL[p];
        } else if (b == B_EXIT) t = 39;
        else if (b == B_SCENERY) t = 36;
        else if (b < 0 && !(c & C_OPAQUE) && ((c & C_FLOOR) || (i >= AREA && kind(i - AREA) == B_WALL))) {
            const bool n = y > 0 && kind(i - MW) == B_WALL, w = x > 0 && kind(i - 1) == B_WALL, wet = c & C_WATER;
            t = n && w ? (wet ? 22 : 24) : w ? (wet ? 8 : 32) : n ? (wet ? 1 : 25) : (wet ? WET : OPEN)[(x * 7 + y * 13 + cz(i)) % 3];
        }
        C2[i] = (C2[i] & ~63u) | (uint32_t)t;
    }
}
static int s_turn; static bool s_mirror;                                                /* how the whole map is laid down at the end */
static int turned(int i) { int x = cx(i), y = cy(i); if (s_mirror) x = MW - 1 - x; for (int k = 0; k < s_turn; k++) { int t = x; x = MW - 1 - y; y = t; } return idx3(x, y, cz(i)); }
static uint32_t turnword(uint32_t v)
{
    const int b = v & C_BLOCK ? (int)BLK(v) : -1, a = v & C_AUX ? (int)AUXT(v) : -1;
    #define TURND(d) ((((s_mirror ? 4 - (d) : (d)) & 3) + s_turn) & 3)
    if (a >= 8 && a <= 11) v = (v & 0x0FFFFFFFu) | (uint32_t)(8 + TURND(a - 8)) << 28;
    if (b >= 16 && b <= 19) v = (v & ~(63u << 11)) | (uint32_t)(16 + TURND(b - 16)) << 11;
    if (s_turn & 1) { if (a == 12 || a == 13) v ^= 1u << 28; if (b == 20 || b == 21) v ^= 1u << 11; }
    #undef TURND
    return v;
}
static void b_emit(void)                                                                /* signs, sky, tables; turned and mirrored into s_map */
{
    static uint32_t t1[CELLS], t2[CELLS], t3[CELLS]; static bool clear[AREA]; uint8_t *b = s_map + 542;
    for (int i = 0; i < CELLS; i++) if (s_sg[i] && hard(i) && !(C1[i] & C_PANEL)) {
        const int g = s_mirror && s_sg[i] == SG_EXITL ? SG_EXITR : s_mirror && s_sg[i] == SG_EXITR ? SG_EXITL : s_sg[i], n = SIGN[g][want.env];
        if (n < 32) C1[i] |= C_PANEL | (uint32_t)n << 23;
    }
    for (int k = 0; k < s_nbtn; k++) C1[s_btn[k].cell] |= (uint32_t)s_btn[k].sw << 23;
    for (int k = 0; k < s_nplate; k++) C1[s_plate[k].under] |= (uint32_t)s_plate[k].sw << 23;
    for (int k = 0; k < s_ntele; k++) C3[s_tele[k][0]] |= (uint32_t)turned(s_tele[k][1]) << 2;
    for (int a = 0; a < AREA; a++) clear[a] = true;
    for (int i = CELLS - 1; i >= 0; i--) { if (i >= GROUND * AREA || clear[i % AREA]) C3[i] |= 0x0Fu << 24; if ((C1[i] & C_FLOOR) || kind(i) == B_WALL || kind(i) == B_CRATE) clear[i % AREA] = false; }
    for (int i = 0; i < CELLS; i++) { const int j = turned(i); t1[j] = turnword(C1[i]); t2[j] = C2[i]; t3[j] = C3[i]; }
    memcpy(C1, t1, sizeof t1); memcpy(C2, t2, sizeof t2); memcpy(C3, t3, sizeof t3);
    tiles();
    for (int i = 0; i < CELLS; i++) { put32(b + 27936 + i * 4, C1[i]); put32(b + 27936 + 43240 + i * 4, C2[i]); put32(b + 27936 + 86480 + i * 4, C3[i]); }
    memset(b + 8398, 0, 9294 - 8398); memset(b + 9294, 0, 9616 - 9294); memset(b + 9616, 0, 384);
    for (int k = 0; k < s_nsw; k++) {
        uint8_t *q = b + 8398 + k * 28; q[0] = 255;
        for (int o = 0; o < 2; o++) if (s_sw[k].act[o]) { q[1 + o] = (uint8_t)s_sw[k].act[o]; put32(q + 4 + o * 4, s_sw[k].kind[o] == 0 ? 27936u + 4u * (uint32_t)turned(s_sw[k].arg[o]) : s_sw[k].kind[o] == 1 ? 9294u + 10u * (uint32_t)s_sw[k].arg[o] : 9616u + 12u * (uint32_t)s_sw[k].arg[o]); }
    }
    for (int k = 0; k < s_nlift; k++) { const LiftT *l = &s_lift[k]; uint8_t *q = b + 9294 + k * 10; put16(q, (unsigned)turned(ci(l->x, l->y, l->z0)) * 4); q[2] = (uint8_t)l->z0; q[3] = (uint8_t)l->z0; q[4] = (uint8_t)l->z1; q[6] = 1; }
    for (int k = 0; k < s_ndoor; k++) {
        const int c = turned(s_door[k].cell); uint8_t *q = b + 9616 + k * 12; const Lock *l = s_door[k].lock >= 0 ? &s_lock[s_door[k].lock] : NULL;
        put16(q, (unsigned)c * 4); put16(q + 6, C1[c] & 0xFFFF); q[8] = 0x12;
        if (l && l->what == LK_KEY) { q[3] = 3; q[10] = (uint8_t)l->key; }
        if (s_door[k].remote) q[11] = q[8] = 0xFF;        /* once open it stays so: whoever waits on the plate of a one-way door would stand before a shut one */
    }
    for (int k = 0; k < s_ncrate; k++) { const int c = turned(s_crate[k]); put16(s_map + 10544 + k * 6, (unsigned)c * 4); put32(s_map + 10546 + k * 6, C_BLOCK | C_OPAQUE | C_MOVES | (uint32_t)B_CRATE << 11); }
    for (int k = 0; k < 4; k++) { const int c = turned(s_startc[k]); b[128 + k * 3] = (uint8_t)cx(c); b[129 + k * 3] = (uint8_t)cy(c); b[130 + k * 3] = (uint8_t)cz(c); }
    s_map[530] = (uint8_t)s_weak; s_map[531] = (uint8_t)s_strong;
    GenInfo *g = &g_geninfo; const int e = turned(s_exitc), s = turned(s_startc[0]);
    g->exit[0] = cx(e); g->exit[1] = cy(e); g->exit[2] = cz(e); g->start[0] = cx(s); g->start[1] = cy(s); g->start[2] = cz(s);
    for (int r = 1; r <= s_nroom; r++) g->leaves += !s_room[r].way && s_room[r].area > 0;
    g->beats = s_nbeat; g->keys = s_nkey; g->doors = s_ndoor; g->stairs = s_nstairs; g->raised = s_nlift; g->eggs = s_neggs; g->items = s_nbox;
    for (int l = 0; l < s_nlock; l++) { g->buttons += s_lock[l].by != BY_KEY; g->locks += !s_lock[l].extra; }
}
