/* The fortress: a great tower in a walled court. The axis of the place is x = 11, one arrives in the south and looks north at the tower.
 *
 * THE MISSION   one stands inside the walls of a court, the gate behind is shut; ahead rises the tower with its gate. The gates are shut one behind the other: what is opened below the court
 *               or on the walls opens them one by one, and every way back leads out into the court again, where one sees the next gate standing open. The wings, each with a gate of its own in
 *               the walls: stairs in the thickness of the wall lead to the first floor, a lift opposite one floor deeper when both hold something; ring round the cores, cell block, cistern
 *               or armoury, barracks. The wall-walk: up through a gate, along the battlements to the far end beside the tower, back with a jump into the court. In the tower: guards behind
 *               the first gate (two more wake up when somebody comes to the next one), a pause with supplies, the exit.
 * WHAT CHANGES  the court (size, corner towers, what stands in it, what one walks on; one arrives on the ground, in a gatehouse or up on a platform), the tower (free in the court or grown
 *               into the back wall, slim or broad, seven faces), what lies before it (nothing; a cross wall of stone, of light or with towers, outer and inner bailey; a ditch, dry or wet,
 *               with a broken bridge), where the exit is (in the heart of the tower, the same up a broad stair, on a balcony above the gate, in the outer wall so that the tower holds what
 *               opens it), whether one can walk on the walls, one to three floors below in any order and place with three forms each, which wing opens which gate.
 * HOW           festung_plan() rolls everything; walls, outwork, tower, gates, walk, court; the floors; stairs and lifts between them; the solutions; then side rooms in pairs, cells and
 *               passages until size and narrow ways are right. */

enum { FESTUNG_NONE, FESTUNG_CROSS, FESTUNG_DITCH };                                    /* what lies before the tower */
enum { FESTUNG_HEART, FESTUNG_BALCONY, FESTUNG_OUTER };                                 /* where the exit is */
enum { FESTUNG_RIBS, FESTUNG_STEPS, FESTUNG_OCTO, FESTUNG_HORNS, FESTUNG_SLIT, FESTUNG_TWIN, FESTUNG_CROWN };       /* faces of the tower */
enum { FESTUNG_MASTS, FESTUNG_POOLS, FESTUNG_BLOCKS, FESTUNG_CARGO, FESTUNG_ROOFS, FESTUNG_PADS };         /* what stands in the court */
enum { FESTUNG_CORES, FESTUNG_CELLS, FESTUNG_CISTERN, FESTUNG_BARRACKS };               /* plans of a floor below */
enum { FESTUNG_STORE, FESTUNG_NEST, FESTUNG_PEACE, FESTUNG_SEAL };                      /* what a chamber is for */
typedef struct { int x, y, z, d, room; bool set, used; } FestungGoal;                   /* a place where something can be solved: one stands at x, y and looks to d */
static struct {
    int cw, x0, x1, c0, c1;         /* the court: half its width, its columns and rows */
    int kw, k0, k1, top, face;      /* the tower: half its width, its rows, its highest level */
    int kz, hd, ih;                 /* the level of its gate, the depth and half the width of the hall behind it */
    int work, b, dw, zd;            /* what lies before it: the row of the cross wall, the width of the ditch and its level */
    int mode, dress, notch; int screen; bool free, walk, house, front, high, sand;       /* free: a lane all round the tower; house: one arrives in a gatehouse; front: a single gate stands in the face, not behind the hall; high: one arrives on a platform and looks down into the court; sand: what the ground is like; screen: the look of the cross wall */
    int nseal, kg, seal[4], what[4], first, at[3];                 /* the locks, the outermost first; kg: how many of them stand in the tower, the first of these; at: the floor where each is opened, 3 = on the walls, -1 = a chamber somewhere */
    int nfl, fl[3], plan[3], form[3], row[3]; bool low[3], flip[3], tile[3];
    FestungGoal goal[5];            /* one for every floor, one on the walls, one in the tower */
    int nfoot, foot[8][3];          /* the lower ends of stairs and lifts: they want to be connected */
    int gy, lifts; bool lane, deep;    /* the row of the gates in the side walls; the side of the one with the lift; a crate has been pushed; the lift goes one floor deeper */
    int drown;                      /* this floor stands under water, counted from 1 */
    int pond;                       /* quarters of water in the basins of the court, 0 = none */
} festung_p;

