/* The crypt: a walled city of the dead and its mausoleum. The axis of the place is x = 11, one arrives in the south; the whole is laid out so that it looks the same turned by half.
 *
 * THE MISSION   one stands in the gate of the necropolis and looks along its axis: grave rows, the mausoleum, in its heart the exit behind gates that stand one behind the other. In each quarter a
 *               tomb of its own lies below the graves, its door in the wall of the necropolis: catacomb, hall of urns, flooded tomb, rolling stone, field of bones, round tomb, shaft, rows of
 *               coffins, the chambers of king and queen. No two on a map are alike. At the end of a tomb lies what opens one gate of the mausoleum, and there a stone gives way into the bone house
 *               below the middle: a pause with supplies, and from there straight up again beside the mausoleum, where one sees that it stands one gate further open. The guards wait between the gates.
 * WHAT CHANGES  the mausoleum (a cross; a round tomb with a lantern; a shrine on a rock in a sunken court with a broken bridge; a shrine between four houses that turn round it like a windmill; a block
 *               between two open halls of columns) and its crown; how long and how wide the necropolis is, what its rows are; the doors of the tombs in the long or the short walls; which tombs, in
 *               which quarter, how deep, which gate each of them opens, whether one of them is sealed until another one is solved; the bone houses, the oldest tomb at the very bottom, the roofs.
 * HOW           gruft_plan() rolls everything; court, mausoleum with its gates, graves; the four tombs from their plans; the bone houses and the ways up; then side chambers, coffin passages and
 *               links until size and narrow ways are right. */

enum { GRUFT_CROSS, GRUFT_ROUND, GRUFT_SUNK, GRUFT_MILL, GRUFT_STOA };                  /* the mausoleum */
enum { GRUFT_CATACOMB, GRUFT_URNS, GRUFT_POOL, GRUFT_STONE, GRUFT_BONES, GRUFT_RING, GRUFT_SHAFT, GRUFT_ROWS, GRUFT_ROYAL, GRUFT_KINDS };      /* the tombs */
enum { GRUFT_AVENUE, GRUFT_COFFINS, GRUFT_LINES, GRUFT_PLOTS, GRUFT_YARD, GRUFT_BASINS };                    /* what lies in the court */
enum { GRUFT_BLOCK, GRUFT_FLAT, GRUFT_CANOPY, GRUFT_FENCE };                            /* what stands before the gate */
enum { GRUFT_STORE, GRUFT_NEST, GRUFT_PEACE };                                          /* what a side chamber is for */
static struct {
    int form, hw, hh, wall, cut;            /* the mausoleum; the court: half its width and height, the top of its walls, how its corners look */
    int crown, dress, mark, tile, glow, porch;      /* the crown, the graves, what lines the axis; how it is paved; windows with light in them; what stands before the gate */
    int n, kg, first, chain;                /* locks on the way to the exit; how many of them stand in the mausoleum; 1 = the first is the broken bridge; the tomb that is sealed, -1 = none */
    int what[5], seal[5], at[5];            /* kind, lock, where it is opened: 0..3 a tomb, 4 the oldest tomb */
    int z[4], kind[4], var[4]; bool lift[4], alll, col[2]; /* the tombs: level, plan, which form of it; a lift goes down instead of stairs; the doors of those on 8 (0) and on 5 (1) in the west and east walls, not in the north and south */
    int hub[2]; bool wide, roof, old, deep; /* forms of the bone houses, the upper one reaches from wall to wall; one can walk on the roofs; there is a tomb at the very bottom; there is a floor on 5 */
    int pool, basin;                        /* quarters of water in the flooded tomb, in the court */
    int traps; bool heavy;                   /* sleepers so far; the stone opens a gate of the mausoleum, not only the way back */
    int least, most;
} gruft_p;

static int gruft_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int gruft_span(int a, int b) { return b <= a ? a : a + gruft_rn(b - a + 1); }
static bool gruft_pct(int p) { return !want.safe && b_pct(p); }
static int gruft_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static unsigned gruft_fl(int x, int y, int z) { const int i = ci(x, y, z); return i < 0 ? 0 : s_fl[i]; }
static uint32_t gruft_c1(int x, int y, int z) { const int i = ci(x, y, z); return i < 0 ? 0 : C1[i]; }
static void gruft_mix(int *v, int n) { if (!want.safe) b_mix(v, n); }

