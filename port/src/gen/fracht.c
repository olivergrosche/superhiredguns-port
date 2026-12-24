/* The freight depot: a yard among store blocks, lift towers in its corners, and crates everywhere. The way out is the dispatch gate; one sees it at once, and it is shut.
 *
 * THE MISSION   one arrives in the yard before the thing that stands in it (a crane with a load on the hook, a wall of shelves, a freight train, a mountain of containers, a loading pit with a
 *               bridge that lacks a piece, the great hall with its racks) and sees the gate with EXIT behind it or beside it. Below lie the floors of the depot, each with a plan and a job of its
 *               own: the comb, a cellar of aisles with bays like the teeth of a comb, that has run full; racks with lanes between them; the sorting hall; cold stores along a passage; the
 *               office with a passage round it; a basin. What holds the gate shut is worked down there and up on the crane way: a crate that belongs on a weighbridge, a key, a button. Every
 *               solution shows at the gate or on the bridge. One goes down floor by floor, by stairs and small lifts; the lifts in the corner towers bring everybody back up into the yard,
 *               the deepest one through a door that opens from inside only. In the packing room one can rest. Whoever works the last seal wakes the guards at the gate.
 * THE CRATES    are the idea of the place. What stands on the floor can be pushed and pulled, what lies on plinths, shelves and wagons is cargo and stays. Crates stand about as cover, they bar
 *               short cuts between two rooms that are also reached otherwise, and on their lanes they work the weighbridges: behind a window or before the guards. A lane
 *               is as wide as its crate, nobody can lose it there or shut himself in.
 * WHAT CHANGES  six yards with their own first picture, each with sizes, heights and cargo by dice; gate (place, front, number of bolts); the towers; the crane way above; then how many floors lie
 *               below, which plans they have, how they are turned and where they lie; what is solved where, and how.
 * HOW           fracht_plan() rolls everything, fracht_yard() and the six forms draw the yard, fracht_floor() a floor, fracht_ways() what connects them, fracht_seals() the solutions; fracht_fill()
 *               adds side rooms in pairs until size and narrow ways are right. */

enum { FRACHT_PORTAL, FRACHT_SHELF, FRACHT_PIT, FRACHT_HALL, FRACHT_TRAIN, FRACHT_HEAP, FRACHT_FORMS };                 /* the yard */
enum { FRACHT_COMB, FRACHT_LANES, FRACHT_SORT, FRACHT_COLD, FRACHT_OFFICE, FRACHT_BASIN, FRACHT_PLANS };                /* the floors below */
enum { FRACHT_STORE, FRACHT_NEST, FRACHT_PEACE, FRACHT_SEAL };      /* what a chamber is for */
typedef struct { int x, y, z, d; bool set, used, block; } FrachtGoal;       /* a place where something can be solved: one stands at x, y and looks to d; block: at a block in the middle of a room */
static struct {
    int form, hw, y0, y1, top;      /* half the width of the yard, its rows, the height of the blocks round it */
    int sx, gx, front, nin;         /* the column where one arrives, column and front of the gate, the number of bolts in it */
    int crane, trolley, load;       /* row of the crane, where its load hangs, what it is */
    int e0, e1;                     /* rows of the exit and of the outermost bolt */
    int mw, m0, m1; bool climb;     /* the mountain; steps lead up it */
    int p0, p1;                     /* rows of the pit */
    int track, deep;                /* row of the train, how broad it is */
    int up; bool walk;              /* level of the crane way, 0 = none; one can walk on the crane */
    int ntower, tower[4]; bool used[4]; int tall;
    int nfl, z[5], plan[5], turn[5], look[5], big; bool tile[5]; int gap;
    int flood;                      /* the floor that has run full + 1 */
    int nseal, seal[4], what[4], gated[4]; bool lane[4];
    int nlane; bool peace;
    FrachtGoal goal[7];             /* of the floors, 5: up on the crane, 6: on the mountain */
    int yard;
} fracht_p;

static int fracht_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int fracht_span(int a, int b) { return b <= a ? a : a + fracht_rn(b - a + 1); }
static bool fracht_pct(int p) { return !want.safe && b_pct(p); }
static int fracht_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int fracht_high(int x0, int y0, int x1, int y1, int z) { return z > 1 && b_high(x0, y0, x1, y1, z, 3) > 2 ? 2 : 1; }      /* the roof has to stay rock, too: there may be water above it */

/* ---------------------------------------------------------------- the plan */
static void fracht_floors(void)
{
    const int lev = want.levels, size = want.size, wet = want.water, form = fracht_p.form;
    const int least = b_by(3, 5, 7, lev), most = b_by(4, 6, 9, lev); int used = 1 + (form == FRACHT_PIT) + (fracht_p.climb && lev), want_ = fracht_span(least, most);
    if (size == 2) want_ = most; else if (!size) want_ = least + (lev && fracht_pct(40));
    const int free_ = want_ - used; bool up = lev > 0 ? free_ > 2 : free_ > 2 || (free_ > 1 && fracht_pct(35)); if (lev && free_ == 2) up = false;
    fracht_p.up = up ? 14 : 0;
    int n = free_ - up; const int most_ = form == FRACHT_PIT || !size ? 4 : 5; if (n < 1) n = 1;
    bool basin = false; if (n > most_ || (lev && n > 2 && !(form == FRACHT_PIT && lev == 1) && (wet == 2 || fracht_pct(35)))) { basin = true; n--; }
    if (n > most_) n = most_;
    fracht_p.nfl = n; const int z0 = form == FRACHT_PIT ? 7 : n > 4 ? 9 : 8; fracht_p.gap = n > 3 ? 2 : 3; if (form != FRACHT_PIT && n < 4 && fracht_pct(30)) fracht_p.gap = 2;
    if (n < 4 && basin) fracht_p.gap = 3;
    for (int f = 0; f < n; f++) fracht_p.z[f] = z0 - fracht_p.gap * f;
    int plan[4] = { FRACHT_LANES, FRACHT_SORT, FRACHT_COLD, FRACHT_OFFICE }; if (!want.safe) b_mix(plan, 4);
    if (n < 4 && size && plan[0] == FRACHT_SORT) { plan[0] = plan[1]; plan[1] = FRACHT_SORT; }       /* a map with few floors needs its passages there */
    int comb = n - 1 - (n > 1 && !wet && fracht_pct(35)), sunk = -1; if (basin) { sunk = fracht_rn(n); if (sunk == comb) sunk = (sunk + 1) % n; if (sunk == comb) sunk = -1; }
    if (fracht_p.gap == 2 && sunk >= 0 && sunk < n - 1) {           /* below a basin the next floor lies one level deeper; then there is one floor less */
        if (2 * (n - 1) + 2 > (form == FRACHT_PIT ? 7 : 9)) { n--; if (sunk > n - 1) sunk = n - 1; comb = n - 1; if (sunk == comb) sunk = n > 1 ? 0 : -1; fracht_p.nfl = n; }
        const int need = 2 * (n - 1) + 1, top_ = form == FRACHT_PIT ? 7 : need + 1 > 8 ? 9 : 8; for (int f = 0; f < n; f++) fracht_p.z[f] = top_ - 2 * f - (f > sunk && sunk >= 0);
    }
    for (int f = 0, k = 0; f < n; f++) {
        const int turn = fracht_rn(4), look = fracht_rn(3); fracht_p.plan[f] = f == comb ? FRACHT_COMB : f == sunk ? FRACHT_BASIN : plan[k++ & 3];
        fracht_p.turn[f] = turn; fracht_p.look[f] = look; fracht_p.tile[f] = fracht_rn(4) > 0;
    }
    if (wet) fracht_p.flood = comb + 1;
    fracht_p.big = size == 2 ? 2 : size == 1 ? (n > 3 ? 0 : n > 2 ? 1 : 2) : n > 1 ? 0 : 1;
}
static void fracht_plan(void)
{
    memset(&fracht_p, 0, sizeof fracht_p);
    static const int FORM[8] = { FRACHT_PORTAL, FRACHT_SHELF, FRACHT_SHELF, FRACHT_PIT, FRACHT_PIT, FRACHT_HALL, FRACHT_TRAIN, FRACHT_HEAP };
    const int size = want.size, roll = FORM[fracht_rn(8)], other = fracht_rn(2), form = fracht_p.form = want.safe ? FRACHT_PORTAL : roll == FRACHT_PIT && !want.levels && size ? (other ? FRACHT_SHELF : FRACHT_PORTAL) : roll,      /* where few levels have to hold a large map none can be spared for a pit */
         more = fracht_rn(2), less = fracht_rn(2), deep = fracht_rn(3);
    int hw = 5, len = 14;
    switch (form) {
    case FRACHT_PORTAL: hw = b_by(5, 5, 6, size) + (more && size); len = b_by(12, 14, 15, size) + less; break;
    case FRACHT_HALL: hw = b_by(5, 5, 5, size) + (more && size); len = b_by(12, 13, 15, size) + less; break;
    case FRACHT_SHELF: hw = b_by(6, 7, 8, size) + (more && size == 1); len = b_by(9, 10, 12, size) + less; break;
    case FRACHT_PIT: hw = b_by(4, 5, 6, size) + more; len = b_by(13, 14, 15, size); break;
    case FRACHT_TRAIN: hw = b_by(7, 8, 9, size); len = b_by(10, 11, 12, size) + less; break;
    default: hw = b_by(6, 7, 8, size); len = b_by(12, 13, 14, size);
    }
    fracht_p.hw = hw; fracht_p.y1 = 20; fracht_p.y0 = 21 - len;
    /* the bolts */
    const int n = fracht_p.nseal = want.safe ? 1 : want.puzzles == 0 ? 1 : want.puzzles == 1 ? 2 : 3; const bool pit = form == FRACHT_PIT;
    fracht_p.nin = pit ? (n > 1) : n == 1 ? 1 : n == 2 ? 1 + fracht_pct(45) : 2;
    int kind[3] = { LK_KEY, LK_SWITCH, LK_FIELD }; if (!want.safe) b_mix(kind, 3);
    for (int s = 0; s < 4; s++) { fracht_p.what[s] = kind[s % 3]; fracht_p.gated[s] = -1; }
    if (fracht_p.nin == 2) for (int s = 0; s < 3; s++) if (fracht_p.what[s] == LK_FIELD) { fracht_p.what[s] = fracht_p.what[1]; fracht_p.what[1] = LK_FIELD; break; }       /* through the outer one of two one sees the inner one */
    for (int s = fracht_p.nin + pit; s < n; s++) { fracht_p.gated[s - fracht_p.nin - pit] = s; if (fracht_p.what[s] == LK_FIELD) fracht_p.what[s] = LK_WALL; }          /* what is not at the gate closes the room where another one is worked */
    if (pit) fracht_p.what[fracht_p.nin] = LK_FLOOR;
    int lanes = want.puzzles == 0 ? fracht_pct(35) : want.puzzles;
    for (int k = 0, first = fracht_rn(2); k < n && lanes > 0; k++) { const int s = (k + first) % n; if (fracht_p.what[s] == LK_FLOOR || (!s && want.water && n > 1 && n > lanes)) continue;      /* the first one is worked on the flooded floor: rather no weighbridge under water */ if (fracht_p.what[s] == LK_KEY) { if (n - k > lanes && !want.water) continue; fracht_p.what[s] = LK_SWITCH; } fracht_p.lane[s] = true; lanes--; }
    if (fracht_p.y0 < 4 + 2 * (fracht_p.nin == 2)) fracht_p.y0 = 4 + 2 * (fracht_p.nin == 2);
    fracht_p.front = fracht_rn(3); fracht_p.trolley = fracht_span(-2, 2); fracht_p.load = fracht_rn(4); fracht_p.crane = fracht_p.y1 - 10 + deep; if (fracht_p.crane < fracht_p.y0 + 2) fracht_p.crane = fracht_p.y0 + 2;
    const int side = fracht_rn(2) ? 1 : -1, off = fracht_rn(3); fracht_p.sx = fracht_p.gx = 11;
    if ((form == FRACHT_PORTAL || form == FRACHT_HALL) && off == 2 && hw > 4) fracht_p.gx += 2 * side;
    if (form == FRACHT_SHELF && off && size) fracht_p.gx += side * (off + 2);
    fracht_p.climb = form == FRACHT_HEAP && size && want.levels && fracht_pct(65);
    fracht_p.mw = size ? 3 : 2; fracht_p.m0 = fracht_p.y0 + 3; fracht_p.m1 = fracht_p.m0 + (fracht_p.climb ? 5 : b_by(3, 4, 4, size));
    if (form == FRACHT_HEAP) { fracht_p.gx += side * (hw - 1 - (size == 2)); fracht_p.sx += side * ((size ? 3 : 2) + 1 + fracht_rn(2)); }
    fracht_p.p1 = fracht_p.y1 - 3; fracht_p.p0 = fracht_p.y0 + 2; fracht_p.deep = 1 + (size > 0); fracht_p.track = fracht_p.y0 + 2 + (size == 2 || more);
    fracht_floors();
    fracht_p.walk = form == FRACHT_PORTAL && fracht_p.up; fracht_p.top = 15 + (fracht_p.up || form == FRACHT_HALL);
    fracht_p.ntower = 2 + 2 * (size > 0 || fracht_pct(40)); fracht_p.tall = 2 + fracht_rn(3);
    int t[4] = { 0, 1, 2, 3 }; if (fracht_p.ntower == 2) { const int s = 2 * fracht_rn(2); t[0] = s; t[1] = s + 1; } if (fracht_rn(2)) { const int q = t[0]; t[0] = t[1]; t[1] = q; }
    if (fracht_p.ntower == 4 && !want.safe) b_mix(t, 4);
    memcpy(fracht_p.tower, t, sizeof t);
}

