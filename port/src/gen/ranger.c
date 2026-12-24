/* The ranger post: a timber house on a clearing in the woods, a locked gate, and below the house the cellar, the galleries and the hoisting hall of an old mine.
 * First the plan (every choice the dice make, in one struct), then one function for every part, at the end ranger_build(), which reads like the mission.
 * The axis of the clearing is x = 11, the house looks to the south, the four arrive before it; the kit turns and mirrors the whole map at the end.
 *
 * THE MISSION   one arrives between the house and the locked gate (EXIT beside it), sheds to the left and right, lake or timber yard beside the house. Two stories:
 *               DOWN  the house is open. Something upstairs, on the jetty or in the barn opens the way from the cellar into the galleries; what opens the gate lies in their depth;
 *                     back up with a lift into a shed that has been closed till then.
 *               UP    the house is bolted. One goes down the shaft in the shed, through the galleries and up into the cellar; what opens the gate lies on top of the house;
 *                     its front door opens from inside only.
 *               Every wing has a danger and a way back of its own; a guard room without eggs; whoever comes back wakes the beasts that sleep before the gate.
 * WHAT CHANGES  the story; the house (block with a gallery, corner house, two houses with a bridge, tower) and where it stands (edge of the woods, middle with a yard behind it, in a
 *               palisade across the clearing); the side of the gate; lake, timber yard, garden or graves; woods or a palisade round it all; number, order, plans and turn of the
 *               levels below (three below a low house instead of an upper floor); which wing holds which solution.
 * HEIGHTS       a storey is two levels high, so a house looks like one: 11 ground floor, 12 timber, 13 upper floor, 14 timber, 15 lookout. Stone under the feet shows planks, a plate shows grass. */

enum { ranger_BLOCK, ranger_CORNER, ranger_TWIN, ranger_TOWER };                                    /* forms of the house */
enum { ranger_NORTH, ranger_MIDDLE, ranger_ACROSS };                                                /* at the edge of the woods, with a way round it or a yard behind it, in a palisade */
enum { ranger_GSOUTH, ranger_GSIDE, ranger_GLANE, ranger_GFRONT };                                  /* the gate: behind the four, beside them, at the end of the lane under the bridge, in the palisade */
enum { ranger_LAKE, ranger_YARD, ranger_GARDEN, ranger_GRAVES };                                    /* what lies beside the house */
enum { ranger_AISLE, ranger_RING, ranger_ROAD, ranger_HOIST, ranger_DRIFTS, ranger_CAVE };          /* plans of a level below */
enum { ranger_STORE, ranger_NEST, ranger_PUMPS, ranger_REST };                                      /* what a chamber is for */
typedef struct { int kind, z, turn; bool mirror, isle; int ix, iy, high; } ranger_Floor;            /* isle: at ix, iy (map) stands what is worth going there */
typedef struct { int x, y, z, d; bool ok; } ranger_Place;                                           /* a place for a solution: one stands there and looks to d */
typedef struct { int x0, y0, x1, y1, what; bool mirror, axis, back; } ranger_Zone;                  /* mirror: x counts from the east; axis: lies across the axis; back: behind the house */

static struct {
    int form, lay, gate; bool up, flat, loft, other;                                                /* other: the second look of the same house */
    int c0, c1, r0, r1;             /* the clearing */
    int hx, hy, hw, hd, porch;      /* the house, porch = depth of the gallery before it */
    int s0;                         /* first row of the four */
    int shedy, gateside, shaft;     /* first row of the sheds; the shed that is the gate (0 west, 1 east), -1 none; the shed over the shaft */
    int p0, p1;                     /* first and last row of the way on the axis */
    int lake; bool sunk, sump;      /* depth of the lake in levels; a pit in the hoisting hall; the lowest level stands under water */
    int nzone; ranger_Zone zone[4]; /* what lies round the house */
    int nfloor, foot; ranger_Floor floor[3];        /* foot: the level the shaft leads to */
    int nlock, what[3], lock[3];    /* [0] the gate, [1] between two levels or before a chamber, [2] before the innermost chamber */
    ranger_Place top, jetty, barn, yard, wake;
    int wood;                       /* the side of the clearing where the woods come up to it: 0 north, 1 left and right, 2 south, 3 none */
    bool lane, rest;
} ranger_;

/* ---------------------------------------------------------------- the plan */
static int ranger_back(int form, int lay) { return lay == ranger_ACROSS ? 5 : lay == ranger_MIDDLE ? (form == ranger_TWIN ? 5 : 3) : form == ranger_TOWER; }
static int ranger_deepness(int form) { const bool big = want.size == 2 && !want.safe; return form == ranger_BLOCK ? 7 + big : form == ranger_TWIN ? 8 + 2 * big : 9; }
static int ranger_gap(int form, int gate) { return form == ranger_TOWER ? 3 + (gate == ranger_GSOUTH) : form == ranger_BLOCK ? 3 : 2; }
static int ranger_rows(int form, int lay, int gate)                 /* rows of the clearing that this needs */
{
    return ranger_back(form, lay) + ranger_deepness(form) + (form == ranger_BLOCK) + ranger_gap(form, gate) + 3 + (gate == ranger_GSOUTH ? 4 : 1);
}
static void ranger_site(int cw, int ch)                             /* where everything stands on the clearing of that size */
{
    const int f = ranger_.form, l = ranger_.lay;
    if (cw < 17 && (f == ranger_CORNER || ranger_.lake)) cw = 17;   /* the uneven house needs a wide yard, a lake a place beside the house */
    ranger_.nzone = 0;
    ranger_.c0 = 11 - cw / 2; ranger_.c1 = 11 + cw / 2;
    if (!want.size && want.levels == 2 && ch > ranger_rows(f, l, ranger_.gate) + 1) ch = ranger_rows(f, l, ranger_.gate) + 1;       /* the cells are needed below */
    int slack = ch - ranger_rows(f, l, ranger_.gate), more = 0, gap = ranger_gap(f, ranger_.gate);
    ranger_.porch = f == ranger_BLOCK; ranger_.other = b_rn(2);
    if (slack && ranger_.porch && b_pct(60)) { ranger_.porch = 2; slack--; }
    if (slack) { const int roll = b_rn(2), g = f == ranger_TWIN ? 1 + roll : 2 + roll, a = g > slack ? slack : g; gap += a; slack -= a; }       /* the farther away, the more one sees of the house */
    if (slack && l != ranger_NORTH) { more = b_rn(slack + 1); slack -= more; }
    if (ranger_.gate == ranger_GSOUTH && slack) {                   /* the four have to see farther to the house than to the gate behind them */
        const int north = f == ranger_CORNER ? 4 + gap : f == ranger_TWIN ? 9 : gap + ranger_.porch, much = 3 + slack - north + 1;
        if (much > 0) { ch -= much; slack -= much; }
    }
    ranger_.r0 = 1 + (21 - ch) / 2; ranger_.r1 = ranger_.r0 + ch - 1;
    /* the sheds beside the four or beside the house; the other place is for the lake */
    const bool flank = f == ranger_BLOCK && l != ranger_ACROSS && ranger_.gate != ranger_GSIDE && ranger_.c0 < 3;
    const bool beside = flank && !want.safe && b_pct(50);
    ranger_.hd = ranger_deepness(f);
    ranger_.hw = f == ranger_CORNER ? (cw < 19 ? 11 : 15) : f == ranger_TWIN ? (cw < 19 ? 15 : 17) : f == ranger_TOWER ? 11 : cw < 19 ? 7 : beside ? 9 - 2 * ranger_.other : want.size == 2 ? 13 - 2 * ranger_.other : 9 - 2 * ranger_.other;
    ranger_.hx = 11 - ranger_.hw / 2; ranger_.hy = ranger_.r0 + ranger_back(f, l) + more;
    const int front = ranger_.hy + ranger_.hd + ranger_.porch;      /* first row before the house */
    ranger_.s0 = front + gap;
    ranger_.gateside = ranger_.gate == ranger_GSIDE ? b_rn(2) : -1;
    ranger_.shaft = ranger_.gateside < 0 ? b_rn(2) : !ranger_.gateside;
    ranger_.shedy = beside ? ranger_.hy + b_rn(ranger_.hd - 4) : ranger_.s0 - 1;
    ranger_.p0 = f != ranger_TWIN ? ranger_.hy + ranger_.hd : ranger_.hy + 3;
    ranger_.p1 = ranger_.gate == ranger_GSOUTH ? ranger_.r1 - 3 : ranger_.s0 + 2;
    const int c0 = ranger_.c0, r1 = ranger_.r1; ranger_Zone z = { c0, 0, 0, 0, 0, false, false, false };
    if (f == ranger_CORNER) { z.x0 = 13; z.x1 = 17; z.y0 = ranger_.hy + 7; z.y1 = ranger_.s0 - 2; }        /* the yard in the corner of the house */
    else if (beside) { z.x1 = 7; z.y0 = ranger_.shedy + 6 > front ? ranger_.shedy + 6 : front + 1; z.y1 = r1; }
    else { z.x1 = ranger_.hx - 2; z.y0 = ranger_.hy; z.y1 = ranger_.shedy - 2; }
    if (f != ranger_TWIN && l != ranger_ACROSS && z.x1 - z.x0 > 1 && z.y1 - z.y0 > 1) {
        ranger_.zone[ranger_.nzone++] = z;
        if (f != ranger_CORNER) { z.mirror = true; ranger_.zone[ranger_.nzone++] = z; }
    }
    if (ranger_.p1 == ranger_.s0 + 2 && r1 - ranger_.s0 > 5) ranger_.zone[ranger_.nzone++] = (ranger_Zone){ c0 + 1, ranger_.s0 + 4, 21 - c0, r1, 0, false, true, false };
    if (ranger_.gate == ranger_GSOUTH && r1 - ranger_.shedy > 7 && !beside && !ranger_.nzone) {       /* left and right of a gate behind the four */
        z = (ranger_Zone){ c0 + 1, ranger_.shedy + 6, 7, r1 - 1, 0, false, false, false };
        ranger_.zone[ranger_.nzone++] = z; z.mirror = true; ranger_.zone[ranger_.nzone++] = z;
    }
    if (l == ranger_ACROSS || (f == ranger_TWIN && l == ranger_MIDDLE)) ranger_.zone[ranger_.nzone++] = (ranger_Zone){ c0 + 1, ranger_.r0, 21 - c0, ranger_.hy - 3, 0, false, true, true };
}
static void ranger_plan(void)
{
    memset(&ranger_, 0, sizeof ranger_);
    const int size = want.size, few = want.levels == 0, many = want.levels == 2;
    static const int CW[3][3] = { { 17, 17, 15 }, { 21, 19, 19 }, { 21, 21, 21 } }, CH[3][3] = { { 18, 18, 17 }, { 21, 20, 20 }, { 21, 21, 21 } };
    const int cw = CW[size][want.levels], ch = CH[size][want.levels];
    /* the levels: the clearing, the upper floor, one to three below it; then lake, lookout, pit until there are enough */
    const int least = b_by(3, 5, 7, want.levels), most = few ? 4 : many ? (size ? 9 : 8) : 6;
    ranger_.nfloor = few ? (size ? 2 : 1) : many ? 3 : 2;
    ranger_.flat = few && size && want.water == 1;                  /* no level left for both a lake and an upper floor */
    ranger_.sump = few && size && want.water == 2;
    if (few && size == 2 && !ranger_.flat && b_pct(60)) { ranger_.nfloor = 3; ranger_.flat = true; }          /* three levels below a low house */
    if (few && !size && want.puzzles == 2) { ranger_.nfloor = 2; ranger_.flat = want.water > 0; }              /* three locks need more room than one level has */
    if (want.water && !ranger_.sump) ranger_.lake = 1;
    /* which house, where, and the gate: one of all that fit on the clearing */
    ranger_.form = ranger_BLOCK; ranger_.lay = ranger_NORTH; ranger_.gate = ranger_GSIDE;
    int list[4][12], fits[4] = { 0 }, forms[4], n = 0;
    for (int f = 0; f < 4; f++) for (int l = 0; l < 3; l++) for (int g = 0; g < 4; g++) {
        if (ranger_rows(f, l, g) > ch || (ranger_.flat && f != ranger_BLOCK && f != ranger_CORNER) || (f == ranger_TOWER && 3 + ranger_.nfloor + ranger_.lake > most)) continue;
        if (g == ranger_GLANE && f != ranger_TWIN) continue;
        if (f == ranger_TWIN && (g != ranger_GLANE || l == ranger_ACROSS)) continue;       /* whoever looks down the lane sees the gate under the bridge */
        if ((g == ranger_GFRONT && l != ranger_ACROSS) || (f == ranger_CORNER && l != ranger_NORTH)) continue;
        list[f][fits[f]++] = l * 4 + g;
    }
    for (int f = 0; f < 4; f++) if (fits[f]) forms[n++] = f;
    for (int t = 0; t < 12; t++) {                                  /* a lake needs a place beside the house */
        if (n && !want.safe) { const int k = b_rn(n), f = forms[k], c = b_rn(fits[f]); ranger_.form = f; ranger_.lay = list[f][c] / 4; ranger_.gate = list[f][c] % 4; }
        ranger_site(cw, ch);
        if (!ranger_.lake || ranger_.nzone) break;
    }
    bool deep = ranger_.nzone > 0;                                  /* room for steps down two levels in every one of them */
    for (int k = 0; k < ranger_.nzone; k++) { const ranger_Zone *q = &ranger_.zone[k]; deep = deep && (q->axis ? q->x1 - q->x0 > 9 : (q->x1 - q->x0 > 3 && q->y1 - q->y0 > 8) || q->y1 - q->y0 > 10); }
    ranger_.loft = ranger_.form == ranger_TOWER;
    int used = 1 + !ranger_.flat + ranger_.loft + ranger_.nfloor + ranger_.lake, wish[3] = { 0, 1, 2 };
    if (!want.safe) b_mix(wish, 3);
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 3; k++) {
        const bool roll = b_pct(50);
        if (used - (pass && ranger_.lake > 1) >= (pass ? least : most) || (!pass && (want.safe || roll))) continue;
        if (wish[k] == 0 && !ranger_.loft && !ranger_.flat) { ranger_.loft = true; used++; }
        if (wish[k] == 1 && !ranger_.sunk && ranger_.nfloor > 1 && !ranger_.sump && !(ranger_.lake == 2 && ranger_.nfloor == 3)) { ranger_.sunk = true; used++; }
        if (wish[k] == 2 && deep && used < most && ranger_.lake == 1 && want.water == 2 && ranger_.form != ranger_TOWER && !(ranger_.sunk && ranger_.nfloor == 3)) { ranger_.lake = 2; used++; }
    }
    for (int k = 0; k < ranger_.nzone; k++) { const int w = ranger_YARD + b_rn(3); ranger_.zone[k].what = w; }
    if (ranger_.lake && ranger_.nzone) {
        const int k = b_rn(ranger_.nzone); const bool both = b_pct(50);
        ranger_.zone[k].what = ranger_LAKE;
        if (ranger_.nzone > 1 && k < 2 && ranger_.zone[1].mirror && (want.water == 2 || (size < 2 && both))) ranger_.zone[!k].what = ranger_LAKE;
    }
    /* the levels below, one under the other, each with another plan and turned another way */
    static const int CELLAR[4] = { ranger_AISLE, ranger_RING, ranger_AISLE, ranger_ROAD }, MINE[4] = { ranger_HOIST, ranger_ROAD, ranger_DRIFTS, ranger_CAVE };
    const int m = b_rn(4), c = b_rn(4), m2 = b_rn(3), m1 = b_rn(3); const bool dug = b_pct(60);
    ranger_.floor[0].kind = want.safe ? ranger_AISLE : CELLAR[c];
    ranger_.floor[1].kind = want.safe ? ranger_ROAD : MINE[m]; ranger_.floor[2].kind = want.safe ? ranger_DRIFTS : MINE[(m + 1 + m2) & 3];
    if (ranger_.nfloor == 1 && dug && !want.safe) ranger_.floor[0].kind = MINE[m1];
    if (ranger_.sunk) { if (ranger_.floor[2].kind == ranger_HOIST) ranger_.floor[2].kind = ranger_DRIFTS; ranger_.floor[1].kind = ranger_HOIST; }
    if (size == 1 && ranger_.lake && ranger_.nfloor > 1 && ranger_.floor[1].kind != ranger_HOIST && ranger_.floor[1].kind != ranger_CAVE && (ranger_.nfloor < 3 || ranger_.floor[2].kind != ranger_CAVE)) ranger_.floor[1].kind = ranger_HOIST;       /* where water takes the clearing the large hall is below */
    if (ranger_.floor[0].kind == ranger_.floor[1].kind) ranger_.floor[0].kind = ranger_AISLE;
    for (int k = 0; k < 3; k++) {
        ranger_Floor *q = &ranger_.floor[k]; const int t = b_rn(4), i = b_rn(2);
        q->high = k ? (q->kind == ranger_DRIFTS ? 1 : 2) : q->kind == ranger_AISLE || ranger_.lake == 2 ? 1 : 2;
        q->z = k == 0 ? (ranger_.lake > 1 ? 7 : q->high == 1 && !ranger_.lake ? 9 : 8) : ranger_.floor[k - 1].z - 3 - (k == 2 && ranger_.sunk);
        q->turn = want.safe ? k & 1 : t; q->mirror = i;
    }
    ranger_.up = ranger_.nfloor > 1 && !want.safe && b_pct(45);
    ranger_.foot = !ranger_.up ? ranger_.nfloor - 1 : ranger_.nfloor > 2 && b_pct(50) ? 2 : 1;
    { const int w = b_rn(4); ranger_.wood = want.safe || (w == 1 && size < 2 && (ranger_.lake || many)) ? 3 : w; }
    /* the locks */
    static const int KINDS[4] = { LK_KEY, LK_WALL, LK_SWITCH, LK_FIELD };
    int k[4] = { 0, 1, 2, 3 }; if (!want.safe) b_mix(k, 4);
    ranger_.nlock = b_by(1, 2, 3, want.puzzles); { const bool two = b_pct(50); if (ranger_.nlock < 3 && (size == 2 || (size && two && ranger_.nlock == 1))) ranger_.nlock++; }
    if (want.safe) ranger_.nlock = 1;
    for (int i = 0; i < 3; i++) ranger_.what[i] = KINDS[k[i]];
    if (ranger_.what[0] == LK_WALL) { ranger_.what[0] = ranger_.what[1]; ranger_.what[1] = LK_WALL; }       /* a gate looks like one */
    if (ranger_.sump && !ranger_.up && ranger_.nlock > 1) {         /* the lowest level stands under water, only a wall holds that */
        const int in = ranger_.nlock - 1; int w = in; for (int i = 0; i < 3; i++) if (ranger_.what[i] == LK_WALL) w = i;
        ranger_.what[w] = ranger_.what[in]; ranger_.what[in] = LK_WALL;
    }
}