static int festung_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int festung_span(int a, int b) { return b <= a ? a : a + festung_rn(b - a + 1); }
static bool festung_pct(int p) { return !want.safe && b_pct(p); }
static int festung_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- the plan */
static int festung_used(void)
{
    int n = 1 + festung_p.nfl + (festung_p.walk || festung_p.high || festung_p.kz > GROUND || festung_p.mode == FESTUNG_BALCONY) + (festung_p.kz > GROUND || festung_p.high) + 2 * (festung_p.work == FESTUNG_DITCH) + (festung_p.pond > 0);          /* broad stairs count as a level of their own */
    for (int f = 0; f < festung_p.nfl; f++) n += festung_p.low[f];
    return n;
}
static void festung_rows(void)                                      /* the locks in the tower decide how deep it is, then everything finds its row */
{
    const int size = want.size, kg = festung_p.kg;
    festung_p.hd = 3 + (size && kg < 3 ? festung_rn(2) : 0);
    int deep = 1 + festung_p.hd + (kg > 1 ? 1 : !festung_p.front) + (kg > 2 ? 2 : 0) + 2;
    if (festung_p.mode == FESTUNG_OUTER) deep = 1 + festung_p.hd + (kg > 1 ? 3 : 0) + 1;
    if (festung_p.mode == FESTUNG_BALCONY) { festung_p.hd = 3 + festung_rn(2); deep = festung_p.hd + 3; }
    if (deep < 6) { festung_p.hd += 6 - deep; deep = 6; }
    festung_p.c1 = 20; festung_p.c0 = 2;
    const int most = festung_p.kz > GROUND || festung_p.work == FESTUNG_CROSS ? 8 : 9;           /* the last row of the tower: one has to see it from far enough */
    const int far = most + (festung_p.free && festung_p.kz == GROUND && festung_p.work == FESTUNG_NONE);
    if (festung_p.free && 3 + deep - 1 > far) festung_p.free = false;
    if (festung_p.mode == FESTUNG_OUTER) festung_p.free = false;
    festung_p.k1 = festung_p.free ? festung_span(3 + deep - 1, far) : festung_span(deep > 6 ? deep : 6, most);
    if (festung_p.k1 < deep) festung_p.k1 = deep;
    festung_p.k0 = festung_p.k1 - deep + 1;
    if (festung_p.free && festung_p.k0 > 5) festung_p.c0 = festung_p.k0 - 2 - festung_rn(2);
    if (!festung_p.free) {                                          /* how far it stands out of the back wall */
        const int out = festung_p.mode == FESTUNG_OUTER ? 1 + festung_rn(2) : 1 + festung_rn(festung_p.k1 - 2);
        festung_p.c0 = festung_lim(festung_p.k1 + 1 - out, 3, festung_p.k1);
        if (festung_p.work == FESTUNG_DITCH && festung_p.c0 > festung_p.k1 - 2) festung_p.c0 = festung_p.k1 - 2 < 3 ? 3 : festung_p.k1 - 2;
        if (festung_p.k0 > festung_p.c0 - 1) festung_p.k0 = festung_p.c0 - 1;
    }
    festung_p.b = festung_p.k1 + 3 + festung_rn(2); if (festung_p.b > 12) festung_p.b = 12;
    festung_p.dw = 2 + (size > 0 && festung_p.cw - festung_p.kw > 3 && festung_rn(2));
}
static void festung_plan(void)
{
    memset(&festung_p, 0, sizeof festung_p);
    const int size = want.size, lev = want.levels, wet = want.water; const bool tight = !size && lev == 2;           /* many levels, few cells */
    festung_p.nseal = b_by(1, 2, 3, want.puzzles); if (festung_p.nseal == 1 && size && (size == 2 || festung_pct(50))) festung_p.nseal = 2;
    const int before = festung_rn(20); festung_p.work = before < 8 ? FESTUNG_NONE : before < 14 ? FESTUNG_CROSS : FESTUNG_DITCH; festung_p.mode = festung_rn(3);
    if (festung_p.nseal < 2 || (festung_p.work == FESTUNG_CROSS && festung_p.mode == FESTUNG_BALCONY)) festung_p.mode = festung_p.nseal > 1 && festung_rn(2) ? FESTUNG_OUTER : FESTUNG_HEART;
    if (festung_p.work == FESTUNG_DITCH && !lev) festung_p.work = festung_rn(3) == 0;
    if (size == 2 && festung_p.nseal == 2 && festung_p.mode == FESTUNG_OUTER) festung_p.mode = FESTUNG_HEART;          /* on a large map two of them are below or on the walls */
    festung_p.free = !tight && festung_pct(55); festung_p.face = festung_rn(7); festung_p.dress = festung_rn(6); festung_p.house = festung_pct(40); festung_p.front = festung_pct(50);
    festung_p.cw = b_by(6, 7, 8, size) + (size < 2 && !tight ? festung_rn(2) : 0); festung_p.kw = 3 + (size ? festung_rn(2) : 0);
    if (festung_p.mode == FESTUNG_BALCONY) { festung_p.kw = 4; static const int F[5] = { FESTUNG_STEPS, FESTUNG_OCTO, FESTUNG_HORNS, FESTUNG_SLIT, FESTUNG_CROWN }; festung_p.face = F[festung_rn(5)]; }
    if (festung_p.cw < festung_p.kw + 3) festung_p.cw = festung_p.kw + 3;
    if (festung_p.work == FESTUNG_DITCH && festung_p.cw < festung_p.kw + 4) festung_p.cw = festung_p.kw + 4;
    festung_p.notch = festung_rn(3); festung_p.top = 15 + festung_rn(2); if (festung_p.mode == FESTUNG_BALCONY || festung_p.face == FESTUNG_CROWN || festung_p.work == FESTUNG_CROSS) festung_p.top = 16;
    /* what is outside the tower: the broken bridge always, the gate of the cross wall if there are two locks */
    const bool outer = festung_p.work == FESTUNG_DITCH || (festung_p.work == FESTUNG_CROSS && festung_p.nseal > 1);
    festung_p.first = outer; festung_p.kg = festung_p.nseal - outer - (festung_p.mode == FESTUNG_OUTER);
    if (festung_p.mode == FESTUNG_BALCONY && festung_p.kg > 2) { festung_p.mode = FESTUNG_HEART; festung_p.kw = 3 + festung_rn(2); }
    festung_p.kz = festung_p.mode != FESTUNG_BALCONY && festung_p.work == FESTUNG_NONE && festung_pct(lev ? 40 : 15) && !(festung_p.kg > 2) ? GROUND + 2 : GROUND;
    festung_p.ih = festung_p.kw - 1;
    festung_rows();
    festung_p.x0 = 11 - festung_p.cw; festung_p.x1 = 11 + festung_p.cw;
    festung_p.high = (lev ? lev > (festung_p.work == FESTUNG_DITCH) : size < 2 && !wet && festung_p.nseal - (festung_p.mode == FESTUNG_OUTER) > 1) && festung_pct(45); festung_p.screen = festung_rn(3); if (festung_p.high && festung_p.b > 11) festung_p.b = 11; festung_p.sand = festung_rn(2); if (festung_p.high || (festung_p.mode == FESTUNG_OUTER && festung_p.work)) festung_p.house = false;
    /* the levels */
    const int least = b_by(3, 5, 7, lev), most = b_by(4, 6, 9, lev); int more[6] = { 0, 1, 2, 3, 4, 5 }, sunk = 0;
    festung_p.zd = 9;
    if (size == 2 && !lev) { festung_p.kz = GROUND; if (festung_p.mode == FESTUNG_BALCONY) festung_p.mode = FESTUNG_HEART; }
    festung_p.walk = lev || size ? !want.safe && b_rn(100) < (tight ? 40 : 88) : festung_pct(50);
    const bool single = festung_p.nseal - (festung_p.mode == FESTUNG_OUTER) < 2;
    const int basin = wet == 2 && festung_p.work != FESTUNG_DITCH; if (basin && !lev && size) festung_p.walk = false;           /* deep water needs a level of its own: on a flooded floor nobody would wait */
    if (single && !lev && !size) festung_p.walk = false;            /* rather down two floors for the only one */
    festung_p.nfl = festung_lim(b_by(1 + (size > 0 || single), 2, 3, lev) + (size == 2), 1, festung_lim(most - festung_used() - basin, 1, 3));
    if (festung_p.work == FESTUNG_DITCH && want.puzzles && festung_p.nfl < 2) festung_p.nfl = 2;
    for (int f = 0; f < 3; f++) festung_p.fl[f] = festung_p.work == FESTUNG_DITCH ? (f == 0 ? 7 : f == 1 ? 4 : 2) : 8 - 3 * f;
    if (!want.safe) b_mix(more, 6);
    int plan[4] = { FESTUNG_CORES, FESTUNG_CELLS, FESTUNG_CISTERN, FESTUNG_BARRACKS }; if (!want.safe) b_mix(plan, 4);
    if (wet && festung_p.work != FESTUNG_DITCH) {                   /* somewhere there has to be water: in the court or below, in a basin */
        const int where = festung_rn(3 - basin);
        if (festung_used() < most && festung_p.work == FESTUNG_NONE && where == 1) festung_p.pond = wet * 2; else if (festung_used() < most && where != 2) sunk = 1; else festung_p.drown = festung_p.nfl;
    }
    const int deepest = festung_p.work == FESTUNG_DITCH || festung_p.nfl - (festung_p.drown > 0) < 2 ? 1 : 2;         /* so many floors can have a basin */
    for (int k = 0; k < 12; k++) {
        const int used = festung_used() + sunk;
        if (used >= most || (used >= least && (k >= 6 || !festung_pct(45)))) continue;
        switch (more[k % 6]) {
        case 0: case 1: festung_p.walk = true; break;
        case 2: if (wet && festung_p.work == FESTUNG_NONE) festung_p.pond = wet * 2; break;
        default: if (sunk < deepest) sunk++;
        }
    }
    /* cores and cistern can lie lower than the floor they belong to */
    int two[2] = { FESTUNG_CISTERN, FESTUNG_CORES }; if (!wet || festung_p.pond || festung_p.work == FESTUNG_DITCH) { if (festung_rn(2)) { two[0] = FESTUNG_CORES; two[1] = FESTUNG_CISTERN; } }
    int may[3], nm = 0; for (int f = 0; f < festung_p.nfl; f++) if (!(festung_p.work == FESTUNG_DITCH && f) && (f != festung_p.drown - 1 || festung_p.nfl < 2)) may[nm++] = f;
    if (!want.safe && nm > 1) b_mix(may, nm);
    for (int q = 0; q < sunk && q < nm; q++) {
        int from = 0; for (int k = 0; k < 4; k++) if (plan[k] == two[q]) from = k;
        const int f = may[q]; if (q && from == may[0]) break;
        plan[from] = plan[f]; plan[f] = two[q]; festung_p.low[f] = true;
    }
    if (festung_p.pond) festung_p.dress = FESTUNG_POOLS; else if (festung_p.dress == FESTUNG_POOLS) festung_p.dress = festung_rn(2) ? FESTUNG_MASTS : FESTUNG_PADS;
    if (festung_p.work == FESTUNG_DITCH && festung_p.dress == FESTUNG_CARGO) festung_p.dress = FESTUNG_BLOCKS;
    if (festung_p.kz > GROUND && festung_p.house) festung_p.house = false;
    int rows[3] = { 7 + festung_rn(3), 13 + festung_rn(3), 10 + festung_rn(3) }; if (!want.safe) b_mix(rows, 3);
    for (int f = 0; f < 3; f++) festung_p.row[f] = rows[f];         /* no hall lies right above another one */
    for (int f = 0; f < festung_p.nfl; f++) {                       /* a cistern needs a floor that has a basin, and the other way round */
        festung_p.plan[f] = plan[f]; festung_p.form[f] = festung_rn(3); festung_p.flip[f] = festung_rn(2); festung_p.tile[f] = festung_rn(2);
    }
    /* the locks */
    int kind[3] = { LK_FIELD, LK_KEY, LK_SWITCH }; if (!want.safe) b_mix(kind, 3);          /* never a wall: one is to see from afar that this is a gate */
    for (int s = 0; s < festung_p.nseal; s++) festung_p.what[s] = kind[s];
    if (festung_p.kg > 1) for (int s = 0, f = festung_p.first; s < 3; s++) if (kind[s] == LK_FIELD) { festung_p.what[s] = kind[f]; festung_p.what[f] = LK_FIELD; }         /* through the first gate of the tower one sees the next */
    if (festung_p.work == FESTUNG_DITCH) festung_p.what[0] = LK_FLOOR;
    /* where they are opened: the deepest floor always has one, so that nobody goes down for nothing; with two on different floors every gate in the walls leads to a wing of its own */
    const int n = festung_p.nseal - (festung_p.mode == FESTUNG_OUTER), last = festung_p.nfl - 1; int *w = festung_p.at;
    const bool up = festung_p.walk && !(festung_p.work == FESTUNG_CROSS && festung_p.first && n < 2); w[0] = last; w[1] = w[2] = -1;
    if (n > 1) w[1] = last && !(up && festung_pct(40)) ? 0 : up ? 3 : -1;
    if (n > 2) w[2] = last > 1 && (w[1] == 3 || festung_pct(50)) ? 1 : last && w[1] == 3 ? 0 : up && w[1] != 3 ? 3 : last > 1 ? 1 : -1;
    festung_p.deep = last && (w[1] == 0 || w[2] == 0);
    if (n > 1 && festung_pct(50)) { const int t = w[0]; w[0] = w[1]; w[1] = t; }
    if (festung_p.work == FESTUNG_CROSS && festung_p.first && w[0] == 3) { w[0] = w[1]; w[1] = 3; }        /* the way up to the walls lies behind the first gate */
    festung_p.gy = festung_p.work == FESTUNG_CROSS ? festung_p.b + 2 + festung_rn(2) : festung_span(festung_p.k1 + 2 > 12 ? festung_p.k1 + 2 : 12, festung_p.pond ? 12 : festung_p.high ? 13 : 16);
    if (festung_p.pond) festung_p.house = false;
}