/* ---------------------------------------------------------------- the plan */
static bool gruft_low(int kind) { return kind == GRUFT_POOL || kind == GRUFT_SHAFT; }  /* reaches one level deeper than its floor */
static void gruft_plan(void)
{
    memset(&gruft_p, 0, sizeof gruft_p);
    const int size = want.size, lev = want.levels, wet = want.water, puz = want.puzzles;
    gruft_p.least = b_by(3, 5, 7, lev); gruft_p.most = b_by(4, 6, 9, lev);
    gruft_p.form = gruft_rn(5); gruft_p.crown = gruft_rn(5); gruft_p.mark = gruft_rn(3); gruft_p.tile = gruft_rn(3); gruft_p.glow = gruft_rn(3); gruft_p.porch = gruft_rn(4); gruft_p.wall = 12 + gruft_rn(2); gruft_p.cut = gruft_rn(4);
    gruft_p.n = puz == 0 ? 1 + (size == 2 || (size == 1 && gruft_pct(50))) : puz == 1 ? 2 + (size && gruft_pct(50 + 20 * size)) : 3 + gruft_pct(40 + 20 * size);
    /* the levels: ground 11, tombs 8, tombs 5, the oldest 2, roofs 13, sunken court 9, basins 10 and one below a tomb */
    gruft_p.deep = lev || size == 2 || (size == 1 && gruft_pct(50)); gruft_p.old = (lev == 2 && (size || gruft_pct(35))) || (size == 2 && (lev || !wet));
    if (size == 2 && !lev && gruft_p.form == GRUFT_SUNK) gruft_p.form = GRUFT_ROUND;        /* few levels, many cells: no room for a pit */
    if (!size && lev == 2 && (gruft_p.form == GRUFT_SUNK || gruft_p.form == GRUFT_MILL)) gruft_p.form = gruft_p.form == GRUFT_SUNK ? GRUFT_ROUND : GRUFT_CROSS;
    if (gruft_p.form == GRUFT_SUNK && !lev) gruft_p.deep = gruft_p.old = false;
    const bool steps = gruft_p.form == GRUFT_SUNK || lev == 2 || (!(gruft_p.deep && !lev) && !gruft_p.old && gruft_rn(2) == 0);        /* two of the tombs have long stairs: the landings on 9 and 10 count as levels. Else all have lifts */
    gruft_p.alll = !steps;
    int used = 2 + gruft_p.deep + gruft_p.old + 2 * steps; bool low8 = false, low5 = false, basin = false; const bool sunkwet = wet && gruft_p.form == GRUFT_SUNK;
    if (wet && !sunkwet) { const int w = gruft_rn(3); if (w == 0 || used >= gruft_p.most) basin = true; else if (w == 1 && gruft_p.deep) low5 = true; else low8 = true; used += !(basin && steps); }
    int more[4] = { 0, 1, 2, 3 }; gruft_mix(more, 4); if (!size && lev == 2) for (int k = 0; k < 4; k++) if (more[k] == 0) { more[k] = more[3]; more[3] = 0; }
    for (int k = 0; k < 8 && used < gruft_p.most; k++) {
        if (used >= gruft_p.least && (k > 3 || !gruft_pct(45))) continue;
        switch (more[k & 3]) {
        case 0: if (!gruft_p.roof && gruft_p.form != GRUFT_SUNK && gruft_p.form != GRUFT_ROUND) { gruft_p.roof = true; used++; } break;
        case 1: if (!low8) { low8 = true; used++; } break;
        case 2: if (!low5 && gruft_p.deep) { low5 = true; used++; } break;
        default: if (!basin && wet && gruft_p.form != GRUFT_SUNK) { basin = true; used += !steps; }
        }
    }
    if (basin) gruft_p.basin = wet == 1 ? 2 : 4;
    gruft_p.pool = wet == 1 ? 2 : 4;
    gruft_p.dress = basin ? GRUFT_BASINS : gruft_rn(5);
    /* which quarters go deep: two that face each other, or the two beside each other */
    const int pair = gruft_rn(4), from = gruft_rn(2);
    for (int k = 0; k < 4; k++) { const bool d = pair < 2 ? (k & 1) == from : (((k + (pair & 1)) >> 1) & 1) == from; gruft_p.z[k] = gruft_p.deep && d ? 5 : 8; }
    gruft_p.col[0] = gruft_rn(2); gruft_p.col[1] = gruft_rn(2); if (want.size == 2) gruft_p.col[1] = gruft_p.col[0]; if (gruft_p.form == GRUFT_STOA) gruft_p.col[0] = gruft_p.col[1] = false; if (gruft_p.form == GRUFT_SUNK) gruft_p.col[0] = gruft_p.col[1] = true;
    const int by = gruft_rn(2), pick = gruft_rn(2); for (int k = 0; k < 4; k++) gruft_p.lift[k] = !steps ? true : gruft_p.deep ? (gruft_p.z[k] == 5) == by : (k & 1) == pick;
    if (gruft_p.roof) gruft_p.wall = 13;                            /* nobody steps from the stairs onto the wall */
    /* the tombs */
    int bag
[GRUFT_KINDS], nb = 0, slot[4] = { 0, 1, 2, 3 }; for (int k = 0; k < GRUFT_KINDS; k++) if (!gruft_low(k) && k != GRUFT_STONE) bag[nb++] = k;
    gruft_mix(bag, nb); gruft_mix(slot, 4); for (int k = 0; k < 4; k++) { gruft_p.kind[k] = -1; gruft_p.var[k] = gruft_rn(3); }
    const bool flood = wet && !(sunkwet && gruft_pct(50));
    for (int l = 0, dive = 0; l < 2; l++) if (l ? low5 : low8) for (int q = 0; q < 4; q++) if (gruft_p.z[slot[q]] == (l ? 5 : 8)) {
        const bool swim = flood && !dive; gruft_p.kind[slot[q]] = swim ? GRUFT_POOL : GRUFT_SHAFT; if (swim && size == 2) gruft_p.var[slot[q]] = 0; dive += swim; break;
    }
    int stone = -1; if (puz) for (int q = 0; q < 4 && stone < 0; q++) if (gruft_p.kind[slot[q]] < 0) { stone = slot[q]; gruft_p.kind[stone] = GRUFT_STONE; }
    for (int k = 0, b = 0; k < 4; k++) if (gruft_p.kind[k] < 0) gruft_p.kind[k] = bag[b++];
    for (int k = 0; k < 4; k++) if (gruft_low(gruft_p.kind[k]) || gruft_p.kind[k] == GRUFT_STONE) gruft_p.var[k] &= 1;
    /* the locks, the outermost first, and where they are opened */
    gruft_p.heavy = puz == 2 && gruft_p.form != GRUFT_SUNK && gruft_pct(65);
    int kinds[3] = { LK_FIELD, gruft_p.heavy ? LK_WALL : LK_KEY, LK_SWITCH }; gruft_mix(kinds, 3); if (kinds[0] == LK_WALL) { kinds[0] = kinds[1]; kinds[1] = LK_WALL; }          /* the front is always seen to be a gate */
    gruft_p.chain = -1; gruft_p.first = gruft_p.form == GRUFT_SUNK; const bool chained = gruft_p.n > 3 || (puz == 2 && gruft_p.n == 3 && gruft_pct(50));
    gruft_p.kg = gruft_p.n - chained - gruft_p.first; const int nk = gruft_p.n;
    for (int s = 0, q = 0; s < nk; s++) gruft_p.what[s] = s == 0 && gruft_p.first ? LK_FLOOR : chained && s == nk - 1 ? (gruft_pct(50) ? LK_SWITCH : LK_WALL) : kinds[q++ % 3];
    int place[8] = { 0 }, np = 0; if (gruft_p.old) place[np++] = 4;         /* the deepest first: nobody goes down for nothing */
    for (int q = 0; q < 4; q++) if (gruft_p.z[slot[q]] == 5 && slot[q] != stone && np < 1 + gruft_p.old) place[np++] = slot[q];
    if (gruft_p.heavy) { place[np] = place[0]; place[0] = stone; np++; }
    for (int q = 0; q < 4; q++) { bool in = false; for (int k = 0; k < np; k++) in |= place[k] == slot[q]; if (!in && np < 8) place[np++] = slot[q]; }
    int order[5] = { 0, 1, 2, 3, 4 }; gruft_mix(order, nk);
    for (int s = 0; s < nk; s++) gruft_p.at[order[s]] = place[s];
    if (chained) {                                                  /* a tomb with a solution of its own is sealed; what opens it lies in another one */
        const int l = nk - 1; for (int q = 0; q < 4 && gruft_p.chain < 0; q++) for (int s = 0; s < l; s++) if (gruft_p.at[s] == slot[q]) gruft_p.chain = slot[q];
    }
    /* the court is long where the doors are in its long walls, wide where they are in the short ones */
    const bool cols = gruft_p.col[0] || (gruft_p.deep && gruft_p.col[1]), rows = !gruft_p.col[0] || (gruft_p.deep && !gruft_p.col[1]); static const int LEASTW[5] = { 8, 7, 8, 8, 8 }, LEASTH[5] = { 7, 8, 8, 8, 7 };
    if (gruft_p.form == GRUFT_SUNK) gruft_p.basin = 0;
    const int maxw = cols ? 8 : 10, maxh = rows ? 8 : 10, grow = size == 2 ? 4 : size;
    const int some = !size && lev == 2 ? 1 : 3, gw = gruft_rn(some), gh = gruft_rn(some);
    gruft_p.hw = gruft_lim(LEASTW[gruft_p.form] + grow + gw, 6, maxw); gruft_p.hh = gruft_lim(LEASTH[gruft_p.form] + grow + gh, 6, maxh);
    if (gruft_p.form == GRUFT_STOA) gruft_p.hw = size == 2 ? 10 : 8;
    if (gruft_p.form == GRUFT_SUNK) { gruft_p.hw = 8; gruft_p.hh = 10; }
    gruft_p.wide = gruft_pct(35) && (size || lev < 2); gruft_p.hub[0] = gruft_rn(3); gruft_p.hub[1] = (gruft_p.hub[0] + 1 + gruft_rn(2)) % 3;
}

/* ---------------------------------------------------------------- the court */
static void gruft_court(void)
{
    const int z = GROUND, hw = gruft_p.hw, hh = gruft_p.hh, w = gruft_p.wall + 1, c = gruft_p.cut; const unsigned how = R_SKY | R_PLATE;
    b_fill(0, 0, 22, 22, z, gruft_p.wall);
    b_beat("Totenacker", 2, 1);
    b_sym(SYM_180);
    b_clear(11 - hw, 11 - hh, 11 + hw, 11 + hh, z, 18);
    const int r = b_room(11 - hw, 11 - hh, 11 + hw, 11 + hh, z, 1, how); b_use(r, gruft_p.dress == GRUFT_YARD ? T_GRAVES : T_HALL);
    b_beat("Ankunft", 0, 1);
    if (hh < 10) b_clear(10, 12 + hh, 12, 21, z, 18);
    const int a = hh < 10 ? b_room(10, 12 + hh, 12, 21, z, 1, how) : b_room(8, 19, 14, 21, z, 1, how); b_use(a, T_NONE); b_use(a + 1, T_STORE);
    if (c == 1 || c == 3) {                                         /* corners: cut off in a step, or stumps of towers */
        const int t = gruft_p.wall + (c > 1);
        b_fill(11 - hw, 11 - hh, 12 - hw, 11 - hh, z, t); b_fill(11 - hw, 11 - hh, 11 - hw, 12 - hh, z, t); b_fill(10 + hw, 11 - hh, 11 + hw, 11 - hh, z, t); b_fill(11 + hw, 11 - hh, 11 + hw, 12 - hh, z, t);
    }
    for (int k = 10 - hw; k < 9; k += 2 + (c & 1)) { b_fill(k, 10 - hh, k, 10 - hh, w, w); b_fill(22 - k, 10 - hh, 22 - k, 10 - hh, w, w); }           /* the top of the wall */
    for (int q = 20; hh > 8 && q < 22; q++) for (int s = 8; s < 15; s += 6) if (gruft_p.mark == 2) b_fill(s, q, s, q, z, z + 1); else b_put(s, q, z, 1, gruft_p.mark ? P_STONE : P_STATUE);          /* the posts of the gate one has come through */
    b_sym(SYM_NONE);
    for (int y = 12; y < 22; y++) for (int x = 10; x < 13; x++) if (b_open(x, y, z)) b_keep(x, y, z);
}
static void gruft_quarter(int k)                                    /* the coordinates of a quarter: (0,0) is its outer corner, (8,8) the one towards the middle; its door lies on the side u = 0 */
{
    const bool col = gruft_p.col[gruft_p.z[k] == 5], m = k & 1 ? col : !col;
    b_site(k == 0 || k == 3 ? 1 : 13, k < 2 ? 1 : 13, 9, 9, m ? (k + 3) & 3 : k, m);
}
static bool gruft_turned(int k) { return gruft_p.z[k] == 5 && !gruft_p.lift[k]; }          /* two stairs with a corner between them: then the tomb lies across */
static int gruft_five(void) { for (int k = 0; k < 4; k++) if (gruft_p.z[k] == 5) return k; return 0; }
static bool gruft_upright(int l) { return l && gruft_turned(gruft_five()) ? !gruft_p.col[1] : gruft_p.col[l]; }      /* does the bone house on this floor run from north to south? */
static int gruft_solvedat(int place) { for (int s = 0; s < gruft_p.n; s++) if (gruft_p.at[s] == place) return s; return -1; }
static void gruft_doors(void)                                       /* the doors of the tombs in the walls, the stairs behind them */
{
    static const int NO[3] = { SG_NO1, SG_NO2, SG_NO3 };
    for (int k = 0; k < 4; k++) {
        const int z = gruft_p.z[k], s = gruft_solvedat(k), half = gruft_p.col[z == 5] ? gruft_p.hw : gruft_p.hh, l = gruft_p.n - 1;
        b_beat("Gaenge", 1, 1);
        gruft_quarter(k);
        if (9 - half >= 2) b_use(b_way(2, 7, 9 - half, 7, GROUND, R_PLATE), T_WAY);
        if (gruft_p.lift[k]) { b_use(b_way(0, 5, 0, 7, GROUND, R_PLATE), T_WAY); b_use(b_way(0, 0, 0, 3, z, R_PLATE), T_WAY); b_lift(0, 4, z, GROUND, 0, 2); } else b_stairs(0, 1, 8, 2, 3);
        if (gruft_p.chain == k) { gruft_p.seal[l] = b_lock(gruft_p.what[l], 1, 7, GROUND, 3); b_beside(1, 7, GROUND, 3, SG_LOCK); }
        else { b_arch(1, 7, GROUND, 3); if (s >= 0 && s < 3) b_beside(1, 7, GROUND, 3, NO[s]); else if (s < 0) b_beside(1, 7, GROUND, 3, SG_STORE); }
        if (gruft_turned(k)) { b_stairs(6, 0, 5, 3, 3); b_arch(7, 1, 5, 2); } else b_arch(1, 0, z, 1);
        b_end();
    }
}