/* ---------------------------------------------------------------- the clearing */
static ranger_Place ranger_place(int x, int y, int z, int d)        /* in coordinates of the map */
{
    const int i = b_abs(x, y, z);
    return (ranger_Place){ cx(i), cy(i), z, dirof(0, d), i >= 0 };
}
static void ranger_clearing(void)
{
    const int c0 = ranger_.c0, r0 = ranger_.r0, r1 = ranger_.r1, s0 = ranger_.s0, front = ranger_.hy + ranger_.hd + ranger_.porch;
    for (int k = 0; k < 4; k++) b_hollow(k == 1 ? 22 : 0, k == 2 ? 22 : 0, k == 3 ? 0 : 22, k == 0 ? 0 : 22, GROUND, 18);       /* above the rim of the map one sees the night sky */
    for (int k = 0; k < 4; k++) wall_(ci(k & 1 ? 22 : 0, k & 2 ? 22 : 0, GROUND));        /* else the kit takes its corners for pits and fills them up to the top */
    b_beat("Lichtung", 1, 1);
    b_sym(SYM_X);
    const int lawn = b_room(c0, r0, 11, r1, GROUND, 1, R_SKY | R_PLATE); b_use(lawn, T_REST);
    /* ways: from the house to the four, from them to the sheds */
    for (int y = ranger_.p0; y <= ranger_.p1; y++) for (int x = 10; x <= 11; x++) b_keep(x, y, GROUND);
    for (int x = 6; x <= 9; x++) b_keep(x, ranger_.shedy + 2, GROUND);
    if (ranger_.shedy < s0 - 1) for (int y = ranger_.shedy + 2; y <= s0 + 1; y++) b_keep(6, y, GROUND);
    if (ranger_.form == ranger_CORNER && ranger_.up) for (int x = ranger_.hx + 2; x <= 10; x++) b_keep(x, front, GROUND);
    if (ranger_.lay == ranger_MIDDLE) { for (int x = ranger_.hx - 1; x <= 11; x++) b_keep(x, ranger_.hy - 1, GROUND); for (int y = ranger_.hy - 1; y <= front; y++) b_keep(ranger_.hx - 1, y, GROUND); }
    /* the woods, and an avenue where the four arrive */
    for (int y = 1; y <= 21; y++) for (int x = 1; x <= 11; x++) if (x < c0 || y < r0 || y > r1) b_put(x, y, GROUND, 1, P_STATUE);
    if (c0 > 1) for (int y = r0; y <= r1; y++) for (int x = c0; x <= 11; x++) if (x == c0 || y == r0 || (y == r1 && (r1 > s0 + 3 || x < 7))) {        /* where the four stand close to it their avenue stays free */
        const int side = x == c0 ? 1 : y == r0 ? 0 : 2;             /* a palisade with the woods behind it, or the trees themselves */
        if (ranger_.wood == side) b_put(x, y, GROUND, 1, P_STATUE); else { b_put(x, y, GROUND, 1, P_STONE); b_put(x, y, GROUND + 1, 1, P_STATUE); }
    }
    for (int y = s0; y > front; y -= 3) b_put(8, y, GROUND, 1, P_STATUE);
    b_put(8, s0 + 2, GROUND, 1, P_STATUE);
    b_sym(SYM_NONE);
}
static const uint8_t *ranger_dry(const bool *shut)                  /* where one walks on the ground without swimming, from the four on; shut: cells that are to be closed */
{
    static uint8_t dry[AREA]; static int q[AREA]; int h = 0, t = 0; const int s = b_abs(11, ranger_.s0 + 1, GROUND);
    memset(dry, 0, sizeof dry); dry[s % AREA] = 1; q[t++] = s;
    if (ranger_.lay == ranger_ACROSS) { const int b = b_abs(11, ranger_.hy - 1, GROUND); dry[b % AREA] = 1; q[t++] = b; }
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !dry[j % AREA] && s_rm[j] && airy(j) && stands(j) && !(shut && shut[j % AREA])) { dry[j % AREA] = 1; q[t++] = j; } } }
    return dry;
}
static bool ranger_lawn(int x, int y) { const int i = b_abs(x, y, GROUND); return i >= 0 && s_rm[i] && airy(i) && (C1[i] & C_FLOOR) && !(C1[i] & (C_WATER | C_AUX)) && !(s_fl[i] & (F_FIX | F_TAKEN)); }
static int ranger_axis(const ranger_Floor *q) { return q->kind == ranger_CAVE ? SYM_180 : q->turn & 1 ? SYM_Y : SYM_X; }        /* how that level is laid out, seen from above */
static bool ranger_bytree(int x, int y)                             /* beside or across from a tree or a post */
{
    for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) { const int j = b_abs(x + a, y + b, GROUND); if (j >= 0 && (a || b) && (kind(j) == B_SCENERY || kind(j) == B_PIPE)) return true; }
    return false;
}
static void ranger_copse(void)                                      /* single trees left standing on the clearing, always two and two */
{
    const int most = want.safe ? 1 : 1 + b_rn(3);
    b_sym(SYM_X);
    for (int t = 0; t < most; t++) {
        int n = 0, bx = 0, by = 0;
        for (int y = 3; y < 20; y++) for (int x = 3; x < 10; x++) {
            bool ok = !(s_fl[b_abs(x, y, GROUND)] & F_KEEP) && (x > 7 || !(s_fl[b_abs(x + 1, y, GROUND)] & F_KEEP));
            for (int b = -1; b < 2 && ok; b++) for (int a = -1; a < 2 && ok; a++) ok = ranger_lawn(x + a, y + b) && ranger_lawn(22 - x - a, y + b) && !ranger_bytree(x + a, y + b);
            if (ok && lot(&n)) { bx = x; by = y; }
        }
        if (n) b_put(bx, by, GROUND, 1, P_STATUE);
    }
    b_sym(SYM_NONE);
}
static bool ranger_post(int x, int y, int ox, int oy)               /* the palisade can stand at x, y with a beat for the guard at ox, oy, on both sides of the axis */
{
    for (int m = 0; m < 2; m++) { const int X = m ? 22 - x : x, O = m ? 22 - ox : ox; if (!ranger_lawn(X, y) || !ranger_lawn(O, oy) || ranger_bytree(X, y) || (s_fl[b_abs(X, y, GROUND)] & F_KEEP)) return false; }
    return true;
}
static void ranger_fence(void)                                      /* the largest clearing reaches the edge of the map: a palisade with trees behind its top, and a narrow beat for the guard between it and the edge. One stands behind a house with a yard at its back, too */
{
    const int phase = b_rn(3); static bool put[AREA]; memset(put, 0, sizeof put);
    for (int k = 0; k < ranger_.nzone; k++) if (ranger_.zone[k].back) for (int x = ranger_.c0 + 1; x < 10; x++) {
        const int y = ranger_.hy - 2; bool ok = (x + phase) % 5 != 0 && ranger_post(x, y, x, y + 1);
        for (int m = 0; m < 2 && ok; m++) { const int u = b_abs(m ? 22 - x : x, y - 1, GROUND - 1); ok = hard(u) || (wetc(u) && !stairlo(u) && kind(u) < 0); }        /* not where one comes out of the lake */
        if (ok) put[y * MW + x] = true;
    }
    for (int s = 0; s < 3 && ranger_.c0 < 2; s++) for (int p = 2; p <= (s == 1 ? 20 : 11); p++) {
        const int x = s == 1 ? 2 : p, y = s == 0 ? 2 : s == 1 ? p : 20, ox = s == 1 ? 1 : p, oy = s == 0 ? 1 : s == 1 ? p : 21;
        if ((p + phase) % 6 && ranger_post(x, y, ox, oy)) put[y * MW + x] = true;
    }
    for (bool more = true; more;) {                                 /* nobody is shut in behind it */
        more = false;
        for (int a = 0; a < AREA; a++) if (put[a] && a % MW < 11) put[a - a % MW + 22 - a % MW] = true;
        const uint8_t *dry = ranger_dry(put);
        for (int a = 0; a < AREA; a++) if (put[a]) for (int d = 0; d < 4; d++) { const int j = stepc(GROUND * AREA + a, d) % AREA; if (!dry[j] && !put[j] && s_rm[GROUND * AREA + j] && ranger_lawn(j % MW, j / MW)) { put[a] = put[a - a % MW + 22 - a % MW] = false; more = true; } }
    }
    b_sym(SYM_X);
    for (int a = 0; a < AREA; a++) if (put[a] && a % MW < 12) { b_put(a % MW, a / MW, GROUND, 1, P_STONE); b_put(a % MW, a / MW, GROUND + 1, 1, P_STATUE); }
    b_sym(SYM_NONE);
}
static void ranger_edge(void)                                       /* the figures count trees at the edge as part of the open ground */
{
    for (int i = GROUND * AREA; i < (GROUND + 1) * AREA; i++) if (kind(i) == B_SCENERY && !s_rm[i]) for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && s_rm[j] && airy(j) && stands(j) && !wetc(j)) { s_rm[i] = s_rm[j]; break; } }
}
static void ranger_paths(void)                                      /* planks where people walk; the last thing that is drawn on the ground */
{
    const int s0 = ranger_.s0;
    b_sym(SYM_X);
    b_clear(10, ranger_.p0, 11, ranger_.p1, GROUND, GROUND);
    if (ranger_.shedy == s0 - 1) b_clear(6, s0 + 1, 9, s0 + 1, GROUND, GROUND); else b_clear(6, ranger_.shedy + 2, 6, ranger_.shedy + 2, GROUND, GROUND);
    b_sym(SYM_NONE);
}