/* ---------------------------------------------------------------- walls and court */
static void festung_walls(void)
{
    const int x0 = festung_p.x0, x1 = festung_p.x1, c0 = festung_p.c0, c1 = festung_p.c1, z = GROUND, T = festung_p.walk ? 13 : 12 + (festung_p.cw < 8);
    b_fill(0, 0, 22, 22, z, T);
    b_beat("Hof", 2, 1);
    b_clear(x0, c0, x1, c1, z, 18);
    b_use(b_room(x0, c0, x1, c1, z, 1, R_SKY), T_HALL);
    b_beat("Ankunft", 0, 1);
    b_use(b_room(x0, c1 - 3, x1, c1, z, 1, R_SKY), T_NONE);
    /* battlements */
    for (int k = 0; k < 23; k += 2) { b_fill(k, 0, k, 0, T + 1, T + 1); b_fill(k, 22, k, 22, T + 1, T + 1); b_fill(0, k, 0, k, T + 1, T + 1); b_fill(22, k, 22, k, T + 1, T + 1); }
    b_sym(SYM_X);
    /* towers in the corners of the court */
    const int n = festung_p.notch;
    if (n) { b_fill(x0, c1 - n + 1, x0 + n - 1, c1, z, T + 1); if (festung_p.free) b_fill(x0, c0, x0 + n - 1, c0 + n - 1, z, T + 1); b_put(x0 + n - 1, c1 - n + 1, T + 2, 2, P_PIPE); }
    if (festung_p.house) {                                          /* the gatehouse: two blocks, a beam over the way out of it */
        const int q = c1 - 2; b_fill(x0, q, 8, c1, z, T + 1); b_fill(9, q - 1, 11, q - 1, 13, 13); b_fill(8, q - 1, 8, q - 1, z, T + 1); b_put(8, q - 1, T + 2, 2, P_PIPE); b_sign(8, q - 1, z, SG_WARN);
    }
    b_sym(SYM_NONE);
    /* the way to the gate */
    if (festung_p.sand) { b_floor(x0, c0, 9, c1, z); b_floor(13, c0, x1, c1, z); } else b_floor(10, festung_p.k1 + 1, 12, c1, z);
    if (festung_p.high) {                                           /* a platform before the gate one has come through, a broad stair down */
        const int q = c1 - 2; b_fill(8, q, 14, c1, z, 12); b_fill(8, c1, 14, c1, 13, 13); b_put(8, c1, 14, 2, P_PIPE); b_put(14, c1, 14, 2, P_PIPE);
        b_use(b_room(8, q, 14, c1 - 1, 13, 1, R_SKY | R_PLATE), T_NONE); b_keep(9, q, 13); b_keep(13, q, 13); b_keep(9, q + 1, 13); b_keep(13, q + 1, 13);
        b_steps(10, q - 4, 12, q - 4, z, 2, 2);
    }
    for (int y = festung_p.k1 + 1; y <= c1; y++) b_keep(11, y, z);
    if (!festung_p.high) for (int y = c1 - 3; y <= c1; y++) for (int x = 9; x < 14; x++) b_keep(x, y, z);
}

/* ---------------------------------------------------------------- the tower */
static void festung_body(void)
{
    const int kw = festung_p.kw, k0 = festung_p.k0, k1 = festung_p.k1, z = GROUND, t = festung_p.top, l = 11 - kw; const bool open = festung_p.free;
    b_fill(l, k0, 11 + kw, k1, z, t);
    b_sym(SYM_X);
    switch (festung_p.face) {
    case FESTUNG_RIBS:                                              /* buttresses, a crown that stands out */
        for (int x = l; x < 10 && festung_p.work != FESTUNG_DITCH; x += 2) b_fill(x, k1 + 1, x, k1 + 1, z, t - 2);
        b_fill(l, k1 + 1, 11, k1 + 1, t, t); b_put(l, k1, t + 1, 1, P_PIPE);
        break;
    case FESTUNG_STEPS:                                             /* two steps back */
        b_clear(l, k0, l, k1, t - 1, t); b_clear(l, k1, 11, k1, t - 1, t); if (open) b_clear(l, k0, 11, k0, t - 1, t);
        b_fill(l + 2, k0 + 2, 11, k1 - 2, t + 1, t + 1); b_put(l, k1, t - 1, 2, P_PIPE);
        break;
    case FESTUNG_OCTO:                                              /* the corners cut off, a glowing band below the top */
        b_clear(l, k1, l, k1, z, t); if (open) b_clear(l, k0, l, k0, z, t);
        for (int x = l + 1; x <= 11; x++) { b_clear(x, k1, x, k1, t - 1, t - 1); b_put(x, k1, t - 1, 1, P_FIELD); }
        break;
    case FESTUNG_HORNS:                                             /* turrets at the corners, higher than the tower itself */
        b_fill(l - 1, k1 - 1, l, k1 + 1, z, t + 1); if (open) b_fill(l - 1, k0, l, k0 + 1, z, t + 1);
        b_clear(l + 1, k0, 11, k1, t, t); b_put(l, k1, t + 2, 1, P_PIPE);
        break;
    case FESTUNG_SLIT:                                              /* a slit of light from the gate up to the top */
        for (int q = z + (festung_p.kz > z ? 5 : 3); q <= t; q++) { b_clear(11, k1, 11, k1, q, q); b_put(11, k1, q, 1, P_FIELD); }
        if (festung_p.mode != FESTUNG_BALCONY) b_put(9, k1 + 1, z, t - z - 1, P_PIPE);
        break;
    case FESTUNG_TWIN:                                              /* two towers, the gate between them lies back */
        b_fill(l, k1 + 1, 9, k1 + 1, z, t); b_clear(10, k0, 11, k1, t - 1, t); b_put(l + 1, k1, t + 1, 2, P_PIPE);
        break;
    default:                                                        /* a wide head on a slim neck */
        b_fill(l - 1, k0, 11, k1 + 1, t - 1, t); for (int x = l - 1; x < 11; x += 2) b_fill(x, k1 + 1, x, k1 + 1, t + 1, t + 1); b_put(l, k1 + 1, z, 2, P_PIPE);
    }
    for (int q = z + 4 + (festung_p.kz > z); q < t - 1; q += 2) { b_clear(9, k1, 9, k1, q, q); b_put(9, k1, q, 1, P_FIELD); }          /* lit windows */
    b_sym(SYM_NONE);
    if (t < 17) { const int y = (k0 + k1) / 2; b_put(11, y, t + (festung_p.face == FESTUNG_STEPS ? 2 : festung_p.face == FESTUNG_HORNS ? 0 : festung_p.face == FESTUNG_TWIN ? -1 : 1), 2, P_PIPE); }
}
static void festung_solve(int s, int x, int y, int z, int d)        /* the key on the ground, or a button before the nose of whoever stands there */
{
    if (festung_p.what[s] == LK_KEY) b_key(festung_p.seal[s], x, y, z); else b_press(festung_p.seal[s], x, y, z, d);
}
static void festung_gate(int s, int x, int y, int z, int d, int sign) { festung_p.seal[s] = b_lock(festung_p.what[s], x, y, z, d); b_beside(x, y, z, d, sign); }
static void festung_heart(void)                                     /* the way through the tower: gate, hall, gate, a room to rest, gate, exit */
{
    const int z = festung_p.kz, ih = festung_p.ih, kg = festung_p.kg; int y = festung_p.k1, s = festung_p.first; const bool goal = festung_p.mode == FESTUNG_OUTER, front = kg > 1 || (kg == 1 && (festung_p.front || goal));
    if (z > GROUND) {                                               /* a stair as wide as the gate */
        b_sym(SYM_X); b_fill(11 - festung_p.kw, y + 1, 11, y + 1, GROUND, z - 1); b_room(11 - festung_p.kw, y + 1, 11, y + 1, z, 1, R_SKY | R_PLATE); b_steps(10, y + 5, 11, y + 5, GROUND, 0, 2); b_sym(SYM_NONE);
        b_fill(11 - festung_p.kw, y + 1, 11 - festung_p.kw, y + 1, z, z); b_fill(11 + festung_p.kw, y + 1, 11 + festung_p.kw, y + 1, z, z);
    }
    if (front) festung_gate(s++, 11, y, z, 0, goal ? SG_LOCK : SG_EXIT); else { b_arch(11, y, z, 0); b_beside(11, y, z, 0, goal ? SG_WARN : SG_EXIT); }
    const bool calm = front && kg == 1 && !goal;                    /* the only gate is open: then there is nobody left but supplies */
    b_beat(calm ? "Atempause" : "Torhalle", calm ? 0 : 4, calm ? 3 : 1);
    const int r = b_room(11 - ih, y - festung_p.hd, 11 + ih, y - 1, z, 2, R_PLATE); b_use(r, calm ? T_REST : goal && kg < 2 ? T_GUARD : T_HALL);
    b_sym(SYM_X); b_put(11 - ih, y - 1, z, 2, P_PIPE); if (festung_p.hd > 3 || ih > 2) b_put(11 - ih, y - festung_p.hd, z, 2, P_PIPE); b_sym(SYM_NONE);
    y -= festung_p.hd + 1;
    if (kg > 1) {                                                   /* two that sleep by the gate wake up when somebody comes to the next one */
        b_sym(SYM_X); const int g = b_lock(LK_EGG, 11 - ih, festung_p.k1 - 2, z, 0); b_sym(SYM_NONE); b_plate(g, 11, y + 1, z);
    }
    if (kg > 2 || (goal && kg > 1)) {
        festung_gate(s++, 11, y, z, 0, SG_LOCK);
        b_beat("Atempause", 0, 3); b_use(b_room(11 - ih, y - 1, 11 + ih, y - 1, z, 1, R_PLATE), T_REST);
        y -= 2;
    }
    if (goal) { festung_p.goal[4] = (FestungGoal){ 11, y + 1, z, 0, r, true, false }; return; }
    if (s < festung_p.first + kg) festung_gate(s++, 11, y--, z, 0, SG_EXIT);
    b_exit(11, y, z, 2);
}
static void festung_balcony(void)                                   /* the exit shines above the gate; one comes to it through the hall, up a stair and out on the balcony */
{
    const int k0 = festung_p.k0, k1 = festung_p.k1, z = GROUND, kg = festung_p.kg, side = festung_rn(2); int s = festung_p.first;
    if (kg) festung_gate(s++, 11, k1, z, 0, SG_LOCK); else { b_arch(11, k1, z, 0); b_beside(11, k1, z, 0, SG_WARN); }
    b_site(0, 0, MW, MW, 0, side);
    b_beat("Torhalle", 4, 1); b_use(b_room(8, k0 + 2, 14, k1 - 1, z, 1, R_PLATE), T_HALL);
    b_beat("Atempause", 0, 3); b_use(b_room(8, k0 + 2, 14, k1 - 2, z + 2, 1, R_PLATE), T_REST); b_way(8, k1 - 1, 8, k1 - 1, z + 2, R_PLATE);
    b_way(8, k0 + 1, 8, k0 + 1, z, R_PLATE); b_way(13, k0 + 1, 14, k0 + 1, z + 2, R_PLATE);
    b_stairs(9, k0 + 1, z, 1, 2);
    /* the balcony */
    b_floor(7, k1 + 1, 15, k1 + 1, z + 2); b_room(8, k1 + 1, 14, k1 + 1, z + 2, 1, R_SKY | R_PLATE);
    b_end();
    b_exit(11, k1, z + 2, 2);
    const int dx = side ? 14 : 8;
    if (kg > 1) festung_gate(s++, dx, k1, z + 2, 2, SG_NONE); else b_arch(dx, k1, z + 2, 2);
}
static void festung_outergate(void)                                 /* the gate to the outside; what opens it lies in the tower */
{
    if (festung_p.mode != FESTUNG_OUTER) return;
    const int s = festung_p.nseal - 1; b_site(0, 0, MW, MW, 0, festung_rn(2) != 0);
    if (festung_p.work == FESTUNG_NONE) {
        const int y = festung_p.c0 - 1, x = festung_lim(11 + festung_p.kw + 2, 1, festung_p.x1 - 1);
        b_exit(x, y - 1, GROUND, 2); festung_gate(s, x, y, GROUND, 0, SG_EXIT); b_floor(x, y + 1, x, y + 3, GROUND);
    } else {                                                        /* nobody would see it behind a cross wall or a ditch: then it is close to where one arrives, in the side wall */
        const int x = festung_p.x1 + (festung_p.x1 < 19), y = festung_p.c1 - 2; if (x < 20 && x == festung_p.x1) b_fill(x, y - 1, x, y + 1, GROUND, 13);
        b_exit(x + 1, y, GROUND, 3); festung_gate(s, x, y, GROUND, 1, SG_EXIT); b_floor(x - 3, y, x - 1, y, GROUND);
    }
    b_end();
    const FestungGoal g = festung_p.goal[4]; festung_solve(s, g.x, g.y, g.z, g.d);
}
static void festung_outwork(void)                                   /* a cross wall, or a ditch and its bridge */
{
    const int z = GROUND, k0 = festung_p.k0, k1 = festung_p.k1, kw = festung_p.kw, dw = festung_p.dw, zd = festung_p.zd;
    if (festung_p.work == FESTUNG_CROSS) {
        const int b = festung_p.b; b_fill(festung_p.x0, b, festung_p.x1, b, z, 12);
        b_sym(SYM_X);
        if (festung_p.screen == 1) for (int x = festung_p.x0; x < 9; x++) if ((x - festung_p.x0) % 3) { b_clear(x, b, x, b, z, 12); b_put(x, b, z, 2, P_FIELD); }          /* glowing panels between posts: one sees the inner bailey */
        if (festung_p.screen == 2) b_fill(8, b - 1, 9, b, z, 14); else for (int x = festung_p.x0 + 1 + (festung_p.screen == 1); x < 9; x += 2 + (festung_p.screen == 1)) b_fill(x, b, x, b, 13, 13);         /* two towers beside the gate, or battlements */
        b_fill(9, b, 9, b, 13, 13); b_put(9, b + 1, z, 3, P_PIPE);
        b_sym(SYM_NONE);
        if (festung_p.first) festung_gate(0, 11, b, z, 0, festung_p.mode == FESTUNG_OUTER ? SG_LOCK : SG_EXIT); else { b_arch(11, b, z, 0); b_beside(11, b, z, 0, festung_p.mode == FESTUNG_OUTER ? SG_WARN : SG_EXIT); }
    }
    if (festung_p.work == FESTUNG_DITCH) {
        const int y0 = festung_p.free ? (k0 - dw > festung_p.c0 + 1 ? k0 - dw : festung_p.c0) : festung_p.c0;
        b_beat("Graben", 2, 1);
        b_sym(SYM_X);
        const int r = b_room(11 - kw - dw, y0, 10 - kw, k1 + dw, zd, 2, R_SKY | R_PLATE); b_clear(11 - kw - dw, y0, 10 - kw, k1 + dw, z, 18);
        b_room(11 - kw, k1 + 1, 11, k1 + dw, zd, 2, R_SKY | R_PLATE | R_ADD); b_clear(11 - kw, k1 + 1, 11, k1 + dw, z, 18);
        if (festung_p.free) { b_room(11 - kw, y0, 11, k0 - 1, zd, 2, R_SKY | R_PLATE | R_ADD); b_clear(11 - kw, y0, 11, k0 - 1, z, 18); }
        b_use(r, T_HALL);
        b_stairs(11 - kw - dw, k1 + dw - 3, zd, 2, 2);
        b_sym(SYM_NONE);
        if (want.water) b_flood(r, want.water == 1 ? 2 : 3);
        if (dw > 2) b_floor(11, k1 + 3, 11, k1 + dw, z);
        festung_p.seal[0] = b_lock(LK_FLOOR, 11, k1 + 2, z, 0);
        b_sym(SYM_X); b_put(9, k1 + dw + 1, z, 3, P_PIPE); b_sym(SYM_NONE);
    }
}