/* ---------------------------------------------------------------- cargo */
static void fracht_cargo(int x, int y, int z)                       /* a crate that is stowed: it does not move */
{
    EACH(x, y, x, y, z, z, i) if (!(C1[i] & (C_BLOCK | C_AUX)) && !(s_fl[i] & (F_FIX | F_KEEP))) { C1[i] = (C1[i] & M_FLOOR) | C_BLOCK | C_OPAQUE | (uint32_t)B_CRATE << 11; s_fl[i] |= F_TAKEN; }
}
static void fracht_stack(int x0, int y0, int x1, int y1, int z, int h)      /* a steel plinth, crates on it up to h levels, ragged at the top */
{
    b_fill(x0, y0, x1, y1, z, z);
    for (int l = 1; l < h; l++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (b_solid(x, y, z + l - 1) || kind(b_abs(x, y, z + l - 1)) == B_CRATE) { const int r = fracht_rn(10); if (l < 2 || r < 7) fracht_cargo(x, y, z + l); }
}
static bool fracht_seen(int x, int y)                               /* lies this cell between the four and the gate? */
{
    const int all = fracht_p.y1 - fracht_p.y0 + 1, v = (x - fracht_p.sx) * all - (fracht_p.gx - fracht_p.sx) * (fracht_p.y1 - y); return v <= all * 3 / 2 && v >= -all * 3 / 2;
}
static bool fracht_free(int x, int y, int z) { const int i = b_abs(x, y, z); return i >= 0 && b_stand(x, y, z) && s_rm[i] && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && thing_(i) < 0 && !cuts(i); }

/* ---------------------------------------------------------------- the yard */
static void fracht_open(int x0, int y0, int x1, int y1)             /* open ground among the blocks */
{
    b_clear(x0, y0, x1, y1, GROUND, 18); if (fracht_p.yard) s_newest = fracht_p.yard;
    const int r = b_room(x0, y0, x1, y1, GROUND, 1, R_SKY | (fracht_p.yard ? R_ADD : 0)); if (!fracht_p.yard) fracht_p.yard = r;
}
static void fracht_blocks(void)                                     /* the store blocks round the yard, one a little higher than the next */
{
    int step[8]; for (int k = 0; k < 8; k++) step[k] = fracht_rn(3);
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int e = abs(x - 11), b = step[(e / 4 + 3 * (y / 6)) & 7]; b_fill(x, y, x, y, GROUND, fracht_p.top + (b == 2)); }
}
static void fracht_gate(void)
{
    const int g = GROUND, x = fracht_p.gx, n = fracht_p.nin; int y = fracht_p.y0 - 1; const int room = y - 1 - 2 * (n == 2);
    b_beat("Tor", 4, 0); b_site(x - 3, 0, 7, MW, 0, false);
    if (fracht_p.front == 1 && fracht_p.form != FRACHT_PIT && n) {  /* a lock chamber stands out into the yard */
        b_fill(1, y + 1, 5, y + 1, g, g + 1); b_fill(2, y + 1, 4, y + 1, g + 2, g + 2); y++; b_sym(SYM_X); b_put(0, y, g, 3, P_PIPE); b_sym(SYM_NONE);
    } else if (fracht_p.front == 2 && fracht_p.form != FRACHT_PIT && n && room > 3) {       /* a loading bay in the block */
        b_clear(2, y - 1, 4, y, g, g + 1); b_room(2, y - 1, 4, y, g, 2, R_PLATE | R_SKY); b_fill(1, y, 5, y, g + 2, g + 2); b_sym(SYM_X); b_put(2, y, g, 2, P_PIPE); b_sym(SYM_NONE); y -= 2;
    } else { b_sym(SYM_X); b_put(1, y + 1, g, 3, P_PIPE); b_sym(SYM_NONE); }
    if (!n) b_exit(3, y, g, 2);
    else {
        b_exit(3, y - 1 - 2 * (n == 2), g, 2);
        if (n == 2) { b_way(3, y - 1, 3, y - 1, g, R_PLATE); b_shut(3, y - 1, 3, y - 1, g); fracht_p.seal[0] = b_lock(fracht_p.what[0], 3, y - 2, g, 0); }
        fracht_p.seal[n - 1] = b_lock(fracht_p.what[n - 1], 3, y, g, 0); b_beside(3, y, g, 0, SG_EXIT);
    }
    fracht_p.e1 = y; fracht_p.e0 = y - n - (n == 2);
    const int row = fracht_p.form == FRACHT_PIT ? y + 1 : y < fracht_p.y0 - 1 ? fracht_p.y0 : y + 2;
    b_sym(SYM_X); fracht_p.seal[3] = b_lock(LK_EGG, fracht_p.form == FRACHT_PIT ? 0 : 2, row, g, 0); b_sym(SYM_NONE);         /* the guards: they sleep until somebody works the last seal */
    for (int v = y + 1; v <= row + 1; v++) for (int u = 2; u < 5; u++) if (b_open(u, v, g)) b_keep(u, v, g);
    b_end();
}
static void fracht_hook(int x, int y, int z, int low)               /* a load on the hook of a crane whose beam lies on level z; its lowest level is low */
{
    const int k = fracht_p.load; b_fill(x, y, x, y, z, z + (k & 1 && !fracht_p.walk));
    for (int l = z - 1; l > low; l--) b_put(x, y, l, 1, P_PIPE);
    for (int a = -1; a < 2; a++) if (k != 1 || !a) for (int b = -(k > 1); b <= (k > 1); b++) if (k != 3 || !b || !a) fracht_cargo(x + a, y + b, low);
}
static void fracht_beam(int y, int z)                               /* a gantry across the yard on four legs */
{
    const int hw = fracht_p.hw; b_fill(11 - hw, y, 11 + hw, y, z, z);
    b_sym(SYM_X); b_put(11 - hw, y, GROUND, z - GROUND, P_PIPE); b_sym(SYM_NONE);
}
static void fracht_portal(void)
{
    const int hw = fracht_p.hw, y0 = fracht_p.y0, y1 = fracht_p.y1, g = GROUND, c = fracht_p.crane, zb = fracht_p.walk ? 13 : 15, step = 4 + fracht_rn(2), at_ = hw - 2, one = fracht_rn(2);
    fracht_beam(c, zb); fracht_hook(11 + fracht_p.trolley, c, zb, zb == 13 ? 12 : 13);
    if (zb == 15) b_fill(9 + fracht_p.trolley, c, 13 + fracht_p.trolley, c, 16, 16);
    if (hw > 5 && c - 5 > y0 + 1) fracht_beam(c - 5, zb + 1);
    for (int s = 0; s < 2; s++) for (int y = y0 + 2 + one, k = 0; y + 1 < y1 - 2; y += step, k++) {
        const int h = 1 + fracht_rn(3), x = s ? 11 + at_ : 11 - at_; if (fracht_p.walk && y < c + 3 && y + 1 > c - 3) continue;          /* nobody steps from the crane onto cargo */
        if (fracht_seen(x, y) || fracht_seen(22 - x, y)) continue;
        fracht_stack(x, y, x, y + 1, g, h + (h < 2 && k == 1));
    }
}
static void fracht_shelf(void)                                      /* the front of the high store: shelf over shelf, with gaps where something has been taken out */
{
    const int hw = fracht_p.hw, y = fracht_p.y0 - 1, g = GROUND, fw = hw - fracht_rn(2), tall = 16 + fracht_rn(2), bay = 3 + fracht_rn(2), full = 45 + 10 * fracht_rn(5);
    b_fill(11 - fw - 1, y - 2, 11 + fw + 1, y, 15, tall + 1);
    for (int z = g + 1; z <= tall; z++) for (int x = 11 - fw; x <= 11 + fw; x++) {
        const int e = abs(x - 11), r = b_rn(100), lamp = b_rn(100); if (e % bay == bay - 1) continue;
        if (abs(x - fracht_p.gx) < 3 && z < g + 3) continue;
        b_clear(x, y, x, y, z, z); b_hollow(x, y, x, y, z, z);
        if (lamp < 7) b_put(x, y, z, 1, P_FIELD); else if (r < full) fracht_cargo(x, y, z);
    }
    b_sym(SYM_X); for (int e = bay - 1; e <= fw; e += bay) if (11 - e > 0 && abs(11 - e - fracht_p.gx) > 2 && abs(11 + e - fracht_p.gx) > 2) b_put(11 - e, y + 1, g, 2, P_PIPE); b_sym(SYM_NONE);
    const int style = want.size ? fracht_rn(3) : 1, y0 = fracht_p.y0; if (!want.size) { b_sym(SYM_X); b_put(8, y0 + 3, g, 2, P_PIPE); b_put(8, y0 + 6, g, 2, P_PIPE); b_sym(SYM_NONE); }
    for (int s = 0; s < 2; s++) for (int k = 0; k < 2; k++) {       /* what has come down from the shelves already */
        const int e = hw - 2 - 3 * k * (style == 1), Y = y0 + 2 + (style != 1) * 4 * k, x = s ? 11 + e : 11 - e, h = 1 + fracht_rn(3); if (fracht_seen(x, Y) || Y > fracht_p.y1 - 3) continue;
        fracht_stack(style == 2 && !s ? x : x, Y, x + (style == 2 ? (s ? 1 : 0) : 0), Y + (style != 2), g, h);
        if (style == 2 && !s) fracht_stack(x - 1, Y, x - 1, Y, g, h);
    }
}
static void fracht_pit(void)                                        /* two levels deep, containers in it, a bridge across that lacks its last piece */
{
    const int hw = fracht_p.hw, a = fracht_p.p0, b = fracht_p.p1, g = GROUND, rows = fracht_rn(2);
    b_beat("Hallen", 3, 1); const int r = b_room(11 - hw, a, 11 + hw, b, g - 2, 2, R_SKY); b_use(r, T_HALL); b_clear(11 - hw, a, 11 + hw, b, g, 18);
    b_sym(SYM_X); b_stairs(11 - hw, b - 3, g - 2, 2, 2);
    for (int y = a + 1; y < b - 1 - (hw < 5); y += hw < 5 ? 3 : 4) { if (hw > 4 && y > a + 3) { b_fill(11 - hw + 2, y, 11 - hw + 2, y + 1, g - 2, g - 2); fracht_cargo(11 - hw + 2, y, g - 1); fracht_cargo(11 - hw + 2, y + 1, g - 1); } else if (hw > 4) b_put(11 - hw + 2, y, g - 2, 2, P_PIPE); else b_put(11 - 2, y, g - 2, 1, P_PIPE); }
    b_sym(SYM_NONE);
    b_fill(11, a + 2, 11, b, g - 1, g - 1); b_way(11, a, 11, b, g, R_SKY); b_clear(11, a, 11, a + 1, g, g);
    fracht_p.seal[fracht_p.nin] = b_lock(LK_FLOOR, 11, a + 1, g, 0); b_put(11, b - 2, g - 2, 1, P_PIPE);
    b_shut(11 - hw, fracht_p.y0, 11 + hw, a - 1, g);
    for (int y = a + 1; y < b; y += 2 + rows) for (int s = -1; s < 2; s += 2) { const int x = 11 + s * (hw + 1); if (!b_solid(x + s, y, g - 1) || !b_solid(x, y - 1, g - 1) || !b_solid(x, y + 1, g - 1)) continue; b_clear(x, y, x, y, g - 1, g - 1); b_put(x, y, g - 1, 1, P_FIELD); b_hollow(x, y, x, y, g - 1, g - 1); }
    const int c = (a + b) / 2; { fracht_beam(c, 15); b_clear(11 - hw, c, 11 - hw, c, g - 2, g - 1); b_put(11 - hw, c, g - 2, 6, P_PIPE); b_put(11 + hw, c, g - 2, 6, P_PIPE); int t = fracht_p.trolley; if (abs(t) < 2) t = t < 0 ? -2 : 2; fracht_p.load |= 2; fracht_hook(11 + t, c, 15, 13); }
}
static void fracht_hallform(void)                                   /* racks in two rows under beams, a crane under the roof */
{
    const int hw = fracht_p.hw, y0 = fracht_p.y0, y1 = fracht_p.y1, g = GROUND, len = 2 + fracht_rn(2), x = hw - 2, c = fracht_p.crane;
    for (int y = y1 - 2; y > y0; y -= 4) if (y != c) b_fill(11 - hw, y, 11 + hw, y, 14, 14);
    b_fill(11 - hw, c, 11 + hw, c, 14, 14); fracht_hook(11 + fracht_p.trolley, c, 14, 13);
    for (int s = 0; s < 2; s++) for (int y = y0 + 2; y + len - 1 < y1 - 2; y += len + 2) { const int h = 2 + fracht_rn(2), X = s ? 11 + x : 11 - x; if (!fracht_seen(X, y) && !fracht_seen(22 - X, y)) fracht_stack(X, y, X, y + len - 1, g, h); }
}
static void fracht_wagon(int x0, int x1, int y0, int y1, int what)
{
    const int g = GROUND; b_fill(x0, y0, x1, y1, g, g);
    switch (what) {
    case 0: fracht_stack(x0, y0, x1, y1, g, 3); break;
    case 1: b_fill(x0, y0, x1, y1, g + 1, g + 1); break;            /* a closed wagon */
    case 2: for (int x = x0; x <= x1; x += 2) for (int y = y0; y <= y1; y++) b_put(x, y, g + 1, 1, P_PIPE); break;
    case 3: fracht_stack(x0, y0, x1, y1, g, 2); break;
    default: b_fill(x0, y0, x1, y1, g + 1, g + 1); b_put(x0, y1, g + 2, 2, P_PIPE); b_fill(x1, y0, x1, y1, g + 2, g + 2); b_clear(x1, y1, x1, y1, g + 1, g + 1); b_put(x1, y1, g + 1, 1, P_FIELD); /* the engine */
    }
}
static void fracht_train(void)
{
    const int hw = fracht_p.hw, t = fracht_p.track, e = t + fracht_p.deep - 1, engine = fracht_rn(2), g = GROUND; static const int KIND[6] = { 0, 3, 0, 2, 1, 0 }; int last = 9;
    b_stain(11 - hw, t, 11 + hw, e, g);
    for (int s = 0; s < 2; s++) for (int o = 2; o <= hw; o += 4) {
        int o1 = o + 2 > hw ? hw : o + 2, what = KIND[fracht_rn(6)]; if (o1 == o) break; if (what == last) what = what ? 0 : 3;
        last = what; if (s == engine && o + 4 > hw - 1) what = 4;
        fracht_wagon(s ? 11 + o : 11 - o1, s ? 11 + o1 : 11 - o, t, e, what);
    }
    b_sym(SYM_X); b_put(8, e + 3, g, 5, P_PIPE); if (e + 6 < fracht_p.y1 - 1) b_put(8, e + 6, g, 1, P_PIPE); b_sym(SYM_NONE);
    if (fracht_rn(3)) { b_fill(8, e + 3, 14, e + 3, g + 5, g + 5); b_put(11, e + 3, g + 4, 1, P_FIELD); }       /* a signal bridge */
}
static void fracht_heap(void)                                       /* a mountain of containers, a slewing crane beside it */
{
    const int w = fracht_p.mw, a = fracht_p.m0, b = fracht_p.m1, g = GROUND, m = (a + b) / 2, s = fracht_p.gx > 11 ? -1 : 1;
    b_fill(11 - w, a, 11 + w, b, g, g);
    if (fracht_p.climb) {
        for (int x = 11 - w; x <= 11 + w; x++) for (int y = a; y <= b; y++) { const int e = abs(x - 11), r = fracht_rn(3); if (e < 3 && y < a + 2) { b_fill(x, y, x, y, g + 1, g + 1); continue; } if (!e) continue; if (e == 1) b_fill(x, y, x, y, g + 1, g + 1); else fracht_cargo(x, y, g + 1); fracht_cargo(x, y, g + 2); if (r > 1) fracht_cargo(x, y, g + 3); }
        b_beat("Wache", 4, 1); b_use(b_room(9, a, 13, a + 1, g + 2, 1, R_SKY), T_GUARD); b_stairs(11, b, g, 0, 2);
        fracht_p.goal[6] = (FrachtGoal){ 11, a, g + 2, 0, true, false, false };
        b_fill(10, a - 1, 12, a - 1, g, g + 3); b_put(9, a - 1, g, 4, P_PIPE); b_put(13, a - 1, g, 4, P_PIPE);
    } else for (int l = 1; l < 5; l++) for (int y = a; y <= b; y++) for (int x = 11 - w; x <= 11 + w; x++) {
        const int e = abs(x - 11), f = abs(y - m), r = fracht_rn(10); if (!(b_solid(x, y, g + l - 1) || kind(b_abs(x, y, g + l - 1)) == B_CRATE)) continue;
        if (e + f / 2 + l < w + 3 - (r > 6)) { if ((x + y + l) % 5 == 0) b_fill(x, y, x, y, g + l, g + l); else fracht_cargo(x, y, g + l); }
    }
    b_sym(SYM_X); for (int y = b + 2; y < fracht_p.y1 - 2; y += 3) b_put(11 - fracht_p.hw + 2, y, g, 2, P_PIPE); b_sym(SYM_NONE);         /* lamp posts */
    const int px = 11 + s * (w + 2); b_put(px, m, g, 6, P_PIPE); b_fill(px < 11 ? px - 1 : 11, m, px < 11 ? 11 : px + 1, m, g + 6, g + 6); b_put(11, m, g + 5, 1, P_PIPE); if (!fracht_p.climb || m > a + 1) { if (!fracht_p.climb) fracht_cargo(11, m, g + 5); }
}
static void fracht_yard(void)
{
    const int hw = fracht_p.hw, y0 = fracht_p.y0, y1 = fracht_p.y1, g = GROUND, form = fracht_p.form, sx = fracht_p.sx;
    fracht_blocks();
    b_beat("Hof", 2, 1);
    if (form == FRACHT_HALL) fracht_p.yard = b_room(11 - hw, y0, 11 + hw, y1, g, 4, 0);
    else if (form == FRACHT_PIT) { fracht_open(11 - hw, y0, 11 + hw, fracht_p.p0 - 1); fracht_open(11 - hw, fracht_p.p1 + 1, 11 + hw, y1); }
    else fracht_open(11 - hw, y0, 11 + hw, y1);
    b_use(fracht_p.yard, T_HALL);
    b_beat("Ankunft", 0, 1); for (int y = y1 - 1; y <= y1; y++) for (int x = sx - 2; x < sx + 3; x++) { const int i = b_abs(x, y, g); if (s_rm[i] == fracht_p.yard) s_rm[i] = 0; }
    { const int r = b_way(sx - 2, y1 - 1, sx + 2, y1 - 1, g, form == FRACHT_HALL ? 0 : R_SKY); b_way(sx - 2, y1, sx + 2, y1, g, (form == FRACHT_HALL ? 0 : R_SKY) | R_ADD); b_use(r, T_NONE); }
    b_beat("Hof", 2, 1);
    fracht_gate();
    for (int y = y0; y < y1 - 1; y++) for (int x = 1; x < 22; x++) if (fracht_seen(x, y) && b_open(x, y, g)) b_keep(x, y, g);
    if (hw > 5 && form != FRACHT_PIT) { const int h = 2 + fracht_rn(2), e = 3 + fracht_rn(2), one = fracht_rn(2); if (sx - e >= 11 - hw) fracht_stack(sx - e, y1 - one, sx - e, y1, g, h); if (sx + e <= 11 + hw) fracht_stack(sx + e, y1 - 1 + one, sx + e, y1, g, h + 1 - one); }       /* one arrives between containers */
    switch (form) {
    case FRACHT_PORTAL: fracht_portal(); break;
    case FRACHT_SHELF: fracht_shelf(); break;
    case FRACHT_PIT: fracht_pit(); break;
    case FRACHT_HALL: fracht_hallform(); break;
    case FRACHT_TRAIN: fracht_train(); break;
    default: fracht_heap();
    }
    const int paved = fracht_rn(4); if (form != FRACHT_PIT) for (int y = y0; y <= y1; y++) for (int x = 11 - hw; x <= 11 + hw; x++) if (b_stand(x, y, g) && s_rm[b_abs(x, y, g)] && (paved == 2 ? abs(x - 11) <= hw - 2 : paved == 3 ? y < y0 + 2 || y > y1 - 2 || abs(x - 11) == 2 + (hw > 6) : fracht_seen(x, y) || (paved && y % 5 == 1))) b_floor(x, y, x, y, g);       /* plates lead from there to the gate */
    b_start(sx - 1, y1 - 1, sx + 1, y1, g, 0);
}
/* ---------------------------------------------------------------- what connects things */
static int fracht_wall[600], fracht_nwall;                          /* the rock round what lies behind a lock: nobody digs there while the rest is built */
static void fracht_guard(bool on)
{
    for (int k = 0; k < fracht_nwall; k++) s_fl[fracht_wall[k]] &= (uint8_t)~F_FIX;
    fracht_nwall = 0; if (!on) return;
    for (int i = AREA; i < 16 * AREA; i++) {
        bool by = false; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); by |= j >= 0 && !hard(j) && (s_fl[j] & F_SHUT) && !((s_fl[j] & F_SKY) && !s_rm[j]); }
        by |= cz(i) == GROUND && abs(cx(i) - fracht_p.gx) < 2 && cy(i) >= fracht_p.e0 - 1 && cy(i) <= fracht_p.e1;
        by |= s_sg[i] == SG_EXIT || s_sg[i] == SG_LOCK;
        if (by && hard(i) && !(s_fl[i] & F_FIX) && fracht_nwall < 600) { s_fl[i] |= F_FIX; fracht_wall[fracht_nwall++] = i; }
    }
}
static void fracht_measure(void) { kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, DRY); }       /* s_vis: steps from the arrival */
/* a passage from what hangs together with x, y through the rock to the nearest place on this level that does not; reached: to one that people get to already. Few bends, not along other rooms */
static bool fracht_dig(int x, int y, int z, bool reached)
{
    static uint8_t mine[AREA]; static int dist[AREA * 4], from[AREA * 4], q[AREA * 64], first[AREA]; int h = 0, t = 0, best = -1, r = 0; const int s = ci(x, y, z);
    if (s < 0) return false;
    if (hard(s)) b_way(x, y, x, y, z, R_PLATE);
    memset(mine, 0, sizeof mine); mine[s % AREA] = 1; q[t++] = s;
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j < 0 || mine[j % AREA] || (s_lf[j] && !s_lf[i]) || !(kind(j) >= B_DOOR || (airy(j) && (stands(j) || s_lf[j])))) continue; mine[j % AREA] = 1; q[t++] = j; if (reached ? s_vis[j] >= 0 && stands(j) : s_rm[j] && s_rm[j] != s_rm[s] && standsat(0, cx(j), cy(j), z) && t > 3) return true; } }
    const int n = t; memcpy(first, q, (size_t)n * sizeof *q); h = t = 0;
    for (int k = 0; k < AREA * 4; k++) dist[k] = 1 << 28;
    for (int k = 0; k < n; k++) if (stands(first[k]) && airy(first[k]) && !(s_fl[first[k]] & (F_FIX | F_SHUT)) && !wetc(first[k])) for (int d = 0; d < 4; d++) { const int j = first[k] % AREA * 4 + d; dist[j] = 0; from[j] = -1; q[t++] = j; }
    while (h < t) {
        const int st = q[h++], i = z * AREA + st / 4, d0 = st & 3; if (!mine[st / 4] && !hard(i)) continue;
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); if (j < 0 || mine[j % AREA]) continue;
            const bool goal = !hard(j); int c = 2 + (d != d0 && !mine[st / 4] ? 3 : 0);
            if (goal ? !standsat(0, cx(j), cy(j), z) || !s_rm[j] || (reached && s_vis[j] < 0) : !diggable(0, cx(j), cy(j), z)) continue;
            if (!goal) { bool beside = false; for (int e = 0; e < 4; e++) { const int a = stepc(j, e); if (a < 0 || a == i || hard(a)) continue; beside |= (s_fl[a] & F_SHUT) || ((s_fl[a] & F_FIX) && (stairlo(a) || !stands(a))); c += mine[a % AREA] ? 6 : !stands(a) ? 9 : 1; } if (beside) continue; }
            const int nk = j % AREA * 4 + d;
            if (dist[st] + c >= dist[nk] || t >= AREA * 64) continue;
            dist[nk] = dist[st] + c; from[nk] = st; q[t++] = nk;
            if (goal && (best < 0 || dist[nk] < dist[best])) best = nk;
        }
    }
    if (best < 0) return false;
    for (int k = from[best]; k >= 0 && !mine[k / 4]; k = from[k]) { b_way(k / 4 % MW, k / 4 / MW, k / 4 % MW, k / 4 / MW, z, R_PLATE | (r ? R_ADD : 0)); r = 1; }
    return true;
}
static bool fracht_climb(int zlow, int zhigh, bool lift, int x0, int y0, int x1, int y1, int *hx, int *hy)       /* stairs or a lift: between places that are there, or else with a passage of their own */
{
    static const unsigned HOW[4] = { 0, CL_LOW, CL_HIGH, CL_LOW | CL_HIGH }; int lx = 0, ly = 0;
    for (int k = 0; k < 4; k++) {
        if (!(lift ? b_findshaft(x0, y0, x1, y1, zlow, zhigh, HOW[k], &lx, &ly, hx, hy) : b_findclimb(x0, y0, x1, y1, zlow, zhigh, HOW[k], &lx, &ly, hx, hy))) continue;
        return ((HOW[k] & CL_LOW) == 0 || fracht_dig(lx, ly, zlow, false)) && ((HOW[k] & CL_HIGH) == 0 || fracht_dig(*hx, *hy, zhigh, false));
    }
    return false;
}
static int fracht_count(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i); return n; }
static int fracht_storeys(void)                                     /* levels in use: those of the plan, and those that stairs and shafts pass with six cells or more */
{
    uint32_t plan = 1u << GROUND | (fracht_p.up ? 1u << fracht_p.up : 0) | (fracht_p.climb ? 1u << (GROUND + 2) : 0) | (fracht_p.form == FRACHT_PIT ? 1u << (GROUND - 2) : 0); int all = 0;
    for (int f = 0; f < fracht_p.nfl; f++) plan |= 1u << fracht_p.z[f] | (fracht_p.plan[f] == FRACHT_BASIN ? 1u << (fracht_p.z[f] - 1) : 0);
    fracht_measure();
    for (int z = 1; z < MH; z++) { int n = plan >> z & 1 ? 6 : 0; for (int i = z * AREA; i < (z + 1) * AREA && n < 6; i++) n += s_lf[i] || (s_vis[i] >= 0 && !(s_rm[i] && s_room[s_rm[i]].z != z)); all += n >= 6; }
    return all;
}
static bool fracht_few(void) { return want.levels == 2 || fracht_storeys() <= b_by(4, 6, 10, want.levels); }
static int fracht_fx, fracht_fy;                                    /* where one came down last: the next way begins far from there */
static bool fracht_ways(int zlow, int zhigh, bool lift)
{
    const int was = fracht_count(zlow) + fracht_count(zhigh); int hx = 11, hy = 11; b_beat("Gaenge", 1, 1);
    for (int t = 0; t < 10; t++) {
        const bool l = lift != (t & 1); int x0 = 1, y0 = 1, x1 = 21, y1 = 21; if (l && s_nlift > 4) continue;
        if (t < 2) { if (fracht_fx < 11) x0 = 10; else x1 = 12; if (fracht_fy < 11) y0 = 9; else y1 = 13; }
        else if (t < 4) { if (abs(fracht_fx - 11) > abs(fracht_fy - 11)) { if (fracht_fx < 11) x0 = 11; else x1 = 11; } else if (fracht_fy < 11) y0 = 11; else y1 = 11; }
        b_save(1);
        if (fracht_climb(zlow, zhigh, l, x0, y0, x1, y1, &hx, &hy) && !s_bad && fracht_count(zlow) + fracht_count(zhigh) - was < (t < 4 ? 9 : t < 6 ? 14 : 99) && fracht_few()) { fracht_fx = hx; fracht_fy = hy; return true; }
        b_undo(1);
    }
    return false;
}
static bool fracht_link(int z)                                      /* what is not reached on this level gets a passage to the rest */
{
    for (int t = 0; t < 6; t++) {
        fracht_measure(); int at_ = -1; for (int i = z * AREA; i < (z + 1) * AREA && at_ < 0; i++) if (s_rm[i] && s_room[s_rm[i]].z == z && s_vis[i] < 0 && standsat(0, cx(i), cy(i), z)) at_ = i;
        if (at_ < 0) return true;
        if (!fracht_dig(cx(at_), cy(at_), z, true)) return false;
    }
    return false;
}