/* ---------------------------------------------------------------- the ways down are dug before the levels they lead to: what lies round them is held till those are drawn */
static int ranger_held[1600], ranger_nheld, ranger_feet[4], ranger_nfeet, ranger_knob[24], ranger_nknob; static uint32_t ranger_face[24];
static void ranger_hold(int i)
{
    if (i < 0 || !hard(i) || (s_fl[i] & F_FIX) || ranger_nheld >= 1600) return;
    s_fl[i] |= F_FIX; ranger_held[ranger_nheld++] = i;
}
static void ranger_mask(void)                                       /* a room that is drawn over the button of a lift fails; it is only to go round it, as round everything that is held */
{
    ranger_nknob = 0;
    for (int i = AREA; i < GROUND * AREA; i++) if ((C1[i] & C_PANEL) && ranger_nknob < 24) { ranger_knob[ranger_nknob] = i; ranger_face[ranger_nknob++] = C1[i]; C1[i] &= ~(uint32_t)C_PANEL; }
}
static void ranger_release(void) { for (int k = 0; k < ranger_nknob; k++) C1[ranger_knob[k]] = ranger_face[k]; for (int k = 0; k < ranger_nheld; k++) s_fl[ranger_held[k]] &= (uint8_t)~F_FIX; ranger_nheld = 0; }
static void ranger_holdround(int i, int out)                        /* the walls of the shaft cell i; out: the side that stays open, in directions of the map */
{
    for (int d = 0; d < 4; d++) if (d != out) { const int j = stepc(i, d); ranger_hold(j); if (j >= 0 && cz(j) < GROUND) ranger_hold(stepc(j, (d + 1) & 3)); }
}
static void ranger_shafts(void)                                     /* b_join() would dig right beside the shaft of a lift, one would fall into it: between its ends the walls stay for good */
{
    for (int l = 0; l < s_nlift; l++) for (int z = s_lift[l].z0 + 1; z < s_lift[l].z1; z++) for (int d = 0; d < 4; d++) { const int j = stepc(ci(s_lift[l].x, s_lift[l].y, z), d); if (j >= 0 && hard(j)) s_fl[j] |= F_FIX; }
}
static void ranger_foot(int i)                                      /* the cell before the stairs or the lift below: on its other sides one goes on */
{
    if (i <= 0) return;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); for (int k = 0; j >= 0 && k < ranger_nheld; k++) if (ranger_held[k] == j) { s_fl[j] &= (uint8_t)~F_FIX; ranger_held[k] = 0; } }
    if (i > 0 && ranger_nfeet < 4) { dig(i); if (!s_rm[i]) roomcell(newroom(cz(i), 1, false, true), i, 0); ranger_feet[ranger_nfeet++] = i; }
}
/* stairs from x, y on the ground floor down to the first level below, away from the one who arrives there in direction d; the last cells of them run under a wall */
static void ranger_down(int x, int y, int d)
{
    const int z = ranger_.floor[0].z, n = GROUND - z;
    b_stairs(x + 2 * n * DX[d], y + 2 * n * DY[d], z, (d + 2) & 3, n);
    for (int q = 1; q <= 2 * n; q++) for (int l = 0; l < 2; l++) { const int zz = GROUND - 1 - (q - 1) / 2 + l; if (zz < GROUND) ranger_holdround(b_abs(x + q * DX[d], y + q * DY[d], zz), -1); }
    ranger_foot(b_abs(x + (2 * n + 1) * DX[d], y + (2 * n + 1) * DY[d], z));
}

/* ---------------------------------------------------------------- the four houses, each in coordinates of its own: row 0 is the back wall, the front looks to the south */
static void ranger_door(int x, int y, int d)                        /* the front door, one walks out in direction d. In a bolted house: a narrow lobby where one wakes the beasts, then the switch, then the door */
{
    if (!ranger_.up) { b_door(x, y, GROUND, d); return; }
    const int e = (d + 1) & 3, a = x - 2 * DX[d], b = y - 2 * DY[d];
    b_fill(a + DX[e], b + DY[e], a + DX[e], b + DY[e], GROUND, GROUND); b_fill(a - DX[e], b - DY[e], a - DX[e], b - DY[e], GROUND, GROUND);
    b_oneway(x, y, GROUND, d);
    ranger_.wake = ranger_place(a, b, GROUND, d);
}
static void ranger_canopy(int x0, int y0, int x1, int y1, int z)    /* a roof on corner columns over a lookout, its floor is z */
{
    b_put(x0, y0, z, 2, P_STONE); b_put(x1, y0, z, 2, P_STONE); b_put(x0, y1, z, 2, P_STONE); b_put(x1, y1, z, 2, P_STONE);
    b_fence(x0, y0, x1, y1, z, 1, P_PIPE);
    b_fill(x0, y0, x1, y1, z + 2, z + 2); b_fill(x0 + 1, y0 + 1, x1 - 1, y1 - 1, z + 3, z + 3);
}
static void ranger_block(void)                                      /* two storeys, a gallery on posts along the front */
{
    const int w = ranger_.hw, d = ranger_.hd, m = w / 2, p = ranger_.porch; const bool up = !ranger_.flat, roofed = !ranger_.other;
    b_fill(0, 0, w - 1, d - 1, GROUND, up ? 14 : 12);
    b_sym(SYM_X);
    b_beat("Haus", 1, 1);
    const int hall = b_room(2, 1, m, d - 2, GROUND, 1, 0); b_room(1, 1, 1, up ? 1 : d - 2, GROUND, 1, R_ADD);
    if (w > 7) b_put(m - 1, 3, GROUND, 1, P_PIPE);
    if (w > 9) b_put(m - 3, 3, GROUND, 1, P_PIPE);
    b_use(hall, T_HALL); b_alone(hall);
    b_fill(0, d, m, d - 1 + p, 12, 12);                             /* the gallery, or the roof of the porch */
    for (int x = 0; x < m; x += 2) b_put(x, d - 1 + p, GROUND, 1, P_PIPE);
    if (up) {
        b_beat("Obergeschoss", 2, 2);
        const int r = b_room(2, 1, m, d - 2, 13, 1, 0); b_room(1, d - 1, m, d - 1, 13, 1, R_ADD);
        if (!ranger_.loft) b_room(1, 1, 1, 2, 13, 1, R_ADD);
        b_use(r, T_GUARD);
        if (w > 9) { b_fill(m - 2, 1, m - 2, d - 2, 13, 13); b_arch(m - 2, 3, 13, 1); }       /* three rooms, open towards the gallery */
        else if (w > 7) b_put(m - 1, 2, 13, 1, P_PIPE);
        b_use(b_room(0, d, m, d - 1 + p, 13, 1, roofed ? 0 : R_SKY), T_WAY);
        for (int x = 0; x <= m; x++) b_put(x, d - 1 + p, 13, 1, P_PIPE);        /* a railing without a gap: nobody jumps into the tree tops */
        b_put(0, d, 13, 1, P_PIPE);
        if (roofed) b_fill(0, d, m, d - 1 + p, 14, 14);
        if (ranger_.loft) {                                         /* a lookout under a roof */
            b_beat("Ausguck", 2, 2);
            b_use(b_room(0, 0, m, 4, 15, 1, R_SKY), T_GUARD);
            ranger_canopy(0, 0, w - 1, 4, 15);
            b_fill(1, 5, m, d - 1, 15, 15);
        }
    }
    if (!ranger_.loft) { const int t = up ? 15 : 13; b_fill(1, 1, m, d - 1, t, t); if (w > 7 || ranger_.other) b_fill(3, 2, m, d - 3, t + 1, t + 1); }
    b_sym(SYM_NONE);
    if (up) b_stairs(1, 2, GROUND, 2, 2);                           /* up on the left, down on the right */
    if (ranger_.loft) { b_stairs(w - 2, 5, 13, 0, 2); b_fill(w - 2, 4, w - 2, 4, 15, 15); }
    b_fill(w - 2, 4, w - 2, 5, GROUND, GROUND);
    ranger_down(w - 2, 1, 2);
    ranger_door(m, d - 1, 2);
    if (ranger_.lay == ranger_ACROSS || (ranger_.lay != ranger_NORTH && !ranger_.up)) b_door(m, 0, GROUND, 0);
    ranger_.top = ranger_.loft ? ranger_place(m, 1, 15, 0) : up ? ranger_place(m, 1, 13, 0) : ranger_place(1, 1, GROUND, 0);
}
static void ranger_corner(void)                                     /* a long wing and a short one round a yard, a gallery on posts before them */
{
    const int w = ranger_.hw, m = w / 2, big = w > 11, s = big ? 5 : 4, d = ranger_.hd, a = big ? 8 : 4; const bool up = !ranger_.flat; const int t = up ? 14 : 12;
    b_fill(0, 0, w - 1, 4, GROUND, t); b_fill(0, 5, s - 1, d - 1, GROUND, t);
    b_beat("Haus", 1, 1);
    const int hall = b_room(s, 1, a, 3, GROUND, 1, 0); b_room(a, 2, w - 2, 3, GROUND, 1, R_ADD);
    b_use(hall, T_HALL); b_alone(hall);
    const int west = b_room(2, 1, s - 2, d - 2, GROUND, 1, 0); b_room(1, 1, 1, up ? 2 : d - 2, GROUND, 1, R_ADD); b_use(west, T_STORE);
    b_arch(s - 1, 2, GROUND, 1);
    if (up) {
        b_fill(s, 5, w - 1, 6, 12, 12);
        b_beat("Obergeschoss", 2, 2);
        const int r = b_room(s, 1, w - 2, 3, 13, 1, 0), q = b_room(2, 1, s - 2, d - 2, 13, 1, 0); b_room(1, 1, 1, 2, 13, 1, R_ADD); b_room(1, d - 2, 1, d - 2, 13, 1, R_ADD);
        b_use(r, T_GUARD); b_use(q, T_REST);
        b_arch(s - 1, 2, 13, 1);
        b_use(b_room(s, 5, w - 1, 6, 13, 1, R_SKY), T_WAY);
        for (int x = s; x < w; x++) b_put(x, 6, 13, 1, P_PIPE);
        b_put(w - 1, 5, 13, 1, P_PIPE);
        b_put(s, 7, GROUND, 3, P_PIPE);                             /* a down pipe in the corner: the first pipe of a row has to stand beside two others, else one squeezes past it and jumps into the trees */
        b_arch(big ? w - 4 : w - 3, 4, 13, 0); b_arch(s - 1, 5, 13, 1);
        b_stairs(1, 3, GROUND, 2, 2);
        if (ranger_.loft) {
            b_beat("Ausguck", 2, 2);
            b_use(b_room(w - 5, 0, w - 1, 4, 15, 1, R_SKY), T_GUARD);
            ranger_canopy(w - 5, 0, w - 1, 4, 15);
            b_stairs(big ? 9 : 5, 1, 13, 1, 2); b_fill(w - 5, 1, w - 5, 1, 15, 15);
        }
    } else b_floor(s, 5, w - 1, 6, 12);
    for (int x = w - 1; x > m + 1; x -= 2) b_put(x, 6, GROUND, 1, P_PIPE);
    if (s < m - 1) b_put(s, 6, GROUND, 1, P_PIPE);
    b_fill(1, 1, ranger_.loft ? (big ? 7 : 3) : w - 2, 3, t + 1, t + 1); b_fill(1, 4, s - 2, d - 2, t + 1, t + 1);
    b_fill(a + 3, 1, a + 4, 1, GROUND, GROUND);
    ranger_down(a, 1, 1);
    if (ranger_.up) ranger_door(2, d - 1, 2); else ranger_door(big ? m : m + 1, 4, 2);
    if (!ranger_.up) b_door(s - 1, 5, GROUND, 1);
    ranger_.top = ranger_.loft ? ranger_place(w - 2, 2, 15, 0) : up ? ranger_place(w - 2, 1, 13, 0) : ranger_place(w - 2, 2, GROUND, 0);
}
static void ranger_twin(void)                                       /* two houses, the only way from one to the other is the bridge between their upper floors */
{
    const int w = ranger_.hw, d = ranger_.hd, m = w / 2, r = d - 2, c = ranger_.up ? 3 : w - 4;      /* c: where the stairs to the cellar are */
    b_sym(SYM_X);
    b_fill(0, 0, 4, d - 1, GROUND, 14); b_fill(1, 1, 3, d - 2, 15, 15);
    b_beat("Haus", 1, 1);
    const int lower = b_room(2, 1, 3, r, GROUND, 1, 0); b_room(1, r, 1, r, GROUND, 1, R_ADD);
    b_beat("Obergeschoss", 2, 2);
    const int upper = b_room(2, 1, 3, r, 13, 1, 0); b_room(1, 1, 1, 1, 13, 1, R_ADD);
    b_fill(5, 5, m, 6, 12, 12);
    b_use(b_room(5, 5, m, 6, 13, 1, R_SKY), T_WAY);
    b_arch(4, 5, 13, 1);
    b_put(5, 5, GROUND, 1, P_PIPE);
    if (ranger_.other) b_fill(5, 5, m, 6, 14, 14);                  /* a roof over the bridge */
    b_stairs(1, 5, GROUND, 0, 2);
    b_sym(SYM_NONE);
    b_use(lower, T_STORE); b_use(lower + 1, T_HALL); b_alone(lower + 1); b_use(upper, T_STORE); b_use(upper + 1, T_GUARD);
    if (ranger_.loft) {
        b_beat("Ausguck", 2, 2);
        const int o = ranger_.up ? 0 : w - 5;
        b_fill(o, 0, o + 4, d - 1, 14, 14); b_clear(o, 0, o + 4, d - 1, 15, 16);
        b_use(b_room(o, 0, o + 4, d - 1, 15, 1, R_SKY), T_GUARD);
        ranger_canopy(o, 0, o + 4, d - 1, 15);
        b_stairs(c, 5, 13, 0, 2); b_fill(c, 4, c, 5, 15, 15);       /* a wooden box over the foot of the stairs: there is no stone under it for planks */
    }
    /* the west house is open (or where one comes up from the cellar), the east one opens from inside only */
    b_fill(c, 4, c, 5, GROUND, GROUND);
    ranger_down(c, 1, 2);
    if (!ranger_.up) b_door(4, r, GROUND, 3);
    b_oneway(w - 5, r, GROUND, 3);
    if (ranger_.up) ranger_.wake = ranger_place(w - 3, r, GROUND, 3);
    ranger_.top = ranger_.loft ? ranger_place((ranger_.up ? 0 : w - 5) + 2, 1, 15, 0) : ranger_place(w - 4, 1, 13, 0);
}
static void ranger_tower(void)                                      /* a low house, behind it a tower with winding stairs and a platform under a roof, a terrace round its foot */
{
    b_fill(0, 1, 10, 8, GROUND, 12); b_fill(3, 0, 7, 4, GROUND, 14);
    b_beat("Haus", 1, 1);
    b_sym(SYM_X);
    const int hall = b_room(2, 5, 5, 7, GROUND, 1, 0); b_room(1, 7, 1, 7, GROUND, 1, R_ADD);
    b_use(hall, T_HALL); b_alone(hall);
    b_beat("Ausguck", 2, 2);
    b_fill(2, -1, 5, 5, 14, 14);
    const int top = b_room(2, -1, 5, 5, 15, 1, R_SKY);
    b_use(top, T_GUARD);
    b_sym(SYM_NONE);
    int tx, ty; b_site(4, 1, 3, 3, 3, false); b_spiral(0, 0, GROUND, 4, &tx, &ty); b_end();
    b_arch(4, 4, GROUND, 0);
    ranger_canopy(2, -1, 8, 5, 15);
    b_beat("Obergeschoss", 2, 2);                                   /* the terrace on the low roof */
    b_use(b_room(0, 5, 10, 8, 13, 1, R_SKY), T_GARDEN); b_room(0, 1, 2, 4, 13, 1, R_SKY | R_ADD); b_room(8, 1, 10, 4, 13, 1, R_SKY | R_ADD);
    b_sym(SYM_X); for (int x = 0; x < 6; x++) b_put(x, 8, 13, 1, P_PIPE);
    for (int y = 1; y < 8; y++) b_put(0, y, 13, 1, P_PIPE);
    b_put(1, 1, 13, 1, P_PIPE); b_put(2, 1, 13, 1, P_PIPE); b_put(2, 2, 13, 1, P_PIPE); b_sym(SYM_NONE);
    b_stairs(1, 6, GROUND, 0, 2);
    b_fill(9, 2, 9, 3, GROUND, GROUND);
    ranger_down(9, 6, 0);
    ranger_door(5, 8, 2);
    if (ranger_.lay == ranger_ACROSS) b_door(0, 7, GROUND, 3);
    ranger_.top = ranger_place(5, 0, 15, 2);
}
static void ranger_house(void)
{
    const int f = ranger_.form; ranger_nheld = ranger_nfeet = 0;
    b_site(ranger_.hx, ranger_.hy, ranger_.hw, ranger_.hd + ranger_.porch, 0, false);
    if (f == ranger_BLOCK) ranger_block(); else if (f == ranger_CORNER) ranger_corner(); else if (f == ranger_TWIN) ranger_twin(); else ranger_tower();
    b_end();
    if (ranger_.lay == ranger_ACROSS) {                             /* the palisade */
        const int y = ranger_.hy + ranger_.hd - 1;
        b_sym(SYM_X); b_fill(1, y, ranger_.hx - 1, y, GROUND, 12); b_sym(SYM_NONE);
    }
}