/* ---------------------------------------------------------------- the bone houses below the middle, the oldest tomb */
static void gruft_hub(int l)
{
    const int z = l ? 5 : 8, r = want.size == 2 || (!l && gruft_p.wide) || (l && gruft_turned(gruft_five())) ? 8 : 5, form = gruft_p.hub[l]; const bool upright = gruft_upright(l);
    b_beat("Atempause", 0, 3);
    b_site(0, 0, MW, MW, upright ? 0 : 1, false); b_sym(SYM_180);
    const int high = l || !(gruft_p.basin || gruft_p.form == GRUFT_SUNK) ? 2 : 1; int m = 0;
    if (form == 0) {                                                /* a nave, columns along its axis */
        m = b_room(10, 11 - r, 12, 11 + r, z, high, R_PLATE); for (int y = 11 - r + 1; y < 11; y += 2) b_put(11, y, z, high, P_STONE);
        b_put(11, 11, z, high, P_FIELD);
    } else if (form == 1) {                                         /* two passages, a glowing shaft between them */
        m = b_way(10, 11 - r, 10, 11 + r, z, R_PLATE); b_way(11, 11 - r, 12, 11 - r, z, R_PLATE | R_ADD); b_room(9, 10, 13, 12, z, high, R_PLATE | R_ADD); b_put(11, 11, z, high, P_FIELD); b_put(11, 10, z, high, P_FIELD);
        for (int y = 11 - r + 1; y < 6; y += 3) b_way(9, y, 9, y, z, R_PLATE | R_ADD);
    } else {                                                        /* a chamber in the middle, one at each end */
        m = b_room(9, 10, 13, 12, z, high, R_PLATE); b_put(9, 10, z, 1, P_STATUE); b_put(13, 10, z, 1, P_STATUE); b_put(11, 11, z, high, P_FIELD);
        b_way(11, 9, 11, 13 - r, z, R_PLATE | R_ADD); b_room(10, 11 - r - (r < 8), 12, 12 - r, z, 1, R_PLATE | R_ADD);
    }
    b_use(m, T_REST);
    b_sym(SYM_NONE); b_end();
}