/* ---------------------------------------------------------------- what stands in the court */
static void festung_dress(void)
{
    const int z = GROUND, x0 = festung_p.x0, y0 = festung_p.work == FESTUNG_CROSS ? festung_p.b + 2 : festung_p.k1 + (festung_p.work == FESTUNG_DITCH ? festung_p.dw + 2 : festung_p.kz > z && festung_p.dress != FESTUNG_POOLS ? 2 : 3), y1 = festung_p.c1 - (festung_p.house ? 4 : 3), gy = festung_p.gy;
    b_beat("Hof", 2, 1);
    b_sym(SYM_X);
    for (int x = x0; x < 9; x++) b_keep(x, gy, z);                  /* the way from the axis to the gates in the side walls */
    if (festung_p.sand) b_stain(x0, gy, 9, gy, z); else b_floor(x0, gy, 10, gy, z);
    switch (festung_p.dress) {
    case FESTUNG_POOLS: {
        const int a = x0 + (x0 < 5), e = 8, p = gy - 1 - y0 >= y1 - gy - 1, t = p ? y0 : gy + 1, u = p ? gy - 1 : y1;
        if (u - t >= 1 && e - a >= 2) { b_use(b_pool(a, t, e - 1, u, z, festung_p.pond), T_POOL); b_poolsteps(e, u, z, 1); }
        for (int y = y0; y <= y1; y += 3) b_put(9, y, z, 1, P_STATUE);
        break; }
    case FESTUNG_BLOCKS: for (int y = y0; y <= y1; y += 2) for (int x = x0 + 1 + ((y - y0) & 2 ? 1 : 0); x < 10; x += 3) b_put(x, y, z, 1, P_STONE); break;
    case FESTUNG_CARGO: for (int y = y0; y <= y1; y += 3) for (int x = x0 + 2; x < 9; x += 3) if (s_ncrate < 10 && b_open(x, y, z) && y != gy) b_crate(x, y, z); for (int y = y0; y <= y1; y += 3) b_put(9, y, z, 1, P_STATUE); break;
    case FESTUNG_ROOFS: for (int y = y0; y <= y1; y += 2) if (y != gy) b_put(x0 + 2, y, z, 2, P_PIPE); b_fill(x0, y0, x0 + 2, y1, z + 2, z + 2); break;
    case FESTUNG_PADS: for (int y = y0; y <= y1; y += 4) { b_stain(x0 + 2, y, x0 + 3, y + 1 > y1 ? y1 : y + 1, z); } for (int y = y0; y <= y1; y += 4) b_put(x0 + 1, y, z, 1, P_STATUE); for (int y = y0; y <= y1; y += 4) b_put(8, y, z, 3, P_PIPE); break;
    default: for (int y = gy % 2 ? y0 + y0 % 2 : y0 + 1 - y0 % 2; y <= y1; y += 2) { b_put(8, y, z, 1, P_STATUE); if (x0 < 5) b_put(5, y, z, 1, P_STATUE); }
    }
    b_sym(SYM_NONE);
}