/* ---------------------------------------------------------------- the gate and the sheds: 5 cells wide, row h - 1 is the front */
static void ranger_shell(int h)
{
    b_fill(0, 0, 4, h - 1, GROUND, 12); b_fill(1, 0, 3, h - 1, 13, 13); b_fill(2, 0, 2, h - 1, 14, 14);
}
static void ranger_gatehouse(int h)
{
    ranger_shell(h);
    ranger_.lock[0] = b_lock(ranger_.what[0], 2, h - 1, GROUND, 0);
    b_exit(2, h - 2, GROUND, 2);
    b_beside(2, h - 1, GROUND, 0, SG_EXIT);
}
static void ranger_shedsite(int side) { b_site(side ? 17 : 1, ranger_.shedy, 5, 5, side ? 1 : 3, false); }
static void ranger_gate(void)
{
    b_beat("Tor", 0, 0);
    const int roll = b_rn(2), side = roll || ranger_.form == ranger_TOWER ? 17 : 1, y = ranger_.hy;        /* the tower has a door to the west */
    if (ranger_.gate == ranger_GSOUTH) { b_site(9, ranger_.r1 - 2, 5, 3, 2, false); ranger_gatehouse(3); b_end(); }
    if (ranger_.gate == ranger_GLANE) {
        b_sym(SYM_X); b_fill(8, y, 9, y + 2, GROUND, 12); b_sym(SYM_NONE);
        b_site(9, y, 5, 3, 0, false); ranger_gatehouse(3); b_end();
    }
    if (ranger_.gate == ranger_GFRONT) { b_site(side, y + ranger_.hd - 3, 5, 3, 0, false); ranger_gatehouse(3); b_end(); }
    for (int s = 0; s < 2; s++) { ranger_shedsite(s); if (s == ranger_.gateside) ranger_gatehouse(5); else ranger_shell(5); b_end(); }
}
static void ranger_sheds(void)                                      /* one stands over the shaft, the other one is a barn */
{
    const int zl = ranger_.floor[ranger_.foot].z, n = GROUND - zl, s = ranger_.shaft, o = !s; const bool up = ranger_.up, wind = up && b_pct(50);
    b_beat("Schachthaus", 0, 1);
    ranger_shedsite(s);
    if (wind) {                                                     /* winding stairs: the top of them lies at the front */
        static const int RX[8] = { 0, 1, 2, 2, 2, 1, 0, 0 }, RY[8] = { 0, 0, 0, 1, 2, 2, 2, 1 };
        int tx, ty, k = (2 * n + 6) & 7;                            /* one enters it below from the front; k: the cell of the ring where one leaves it above */
        b_site(1, 1, 3, 3, 3, false); b_spiral(0, 0, zl, n, &tx, &ty);
        const int in = b_abs(-1, 0, zl);
        b_end();
        for (; RY[k] < 2; k = (k + 1) & 7) b_way(1 + RX[(k + 1) & 7], 1 + RY[(k + 1) & 7], 1 + RX[(k + 1) & 7], 1 + RY[(k + 1) & 7], GROUND, 0);
        for (int z = zl; z < GROUND; z++) for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) if (b_abs(x, y, z) != in) ranger_hold(b_abs(x, y, z));
        ranger_foot(in);
        const int c = 1 + RX[k];
        b_door(c, 4, GROUND, 0); b_beside(c, 4, GROUND, 0, SG_NO0);
        for (int x = c < 2 ? c : 2; x <= (c < 2 ? 2 : c); x++) { b_clear(x, 5, x, 5, GROUND, GROUND); b_keep(x, 5, GROUND); }
    } else {
        const int d = 1 + b_rn(3);                                  /* where one leaves the lift below: not towards the rim of the map */
        if (up) { b_use(b_room(1, 2, 3, 3, GROUND, 1, 0), T_NONE); b_door(2, 4, GROUND, 0); b_beside(2, 4, GROUND, 0, SG_NO0); }        /* open: here one goes down */
        else { b_way(2, 2, 2, 3, GROUND, 0); b_oneway(2, 4, GROUND, 2); ranger_.wake = ranger_place(2, 2, GROUND, 2); }        /* closed till one comes up here: where one wakes the beasts, the switch, the door */
        b_lift(2, 1, zl, GROUND, d, 2);
        for (int z = zl; z < GROUND; z++) ranger_holdround(b_abs(2, 1, z), z == zl ? dirof(0, d) : -1);
        ranger_foot(b_abs(2 + DX[d], 1 + DY[d], zl));
        if (!up) b_shut(2, 1, 2, 3, GROUND);
    }
    b_end();
    if (o == ranger_.gateside) return;
    b_beat("Nebenkammern", 2, 2);
    ranger_shedsite(o);
    const int r = b_room(1, 1, 3, 3, GROUND, 1, 0); b_door(2, 4, GROUND, 0); 
    b_use(r, T_NEST);
    ranger_.barn = ranger_place(2, 1, GROUND, 0);
    b_end();
}

/* ---------------------------------------------------------------- round the house */
static void ranger_unkeep(int x, int y) { const int i = b_abs(x, y, GROUND); if (i >= 0) s_fl[i] &= (uint8_t)~F_KEEP; }
static bool ranger_shore(const ranger_Zone *q)                      /* steps out of the lake where they cut nothing off */
{
    static uint8_t shut[AREA]; static int o[AREA]; const int deep = ranger_.lake, zb = GROUND - deep; int n = 0, bx = 0, by = 0, bd = 0; const uint8_t *dry = ranger_dry(NULL);
    for (int y = q->y0 - 1; y <= q->y1 + 1; y++) for (int x = q->x0 - 1; x <= q->x1 + 1; x++) for (int d = 0; d < 4; d++) {
        const int e = b_abs(x, y, GROUND); bool ok = e >= AREA && airy(e) && stands(e) && !(s_fl[e] & (F_FIX | F_TAKEN)) && !(C1[e] & (C_AUX | C_WATER)) && dry[e % AREA]; int h = 0, t = 0, all = 0, foot = 0;
        memset(shut, 0, sizeof shut);
        for (int k = 1; k <= 2 * deep + 1 && ok; k++) for (int l = 1; l <= deep && ok; l++) {
            const int i = b_abs(x - k * DX[d], y - k * DY[d], GROUND - l); ok = i >= AREA && wetc(i) && airy(i) && !(s_fl[i] & F_FIX);
            if (ok && l == deep) { if (k <= 2 * deep) shut[i % AREA] = 1; else foot = i; }
        }
        if (!ok) continue;
        for (int v = q->y0; v <= q->y1; v++) for (int u = q->x0; u <= q->x1; u++) { const int i = b_abs(u, v, zb); all += !hard(i) && !shut[i % AREA]; }
        o[t++] = foot; shut[foot % AREA] = 1;
        while (h < t) { const int i = o[h++]; for (int s = 0; s < 4; s++) { const int j = stepc(i, s); if (j >= 0 && !hard(j) && !shut[j % AREA]) { shut[j % AREA] = 1; o[t++] = j; } } }
        if (t == all && lot(&n)) { bx = x; by = y; bd = d; }
    }
    if (n) b_poolsteps(bx, by, GROUND, bd);
    return n > 0;
}
static int ranger_quarters(void) { return want.water == 2 ? 4 * ranger_.lake : 2; }
static bool ranger_lake(const ranger_Zone *q)                       /* a lake with a jetty of planks, at its end two posts */
{
    const int x0 = q->x0, y0 = q->y0, x1 = q->x1, y1 = q->y1, w = x1 - x0 + 1, h = y1 - y0 + 1, my = (y0 + y1 + 1) / 2, zb = GROUND - ranger_.lake; int e;
    b_clear(x0, y0, x1, y1, GROUND, GROUND + 1);
    b_beat("See", 2, 2);
    if (h > 4 && w > 3) { b_use(b_pool(x0, y0 + 1, x1, y1 - 1, GROUND, ranger_quarters()), T_POOL); b_use(b_pool(x0 + 1, y0, x1 - 1, y1, GROUND, ranger_quarters()), T_POOL); }
    else b_use(b_pool(x0, y0, x1, y1, GROUND, ranger_quarters()), T_POOL);
    { const uint8_t *dry = ranger_dry(NULL); for (int k = 0; k < 4; k++) { const int x = k & 1 ? x1 : x0, y = k & 2 ? y1 : y0, i = b_abs(x, y, GROUND); if (i >= 0 && airy(i) && !dry[i % AREA] && !hard(i - AREA)) continue; if (i >= 0 && airy(i) && !dry[i % AREA]) b_put(x, y, GROUND, 1, P_STATUE); } }       /* a bank nobody gets to is a place for a tree */
    if (q->axis) {
        e = q->back ? y0 + 1 : y1 - 1;
        b_fill(11, q->back ? e : y0, 11, q->back ? y1 : e, zb, GROUND - 1); b_fill(10, e, 12, e, zb, GROUND - 1);
        for (int x = 10; x < 13; x += 2) { ranger_unkeep(x, e); b_put(x, e, GROUND, 1, P_PIPE); }
        ranger_.jetty = ranger_place(11, e, GROUND, q->back ? 0 : 2);
        if (!ranger_shore(q)) FAIL("See ohne Ufer");
        return true;
    }
    e = x0 + 1 + (w > 5);
    b_fill(e, my, x1, my, zb, GROUND - 1);
    if (h > 5 && w > 3) { b_fill(e, my - 1, e + 1, my - 1, zb, GROUND - 1); ranger_unkeep(e, my - 1); b_put(e, my - 1, GROUND, 1, P_PIPE); }
    ranger_.jetty = ranger_place(e, my, GROUND, 3);
    if (!ranger_shore(q)) FAIL("See ohne Ufer");
    return true;
}
static bool ranger_zones(void)
{
    for (int k = 0; k < ranger_.nzone; k++) {
        const ranger_Zone *q = &ranger_.zone[k]; bool ok = true; const int x0 = q->x0, x1 = q->x1, y0 = q->y0, y1 = q->y1;
        b_site(0, 0, MW, MW, 0, q->mirror);
        if (q->what == ranger_LAKE) ok = ranger_lake(q);
        else {
            b_beat("Vorhof", 2, 2);
            if (q->axis) b_sym(SYM_X);
            b_clear(x0, y0, x1, y1, GROUND + 1, GROUND + 1);
            const int r = b_room(x0, y0, q->axis ? 11 : x1, y1, GROUND, 1, R_SKY | R_PLATE);
            b_use(r, q->what == ranger_GARDEN ? T_GARDEN : q->what == ranger_GRAVES ? T_GRAVES : T_NEST);
            if (q->what == ranger_YARD) for (int y = y0 + 1; y < y1; y += 2) {       /* stacks of timber with lanes between them, and crates */
                const int e = q->axis ? 10 : x1;
                for (int x = x0 + 1; x < e; x += 3) { b_put(x, y, GROUND, 1, P_STONE); if (x + 1 < e) b_put(x + 1, y, GROUND, 1, P_STONE); }
                if (want.puzzles && !q->axis && y + 1 < y1 && s_ncrate < 6 && b_open(x0 + 2, y + 1, GROUND)) b_crate(x0 + 2, y + 1, GROUND);
            }
            b_sym(SYM_NONE);
        }
        if (q->back) ranger_.yard = q->what == ranger_LAKE ? ranger_.jetty : ranger_place(ranger_.hx, ranger_.hy - 1, GROUND, 2);        /* at the back wall of the house */
        b_end();
        if (!ok) return false;
    }
    return true;
}