/* ---------------------------------------------------------------- the mausoleum */
static void gruft_crown(int r, int z)                               /* what stands on the tower: half its width, the first level above it */
{
    const int e = 11 - r;
    b_sym(SYM_XY);
    switch (gruft_p.crown) {
    case 0: for (int q = r - 1, l = z; q >= 0 && l < 18; q--, l++) b_fill(11 - q, 11 - q, 11, 11, l, l); break;                      /* steps up to a point */
    case 1:                                                         /* a lantern: light between posts, a lid on it */
        b_fill(e + 1, e + 1, 11, 11, z, z); for (int x = e + 1; x <= 11; x++) for (int y = e + 1; y <= 11; y++) if ((x == e + 1) != (y == e + 1)) { b_clear(x, y, x, y, z, z); b_put(x, y, z, 1, P_FIELD); }
        b_fill(e + 1, e + 1, 11, 11, z + 1, z + 1); b_put(11, 11, z + 2, 2, P_PIPE); break;
    case 2: b_fill(e, e, e, e, z, z); b_put(e, e, z + 1, 2, P_PIPE); b_fill(11, 11, 11, 11, z, z); b_put(11, 11, z + 1, 3, P_PIPE); break;               /* horns */
    case 3: b_fill(e + 1, 11, 11, 11, z, z); b_fill(11, e + 1, 11, 11, z, z); b_fill(11, 11, 11, 11, z + 1, z + 2); b_put(e, e, z, 1, P_STATUE); break;           /* ridges that cross, a spire */
    default: for (int k = e; k <= 11; k += 2) { b_fill(k, e, k, e, z, z); b_fill(e, k, e, k, z, z); } b_fill(11, 11, 11, 11, z, z + 1); b_put(11, 11, z + 2, 1, P_STATUE);              /* a crown of teeth */
    }
    b_sym(SYM_NONE);
}
static void gruft_gate(int s, int y, int sign) { gruft_p.seal[s] = b_lock(gruft_p.what[s], 11, y, GROUND, 0); b_beside(11, y, GROUND, 0, sign); }
static void gruft_heart(int yf, int least)                          /* the way to the exit: yf the front, a passage between the lifts, then rooms and gates from row 12 on; `least` is the northernmost row for the exit */
{
    const int z = GROUND, kg = gruft_p.kg, D = 13 - least; int s = gruft_p.first, y = 12; const bool front = kg > 1 || (kg == 1 && gruft_pct(50));
    const int gates = front ? kg - 1 : kg, rooms = gates ? gates : 1; int rows = D - 1 - gates; if (rows < rooms) rows = rooms;
    if (front) gruft_gate(s++, yf, SG_EXIT); else { b_arch(11, yf, z, 0); b_beside(11, yf, z, 0, SG_EXIT); }
    if (yf > 13) { b_beat("Gaenge", 1, 1); b_use(b_way(11, yf - 1, 11, 13, z, R_PLATE), T_WAY); }
    for (int q = 0; q < rooms; q++) {
        const int d = gruft_lim(rows - (rooms - 1 - q), 1, q ? 2 : 3); rows -= d; const bool last = s >= gruft_p.first + kg;
        b_beat(last ? "Atempause" : "Grabwache", last ? 0 : 4, last ? 3 : 1);
        const int r = b_room(10, y - d + 1, 12, y, z, 1, R_PLATE); b_use(r, last ? T_REST : T_GUARD);
        if (!q && !last && want.puzzles && d > 1) { b_sym(SYM_X); const int g = b_lock(LK_EGG, 10, y, z, 0); b_sym(SYM_NONE); b_plate(g, 11, y - d + 1, z); gruft_p.traps++; }
        y -= d;
        if (!last) gruft_gate(s++, y--, SG_LOCK);
    }
    b_exit(11, y, z, 2); b_shut(10, y, 12, yf, z);                  /* no lift from below comes up behind the gates */
}
static void gruft_flank(int x, int y, int h)                        /* what stands to both sides of the front: masts, figures, figures on pedestals */
{
    for (int s = 0; s < 2; s++) {
        const int X = s ? 22 - x : x;
        if (gruft_p.mark == 0) b_put(X, y, GROUND, h, P_PIPE); else if (gruft_p.mark == 1) b_put(X, y, GROUND, 1, P_STATUE); else { b_put(X, y, GROUND, h - 2, P_STONE); b_put(X, y, GROUND + h - 2, 1, P_STATUE); }
    }
}
static bool gruft_house(void)
{
    const int z = GROUND, hw = gruft_p.hw, sunk = gruft_p.form == GRUFT_SUNK, yf = sunk || gruft_p.porch == GRUFT_FLAT ? 13 : gruft_p.kg > 2 ? 15 : 14, least = sunk ? 10 : yf > 14 || gruft_p.kg > 2 ? 8 : 9, n = least - 1; int t = z + 2 + gruft_rn(2);
    b_beat("Nester", 3, 1);
    b_sym(SYM_180);
    switch (gruft_p.form) {
    case GRUFT_CROSS: {                                             /* long low arms, a stump of a tower where they meet */
        const int a = hw > 8 ? 7 : 6;
        b_fill(11 - a, 9, 11 + a, 13, z, z + 1); b_fill(9, 9, 13, 13, z, t);
        const int c = b_room(12 - a, 10, 7, 12, z, 1, R_PLATE); b_use(c, T_STORE); b_use(c + 1, T_NEST); b_arch(12 - a, 13, z, 0);
        
        if (gruft_p.glow) { b_clear(7, 13, 7, 13, z, z); b_put(7, 13, z, 1, P_FIELD); b_clear(7, 9, 7, 9, z, z); b_put(7, 9, z, 1, P_FIELD); }
        break; }
    case GRUFT_ROUND:                                               /* a drum, a band of light round it, a cap */
        t = z + (gruft_p.glow ? 6 - gruft_p.glow : 3); b_fill(8, 10, 14, 12, z, z + 1); b_fill(9, 9, 13, 13, z, z + 1); b_fill(9, 10, 13, 12, z + 2, t); b_fill(10, 9, 12, 13, z + 2, t);
        b_sym(SYM_4);
        for (int x = 10; x < 13; x++) for (int q = z + 2; q <= t; q++) if (gruft_p.glow == 2 ? x != 11 && q < t : (q - z) % 2 == 0) { b_clear(x, 13, x, 13, q, q); b_put(x, 13, q, 1, P_FIELD); }         /* one band, two, or slits */
        b_sym(SYM_180);
        gruft_flank(7, 14, 4);
        break;
    case GRUFT_SUNK: {
        const int p = b_room(5, 5, 17, 17, z - 2, 2, R_SKY | R_PLATE); b_use(p, T_GRAVES); b_clear(5, 5, 17, 17, z, z);
        b_fill(8, 8, 14, 14, z - 2, z - 1); b_use(b_room(8, 8, 14, 14, z, 1, R_SKY | R_PLATE), T_NONE); b_fill(9, 9, 13, 13, z, t); gruft_flank(8, 14, 3);
        b_put(6, 6, z - 2, 4, P_STONE); b_put(16, 6, z - 2, 4, P_STONE); b_put(6, 11, z - 2, 4, P_STONE);         /* stelae that rise out of the pit */
        b_stairs(5, 8, z - 2, 0, 2); b_floor(11, 15, 11, 15, z);
        if (want.water) b_flood(p, want.water == 1 ? 2 : 3);
        break; }
    case GRUFT_MILL: {                                              /* a needle between four houses */
        const int door = 14 + 2 * gruft_rn(2);
        b_fill(9, 9, 13, 13, z, z + 2); b_fill(10, 10, 12, 12, z, t = z + 4 + gruft_rn(2)); b_put(9, 13, z + 3, 2, P_PIPE); b_put(13, 13, z + 3, 2, P_PIPE);
        b_sym(SYM_4); b_fill(13, 16, 18, 18, z, z + 1); const int c = b_room(14, 17, 17, 17, z, 1, R_PLATE); for (int k = 0; k < 4; k++) b_use(c + k, k & 1 ? T_NEST : T_STORE); b_arch(door, 16, z, 2); if (!gruft_p.roof) b_put(18, 18, z + 2, 2, P_PIPE);
        { b_clear(13, 17, 13, 17, z, z); b_put(13, 17, z, 1, P_FIELD); }
        b_sym(SYM_180);
        break; }
    default:                                                        /* one wide roof on columns, the chamber stands under it and rises out of it */
        b_fill(9, 9, 13, 13, z, t); 
        b_floor(3, 9, 8, 13, z + 2); b_pillars(4, 9, 7, 13, z, 2, 2, P_PIPE);
    }
    b_sym(SYM_NONE);
    if (!sunk) {
        b_fill(9, n, 13, 9, z, z + 1); if (yf > 13) { b_fill(10, 13, 12, yf, z, z + 1); if (gruft_p.porch == GRUFT_BLOCK) { b_put(10, yf, z + 2, 1, P_STATUE); b_put(12, yf, z + 2, 1, P_STATUE); } }
    }
    if (gruft_p.form != GRUFT_ROUND) {                              /* lights high in the front: one tall slit, two eyes, or a row */
        const int y = gruft_p.form == GRUFT_MILL ? 12 : 13, z0 = gruft_p.form == GRUFT_MILL ? z + 3 : z + 1 + (yf > 13), z1 = gruft_p.form == GRUFT_MILL ? z + 3 + (gruft_p.glow > 1) : z0 > t - (t > z + 2) ? z0 : t - (t > z + 2);
        for (int x = 10; x < 13; x++) if (gruft_p.glow == 2 || (gruft_p.glow == 0) == (x == 11)) { const int a = gruft_p.glow == 0 ? z0 : z1; b_clear(x, y, x, y, a, z1); b_put(x, y, a, z1 - a + 1, P_FIELD); }
    }
    /* the lifts out of the bone houses, to both sides of the gate; at the sunken court in the walls beside it */
    const int side = gruft_rn(2); b_beat("Gaenge", 1, 1);
    for (int l = 0; l < 1 + (gruft_p.deep && !gruft_p.alll); l++) {
        const int zl = l ? 5 : 8, e = side ^ l, x = sunk ? (e ? 12 + hw : 10 - hw) : e ? 13 : 9, y = sunk ? 11 : 13; const bool up = gruft_upright(l);
        const int d0 = sunk ? (e ? 3 : 1) : up ? (e ? 3 : 1) : 0;
        const bool there = b_open(x + DX[d0], y + DY[d0], zl);
        b_lift(x, y, zl, z, d0, sunk ? (e ? 3 : 1) : 2);
        if (!there && !b_join(x + DX[d0], y + DY[d0], zl)) return false;
    }
    gruft_heart(yf, least);
    if (gruft_p.form == GRUFT_MILL) { b_fill(11, 11, 11, 11, t + 1, t + 1); if (gruft_p.crown & 1) b_put(11, 11, t + 2 > 18 ? 18 : t + 2, 1, P_PIPE); } else gruft_crown(gruft_p.form == GRUFT_ROUND ? 1 : 2, t + 1);
    if (gruft_p.first) gruft_p.seal[0] = b_lock(LK_FLOOR, 11, 17, z, 0);
    return true;
}
static bool gruft_ring(int x0, int y0, int x1, int y1)              /* everything here and around it can be walked on, nothing inside is kept free */
{
    for (int y = y0 - 1; y <= y1 + 1; y++) for (int x = x0 - 1; x <= x1 + 1; x++) {
        if (x < 1 || y < 1 || x > 21 || y > 21 || !b_stand(x, y, GROUND) || !(gruft_fl(x, y, GROUND) & F_SKY)) return false;
        if (x >= x0 && x <= x1 && y >= y0 && y <= y1 && (gruft_fl(x, y, GROUND) & (F_KEEP | F_FIX | F_TAKEN))) return false;
    }
    return true;
}
static void gruft_front(void)                                       /* a roof over the way to the gate, or a railing across the court */
{
    const int z = GROUND, hw = gruft_p.hw; if (gruft_p.form == GRUFT_SUNK) return;
    b_sym(SYM_X);
    if (gruft_p.porch == GRUFT_CANOPY) { b_put(9, 16, z, 2, P_PIPE); b_put(9, 18, z, 2, P_PIPE); b_floor(9, 15, 11, 18, z + 2); }
    if (gruft_p.porch == GRUFT_FENCE && gruft_p.hh > 7) for (int x = 11 - hw; x < 9; x++) {
        if (x < 8 && b_stand(x, 17, z) && (gruft_fl(x, 17, z) & gruft_fl(22 - x, 17, z) & F_SKY) && x != 12 - hw) b_put(x, 17, z, 1, P_PIPE);
        else if (x == 8 && gruft_p.form != GRUFT_MILL) b_fill(x, 17, x, 17, z, z + 1);
    }
    b_sym(SYM_NONE);
}
static bool gruft_ground(int x0, int y0, int x1, int y1)            /* two levels of rock below, here and on the other side */
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int z = GROUND - 2; z < GROUND; z++) if (!b_solid(x, y, z) || !b_solid(22 - x, 22 - y, z)) return false;
    return true;
}
static bool gruft_basins(void)                                      /* basins to both sides of the way */
{
    if (!gruft_p.basin) return true;
    const int z = GROUND; b_sym(SYM_180); bool any = false;
    for (int t = 0; t < 30 && !any; t++) {
        const int w = 3 - (t > 20), h = 4 - t / 10; const bool turn = t & 1; const int a = turn ? h : w, b = turn ? w : h; int n = 0, bx = 0, by = 0;
        for (int y = t < 14 ? 14 : 2; y + b < 22; y++) for (int x = t < 14 ? 4 : 1; x + a < 11; x++) if (gruft_ring(x, y, x + a - 1, y + b - 1) && gruft_ring(23 - x - a, 23 - y - b, 22 - x, 22 - y) && gruft_ground(x - 1, y - 1, x + a, y + b) && lot(&n)) { bx = x; by = y; }
        if (!n) continue;
        const int p = b_pool(bx, by, bx + a - 1, by + b - 1, z, gruft_p.basin); b_use(p, T_POOL); b_use(p + 1, T_POOL);
        if (b > a) b_poolsteps(bx, by - 1, z, 0); else b_poolsteps(bx - 1, by, z, 3);
        any = true;
    }
    b_sym(SYM_NONE); if (!any) FAIL("kein Platz fuer die Becken");
    return true;
}
static void gruft_graves(void)                                      /* rows in the court; everything has a twin on the other side */
{
    const int z = GROUND, off = gruft_rn(2);
    b_sym(SYM_180);
    for (int y = 1; y <= 21; y++) for (int x = 1; x <= 11; x++) if (b_stand(x, y, z) && (gruft_fl(x, y, z) & F_SKY) && (gruft_p.tile == 1 ? abs(x - 11) > 1 : gruft_p.tile == 2 && abs(x - 11) > 1 && abs(x - 11) % 3 && (y - 11) % 3)) b_stain(x, y, x, y, z);
    if (gruft_p.mark) for (int y = 14; y < 19; y += 2) for (int s = 0; s < 2; s++) if (gruft_ring(s ? 14 : 8, y, s ? 14 : 8, y)) b_put(s ? 14 : 8, y, z, gruft_p.mark, gruft_p.mark == 1 ? P_STATUE : P_PIPE);
    static uint8_t own[MW][MW]; memset(own, 0, sizeof own);
    static const int LEN[6] = { 1, 2, 3, 1, 1, 1 }; const int d = gruft_p.dress, len = LEN[d]; const bool turn = gruft_rn(2); const int a = turn ? 1 : len, b = turn ? len : 1;
    b_sym(SYM_NONE);
    for (int y = 12 - off; y < 21; y++) for (int k = 0; k < 18; k++) {             /* from the way outwards */
        const int far = 2 + k / 2 + (k & 1 ? 0 : a - 1), x = k & 1 ? 11 + far : 11 - far; if (x < 2 || x > 20) continue;
        if (d == GRUFT_AVENUE ? ((x + 1) % 3 || (y + off) % 3) : d == GRUFT_PLOTS ? ((x + off) % 2 || (y + off) % 3) : d == GRUFT_YARD ? ((x + off) % 4 || (y + off) % 4) : d == GRUFT_BASINS ? (x + y) % 3 : false) continue;
        for (int s = 0; s < 2; s++) {                               /* here and on the other side, each where there is room */
            const int x0 = s ? 23 - x - a : x, y0 = s ? 23 - y - b : y; bool ok = gruft_ring(x0, y0, x0 + a - 1, y0 + b - 1);
            if (d == GRUFT_COFFINS || d == GRUFT_LINES) for (int v = y0 - 2; v < y0 + b + 2; v++) for (int u = x0 - 2; u < x0 + a + 2; u++) ok = ok && !(u >= 0 && v >= 0 && u < MW && v < MW && own[v][u]);        /* two cells between them, so that the court stays one great space */
            if (!ok) continue;
            for (int q = 0; q < len; q++) { const int X = turn ? x0 : x0 + q, Y = turn ? y0 + q : y0; own[Y][X] = 1; b_put(X, Y, z, d == GRUFT_PLOTS ? 2 : 1, d == GRUFT_COFFINS || d == GRUFT_LINES ? P_STONE : d == GRUFT_PLOTS ? P_PIPE : P_STATUE); }
        }
    }
}
static int gruft_court_size(void)                                   /* cells of the court one gets to from the arrival */
{
    static uint8_t in[AREA]; static int q[AREA]; int h = 0, t = 0; memset(in, 0, sizeof in); q[t++] = 20 * MW + 11; in[20 * MW + 11] = 1;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (x > 0 && y > 0 && x < 22 && y < 22 && !in[y * MW + x] && b_stand(x, y, GROUND) && kind(ci(x, y, GROUND)) < 0) { in[y * MW + x] = 1; q[t++] = y * MW + x; } } }
    return t;
}
static bool gruft_outside(int x0, int y0, int z)                    /* a stair in the court up to a roof, in a quarter of the map: free on one side at least, so that it closes no way */
{
    int n = 0, bx = 0, by = 0, bd = 0;
    for (int y = y0; y < y0 + 10; y++) for (int x = x0; x < x0 + 10; x++) for (int d = 0; d < 4; d++) {
        const int hx = x + 5 * DX[d], hy = y + 5 * DY[d], ex = DX[(d + 1) & 3], ey = DY[(d + 1) & 3]; bool ok = hx > 0 && hy > 0 && hx < 22 && hy < 22 && b_stand(x, y, GROUND) && b_stand(hx, hy, z) && (ci(hx, hy, z) >= 0 && s_rm[ci(hx, hy, z)]), side[2] = { true, true };
        for (int q = 0; q < 6 && ok; q++) {
            const int X = x + q * DX[d], Y = y + q * DY[d];
            if (q && q < 5) ok = b_stand(X, Y, GROUND) && !(gruft_fl(X, Y, GROUND) & (F_KEEP | F_FIX | F_TAKEN)) && b_open(X, Y, GROUND + 1) && b_open(X, Y, z) && !((gruft_c1(X, Y, GROUND + 1) | gruft_c1(X, Y, z)) & C_FLOOR);
            for (int s = 0; s < 2 && q < 5; s++) side[s] = side[s] && b_stand(X + (s ? ex : -ex), Y + (s ? ey : -ey), GROUND);
        }
        if (ok && (side[0] || side[1]) && lot(&n)) { bx = x; by = y; bd = d; }
    }
    if (!n) return false;
    b_save(0); const int before = gruft_court_size();
    b_stairs(bx + DX[bd], by + DY[bd], GROUND, bd, 2);
    if (gruft_court_size() >= before - 6) return true;
    b_undo(0); return false;
}
static bool gruft_roofs(void)                                       /* walks on the roofs, one stair or more up to each of them */
{
    if (!gruft_p.roof) return true;
    const int z = GROUND + 2; int r = 0, n = 0; b_beat("Kammern", 2, 2);
    b_sym(SYM_180);
    switch (gruft_p.form) {
    case GRUFT_CROSS: r = b_room(gruft_p.hw > 8 ? 4 : 5, 9, 8, 13, z, 1, R_SKY); break;
    case GRUFT_MILL: r = b_room(13, 16, 18, 18, z, 1, R_SKY); break;
    default: r = b_room(3, 9, 8, 13, z, 1, R_SKY | R_PLATE);
    }
    b_use(r, T_GUARD); b_use(r + 1, T_STORE);
    b_sym(SYM_NONE);
    for (int s = 0; s < 12 && n < 2; s++) n += gruft_outside(s & 1 ? 12 : 1, s & 2 ? 12 : 1, z);
    if (n < 2) FAIL("keine Treppe aufs Dach");
    return true;
}