/* ---------------------------------------------------------------- the towers */
static void fracht_towers(void)                                     /* three by three in the corners, higher than everything else, lit at the top */
{
    const int T = fracht_p.top + fracht_p.tall, style = fracht_rn(3), glow = fracht_rn(2);
    for (int k = 0; k < fracht_p.ntower; k++) {
        const int t = fracht_p.tower[k], x = t & 1 ? 19 : 1, y = t & 2 ? 19 : 1; b_fill(x, y, x + 2, y + 2, GROUND, T);
        if (style) for (int d = 0; d < 4; d++) { b_clear(x + 1 + DX[d], y + 1 + DY[d], x + 1 + DX[d], y + 1 + DY[d], T - 1, T - 1); b_put(x + 1 + DX[d], y + 1 + DY[d], T - 1, 1, glow ? P_FIELD : P_PIPE); b_hollow(x + 1 + DX[d], y + 1 + DY[d], x + 1 + DX[d], y + 1 + DY[d], T - 1, T - 1); }
        if (style == 2) for (int c = 0; c < 4; c++) b_clear(x + (c & 1) * 2, y + (c & 2), x + (c & 1) * 2, y + (c & 2), T, T);
    }
}
static void fracht_inside(int px, int py, int d, int z)             /* the door of a tower that lets people out only: a plate in the porch opens it for good */
{
    const int p = ci(px, py, z), q = stepc(p, d), b = q < 0 ? -1 : stepc(q, d); if (b < 0 || !airy(q) || !stands(q) || !s_rm[q] || (s_fl[q] & F_FIX) || !airy(b) || !stands(b) || !hard(stepc(q, d + 1)) || !hard(stepc(q, d + 3)) || !hard(stepc(p, d + 1)) || !hard(stepc(p, d + 3)) || thing_(q) >= 0 || thing_(p) >= 0) return;
    b_save(2); const int l = b_lock(LK_SWITCH, cx(q), cy(q), z, d); b_extra(l); b_plate(l, px, py, z); b_beside(cx(q), cy(q), z, d ^ 2, SG_HOLD); bool ok = !s_bad; if (ok) { kinds(); reach(((1u << s_nlock) - 1) & ~(1u << l), DRY); ok = s_vis[p] >= 0; }        /* there is another way down to the lift */
    if (!ok) b_undo(2);
}
static int fracht_ox, fracht_oy, fracht_od;                         /* the porch of the lift made last, up in the yard */
static int fracht_hoist(int zlow, int zhigh, bool door)                        /* a lift in one of the towers; returns the tower + 1. Both ends get a passage to what is there */
{
    for (int k = 0; k < fracht_p.ntower; k++) if (!fracht_p.used[k] && s_nlift < 6) {
        const int t = fracht_p.tower[k], x = t & 1 ? 20 : 2, y = t & 2 ? 20 : 2, h = t & 1 ? 3 : 1, v = t & 2 ? 0 : 2, first = fracht_rn(2);
        for (int o = 0; o < 4; o++) {
            const int d1 = (o ^ first) & 1 ? h : v, d0 = o & 2 ? (d1 == h ? v : h) : d1; bool ok = rock(0, x, y, zlow - 1);
            for (int z = zlow; z <= zhigh && ok; z++) { ok = rock(0, x, y, z); for (int e = 0; e < 4 && ok; e++) if (!(z == zlow && e == d0) && !(z == zhigh && e == d1)) ok = rock(0, x + DX[e], y + DY[e], z); }
            const int lx = x + DX[d0], ly = y + DY[d0], ux = x + DX[d1], uy = y + DY[d1];
            if (!ok || !(standsat(0, lx, ly, zlow) || diggable(0, lx, ly, zlow)) || !(standsat(0, ux, uy, zhigh) || diggable(0, ux, uy, zhigh)) || !panels(b_abs(x, y, zlow), d0, -1) || !panels(b_abs(x, y, zhigh), d1, -1)) continue;
            b_save(1); b_beat("Gaenge", 1, 1);
            b_way(lx, ly, lx, ly, zlow, R_PLATE); b_way(ux, uy, ux, uy, zhigh, R_PLATE); int ex = ux, ey = uy; const int qx = ux + DX[d1], qy = uy + DY[d1];
            if (door && diggable(0, qx, qy, zhigh) && diggable(0, qx + DX[d1], qy + DY[d1], zhigh) && rock(0, qx + DY[d1], qy + DX[d1], zhigh) && rock(0, qx - DY[d1], qy - DX[d1], zhigh)) { ex = qx + DX[d1]; ey = qy + DY[d1]; b_way(qx, qy, ex, ey, zhigh, R_PLATE); }          /* room for a door */
            b_lift(x, y, zlow, zhigh, d0, d1);
            if (!s_bad && fracht_dig(lx, ly, zlow, false) && fracht_dig(ex, ey, zhigh, false) && !s_bad && fracht_few()) {
                b_sign(x - DX[d1], y - DY[d1], zhigh, SG_NO1 + k % 4); b_sign(x - DX[d0], y - DY[d0], zlow, SG_NO1 + k % 4); fracht_p.used[k] = true; fracht_ox = ux; fracht_oy = uy; fracht_od = d1; return k + 1;
            }
            b_undo(1);
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- the floors. Every plan is drawn in a site of its own, alike on both sides of its middle column, and has a goal */
static unsigned fracht_how(int z) { for (int f = 0; f < fracht_p.nfl; f++) if (z == fracht_p.z[f] && !fracht_p.tile[f]) return 0; return R_PLATE; }
static void fracht_mark(int f, int x, int y, int z, int d, bool block) { const int i = b_abs(x, y, z); b_keep(x, y, z); fracht_p.goal[f] = (FrachtGoal){ cx(i), cy(i), z, dirof(0, d), true, false, block }; }
static void fracht_window(int x, int y, int z) { b_way(x, y, x, y, z, R_PLATE | R_ADD); b_put(x, y, z, 1, P_FIELD); }
static void fracht_comb(int f, int w, int l, int z)                 /* aisles two wide, side by side, and in the walls between them bays like the gaps of a comb; a broad way joins them at one end, a gutter at the other */
{
    const int c = w / 2, nb = (l - 3) / 3, look = fracht_p.look[f]; const unsigned how = fracht_how(z); int r;
    b_beat("Kammkeller", 3, 2); r = b_room(0, l - 2, w - 1, l - 1, z, 1, how); b_use(r, T_HALL);
    b_use(b_way(w == 17 ? 3 : 0, 0, c, 0, z, how), T_WAY); fracht_mark(f, c, 0, z, 0, false);
    const int a = w == 17 ? 3 : 0; b_use(b_room(a, 1, a + 1, l - 3, z, 1, how), T_HALL);
    if (w == 21) { b_use(b_room(9, 1, 13, l - 3, z, 1, how), T_HALL); for (int y = 2; y < l - 3; y += 2 + (look > 0)) b_put(11, y, z, 1, P_PIPE); }
    for (int side = 0; side < 2; side++) {                          /* bays on one side of an aisle belong together */
        int x0, neck_; if (w == 17) { x0 = side ? 6 : 0; neck_ = side ? 5 : 2; } else if (w == 21) { x0 = side ? 6 : 3; neck_ = side ? 8 : 2; } else { if (side) break; x0 = 3; neck_ = 2; }
        for (int k = 0; k < nb; k++) {
            const int y = 2 + 3 * k, at_ = y + ((k + look + side) & 1);
            r = b_room(x0, y, x0 + 1, y + 1, z, 1, how | (k ? R_ADD : 0)); b_way(neck_, at_, neck_, at_, z, how | R_ADD); if (!k) b_use(r, side == (look > 1) ? T_CELLS : T_STORE);
        }
    }
}
static void fracht_lanes(int f, int w, int l, int z)                /* racks side by side, lanes between them, a cross aisle in the middle */
{
    const int m = l / 2, high = fracht_high(0, 0, w - 1, l - 1, z), pitch = fracht_p.look[f] && w % 3 == 2 && (fracht_p.nfl > 2 || !want.size) ? 3 : 2, gap = fracht_rn(3);
    b_beat("Hallen", 3, 1); b_use(b_room(0, 0, w - 1, l - 1, z, high, fracht_how(z)), T_HALL); fracht_mark(f, w / 2, 0, z, 0, false);
    for (int x = pitch - 1, k = 0; x < w - 1; x += pitch, k++) for (int y = 1; y < l - 1; y++) if (y != m && !(l > 10 && gap && (y == m / 2 + (k & gap & 1)))) {
        if ((3 * y + 5 * k + fracht_p.turn[f]) % 7 == 0) { b_put(x, y, z, 1, P_FIELD); continue; }         /* a bay with light in it: one sees through to the next lane */
        b_fill(x, y, x, y, z, z); if (high > 1 && fracht_rn(3)) fracht_cargo(x, y, z + 1);
    }
}
static void fracht_sort(int f, int w, int l, int z)                 /* two belts with goods on them, the switchboard in the middle */
{
    const int c = w / 2, m = l / 2, high = fracht_high(0, 0, w - 1, l - 1, z), look = fracht_p.look[f], b = w > 9 ? 2 : 1;
    b_beat("Hallen", 3, 1); b_use(b_room(0, 0, w - 1, l - 1, z, high, fracht_how(z)), T_HALL);
    b_sym(SYM_X); b_stain(b, 0, b, l - 1, z);
    for (int y = 1, k = 0; y < l - 1; y += 3, k++) { if (look == 1) b_put(b, y, z, high, P_PIPE); else { b_fill(b, y, b, y + (look && y + 1 < l - 1), z, z); if (high > 1 && ((k + look) & 1)) fracht_cargo(b, y, z + 1); } }
    b_sym(SYM_NONE);
    b_fill(c - (w > 9), m, c + (w > 9), m, z, z); if (high > 1) b_put(c, m, z + 1, 1, P_FIELD);
    b_put(c - 1 - (w > 9), m, z, 1, P_FIELD); b_put(c + 1 + (w > 9), m, z, 1, P_FIELD);
    fracht_mark(f, c, m + 1, z, 0, true);
}
static void fracht_cold(int f, int w, int l, int z)                 /* chambers side by side along a passage, each with a door and a window */
{
    const int c = w / 2, look = fracht_p.look[f]; const unsigned how = fracht_how(z);
    b_beat("Gaenge", 1, 1); int r = b_room(c - (w - 9) / 2, 0, c + (w - 9) / 2, l - 1, z, w > 9 ? fracht_high(0, 0, w - 1, l - 1, z) : 1, how);
    b_use(r, w > 9 ? T_HALL : T_WAY); fracht_mark(f, c, 0, z, 0, false);
    const int e = c - (w - 9) / 2 - 1;                              /* the column of the doors */
    for (int k = 0; 3 * k + 1 < l; k++) {
        const int y = 3 * k, at_ = y + ((k + look) & 1), win = y + !((k + look) & 1);
        b_beat("Kammern", 2, 2); b_use(b_room(0, y, e - 1, y + 1, z, 1, how), (k + look) % 3 == 0 ? T_STORE : T_NEST);
        b_sym(SYM_X); if (k == 1 && s_ndoor < 6) b_door(e, at_, z, 3); else b_arch(e, at_, z, 3); 
        if (look && k != 1) { s_newest = r; b_way(e, win, e, win, z, R_PLATE | R_ADD); b_put(e, win, z, 1, P_FIELD); }
        b_sym(SYM_NONE);
        /* the other side */
        b_use(b_room(w - e, y, w - 1, y + 1, z, 1, how), (k + look) % 3 == 1 ? T_STORE : T_NEST);
    }
    if (w > 10) for (int y = 2; y < l - 1; y += 3) b_put(c, y, z, 1, P_PIPE);
}
static void fracht_office(int f, int w, int l, int z)               /* the office: glass on all sides, a passage round it */
{
    const int c = w / 2, m = l / 2, look = fracht_p.look[f]; const unsigned how = fracht_how(z); int r;
    b_beat("Gaenge", 1, 1); b_sym(SYM_X); r = b_way(0, 0, c, 0, z, how); b_way(0, 1, 0, l - 1, z, how | R_ADD); b_way(1, l - 1, c, l - 1, z, how | R_ADD); b_use(r, T_WAY); b_sym(SYM_NONE);
    b_beat("Wache", 4, 1); const int high = fracht_high(2, 2, w - 3, l - 3, z), q = b_room(2, 2, w - 3, l - 3, z, high, how); b_use(q, T_GUARD);
    if (s_ndoor < 7) b_door(c, l - 2, z, 0); else b_arch(c, l - 2, z, 0);
    b_beside(c, l - 2, z, 0, SG_MONSTER);
    if (look == 1) b_arch(c, 1, z, 0);
    b_sym(SYM_X); s_newest = q;
    for (int x = 3; x < c - 1; x += 2) { b_way(x, 1, x, 1, z, R_PLATE | R_ADD); b_put(x, 1, z, 1, P_FIELD); b_way(x, l - 2, x, l - 2, z, R_PLATE | R_ADD); b_put(x, l - 2, z, 1, P_FIELD); }
    for (int y = 3; y < l - 3; y += 2) { b_way(1, y, 1, y, z, R_PLATE | R_ADD); b_put(1, y, z, 1, P_FIELD); }
    if (w > 9) { b_put(3, 3, z, high, P_PIPE); b_put(3, l - 4, z, high, P_PIPE); }
    b_sym(SYM_NONE); b_fill(c, m, c, m, z, z); fracht_mark(f, c, m + 1, z, 0, true);
}
static void fracht_basin(int f, int w, int l, int z)                /* the water to put out fires, or, dry, a loading pit under the roof */
{
    const int c = w / 2, wet = want.water, look = fracht_p.look[f]; const int x0 = 2, x1 = w - 3, y0 = 2, y1 = l - 3;
    b_beat("Hallen", 3, 1); b_use(b_room(0, 0, w - 1, l - 1, z, fracht_high(0, 0, w - 1, l - 1, z), fracht_how(z)), T_HALL); fracht_mark(f, c, 0, z, 0, false);
    if (wet) { b_use(b_pool(x0, y0, x1, y1, z, wet == 2 ? 4 : 2 + (look > 0)), T_POOL); b_poolsteps(c, y1 + 1, z, 2); if (w > 9) { b_floor(c, y0, c, y0, z); } }
    else { b_beat("Hallen", 3, 1); b_use(b_room(x0, y0, x1, y1, z - 1, 1, R_PLATE), T_NEST); b_clear(x0, y0, x1, y1, z, z); b_stairs(x0 + 1, y0, z - 1, 3, 1); b_stairs(x1 - 1, y1, z - 1, 1, 1); }
    b_sym(SYM_XY); b_put(1, 1, z, b_open(1, 1, z + 1) ? 2 : 1, P_PIPE); b_sym(SYM_NONE);
}
static void fracht_dims(int plan, int big, int look, int *w, int *l)
{
    int W = 9, L = 9;
    switch (plan) {
    case FRACHT_COMB: W = big == 0 ? 11 : big == 1 ? 17 : look ? 21 : 17; L = big == 0 ? 9 + 3 * (look > 1) : big == 1 ? 12 : 12 + 3 * (look != 1); break;
    case FRACHT_LANES: W = big == 0 ? 7 + 2 * (look > 0) + 2 * (look > 1) : big == 1 ? 11 + 2 * (look == 1) : look == 1 ? 17 : 15; L = big == 0 ? 7 + (look == 1) : big == 1 ? 9 + look : 11 + look; break;
    case FRACHT_SORT: W = big == 0 ? 7 + 2 * (look == 1) : 11 + 2 * (big > 1); L = big == 0 ? 8 : big == 1 ? 9 + look : 10 + look; break;
    case FRACHT_COLD: W = big == 0 ? 9 : 11; L = big == 0 ? 8 : big == 1 ? 11 : 14 + 3 * (look == 1); break;
    case FRACHT_OFFICE: W = big == 0 ? 9 : big == 1 ? 11 : 13; L = big == 0 ? 8 : 9 + (big > 1) + (look > 1); break;
    default: W = big == 0 ? 9 : 11 + 2 * (big > 1); L = big == 0 ? 8 : 9 + 2 * (big > 1 && look);
    }
    *w = W; *l = L;
}
static void fracht_draw(int f, int plan, int x, int y, int w, int l, int z)
{
    b_site(x, y, w, l, fracht_p.turn[f], false);
    switch (plan) {
    case FRACHT_COMB: b_sym(SYM_X); fracht_comb(f, w, l, z); break;
    case FRACHT_LANES: fracht_lanes(f, w, l, z); break;
    case FRACHT_SORT: fracht_sort(f, w, l, z); break;
    case FRACHT_COLD: fracht_cold(f, w, l, z); break;
    case FRACHT_OFFICE: fracht_office(f, w, l, z); break;
    default: fracht_basin(f, w, l, z);
    }
    b_end();
}
static bool fracht_floor(int f, bool second)                                     /* its middle lies on the middle of the map, so that what is dug beside it can be alike on both sides */
{
    static uint8_t ok[MW][MW]; const int z = fracht_p.z[f], plan = !second ? fracht_p.plan[f] : fracht_p.plan[f] == FRACHT_COMB ? (f && fracht_p.plan[0] == FRACHT_OFFICE ? FRACHT_COLD : FRACHT_OFFICE) : fracht_p.plan[f] == FRACHT_LANES ? FRACHT_COLD : FRACHT_LANES, deep = plan == FRACHT_BASIN ? 2 : 1; const FrachtGoal was = fracht_p.goal[f];
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { bool r = true; for (int k = z - deep; k < z + 2 && r; k++) r = rock(0, x, y, k); ok[y][x] = r; }
    for (int big = second ? 2 : fracht_p.big + (fracht_p.big < 2 && plan == FRACHT_COMB && want.size && fracht_p.nfl > 2); big >= 0; big--) for (int t = 0; t < 4; t += 1 + second) {
        int w = 0, l = 0, n = 0, best = 0, near_ = 0, far_ = 0; fracht_dims(plan, big, fracht_p.look[f], &w, &l); const int turn = (fracht_p.turn[f] + t) & 3, W = turn & 1 ? l : w, L = turn & 1 ? w : l, a = 11 - w / 2, len = l; const bool wide = w > 13 && !second;
        for (int o = wide ? 3 : 1; o + len - 1 <= (wide ? 19 : 21); o++) {
            const int x = turn & 1 ? o : a, y = turn & 1 ? a : o; bool r = x > 0 && y > 0 && x + W < 23 && y + L < 23;
            for (int v = y - 1; v <= y + L && r; v++) for (int u = x - 1; u <= x + W && r; u++) r = ok[v][u];
            if (r && !n) near_ = o;
            if (r) far_ = o;
            if (r && lot(&n)) best = o;
        }
        if (!n) continue;
        if (plan == FRACHT_COMB) best = fracht_rn(2) ? near_ : far_;          /* at one edge: on the other side there has to be room for the chamber of the last seal */
        fracht_p.turn[f] = turn; fracht_draw(f, plan, turn & 1 ? best : a, turn & 1 ? a : best, w, l, z); if (second) fracht_p.goal[f] = was;
        return !s_bad;
    }
    return false;
}
static bool fracht_under(void)                                      /* floor by floor: stairs down from the one above, a tower lift back up into the yard */
{
    fracht_fx = 11; fracht_fy = 11;
    for (int f = 0; f < fracht_p.nfl; f++) {
        const int z = fracht_p.z[f], above = f ? fracht_p.z[f - 1] : GROUND; bool ok = false, tower = false; b_save(0); bool used[4]; memcpy(used, fracht_p.used, sizeof used); const int fx = fracht_fx, fy = fracht_fy;
        for (int t = 0; t < 4 && !ok; t++) {
            if (t) { b_undo(0); memcpy(fracht_p.used, used, sizeof used); fracht_fx = fx; fracht_fy = fy; fracht_p.turn[f] = fracht_rn(4); fracht_p.look[f] = fracht_rn(3); }
            if (!fracht_floor(f, false)) continue;
            if (want.size == 2 && fracht_p.nfl < 3) fracht_floor(f, true);
            const bool last = f == fracht_p.nfl - 1, lift = f == 0 || last || (want.size && fracht_p.nfl < 4); int n = 0;
            if (lift && s_nlift < 5) n += tower = fracht_hoist(z, GROUND, f && f == fracht_p.nfl - 1) > 0;
            if (f || !n || want.size) n += fracht_ways(z, above, false);
            if (n < 2 && (last || !n)) n += fracht_ways(z, above, true);
            ok = n > (last && fracht_p.nfl > 1) && fracht_link(z) && !s_bad;
        }
        if (!ok) FAIL("ein Geschoss findet keinen Platz");
        if (f && f == fracht_p.nfl - 1 && tower) fracht_inside(fracht_ox, fracht_oy, fracht_od, GROUND);
    }
    return true;
}
/* ---------------------------------------------------------------- the crane way */
static bool fracht_crane(void)                                      /* passages high in the blocks on both sides of the yard, with windows onto it; the crane, or a passage behind the gate, joins them */
{
    const int z = fracht_p.up, hw = fracht_p.hw, a = 9 - hw, y0 = fracht_p.y0, y1 = fracht_p.y1 - 3, row = fracht_p.form == FRACHT_SHELF ? y0 - 3 : y0 - 2, pane = fracht_p.form == FRACHT_PIT || fracht_rn(5) < 3 ? P_FIELD : P_PIPE; int r; if (!z) return true;
    b_beat("Kranbahn", 2, 1); b_sym(SYM_X);
    if (a > 1) {
        r = b_way(a, fracht_p.walk ? fracht_p.crane - 3 : row, a, y1, z, R_PLATE); b_use(r, T_WAY);
        for (int y = y0 + 1; y < y1; y += 3) if (b_open(a + 2, y, z) && b_solid(a + 1, y, z) && !(fracht_p.walk && abs(y - fracht_p.crane) < 2)) { b_clear(a + 1, y, a + 1, y, z, z); b_put(a + 1, y, z, 1, pane); b_hollow(a + 1, y, a + 1, y, z, z); }
    } else r = b_way(11 - hw + 1, row, 11 - hw + 1, row, z, R_PLATE);
    b_sym(SYM_NONE);
    if (fracht_p.walk) {
        const int c = fracht_p.crane; b_sym(SYM_X); b_way(a + 1, c, 11, c, z, R_SKY); b_arch(a + 1, c, z, 1); b_sym(SYM_NONE);
        b_fill(10, c - 1, 12, c - 1, 13, 15); b_clear(10, c - 1, 10, c - 1, z, z); b_clear(12, c - 1, 12, c - 1, z, z); b_put(10, c - 1, z, 1, P_FIELD); b_put(12, c - 1, z, 1, P_FIELD); b_hollow(10, c - 1, 12, c - 1, z, z);
        fracht_p.goal[5] = (FrachtGoal){ 11, c, z, 0, true, false, true };
    } else {
        const int e = a > 1 ? a + 1 : 11 - hw + 1; b_way(e, row, 22 - e, row, z, R_PLATE | (a > 1 ? 0 : R_ADD));
        if (fracht_p.form != FRACHT_SHELF) for (int x = 11 - hw + 1 + (hw & 1); x < 11 + hw; x += 2 + (hw > 6)) if (b_open(x, y0, z) && b_solid(x, y0 - 1, z)) { b_clear(x, y0 - 1, x, y0 - 1, z, z); b_put(x, y0 - 1, z, 1, pane); b_hollow(x, y0 - 1, x, y0 - 1, z, z); }
    }
    if (s_bad) return false;
    fracht_fx = 11; fracht_fy = 11; b_beat("Gaenge", 1, 1);
    int n = fracht_hoist(GROUND, z, false) > 0; if (!n || (want.size && fracht_pct(60))) n += fracht_ways(GROUND, z, false);
    if (!n) n += fracht_ways(GROUND, z, true);
    if (!n) FAIL("kein Weg zur Kranbahn");
    if (!fracht_link(z)) FAIL("die Kranbahn zerfaellt");
    return true;
}

/* ---------------------------------------------------------------- chambers, in the coordinates of a free rectangle: rows 0 .. h-1, the opening in row h, column o */
static void fracht_solve(int s, int x, int y, int z, int d, bool block)
{
    if (fracht_p.what[s] == LK_KEY) b_key(fracht_p.seal[s], x, y, z);
    else if (block) b_button(fracht_p.seal[s], x + DX[d], y + DY[d], z); else if (b_press(fracht_p.seal[s], x, y, z, d)) b_beside(x + DX[d], y + DY[d], z, d, SG_EYE);
}
static void fracht_chamber(int w, int h, int o, int z, int role, int s)
{
    const int high = role == FRACHT_SEAL ? 1 : fracht_high(0, 0, w - 1, h - 1, z), look = fracht_rn(4), r = b_room(0, 0, w - 1, h - 1, z, high, fracht_how(z));
    b_use(r, role == FRACHT_SEAL ? T_GUARD : role == FRACHT_STORE ? T_STORE : role == FRACHT_PEACE ? T_REST : T_NEST);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    if (role == FRACHT_SEAL) { b_keep(w / 2, 0, z); fracht_solve(s, w / 2, 0, z, 0, false); }
    if (role == FRACHT_STORE && w > 4 && h > 3) { for (int x = 1; x < w - 1; x += 2) if (x != o || h > 4) { b_fill(x, 1, x, h - 2 - (x == o), z, z); if (high > 1) for (int y = 1; y <= h - 2 - (x == o); y++) if (fracht_rn(3)) fracht_cargo(x, y, z + 1); } return; }
    if (w < 5 || h < 3) { if (role != FRACHT_SEAL && fracht_p.form != FRACHT_PIT && look < 2 && s_ncrate < 12 && w > 2 && h > 2 && o != 0) b_crate(0, 0, z); return; }
    if (look == 0) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h > 4) { b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); } }
    else if (look == 1 && role != FRACHT_SEAL) { b_fill(2, 1, w - 3, h > 3 ? h - 3 : 1, z, z); if (high > 1) for (int x = 2; x < w - 2; x++) fracht_cargo(x, 1, z + 1); }
    else if (s_ncrate < 14 && fracht_p.form != FRACHT_PIT) { b_crate(1, 1, z); b_crate(w - 2, 1, z); }
}
static void fracht_bunks(int o, int h, int z)                       /* lockers: a passage with niches to the left and to the right; a free strip 3 wide */
{
    const int r = b_way(o, h - 1, o, 0, z, fracht_how(z)); b_use(r, T_CELLS);
    for (int y = 0; y < h - 1; y += 2) { const int x = o != 1 ? 1 : y & 2 ? 2 : 0; b_way(x, y, x == 1 && y & 2 ? 2 - o : x, y, z, fracht_how(z) | R_ADD); }
}
static void fracht_block(int o, int z, int n)                       /* four lock-ups and the passage between them; 7 x 6 */
{
    const int r = b_way(o, 5, 3, 5, z, fracht_how(z)); b_way(3, 4, 3, 0, z, fracht_how(z) | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 4; q++) { const int x = q & 1 ? 5 : 0, y = q & 2 ? 3 : 0; b_use(b_room(x, y, x + 1, y + 1, z, 1, fracht_how(z)), (q + n) % 3 == 1 ? T_STORE : T_NEST); b_arch(q & 1 ? 4 : 2, y, z, q & 1 ? 1 : 3); }
}
static void fracht_pair(int o, int z, int n)                        /* two lock-ups on one side of a passage; 4 x 6 */
{
    const bool m = o > 1; const int c = m ? 3 : 0, r = b_way(o, 5, c, 5, z, fracht_how(z)); b_way(c, 4, c, 0, z, fracht_how(z) | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 2; q++) { const int y = 3 * q; b_use(b_room(m ? 0 : 2, y, m ? 1 : 3, y + 1, z, 1, fracht_how(z)), (q + n) & 1 ? T_STORE : T_NEST); b_arch(m ? 2 : 1, y, z, 1); }
}
static void fracht_scale(int w, int h, int z, int s)                /* the weighbridge: a short lane behind glass along the back wall, a crate on it, the plate at its end. One goes in at its left end and pushes */
{
    const int n = 2, a = w - n - 2;  const unsigned how = fracht_how(z); b_way(a, 1, a, 0, z, how); b_crates(s, a, 0, z, 1, n);
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, how); b_use(r, T_NEST); b_hollow(a + 1, 0, w - 1, 0, z, z); s_newest = r;
    for (int x = w - 1; x > a + 1; x -= 2) { b_way(x, 1, x, 1, z, R_PLATE | R_ADD); b_put(x, 1, z, 1, P_FIELD); }
    b_sign(a, -1, z, SG_PUSH); b_shut(0, 0, w - 1, h - 1, z); fracht_p.nlane++;         /* no second way in: the crate stays in here */
}
static bool fracht_lanefit(const Spot *q, int z) { for (int y = q->y0 - 1; y <= q->y1 + 1; y++) for (int x = q->x0 - 1; x <= q->x1 + 1; x++) if (!b_solid(x, y, z - 1)) return false; return true; }
static bool fracht_side(int z, int s, bool lane, int gate)          /* a chamber where lock s is worked, as far away as one of a few places on this level is; gate: the lock on its door, -1 = none */
{
    static const int W[8] = { 7, 6, 5, 5, 4, 3, 4, 3 }, H[8] = { 4, 4, 4, 3, 4, 3, 2, 2 }; Spot q, far = { 0 }; int best = -1, bk = 0; fracht_measure();
    for (int k = lane ? fracht_rn(2) : 2 - (want.size == 2); k < 8 - 2 * lane && best < 0; k++) for (int t = 0; t < 4; t++) if (b_spot(1, 1, 21, 21, z, lane && k == 5 ? 4 : W[k], H[k], &q)) {
        if (lane && !fracht_lanefit(&q, z)) continue;
        const int v = s_vis[b_abs(q.x - DX[q.d], q.y - DY[q.d], z)]; if (v > best) { best = v; far = q; bk = k; }
    }
    if (best < 0) return false;
    const int o = b_spotsite(&far), w = far.w, h = H[bk]; b_beat(lane ? "Waage" : "Wache", lane ? 3 : 4, 1);
    if (gate >= 0) { fracht_p.seal[gate] = b_lock(fracht_p.what[gate], o, h, z, 0); b_beside(o, h, z, 0, SG_LOCK); } else { if (lane && (s_ndoor < 9 || fracht_p.form == FRACHT_PIT)) b_door(o, h, z, 0); else b_arch(o, h, z, 0); b_beside(o, h, z, 0, lane ? SG_PUSH : SG_MONSTER); }
    if (lane) fracht_scale(w, h, z, fracht_p.seal[s]); else fracht_chamber(w, h, o, z, FRACHT_SEAL, s);
    if (gate >= 0) b_shut(0, 0, w - 1, h, z);
    if (!s && !lane) b_plate(fracht_p.seal[3], o, h - 1, z);
    b_end(); return !s_bad;
}
static bool fracht_alarm(int x, int y, int z)                       /* a plate beside the last solution: whoever has been there has woken the guards at the gate */
{
    if (s_lock[fracht_p.seal[3]].by) return true;
    for (int d = 0; d < 4; d++) for (int k = 1; k < 5; k++) { const int i = ci(x + k * DX[d], y + k * DY[d], z); if (i >= 0 && kind(i) >= B_DOOR) continue; if (i < 0 || !airy(i) || !stands(i)) break; if (!s_rm[i] || thing_(i) >= 0 || (s_fl[i] & (F_FIX | F_TAKEN)) || airy(i - AREA)) continue; b_plate(fracht_p.seal[3], cx(i), cy(i), z); return !s_bad; }
    return false;
}
static bool fracht_seals(void)                                      /* the last seal deepest down, one up on the crane or on the mountain, the others on floors of their own */
{
    int where[8], n = 0, order[5]; for (int f = 0; f < fracht_p.nfl - 1; f++) order[f] = f;
    if (!want.safe) b_mix(order, fracht_p.nfl - 1);
    where[n++] = fracht_p.nfl - 1; if (fracht_p.goal[6].set) where[n++] = 6; if (fracht_p.up) where[n++] = 5; for (int f = 0; f < fracht_p.nfl - 1; f++) where[n++] = order[f];
    if (n > 2 && fracht_p.nfl > 1 && fracht_pct(40)) { const int t = where[1]; where[1] = where[2]; where[2] = t; }
    if (n < 3) { where[n] = 7; n++; }
    if (n < 3) { where[n] = 0; n++; }
    for (int s = 0; s < fracht_p.nseal; s++) {                      /* those on the doors of the other ones come last: they have to be there before they are solved */
        int gate = fracht_p.gated[s]; const int at_ = where[s % n];
        const int z = at_ == 7 ? GROUND : at_ > 4 ? (at_ == 6 ? GROUND + 2 : fracht_p.up) : fracht_p.z[at_]; FrachtGoal *g = at_ < 7 ? &fracht_p.goal[at_] : NULL;
        if (gate < 0 && !fracht_p.lane[s] && g && g->set && !g->used) { g->used = true; fracht_solve(s, g->x, g->y, z, g->d, g->block); if (s_bad) return false; if (!s) fracht_alarm(g->x, g->y, z); continue; }
        bool ok = false;
        if (!s && (fracht_p.lane[0] || gate >= 0) && at_ == fracht_p.nfl - 1) {
            b_save(1); ok = fracht_side(z, s, fracht_p.lane[0], gate);
            if (!ok) {
                b_undo(1); if (gate >= 0 && fracht_p.nseal > 2) { fracht_p.gated[1] = gate; fracht_p.gated[0] = -1; gate = -1; } const bool had = fracht_p.lane[0]; fracht_p.lane[0] = false; for (int k = 1; k < fracht_p.nseal && had; k++) if (!fracht_p.lane[k] && fracht_p.what[k] != LK_KEY && fracht_p.what[k] != LK_FLOOR) { fracht_p.lane[k] = true; break; }
                if (gate < 0 && g->set) { g->used = true; fracht_solve(s, g->x, g->y, z, g->d, g->block); if (s_bad) return false; fracht_alarm(g->x, g->y, z); continue; }
            }
        }
        for (int t = 0; t < 5 && !ok; t++) { b_save(1); const int lz = t == 0 && z != GROUND + 2 ? z : t < 1 + fracht_p.nfl ? fracht_p.z[fracht_p.nfl - 1 - (t - (t > 0)) % fracht_p.nfl] : GROUND; ok = fracht_side(lz, s, fracht_p.lane[s], gate); if (!ok) b_undo(1); }
        if (!ok) FAIL("kein Platz fuer eine Loesung");
    }
    if (!s_lock[fracht_p.seal[3]].by) { const Lock *l = &s_lock[fracht_p.seal[0]]; if (!fracht_alarm(cx(l->sol), cy(l->sol), cz(l->sol))) FAIL("kein Platz fuer den Alarm"); }
    return true;
}
static bool fracht_hidden(void)                                     /* what somebody has put aside: a crate on a weighbridge opens it */
{
    int turn[6], n = 0; for (int f = 0; f < fracht_p.nfl; f++) turn[n++] = fracht_p.z[f];
    turn[n++] = GROUND; if (!want.safe) b_mix(turn, n);
    for (int k = 0; k < 2 * n; k++) {
        const int z = turn[k % n]; Spot a, b; b_save(1);
        if (!b_spot(1, 1, 21, 21, z, k < n ? 3 : 2, 2, &b)) continue;
        const int w = b.w, o = b_spotsite(&b), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l); b_beat("Versteck", 0, 3); b_use(b_room(0, 0, w - 1, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, w - 1, 2, z); b_sign(o + (o ? -1 : 1), 2, z, SG_STORE); b_end();
        bool ok = false; for (int t = 0; t < 4 && !ok; t++) ok = b_spot(1, 1, 21, 21, z, 4 + (t < 2 && want.size), 3, &a) && fracht_lanefit(&a, z);
        if (!ok) { b_undo(1); continue; }
        b_beat("Waage", 3, 1); const int p = b_spotsite(&a); b_door(p, 3, z, 0); b_beside(p, 3, z, 0, SG_PUSH); fracht_scale(a.w, 3, z, l); b_end();
        if (!s_bad) return true;
        b_undo(1);
    }
    return false;
}
static void fracht_secret(void)                                     /* a panel in some wall, and a button that is not beside it */
{
    for (int t = 0; t < 4; t++) {
        const int f = fracht_rn(fracht_p.nfl), z = fracht_p.z[f]; Spot q; int n = 0, bx = 0, by = 0, bd = 0; b_save(1);
        if (!b_spot(1, 1, 21, 21, z, 3, 2, &q)) continue;
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) { const int i = ci(x, y, z), far = abs(x - q.x) + abs(y - q.y); if (far < 5 || far > 14 || !standsat(0, x, y, z) || !s_rm[i] || thing_(i) >= 0 || (s_fl[i] & (F_KEEP | F_TAKEN))) continue;
            for (int d = 0; d < 4; d++) { const int w = stepc(i, d); if (!hard(w) || (s_fl[w] & F_FIX) || s_sg[w] || !hard(stepc(w, d)) || !hard(stepc(w, d + 1)) || !hard(stepc(w, d + 3))) continue; if (lot(&n)) { bx = x; by = y; bd = d; } } }
        if (!n) continue;
        const int o = b_spotsite(&q), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l); b_beat("Versteck", 0, 3); b_use(b_room(0, 0, 2, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, 2, 2, z); b_end();
        if (!s_bad && b_press(l, bx, by, z, bd) && !s_bad) return;
        b_undo(1);
    }
}
static bool fracht_rest(void)                                       /* the packing room: a breather before the way out */
{
    static const int W[5] = { 5, 4, 5, 3, 3 }, H[5] = { 3, 3, 2, 3, 2 }; Spot q;
    for (int k = 0; k < 15; k++) {                                  /* rather in the yard, with a store like it on the other side */
        const int z = k < 10 ? GROUND : fracht_p.z[0]; b_sym(k < 5 ? SYM_X : SYM_NONE); const bool there = b_spot(1, 1, 21, 21, z, W[k % 5], H[k % 5], &q); if (!there) { b_sym(SYM_NONE); continue; }
        const int o = b_spotsite(&q), w = W[k % 5]; b_beat("Packraum", 0, 3); const int r = b_room(0, 0, w - 1, H[k % 5] - 1, z, 1, fracht_how(z)); b_use(r, T_REST); if (k < 5) s_room[r + 1].task = T_STORE; b_door(o, H[k % 5], z, 0);
        if (H[k % 5] > 2) for (int x = o == 1 ? 2 : 1; x < w - 1; x++) if (x != o) b_fill(x, 1, x, 1, z, z);
        b_end(); b_sym(SYM_NONE); return !s_bad;
    }
    return false;
}