/* ---------------------------------------------------------------- the levels below, each in a site of 23 x 23 that is turned */
static void ranger_arch(int x, int y, int z, int d)                 /* a frame, or only a gap where the stairs to this level stand beside it */
{
    const int e = (d + 1) & 3; bool ok = true;
    for (int k = 0; k < s_nim; k++) for (int s = -1; s < 2; s++) { const int i = at(k, x + s * DX[e], y + s * DY[e], z); if (i < 0 || (s_fl[i] & F_FIX && (!s || !hard(i))) || !hard(i + AREA)) ok = false; for (int f = 0; f < ranger_nfeet; f++) ok = ok && !(s && ranger_feet[f] == i); }        /* it reaches one level up, where a lake may be */
    if (ok) b_arch(x, y, z, d); else b_way(x, y, x, y, z, 0);
}
static int ranger_less(const ranger_Floor *q) { return !want.size && q == &ranger_.floor[2]; }       /* the lowest of three levels of a small map is smaller still */
static void ranger_aisle(ranger_Floor *q)                           /* a corridor between store rooms, a second one runs round them */
{
    const int z = q->z, n = b_by(2, 2, 3, want.size), y0 = 11 - 2 * n, y1 = y0 + 4 * n, w = 3 + want.size, x = 10 - w; int role[6] = { T_STORE, T_NEST, T_STORE, T_NEST, T_STORE, T_NEST };
    if (!want.safe) b_mix(role, 2 * n);
    b_sym(SYM_X);
    b_way(11, y0, 11, y1, z, 0); b_way(x - 2, y0, 10, y0, z, 0); b_way(x - 2, y1, 10, y1, z, 0); b_way(x - 2, y0 + 1, x - 2, y1 - 1, z, 0);
    for (int k = 0; k < n; k++) {
        const int y = y0 + 1 + 4 * k + (k > 0), h = k == 0 || k == n - 1 ? 3 : 2, r = b_room(x, y + 1 - (k > 0), 9, y + h - 1, z, 1, 0), row = y + 1;
        ranger_arch(10, row, z, 3); if ((k + n) & 1) ranger_arch(x - 1, row, z, 3);
        if (h == 3 && w > 3) for (int c = x + 1; c < 9; c += 2) b_put(c, y + 1 + (k == 0), z, 1, c & 2 ? P_STONE : P_PIPE);       /* shelves and props, so that no room is only a floor */
        b_use(r, role[2 * k]); b_use(r + 1, role[2 * k + 1]);
        if (!(k & 1)) b_beside(10, row, z, 3, SG_NO1 + (k > 1));
    }
    b_sym(SYM_NONE);
}
static void ranger_ring(ranger_Floor *q)                            /* a vault with rows of barrels, a passage round it */
{
    const int z = q->z, a = 4 + want.size, b = 3 + want.size, gates = b_rn(2);
    const int r = b_room(11 - a + 1, 11 - b + 1, 11 + a - 1, 11 + b - 1, z, q->high, 0);
    b_sym(SYM_XY);
    b_way(11 - a - 1, 11 - b - 1, 11, 11 - b - 1, z, 0); b_way(11 - a - 1, 11 - b, 11 - a - 1, 11, z, 0);
    if (gates) ranger_arch(11, 11 - b, z, 0); else ranger_arch(11 - a, 11, z, 1);
    b_pillars(11 - a + 2, 11 - b + 2, 11 + a - 2, 11 + b - 2, z, q->high, 2, P_PIPE);
    b_sym(SYM_NONE);
    b_use(r, T_HALL);
}
static void ranger_road(ranger_Floor *q)                            /* the main gallery on props, winding drifts to both sides of it */
{
    const int z = q->z, l = b_by(5, 6, 8, want.size) - ranger_less(q), y0 = 11 - l, y1 = 11 + l, roll = b_rn(30), bend = want.safe ? 0 : 30 + roll;
    const int r = b_room(10, y0, 12, y1, z, q->high, 0);
    b_sym(SYM_X);
    for (int y = y0 + 1; y < y1; y += 3) b_put(10, y, z, q->high, P_PIPE);
    b_tunnel(9, y0 + 2, 4, 11 - l / 2, z, bend); b_tunnel(4, 11 - l / 2, 4, 11 + l / 2, z, bend); b_tunnel(4, 11 + l / 2, 9, y1 - 2, z, bend);
    if (want.size) b_tunnel(5, 11, 9, 11, z, bend);
    b_sym(SYM_NONE);
    b_use(r, T_HALL);
}
static void ranger_hoist(ranger_Floor *q)                           /* the hoisting hall: a pit with an island where the light falls in, a causeway leads there */
{
    const int z = q->z, b = 3 + want.size; const bool pit = ranger_.sunk && z == ranger_.floor[1].z, wet = want.water && pit, round = b_pct(50); const int a = 4 + want.size + (pit && want.size < 2) - ranger_less(q);
    const int r = b_room(11 - a, 11 - b, 11 + a, 11 + b, z, q->high, round ? R_ROUND : 0);
    b_sym(SYM_X);
    if (pit) {
        const int x0 = 11 - a + 2, y0 = 11 - b + 2, y1 = 11 + b - 2, i = want.size ? 1 : 0;
        if (wet) {
            const int p = b_pool(x0, y0, 9, y1, z, 2 * want.water); b_pool(10, y0, 11, 10 - i, z, 2 * want.water); b_pool(10, 12 + i, 10, y1, z, 2 * want.water);
            b_use(p, T_POOL); b_poolsteps(x0, y1 + 1, z, 2);
        } else {
            const int p = b_room(x0, y0, 9, y1, z - 1, 1, 0); b_room(10, y0, 11, 10 - i, z - 1, 1, R_ADD); b_room(10, 12 + i, 10, y1, z - 1, 1, R_ADD);
            b_clear(x0, y0, 9, y1, z, z); b_clear(10, y0, 11, 10 - i, z, z); b_clear(10, 12 + i, 10, y1, z, z);
            b_stairs(x0, y1 - 1, z - 1, 2, 1); b_use(p, T_NEST);
        }
    } else b_pillars(11 - a + 2, 11 - b + 2, 11 + a - 2, 11 + b - 2, z, q->high, 3, P_PIPE);
    b_tunnel(11 - a - 2, 11 - b + 1, 11 - a - 2, 11 + b - 1, z, 0);
    b_way(9 - a, 11, 10 - a, 11, z, 0); b_way(9 - a, 11 - b, 13 - a, 11 - b, z, 0); b_way(9 - a, 11 + b, 13 - a, 11 + b, z, 0);
    b_sym(SYM_NONE);
    b_use(r, T_HALL);
    q->isle = pit;
    const ranger_Place p = ranger_place(11, 11, z, 0); q->ix = p.x; q->iy = p.y;
}
static void ranger_drifts(ranger_Floor *q)                          /* a loading place in the middle, winding drifts from there to four working places and round them */
{
    const int z = q->z, e = b_by(6, 7, 8, want.size) - ranger_less(q), roll = b_rn(35), bend = want.safe ? 0 : 25 + roll;
    const int c = want.size ? 2 : 1, r = b_room(11 - c, 11 - c, 11 + c, 11 + c, z, q->high, c > 1 ? R_ROUND : 0);
    b_sym(SYM_XY);
    if (c > 1) b_put(10, 10, z, q->high, P_PIPE);
    const int w = b_room(11 - e - (want.size > 0), 11 - e, 11 - e + 1, 11 - e + 1 + (want.size > 0), z, 1, R_PLATE);
    b_tunnel(11 - e + 2, 11 - e + 1, 11, 11 - e + 1, z, bend); b_tunnel(11 - e, 11 - e + 3, 11 - e, 11, z, bend);
    b_tunnel(11, 11 - e + 1, 11, 10 - c, z, bend); b_tunnel(11 - e, 11, 10 - c, 11, z, bend);
    b_sym(SYM_NONE);
    b_use(r, T_HALL); b_use(w, T_NEST);
}
static void ranger_cave(ranger_Floor *q)                            /* the miners broke into a cave: bare earth, blocks of rock left standing */
{
    const int z = q->z, a = b_by(5, 6, 7, want.size) - ranger_less(q), b = b_by(3, 4, 6, want.size), x = 10 - a > 1 ? 10 - a : 2;
    b_sym(SYM_180);
    const int r = b_cave(11 - a, 11 - b, 11 + a, 11 + b, z, q->high, 44); b_use(r, T_NEST);
    for (int t = 0; t < 1 + 2 * want.size; t++) {
        int n = 0, bx = 0, by = 0;
        for (int y = 12 - b; y < 11 + b; y++) for (int x = 12 - a; x < 11 + a; x++) {
            bool ok = x != 11 || y != 11; for (int v = -1; v < 2 && ok; v++) for (int u = -1; u < 2 && ok; u++) ok = b_stand(x + u, y + v, z) && b_stand(22 - x - u, 22 - y - v, z);
            if (ok && lot(&n)) { bx = x; by = y; }
        }
        if (n) b_put(bx, by, z, q->high, P_STONE);
    }
    for (int i = z * AREA; i < (z + 1) * AREA; i++) if (s_rm[i] == r && airy(i) && stands(i)) C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR;
    b_tunnel(x, 11, 11, 9 - b, z, 40); b_tunnel(11, 9 - b, 11, 13 - b, z, 0); b_tunnel(x, 11, 14 - a, 11, z, 0);
    b_sym(SYM_NONE);
}
static bool ranger_unite(int z)                                     /* what the shafts have cut apart, and their feet, come together again: always the smallest part with the next one */
{
    static uint8_t seen[AREA], was[AREA]; static int q[AREA], part[AREA];
    for (int t = 0; t < 14; t++) {
        int parts = 0, least = AREA, lost = 0; memset(seen, 0, sizeof seen);
        for (int a = 0; a < AREA; a++) {
            const int s = z * AREA + a; int h = 0, n = 0, rep = s;
            if (seen[a] || !s_rm[s] || !airy(s) || !stands(s)) continue;
            seen[a] = 1; q[n++] = s;
            while (h < n) { const int i = q[h++]; if (stands(i) && !(s_fl[i] & F_FIX)) rep = i; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !hard(j) && !seen[j % AREA]) { seen[j % AREA] = 1; q[n++] = j; } } }
            parts++; if (n < least) { least = n; lost = rep; memcpy(part, q, (size_t)n * sizeof *q); }
        }
        if (parts < 2) return true;
        for (int k = 0; k < least; k++) { was[k] = s_rm[part[k]]; if (was[k]) s_rm[part[k]] = s_rm[lost]; }          /* b_join() takes a part of two rooms for connected */
        const bool ok = b_join(cx(lost), cy(lost), z);
        for (int k = 0; k < least; k++) s_rm[part[k]] = was[k];
        if (!ok) FAIL("Teile einer Ebene kommen nicht zusammen");
    }
    FAIL("eine Ebene zerfaellt");
}
static bool ranger_below(int k)
{
    ranger_Floor *q = &ranger_.floor[k];
    b_beat(k ? "Grube" : "Keller", k ? 3 : 2, k ? 1 : 2);
    b_site(0, 0, MW, MW, q->turn, q->mirror);
    switch (q->kind) {
    case ranger_AISLE: ranger_aisle(q); break;
    case ranger_RING: ranger_ring(q); break;
    case ranger_ROAD: ranger_road(q); break;
    case ranger_HOIST: ranger_hoist(q); break;
    case ranger_DRIFTS: ranger_drifts(q); break;
    default: ranger_cave(q);
    }
    b_end();
    return ranger_unite(q->z);
}