/* ---------------------------------------------------------------- the tombs: plans of 6 x 8 cells. One enters at the top left from the left, the stone that gives way lies to the right of row 5.
 * a b c = floor of the first, second, third room; G H K = the same, here is what one came for (a wall below it); o column, l low block, s statue, p pipe, f light; - | = opening to be walked through down or
 * to the right, = the same with a door (down); u the pit, w the basin */
typedef struct { const char *row[8]; uint8_t high, task[3], fight[3], stock[3]; } GruftPlan;
static const GruftPlan GRUFT_PLANS[GRUFT_KINDS][3] = {
    [GRUFT_CATACOMB] = { { { "aaaaa#", "#a##aa", "aa##a#", "#aaaaa", "aa##a#", "#a##aa", "aa##a#", "#aaGa#" }, 1, { T_CELLS }, { 2 }, { 1 } },
                         { { "aa#aaa", "#a#a#a", "aaaa#a", "#a##aa", "aa#aa#", "#a#a#a", "aaaaaa", "#G##a#" }, 1, { T_CELLS }, { 2 }, { 1 } },
                         { { "aaaaaa", "a##a#a", "aa#aaa", "a##a#a", "aaaaaa", "a#a##a", "a#aa#a", "##G###" }, 1, { T_CELLS }, { 2 }, { 1 } } },
    [GRUFT_URNS]     = { { { "aaaaaa", "aaaaaa", "asaasa", "aaaaaa", "aaaaaa", "asaasa", "aaaaaa", "aaGaaa" }, 2, { T_HALL }, { 3 }, { 2 } },
                         { { "aaaaaa", "alaala", "aaaaaa", "alaala", "aaaaaa", "alaala", "aaaaaa", "##aG##" }, 2, { T_HALL }, { 3 }, { 2 } },
                         { { "aaaaaa", "aaaaaa", "aoaaoa", "aaaaaa", "aoaaoa", "aaaaaa", "aaaaaa", "#aaaG#" }, 2, { T_HALL }, { 3 }, { 2 } } },
    [GRUFT_POOL]     = { { { "aaaaaa", "awwwwa", "awwwwa", "awwwwa", "awwwwa", "awwwwa", "awwwwa", "aaaGaa" }, 2, { T_HALL }, { 2 }, { 1 } },
                         { { "aaaaaa", "aaaaaa", "awwwwa", "awwwwa", "awwwwa", "awwwwa", "awwwwa", "#aGaa#" }, 2, { T_HALL }, { 2 }, { 1 } } },
    [GRUFT_STONE]    = { { { "aaaaaa", "asaasa", "aaaaaa", "aaaaaa", "asaasa", "aaaaaa", "a#####", "######" }, 2, { T_GUARD }, { 3 }, { 1 } },
                         { { "aaaaaa", "aaaaaa", "aooaoa", "aaaaaa", "aoaooa", "aaaaaa", "a#####", "######" }, 1, { T_GUARD }, { 3 }, { 1 } } },
    [GRUFT_BONES]    = { { { "aaaaaa", "aaaaaa", "aaaaaa", "aaaaaa", "aaaaaa", "aaaaaa", "##-###", "#bHb##" }, 2, { T_GRAVES, T_REST }, { 3 }, { 1, 2 } },
                         { { "aaaa##", "aaaa##", "aaaaaa", "aaaaaa", "aaaaaa", "aaaaaa", "###-##", "##bHb#" }, 2, { T_GRAVES, T_REST }, { 3 }, { 1, 2 } },
                         { { "aaaaa#", "aaaaaa", "aaffaa", "aaaaaa", "aaffaa", "aaaaaa", "#-####", "bHb###" }, 2, { T_GRAVES, T_REST }, { 3 }, { 1, 2 } } },
    [GRUFT_RING]     = { { { "aaaaa#", "aaaaaa", "asaasa", "aaffaa", "aaffaa", "asaasa", "aaaaaa", "#aGaa#" }, 2, { T_GUARD }, { 4 }, { 1 } },
                         { { "aaaaa#", "aoffoa", "affffa", "affffa", "affffa", "aoffoa", "aaaaaa", "##Ga##" }, 2, { T_GUARD }, { 4 }, { 1 } },
                         { { "aaa###", "aaaaa#", "afffaa", "afsfaa", "afffaa", "aaaaaa", "#aaaa#", "##aG##" }, 2, { T_GUARD }, { 4 }, { 1 } } },
    [GRUFT_SHAFT]    = { { { "aaaaaa", "auuuua", "auuuua", "auuuua", "auuuua", "auuuua", "auuuua", "aaaaaa" }, 1, { T_WAY, T_GUARD }, { 1, 4 }, { 1, 1 } },
                         { { "aaaaaa", "#uuuua", "#uuuua", "#uuuua", "#uuuua", "#uuuua", "#uuuua", "#aaaaa" }, 1, { T_CELLS, T_GUARD }, { 1, 4 }, { 1, 1 } } },
    [GRUFT_ROWS]     = { { { "aaaaa#", "aoooaa", "aaaaa#", "#aoooa", "aaaaaa", "aoooaa", "#aaaa#", "##aG##" }, 1, { T_GUARD }, { 2 }, { 2 } },
                         { { "aaaaaa", "aoaoa#", "aoaoaa", "aaaaa#", "aoaoaa", "aoaoaa", "aaaaaa", "#a#G##" }, 1, { T_GUARD }, { 2 }, { 2 } },
                         { { "aaaaaa", "aoaoao", "aaaaaa", "oaoaoa", "aaaaaa", "aoaoaa", "aaaaaa", "#G#a##" }, 1, { T_GUARD }, { 2 }, { 2 } } },
    [GRUFT_ROYAL]    = { { { "aaaaaa", "asaasa", "aaaaaa", "####=#", "bbbbbb", "bbsbbb", "bbbbbb", "bHbb##" }, 2, { T_HALL, T_GUARD }, { 2, 4 }, { 1, 1 } },
                         { { "aaaa##", "aaaa##", "aaaa##", "#-#ccc", "bb|ccc", "bb#ccc", "bb#cKc", "bb####" }, 2, { T_HALL, T_STORE, T_GUARD }, { 2, 1, 4 }, { 1, 3, 1 } } ,
                         { { "aaaaaa", "aaffaa", "aaaaaa", "#=####", "bbbbbb", "bsbbsb", "bbbbbb", "##bHb#" }, 2, { T_HALL, T_GUARD }, { 2, 4 }, { 1, 1 } } } };