/* ---------------------------------------------------------------- gates in the side walls */
static void festung_foot(int x, int y, int z, bool mirror) { int *f = festung_p.foot[festung_p.nfoot]; f[0] = mirror ? 22 - x : x; f[1] = y; f[2] = z; festung_p.nfoot++; }
static void festung_gates(void)
{
    const int X = festung_p.x0 - 2, gy = festung_p.gy, z = GROUND, west = festung_rn(2), n = z - festung_p.fl[0];
    b_beat("Gaenge", 1, 1);
    b_site(0, 0, MW, MW, 0, west);                                  /* stairs in the thickness of the wall */
    b_arch(X + 1, gy, z, 3); b_beside(X + 1, gy, z, 3, SG_NO1);
    b_way(X, gy, X, gy, z, R_PLATE);
    if (gy - 2 * n - 1 >= 1 && (gy + 2 * n + 1 > 21 || festung_rn(2) == 0)) { b_stairs(X, gy - 2 * n, festung_p.fl[0], 2, n); festung_foot(X, gy - 2 * n - 1, festung_p.fl[0], west); }
    else { b_stairs(X, gy + 2 * n, festung_p.fl[0], 0, n); festung_foot(X, gy + 2 * n + 1, festung_p.fl[0], west); }
    b_end();
    b_site(0, 0, MW, MW, 0, !west);                                 /* a lift opposite */
    if (festung_p.work == FESTUNG_DITCH && want.puzzles) {          /* no crate may come up into the court: from its top one could jump the gap in the bridge */
        b_arch(X + 1, gy, z, 3); b_beside(X + 1, gy, z, 3, SG_NO2); b_way(X, gy, X, gy, z, R_PLATE); b_stairs(X, gy - 2 * n, festung_p.fl[0], 2, n); festung_foot(X, gy - 2 * n - 1, festung_p.fl[0], !west);
    } else { b_lift(X + 1, gy, festung_p.fl[festung_p.deep], z, 1, 1); b_beside(X + 1, gy, z, 3, SG_NO2); festung_foot(X + 2, gy, festung_p.fl[festung_p.deep], !west); }
    festung_p.lifts = !west;
    b_end();
}
static void festung_wallwalk(void)                                  /* up through the thickness of the wall, along the battlements, a jump back into the court */
{
    if (!festung_p.walk) return;
    const int xl = festung_p.x0 - 1, xr = festung_p.x1 + 1, X = xl - 1, c0 = festung_p.c0, z = 13; const bool open = festung_p.free && c0 >= 2, m = festung_p.lifts;
    b_beat("Wehrgang", 2, 2);
    b_site(0, 0, MW, MW, 0, m);
    /* the way up starts in the inner bailey when there is one, else beside or behind the tower */
    const int y1 = (festung_p.work == FESTUNG_CROSS ? festung_p.b - 1 : festung_p.gy - 2), y = festung_span(c0 + 1 > 6 ? c0 + 1 : 6, y1);
    const int r = b_way(xl, c0 - (c0 > 1), xl, 21, z, R_SKY | R_PLATE); b_way(xl, 21, xr, 21, z, R_SKY | R_PLATE | R_ADD); b_way(xr, 21, xr, c0 - (c0 > 1), z, R_SKY | R_PLATE | R_ADD);
    b_way(xl + 1, c0 - 1, open ? 9 : 10 - festung_p.kw, c0 - 1, z, R_SKY | R_PLATE | R_ADD); b_way(xr - 1, c0 - 1, open ? 12 : 12 + festung_p.kw, c0 - 1, z, R_SKY | R_PLATE | R_ADD);
    b_use(r, T_CELLS);
    b_arch(xl, y, GROUND, 3); b_beside(xl, y, GROUND, 3, SG_NO3); b_way(X, y, X, y, GROUND, R_PLATE);
    b_stairs(X, y - 1, GROUND, 0, 2); b_keep(X, y - 5, z); if (y - 5 < c0 - 1) b_way(xl, y - 5, xl, c0 - 1, z, R_SKY | R_PLATE | R_ADD);
    /* bays between the battlements */
    for (int q = 4 + festung_rn(2); q < 20; q += 4) { if (b_solid(X, q, z) && b_solid(X, q + 1, z) && b_solid(X, q - 1, z) && q != y) b_way(X, q, X, q, z, R_SKY | R_PLATE | R_ADD); if (b_solid(xr + 1, q, z)) b_way(xr + 1, q, xr + 1, q, z, R_SKY | R_PLATE | R_ADD); }
    for (int q = xl + 3; q < xr - 1; q += 4) b_fill(q, 21, q, 21, z + 1, z + 1);
    /* posts in the parapet */
    #define POST_(x, y) if (b_solid(x, y, z) && b_solid(x, y, z - 1)) { b_clear(x, y, x, y, z, 18); b_put(x, y, z, 2, P_PIPE); }
    for (int q = 2; q < 21; q += 4) { const int e = q + (q / 4 & 1); POST_(X, e) POST_(xr + 1, e) }
    for (int q = xl + 1; q <= xr - 1; q += 4) POST_(q, 22)
    if (c0 > 2) for (int q = xl + 2; q <= xr - 2; q += 4) if (abs(q - 11) > festung_p.kw + 1 || festung_p.free) POST_(q, c0 - 2)
    #undef POST_
    b_end();
    const int gx = open ? 12 : 12 + festung_p.kw; festung_p.goal[3] = (FestungGoal){ m ? 22 - gx : gx, c0 - 1, z, m ? 1 : 3, r, true, false };
}