/* ---------------------------------------------------------------- the ways between the levels */
typedef struct { int x, y, d, d1; bool lift; } ranger_Well;         /* stairs: the cell where one arrives above and the way down; lift: its shaft, the sides where one steps out below and above */
static bool ranger_rock(int x, int y, int z) { return rock(0, x, y, z); }
static bool ranger_in(int x, int y, const int *b) { return x >= b[0] && y >= b[1] && x <= b[2] && y <= b[3]; }
static bool ranger_bare(int x, int y, int z) { const int i = b_abs(x, y, z); return i >= 0 && !(s_fl[i] & (F_FIX | F_KEEP)) && !(C1[i] & (C_BLOCK | C_AUX | C_WATER)); }
/* a place for stairs or a lift from somewhere in the rectangle b on level zh down to zl, through solid rock. dug: the room is there already; if not, its rectangle is taken for free. how: 1 stairs, 2 lift, 3 either */
static bool ranger_findwell(const int *b, int zh, int zl, bool dug, int how, ranger_Well *w)
{
    const int fl = zh - zl; int n = 0;
    for (int y = b[1]; y <= b[3]; y++) for (int x = b[0]; x <= b[2]; x++) for (int d = 0; d < 4; d++) {
        const int e = (d + 1) & 3;
        if (dug && !ranger_bare(x, y, zh)) continue;
        bool ok = (how & 1) != 0;
        for (int q = 1; q <= 2 * fl + 1 && ok; q++) {
            const int X = x + q * DX[d], Y = y + q * DY[d], f = (q - 1) / 2, z = zh - 1 - f; const bool in = ranger_in(X, Y, b);
            if (q == 2 * fl + 1) { ok = (ranger_rock(X, Y, zl) || b_stand(X, Y, zl)) && ranger_rock(X, Y, zl + 1) && X > 0 && Y > 0 && X < 22 && Y < 22; continue; }
            ok = X > 0 && Y > 0 && X < 22 && Y < 22 && ranger_rock(X, Y, z) && ranger_rock(X + DX[e], Y + DY[e], z) && ranger_rock(X - DX[e], Y - DY[e], z) && (z == 0 || ranger_rock(X, Y, z - 1));
            if (!ok) break;
            if (f == 0) ok = in ? !dug || ranger_bare(X, Y, zh) : ranger_rock(X, Y, zh) && ranger_rock(X + DX[e], Y + DY[e], zh) && ranger_rock(X - DX[e], Y - DY[e], zh) && (ranger_in(X + DX[d], Y + DY[d], b) || ranger_rock(X + DX[d], Y + DY[d], zh)) && hard(b_abs(X, Y, zh + 1));
            else ok = ranger_rock(X, Y, z + 1) && ranger_rock(X + DX[e], Y + DY[e], z + 1) && ranger_rock(X - DX[e], Y - DY[e], z + 1);
        }
        if (ok && lot(&n)) *w = (ranger_Well){ x, y, d, 0, false };
        /* the shaft of a lift at x, y or, if the rectangle is nothing but room, beside it */
        for (int d0 = 0; d0 < 4 && (how & 2); d0++) {
            const int X = x + DX[d], Y = y + DY[d], back = (d + 2) & 3; bool fit = !ranger_in(X, Y, b) && X > 0 && Y > 0 && X < 22 && Y < 22;
            for (int z = zl - 1; z <= zh && fit; z++) {
                fit = ranger_rock(X, Y, z);
                for (int s = 0; s < 4 && fit && z >= zl; s++) if (!(z == zh && s == back) && !(z == zl && s == d0)) fit = ranger_rock(X + DX[s], Y + DY[s], z);
            }
            fit = fit && hard(b_abs(X, Y, zh + 1)) && (ranger_rock(X + DX[d0], Y + DY[d0], zl) || b_stand(X + DX[d0], Y + DY[d0], zl)) && cx(b_abs(X + DX[d0], Y + DY[d0], zl)) % 22 > 0 && cy(b_abs(X + DX[d0], Y + DY[d0], zl)) % 22 > 0;
            if (fit && dug) fit = panels(b_abs(X, Y, zh), dirof(0, back), -1);
            if (fit && lot(&n)) *w = (ranger_Well){ X, Y, d0, back, true };
        }
        if ((how & 2) && dug) {                                     /* the end of a passage becomes the shaft */
            int open = 0, side = 0; for (int s = 0; s < 4; s++) if (!ranger_rock(x + DX[s], y + DY[s], zh)) { open++; side = s; }
            for (int d0 = d; d0 == d && open == 1 && ranger_in(x + DX[side], y + DY[side], b) && ranger_bare(x + DX[side], y + DY[side], zh); d0 = 9) {
                bool fit = ranger_rock(x, y, zl - 1);
                for (int z = zl; z < zh && fit; z++) { fit = ranger_rock(x, y, z); for (int s = 0; s < 4 && fit; s++) if (!(z == zl && s == d0)) fit = ranger_rock(x + DX[s], y + DY[s], z); }
                const int j = b_abs(x + DX[d0], y + DY[d0], zl);
                fit = fit && j >= 0 && cx(j) > 0 && cy(j) > 0 && cx(j) < 22 && cy(j) < 22 && (ranger_rock(x + DX[d0], y + DY[d0], zl) || b_stand(x + DX[d0], y + DY[d0], zl)) && panels(b_abs(x, y, zh), dirof(0, side), -1);
                if (fit && lot(&n)) *w = (ranger_Well){ x, y, d0, side, true };
            }
        }
    }
    return n > 0;
}
static bool ranger_digwell(const ranger_Well *w, int zh, int zl, bool join)
{
    const int n = zh - zl; int fx, fy;
    if (w->lift) { fx = w->x + DX[w->d]; fy = w->y + DY[w->d]; b_way(fx, fy, fx, fy, zl, 0); b_lift(w->x, w->y, zl, zh, w->d, w->d1); ranger_shafts(); }
    else { fx = w->x + (2 * n + 1) * DX[w->d]; fy = w->y + (2 * n + 1) * DY[w->d]; b_way(fx, fy, fx, fy, zl, 0); b_stairs(w->x + 2 * n * DX[w->d], w->y + 2 * n * DY[w->d], zl, (w->d + 2) & 3, n); }
    if (join && !b_join(fx, fy, zl)) FAIL("kein Weg zur Treppe");
    return true;
}

static bool ranger_vein(int i, bool *alone, int *open)              /* rock a drift may be driven through; alone: nothing open beside it; open: the only open cell beside it */
{
    int n = 0; *open = -1; *alone = false;
    if (cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21 || !hard(i) || (s_fl[i] & F_FIX) || s_sg[i] || backof(i) || !hard(i - AREA) || (!hard(i + AREA) && !(C1[i + AREA] & C_FLOOR))) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !hard(j)) { n++; *open = j; } }
    *alone = !n;
    return !n || (n == 1 && airy(*open) && stands(*open) && s_rm[*open] && !(s_fl[*open] & (F_FIX | F_SHUT)) && !wetc(*open) && !(C1[*open] & C_AUX));
}
static bool ranger_passes(int i) { return i >= 0 && s_rm[i] && ((airy(i) && stands(i)) || kind(i) >= B_DOOR); }
static bool ranger_even(int z, int most, bool ring)                 /* what lies on one side of the axis only gets its counterpart on the other side, if there is rock; ring: only a narrow way round */
{
    static uint8_t want_[AREA], seen[AREA]; static int q[AREA], best[AREA]; int nb = 0; int o = 0; bool alone = false;
    memset(seen, 0, sizeof seen);
    for (int a = 0; a < AREA; a++) { const int i = z * AREA + a, j = at(1, a % MW, a / MW, z); ranger_vein(i, &alone, &o); want_[a] = j >= 0 && hard(i) && ranger_passes(j) && cx(i) > 0 && cy(i) > 0 && cx(i) < 22 && cy(i) < 22 && !(s_fl[i] & F_FIX) && !s_sg[i] && !backof(i) && hard(i - AREA) && (hard(i + AREA) || (C1[i + AREA] & C_FLOOR)); }
    for (int a = 0; a < AREA; a++) if (want_[a] && !seen[a]) {
        int h = 0, t = 0, doors = 0; bool ok = true; seen[a] = 1; q[t++] = z * AREA + a;
        while (h < t) {
            const int i = q[h++];
            for (int d = 0; d < 4; d++) {
                const int j = stepc(i, d), b = j < 0 ? 0 : j % AREA; if (want_[b]) { if (!seen[b]) { seen[b] = 1; q[t++] = j; } continue; }
                if (hard(j)) continue;
                doors++; ok = ok && airy(j) && stands(j) && s_rm[j] && !wetc(j) && !(s_fl[j] & (F_FIX | F_SHUT)) && !(C1[j] & C_AUX) && ranger_passes(at(1, cx(j), cy(j), z));
            }
        }
        if (ok && doors && t > 2 && t <= most && t > nb) { nb = t; memcpy(best, q, (size_t)t * sizeof *q); }
    }
    if (!nb) return false;
    bool wide = false; for (int k = 0; k < nb; k++) { const int a = best[k] % AREA; wide |= want_[a + 1] && want_[a + MW] && want_[a + MW + 1]; }
    const int r = newroom(z, 1, false, !wide || ring); const bool nest = b_pct(50);
    for (int k = 0; k < nb; k++) {
        const int a = best[k] % AREA; bool inside = ring; for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { const int c = a + y * MW + x; inside = inside && c >= 0 && c < AREA && want_[c]; }
        if (!inside) roomcell(r, best[k], wide && nest && !ring ? R_PLATE : 0);
    }
    if (ring) b_use(r, T_CELLS); else if (wide) b_use(r, nest ? T_NEST : T_STORE);
    return true;
}

/* ---------------------------------------------------------------- chambers: the free rectangle is 0..w-1, 0..h-1, the opening lies at o, h */
static void ranger_solve(int k, int x, int y, int z, int d)         /* the key on the ground or a button before one's nose */
{
    if (ranger_.what[k] == LK_KEY) b_key(ranger_.lock[k], x, y, z); else b_press(ranger_.lock[k], x, y, z, d);
}
static void ranger_chamber(int w, int h, int z, int role)
{
    const int m = w / 2, r = b_room(0, 0, w - 1, h - 1, z, b_high(0, 0, w - 1, h - 1, z, 2), (role == ranger_NEST ? R_PLATE : 0) | (role != ranger_STORE && w > 4 && h > 3 ? R_ROUND : 0));
    b_use(r, role == ranger_STORE ? T_STORE : role == ranger_REST ? T_REST : role == ranger_PUMPS ? T_GEAR : T_NEST);
    if (role == ranger_STORE && want.puzzles && w > 3 && h > 2 && b_pct(50) && s_ncrate < 8) b_crate(0, 0, z);
    if (role == ranger_PUMPS) b_sign(m, -1, z, SG_RAYS);
    if (role == ranger_REST) ranger_.rest = true;
}
static void ranger_niche(int x, int y, int z, int d, int sign)      /* b_niche() looks at the first image only: here it may not break through anywhere */
{
    const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
    for (int k = 0; k < s_nim; k++) if (!rock(k, X, Y, z) || !rock(k, X + DX[d], Y + DY[d], z) || !rock(k, X + DX[e], Y + DY[e], z) || !rock(k, X - DX[e], Y - DY[e], z)) return;
    b_niche(x, y, z, d, sign);
}
static void ranger_loop(int w, int h, int z)                        /* a narrow way round a block of rock */
{
    const int r = b_way(0, h - 1, w - 1, h - 1, z, 0); b_way(0, h - 2, 0, 0, z, R_ADD); b_way(w - 1, h - 2, w - 1, 0, z, R_ADD); b_way(1, 0, w - 2, 0, z, R_ADD);
    ranger_niche(0, h / 2 - (h > 4), z, 3, SG_NONE); ranger_niche(w - 1, h / 2, z, 1, SG_NONE); ranger_niche(w / 2, 0, z, 0, SG_WHIRL);
    b_use(r, T_CELLS);
}
static void ranger_lane(int k, int w, int h, int z)                 /* a crate has to be pushed to the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, 0);
    b_way(0, 1, 0, 0, z, 0);
    b_crates(ranger_.lock[k], 0, 0, z, 1, w - 2);
    b_sign(0, -1, z, SG_PUSH); b_sign(1, 1, z, SG_PUSH);
    b_use(r, T_NEST);
    ranger_.lane = true;
}
static int ranger_axisat(int z) { for (int k = 0; k < ranger_.nfloor; k++) if (ranger_.floor[k].z == z) return ranger_axis(&ranger_.floor[k]); return SYM_NONE; }
static bool ranger_spot(int z, int w, int h, Spot *s)               /* room for it, if possible with the same room free on the other side */
{
    b_sym(ranger_axisat(z)); bool ok = b_spot(1, 1, 21, 21, z, w, h, s); b_sym(SYM_NONE);
    return ok || b_spot(1, 1, 21, 21, z, w, h, s);
}
static void ranger_twinof(int z)                                    /* the counterpart of what has just been dug */
{
    int lo, hi; b_range(&lo, &hi); const int room = hi - 70 - b_cells();
    b_sym(ranger_axisat(z)); if (room > 8) ranger_even(z, room, b_narrow() < 40); b_sym(SYM_NONE);
}
/* a chamber on level z that holds the solution of lock k; gate >= 0: it is closed by that lock itself */
static bool ranger_wing(int k, int gate, int z, const char *name, int fight)
{
    static const int W[7] = { 7, 5, 5, 4, 3, 3, 2 }, H[7] = { 4, 4, 3, 3, 3, 2, 2 }; Spot s; bool ok = false; int w = 0, h = 0;
    for (int f = want.size ? 0 : 1; f < 7 && !ok; f++) { ok = ranger_spot(z, W[f], H[f], &s); w = W[f]; h = H[f]; }
    if (!ok) FAIL("kein Platz fuer einen Fluegel");
    b_beat(name, fight, 1);
    const int o = b_spotsite(&s);
    if (gate >= 0) { ranger_.lock[gate] = b_lock(ranger_.what[gate], o, h, z, 0); b_beside(o, h, z, 0, SG_LOCK); } else { b_arch(o, h, z, 0); b_beside(o, h, z, 0, SG_WHIRL); }
    if (want.puzzles && !ranger_.lane && ranger_.what[k] != LK_KEY && w > 3 && h > 2 && b_pct(70)) ranger_lane(k, w, h, z);
    else {
        const int r = b_room(0, 0, w - 1, h - 1, z, b_high(0, 0, w - 1, h - 1, z, 2), 0);
        if (w > 4 && h > 2) { b_put(1, 1, z, 1, P_PIPE); b_put(w - 2, 1, z, 1, P_PIPE); }
        b_use(r, T_GUARD); ranger_solve(k, w / 2, 0, z, 0);
        b_sign(w / 2 - 1, -1, z, SG_HOLD); b_sign(w / 2 + 1, -1, z, SG_HOLD);
    }
    if (gate >= 0) b_shut(0, 0, w - 1, h, z);
    b_end();
    ranger_twinof(z);
    return true;
}
/* the shaft chamber on level k, with the way down to level k + 1; gate: its opening is closed by lock 1 */
static bool ranger_vestibule(int k, int gate)
{
    const int zh = ranger_.floor[k].z, zl = ranger_.floor[k + 1].z; static const int W[4] = { 4, 3, 3, 2 }, H[4] = { 3, 3, 2, 2 }; Spot s; ranger_Well w;
    b_beat("Schachthaus", 0, 1);
    for (int t = 0; t < 40; t++) {
        const int how = s_nlift > 3 ? 1 : !s_nlift && k == ranger_.nfloor - 2 && t < 20 ? 2 : 3;       /* every map has a lift */
        if (!ranger_spot(zh, W[t / 5 % 4], H[t / 5 % 4], &s)) continue;
        const int b[4] = { s.x0, s.y0, s.x1, s.y1 };
        if (!ranger_findwell(b, zh, zl, false, how, &w)) continue;
        const int r = b_room(s.x0, s.y0, s.x1, s.y1, zh, 1, 0);
        if (gate) { ranger_.lock[1] = b_lock(ranger_.what[1], s.x, s.y, zh, s.d); b_beside(s.x, s.y, zh, s.d, SG_LOCK); } else { b_arch(s.x, s.y, zh, s.d); b_beside(s.x, s.y, zh, s.d, SG_NO1 + k); }
        b_use(r, T_NONE);
        if (!ranger_findwell(b, zh, zl, true, how, &w)) FAIL("Schachtkammer ohne Schacht");
        if (!ranger_digwell(&w, zh, zl, true)) return false;
        b_shut(s.x0, s.y0, s.x1, s.y1, zh);
        ranger_twinof(zh);
        return true;
    }
    FAIL("kein Platz fuer die Schachtkammer");
}