static void gruft_solve(int k, int s, int x, int y, int z)                 /* what one came for, before a wall in the direction down; without a lock something good */
{
    if (s < 0) { b_box(x, y, z, 0, 0); b_sign(x, y + 1, z, SG_EYE); return; }
    if (gruft_p.heavy) {                                            /* a slab in the floor: whoever steps on it opens the gate, whoever steps off it the way back */
        b_also(gruft_p.seal[s], LK_WALL, 6, 5, gruft_p.z[k]); b_plate(gruft_p.seal[s], x, y, z); b_sign(x, y + 1, z, SG_EYE); return;
    }
    if (gruft_p.what[s] == LK_KEY) { b_key(gruft_p.seal[s], x, y, z); b_sign(x, y + 1, z, SG_EYE); } else if (gruft_p.form == GRUFT_SUNK && z > 6) { b_plate(gruft_p.seal[s], x, y, z); b_sign(x, y + 1, z, SG_EYE); }         /* a button could be reached through the floor of the pit */
    else b_press(gruft_p.seal[s], x, y, z, 2);
}
static void gruft_tomb(int k)
{
    static const char *const NAME[5] = { "Atempause", "Gaenge", "Gruft", "Nester", "Grabwache" }; static const int FIGHT[5] = { 0, 1, 2, 3, 4 }, STOCK_[5] = { 3, 1, 1, 1, 1 };
    const int kind = gruft_p.kind[k], z = gruft_p.z[k], s = gruft_solvedat(k); const GruftPlan *p = &GRUFT_PLANS[kind][gruft_p.var[k]]; const int high = p->high > 1 && !(z == 8 && (gruft_p.basin || gruft_p.form == GRUFT_SUNK)) ? 2 : 1;
    int rm[3] = { 0, 0, 0 }, gx = -1, gy = 0; bool stone = false;
    gruft_quarter(k); if (gruft_turned(k)) b_site(0, 2, 6, 8, 1, false); else b_site(2, 0, 6, 8, 0, false);
    for (int q = 0; q < 3; q++) {
        if (q && !p->task[q]) continue;
        b_beat(NAME[p->fight[q] > 4 ? 4 : p->fight[q]], FIGHT[p->fight[q] > 4 ? 4 : p->fight[q]], STOCK_[p->fight[q] > 4 ? 4 : p->fight[q]]);
        for (int y = 0; y < 8; y++) for (int x = 0; x < 6; x++) {
            const char c = p->row[y][x]; const int own = c == 'b' || c == 'H' ? 1 : c == 'c' || c == 'K' ? 2 : c == '#' || c == '-' || c == '|' || c == '=' || c == 'u' ? -1 : 0;
            if (own == q) rm[q] = b_room(x, y, x, y, z, high, R_PLATE | (rm[q] ? R_ADD : 0));
        }
        if (rm[q]) b_use(rm[q], p->task[q]);
    }
    if (kind == GRUFT_SHAFT) { b_beat("Grabwache", 4, 1); rm[1] = b_room(1, 1, 4, 6, z - 1, 2, R_PLATE); b_use(rm[1], T_GUARD); b_stairs(1, 2, z - 1, 0, 1); b_stairs(4, 5, z - 1, 2, 1); b_put(2, 3, z - 1, 2, P_PIPE); b_put(3, 4, z - 1, 2, P_PIPE); gx = 2; gy = 6; }
    if (kind == GRUFT_POOL) { const int y0 = 1 + gruft_p.var[k]; b_use(b_pool(1, y0, 4, 6, z, gruft_p.pool), T_POOL); b_poolsteps(1, y0 - 1, z, 0); b_poolsteps(4, 7, z, 2); }
    for (int y = 0; y < 8; y++) for (int x = 0; x < 6; x++) {
        const char c = p->row[y][x];
        if (c == '-') b_arch(x, y, z, 2); else if (c == '|') b_arch(x, y, z, 1); else if (c == '=') b_door(x, y, z, 2);
        else if (c == 'o') b_put(x, y, z, high, P_STONE); else if (c == 'l') b_put(x, y, z, 1, P_STONE); else if (c == 's') b_put(x, y, z, 1, P_STATUE); else if (c == 'p') b_put(x, y, z, high, P_PIPE); else if (c == 'f') b_put(x, y, z, high, P_FIELD);
        else if (c == 'G' || c == 'H' || c == 'K') { gx = x; gy = y; }
    }
    b_keep(5, 5, z);
    if (kind == GRUFT_BONES && want.puzzles) { static const int COL[3] = { 2, 3, 1 }; const int x = COL[gruft_p.var[k]], g = b_lock(LK_EGG, x - 1, 3, z, 0), h = b_lock(LK_EGG, x + 1, 3, z, 0); b_plate(g, x, 5, z); b_plate(h, x, 4, z); gruft_p.traps++; }
    if (kind == GRUFT_STONE) {
        b_door(0, 6, z, 2); b_sign(0, 8, z, SG_PUSH);           /* the door keeps the stone in its lane */
        if (gruft_p.heavy && s >= 0) b_crates(gruft_p.seal[s], 0, 7, z, 1, 3);
        else { gruft_solve(k, s, 3, 5, z); stone = true; }             /* then the stone opens the way back */
    } else if (gx >= 0) gruft_solve(k, s, gx, gy, z - (kind == GRUFT_SHAFT));
    /* the way back: a slab that opens from inside, for good. A tomb that holds no solution has been broken open long ago */
    if ((s < 0 && !stone) || (gruft_p.heavy && kind == GRUFT_STONE)) { if (gruft_p.chain != k) b_arch(6, 5, z, 1); }
    else if (s < 0 || !gruft_p.heavy) { const int l = b_lock(gruft_p.var[k] & 1 ? LK_SWITCH : LK_WALL, 6, 5, z, 1); b_extra(l); if (stone) b_crates(l, 0, 7, z, 1, 3); else b_plate(l, 5, 5, z); }
    if (gruft_p.chain == k) { b_shut(0, 0, 5, 7, z); if (gruft_low(kind)) b_shut(0, 0, 5, 7, z - 1); }
    b_end(); b_end();
}