/* ---------------------------------------------------------------- the floors below. Every plan has a goal: the place where something can be solved */
static unsigned festung_how(int z)                                  /* what one walks on there: plates or tiles; a basin always has plates */
{
    for (int f = 0; f < festung_p.nfl; f++) if (z == festung_p.fl[f] && festung_p.tile[f] && !festung_p.low[f]) return 0;
    return R_PLATE;
}
static void festung_mark(int f, int x, int y, int z, int d, int room)
{
    const bool m = festung_p.flip[f]; festung_p.goal[f] = (FestungGoal){ m ? 22 - x : x, y, z, m && (d & 1) ? 4 - d : d, room, true, false };
}
static void festung_core(int x, int y, int z, int h)                /* a core: a pipe in the middle, light on four sides, stone at the corners */
{
    b_put(x, y, z, h, P_PIPE);
    for (int d = 0; d < 4; d++) { b_put(x + DX[d], y + DY[d], z, h, P_FIELD); b_put(x + DX[d] + DX[(d + 1) & 3], y + DY[d] + DY[(d + 1) & 3], z, h, P_STONE); }
}
static void festung_quad(int x, int y, int k, int z, int h, int what)                    /* one thing at four places, mirrored at column 11 and row k */
{
    b_put(x, y, z, h, what); b_put(22 - x, y, z, h, what); b_put(x, 2 * k - y, z, h, what); b_put(22 - x, 2 * k - y, z, h, what);
}
static int festung_basin(int f, int hx, int hy, int k, int row)              /* a hall; on a low floor it lies one level deeper and a ledge runs along its walls */
{
    const int z = festung_p.fl[f], low = festung_p.low[f], x0 = 11 - hx, zl = z - low;
    const int h = low ? 1 + b_high(x0, k - hy, 22 - x0, k + hy, z, 2) : b_high(x0, k - hy, 22 - x0, k + hy, z, 2), r = b_room(x0, k - hy, 22 - x0, k + hy, zl, h, festung_how(zl));
    if (low) {
        b_sym(SYM_X);
        b_floor(x0, k - hy, 11, k - hy, z); b_floor(x0, k + hy, 11, k + hy, z); b_floor(x0, k - hy, x0, k + hy, z);
        b_stairs(x0 + 2, row, zl, 3, 1);
        for (int q = 0; q < 2; q++) { const int y = q ? k + hy - 2 : k - hy + 2; b_put(x0 + 1, y, zl, h, P_PIPE); b_put(9, q ? k + hy - 1 : k - hy + 1, zl, h, P_PIPE); }
        b_sym(SYM_NONE);
    }
    return r;
}
static void festung_cores(int f, int hxm, int k)                    /* the ring round the cores */
{
    const int size = want.size, low = festung_p.low[f], z = festung_p.fl[f] - low; int form = festung_p.form[f], hx, hy;
    if (form == 2 && (!size || hxm < 6)) form = festung_rn(2);
    b_beat("Kernring", 3, 1);
    if (form == 0) { hx = size ? hxm : 5; hy = size ? 4 : 3 + (low && want.levels < 2); } else if (form == 1) { hx = 4 + (low || size == 2); hy = size ? 6 : 5; } else { hx = hxm; hy = 5; }
    k = festung_lim(k, hy + 2, 20 - hy);
    const int r = festung_basin(f, hx, hy, k, form ? k : k + hy - 1), h = b_open(11 - hx + 2, k - hy + 2, z + 1) ? 2 + low - !b_open(11 - hx + 2, k - hy + 2, z + 1 + low) : 1; b_use(r, T_GUARD);
    if (form == 0) { const int c = hx > 5 ? 4 : 3; festung_core(11 - c, k, z, h); festung_core(11 + c, k, z, h); if (hy > 3) festung_quad(11, k - hy + 2, k, z, h, P_PIPE); }
    if (form == 1) { festung_core(11, k - 3, z, h); festung_core(11, k + 3, z, h); }
    if (form == 2) for (int q = 0; q < 4; q++) festung_core(q & 1 ? 15 : 7, q & 2 ? k + 3 : k - 3, z, h);
    /* the console between them */
    festung_mark(f, 11, k + 1, z, 0, r);
}
static void festung_cell(int x, int y, int w, int h, int z, int ax, int ay, int d, int n)     /* a cell and the frame of its door */
{
    b_use(b_room(x, y, x + w - 1, y + h - 1, z, 1, festung_how(z)), n % 3 == 1 ? T_STORE : T_NEST); b_arch(ax, ay, z, d); if (n < 5) b_sign(ax + (d & 1 ? 0 : 1), ay + (d & 1 ? 1 : 0), z, SG_NO0 + n);
}
static void festung_cells(int f, int hxm, int k)                    /* the cell block */
{
    const int z = festung_p.fl[f], xl = 11 - hxm, xr = 11 + hxm; int form = festung_p.form[f], n = festung_rn(3), r;
    if (form == 1 && hxm < 6) form = 0;
    b_beat("Zellentrakt", 2, 2);
    if (form == 0) {                                                /* one long passage, cells on both sides, the last room at its end */
        k = festung_lim(k, 5, 17); const int e = xr - 2;
        r = b_way(xl, k, e - 2, k, z, festung_how(z)); b_use(r, T_WAY);
        for (int x = xl + 1; x + 1 <= e - 2; x += 3, n++) { festung_cell(x, k - 3, 2, 2, z, x, k - 1, 0, n % 5); festung_cell(x, k + 2, 2, 2, z, x + 1, k + 1, 2, (n + 2) % 5); }
        b_beat("Wachstube", 4, 1); r = b_room(e, k - 2, xr, k + 2, z, b_high(e, k - 2, xr, k + 2, z, 2), festung_how(z)); b_use(r, T_GUARD); b_arch(e - 1, k, z, 1); b_beside(e - 1, k, z, 1, SG_MONSTER);
        festung_mark(f, e + 1, k - 2, z, 0, r);
    } else if (form == 1) {                                         /* a block of cells back to back, a passage all round it */
        k = festung_lim(k, 6, 16);
        r = b_way(5, k - 4, 17, k - 4, z, festung_how(z)); b_way(5, k - 3, 5, k + 3, z, festung_how(z) | R_ADD); b_way(17, k - 3, 17, k + 3, z, festung_how(z) | R_ADD); b_way(5, k + 4, 17, k + 4, z, festung_how(z) | R_ADD); b_use(r, T_WAY);
        for (int q = 0; q < 2; q++) { const int d = q ? 0 : 2, a = q ? k + 3 : k - 3, y = q ? k + 1 : k - 2; festung_cell(7, y, 2, 2, z, 8, a, d, (n++) % 5); festung_cell(14, y, 2, 2, z, 14, a, d, (n++) % 5); if (q) festung_cell(10, y, 3, 2, z, 11, a, d, (n++) % 5); }
        b_beat("Wachstube", 4, 1); r = b_room(10, k - 2, 12, k - 1, z, 1, festung_how(z)); b_use(r, T_GUARD); b_arch(11, k - 3, z, 2); b_beside(11, k - 3, z, 2, SG_MONSTER);
        festung_mark(f, 11, k - 1, z, 2, r);
    } else {                                                        /* a pen in the middle, wings with cells to both sides */
        k = festung_lim(k, 5, 17);
        b_beat("Wachstube", 4, 1); r = b_room(8, k - 3, 14, k + 3, z, b_high(8, k - 3, 14, k + 3, z, 2), festung_how(z)); b_use(r, T_GUARD);
        b_put(11, k, z, 1, P_STATUE); for (int y = k - 1; y <= k + 1; y++) for (int x = 10; x <= 12; x++) if (x != 11 || y != k) b_put(x, y, z, 1, P_FIELD);
        b_beat("Zellentrakt", 2, 2);
        b_sym(SYM_X); b_use(b_way(xl, k, 6, k, z, festung_how(z)), T_WAY); b_arch(7, k, z, 3); b_beside(7, k, z, 3, SG_MONSTER);
        festung_cell(xl, k - 3, 7 - xl > 3 ? 2 : 7 - xl, 2, z, xl + 1, k - 1, 0, 1); festung_cell(xl, k + 2, 7 - xl > 3 ? 2 : 7 - xl, 2, z, xl + 1, k + 1, 2, 2);
        b_sym(SYM_NONE);
        festung_mark(f, 11, k - 3, z, 0, r);
    }
}
static void festung_cistern(int f, int hxm, int k)                  /* water between the pillars; without water an armoury with its racks */
{
    const int size = want.size, z = festung_p.fl[f], low = festung_p.low[f]; const bool wet = want.water && low; const int form = festung_p.form[f], hx = size ? hxm : 5, hy = size ? 5 : 3 + (low && want.levels < 2); int r;
    k = festung_lim(k, hy + 2, 20 - hy);
    b_beat("Zisterne", 3, wet ? 1 : 3);
    if (wet && form < 2) {
        const int c = form && size ? 1 : 0, w = hx > 6 ? 2 : 1;     /* two basins and a dam between them, or four and a cross */
        r = b_room(11 - hx, k - hy, 11 + hx, k + hy, z, b_high(11 - hx, k - hy, 11 + hx, k + hy, z, 2), festung_how(z)); b_use(r, T_GUARD);
        b_sym(SYM_X);
        if (c) { b_use(b_pool(12 - hx, k - hy + 1, 10 - w, k - 2, z, 2 * want.water), T_POOL); b_poolsteps(11 - w, k - 2, z, 1); b_use(b_pool(12 - hx, k + 2, 10 - w, k + hy - 1, z, 2 * want.water), T_POOL); b_poolsteps(11 - w, k + 2, z, 1); }
        else { b_use(b_pool(12 - hx, k - hy + 1, 10 - w, k + hy - 1, z, 2 * want.water), T_POOL); b_poolsteps(11 - w, k + hy - 1, z, 1); }
        for (int y = k - hy + 1; y <= k; y += 3) { b_put(11 - w, y, z, 2, P_PIPE); if (y < k) b_put(11 - w, 2 * k - y, z, 2, P_PIPE); }
        b_sym(SYM_NONE);
        festung_mark(f, 11, k - hy, z, 0, r); return;
    }
    r = festung_basin(f, hx, hy, k, k); b_use(r, wet ? T_GUARD : T_HALL);
    if (wet) b_flood(r, want.water == 1 ? 2 : 4);
    const int zl = z - low, h = b_open(11, k, zl + 1) ? 2 : 1;
    const int a = 11 - hx + 2 + low, e = k - hy + 2;
    if (wet || form == 0) { for (int x = a; x < 11; x += 3) for (int y = e; y < k; y += 3) festung_quad(x, y, k, zl, h, P_STONE); if (!wet) for (int x = a + 1; x < 11; x += 3) festung_quad(x, e, k, zl, 1, P_STONE); }
    else if (form == 1) { b_sym(SYM_X); for (int y = e; y <= k + hy - 2; y += 2) b_fill(a, y, 9, y, zl, zl); b_sym(SYM_NONE); }        /* racks across the hall, an aisle in the middle */
    else for (int x = a; x < 11; x += 2) for (int y = e; y < k; y++) festung_quad(x, y, k, zl, y == e ? h : 1, P_STONE);                /* or along it, one aisle across */
    festung_mark(f, 11, k - hy, z, 0, r);
}
static void festung_barracks(int f, int hxm, int k)                 /* rooms of equal shape on both sides of a passage */
{
    const int z = festung_p.fl[f], form = festung_p.form[f], xl = 11 - hxm, d = want.size == 2 ? 4 : 3; static const int USE[4] = { T_STORE, T_NEST, T_HALL, T_NEST }; int q = festung_rn(4);
    k = festung_lim(k, d + 3, 19 - d);
    b_beat("Kaserne", 2, 2);
    if (form == 2) {                                                /* a mess in the middle, one looks into it from the passages */
        b_beat("Atempause", 0, 3); int m = b_room(9, k - 2, 13, k + 2, z, b_high(9, k - 2, 13, k + 2, z, 2), festung_how(z)); b_use(m, T_REST); b_fill(11, k - 1, 11, k + 1, z, z);
        b_beat("Kaserne", 2, 2);
        const int w = b_way(11, k - d - 1, 11, k - 4, z, festung_how(z)); b_use(w, T_WAY); b_use(b_way(11, k + 4, 11, k + d + 1, z, festung_how(z)), T_WAY); b_arch(11, k - 3, z, 0); b_arch(11, k + 3, z, 0); b_beside(11, k - 3, z, 2, SG_FOOD); b_beside(11, k + 3, z, 0, SG_FOOD);
    } else b_use(b_way(11, k - d - 1, 11, k + d + 1, z, festung_how(z)), T_WAY);
    b_sym(SYM_X);
    if (form == 1) b_use(b_way(xl, k, 10, k, z, festung_how(z)), T_WAY);
    for (int s = 0; s < 2; s++) {
        const int y0 = s ? k + 2 : k - d - 1, y1 = y0 + d - 1, a = s ? y1 : y0, e = form == 2 ? 7 : 9; const int r = b_room(xl, y0, e, y1, z, 1, festung_how(z));
        b_use(r, USE[q & 3]); b_use(r + 1, USE[(q + 1) & 3]); q += 2;
        if (form == 2) { b_way(8, a, 10, a, z, festung_how(z)); }
        b_arch(form == 2 ? 8 : 10, a, z, 3); if (!s) b_beside(form == 2 ? 8 : 10, a, z, 3, SG_MONSTER);
        if (e - xl > 3) b_put(xl + 1, (y0 + y1) / 2, z, 1, P_PIPE);
    }
    b_sym(SYM_NONE);
    b_beat("Wachstube", 4, 1); const int t = k - d - 2, r = b_room(10, t - 1 < 1 ? 1 : t - 1, 12, t, z, 1, festung_how(z)); b_use(r, T_GUARD);
    festung_mark(f, 11, t - 1 < 1 ? 1 : t - 1, z, 0, r);
}
static void festung_floor(int f)
{
    const int hxm = festung_p.cw - 1 > 7 ? 7 : festung_p.cw - 1, k = festung_p.row[f];
    b_site(0, 0, MW, MW, 0, festung_p.flip[f]);
    switch (festung_p.plan[f]) {
    case FESTUNG_CORES: festung_cores(f, hxm, k); break;
    case FESTUNG_CELLS: festung_cells(f, hxm, k); break;
    case FESTUNG_CISTERN: festung_cistern(f, hxm, k); break;
    default: festung_barracks(f, hxm, k);
    }
    b_end();
}
/* two ways from floor f up to the one above, as far from each other as they can be */
static bool festung_ways(int f)
{
    const int z = festung_p.fl[f], up = festung_p.fl[f - 1]; int x = 0, y = 0, n = 0;
    b_beat("Gaenge", 1, 1);
    for (int way = 0; way < 2; way++) {
        const bool lift = way ? n && s_nlift < 2 : festung_pct(30); const int x0 = n && x < 11 ? 12 : 1, x1 = n && x >= 11 ? 10 : 21;
        bool ok = false; int a = x, b = y;
        for (int t = 0; t < 4 && !ok; t++) {
            const int l = t & 2 ? 1 : x0, h = t & 2 ? 21 : x1;
            ok = (lift != (t & 1)) ? s_nlift < 4 && b_findlift(l, 1, h, 21, z, up, &a, &b) : b_findclimb(l, 1, h, 21, z, up, CL_LOW, &a, &b, NULL, NULL) || b_findclimb(l, 1, h, 21, z, up, CL_LOW | CL_OPEN, &a, &b, NULL, NULL);
        }
        if (ok && !b_join(a, b, z)) FAIL("kein Weg in der Tiefe");
        if (ok) { x = a; y = b; n = 1; }
        if (!n) FAIL("kein Weg in die Tiefe");
    }
    return true;
}