static bool ranger_guards(void)                                     /* what sleeps before the gate till somebody comes back */
{
    const int g = ranger_.lock[0], i = s_lock[g].cell[0], out = stepc(i, (s_lock[g].d + 2) & 3), gx = cx(out), gy = cy(out); int best = -1, bx = 0, by = 0;
    for (int y = ranger_.hy + ranger_.hd; y <= ranger_.r1; y++) for (int x = 2; x < 11; x++) {
        int far = 99; for (int a = 10; a <= 12; a += 2) for (int b = 0; b < 3; b += 2) for (int m = 0; m < 2; m++) { const int q = abs((m ? 22 - x : x) - a) + abs(y - ranger_.s0 - b); if (q < far) far = q; }
        if (far < 6 || !ranger_bare(x, y, GROUND) || !ranger_bare(22 - x, y, GROUND) || !b_stand(x, y, GROUND)) continue;
        const int q = abs(gx - x) + abs(gy - y), p = abs(gx - 22 + x) + abs(gy - y), score = 60 - (q < p ? q : p) - (q < p ? p : q) / 3 + b_rn(3);
        if (score > best) { best = score; bx = x; by = y; }
    }
    if (best < 0) return true;
    b_sym(SYM_X); const int e = b_lock(LK_EGG, bx, by, GROUND, 0); b_sym(SYM_NONE);
    b_plate(e, ranger_.wake.x, ranger_.wake.y, GROUND);             /* the lobby of the shed or of the front door: nobody gets past it */
    return true;
}