static bool gruft_up(int z, int zt, int x0, int y0, int x1, int y1, bool lift)              /* a way from what is open on level z up to level zt */
{
    int a = 0, b = 0;
    for (int t = 0; t < 4; t++) {                                   /* rather far away than by the other means */
        const bool l = lift != (t > 1); const int X0 = t & 1 ? 1 : x0, Y0 = t & 1 ? 1 : y0, X1 = t & 1 ? 21 : x1, Y1 = t & 1 ? 21 : y1;
        if (l ? s_nlift < 6 && b_findshaft(X0, Y0, X1, Y1, z, zt, CL_LOW, &a, &b, NULL, NULL) : (b_findclimb(X0, Y0, X1, Y1, z, zt, CL_LOW, &a, &b, NULL, NULL) || b_findclimb(X0, Y0, X1, Y1, z, zt, CL_LOW | CL_OPEN, &a, &b, NULL, NULL)))
            return b_join(a, b, z);
    }
    return false;
}
static bool gruft_oldest(void)
{
    if (!gruft_p.old) return true;
    const int z = 2, w = want.size ? 5 : 3, h = 2 + want.size, s = gruft_solvedat(4); const bool turn = gruft_rn(2);
    b_beat("Aelteste Gruft", 4, 2);
    b_site(0, 0, MW, MW, turn, false); b_sym(SYM_180);
    const int r = b_room(11 - w, 11 - h, 11 + w, 11 + h, z, 2, 0); b_use(r, T_GUARD); for (int x = 13 - w; x < 11; x += 3) { b_put(x, 13 - h, z, 2, P_STONE); b_put(x, 9 + h, z, 2, P_STONE); }
    b_fill(11, 11, 11, 11, z, z); b_put(10, 11, z, 1, P_FIELD);
    b_sym(SYM_NONE);
    if (s >= 0 && gruft_p.heavy) { b_plate(gruft_p.seal[s], 11, 11 + h, z); b_sign(11, 12 + h, z, SG_EYE); } else gruft_solve(0, s, 11, 11 + h, z);
    b_end();
    b_beat("Gaenge", 1, 1);
    if (!gruft_up(2, 5, 1, 1, 21, 10, false) || !gruft_up(2, 5, 1, 12, 21, 21, true)) FAIL("kein Weg zur aeltesten Gruft");
    return true;
}