/* ---------------------------------------------------------------- side rooms until the map has its size */
static bool fracht_pass(int z, bool any, int least, bool crate)     /* a short passage, straight or with one corner, between two rooms; crate: straight, and a crate stands in it */
{
    static uint8_t dg[MW][MW], rk[MW][MW], st[MW][MW], rm[MW][MW]; int n = 0, b[6] = { 0 }; fracht_measure();
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int i = b_abs(x, y, z); dg[y][x] = diggable(0, x, y, z); rk[y][x] = rock(0, x, y, z); rm[y][x] = s_rm[i]; st[y][x] = standsat(0, x, y, z) && !(s_fl[i] & F_KEEP) && rm[y][x] && s_vis[i] >= 0 && (any || !s_room[rm[y][x]].way); }
    #define CLEAN_(X, Y, e) (dg[Y][X] && rk[(Y) + DX[e]][(X) + DY[e]] && rk[(Y) - DX[e]][(X) - DY[e]])
    #define APART_(X, Y) (abs(s_vis[z * AREA + (Y) * MW + (X)] - s_vis[z * AREA + y * MW + x]) >= least)
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (st[y][x]) for (int d = 0; d < 4; d++) {
        int X = x, Y = y;
        for (int k = 1; k < 8; k++) {
            X += DX[d]; Y += DY[d];
            if (X < 1 || Y < 1 || X > 21 || Y > 21) break;
            if (st[Y][X]) { if (k > 1 + crate && rm[Y][X] != rm[y][x] && APART_(X, Y) && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k - 1; b[5] = 0; } break; }
            if (!dg[Y][X]) break;
            if (!crate && k > 1 && rk[Y + DY[d]][X + DX[d]]) for (int t = 1; t < 4; t += 2) {           /* round the corner */
                const int e = (d + t) & 3; if (!rk[Y - DY[e]][X - DX[e]]) continue;
                int A = X, B = Y;
                for (int m = 1; m < 7; m++) {
                    A += DX[e]; B += DY[e]; if (A < 1 || B < 1 || A > 21 || B > 21) break;
                    if (st[B][A]) { if (m > 2 && rm[B][A] != rm[y][x] && APART_(A, B) && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k; b[4] = e; b[5] = m - 1; } break; }
                    if (!CLEAN_(A, B, e)) break;
                }
            }
            if (!CLEAN_(X, Y, d)) break;
        }
    }
    #undef CLEAN_
    #undef APART_
    if (!n) return false;
    b_beat("Gaenge", 1, 1);
    const int d = b[2], X = b[0] + b[3] * DX[d], Y = b[1] + b[3] * DY[d]; b_way(b[0] + DX[d], b[1] + DY[d], X, Y, z, R_PLATE);
    if (b[5]) b_way(X + DX[b[4]], Y + DY[b[4]], X + b[5] * DX[b[4]], Y + b[5] * DY[b[4]], z, R_PLATE);
    if (crate) { const int m = (b[3] + 1) / 2; b_crate(b[0] + m * DX[d], b[1] + m * DY[d], z); }
    return true;
}
/* b_spot() with a quick look first whether there is enough rock at all: most of its calls would find nothing */
static struct { bool known; int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; } fracht_rock[7];
static int fracht_area(int s[MW + 1][MW + 1], int x, int y, int w, int h) { return s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x]; }
static bool fracht_room(int c, bool cross, int z, int w, int h, bool pair, Spot *out)
{
    int (*rk)[MW + 1] = fracht_rock[c].rk, (*dg)[MW + 1] = fracht_rock[c].dg; bool any = false;
    if (!fracht_rock[c].known) {
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + rock(0, x, y, z); dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + diggable(0, x, y, z); }
        fracht_rock[c].known = true;
    }
    for (int turn = 0; turn < 2 && !any; turn++) {
        const int a = turn ? h : w, b = turn ? w : h, last = pair && !cross ? 11 - a : 22 - a;
        for (int y = 1; y + b < (pair && cross ? 12 : MW) && !any; y++) for (int x = 1; x <= last && !any; x++)
            any = fracht_area(dg, x, y, a, b) == a * b && fracht_area(rk, x - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2) && (!pair || (fracht_area(dg, cross ? x : MW - x - a, cross ? MW - y - b : y, a, b) == a * b && fracht_area(rk, (cross ? x : MW - x - a) - 1, (cross ? MW - y - b : y) - 1, a + 2, b + 2) == (a + 2) * (b + 2)));
    }
    return any && b_spot(1, 1, 21, 21, z, w, h, out);
}
static void fracht_fill(int share, int aim, int more)               /* in pairs as long as there is room for pairs: chambers where there are too many passages, lockers and passages where there are too few */
{
    static const int W[9] = { 7, 7, 6, 5, 5, 4, 4, 3, 3 }, H[9] = { 5, 4, 4, 4, 3, 4, 3, 3, 2 }; int lo, hi, no = 0; b_range(&lo, &hi);
    static bool full[2][7][16]; memset(full, 0, sizeof full); for (int c = 0; c < 7; c++) fracht_rock[c].known = false;
    const int goal = lo + more + (hi - lo) * share / 100, nz = fracht_p.nfl + 1 + (fracht_p.up > 0); int combs = b_by(4, 6, 10, want.gear) + (want.levels ? 2 : 6) * want.size, links[7];
    for (int c = 0; c < 7; c++) links[c] = 3 + 2 * (want.size == 2) + 3 * (want.levels == 0 && want.size);
    int cells = b_cells(), thin = b_narrow();
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        const int c = k % nz, z = !c ? GROUND : c <= fracht_p.nfl ? fracht_p.z[c - 1] : fracht_p.up, room = hi + more - 40 - cells; const bool cross = c && c <= fracht_p.nfl && (fracht_p.turn[c - 1] & 1); bool ok = false; Spot s;
        if ((cells >= goal && thin >= aim) || room < 0) break;
        for (int turn = 0; turn < 4 && !ok; turn++) {
            const bool one = turn > 1; bool *f_ = full[one][c];
            if (one && c == 0 && (want.levels || cells > lo)) continue;
            if (!one) b_sym(cross ? SYM_Y : SYM_X);
            if ((thin < aim + 2) == !(turn & 1)) {
                if (room > 40 * (2 - one) && !f_[9] && !(f_[9] = !fracht_room(c, cross, z, 7, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, 6, z, 0); fracht_block(o, z, k); b_end(); ok = true; }
                if (!ok && room > 20 * (2 - one) && !f_[10] && !(f_[10] = !fracht_room(c, cross, z, 4, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, 6, z, 0); fracht_pair(o, z, k); b_end(); ok = true; }
                if (one && c && links[c] > 0 && (k & 4 || combs < 1) && fracht_pass(z, false, 5, false)) { links[c]--; ok = true; continue; }
                if (!ok && combs > 0) for (int h = 7; h > 3 && !ok; h--) if (!f_[8 + h] && !(f_[8 + h] = !fracht_room(c, cross, z, 3, h, !one, &s))) {
                    const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, h, z, 0); fracht_bunks(o, h, z); ok = true; combs -= 2 - one; b_end();
                }
            } else if (thin >= (cells < lo + 20 ? 30 : 32)) for (int f = want.size == 2 ? 0 : 2 + fracht_rn(3); f < 9 && !ok; f++) {
                if (f_[f] || (2 - one) * W[f] * H[f] > room + 20 || (f_[f] = !fracht_room(c, cross, z, W[f], H[f], !one, &s))) continue;
                const int role = k & 1 ? FRACHT_NEST : FRACHT_STORE, o = b_spotsite(&s);
                b_beat(role == FRACHT_NEST ? "Nester" : "Lager", role == FRACHT_NEST ? 3 : 1, role == FRACHT_NEST ? 1 : 2);
                if (s_ndoor < 12 && cells > 45 * (s_ndoor + 2) && fracht_pct(50)) b_door(o, H[f], z, 0); else b_arch(o, H[f], z, 0);
                if (role == FRACHT_STORE) b_sign(o - 1, H[f], z, SG_STORE);
                fracht_chamber(W[f], H[f], o, z, role, 0); b_end(); ok = true;
            }
            b_sym(SYM_NONE);
        }
        b_sym(SYM_NONE);
        if (!ok && c && thin < 34 && links[c] > 0 && no >= nz && fracht_pass(z, true, 5, false)) { links[c]--; ok = true; }
        if (ok) { cells = b_cells(); thin = b_narrow(); for (int f = 0; f < 7; f++) fracht_rock[f].known = false; for (int q = cells < lo ? 0 : 9; q < 16; q++) full[0][c][q] = full[1][c][q] = false; }
        no = ok ? 0 : no + 1;
    }
}