/* ---------------------------------------------------------------- who holds which solution */
static bool ranger_surface(int k)                                   /* the solution of lock k above the ground: on top of the house, at the end of the jetty, in the barn, behind the palisade */
{
    const ranger_Place *p[4] = { &ranger_.top, &ranger_.jetty, &ranger_.barn, &ranger_.yard }; int o[4] = { 0, 1, 2, 3 };
    if (!want.safe) b_mix(o, 4);
    if (ranger_.up || (ranger_.top.z > GROUND && b_pct(40))) { for (int i = 0; i < 4; i++) if (!o[i]) { o[i] = o[0]; o[0] = 0; } }
    for (int i = 0; i < 4; i++) if (p[o[i]]->ok) {
        const ranger_Place *q = p[o[i]];
        ranger_solve(k, q->x, q->y, q->z, q->d);
        return true;
    }
    FAIL("kein Platz fuer eine Loesung oben");
}
static bool ranger_deep(int k, int f, const char *name)             /* the solution of lock k on level f: on the island in the pit or in a wing */
{
    ranger_Floor *q = &ranger_.floor[f];
    if (q->isle && (want.safe || b_pct(70))) { q->isle = false; if (ranger_.what[k] == LK_KEY) b_key(ranger_.lock[k], q->ix, q->iy, q->z); else { b_fill(q->ix, q->iy, q->ix, q->iy, q->z, q->z); b_button(ranger_.lock[k], q->ix, q->iy, q->z); } return true; }
    return ranger_wing(k, -1, q->z, name, 3);
}
static bool ranger_wings(void)
{
    const int n = ranger_.nfloor, nl = ranger_.nlock, last = n - 1; const bool shaft = n > 1 && nl > 1 && (nl > 2 || ranger_.up || b_pct(65)), heart = nl > 1 && (nl > 2 || !shaft);
    const int hl = shaft ? 2 : 1; const bool other = b_pct(50);     /* the lock of the innermost chamber; its solution lies on another level than usual */
    for (int k = 0; k < last; k++) if (!ranger_vestibule(k, k == 0 && shaft)) return false;
    /* from the last lock to the first one */
    if (heart) {
        const int f = ranger_.up ? 0 : last;
        if (!ranger_wing(0, hl, ranger_.floor[f].z, "Innerste Kammer", 4)) return false;
        if (shaft ? (ranger_.up ? !ranger_surface(hl) : !ranger_deep(hl, last - (n > 2 && other), "Fluegel")) : (n > 1 && other ? !ranger_deep(hl, ranger_.up ? last : 0, "Fluegel") : !ranger_surface(hl))) return false;
    } else if (ranger_.up ? !ranger_surface(0) : !ranger_deep(0, last, "Innerste Kammer")) return false;
    if (shaft && !(ranger_.up ? ranger_deep(1, last, "Fluegel") : ranger_surface(1))) return false;
    return true;
}
static bool ranger_hidden(void)                                     /* treasure behind a wall that a crate opens */
{
    Spot s, c; const int f = b_rn(ranger_.nfloor), z = ranger_.floor[f].z; const bool lane = !ranger_.lane;
    if (!b_spot(1, 1, 21, 21, z, 1, lane ? 4 : 1, &s)) return true;
    const int dx = DX[s.d], dy = DY[s.d], n = lane ? 4 : 1;
    b_beat("Nebenkammern", 2, 2);
    b_way(s.x, s.y, s.x + n * dx, s.y + n * dy, z, 0);
    for (int k = 0; k <= n; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) return true;
    const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0);
    b_extra(l); b_use(b_room(0, 0, 2, 1, z, 1, 0), T_STORE); b_shut(0, 0, 2, 2, z);
    b_end();
    if (lane) { b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); ranger_.lane = true; } else b_button(l, s.x + 2 * dx, s.y + 2 * dy, z);
    return true;
}
static void ranger_light(void)                                      /* a hole in the ground above a hall, posts round it: daylight below, and from above one sees where one has to go */
{
    for (int k = 0; k < ranger_.nfloor; k++) {
        const ranger_Floor *q = &ranger_.floor[k]; int n = 0, bx = 0, by = 0;
        if (q->kind == ranger_AISLE || q->kind == ranger_DRIFTS) continue;
        for (int y = 4; y < 19; y++) for (int x = 4; x < 19; x++) {
            bool ok = b_abs(x, y, GROUND) >= 0 && b_abs(x, y, q->z) >= 0 && (s_fl[b_abs(x, y, GROUND)] & F_SKY) && b_stand(x, y, q->z) && b_open(x, y, q->z + q->high - 1) && !(s_fl[b_abs(x, y, q->z)] & F_FIX) && s_rm[b_abs(x, y, q->z)] && !s_room[s_rm[b_abs(x, y, q->z)]].way;
            for (int z = q->z + q->high; z < GROUND && ok; z++) for (int d = 0; d < 5 && ok; d++) ok = ranger_rock(x + (d < 4 ? DX[d & 3] : 0), y + (d < 4 ? DY[d & 3] : 0), z);
            for (int b = -1; b < 2 && ok; b++) for (int a = -1; a < 2 && ok; a++) ok = ranger_bare(x + a, y + b, GROUND) && b_stand(x + a, y + b, GROUND) && s_rm[b_abs(x + a, y + b, GROUND)];
            for (int b = -2; b < 3 && ok; b++) for (int a = -2; a < 3 && ok; a++) ok = (abs(a) < 2 && abs(b) < 2) || b_stand(x + a, y + b, GROUND);       /* it stands in nobody's way */
            if (ok && lot(&n)) { bx = x; by = y; }
        }
        if (!n) continue;
        b_clear(bx, by, bx, by, q->z + q->high, GROUND);
        b_fence(bx - 1, by - 1, bx + 1, by + 1, GROUND, 1, P_PIPE);
        return;
    }
}
static bool ranger_drift(int z, bool pair, int most)                /* a winding drift through untouched rock from one place of the level to another one: a second way, at most that long. pair: another one mirrored, along the axis of the site */
{
    static int q[AREA], from[AREA], len[AREA]; static uint8_t can[AREA]; int n = 0, first = -1, start = -1, open = 0; bool alone = false;       /* can: 1 through rock, 2 beside something open */
    for (int a = 0; a < AREA; a++) {
        const int i = z * AREA + a, x = a % MW, y = a / MW, j = pair && s_nim > 1 ? at(1, x, y, z) : -1; const bool hardest = b_pct(28); bool ok = ranger_vein(i, &alone, &open); const bool end = !alone;
        if (ok && pair) { int o = 0; bool al = false; const int far = abs(cx(j) - x) + abs(cy(j) - y); ok = far > 2 && j > i && ranger_vein(j, &al, &o) && al == !end; }
        can[a] = !ok ? 0 : end ? 2 : hardest ? 0 : 1;
        if (can[a] == 2 && lot(&n)) { first = i; start = open; }
    }
    if (first < 0) return false;
    int h = 0, t = 0, goal = -1, m = 0; memset(from, -1, sizeof from);
    q[t++] = first; from[first % AREA] = first; len[first % AREA] = 1;
    while (h < t) {
        const int i = q[h++], l = len[i % AREA];
        if (i != first && can[i % AREA] == 2) { ranger_vein(i, &alone, &open); if (l > 6 && l < most && abs(cx(open) - cx(start)) + abs(cy(open) - cy(start)) > 4 && lot(&m)) goal = i; continue; }
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); if (j < 0 || from[j % AREA] >= 0 || !can[j % AREA]) continue;
            if (can[j % AREA] == 2) { ranger_vein(j, &alone, &open); if (open == start) continue; }
            from[j % AREA] = i; len[j % AREA] = l + 1; q[t++] = j;
        }
    }
    if (goal < 0) return false;
    for (int k = 0; k < (pair ? 2 : 1); k++) { const int r = newroom(z, 1, false, true); for (int i = goal;; i = from[i % AREA]) { roomcell(r, k ? at(1, cx(i), cy(i), z) : i, 0); if (i == first) break; } }
    return true;
}
static bool ranger_strip(int r, int d, int k)                       /* image k of the row of rock along side d of room r: can the room take it in? */
{
    const Room *q = &s_room[r]; const int x0 = d == 1 ? q->x1 + 1 : d == 3 ? q->x0 - 1 : q->x0, x1 = d == 1 || d == 3 ? x0 : q->x1, y0 = d == 2 ? q->y1 + 1 : d == 0 ? q->y0 - 1 : q->y0, y1 = d == 0 || d == 2 ? y0 : q->y1, e = dirof(k, d);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        const int i = at(k, x, y, q->z), in = i < 0 ? -1 : stepc(i, (e + 2) & 3), out = i < 0 ? -1 : stepc(i, e); int o = 0; bool alone = false;
        if (in < 0 || out < 0 || !ranger_vein(i, &alone, &o) || alone || o != in || !hard(out) || !hard(i + AREA) || (C1[i] & C_PANEL)) return false;
    }
    return true;
}
static bool ranger_annex(int z, bool pair)                          /* a chamber becomes one row larger where nothing but rock lies behind its wall */
{
    int n = 0, br = 0, bd = 0; const int k1 = pair && s_nim > 1 ? 2 : 1;
    for (int r = 1; r <= s_nroom; r++) if (s_room[r].z == z && !s_room[r].way && !s_room[r].wet && s_room[r].x1 - s_room[r].x0 < 12 && s_room[r].y1 - s_room[r].y0 < 12) for (int d = 0; d < 4; d++) {
        bool ok = true; for (int k = 0; k < k1 && ok; k++) ok = ranger_strip(r, d, k);
        if (ok && lot(&n)) { br = r; bd = d; }
    }
    if (!n) return false;
    const Room q = s_room[br]; const int d = bd, x0 = d == 1 ? q.x1 + 1 : d == 3 ? q.x0 - 1 : q.x0, x1 = d == 1 || d == 3 ? x0 : q.x1, y0 = d == 2 ? q.y1 + 1 : d == 0 ? q.y0 - 1 : q.y0, y1 = d == 0 || d == 2 ? y0 : q.y1;
    for (int k = 0; k < k1; k++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { const int i = at(k, x, y, z), in = stepc(i, (dirof(k, d) + 2) & 3); roomcell(s_rm[in], i, C1[in] & C_FLOOR ? R_PLATE : 0); }
    return true;
}
static int ranger_wall(int i, int d)                                /* rock along the wall of a chamber that lies behind it in direction d; the cell of the chamber, or -1 */
{
    int o = 0; bool alone = false; if (i < 0 || !ranger_vein(i, &alone, &o) || alone || !hard(i + AREA) || o != stepc(i, (d + 2) & 3) || (C1[i] & C_PANEL)) return -1;
    return s_room[s_rm[o]].way || s_room[s_rm[o]].wet || !hard(stepc(i, d)) ? -1 : o;
}
static bool ranger_bay(int z, bool pair)                            /* a chamber gets an alcove, two to five wide */
{
    int n = 0, bi = 0, bd = 0, bl = 0; const bool two = pair && s_nim > 1;
    for (int a = 0; a < AREA; a++) for (int d = 0; d < 4; d++) {
        const int e = (d + 1) & 3; int l = 0;
        for (int i = z * AREA + a; l < 5; l++) { const int j = i < 0 ? -1 : two ? at(1, cx(i), cy(i), z) : i; if (ranger_wall(i, d) < 0 || (two && ranger_wall(j, dirof(1, d)) < 0)) break; i = stepc(i, e); }
        if (l > 1 && lot(&n)) { bi = z * AREA + a; bd = d; bl = l; }
    }
    if (!n) return false;
    for (int l = 0, i = bi; l < bl; l++, i = stepc(i, (bd + 1) & 3)) for (int k = 0; k < (two ? 2 : 1); k++) { const int j = k ? at(1, cx(i), cy(i), z) : i, o = stepc(j, (dirof(k, bd) + 2) & 3); if (hard(j)) roomcell(s_rm[o], j, C1[o] & C_FLOOR ? R_PLATE : 0); }
    return true;
}
static int ranger_count(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i) && stands(i) && !wetc(i); return n; }
static bool ranger_largest(int z)                                   /* the level with the most cells has to stay even */
{
    int most = 0; for (int k = 1; k < MH; k++) if (k != z) { const int n = ranger_count(k); if (n > most) most = n; }
    return ranger_count(z) + 15 > most;
}
static bool ranger_odd(const ranger_Floor *q, int gap, int share)   /* a level that is not even has to stay smaller than the clearing */
{
    const int n = ranger_count(q->z); int even = 0; if (n + gap < ranger_count(GROUND)) return false;
    b_sym(ranger_axis(q));
    for (int i = q->z * AREA; i < (q->z + 1) * AREA; i++) if (s_rm[i] && airy(i) && stands(i) && !wetc(i)) { const int j = at(1, cx(i), cy(i), q->z); even += j >= 0 && s_rm[j] && airy(j) && stands(j) && !wetc(j); }
    b_sym(SYM_NONE);
    return even * 100 < share * n;
}
static void ranger_measure(int *cells, int *thin)                   /* walkable cells and the share of one-wide ways as the figures count them: only what one can get to */
{
    int n = 0, area = 0, wide = 0;
    kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, WADE); halls();
    for (int i = AREA; i < CELLS - AREA; i++) {
        bool on = s_vis[i] >= 0;
        if (cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21) continue;          /* the rim of the map becomes a fence */
        n += on;
        if (!on && (kind(i) == B_PIPE || kind(i) == B_SCENERY)) for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && s_vis[j] >= 0) on = true; }
        if (on) { area++; wide += s_hall[i] != 0; }
    }
    *cells = n; *thin = area ? (area - wide) * 100 / area : 0;
}
static void ranger_crate(void)                                      /* no map with puzzles without a crate one can push */
{
    int n = 0, at_ = -1;
    if (s_ncrate) return;
    for (int i = AREA; i < GROUND * AREA; i++) {
        int walls = 0; const int r = s_rm[i];
        if (!r || s_room[r].way || s_room[r].wet || s_room[r].task == T_HALL || !airy(i) || !stands(i) || (C1[i] & (C_FLOOR | C_AUX)) || (s_fl[i] & (F_FIX | F_KEEP | F_TAKEN)) || !hard(i + AREA)) continue;
        for (int d = 0; d < 4; d++) walls += hard(stepc(i, d)) && hard(stepc(i, (d + 1) & 3));
        if (walls == 1 && lot(&n)) at_ = i;                         /* the corner of a chamber */
    }
    if (n) { b_site(0, 0, MW, MW, 0, false); b_crate(cx(at_), cy(at_), cz(at_)); b_end(); }
}
static bool ranger_fill(void)                                       /* chambers, loops and drifts, first in pairs, until the map has its size */
{
    static const int W[8] = { 7, 6, 5, 5, 4, 4, 3, 3 }, H[8] = { 5, 4, 5, 3, 3, 4, 3, 2 }; const int nz = ranger_.nfloor;
    int lo, hi, no = 0; b_range(&lo, &hi); const int top = hi - (want.size ? 14 : 26);         /* the figures count a few cells more than the kit */
    const int goal = lo + (hi - lo) * (15 + b_rn(35)) / 100;
    b_beat("Nebenkammern", 2, 2);
    int more, slim, fresh = 0;                                      /* the kit counts roofs and tree tops as well: every few rooms the difference is taken again */
#define ranger_FRESH() do { ranger_measure(&more, &slim); more -= b_cells(); slim -= b_narrow(); } while (0)
    ranger_FRESH();
    for (int k = 0; k < 4 * nz; k++) {
        const int room = hi - 50 - b_cells() - more;
        b_sym(ranger_axis(&ranger_.floor[k % nz])); if (room > 2) ranger_even(ranger_.floor[k % nz].z, room, b_narrow() + slim < 36);
        b_sym(SYM_NONE);
    }
    int from[2][3] = { { 0 } };                                     /* sizes that did not fit are not tried again on that level */
    for (int k = 0; k < 120 && no < 3 * nz + 6 && (b_cells() + more < goal || (b_narrow() + slim < 34 && b_cells() + more < hi - 45)); k++) {
        const int z = ranger_.floor[k % nz].z, thin = b_narrow() + slim < (b_cells() + more < lo + 26 ? 34 : 37); const bool drift = thin && b_pct(40), pair = no < nz || ranger_largest(z); bool ok = false; Spot s;
        if ((nz > 1 || b_cells() + more >= lo + 26) && ranger_odd(&ranger_.floor[k % nz], 16, 84)) { no++; continue; }
        if (pair) b_sym(ranger_axis(&ranger_.floor[k % nz]));
        if (drift || no >= 2 * nz) ok = ranger_drift(z, pair, 25);
        int *f0 = &from[pair][k % nz]; const int first = thin ? 0 : b_rn(4);
        for (int f = first > *f0 ? first : *f0; f < 8 - thin && !ok; f++) {
            if (!b_spot(1, 1, 21, 21, z, W[f], H[f], &s)) { if (f == *f0) (*f0)++; continue; }
            const int role = !ranger_.rest ? ranger_REST : k % 3 == 0 ? ranger_STORE : k % 3 == 1 || b_pct(50) ? ranger_NEST : ranger_PUMPS, o = b_spotsite(&s);
            b_arch(o, H[f], z, 0);
            if (thin && W[f] > 2 && H[f] > 2) ranger_loop(W[f], H[f], z); else { ranger_chamber(W[f], H[f], z, role); if (role == ranger_NEST) b_beside(o, H[f], z, 0, SG_WHIRL); }
            b_end(); ok = true;
        }
        if (!ok && !thin && no >= nz && b_cells() + more < goal) ok = ranger_annex(z, pair);
        b_sym(SYM_NONE);
        no = ok ? 0 : no + 1;
        if (ok && ++fresh % 3 == 0) ranger_FRESH();
    }
    /* what is still missing: drifts where the ways are too wide, alcoves and larger chambers where cells are missing */
    ranger_FRESH();
    for (int k = 0, none = 0; k < 90 && none < 12; k++) {
        const int f = k % nz, z = ranger_.floor[f].z, n = b_cells() + more, t = b_narrow() + slim, room = top - n; bool ok;
        if ((n >= lo + 26 && t > 32) || room < 16) break;
        const bool odd = ranger_odd(&ranger_.floor[f], 16, 84);
        const int most = room < 50 ? room / 2 : 25;
        b_sym(ranger_axis(&ranger_.floor[f])); ok = t < 33 ? ranger_drift(z, true, most) : ranger_bay(z, true) || ranger_annex(z, true) || (t < 41 && ranger_drift(z, true, most)); b_sym(SYM_NONE);
        if (!ok && !odd && !ranger_largest(z)) ok = (t > 32 && ranger_bay(z, false)) || (t < 41 && ranger_drift(z, false, most));
        none = ok ? 0 : none + 1; if (ok) ranger_FRESH();
    }
    for (int k = 0; k < 5 * nz; k++) {                              /* what has been dug since then on one side only */
        const int f = k % nz, room = top - b_cells() - more; if (room < 3 || (!ranger_largest(ranger_.floor[f].z) && !ranger_odd(&ranger_.floor[f], 12, 80))) continue;
        b_sym(ranger_axis(&ranger_.floor[f])); ranger_even(ranger_.floor[f].z, room, b_narrow() + slim < 40); b_sym(SYM_NONE);
    }
    if (want.size == 2 && b_cells() + more < lo + 26) {              /* the palisade gets wider gaps where the map is short of cells */
        b_sym(SYM_X);
        for (int k = 0; k < 40 && b_cells() + more < lo + 26 && b_narrow() + slim > 32; k++) {
            int n = 0, bx = 0, by = 0;
            for (int y = 2; y <= 20; y++) for (int x = 2; x <= 11; x++) {
                const int i = b_abs(x, y, GROUND); int side = 0;
                if ((x != 2 && y != 2 && y != 20) || !hard(i) || kind(i + AREA) != B_SCENERY || (s_fl[i] & F_FIX)) continue;
                for (int d = 0; d < 4; d++) { const int j = stepc(i, d); side += hard(j) && kind(j + AREA) == B_SCENERY; }
                if (side < 2 && lot(&n)) { bx = x; by = y; }
            }
            if (!n) break;
            b_clear(bx, by, bx, by, GROUND, GROUND + 1); b_room(bx, by, bx, by, GROUND, 1, R_SKY | R_PLATE | R_ADD);
        }
        b_sym(SYM_NONE);
    }
    ranger_FRESH();
    if (!want.safe && b_cells() + more < lo + 10) FAIL("zu wenig Felder");       /* the furniture takes some */
    if (!want.safe) for (int k = 0; k < nz; k++) if (ranger_odd(&ranger_.floor[k], 12, 80)) FAIL("eine Ebene unten zu gross und schief");
    return true;
}
#undef ranger_FRESH
static void ranger_boards(void)                                     /* a plate on top of stone shows grass: nothing green grows below the ground or in the house */
{
    for (int i = AREA; i < CELLS; i++) if (((s_fl[i] & F_IN) || i >= (GROUND + 1) * AREA) && !(s_rm[i] && s_room[s_rm[i]].task == T_GARDEN) && !(s_fl[i] & F_FIX) && airy(i) && (C1[i] & C_FLOOR) && FLOORT(C1[i]) == 0 && hard(i - AREA)) C1[i] &= ~M_FLOOR;
}
/* no passage without a rhythm: wherever one would walk more than a few cells between bare walls, a prop stands in the wall, a seam glows, somebody has not got any further */
static bool ranger_told(int i)                                     /* is there something at this cell or beside it? */
{
    for (int dy = -1; dy < 2; dy++) for (int dx = -1; dx < 2; dx++) {
        const int j = ci(cx(i) + dx, cy(i) + dy, cz(i)); if (j < 0) continue;
        if (thing_(j) >= 0 || kind(j) > 0) return true;
        if (dx * dy == 0 && (hard(j) ? s_sg[j] || (C1[j] & C_PANEL) : wetc(j) || (j >= AREA && wetc(j - AREA)))) return true;
    }
    return false;
}
static void ranger_rhythm(void)
{
    static uint8_t F[AREA], T[AREA], D[AREA], no[AREA]; static int q[AREA];
    for (int z = 1; z < MH - 1; z++) {
        memset(no, 0, sizeof no);
        for (int turn = 0; turn < 150; turn++) {
            int h = 0, t = 0, best = -1; const int d0 = b_rn(4), look = b_rn(3); bool done = false;
            for (int a = 0; a < AREA; a++) { const int i = z * AREA + a; F[a] = airy(i) && stands(i) && (s_rm[i] || (s_fl[i] & F_FIX)); D[a] = 99; }
            for (int a = 0; a < AREA; a++) if (F[a]) {
                const int x = a % MW, y = a / MW; T[a] = 1;
                for (int c = 0; c < 4 && T[a]; c++) { const int X = x + (c & 1 ? 1 : -1), Y = y + (c & 2 ? 1 : -1); if (X >= 0 && Y >= 0 && X < MW && Y < MW && F[Y * MW + X] && F[y * MW + X] && F[Y * MW + x]) T[a] = 0; }
                if (!T[a] || ranger_told(z * AREA + a)) { D[a] = 0; q[t++] = a; }
            }
            while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + a, d) - z * AREA; if (j >= 0 && F[j] && D[j] == 99) { D[j] = (uint8_t)(D[a] + 1); q[t++] = j; } } }
            for (int a = 0; a < AREA; a++) if (F[a] && T[a] && !no[a] && D[a] > 2 && (best < 0 || abs(D[a] - 4) < abs(D[best] - 4))) best = a;
            if (best < 0) break;
            const int x = best % MW, y = best / MW, i = z * AREA + best; no[best] = 1;
            if (z >= GROUND) continue;                             /* the clearing and the house have enough */
            if ((s_fl[i] & F_SKY) && look == 2 && !(s_fl[i] & (F_KEEP | F_FIX | F_SHUT))) for (int d = 0; d < 2 && !done; d++) {
                const int e = d + 1, l = stepc(i, e), r = stepc(i, (e + 2) & 3), v = stepc(i, d), w = stepc(i, d + 2);
                if (l >= 0 && r >= 0 && v >= 0 && w >= 0 && hard(l) && hard(r) && airy(v) && airy(w) && !(C1[l] & C_PANEL) && !(C1[r] & C_PANEL)) { b_arch(x, y, z, d); done = true; }
            }
            for (int n = 0; n < 4 && !done; n++) {
                const int d = (d0 + n) & 3, X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
                if (X < 1 || Y < 1 || X > MW - 2 || Y > MW - 2 || !diggable(0, X, Y, z) || !hard(ci(X, Y, z - 1)) || !hard(ci(X, Y, z + 1)) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z)) continue;
                b_clear(X, Y, X, Y, z, z); b_put(X, Y, z, 1, look ? P_PIPE : P_FIELD); done = true;
            }
            if (!done && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN))) C1[i] |= C_AUX | (uint32_t)(look & 1 ? 14 : 15) << 28;         /* somebody has not got any further */
        }
    }
}
static bool ranger_build(void)
{
    static const int LAND[5][2] = { { 18, 3 }, { 10, 3 }, { 1, 3 }, { 18, 19 }, { 12, 19 } }, WET[3][2] = { { 18, 17 }, { 1, 17 }, { 10, 17 } };
    ranger_plan();
    { const int l = b_rn(5), w = b_rn(3); if (ranger_.lake && b_pct(want.water == 2 ? 60 : 30)) b_family(WET[w][0], WET[w][1]); else b_family(LAND[l][0], LAND[l][1]); }
    ranger_clearing();
    ranger_house();
    ranger_gate();
    ranger_sheds();
    if (!ranger_zones()) return false;
    ranger_copse();
    ranger_fence();
    ranger_edge();
    ranger_paths();
    ranger_mask();
    for (int k = 0; k < ranger_.nfloor; k++) if (!ranger_below(k)) return false;
    ranger_release();
    ranger_shafts();
    if (!ranger_wings()) return false;
    if (!ranger_guards()) return false;
    if (want.puzzles && !ranger_hidden()) return false;
    ranger_light();
    b_start(10, ranger_.s0, 12, ranger_.s0 + 2, GROUND, 0);
    if (!ranger_fill()) return false;
    if (want.puzzles) ranger_crate();
    b_niches(7, SG_NONE); ranger_rhythm();
    ranger_boards();
    if (ranger_.sump) { const int z = ranger_.floor[ranger_.nfloor - 1].z; for (int r = 1; r <= s_nroom; r++) if (s_room[r].z == z && s_room[r].area >= 0) { b_flood(r, 3); break; } }
    return b_ok();
}