/* ---------------------------------------------------------------- side chambers, in the coordinates of a free rectangle: rows 0 .. h-1, the opening in row h, column o */
static void gruft_chamber(int w, int h, int o, int z, int role)
{
    const int high = b_high(0, 0, w - 1, h - 1, z, 2), look = gruft_rn(4), r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE);
    b_use(r, role == GRUFT_STORE ? T_STORE : role == GRUFT_PEACE ? T_REST : look == 3 && w > 4 && h > 3 ? T_GRAVES : T_NEST);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    if (w >= 5 && h >= 3) {
        if (look == 0) { b_put(1, 1, z, 1, P_STATUE); b_put(w - 2, 1, z, 1, P_STATUE); }
        else if (look == 1) b_fill(2, 1, w - 3, h > 3 ? h - 3 : 1, z, z);          /* a coffin */
        else if (look == 2) b_put(w / 2, 1, z, high, P_FIELD);
    }
}
static void gruft_comb(int o, int h, int z)                         /* a passage with coffin niches, alternately to the left and right; a free strip 3 cells wide, the opening in column o */
{
    const int r = b_way(o, h - 1, o, 0, z, R_PLATE); b_use(r, T_CELLS);
    for (int y = 0; y < h - 1; y += 2) { const int x = o == 0 ? 1 : o == 2 ? 1 : y & 2 ? 2 : 0; b_way(x, y, x == 1 && y & 2 ? 2 - o : x, y, z, R_PLATE | R_ADD); }
}
static void gruft_vault(int o, int z, int n)                        /* four small vaults and the passage between them; a free rectangle of 7 x 6 */
{
    const int r = b_way(o, 5, 3, 5, z, R_PLATE); b_way(3, 4, 3, 0, z, R_PLATE | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 4; q++) { const int x = q & 1 ? 5 : 0, y = q & 2 ? 3 : 0; b_use(b_room(x, y, x + 1, y + 1, z, 1, R_PLATE), (q + n) % 3 == 1 ? T_STORE : T_NEST); b_arch(q & 1 ? 4 : 2, y, z, q & 1 ? 1 : 3); }
}
static bool gruft_link(int z, bool any)                             /* a short passage, straight or with one corner, between two rooms */
{
    static uint8_t dg[MW][MW], rk[MW][MW], st[MW][MW], rm[MW][MW]; int n = 0, b[6] = { 0 };
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int i = b_abs(x, y, z); dg[y][x] = diggable(0, x, y, z); rk[y][x] = rock(0, x, y, z); rm[y][x] = s_rm[i]; st[y][x] = standsat(0, x, y, z) && !(s_fl[i] & F_KEEP) && rm[y][x] && (any || !s_room[rm[y][x]].way); }
    #define CLEAN_(X, Y, e) (dg[Y][X] && rk[(Y) + DX[e]][(X) + DY[e]] && rk[(Y) - DX[e]][(X) - DY[e]])
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (st[y][x]) for (int d = 0; d < 4; d++) {
        int X = x, Y = y;
        for (int k = 1; k < 7; k++) {
            X += DX[d]; Y += DY[d];
            if (X < 1 || Y < 1 || X > 21 || Y > 21) break;
            if (st[Y][X]) { if (k > 3 && rm[Y][X] != rm[y][x] && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k - 1; b[5] = 0; } break; }
            if (!dg[Y][X]) break;
            if (k > 1 && rk[Y + DY[d]][X + DX[d]]) for (int t = 1; t < 4; t += 2) {           /* round the corner */
                const int e = (d + t) & 3; if (!rk[Y - DY[e]][X - DX[e]]) continue;
                int A = X, B = Y;
                for (int m = 1; m < 7; m++) {
                    A += DX[e]; B += DY[e]; if (A < 1 || B < 1 || A > 21 || B > 21) break;
                    if (st[B][A]) { if (m > 2 && rm[B][A] != rm[y][x] && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k; b[4] = e; b[5] = m - 1; } break; }
                    if (!CLEAN_(A, B, e)) break;
                }
            }
            if (!CLEAN_(X, Y, d)) break;
        }
    }
    #undef CLEAN_
    if (!n) return false;
    b_beat("Gaenge", 1, 1);
    const int X = b[0] + b[3] * DX[b[2]], Y = b[1] + b[3] * DY[b[2]]; b_way(b[0] + DX[b[2]], b[1] + DY[b[2]], X, Y, z, R_PLATE);
    if (b[5]) b_way(X + DX[b[4]], Y + DY[b[4]], X + b[5] * DX[b[4]], Y + b[5] * DY[b[4]], z, R_PLATE);
    return true;
}
/* b_spot() with a quick look first whether there is enough rock at all: most of its calls would find nothing */
static struct { bool known; int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; } gruft_rock[3];
static int gruft_count(int s[MW + 1][MW + 1], int x, int y, int w, int h) { return s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x]; }
static bool gruft_free(int c, int z, int w, int h, bool pair, Spot *out)
{
    int (*rk)[MW + 1] = gruft_rock[c].rk, (*dg)[MW + 1] = gruft_rock[c].dg; bool any = false;
    if (!gruft_rock[c].known) {
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + rock(0, x, y, z); dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + diggable(0, x, y, z); }
        gruft_rock[c].known = true;
    }
    for (int turn = 0; turn < 2 && !any; turn++) {
        const int a = turn ? h : w, b = turn ? w : h;
        for (int y = 1; y + b < MW && !any; y++) for (int x = 1; x + a < MW && !any; x++)
            any = gruft_count(dg, x, y, a, b) == a * b && gruft_count(rk, x - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2) && (!pair || (gruft_count(dg, MW - x - a, MW - y - b, a, b) == a * b && gruft_count(rk, MW - x - a - 1, MW - y - b - 1, a + 2, b + 2) == (a + 2) * (b + 2)));
    }
    return any && b_spot(1, 1, 21, 21, z, w, h, out);
}
static void gruft_fill(int share, int aim, int more)                /* side rooms until the map has its size, in pairs as long as there is room for pairs: chambers where there are too many passages, passages where there are too few */
{
    static const int W[9] = { 7, 6, 5, 5, 4, 3, 3, 2, 2 }, H[9] = { 5, 4, 4, 3, 3, 3, 2, 3, 2 }, LZ[3] = { 8, 5, 2 }; int lo, hi, no = 0; b_range(&lo, &hi);
    const int goal = lo + more + (hi - lo) * share / 100, nz = 1 + gruft_p.deep + gruft_p.old; int combs = b_by(3, 6, 9, want.gear) + want.size + (want.gear ? want.size + 2 * (want.size == 2) : 0), links[3]; for (int c = 0; c < 3; c++) links[c] = 3 + want.size;
    static bool full[2][3][16]; memset(full, 0, sizeof full); for (int c = 0; c < 3; c++) gruft_rock[c].known = false;
    int cells = b_cells(), thin = b_narrow();
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        const int c = k % nz, z = LZ[c], room = hi + more - (want.size ? 40 : 55) - cells; bool ok = false; Spot s;
        if ((cells >= goal && thin >= aim) || room < 0) break;
        for (int turn = 0; turn < (gruft_p.deep || thin < 32 || cells < lo + 8 ? 4 : 2) && !ok; turn++) {          /* the only floor below stays even: it may be the largest */
            const bool one = turn > 1; bool *f_ = full[one][c];
            if (!one) b_sym(SYM_180);
            if ((thin < aim + 2) == !(turn & 1)) {
                if (one && links[c] > 0 && (k & 4 || combs < 1) && gruft_link(z, false)) { links[c]--; ok = true; continue; }
                if (!ok && combs > 0) for (int h = 7; h > 3 && !ok; h--) if (!f_[8 + h] && !(f_[8 + h] = !gruft_free(c, z, 3, h, !one, &s))) {
                    const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, h, z, 0); gruft_comb(o, h, z); ok = true; combs -= 2 - one; b_end();
                }
                if (!ok && room > 40 * (2 - one) && !f_[9] && !(f_[9] = !gruft_free(c, z, 7, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, 6, z, 0); gruft_vault(o, z, k); b_end(); ok = true; }
            } else if (thin >= (cells < lo + 20 ? 30 : 32)) for (int f = want.size == 2 ? 0 : 2 + gruft_rn(3); f < 9 && !ok; f++) {
                if (f_[f] || (2 - one) * W[f] * H[f] > room + 20 || (f_[f] = !gruft_free(c, z, W[f], H[f], !one, &s))) continue;
                const int role = k & 1 ? GRUFT_NEST : gruft_pct(65) ? GRUFT_STORE : GRUFT_PEACE, o = b_spotsite(&s);
                b_beat(role == GRUFT_NEST ? "Nester" : "Grabbeigaben", role == GRUFT_NEST ? 3 : 1, role == GRUFT_NEST ? 1 : 2);
                if (cells > 70 * (s_ndoor + 3) && gruft_pct(40)) b_door(o, H[f], z, 0); else b_arch(o, H[f], z, 0);
                gruft_chamber(W[f], H[f], o, z, role); b_end(); ok = true;
            }
            b_sym(SYM_NONE);
        }
        b_sym(SYM_NONE);
        if (!ok && (gruft_p.deep || thin < 32) && thin < 34 && links[c] > 0 && no >= nz && gruft_link(z, true)) { links[c]--; ok = true; }
        if (ok) { cells = b_cells(); thin = b_narrow(); for (int f = 0; f < 3; f++) gruft_rock[f].known = false; for (int q = 9; q < 16; q++) full[0][c][q] = full[1][c][q] = false; }
        no = ok ? 0 : no + 1;
    }
    for (int k = 0; want.size == 2 && k < 6 * nz && b_cells() < goal - 10 && b_narrow() < 41; k++) gruft_link(LZ[k % nz], true);
}
static bool gruft_plain(uint8_t mark[MW][MW], int x, int y, int z)  /* nothing to be seen within three steps of here */
{
    static uint8_t in[MW][MW]; int q[64][3], h = 0, t = 0; memset(in, 0, sizeof in);
    q[t][0] = x; q[t][1] = y; q[t++][2] = 0; in[y][x] = 1;
    while (h < t) {
        const int a = q[h][0], b = q[h][1], n = q[h++][2]; if (mark[b][a]) return false;
        for (int d = 0; d < 4 && n < 3; d++) { const int X = a + DX[d], Y = b + DY[d]; if (X < 1 || Y < 1 || X > 21 || Y > 21 || in[Y][X] || t > 62 || !b_stand(X, Y, z)) continue; in[Y][X] = 1; q[t][0] = X; q[t][1] = Y; q[t++][2] = n + 1; }
    }
    return true;
}
static bool gruft_pierce(int x, int y, int z, int d)                /* a figure in the wall between two spaces: one sees past it, nobody gets past */
{
    const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3; if (X < 2 || Y < 2 || X > 20 || Y > 20 || !diggable(0, X, Y, z) || gruft_fl(X, Y, z) & (F_KEEP | F_FIX)) return false;
    if (!rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z) || !b_solid(X, Y, z - 1) || !standsat(0, X + DX[d], Y + DY[d], z) || wetc(ci(X + DX[d], Y + DY[d], z))) return false;
    b_way(X, Y, X, Y, z, R_PLATE); b_put(X, Y, z, 1, P_STATUE);
    return true;
}
static void gruft_figures(void)                                     /* no passage is bare for long: every few steps a figure stands in a niche */
{
    static uint8_t mark[MW][MW]; int signs = 6; halls();
    for (int z = 1; z <= GROUND; z++) {
        memset(mark, 0, sizeof mark);                               /* 1 = there is something to be seen beside this cell */
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) for (int d = 0; d < 4; d++) { const int j = ci(x + DX[d], y + DY[d], z); if (j >= 0 && (kind(j) == B_SCENERY || kind(j) == B_PIPE || kind(j) >= B_DOOR || (airy(j) && wetc(j)))) mark[y][x] = 1; }
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
            const int i = ci(x, y, z); if (!airy(i) || wetc(i) || !stands(i) || !s_rm[i] || s_hall[i] || (s_fl[i] & (F_FIX | F_SHUT)) || thing_(i) >= 0 || !gruft_plain(mark, x, y, z)) continue;
            const int first = gruft_rn(4); bool done = false;
            for (int k = 0; k < 12 && !done; k++) {
                const int d = (first + k) & 3, X = x + DX[d], Y = y + DY[d];
                if (k < 4 ? !b_niche(x, y, z, d, SG_NONE) : k < 8 ? !gruft_pierce(x, y, z, d) : !signs || !rock(0, X, Y, z) || !b_sign(X, Y, z, SG_WHIRL)) continue;       /* no room for a figure: a sign of the dead on the wall */
                if (k > 7) { mark[y][x] = 1; signs--; break; }
                if (k < 4) b_put(X, Y, z, 1, P_STATUE);
                for (int e = 0; e < 4; e++) mark[Y + DY[e]][X + DX[e]] = 1;
                done = true;
            }
        }
    }
}
static bool gruft_post(int x, int y, int z)                         /* room for a pillar with a way all round it */
{
    if (x < 2 || y < 2 || x > 20 || y > 20 || (gruft_fl(x, y, z) & (F_KEEP | F_FIX | F_TAKEN))) return false;
    #define DRY_(a, b) (b_stand(x + (a), y + (b), z) && !(gruft_c1(x + (a), y + (b), z) & C_WATER))
    return DRY_(0, 0) && DRY_(1, 0) && DRY_(-1, 0) && DRY_(0, 1) && DRY_(0, -1) && ((DRY_(1, 1) && DRY_(-1, -1)) || (DRY_(-1, 1) && DRY_(1, -1)));
    #undef DRY_
}
static void gruft_columns(void)                                     /* four pillars in rows somewhere: in the court, else in a hall below; as pairs that mirror each other if there is room for that */
{
    static const int LZ[4] = { GROUND, 8, 5, 2 }; Figures F;
  for (int again = 0; again < 3; again++) {
    b_figures(&F); if (F.pillars >= 4) return;
    for (int c = 0, set = 0; c < 4; c++) for (int even = 1; even >= 0; even--) for (int pass = 0; pass < 2 - even; pass++) {
        const int z = LZ[c]; int n = 0, bx = 0, by = 0, bt = 0, bd = 0; if (!pass) set = 0;
        for (int d = 0; d < 2; d++) for (int x = 2; x < 21; x++) for (int y = 2; y < 21; y++) if (gruft_post(x, y, z)) for (int t = 2; t < 6; t++) {
            const int X = x + t * d, Y = y + t * !d; if (!gruft_post(X, Y, z)) continue;
            if (even && (!gruft_post(22 - x, 22 - y, z) || !gruft_post(22 - X, 22 - Y, z) || abs(2 * x - 22) + abs(2 * y - 22) < 4 || abs(2 * X - 22) + abs(2 * Y - 22) < 4)) continue;
            if (lot(&n)) { bx = x; by = y; bt = t; bd = d; }
        }
        if (!n) continue;
        if (even) b_sym(SYM_180);
        b_put(bx, by, z, 1, P_STATUE); b_put(bx + bt * bd, by + bt * !bd, z, 1, P_STATUE); b_sym(SYM_NONE);
        set += even ? 2 : 1; if (set > 1 || F.pillars > 1) { c = 9; even = 0; break; }
    }
  }
}
static bool gruft_build(void)
{
    static const int PAIR[5][2] = { { 4, 7 }, { 18, 7 }, { 10, 19 }, { 4, 6 }, { 10, 2 } };
    gruft_plan();
    const int p = gruft_rn(5); b_family(PAIR[p][0], PAIR[p][1]);
    gruft_court();
    gruft_doors();
    gruft_hub(0); if (gruft_p.deep) gruft_hub(1);
    if (!gruft_house()) FAIL("Aufzug ohne Anschluss");
    gruft_front();
    if (!gruft_basins() || !gruft_roofs()) return false;
    for (int k = 0; k < 4; k++) gruft_tomb(k);
    if (!gruft_oldest()) return false;
    b_beat("Gaenge", 1, 1);
    if (gruft_p.deep && gruft_p.alll && !gruft_up(5, 8, 1, 1, 21, 21, true)) FAIL("kein Weg aus der Tiefe");
    if (gruft_p.deep && !gruft_p.alll && gruft_p.lift[gruft_five()]) gruft_up(5, 8, 1, 1, 21, 21, false);
    b_save(0);
    for (int k = 0; k < 3; k++) { gruft_graves(); if (b_hall() >= (want.size ? 84 : 47)) break; b_undo(0); gruft_p.dress = k ? GRUFT_YARD : GRUFT_AVENUE; }
    b_start(11, 20, 12, 21, GROUND, 0);
    const int share = 15 + gruft_rn(30); const int thin = want.size == 2 ? 33 : want.size ? 34 : 36; int aim = thin, more = 0, lo, hi; b_range(&lo, &hi);
    for (int t = 0; t < 3; t++) {                                   /* what is really reached is less than what has been dug, and some of it is wider than it looks */
        gruft_fill(share, aim, more); if (t > 1) break;
        Figures F; b_figures(&F); if (F.narrow > 31 && F.cells >= lo + 5) break;
        aim = b_narrow() + 34 - F.narrow; more = b_cells() - F.cells; if (aim < thin - 1) aim = thin - 1;
    }
    b_niches(5, SG_NONE);
    gruft_figures();
    gruft_columns();
    return b_ok();
}