/* ---------------------------------------------------------------- crates that stand about, columns, and something to see in every passage */
static void fracht_loose(void)
{
    const int most = 4 + 2 * want.size + 2 * fracht_rn(3), g = fracht_p.form == FRACHT_PIT ? GROUND - 2 : GROUND; int n = 0, bars = fracht_p.form == FRACHT_PIT ? 0 : 1 + (want.size > 0) + (want.puzzles > 1);        /* what somebody pushes into the pit from above would be a bridge */
    for (int f = fracht_p.nfl - 1; f >= 0 && bars > 0; f--) { const int z = fracht_p.z[f]; b_save(1); fracht_measure(); const int was = s_qn; if (!fracht_pass(z, true, 6, true)) continue; fracht_measure(); if (s_bad || s_qn < was) b_undo(1); else bars--; }
    for (int t = 0; t < 60 && n < most && s_ncrate < 26; t++) {
        const int x = fracht_span(1, 10), y = fracht_span(fracht_p.y0, fracht_p.y1 - 3); if (fracht_seen(x, y) || fracht_seen(22 - x, y)) continue;
        for (int s = 0; s < 2; s++) { const int X = s ? 22 - x : x; int by = 0; const int c = b_abs(X, y, g); if (!fracht_free(X, y, g) || s_room[s_rm[c]].way) continue; for (int d = 0; d < 4; d++) { const int j = stepc(c, d); by += !airy(j) + 4 * (kind(j) >= B_DOOR || (airy(j) && s_rm[j] != s_rm[c])); } if (by == 1 && fracht_pct(80)) { b_crate(X, y, g); n++; } }
    }
}
static void fracht_sweep(void)                                      /* a crate that stands about must not be in line with a floor switch, a stair or a shaft: nobody shall take it for the solution or lose it there */
{
    for (int k = 0; k < s_ncrate; k++) {
        const int c = s_crate[k]; bool gone = false; if (s_fl[c] & F_HOLLOW) continue;
        for (int d = 0; d < 4 && !gone; d++) for (int n = 0, i = stepc(c, d); n < 13 && i >= 0 && (airy(i) || (C1[i] & C_MOVES) || (kind(i) >= B_DOOR && !s_lk[i])) && !gone; n++, i = stepc(i, d)) gone = (airy(i) && (C1[i] & C_FLOOR) && FLOORT(C1[i]) == 1) || (airy(i) && !stands(i));
        if (!gone) continue;
        C1[c] &= M_FLOOR | C_WATER | 3u << 17; s_fl[c] &= (uint8_t)~(F_KEEP | F_TAKEN); s_crate[k--] = s_crate[--s_ncrate];
    }
}
static bool fracht_clear(int x, int y, int z)                       /* dry floor all round, and nothing is cut off by what stands there */
{
    const int i = b_abs(x, y, z);
    #define DRY_(a, b) (b_stand(x + (a), y + (b), z) && !(C1[i + (b) * MW + (a)] & C_WATER))
    return !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && DRY_(0, 0) && DRY_(1, 0) && DRY_(-1, 0) && DRY_(0, 1) && DRY_(0, -1) && ((DRY_(1, 1) && DRY_(-1, -1)) || (DRY_(-1, 1) && DRY_(1, -1)));
    #undef DRY_
}
static void fracht_columns(void)                                    /* four columns in rows in one hall, if no other hall has them */
{
    Figures F; b_figures(&F); if (F.pillars >= 4) return;
    halls();
    for (int go = 0; go < 3; go++) for (int c = 0; c <= fracht_p.nfl; c++) {
        static bool ok[MW][MW]; const bool even = !go; const int z = c ? fracht_p.z[c - 1] : GROUND; int n = 0, bx = 0, by = 0, bs = 0, bt = 0; static int size[CELLS]; memset(size, 0, sizeof size);
        for (int a = 0; a < AREA; a++) size[s_hall[z * AREA + a]]++;
        for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) { const int h = s_hall[z * AREA + y * MW + x]; ok[y][x] = h && !(z == GROUND && (fracht_seen(x, y) || (y > fracht_p.y1 - 6 && abs(x - fracht_p.sx) < 5))) && size[h] >= 47 && fracht_clear(x, y, z); }
        for (int y = 2; y < 20; y++) for (int x = 2; x < 20; x++) if (ok[y][x]) for (int t = 2; t < 8 && y + t < 21; t++) if (ok[y + t][x]) for (int q = 2; q < (even ? 17 : 8) && x + q < 21; q++)
            if (ok[y][x + q] && ok[y + t][x + q] && (!even || 2 * x + q == 22) && s_hall[z * AREA + y * MW + x] == s_hall[z * AREA + (y + t) * MW + x + q] && lot(&n)) { bx = x; by = y; bs = q; bt = t; }
        if (n) { for (int q = 0; q < 4; q++) b_put(q & 1 ? bx + bs : bx, q & 2 ? by + bt : by, z, z == GROUND ? 2 : 1, P_PIPE); return; }
    }
}
static bool fracht_bare(int i)                                      /* a cell of a way one cell wide beside which there is nothing at all */
{
    if (s_hall[i] || (C1[i] & (C_BLOCK | C_AUX | C_WATER)) || !stands(i) || (s_fl[i] & (F_FIX | F_TAKEN)) || s_lf[i]) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d), k = j < 0 ? -1 : kind(j); if (j >= 0 && ((k > 0) || s_lf[j] || s_sg[j] || (C1[j] & C_PANEL) || (k < 0 && (C1[j] & (C_AUX | C_WATER))) || (s_fl[j] & F_TAKEN))) return false; }
    return true;
}
static void fracht_rhythm(void)                                     /* no passage is bare for long: a pipe in a niche, a post, always where the next thing to see is farthest */
{
    static int far[AREA], q[AREA + 1]; halls();
    for (int z = 1; z < 15; z++) for (int n = 0; n < 16; n++) {
        const int o = z * AREA; int h = 0, t = 0, best = -1, bd = 0;
        for (int a = 0; a < AREA; a++) { const int i = o + a; far[a] = -1; if (airy(i) && stands(i) && !s_hall[i] && (s_rm[i] || (s_fl[i] & F_FIX)) && !fracht_bare(i)) { far[a] = 0; q[t++] = a; } }
        while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(o + a, d); if (j >= 0 && far[j - o] < 0 && s_rm[j] && fracht_bare(j)) { far[j - o] = far[a] + 1; q[t++] = j - o; } } }
        for (int a = 0; a < AREA; a++) if (far[a] < 0 && s_rm[o + a] && fracht_bare(o + a)) { int k = 0; for (int d = 0; d < 4; d++) { const int j = stepc(o + a, d); k += j >= 0 && fracht_bare(j); } if (k > 1) { far[a] = 9; q[t++] = a; } }
        for (int k = t - 1; k >= 0 && best < 0; k--) {
            const int i = o + q[k]; if (far[q[k]] < 3) break;
            for (int e = 0; e < 4 && best < 0; e++) {
                const int d = (e + i % 3) & 3, j = stepc(i, d); if (j < 0 || !hard(j) || cx(j) < 1 || cy(j) < 1 || cx(j) > 21 || cy(j) > 21 || !diggable(0, cx(j), cy(j), z)) continue;
                bool ok = true; for (int c = 0; c < 4 && ok; c++) { const int m = stepc(j, c); ok = m == i || (m >= 0 && hard(m)); }
                if (ok) { best = j; bd = i; }
            }
        }
        if (best < AREA) {                                          /* walls too thin for that: a frame, or something that somebody has left behind */
            for (int k = t - 1; k >= 0 && best < 0 && far[q[k]] > 2; k--) { const int i = o + q[k]; if (!(s_fl[i] & (F_FIX | F_KEEP | F_TAKEN)) && thing_(i) < 0 && !deadend(i)) best = i; }
            if (best < AREA) break;
            int d = -1; for (int e = 0; e < 2; e++) if (hard(stepc(best, e)) && hard(stepc(best, e + 2)) && airy(stepc(best, e + 1)) && airy(stepc(best, e + 3))) d = e + 1;
            if (d >= 0 && (hard(best + AREA) || (C1[best + AREA] & C_FLOOR)) && !cuts(best)) b_arch(cx(best), cy(best), z, d); else { C1[best] |= C_AUX | (uint32_t)(14 + (best & 1)) << 28; s_fl[best] |= F_TAKEN; }
            continue;
        }
        roomcell(s_rm[bd], best, s_fl[bd] & F_SKY ? R_SKY | R_PLATE : R_PLATE); b_put(cx(best), cy(best), z, 1, best % 3 ? P_PIPE : P_STATUE);
    }
}
static void fracht_tops(void)                                       /* on cargo, on the gantry, on roofs nobody has any business: no room opens there */
{
    for (int i = (GROUND + 1) * AREA; i < CELLS; i++) if (airy(i) && !s_rm[i] && !s_lf[i]) s_fl[i] |= F_SHUT;
}
static bool fracht_build(void)
{
    static const int PAIR[7][2] = { { 1, 5 }, { 9, 15 }, { 12, 2 }, { 11, 5 }, { 1, 15 }, { 12, 6 }, { 9, 17 } };         /* what the ships have brought along, or what stands guard here; rats */
    fracht_plan();
    int p = fracht_rn(7); if (p == 6 && (want.water < 2 || fracht_p.plan[0] != FRACHT_BASIN)) p = 0;
    b_family(PAIR[p][0], PAIR[p][1]);
    fracht_yard(); if (s_bad) return b_ok();
    fracht_towers();
    fracht_tops(); fracht_guard(true);
    if (!fracht_crane() || !fracht_under()) return s_bad ? b_ok() : false;
    fracht_guard(true);
    if (!fracht_seals()) return s_bad ? b_ok() : false;
    if (fracht_p.goal[6].set && !fracht_p.goal[6].used) { b_box(10, fracht_p.m0, GROUND + 2, 0, 0); b_box(12, fracht_p.m0, GROUND + 2, 0, 0); }
    if (fracht_p.goal[5].set && !fracht_p.goal[5].used) b_box(11, fracht_p.crane, 14, 0, 0);
    fracht_guard(true);
    if (!fracht_rest()) FAIL("kein Platz fuer den Packraum");
    if (want.puzzles && fracht_p.nlane < want.puzzles && !fracht_hidden() && !fracht_p.nlane) FAIL("kein Platz fuer ein Kistenraetsel");
    if (want.puzzles && fracht_p.nlane < 2 && fracht_pct(35 + 25 * want.puzzles)) fracht_secret();
    fracht_guard(true);
    const int share = (want.levels ? 15 : 8) + fracht_rn(30); int aim = 36, more = 0, lo, hi; b_range(&lo, &hi);
    for (int t = 0; t < 3; t++) {                                   /* what is really reached is less than what has been dug, and some of it is wider than it looks */
        fracht_fill(share, aim, more); if (t > 1) break;
        Figures F; b_figures(&F); if (F.narrow > 31 && F.cells >= lo + 5) break;
        aim = b_narrow() + 34 - F.narrow; more = b_cells() - F.cells; if (aim < 35) aim = 35;
    }
    fracht_loose(); fracht_sweep();
    fracht_guard(false);
    if (fracht_p.flood) { const int z = fracht_p.z[fracht_p.flood - 1], q = want.water; for (int i = z * AREA; i < (z + 1) * AREA; i++) if (!hard(i)) C1[i] |= wetness(q); }
    fracht_columns();
    fracht_rhythm();
    return b_ok();
}