/* ---------------------------------------------------------------- chambers, in the coordinates of a free rectangle: rows 0 .. h-1, the opening in row h, column o */
static void festung_chamber(int w, int h, int o, int z, int role, int s)
{
    const int high = b_high(0, 0, w - 1, h - 1, z, 2), look = festung_rn(3), r = b_room(0, 0, w - 1, h - 1, z, high, festung_how(z));
    b_use(r, role == FESTUNG_SEAL ? T_GUARD : role == FESTUNG_STORE ? T_STORE : role == FESTUNG_PEACE ? T_REST : T_NEST);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    if (role == FESTUNG_SEAL) { b_keep(w / 2, 0, z); festung_solve(s, w / 2, 0, z, 0); }
    if (w >= 5 && h >= 3) {
        if (look == 0) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h > 4) { b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); } }
        else if (look == 1 && role != FESTUNG_SEAL) b_fill(2, 1, w - 3, h > 3 ? h - 3 : 1, z, z);
        else if (s_ncrate < 14) { b_crate(1, 1, z); b_crate(w - 2, 1, z); }
    }
}
static void festung_comb(int o, int h, int z)                       /* a passage of narrow cells, alternately to the left and right; a free strip 3 cells wide, the opening in column o */
{
    const int r = b_way(o, h - 1, o, 0, z, festung_how(z)); b_use(r, T_CELLS);
    for (int y = 0; y < h - 1; y += 2) { const int x = o == 0 ? 1 : o == 2 ? 1 : y & 2 ? 2 : 0; b_way(x, y, x == 1 && y & 2 ? 2 - o : x, y, z, festung_how(z) | R_ADD); }
}
static void festung_block(int o, int z, int n)                      /* four cells and the passage between them; a free rectangle of 7 x 6 */
{
    const int r = b_way(o, 5, 3, 5, z, festung_how(z)); b_way(3, 4, 3, 0, z, festung_how(z) | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 4; q++) { const int x = q & 1 ? 5 : 0, y = q & 2 ? 3 : 0; b_use(b_room(x, y, x + 1, y + 1, z, 1, festung_how(z)), (q + n) % 3 == 1 ? T_STORE : T_NEST); b_arch(q & 1 ? 4 : 2, y, z, q & 1 ? 1 : 3); if (q == 1 || q == 2) b_sign(q & 1 ? 4 : 2, y + 1, z, SG_NO1 + (q + n) % 3); }
}
static void festung_row(int o, int z, int n)                        /* two cells on one side of a passage; a free rectangle of 4 x 6 */
{
    const bool m = o > 1; const int c = m ? 3 : 0, r = b_way(o, 5, c, 5, z, R_PLATE); b_way(c, 4, c, 0, z, R_PLATE | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 2; q++) { const int y = 3 * q; b_use(b_room(m ? 0 : 2, y, m ? 1 : 3, y + 1, z, 1, R_PLATE), (q + n) & 1 ? T_STORE : T_NEST); b_arch(m ? 2 : 1, y, z, 1); }
}
static void festung_lane(int w, int h, int z, int s)                /* a crate that has to be pushed onto a switch at the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, festung_how(z)); b_way(0, 1, 0, 0, z, festung_how(z)); b_crates(s, 0, 0, z, 1, w - 2); b_sign(0, -1, z, SG_PUSH); b_use(r, T_NEST); festung_p.lane = true;
}
static bool festung_side(int z, int s, bool lane)                   /* a chamber of its own for lock s somewhere on this level */
{
    static const int W[5] = { 5, 5, 4, 4, 3 }, H[5] = { 4, 3, 4, 3, 2 }; Spot q;
    for (int k = 0; k < 5 - lane; k++) if (b_spot(1, 1, 21, 21, z, W[k], H[k], &q)) {
        if (lane) { bool ok = true; for (int y = q.y0 - 1; y <= q.y1 + 1; y++) for (int x = q.x0 - 1; x <= q.x1 + 1; x++) ok = ok && b_solid(x, y, z - 1); if (!ok) continue; }
        const int o = b_spotsite(&q); b_beat("Wachstube", 4, 1); b_arch(o, H[k], z, 0); b_beside(o, H[k], z, 0, lane ? SG_PUSH : SG_MONSTER);
        if (lane) festung_lane(W[k], H[k], z, festung_p.seal[s]); else festung_chamber(W[k], H[k], o, z, FESTUNG_SEAL, s);
        b_end(); return true;
    }
    return false;
}
static bool festung_solutions(void)                                 /* which wing opens which gate */
{
    const int n = festung_p.nseal - (festung_p.mode == FESTUNG_OUTER), *at_ = festung_p.at;
    for (int s = 0; s < n; s++) {
        FestungGoal *g = at_[s] >= 0 ? &festung_p.goal[at_[s]] : NULL; const int z = g ? g->z : festung_p.fl[festung_p.nfl - 1]; const bool press = festung_p.what[s] != LK_KEY && festung_p.what[s] != LK_FLOOR, deep = !g || at_[s] < 3;
        if (deep && want.puzzles && press && !festung_p.lane && festung_side(g ? festung_p.fl[at_[s]] : z, s, true)) continue;
        if (g && !g->used) {
            g->used = true;
            if (at_[s] < 3 && festung_p.plan[at_[s]] == FESTUNG_CORES) {            /* the console between the cores */
                if (festung_p.what[s] == LK_KEY) b_key(festung_p.seal[s], 11, g->y - 1, z); else { b_fill(11, g->y - 1, 11, g->y - 1, z, z); b_button(festung_p.seal[s], 11, g->y - 1, z); }
            } else festung_solve(s, g->x, g->y, z, g->d);
            continue;
        }
        if (!festung_side(z, s, false)) FAIL("kein Platz fuer eine Loesung");
    }
    return true;
}
static bool festung_hidden(void)                                    /* a store of weapons nobody is told about; a crate on a switch opens it */
{
    const int z = festung_p.fl[festung_p.nfl > 1]; Spot s, c;
    int dx = 0, dy = 0; bool ok = false;
    for (int t = 0; t < 6 && !ok; t++) {
        if (!b_spot(1, 1, 21, 21, z, 1, 4, &s)) break;
        dx = DX[s.d]; dy = DY[s.d]; ok = true; for (int k = 1; k < 5; k++) ok = ok && b_solid(s.x + k * dx, s.y + k * dy, z - 1);
    }
    if (!ok) FAIL("kein Platz fuer eine Kistenbahn");
    b_way(s.x, s.y, s.x + 4 * dx, s.y + 4 * dy, z, R_PLATE); for (int k = 0; k < 5; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) FAIL("kein Platz fuer ein Kistenraetsel");
    const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l);
    b_beat("Lager", 1, 2); b_use(b_room(0, 0, 2, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, 2, 2, z); b_end();
    b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); festung_p.lane = true;
    return true;
}
static bool festung_link(int z, bool any)                                     /* a short passage, straight or with one corner, between two rooms; not from passage to passage unless nothing else is left: that would be a maze */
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
static struct { bool known; int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; } festung_rock[4];
static int festung_count(int s[MW + 1][MW + 1], int x, int y, int w, int h) { return s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x]; }
static bool festung_free(int c, int z, int w, int h, bool pair, Spot *out)
{
    int (*rk)[MW + 1] = festung_rock[c].rk, (*dg)[MW + 1] = festung_rock[c].dg; bool any = false;
    if (!festung_rock[c].known) {
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + rock(0, x, y, z); dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + diggable(0, x, y, z); }
        festung_rock[c].known = true;
    }
    for (int turn = 0; turn < 2 && !any; turn++) {
        const int a = turn ? h : w, b = turn ? w : h, last = pair ? 11 - a : 22 - a;
        for (int y = 1; y + b < MW && !any; y++) for (int x = 1; x <= last && !any; x++)
            any = festung_count(dg, x, y, a, b) == a * b && festung_count(rk, x - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2) && (!pair || (festung_count(dg, MW - x - a, y, a, b) == a * b && festung_count(rk, MW - x - a - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2)));
    }
    return any && b_spot(1, 1, 21, 21, z, w, h, out);
}
static void festung_fill(int share, int aim, int more)                                      /* side rooms until the map has its size, in pairs as long as there is room for pairs: chambers where there are too many passages, passages with cells where there are too few */
{
    static const int W[9] = { 8, 7, 6, 5, 5, 4, 4, 3, 3 }, H[9] = { 5, 4, 4, 4, 3, 4, 3, 3, 2 }; int lo, hi, no = 0; b_range(&lo, &hi);
    const int goal = lo + more + (hi - lo) * share / 100, nz = festung_p.nfl + 1; int combs = b_by(4, 6, 10, want.gear) + 2 * want.size + 4 * (want.size == 2 && !festung_p.walk), high = 2, links[4] = { 0 }; for (int f = 0; f < festung_p.nfl; f++) links[f + 1] = festung_p.plan[f] == FESTUNG_CELLS ? 1 + 2 * (want.size && !festung_p.walk) : (want.size == 2 ? 5 : 3) + 3 * !festung_p.walk;          /* without the walk on the walls there are fewer narrow ways */ static bool full[2][4][16]; memset(full, 0, sizeof full); for (int c = 0; c < 4; c++) festung_rock[c].known = false;
    int cells = b_cells(), thin = b_narrow();
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        const int c = k % nz, z = c ? festung_p.fl[c - 1] : GROUND, room = hi + more - 40 - cells; bool ok = false; Spot s;
        if ((cells >= goal && thin >= aim) || room < 0) break;
        for (int turn = 0; turn < 4 && !ok; turn++) {
            const bool one = turn > 1; bool *f_ = full[one][c];
            if (one && c == 0 && cells > lo && thin > 30) continue;
            if (!one) b_sym(SYM_X);
            if ((thin < aim + 2) == !(turn & 1)) {
                if (room > 40 * (2 - one) && !f_[9] && !(f_[9] = !festung_free(c, z, 7, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Zellentrakt", 2, 2); b_arch(o, 6, z, 0); b_sign(o - 1, 6, z, SG_HOLD); festung_block(o, z, k); b_end(); ok = true; }
                if (!ok && room > 20 * (2 - one) && !f_[10] && !(f_[10] = !festung_free(c, z, 4, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Zellentrakt", 2, 2); b_arch(o, 6, z, 0); festung_row(o, z, k); b_end(); ok = true; }
                if (one && c && links[c] > 0 && (k & 4 || combs < 1) && festung_link(z, false)) { links[c]--; ok = true; continue; }
                if (!ok && combs > 0 && (c || high > 0)) for (int h = 7; h > 3 && !ok; h--) if (!f_[8 + h] && !(f_[8 + h] = !festung_free(c, z, 3, h, !one, &s))) {
                    const int o = b_spotsite(&s); b_beat("Zellentrakt", 2, 2); b_arch(o, h, z, 0); if (k & 1) b_sign(o - 1, h, z, SG_HOLD); festung_comb(o, h, z); ok = true; combs -= 2 - one; high -= !c; b_end();
                }
            } else if (thin >= (cells < lo + 20 ? 30 : 32)) for (int f = want.size == 2 ? 0 : 2 + festung_rn(3); f < 9 && !ok; f++) {
                if (f_[f] || (2 - one) * W[f] * H[f] > room + 20 || (f_[f] = !festung_free(c, z, W[f], H[f], !one, &s))) continue;
                const int role = k & 1 ? FESTUNG_NEST : festung_pct(60) ? FESTUNG_STORE : FESTUNG_PEACE, o = b_spotsite(&s);
                b_beat(role == FESTUNG_NEST ? "Nester" : "Lager", role == FESTUNG_NEST ? 3 : 1, role == FESTUNG_NEST ? 1 : 2);
                if (s_ndoor < 9 && cells > 45 * (s_ndoor + 2) && festung_pct(50)) b_door(o, H[f], z, 0); else b_arch(o, H[f], z, 0);
                if (role == FESTUNG_PEACE) b_sign(o - 1, H[f], z, SG_FOOD);
                festung_chamber(W[f], H[f], o, z, role, 0); b_end(); ok = true;
            }
            b_sym(SYM_NONE);
        }
        b_sym(SYM_NONE);
        if (!ok && c && thin < 34 && links[c] > 0 && no >= nz && festung_link(z, true)) { links[c]--; ok = true; }
        if (ok) { cells = b_cells(); thin = b_narrow(); for (int f = 0; f < 4; f++) festung_rock[f].known = false; }
        if (ok) for (int q = 9; q < 16; q++) full[0][c][q] = full[1][c][q] = false;
        no = ok ? 0 : no + 1;
    }
}
static void festung_columns(void)                                   /* four masts in rows somewhere: in the court, else in a hall below */
{
    Figures F; b_figures(&F); if (F.pillars >= 4) return;
    for (int c = 0; c <= festung_p.nfl; c++) {
        const int z = c ? festung_p.fl[c - 1] - festung_p.low[c - 1] : GROUND; int n = 0, bx = 0, by = 0, bt = 0;
        for (int x = 3; x < 10; x++) for (int y = 3; y < 18; y++) for (int t = 2; t < 7 && y + t < 21; t++) {
            bool ok = true;
            for (int q = 0; q < 4 && ok; q++) {
                const int X = q & 1 ? 22 - x : x, Y = q & 2 ? y + t : y, i = z * AREA + Y * MW + X;
                #define DRY_(a, b) (b_stand(X + (a), Y + (b), z) && !(C1[i + (b) * MW + (a)] & C_WATER))
                ok = !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && DRY_(0, 0) && DRY_(1, 0) && DRY_(-1, 0) && DRY_(0, 1) && DRY_(0, -1) && ((DRY_(1, 1) && DRY_(-1, -1)) || (DRY_(-1, 1) && DRY_(1, -1)));
                #undef DRY_
            }
            if (ok && lot(&n)) { bx = x; by = y; bt = t; }
        }
        if (n) { b_sym(SYM_X); b_put(bx, by, z, 1, P_STATUE); b_put(bx, by + bt, z, 1, P_STATUE); b_sym(SYM_NONE); return; }
    }
}
static bool festung_build(void)
{
    static const int PAIR[6][2] = { { 9, 15 }, { 1, 19 }, { 4, 19 }, { 11, 5 }, { 18, 5 }, { 9, 2 } };         /* its machines, or what broke out of the cells */
    festung_plan();
    const int p = festung_rn(5); b_family(PAIR[p][0], PAIR[p][1]);
    festung_walls();
    festung_outwork();
    festung_body();
    if (festung_p.mode == FESTUNG_BALCONY) festung_balcony(); else festung_heart();
    festung_outergate();
    festung_gates();
    festung_wallwalk();
    festung_dress();
    for (int f = 0; f < festung_p.nfl; f++) festung_floor(f);
    b_beat("Gaenge", 1, 1);
    for (int k = 0; k < festung_p.nfoot; k++) if (!b_join(festung_p.foot[k][0], festung_p.foot[k][1], festung_p.foot[k][2])) FAIL("Fuss einer Treppe ohne Anschluss");
    for (int f = 1; f < festung_p.nfl; f++) if (!festung_ways(f)) return false;
    if (!festung_solutions()) return false;
    if (want.puzzles && !festung_p.lane && !festung_hidden()) return false;
    if (festung_p.high) b_start(10, festung_p.c1 - 2, 12, festung_p.c1 - 1, GROUND + 2, 0); else b_start(10, festung_p.c1 - 1, 12, festung_p.c1, GROUND, 0);
    const int share = 15 + festung_rn(30); int aim = 36, more = 0, lo, hi; b_range(&lo, &hi);
    for (int t = 0; t < 3; t++) {                                   /* what is really reached is less than what has been dug, and some of it is wider than it looks */
        festung_fill(share, aim, more); if (t > 1) break;
        Figures F; b_figures(&F); if (F.narrow > 31 && F.cells >= lo + 5) break;
        aim = b_narrow() + 34 - F.narrow; more = b_cells() - F.cells; if (aim < 35) aim = 35;
    }
    b_niches(5, SG_NONE);
    if (festung_p.drown) b_wet(want.water == 1 ? 1 + festung_rn(2) : 3);
    festung_columns();
    return b_ok();
}
