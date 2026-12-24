/* The harbour court: a walled court of a space port with two cooling basins, the gate in plain sight, the control house behind one's back, engine decks below. Built like reaktor.c: first the plan
 * (every choice of the dice, in one struct), then one function for every part, at the end hafen_build(), which reads like the mission. The axis is x = 11, one looks to the north.
 *
 * THE MISSION   the team stands in the court between the basins, before it the gate with EXIT on it, locked; one sees who waits there, behind its windows or asleep beside it. Nobody else is in the court. Behind the
 *               team lies the control house: a foyer with supplies, on both sides rooms of the guard, above it the bridge from which the port was run, with windows to the court, perhaps a walk
 *               along the tops of the walls to the posts beside the gate. Lifts and stairs lead down to the decks: pump hall, engine rooms, coolers, quarantine pens, the store with the cage.
 *               Every lock of the gate is opened somewhere else: deepest down, up on the bridge or at the end of the walls, or half way in between. Each of these wings has its own danger, a lift
 *               or a door that opens only from within brings one back another way, and at the gate one sees at once what has changed: the field is out, the inner door shows, a piece of the
 *               bridge has slid in. The strongest pack waits in the lock chamber or before the gate, behind it nobody.
 *               In a dry port the basins are empty: one climbs down to what the last crew has left at their bottom, and from there a hatch leads on to the decks.
 * WHAT CHANGES  the basins (two plain ones, long channels along the walls, angles, basins with a cooling tower on an island, rounded ones, two that lie one behind the other under a bridge), the gate
 *               (between two pylons, high up on a terrace with steps, beyond a launch trench whose bridge is broken, in a bay with columns, under a tower, to the side of a silo), with or without a
 *               lock chamber; the house (broad, two towers with a roof between them, two arms round the court), walls with or without a walk, corner towers; how many decks there are, which
 *               ones, in what order, each lying along or across; which wing has which machines and which of them holds what. */

enum { HAFEN_PLAIN, HAFEN_CHANNEL, HAFEN_ANGLE, HAFEN_ISLE, HAFEN_ROUND, HAFEN_ACROSS };                 /* basins */
enum { HAFEN_PYLONS, HAFEN_TERRACE, HAFEN_TRENCH, HAFEN_BAY, HAFEN_TOWER, HAFEN_SILO };                 /* gates */
enum { HAFEN_BROAD, HAFEN_TWINS, HAFEN_ARMS };                                                          /* houses */
enum { HAFEN_HALL, HAFEN_ENGINES, HAFEN_CAGE, HAFEN_PENS, HAFEN_COOLERS };                              /* decks */
enum { HAFEN_COMB = 20 };                                                                              /* a passage with lockers on both sides */
enum { HAFEN_LAB, HAFEN_POOL, HAFEN_PUMPS, HAFEN_TURBINE, HAFEN_CRATES, HAFEN_CELLS, HAFEN_LOOP, HAFEN_TANKS, HAFEN_PEN };      /* what a wing is */
enum { HAFEN_SEAL, HAFEN_STORE, HAFEN_ARMOURY, HAFEN_NEST, HAFEN_PEACE };                               /* what it is for */
enum { HAFEN_GROUND = -1, HAFEN_UPPER = -2 };                                                           /* floors that are no decks */
typedef struct { int plan, z, k, big; bool turn; } HafenDeck;
typedef struct { int deck, x, y, w, h, turn, o, pair, kind; bool mirror, used; } HafenSlot;             /* room for a wing in the coordinates of its deck: w cells across, h deep; o: the column of the opening; pair: the one across, -1 = none */
static struct {
    int basin, gate, house, door;   /* door: what the front of the foyer looks like */
    bool sluice, upper, walk, crow, side, corner; int room;       /* a lock chamber; the bridge above the foyer; the walk on the walls; a platform on top of the house; where the gate beside the silo is; towers in the far corners; the upper room of a tower where a seal is broken: 0 west, 1 east, -1 none */
    int cw, ww, g, zg, c0, c1, p0, p1, h0, h1, fw, top;     /* half the width of the court and of the way between the basins; row and level of the gate; rows of the court, of the basins, of the house; half the width of the foyer; how high the walls are */
    int gx, t0, t1;                 /* column of the gate; rows of the trench */
    int deep, q;                    /* levels and quarters of water of the basins */
    int most, nseal, nin, seal[4], what[4], gated[3], at[3];        /* levels at most; the locks; nin of them in the gate; gated[s]: the seal that closes the wing where s is broken, -1 = none; at[s]: the floor where that is */
    int nd; HafenDeck d[3];
    int nslot; HafenSlot slot[56]; int kinds[8], nkind; bool lane, peace, sump; int pen; int ends, gifts;    /* sump: the pump hall has a basin of its own; pen: the deck with pens whose last pen on the west side may take a solution + 1; ends: blind ends dug so far; gifts: things that lie in the service passages */
} hafen_p;
static uint8_t hafen_wet[MW][MW];                                   /* the basins on paper: 1 = the left one or the front one, 2 = the other */

static int hafen_z(int f) { return f == HAFEN_UPPER ? GROUND + 2 : f < 0 ? GROUND : hafen_p.d[f].z; }
static int hafen_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static bool hafen_pct(int p) { return !want.safe && b_pct(p); }
static int hafen_min(int a, int b) { return a < b ? a : b; }
static void hafen_mark(int x, int y, int z, int d, int sign)        /* signs beside an opening, but none takes the place of another */
{
    const int e = (d + 1) & 3, i = b_abs(x + DX[e], y + DY[e], z), j = b_abs(x - DX[e], y - DY[e], z);
    if (sign && i >= 0 && j >= 0 && !s_sg[i] && !s_sg[j]) b_beside(x, y, z, d, sign);
}

/* ---------------------------------------------------------------- the plan */
static bool hafen_ladder(bool draw);
static void hafen_basins(void)                                      /* draws them on paper, the left half and its image */
{
    const int x0 = 11 - hafen_p.cw + 1, x1 = 11 - hafen_p.ww - 1, y0 = hafen_p.p0, y1 = hafen_p.p1, w = x1 - x0 + 1, h = y1 - y0 + 1; const bool far = hafen_pct(50); const int cut = w > 4 && h > 5 ? 2 : 1;
    memset(hafen_wet, 0, sizeof hafen_wet);
    if (hafen_p.basin == HAFEN_ACROSS) {
        const int n = (h - 1) / 2;
        for (int y = 0; y < h; y++) for (int x = x0; x <= 22 - x0; x++) if (y < n || y >= h - n) hafen_wet[y0 + y][x] = y < n ? 1 : 2;
        return;
    }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        const int a = x - x0, b = y - y0, ea = hafen_min(a, w - 1 - a), eb = hafen_min(b, h - 1 - b); bool in = true;
        switch (hafen_p.basin) {
        case HAFEN_CHANNEL: in = a < (w > 5 ? 3 : 2); break;
        case HAFEN_ANGLE: in = a < (w + 1) / 2 || (far ? b < (h + 1) / 2 : b >= h / 2); break;
        case HAFEN_ISLE: in = !(ea >= (w - 1) / 2 && eb >= (h - 1) / 2) ; break;
        case HAFEN_ROUND: in = ea + eb >= cut; break;
        default: break;
        }
        if (in) { hafen_wet[y][x] = 1; hafen_wet[y][22 - x] = 2; }
    }
}
static int hafen_water(void) { int n = 0; for (int k = 0; k < AREA; k++) n += hafen_wet[k / MW][k % MW] > 0; return n; }
static void hafen_rows(void)                                        /* where everything lies between north and south */
{
    const int size = want.size, gate = hafen_p.gate; const bool trench = gate == HAFEN_TRENCH;
    int cw = b_by(6, 7, 9, size) + hafen_rn(2), cd = b_by(9, 11, 12, size) + hafen_rn(2); if (size == 2 && !want.levels) { cw = 10; cd = 13; } if (!size && want.levels == 2) { cw = 6; cd = 9; }
    if (hafen_p.house == HAFEN_ARMS) cw = 5;
    if (hafen_p.walk && cw > 8) cw = 8;
    if (trench && cd < 13) cd = 13;
    const int inner = trench ? hafen_p.nin - 1 : hafen_p.nin, least = 1 + (inner > 1 ? 2 : inner) + 2 * hafen_p.sluice;       /* exit, chamber, locks */
    const int stack = trench ? least + (inner ? 0 : 0) : inner == 2 && !hafen_p.sluice ? 4 : least, hd = 5, bay = gate == HAFEN_BAY ? 2 : 0;
    while (stack + bay + cd + hd > 21 && cd > (trench ? 12 : 9)) cd--;
    int g = stack; const int left = 21 - stack - bay - cd - hd; if (left > 0) g += hafen_rn(hafen_min(left, 3) + 1);
    hafen_p.cw = cw; hafen_p.g = g; hafen_p.zg = GROUND + (gate == HAFEN_TERRACE);
    hafen_p.c0 = g + 1 + bay; hafen_p.c1 = hafen_p.c0 + cd - 1; hafen_p.h0 = hafen_p.c1 + 1; hafen_p.h1 = hafen_p.h0 + hd - 1;
    hafen_p.t0 = hafen_p.c0 + 1; hafen_p.t1 = trench ? hafen_p.t0 + 2 : 0;
    hafen_p.p0 = trench ? hafen_p.t1 + 2 : hafen_p.c0 + 2; hafen_p.p1 = hafen_p.c1 - 3;
    hafen_p.gx = gate == HAFEN_SILO ? hafen_p.side ? 7 + 8 : 7 : 11;
    hafen_p.fw = hafen_p.house == HAFEN_TWINS ? 3 : hafen_min(cw - 1, b_by(3, 4, 5, size));
}
static int hafen_used(void) { return 2 + hafen_p.nd + hafen_p.upper + hafen_p.crow + (hafen_p.gate == HAFEN_TERRACE) + (hafen_p.deep > 1) + hafen_p.sump; }
static void hafen_plan(void)
{
    memset(&hafen_p, 0, sizeof hafen_p);
    const int size = want.size, lev = want.levels, wet = want.water;
    hafen_p.nseal = b_by(1, 2, 3, want.puzzles); if (hafen_p.nseal == 1 && size && hafen_pct(60)) hafen_p.nseal = 2;
    static const int GATES[8] = { HAFEN_PYLONS, HAFEN_TERRACE, HAFEN_TRENCH, HAFEN_BAY, HAFEN_TOWER, HAFEN_SILO, HAFEN_TRENCH, HAFEN_TERRACE };
    hafen_p.gate = GATES[hafen_rn(8)]; hafen_p.basin = hafen_rn(6); hafen_p.house = hafen_rn(3); hafen_p.door = hafen_rn(3); hafen_p.side = hafen_rn(2); hafen_p.corner = hafen_rn(2);
    hafen_p.sluice = hafen_pct(65); hafen_p.ww = hafen_rn(3); hafen_p.top = GROUND + 1;
    if (size == 2 && !lev) { if (hafen_p.gate == HAFEN_TRENCH) hafen_p.gate = HAFEN_PYLONS; if (hafen_p.gate == HAFEN_SILO) hafen_p.gate = HAFEN_TOWER; if (hafen_p.house == HAFEN_ARMS || hafen_pct(60)) hafen_p.house = HAFEN_BROAD; }         /* many cells on few levels: nothing that takes room from the court */
    if (!size && lev == 2 && hafen_p.house == HAFEN_ARMS) hafen_p.house = HAFEN_TWINS;           /* and here the other way round */
    if (hafen_p.house == HAFEN_ARMS && hafen_p.gate == HAFEN_SILO) hafen_p.gate = HAFEN_TOWER;
    /* the levels: court, basins and at least one deck; then more by dice until there are enough */
    const int least = b_by(3, 5, 7, lev), most = hafen_p.most = b_by(4, 6, 9, lev);
    hafen_p.nd = b_by(1 + (size > 0), 2, 3, lev); hafen_p.deep = 1;
    if (lev == 0 && hafen_p.gate == HAFEN_TERRACE && hafen_p.nd > 1) hafen_p.gate = hafen_pct(50) ? HAFEN_PYLONS : HAFEN_BAY;
    if (lev == 2) hafen_p.upper = true;
    int more[4] = { 0, 1, 2, 3 }; if (!want.safe) b_mix(more, 4);
    for (int round = 0; round < 2; round++) for (int k = 0; k < 4; k++) {
        const int used = hafen_used(); if (used >= most || (used >= least && (round || hafen_pct(50)))) continue;
        if (more[k] == 0) hafen_p.upper = true;
        if (more[k] == 1 && hafen_p.nd < 3 - (size == 0 && lev == 1)) hafen_p.nd++;
        if (more[k] == 2 && hafen_p.gate != HAFEN_TRENCH && wet != 1) hafen_p.deep = 2;
        if (more[k] == 3 && hafen_p.upper && lev == 2) hafen_p.crow = true;
    }
    if (hafen_used() < least && hafen_p.upper) hafen_p.crow = true;
    if (hafen_used() < least && hafen_p.gate != HAFEN_TRENCH) hafen_p.deep = 2;
    hafen_p.q = wet == 0 ? 0 : wet == 1 ? 2 + hafen_rn(2) : hafen_p.deep > 1 ? 7 + hafen_rn(2) : 4;
    hafen_p.walk = hafen_p.upper && hafen_p.house != HAFEN_ARMS && hafen_p.gate != HAFEN_TRENCH && hafen_pct(65); if (hafen_p.walk || hafen_pct(30)) hafen_p.top = GROUND + 2;
    /* how many seals the gate itself has; the others close wings */
    hafen_p.nin = hafen_min(hafen_p.nseal, 2); if (hafen_p.nin == 2 && hafen_pct(30)) hafen_p.nin = 1;
    if (hafen_p.gate == HAFEN_TRENCH && hafen_p.nin == 1) hafen_p.sluice = false;           /* the bridge is the lock, and the exit is seen beyond it */
    hafen_rows();
    if (hafen_p.basin == HAFEN_ACROSS && (hafen_p.p1 - hafen_p.p0 < 4 || hafen_p.gate == HAFEN_TERRACE)) hafen_p.basin = HAFEN_PLAIN;
    if (hafen_p.gate == HAFEN_TERRACE && !hafen_p.ww) hafen_p.ww = 1;
    if (hafen_p.basin == HAFEN_CHANNEL) hafen_p.ww = 1;
    if (hafen_p.cw - hafen_p.ww < 4) hafen_p.ww = hafen_p.cw - 4 < 0 ? 0 : hafen_p.cw - 4;
    if (hafen_p.basin == HAFEN_ISLE && (hafen_p.cw - hafen_p.ww < 4 || hafen_p.p1 - hafen_p.p0 < 2)) hafen_p.basin = HAFEN_PLAIN;
    hafen_basins();
    if (hafen_water() < (wet ? pondmin() + 8 : 14) + 8 * (hafen_p.deep > 1)) { hafen_p.basin = hafen_p.basin == HAFEN_ACROSS ? HAFEN_ACROSS : HAFEN_PLAIN; if (hafen_p.ww > 1) hafen_p.ww = 1; hafen_basins(); }
    if (!hafen_ladder(false)) { if (hafen_p.ww) { hafen_p.ww = 0; hafen_p.basin = HAFEN_PLAIN; hafen_basins(); } if (!hafen_ladder(false)) { hafen_p.deep = 1; if (hafen_p.q > 4) hafen_p.q = 4; if (hafen_p.gate == HAFEN_TERRACE) hafen_p.ww = 1; hafen_basins(); } }
    if (hafen_p.gate == HAFEN_TERRACE && !hafen_p.ww) { hafen_p.gate = HAFEN_TOWER; hafen_p.zg = GROUND; }
    if (hafen_used() < least || (size && hafen_used() < most && hafen_pct(60))) hafen_p.sump = size > 0 || hafen_used() < least;
    if (hafen_used() < least && hafen_p.upper) hafen_p.crow = true;
    /* the decks: no plan twice; one of them has the great hall */
    int plan[5] = { HAFEN_HALL, HAFEN_ENGINES, HAFEN_CAGE, HAFEN_PENS, HAFEN_COOLERS }; if (!want.safe) b_mix(plan, 5);
    if (size == 2 && !lev) for (int i = 0; i < 2; i++) if (plan[i] == HAFEN_COOLERS || plan[i] == HAFEN_ENGINES) { int j = 4; while (j > 2 && (plan[j] == HAFEN_COOLERS || plan[j] == HAFEN_ENGINES || plan[j] == HAFEN_HALL)) j--; const int t = plan[j]; plan[j] = plan[i]; plan[i] = t; }       /* two decks only, and many cells: the ones that fill theirs best */
    int hall = -1; for (int i = 0; i < 5; i++) if (plan[i] == HAFEN_HALL) hall = i;
    if (hall >= hafen_p.nd) { const int to = hafen_rn(hafen_p.nd), t = plan[to]; plan[to] = HAFEN_HALL; plan[hall] = t; }
    if (hafen_p.sump && hafen_p.nd == 3 && hafen_p.deep > 1 && plan[2] == HAFEN_HALL) { plan[2] = plan[0]; plan[0] = HAFEN_HALL; }           /* its basin needs a level below it */
    const int first = GROUND - 2 - hafen_p.deep; const bool flip = hafen_pct(50);
    for (int i = 0; i < hafen_p.nd; i++) { const int k = 11 + (want.safe ? 0 : b_span(-1, 1)), big = lev == 2 && size < 2 ? 0 : lev == 0 && size == 2 ? 2 : hafen_rn(2); hafen_p.d[i] = (HafenDeck){ plan[i], first - 3 * i, k, big, (i & 1) != flip }; }
    int kinds[8] = { HAFEN_POOL, HAFEN_PUMPS, HAFEN_TURBINE, HAFEN_CRATES, HAFEN_CELLS, HAFEN_LAB, HAFEN_TANKS, HAFEN_PEN }; if (!want.safe) b_mix(kinds, 8);
    for (int i = 0; i < 8; i++) if (kinds[i] != HAFEN_POOL || wet) hafen_p.kinds[hafen_p.nkind++] = kinds[i];
    /* the seals: those that are not in the gate stand one behind the other */
    int kind[4] = { LK_FIELD, LK_KEY, LK_SWITCH, LK_WALL }; if (!want.safe) b_mix(kind, 4);
    for (int s = 0; s < 3; s++) { hafen_p.what[s] = kind[s]; hafen_p.gated[s] = -1; }
    for (int s = 0; s < hafen_p.nin; s++) if (hafen_p.what[s] == LK_WALL) { hafen_p.what[s] = kind[3]; kind[3] = LK_WALL; }           /* a gate looks like a gate */
    for (int s = hafen_p.nin; s < hafen_p.nseal; s++) { if (hafen_p.what[s] == LK_FIELD) hafen_p.what[s] = LK_KEY; hafen_p.gated[s - hafen_p.nin] = s; }
    if (hafen_p.gate != HAFEN_TRENCH && hafen_p.nin == 2 && !hafen_p.sluice && hafen_p.what[0] != LK_FIELD) { if (hafen_p.what[1] == LK_FIELD) hafen_p.what[1] = hafen_p.what[0]; hafen_p.what[0] = LK_FIELD; }          /* two locks close behind each other: one is to see both from afar */
    if (hafen_p.gate == HAFEN_TRENCH) hafen_p.what[0] = LK_FLOOR;
    else if (hafen_p.nin == 2 && hafen_p.what[1] == LK_FIELD) { hafen_p.what[1] = hafen_p.what[0]; hafen_p.what[0] = LK_FIELD; }       /* one sees through the outer one */
    else if (hafen_p.nin == 2 && hafen_p.gate == HAFEN_SILO) hafen_p.what[0] = LK_FIELD;                /* beside a silo one looks into the gate at an angle: through a door one would not see the next one */
    /* where they are broken: the first one deepest down, the next up in the house if there is an upper floor */
    const int last = hafen_p.nd - 1; int at_[3] = { last, last > 0 ? last - 1 : HAFEN_GROUND, 0 };
    if (hafen_p.upper) at_[1 + (hafen_p.nseal > 2 && hafen_pct(50))] = HAFEN_UPPER;
    for (int s = 0; s < 3; s++) hafen_p.at[s] = at_[s];
    if (hafen_p.nin == 2 && hafen_pct(50)) { const int t = hafen_p.at[0]; hafen_p.at[0] = hafen_p.at[1]; hafen_p.at[1] = t; }
    if (hafen_p.nseal == 1 || (size == 2 && !want.puzzles)) hafen_p.at[0] = last;                 /* a large map is worth the way down */
    hafen_p.room = -1; if (hafen_p.house == HAFEN_TWINS && !hafen_p.walk) for (int s = 0; s < hafen_p.nseal; s++) if (hafen_p.at[s] == HAFEN_UPPER) hafen_p.room = hafen_rn(2);
}

/* ---------------------------------------------------------------- the court */
static void hafen_basin(int n)                                      /* basin n of the paper, in rows of equal length: water, or the empty floor of a dry one */
{
    static uint8_t m[MW][MW]; int room = 0; const int deep = hafen_p.deep, z = GROUND;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) m[y][x] = hafen_wet[y][x] == n;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (m[y][x]) {
        int a = x, b = x, e = y; while (m[y][b + 1]) b++;
        for (bool more = true; more && e < 20;) { for (int c = a - 1; c <= b + 1; c++) more &= (m[e + 1][c] != 0) == (c >= a && c <= b); e += more; }
        for (int v = y; v <= e; v++) for (int c = a; c <= b; c++) m[v][c] = 0;
        if (hafen_p.q) { if (room) b_pooladd(a, y, b, e); else room = b_pool(a, y, b, e, z, hafen_p.q); }
        else { const int r = b_room(a, y, b, e, z - deep, deep, R_SKY | R_PLATE | (room ? R_ADD : 0)); if (!room) room = r; b_clear(a, y, b, e, z, z); for (int v = y; v <= e; v++) for (int c = a; c <= b; c++) b_keep(c, v, z); }
    }
    if (hafen_p.basin == HAFEN_ACROSS) for (int y = 1; y < 22; y++) if (hafen_wet[y][11] == n) for (int x = 11 - (hafen_p.ww > 0); x <= 11 + (hafen_p.ww > 0); x++) { b_floor(x, y, x, y, z); b_keep(x, y, z); }       /* a bridge */
    if (room) b_use(room, hafen_p.q ? T_POOL : n == 1 ? T_STORE : T_NEST);
}
static bool hafen_landing(int x, int y)                             /* one may get out of a basin here: in the court, but not on an island */
{
    if (hafen_wet[y][x] || x < 11 - hafen_p.cw || x > 11 + hafen_p.cw || y < hafen_p.p0 - 1 || y > hafen_p.p1 + 1) return false;
    return hafen_p.basin != HAFEN_ISLE || y < hafen_p.p0 || y > hafen_p.p1 || x <= 11 - hafen_p.cw || x >= 11 - hafen_p.ww;
}
static bool hafen_ladder(bool draw)                                      /* steps out of every basin: along its edge if it can be, the same on both sides */
{
    const int deep = hafen_p.deep, len = 2 * deep; const bool both = hafen_p.basin != HAFEN_ACROSS;
    for (int n = 1; n < (both ? 2 : 3); n++) {
        int got = 0, best = -1, bx = 0, by = 0, bd = 0;
        for (int y = 1; y < 22; y++) for (int x = 1; x <= 11; x++) for (int d = 0; d < 4; d++) {         /* x, y: where one gets out, d: the way up */
            if (!hafen_landing(x, y) || (draw && !b_stand(x, y, GROUND)) || (abs(x - 11) < 2 && !(both && d == 1))) continue;
            bool ok = true; int edge = 0; const int e = (d + 1) & 3;
            for (int k = 1; k <= len + 1 && ok; k++) { const int X = x - k * DX[d], Y = y - k * DY[d]; ok = X > 0 && Y > 0 && X < 22 && Y < 22 && hafen_wet[Y][X] == n && (both || X < 10); if (ok && k <= len) edge += hafen_wet[Y + DY[e]][X + DX[e]] != n || hafen_wet[Y - DY[e]][X - DX[e]] != n; }
            if (!ok) continue;
            if (edge > best) { best = edge; got = 0; }
            if (edge == best && lot(&got)) { bx = x; by = y; bd = d; }
        }
        if (!got) FAIL("kein Platz fuer die Beckentreppe");
        if (!draw) continue;
        b_sym(SYM_X);
        if (hafen_p.q) b_poolsteps(bx, by, GROUND, bd); else b_stairs(bx - len * DX[bd], by - len * DY[bd], GROUND - deep, bd, deep);
        b_sym(SYM_NONE);
    }
    return true;
}
static void hafen_court(void)
{
    const int cw = hafen_p.cw, c0 = hafen_p.c0, c1 = hafen_p.c1, z = GROUND, top = hafen_p.top;
    b_fill(0, 0, 22, 22, z, top);                                   /* up to the very edge: so there is room for chambers in the walls */
    b_beat("Ankunft", 0, 1);
    b_clear(11 - cw, c0, 11 + cw, c1, z, 17);
    b_use(b_room(11 - cw, c0, 11 + cw, c1, z, 1, R_SKY | R_PLATE), T_WAY);
    b_sym(SYM_X);
    if (hafen_p.corner) {                                       /* towers in the far corners */
        b_fill(11 - cw - 1, c0 - 2 > 0 ? c0 - 2 : 1, 11 - cw + 1, c0 + (hafen_p.gate == HAFEN_TRENCH ? -1 : 0), z, 14); b_fill(11 - cw, c0 - 1, 11 - cw, c0 - 1, 15, 15); b_put(11 - cw, c0 - 1, 16, 2, P_PIPE);
    }
    b_stain(11 - cw, c1 - 2, 11, c1 - 2, z);
    for (int y = c0; y <= c1; y++) for (int x = y > c1 - 4 ? 7 : 10; x < 12; x++) if (y != c0 || x > 9) b_keep(x, y, z);        /* no hole in the floor and no tree between the arrival and the gate */
    b_sym(SYM_NONE);
}
static void hafen_mast(int x, int y, int h)                         /* a pipe from the bottom of a basin up into the air */
{
    for (int k = 0; k < s_nim; k++) for (int l = -hafen_p.deep; l < h; l++) { const int i = at(k, x, y, GROUND + l); if (i >= 0) s_fl[i] &= (uint8_t)~F_KEEP; }
    b_put(x, y, GROUND - hafen_p.deep, hafen_p.deep + h, P_PIPE);
}
static void hafen_bollards(void)                                    /* low walls to the left and right of the arrival, where the court is so wide that one would look along the house instead of to the gate */
{
    const int y = hafen_p.c1, ahead = y - 2 - (hafen_p.gate == HAFEN_SILO || hafen_p.gate == HAFEN_TERRACE ? hafen_p.c0 + 1 : hafen_p.g);
    if (hafen_p.cw + 1 < ahead) return;
    b_sym(SYM_X); b_fill(8, y - 1, 8, y, GROUND, GROUND); b_put(8, y - 1, GROUND + 1, 1, P_PIPE); b_sym(SYM_NONE);
}
static void hafen_lamps(void)                                       /* masts, columns and what else stands in rows along the basins */
{
    const int cw = hafen_p.cw, z = GROUND, y0 = hafen_p.p0, y1 = hafen_p.p1, look = hafen_rn(4);
    b_sym(SYM_X);
    if (hafen_p.basin == HAFEN_ISLE) {                              /* a cooling tower on each island */
        const int x0 = 11 - cw + 1, x1 = 11 - hafen_p.ww - 1, w = x1 - x0 + 1, h = y1 - y0 + 1, a = (w - 1) / 2, b = (h - 1) / 2;
        for (int l = 1; l <= hafen_p.deep; l++) b_fill(x0 + a, y0 + b, x1 - a, y1 - b, z - l, z - l);
        b_fill(x0 + a, y0 + b, x1 - a, y1 - b, z, 13);
        for (int y = y0 + b; y <= y1 - b; y++) for (int x = x0 + a; x <= x1 - a; x++) b_put(x, y, 14, 2, look & 1 ? P_FIELD : P_PIPE);
    } else if (hafen_p.basin == HAFEN_CHANNEL) {                    /* a colonnade between the way and the channel */
        for (int y = y0; y <= y1; y += 2 + (y1 - y0 > 5)) b_put(11 - hafen_p.ww - 2, y, z, 3 + (look & 1), P_PIPE);
    } else if (hafen_p.basin == HAFEN_ACROSS) {
        for (int y = y0; y <= y1; y += 1) if (hafen_wet[y][9 - hafen_p.ww] && !hafen_wet[y - 1][9 - hafen_p.ww]) for (int x = 9 - hafen_p.ww; x > 11 - cw + 1; x -= 3) hafen_mast(x, y + 1, 2 + (look & 1));
    } else if (look < 3) {                                          /* pipes that stand in the water */
        const int x0 = 11 - cw + 2, x1 = 11 - hafen_p.ww - 2;
        for (int y = y0 + 1; y <= y1 - 1; y += 2) for (int x = x0 + ((y - y0) / 2 & 1); x <= x1; x += 2) {
            bool ok = true; for (int d = 0; d < 4; d++) ok &= hafen_wet[y + DY[d]][x + DX[d]] == hafen_wet[y][x] && kind(b_abs(x + DX[d], y + DY[d], z - 1)) < 0;
            if (ok && hafen_wet[y][x]) hafen_mast(x, y, look == 2 ? 1 + (y1 - y) / 2 : 1 + look);
        }
    }
    b_sym(SYM_NONE);
}

/* ---------------------------------------------------------------- the gate */
static void hafen_step(int x0, int y0, int x1, int y1, int z0, int z1) { for (int z = z0; z <= z1; z++) b_fill(x0, y0, x1, y1, z, z); }
static void hafen_front(void)                                       /* what stands round the gate, before anything is cut into it */
{
    const int g = hafen_p.g, c0 = hafen_p.c0, z = GROUND, far = g > 3 ? g - 3 : 1, look = hafen_rn(3);
    b_sym(SYM_X);
    switch (hafen_p.gate) {
    case HAFEN_PYLONS:
        b_fill(7, g, 8, g + 1, z, 15); b_fill(8, g, 8, g + 1, 16, 16); b_put(7, g + 1, 16, 1, P_PIPE);
        if (look == 0) {                                            /* a lit beam between them */
            hafen_step(9, far, 11, g, z, 13); b_fill(9, g, 11, g, 14, 14);
            for (int x = 9; x < 12; x++) { b_clear(x, g, x, g, 13, 13); b_put(x, g, 13, 1, P_FIELD); b_fill(x, g - 1, x, g - 1, 13, 14); }
        } else if (look == 1) { b_fill(6, g, 6, g + 1, z, 14); b_put(6, g + 1, 15, 1, P_PIPE); for (int x = 9; x < 12; x += 2) b_put(x, g, hafen_p.top + 1, 1 + (x == 11), P_FIELD); }       /* the sky between them, a light on the wall */
        else { b_fill(4, g, 6, g, z, 13); b_fill(5, g, 6, g, 14, 14); b_fill(9, g, 11, g, z, 12); const int on = hafen_p.top + 1; b_put(9, g, on, 3, P_PIPE); b_put(10, g, on, 1, P_PIPE); b_put(11, g, on, 2, P_PIPE); }                 /* organ pipes */
        break;
    case HAFEN_TERRACE: {
        const int tw = hafen_p.cw > 7 ? 5 : 4;
        b_fill(11 - tw, c0, 11, c0 + 1, z, z);
        b_beat("Ankunft", 0, 1);
        b_use(b_room(11 - tw, c0, 11, c0 + 1, z + 1, 1, R_SKY | R_PLATE), T_NONE);
        b_steps(11 - 1, c0 + 3, 11, c0 + 3, z, 0, 1);
        hafen_step(7, far, 11, g, z, 14); b_fill(9, far, 11, g, 15, 15 + (look > 1)); b_put(8, g, 15, 2, P_PIPE);
        b_put(11 - tw + 1, c0, z + 1, 3, P_PIPE);
        break; }
    case HAFEN_BAY:
        b_fill(6, far, 11, g, z, 14); b_fill(8, far, 11, g, 15, 15); b_fill(6, g, 7, g + 2, z, 14); b_fill(10, far, 11, g, 16, 16);
        for (int l = 13; l < 15; l++) for (int x = 10 + (look == 1); x < 12; x++) if (look != 2 || l == 14 || x == 11) { b_clear(x, g, x, g, l, l); b_put(x, g, l, 1, P_FIELD); }          /* a lit window over the gate */
        b_clear(8, g + 2, 11, g + 2, z, 17); b_clear(9, g + 1, 11, g + 1, z, 17); b_room(8, g + 2, 11, g + 2, z, 1, R_SKY | R_PLATE | R_ADD); b_room(9, g + 1, 11, g + 1, z, 1, R_SKY | R_PLATE | R_ADD);
        b_put(7, g + 3, z, 4 + look, P_PIPE); b_put(9, g + 3, z, 3, P_PIPE);
        break;
    case HAFEN_TOWER:
        hafen_step(7, far, 11, g, z, 13); hafen_step(8, far, 11, g, 14, 15); b_fill(9, far, 11, g, 16, 16); b_fill(10, far, 11, g, 17, 17);
        for (int x = 9; x < 12; x++) if (look != 1 || x != 10) { b_clear(x, g, x, g, 15, 15); b_put(x, g, 15, 1, P_FIELD); b_fill(x, g - 1, x, g - 1, 14, 15); }
        if (look) b_put(7, g, 14, 3, P_PIPE);
        b_put(9, g + 1, z, 2, P_PIPE);
        break;
    case HAFEN_SILO:                                                /* a silo in the middle, gates to the left and right of it */
        b_fill(10, far, 11, c0 + 1, z, 16); b_fill(9, far, 11, c0, z, 15); b_put(11, c0 + 1, 17, 1, P_PIPE); b_put(9, c0 + 1, z, 5, P_PIPE);
        for (int l = 13; l < 16; l++) { b_clear(11, c0 + 1, 11, c0 + 1, l, l); b_put(11, c0 + 1, l, 1, P_FIELD); }
        hafen_step(5, far, 8, g, z, 13);
        break;
    default:                                                        /* the trench: a gate that is no more than a bright niche beyond it */
        hafen_step(8, far, 11, g, z, 13 + look); b_put(8, g, 14 + look, 2, P_PIPE); b_fill(10, far, 11, g, 14 + look, 14 + look);
        for (int x = 9; x < 12; x++) if (look != 1 || x != 10) { b_clear(x, g, x, g, 13, 13); b_put(x, g, 13, 1, P_FIELD); b_fill(x, g - 1, x, g - 1, 13, 13); }
    }
    b_sym(SYM_NONE);
}
static void hafen_trench(void)                                      /* where the ships' engines blow: as deep as the first deck, right across the court */
{
    if (hafen_p.gate != HAFEN_TRENCH) return;
    const int cw = hafen_p.cw, t0 = hafen_p.t0, t1 = hafen_p.t1, z = GROUND, zd = hafen_p.d[0].z;
    b_beat("Aussen", 2, 1);
    b_use(b_room(11 - cw, t0, 11 + cw, t1, zd, z - zd, R_SKY | R_PLATE), T_HALL); b_clear(11 - cw, t0, 11 + cw, t1, z, z);
    for (int y = t0; y <= t1; y++) { b_floor(11, y, 11, y, z); b_keep(11, y, z); }
    hafen_p.seal[0] = b_lock(LK_FLOOR, 11, hafen_rn(2) ? t0 : t0 + 1, z, 2);
    b_sym(SYM_X);
    b_put(9, t1 + 1, z, 2, P_PIPE);
    b_shut(11 - cw, t0 - 1, 11, t0 - 1, z);
    b_sym(SYM_NONE);
}
static void hafen_blast(void)                                       /* once the decks are there: nothing of them stands so high in the trench that one could step on it to get across */
{
    if (!hafen_p.t1) return;
    const int cw = hafen_p.cw, t0 = hafen_p.t0, z = GROUND, zd = hafen_p.d[0].z;
    b_clear(11 - cw, t0, 11 + cw, hafen_p.t1, zd + 1, z - 1);
    b_sym(SYM_X); for (int x = 11 - cw + 1; x < 10; x += 3) b_put(x, t0 + 1, zd, 1, P_PIPE); b_sym(SYM_NONE);
}
static void hafen_sluice(void)                                      /* the gate itself: locks, the lock chamber with the guards, the exit */
{
    const int z = hafen_p.zg, x = hafen_p.gx; int y = hafen_p.g, s = hafen_p.gate == HAFEN_TRENCH; const int sign = SG_EXIT; const bool wide = hafen_p.gate != HAFEN_SILO;
    if (s < hafen_p.nin) { hafen_p.seal[s] = b_lock(hafen_p.what[s], x, y, z, 0); b_beside(x, y, z, 0, sign); s++; y--; }
    if (hafen_p.sluice) {
        b_beat("Schleuse", 4, 0);
        const int hw = wide ? 2 : 1; b_use(b_room(x - hw, y - 1, x + hw, y, z, 1, R_PLATE), T_NONE);
        for (int d = -1; d < 2; d += 2) { b_egg(x + d * hw, y - 1, z, 4); if (want.monsters || !wide) b_egg(x + d * hw, y, z, 4); if (want.monsters > 1 && wide) b_egg(x + d, y - 1, z, 4);
            if (wide && y < hafen_p.g) { b_clear(x + 2 * d, y + 1, x + 2 * d, y + 1, z, z); b_put(x + 2 * d, y + 1, z, 1, P_FIELD); } }
        b_shut(x - hw, y - 1, x + hw, y, z); y -= 2;
    } else if (s < hafen_p.nin) { b_way(x, y, x, y, z, R_PLATE); b_shut(x, y, x, y, z); y--; }
    if (s < hafen_p.nin) { hafen_p.seal[s] = b_lock(hafen_p.what[s], x, y, z, 0); y--; }
    if (y == 1) b_clear(x, 0, x, 0, z, z);                          /* the exit wants air behind it at the edge of the map, and closes it by itself */
    b_exit(x, y, z, 2);
    if (hafen_p.gate == HAFEN_SILO) {                               /* its twin leads to a store */
        const int X = 22 - x; b_beat("Lager", 1, 2);
        const int d = hafen_p.g > 3 ? 2 : 1; b_use(b_room(X - 1, hafen_p.g - d, X + 1, hafen_p.g - 1, z, 1, R_PLATE), T_STORE); b_door(X, hafen_p.g, z, 0); hafen_mark(X, hafen_p.g, z, 0, SG_STORE);
    }
    if (!hafen_p.sluice) {                                          /* guards that sleep before the gate; whoever steps up to it wakes them */
        const int X = hafen_p.gate == HAFEN_SILO ? hafen_p.cw : hafen_p.gate == HAFEN_BAY ? 2 : 4, gy = hafen_p.gate == HAFEN_BAY ? hafen_p.g + 2 : hafen_p.c0;
        const bool within = hafen_p.nin == 2 && hafen_p.gate != HAFEN_TRENCH;       /* better still when he already stands between the locks */
        b_sym(SYM_X); const int e = b_lock(LK_EGG, 11 - X, gy, z, 0); b_sym(SYM_NONE); b_plate(e, x, within ? hafen_p.g - 1 : hafen_p.g + 1, z);
    }
}

/* ---------------------------------------------------------------- the control house */
static void hafen_slot(int f, int x, int y, int w, int h, int turn, bool mirror, int o)
{
    if (w < 3 || h < 2 || hafen_p.nslot >= 56) return;
    hafen_p.slot[hafen_p.nslot++] = (HafenSlot){ f, x, y, w, h, turn, o, -1, -1, mirror, false };
}
static void hafen_two(int f, int x, int y, int w, int h, int turn, int o)                /* a slot and its image */
{
    const int n = hafen_p.nslot, across = turn & 1 ? h + 1 : w;
    hafen_slot(f, x, y, w, h, turn, false, o); hafen_slot(f, MW - x - across, y, w, h, (4 - turn) & 3, true, o);
    if (hafen_p.nslot == n + 2) { hafen_p.slot[n].pair = n + 1; hafen_p.slot[n + 1].pair = n; }
}
static void hafen_west(int f, int x, int y, int w, int h) { hafen_two(f, x - h, y, w, h, 3, w / 2); }       /* to the west and east; x: the column of the opening */
static void hafen_foyer(void)
{
    const int fw = hafen_p.fw, h0 = hafen_p.h0, r0 = h0 + 1, h1 = hafen_p.h1, z = GROUND, cw = hafen_p.cw, high = hafen_p.house == HAFEN_BROAD ? 14 : 13, look = hafen_rn(3), tall = !hafen_p.upper;        /* where something lies above it the ceiling is low: a lift needs rock beside it */
    b_fill(0, h0, 22, h1 < 21 ? h1 + 1 : 22, z, high);                /* also the edge of the map: a lift may stand right before it */
    b_beat("Foyer", 0, 3);
    const int r = b_room(11 - fw, r0, 11 + fw, r0 + 2, z, 1 + tall, R_PLATE); b_use(r, T_REST); hafen_p.peace = true;
    b_sym(SYM_X);
    switch (hafen_p.door) {
    case 0: b_door(11, h0, z, 2); for (int x = 11 - fw + 1; x < 10; x++) { b_clear(x, h0, x, h0, z, z + tall); b_put(x, h0, z, 1 + tall, P_FIELD); } break;                       /* glass from wall to wall */
    case 1: b_arch(9, h0, z, 2); b_clear(11, h0, 11, h0, z, z + tall); b_put(11, h0, z, 1 + tall, P_FIELD); break;
    default: b_arch(11, h0, z, 2); b_put(9, h0 - 1, z, 3, P_PIPE);
    }
    if (fw > 3) b_put(11 - fw + 1, r0 + 1, z, 1 + tall, P_PIPE);
    b_fill(1, h0, 11 - cw - 1, h1, high + 1, high + 1 + (look > 0)); b_put(11 - fw, h0, high + 1, 2, P_PIPE);
    b_sym(SYM_NONE);
    if (hafen_p.house == HAFEN_TWINS) {                             /* a tower at each end, lower rooms are stores, the roof between them is a terrace */
        b_sym(SYM_X); b_fill(3, h0, 7, h1, z, 17); b_fill(4, h0, 6, h1, 18, 18);
        b_beat("Nebenraeume", 3, 1); const int t = b_room(4, r0, 6, r0 + 2, z, 1, R_PLATE); b_arch(7, r0 + 1, z, 3); b_sym(SYM_NONE);
        b_use(t, T_NEST); b_use(t + 1, T_STORE); hafen_mark(7, r0 + 1, z, 3, SG_WARN); hafen_mark(15, r0 + 1, z, 1, SG_STORE);
    } else hafen_west(HAFEN_GROUND, 10 - fw, r0, 3, 9 - fw > 5 ? 5 : 9 - fw);
    if (hafen_p.house == HAFEN_ARMS) {                              /* halls along both sides of the court, open to it between the columns */
        const int ya = hafen_p.t1 ? hafen_p.t1 + 1 : hafen_p.c0 + 1, yb = hafen_p.c1;
        b_beat("Aussen", 2, 1); b_sym(SYM_X);
        b_use(b_room(2, ya, 4, yb, z, 1, R_PLATE), T_HALL);
        for (int y = ya + 1; y < yb - 1; y += 2) b_room(5, y, 5, y, z, 1, R_PLATE | R_ADD);
        b_fill(1, ya - 1, 5, h1, z + 1, 14);
        for (int y = ya; y <= yb; y += 3) b_put(5, y, 15, 1, P_PIPE);
        b_arch(3, h0, z, 2); b_way(3, r0, 3, r0 + 1, z, R_PLATE); b_way(3, r0 + 1, 10 - fw, r0 + 1, z, R_PLATE);
        b_sym(SYM_NONE);
        for (int k = 0; k < hafen_p.nslot; k++) hafen_p.slot[k].used = true;       /* the way to the arms runs where the side rooms would be */
    } else if (cw < 8 && !hafen_p.t1) hafen_west(HAFEN_GROUND, 10 - cw, hafen_p.p0, 4, 9 - cw);
}
static void hafen_bridge(void)                                      /* the upper floor: the bridge from which the port was run, the walk along the walls, the platform on top */
{
    const int fw = hafen_p.fw, h0 = hafen_p.h0, r0 = h0 + 1, h1 = hafen_p.h1, z = GROUND + 2, cw = hafen_p.cw, x0 = 11 - cw - 1, c0 = hafen_p.c0;
    if (!hafen_p.upper) return;
    b_beat("Leitstand", 2, 2);
    if (hafen_p.house == HAFEN_TWINS) {
        b_fill(8, h0, 14, h1, z, z); b_fill(3, h1, 19, h1 < 21 ? h1 + 1 : 22, z, z + 1);         /* a lift needs a wall behind it and a roof */
        b_use(b_room(8, r0, 14, r0 + 2, z, 1, R_SKY | R_PLATE), T_HALL); b_clear(8, r0, 14, r0 + 2, z, 17);
        b_sym(SYM_X); b_room(4, r0, 6, r0 + 2, z, 1, R_PLATE);
        for (int x = 8; x < 12; x += 2) { b_clear(x, h0, x, h0, z, z); b_put(x, h0, z, 1, P_FIELD); }          /* the battlement is glass in places */
        b_clear(5, h0, 5, h0, z, z); b_put(5, h0, z, 1, P_FIELD);
        b_sym(SYM_NONE); for (int side = 0; side < 2; side++) if (side != hafen_p.room) b_arch(side ? 15 : 7, r0 + 1, z, side ? 1 : 3); else b_shut(side ? 16 : 4, r0, side ? 18 : 6, r0 + 2, z);
    } else {
        b_fill(0, h0, 22, h1 < 21 ? h1 + 1 : 22, z, z + 2);
        const int tall = hafen_p.door == 0 && !hafen_p.crow, r = b_room(11 - fw, r0, 11 + fw, r0 + 2, z, hafen_p.crow ? 1 : 2, R_PLATE); b_use(r, T_HALL);
        b_sym(SYM_X);
        for (int x = 11 - fw; x < 12; x++) if (hafen_p.door != 2 || ((x - 11) & 1) == 0) { b_clear(x, h0, x, h0, z, z + tall); b_put(x, h0, z, 1 + tall, P_FIELD); }
        b_fill(10, r0 + 1, 11, r0 + 1, z, z); if (fw > 4) b_fill(8, r0 + 1, 8, r0 + 1, z, z);          /* consoles */
        b_sym(SYM_NONE); b_sign(10, r0 + 1, z, SG_EYE); b_sign(12, r0 + 1, z, SG_RAYS);
        hafen_west(HAFEN_UPPER, 10 - fw, r0, 3, 9 - fw > 4 ? 4 : 9 - fw);
    }
    if (hafen_p.walk) {
        const int y1 = c0 - 1, y0 = y1 - 1 < 1 ? 1 : y1 - 1, a = x0 > 2 ? x0 - 1 : 1, bay = (c0 + hafen_p.c1) / 2;
        b_beat("Aussen", 2, 1); b_sym(SYM_X);
        b_fill(0, y0 - 1, x0 + 2, y1 + 1, z, z + 1); b_fill(0, c0 - 2, 0, h1, z, z);
        b_clear(x0, c0, x0, hafen_p.c1, z, 17); b_way(x0, c0, x0, hafen_p.c1, z, R_SKY | R_PLATE);
        b_way(x0, h0, x0, r0 + 1, z, R_PLATE); 
        if (hafen_p.house == HAFEN_TWINS) { if (x0 < 3) b_arch(3, r0 + 1, z, 1); }
        else { b_way(x0, r0 + 1, 10 - fw, r0 + 1, z, R_PLATE); for (int k = 0; k < hafen_p.nslot; k++) if (hafen_p.slot[k].deck == HAFEN_UPPER) hafen_p.slot[k].used = true; }
        if (x0 > 2) { b_clear(x0 - 1, bay, x0 - 1, bay + 1, z, 17); b_room(x0 - 1, bay, x0 - 1, bay + 1, z, 1, R_SKY | R_PLATE | R_ADD); }          /* a bastion half way */
        b_sym(SYM_NONE); b_beat("Nebenraeume", 3, 1); b_sym(SYM_X);
        b_use(b_room(a, y0, x0 + 1, y1, z, 1, R_PLATE), T_GUARD);
        b_sym(SYM_NONE);
    }
    if (hafen_p.crow && hafen_p.house == HAFEN_TWINS) {             /* the top of one of the towers */
        b_site(0, 0, MW, MW, 0, hafen_p.room == 0 || (hafen_p.room < 0 && hafen_rn(2)));
        b_beat("Foyer", 0, 3); b_fill(3, h0, 7, h1 < 21 ? h1 + 1 : 22, z + 2, z + 3);
        b_use(b_room(4, r0, 6, r0 + 2, z + 2, 1, R_PLATE), T_REST); b_clear(5, h0, 5, h0, z + 2, z + 2); b_put(5, h0, z + 2, 1, P_FIELD); b_clear(7, r0 + 1, 7, r0 + 1, z + 2, z + 2); b_put(7, r0 + 1, z + 2, 1, P_FIELD);
        b_end();
    } else if (hafen_p.crow) {
        b_beat("Foyer", 0, 3); b_fill(7, h0, 15, h1, z + 2, z + 2); b_fill(7, h1, 15, h1 < 21 ? h1 + 1 : 22, z + 2, z + 3);
        b_use(b_room(9, r0, 13, r0 + 2, z + 2, 1, R_SKY | R_PLATE), T_REST); b_clear(9, r0, 13, r0 + 2, z + 3, 17);
        b_sym(SYM_X); b_put(8, h0, z + 3, 2, P_PIPE); b_sym(SYM_NONE);
    }
}

/* ---------------------------------------------------------------- the decks. Every one leaves room for wings. They are drawn along the axis x = 11 and may be turned as a whole */
static void hafen_in(int f) { b_site(0, 0, MW, MW, f >= 0 && hafen_p.d[f].turn, false); }
static void hafen_post(int x, int y, int z, int h) { b_put(x, y, z, h, P_PIPE); for (int d = 0; d < 4; d++) if (b_open(x + DX[d], y + DY[d], z)) b_keep(x + DX[d], y + DY[d], z); }
static void hafen_north(int f, int y0, int half, int most) { const int h = y0 - 2 > most ? most : y0 - 2; hafen_slot(f, 11 - half, y0 - 1 - h, 2 * half + 1, h, 0, false, half); }        /* y0: first row of what lies south of it */
static void hafen_south(int f, int y1, int half, int most) { const int h = 20 - y1 > most ? most : 20 - y1; hafen_slot(f, 11 - half, y1 + 1, 2 * half + 1, h, 2, false, half); }
static void hafen_corners(int f, int x0, int y0, int y1, int deep)  /* wings to the west and east of a space whose first column is x0: two on each side, or one */
{
    const int rows = y1 - y0 + 1, w = rows > 11 ? 5 : rows > 8 ? 4 : 3, h = x0 - 2 > deep ? deep : x0 - 2;
    if (rows < 7) { hafen_west(f, x0 - 1, (y0 + y1) / 2 - 1, 3, h); return; }
    hafen_west(f, x0 - 1, y0, w, h); hafen_west(f, x0 - 1, y1 - w + 1, w, h);
}
static void hafen_ring(int xl, int yt, int yb, int z)               /* a passage round something, one cell wide */
{
    b_sym(SYM_X); b_way(xl, yt, 11, yt, z, R_PLATE); b_way(xl, yt + 1, xl, yb - 1, z, R_PLATE); b_way(xl, yb, 11, yb, z, R_PLATE); b_sym(SYM_NONE);
}
static void hafen_hall(int f)                                       /* the pump hall: columns, in its middle a settling basin, tanks or an engine */
{
    const HafenDeck *q = &hafen_p.d[f]; const int z = q->z, big = q->big, sump = hafen_p.sump, hx = want.size || sump ? 4 + (big && want.size == 2) : 3, hy = b_by(4, 6, 6, want.size), k = q->k, x0 = 11 - hx, y0 = k - hy, y1 = k + hy, what = sump ? 0 : 1 + hafen_rn(2);
    b_beat("Hallen", 3, 1);
    b_use(b_room(x0, y0, 22 - x0, y1, z, 2, R_PLATE), T_HALL);
    b_sym(SYM_X);
    const int px = x0 + 1, step = hy > 4 ? 4 : 3;
    for (int s = -1; s < 2; s += 2) for (int y = step / 2; y < hy; y += step) hafen_post(px, k + s * y, z, 2);
    b_sym(SYM_NONE);
    if (what == 0) {                                                /* a settling basin, dry with the rest of the port */
        const int a = hx - 3, u = k - hy + 2, v = k + hy - 2;
        if (want.water) { b_use(b_pool(11 - a, u, 11 + a, v, z, want.water == 2 ? 4 : 2), T_POOL); b_poolsteps(11, v + 1, z, 2); }
        else { b_use(b_room(11 - a, u, 11 + a, v, z - 1, 1, R_SKY | R_PLATE), T_NEST); b_clear(11 - a, u, 11 + a, v, z, z); for (int y = u; y <= v; y++) for (int x = 11 - a; x <= 11 + a; x++) b_keep(x, y, z); b_stairs(11, v - 1, z - 1, 2, 1); }
        if (hy > 4) b_floor(11 - a, k - 1, 11 + a, k - 1, z);
    }
    if (what == 1 && hx > 3) { b_sym(SYM_X); for (int y = k - hy + 2; y + 1 < k + hy; y += 3) { b_fill(10, y, 10, y + 1, z, z); b_put(10, y, z + 1, 1, P_PIPE); b_sign(10, y + 1, z, SG_WARN); } b_sym(SYM_NONE); }
    if (what == 2 || (what == 1 && hx < 4)) { b_fill(11, k - hy + 2, 11, k + hy - 2, z, z); for (int y = k - hy + 2; y <= k + hy - 2; y += 2) b_put(11, y, z + 1, 1, P_FIELD); b_sign(11, k + hy - 2, z, SG_FUSION); b_sign(11, k - hy + 2, z, SG_FUSION); }
    b_beat("Rohrgang", 1, 1);
    const int xl = x0 > 5 ? 5 : 4, any = hafen_rn(3), way = big > 1 && any != 1 ? 2 : any; int top = y0, end = y1;
    if (way != 1 && y1 + 2 < 18) { b_sym(SYM_X); b_way(xl, y1 + 2, 11, y1 + 2, z, R_PLATE); b_arch(x0 + 1, y1 + 1, z, 0); b_sym(SYM_NONE); end = y1 + 2; }
    if (way != 0 && y0 - 2 > 4) { b_sym(SYM_X); b_way(xl, y0 - 2, 11, y0 - 2, z, R_PLATE); b_arch(x0 + 1, y0 - 1, z, 0); b_sym(SYM_NONE); top = y0 - 2; }
    hafen_corners(f, x0, y0, y1, 6);
    hafen_north(f, top, 3 + (big > 0), 5); hafen_south(f, end, 3 + (big > 0), 5);
    if (end > y1 && xl + 4 < 9) hafen_two(f, xl - 3, end + 1, 5, 20 - end > 5 ? 5 : 20 - end, 2, 1);
}
static void hafen_engines(int f)                                    /* two engine rooms, between them a cabin with windows to both */
{
    const HafenDeck *q = &hafen_p.d[f]; const int z = q->z, hy = b_by(3, 4, 4 + (q->big > 0), want.size), k = q->k, x0 = want.size ? 2 : 3, x1 = 7, y0 = k - hy, y1 = k + hy, look = hafen_rn(3);
    b_beat("Hallen", 3, 1); b_sym(SYM_X);
    b_use(b_room(x0, y0, x1, y1, z, 2, R_PLATE), T_HALL);
    if (look == 0) { b_fill(x0 + 2, y0 + 2, x1 - 2, y1 - 2, z, z); for (int y = y0 + 2; y <= y1 - 2; y += 2) b_put(x0 + 2, y, z + 1, 1, P_PIPE); b_sign(x1 - 2, y1 - 2, z, SG_FUSION); }          /* one long engine */
    else if (look == 1) for (int y = y0 + 1; y < y1; y += 3) { b_fill(x0 + 2, y, x1 - 1, y, z, z); b_put(x0 + 2, y, z + 1, 1, P_FIELD); b_sign(x1 - 1, y, z, SG_LASER); }                          /* generators in a row */
    else for (int y = y0 + 1; y <= y1 - 1; y += 2) { hafen_post(x0 + 1, y, z, 2); hafen_post(x1 - 1, y, z, 2); }
    b_sym(SYM_NONE);
    b_beat("Lager", 1, 2);
    b_use(b_room(9, k - 1, 13, k + 1, z, 1, R_PLATE), T_STORE);
    b_sym(SYM_X); b_arch(8, k, z, 1); for (int s = -1; s < 2; s += 2) { b_clear(8, k + s, 8, k + s, z, z); b_put(8, k + s, z, 1, P_FIELD); } b_sym(SYM_NONE);
    b_beat("Rohrgang", 1, 1);
    b_way(8, y0, 14, y0, z, R_PLATE); b_way(8, y1, 14, y1, z, R_PLATE);
    if (hafen_pct(50)) { b_arch(11, y0 + 1 < k - 2 ? k - 2 : k - 2, z, 0); if (y0 + 1 < k - 2) b_way(11, y0 + 1, 11, k - 3, z, R_PLATE); }
    hafen_north(f, y0, 3 + (q->big > 0), 6); hafen_south(f, y1, 3 + (q->big > 0), 6);
    hafen_two(f, x0, y1 + 1, 4, 20 - y1 > 5 ? 5 : 20 - y1, 2, 1);
    { const int h = y0 - 2 > 5 ? 5 : y0 - 2; hafen_two(f, x0, y0 - 1 - h, 4, h, 0, 1); }
}
static void hafen_cage(int f)                                       /* the store of the port police: a cage in the middle, a passage all the way round */
{
    const HafenDeck *q = &hafen_p.d[f]; const int z = q->z, k = q->k, h = want.size ? 4 + (q->big > 1) : 3, x0 = 11 - h, y0 = k - h, y1 = k + h, look = hafen_rn(3), open = hafen_rn(4); int gates = hafen_rn(3); if (want.safe) gates = 2;
    b_beat("Hallen", 3, 1);
    b_use(b_room(x0, y0, 22 - x0, y1, z, 2, R_PLATE), T_HALL);
    for (int y = k - 1; y <= k + 1; y++) for (int x = 10; x < 13; x++) if (x != 11 || y != k) { if (!(x == 11 + DX[open] && y == k + DY[open])) b_put(x, y, z, 2, look == 0 ? P_FIELD : look == 1 ? P_PIPE : (x == 11 || y == k) ? P_FIELD : P_PIPE); }
    b_box(11, k, z, 0, 0); b_keep(11 + DX[open], k + DY[open], z);
    if (h > 3) { b_sym(SYM_XY); b_site(0, k - 11, MW, MW, 0, false); b_sym(SYM_XY); hafen_post(x0 + 1, 11 - h + 1, z, 2); b_end(); b_sym(SYM_NONE); }
    b_beat("Rohrgang", 1, 1);
    const int xl = x0 - 2, yt = y0 - 2, yb = y1 + 2; hafen_ring(xl, yt, yb, z);
    if (gates != 1) { b_arch(11, y0 - 1, z, 0); b_arch(11, y1 + 1, z, 0); }
    if (gates) { b_sym(SYM_X); b_arch(x0 - 1, k, z, 1); b_sym(SYM_NONE); }
    hafen_corners(f, xl, yt, yb, 5); hafen_north(f, yt, 3 + (h > 3), 5); hafen_south(f, yb, 3 + (h > 3), 5);
}
static void hafen_pens(int f)                                       /* quarantine: pens on both sides of a wide passage, one sees through their fronts who is in there; behind them runs a narrow passage for those who feed them */
{
    const HafenDeck *q = &hafen_p.d[f]; const int z = q->z, n = b_by(2, 3, 3 + (q->big > 1), want.size), step = 4, y0 = q->k - (n * step - 1) / 2, y1 = y0 + n * step - 2, w = 4 + (want.size > 0); const bool feed = want.size > 0 || hafen_pct(50); int what[4] = { 0, 1, 0, 2 };
    if (!want.safe) b_mix(what, 4);
    b_beat("Rohrgang", 1, 1);
    b_use(b_room(10, y0, 12, y1, z, 2, R_PLATE), T_HALL);
    for (int side = 0; side < 2; side++) for (int i = 0; i < n; i++) {
        const int y = y0 + i * step, t = what[(i + side * 2) & 3]; b_site(0, 0, MW, MW, 0, side != 0);
        b_beat(t == 1 ? "Lager" : "Nebenraeume", t == 1 ? 1 : 3, t == 1 ? 2 : 1);
        b_use(b_room(9 - w, y, 8, y + 2, z, 1, R_PLATE), t == 1 ? T_STORE : T_NEST);
        b_arch(9, y + 1, z, 3); for (int s = 0; s < 3; s += 2) { b_clear(9, y + s, 9, y + s, z, z); b_put(9, y + s, z, 1, P_FIELD); }
        if (i + 1 < n) b_sign(9, y + 3, z, SG_NO1 + ((i + side * n) & 3));
        if (feed) b_arch(8 - w, y + 1, z, 3);
        b_end();
    }
    if (n > 3) hafen_p.pen = f + 1;
    if (feed) { b_beat("Rohrgang", 1, 1); hafen_ring(7 - w, y0 - 2, y1 + 2, z); b_arch(11, y0 - 1, z, 0); b_arch(11, y1 + 1, z, 0); }
    const int a = feed ? y0 - 2 : y0, b = feed ? y1 + 2 : y1; hafen_north(f, a, 3 + (q->big > 0), 5); hafen_south(f, b, 3 + (q->big > 0), 5);
    if (feed && b < 18) hafen_two(f, 7 - w, b + 1, 5, 20 - b > 4 ? 4 : 20 - b, 2, 1);
}
static void hafen_coolers(int f)                                    /* below the basins: two bundles of pipes behind glass, each with a walk round it */
{
    const HafenDeck *q = &hafen_p.d[f]; const int z = q->z, k = q->k, r = want.size ? 3 : 2, cx_ = 5, look = hafen_rn(3); const bool high = q->big;
    b_beat("Hallen", 3, 1); b_sym(SYM_X);
    b_use(b_room(cx_ - r, k - r, cx_ + r, k + r, z, 2, R_PLATE | (r > 2 ? R_ROUND : 0)), T_HALL);
    for (int y = k - 1; y <= k + 1; y++) for (int x = cx_ - 1; x <= cx_ + 1; x++) if (r > 2 || (x == cx_ && y == k)) b_put(x, y, z, 2, (x == cx_) == (y == k) ? look == 1 ? P_FIELD : P_PIPE : look == 1 ? P_PIPE : P_FIELD);
    b_sym(SYM_NONE);
    b_beat("Rohrgang", 1, 1);
    const int a = cx_ + r + 1, off = r > 2 ? 2 : 1;
    if (look == 2) { b_way(a, k, 22 - a, k, z, R_PLATE); }
    else { b_beat("Lager", 1, 2); b_use(b_room(10, k - off - 1, 12, k + off + 1, z, 1, R_PLATE), T_GEAR); b_beat("Rohrgang", 1, 1); b_sym(SYM_X); for (int s = -1; s < 2; s += 2) { if (a < 9) b_way(a, k + s * off, 8, k + s * off, z, R_PLATE); b_arch(9, k + s * off, z, 1); } b_sym(SYM_NONE); }
    const int yt = k - r - 2, yb = k + r + 2;
    b_sym(SYM_X);
    if (yt > 1 && (high || look == 2)) { b_way(cx_, yt, 11, yt, z, R_PLATE); b_arch(cx_, yt + 1, z, 0); }
    if (yb < 21) { b_way(cx_, yb, 11, yb, z, R_PLATE); b_arch(cx_, yb - 1, z, 0); }
    b_sym(SYM_NONE);
    if (high || look == 2) hafen_north(f, yt, 4, 5); else if (look != 2) hafen_north(f, k - off - 1, 3, 6);
    hafen_south(f, yb, 4, 5);
    hafen_two(f, 2, yb + 1 + (yb >= 21), 5, 20 - yb > 5 ? 5 : 20 - yb, 2, 1);
    { const int y = (high || look == 2) ? yt : k - r, h = y - 2 > 5 ? 5 : y - 2; hafen_two(f, 2, y - 1 - h, 5, h, 0, 3); }
}
static void hafen_deck(int f)
{
    hafen_in(f);
    switch (hafen_p.d[f].plan) {
    case HAFEN_HALL: hafen_hall(f); break;
    case HAFEN_ENGINES: hafen_engines(f); break;
    case HAFEN_CAGE: hafen_cage(f); break;
    case HAFEN_PENS: hafen_pens(f); break;
    default: hafen_coolers(f);
    }
    b_end();
}

/* ---------------------------------------------------------------- ways between two floors, as far from each other as they can be */
static bool hafen_tie(int x, int y, int z)                          /* the foot of a way hangs together with a room already, or a passage is dug to one */
{
    for (int d = 0; d < 4; d++) { const int i = b_abs(x + DX[d], y + DY[d], z); if (i >= 0 && airy(i) && stands(i) && s_rm[i] && !s_lf[i]) return true; }
    return b_join(x, y, z);
}
static bool hafen_ways(int zlow, int zhigh, int y0, int y1, int ways, int most)
{
    int x = 0, n = 0; b_beat("Rohrgang", 1, 1);
    for (int way = 0; way < ways; way++) {
        const bool lift = !s_nlift || hafen_pct(50); const int l0 = n && x < 11 ? 12 : 1, h0 = n && x >= 11 ? 10 : 21; bool ok = false; int a = 0, b = 0;
        for (int t = 0; t < 8 && !ok; t++) {                        /* on the other side, then anywhere; the other kind if there is no room for this one */
            const int l = t & 2 ? 1 : l0, h = t & 2 ? 21 : h0, u = t > 3 ? 1 : y0, v = t > 3 ? 21 : y1; const bool open = hafen_pct(50); int hx = 0, hy = 0;
            if (t > 3 && y0 == 1 && y1 == 21) break;
            b_save(3);
            if (lift != (t & 1)) ok = s_nlift < most && b_findshaft(l, u, h, v, zlow, zhigh, CL_LOW, &a, &b, &hx, &hy);
            else ok = b_findclimb(l, u, h, v, zlow, zhigh, CL_LOW | (open ? CL_OPEN : 0), &a, &b, &hx, &hy) || b_findclimb(l, u, h, v, zlow, zhigh, CL_LOW | (open ? 0 : CL_OPEN), &a, &b, &hx, &hy);
            if (ok && (!s_rm[b_abs(a, b, zlow)] || !s_rm[b_abs(hx, hy, zhigh)] || !hafen_tie(a, b, zlow))) { ok = false; b_undo(3); }          /* the top of a wall is no floor */
        }
        if (ok) { x = a; n++; }
        if (!n) FAIL(zlow > GROUND ? "kein Weg aufs Dach" : zlow == GROUND ? "kein Weg nach oben" : zhigh == GROUND ? "kein Weg unter den Hof" : "kein Weg in der Tiefe");
    }
    return true;
}

/* ---------------------------------------------------------------- the wings. All of them: the free rectangle is 0..w-1, 0..h-1, the opening lies at o, h */
static void hafen_solve(int s, int x, int y, int z)                 /* at the wall in the north: the key on the ground or a button before one's nose */
{
    if (hafen_p.what[s] == LK_KEY) b_key(hafen_p.seal[s], x, y, z); else b_press(hafen_p.seal[s], x, y, z, 0);
    if (b_solid(x - 1, y - 1, z) && b_solid(x + 1, y - 1, z)) { b_sign(x - 1, y - 1, z, SG_EYE); b_sign(x + 1, y - 1, z, SG_EYE); }
}
static int hafen_task(int role) { return role == HAFEN_SEAL ? T_GUARD : role == HAFEN_STORE || role == HAFEN_ARMOURY ? T_STORE : role == HAFEN_PEACE ? T_REST : T_NEST; }
static int hafen_sign(int kind_, int role) { return role == HAFEN_SEAL ? SG_WARN : kind_ == HAFEN_POOL ? SG_WATER : kind_ == HAFEN_CELLS || kind_ == HAFEN_PEN ? SG_HOLD : kind_ == HAFEN_TURBINE ? SG_FUSION : role == HAFEN_NEST ? SG_MONSTER : role == HAFEN_STORE ? SG_STORE : SG_NONE; }
static bool hafen_fits(int kind_, int w, int h, int z)
{
    switch (kind_) {
    case HAFEN_POOL:
        if (!want.water || w < 5 || h < 4 || z < 3 || z >= GROUND) return false;
        { int there = 0; for (int i = (z - 1) * AREA; i < z * AREA; i++) there += airy(i) && stands(i); if (there < 6 && b_levels() >= hafen_p.most) return false; }
        for (int l = 1; l < 3; l++) for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) if (!b_solid(x, y, z - l)) return false;
        return true;
    case HAFEN_LOOP: return w >= 5 && h >= 3;
    case HAFEN_PUMPS: return w >= 5 && h >= 3;
    case HAFEN_TURBINE: return w >= 5 && h >= 4;
    case HAFEN_CRATES: return w >= 4 && h >= 3 && s_ncrate < 18;
    case HAFEN_CELLS: return w >= 7 && w < 10 && h >= 5;
    case HAFEN_TANKS: return w >= 7 && h >= 4;
    case HAFEN_PEN: return w >= 5 && h >= 4;
    default: return true;
    }
}
static void hafen_wing(int kind_, int w, int h, int o, int z, int role, int s)
{
    const int m = w / 2, high = b_high(0, 0, w - 1, h - 1, z, 2), task = hafen_task(role); int r;
    if (kind_ == HAFEN_LOOP) {                                      /* a narrow passage round a tank that glows, or round a block of machines; niches in the outer walls */
        r = b_way(0, h - 1, w - 1, h - 1, z, R_PLATE); b_way(0, h - 2, 0, 0, z, R_PLATE | R_ADD); b_way(w - 1, h - 2, w - 1, 0, z, R_PLATE | R_ADD); b_way(1, 0, w - 2, 0, z, R_PLATE | R_ADD);
        const int look = hafen_rn(3);
        if (look == 1 && w >= 7) b_way(m, h - 2, m, 1, z, R_PLATE | R_ADD);
        else if (h > 4 && w > 4 && role != HAFEN_SEAL) { b_way(m, 1, m, h > 5 ? 2 : 1, z, R_PLATE | R_ADD); if (look && w <= 6) { b_clear(1, h - 2, w - 2, h - 2, z, z); for (int x = 1; x < w - 1; x++) b_put(x, h - 2, z, 1, P_FIELD); } hafen_p.ends++; }       /* round the corner a locker in the block */
        else if (w <= 6) { b_clear(1, 1, w - 2, h - 2, z, z); for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) b_put(x, y, z, 1, look && ((x == 1 || x == w - 2) && (y == 1 || y == h - 2)) ? P_PIPE : P_FIELD); }
        for (int y = 1; y < h - 1; y += 2) { b_niche(0, y, z, 3, SG_NONE); b_niche(w - 1, y, z, 1, SG_NONE); }
        b_use(r, T_CELLS);
        if (role == HAFEN_SEAL) hafen_solve(s, m, 0, z);
        return;
    }
    if (kind_ == HAFEN_COMB) {                                      /* lockers in turn to the left and right */
        r = b_way(o, h - 1, o, 0, z, R_PLATE);
        for (int y = h - 2, n = o > m; y >= 0; y--, n++) { const int d = n & 1 ? 1 : -1, x = o + d; if (x < 0 || x >= w) continue; const int far = x + d >= 0 && x + d < w && hafen_pct(50) ? x + d : x; b_way(x, y, far, y, z, R_PLATE | R_ADD); hafen_p.ends++; }
        b_use(r, T_CELLS);
        if (role == HAFEN_SEAL) hafen_solve(s, o, 0, z);
        return;
    }
    if (kind_ == HAFEN_CELLS) {                                     /* cells to the left and right of a passage */
        r = b_way(o, h - 1, o, 0, z, R_PLATE);
        for (int side = 0; side < 2; side++) for (int y = 0, n = 0; y + 1 < h; y += 3, n++) {
            const int x = side ? o + 2 : o - 3, t = (n + side + (role == HAFEN_STORE)) & 1;
            b_use(b_room(side ? x : 0, y, side ? w - 1 : x + 1, y + 1, z, 1, R_PLATE), role == HAFEN_SEAL ? T_NEST : role == HAFEN_PEACE ? T_REST : t ? T_STORE : T_NEST);
            b_arch(side ? o + 1 : o - 1, y, z, side ? 1 : 3); b_sign(side ? o + 1 : o - 1, y + 1, z, SG_NO1 + ((n + 2 * side) & 3));
        }
        if (role == HAFEN_SEAL) hafen_solve(s, o, 0, z);
        return;
    }
    r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE);
    b_use(r, task);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    switch (kind_) {
    case HAFEN_POOL: {
        const int x1 = w > 9 ? w - 3 : w - 2, x0 = w > 9 ? 2 : 1, p = b_pool(x0, 1, x1, h - 3 > 1 ? h - 2 - (h > 4) : 2, z, 4);
        b_poolsteps(x1 + 1, 1, z, 1); b_use(p, T_POOL);
        if (w > 9) { b_put(0, 0, z, high, P_PIPE); b_put(w - 1, 0, z, high, P_PIPE); }
        break; }
    case HAFEN_PUMPS:
        for (int x = 1; x < w - 1; x += 2) if (x != o || w < 5) { b_put(x, 1, z, high, P_PIPE); if (h > 4) b_put(x, h - 2, z, high, P_PIPE); }
        break;
    case HAFEN_TURBINE: {
        const int x0 = w > 8 ? 3 : 2, y1 = h > 5 ? h - 3 : h - 2;
        b_fill(x0, 1 + (h > 5), w - 1 - x0, y1, z, z); b_sign(x0, y1, z, SG_FUSION); b_sign(w - 1 - x0, y1, z, SG_FUSION);
        if (high > 1) for (int x = x0; x <= w - 1 - x0; x += 2) b_put(x, y1, z + 1, 1, P_PIPE);
        break; }
    case HAFEN_CRATES:
        for (int y = 1; y < h - 1; y += 2) for (int x = 1; x < w - 1; x += 2) if (abs(x - o) > (w > 5) && s_ncrate < 18 && b_open(x, y, z)) b_crate(x, y, z);
        break;
    case HAFEN_TANKS:                                               /* round tanks, a passage between them */
        for (int side = 0; side < 2; side++) for (int y = 1; y + 1 < h; y += 3) { const int x = side ? w - 3 : 1; b_fill(x, y, x + 1, y + 1, z, z); if (high > 1) { b_put(x, y, z + 1, 1, P_PIPE); b_put(x + 1, y + 1, z + 1, 1, P_PIPE); } b_sign(side ? x : x + 1, y, z, SG_WARN); }
        break;
    case HAFEN_PEN:                                                 /* a fence right across, open in one place only */
        for (int x = 0; x < w; x++) if (x != (o > m ? 1 : w - 2)) b_put(x, h - 3, z, 1, x & 1 ? P_PIPE : P_FIELD);
        b_keep(o > m ? 1 : w - 2, h - 3, z);
        break;
    default:
        if (w >= 5 && h >= 3) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); }
        if (w >= 7 && h >= 5) { b_put(1, 3, z, high, P_PIPE); b_put(w - 2, 3, z, high, P_PIPE); }
    }
    if (role == HAFEN_SEAL) hafen_solve(s, m, 0, z);
}
static void hafen_lane(int w, int h, int z, int s)                  /* a crate that has to be pushed onto a switch at the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE);
    b_way(0, 1, 0, 0, z, R_PLATE);
    b_crates(s, 0, 0, z, 1, w - 2);
    b_sign(0, -1, z, SG_PUSH); b_sign(1, 1, z, SG_PUSH);
    b_use(r, T_NEST);
    hafen_p.lane = true;
}
static void hafen_begin(const HafenSlot *q) { hafen_in(q->deck); b_site(q->x, q->y, q->w, q->h + 1, q->turn, q->mirror); }
static void hafen_done(void) { b_end(); b_end(); }
static bool hafen_free(const HafenSlot *q)                          /* is it still rock, with a border round it, and somebody can stand before it? */
{
    const int z = hafen_z(q->deck); bool ok = true;
    hafen_begin(q);
    for (int y = -1; y < q->h && ok; y++) for (int x = -1; x <= q->w && ok; x++) ok = rock(0, x, y, z) && (x < 0 || y < 0 || x == q->w || diggable(0, x, y, z));
    ok = ok && diggable(0, q->o, q->h, z) && standsat(0, q->o, q->h + 1, z);
    hafen_done();
    return ok;
}
static int hafen_narrow(void)                                       /* b_narrow(), but a crate does not turn its room into passages, and a door is no passage */
{
    static uint8_t S[AREA]; int all = 0, thin = 0;
    for (int z = 1; z < MH; z++) {
        for (int a = 0; a < AREA; a++) { const int i = z * AREA + a, k = kind(i); const bool mine = s_rm[i] || (s_fl[i] & F_FIX); S[a] = mine && ((airy(i) && stands(i)) || k == B_PIPE || k == B_SCENERY || (C1[i] & C_MOVES)); all += S[a] || (mine && k >= B_DOOR); }
        for (int a = 0; a < AREA; a++) if (S[a]) {
            const int x = a % MW, y = a / MW; bool wide = false;
            for (int q = 0; q < 4 && !wide; q++) { const int X = x + (q & 1 ? 1 : -1), Y = y + (q & 2 ? 1 : -1); wide = X >= 0 && Y >= 0 && X < MW && Y < MW && S[Y * MW + X] && S[y * MW + X] && S[Y * MW + x]; }
            thin += !wide;
        }
    }
    return all ? thin * 100 / all : 0;
}
static int hafen_blind(void)                                        /* so many blind ends at most: each wants something at its end */
{
    static const int MOST[3][3] = { { 5, 9, 15 }, { 7, 14, 22 }, { 10, 19, 30 } }; return MOST[want.size][want.gear];
}
static int hafen_choose(const HafenSlot *q, int z)                  /* what this wing becomes: the same as the one across, else the kind that has waited longest */
{
    if (q->pair >= 0 && hafen_p.slot[q->pair].used && hafen_p.slot[q->pair].kind >= 0 && hafen_fits(hafen_p.slot[q->pair].kind, q->w, q->h, z)) return hafen_p.slot[q->pair].kind;
    const int thin = hafen_narrow();
    if (thin < 41 && q->w * q->h <= 42 + 14 * (want.size == 2) && hafen_fits(HAFEN_LOOP, q->w, q->h, z) && hafen_pct(thin < 33 ? 60 + 15 * want.size : 35)) return HAFEN_LOOP;
    if (thin < 38 && q->h > 2 && q->o > 0 && q->o < q->w - 1 && hafen_p.ends + q->h <= hafen_blind() * 2 / 3 && hafen_pct(thin < 33 ? 70 : 40)) return HAFEN_COMB;
    for (int k = 0; k < hafen_p.nkind; k++) if (hafen_fits(hafen_p.kinds[k], q->w, q->h, z)) {
        const int c = hafen_p.kinds[k]; for (int j = k; j + 1 < hafen_p.nkind; j++) hafen_p.kinds[j] = hafen_p.kinds[j + 1];
        hafen_p.kinds[hafen_p.nkind - 1] = c; return c;
    }
    return HAFEN_LAB;
}
static void hafen_open(int o, int h, int z, int sign, int gate)     /* the way into a wing: a frame, a door, or a seal */
{
    if (gate >= 0) { hafen_p.seal[gate] = b_lock(hafen_p.what[gate], o, h, z, 0); b_beside(o, h, z, 0, SG_LOCK); return; }
    if (b_cells() > 40 * (s_ndoor + 2) && s_ndoor < 12 && hafen_pct(45)) b_door(o, h, z, 0); else b_arch(o, h, z, 0);
    hafen_mark(o, h, z, 0, sign);
}
static bool hafen_take(int floor, int *out)                         /* a free wing of this floor, large ones first; if there is none, one is dug wherever the rock has room */
{
    int best = -1, score = -1;
    for (int k = 0; k < hafen_p.nslot; k++) { const HafenSlot *q = &hafen_p.slot[k]; if (q->used || q->deck != floor || q->w < 3 || q->h < 3 || !hafen_free(q)) continue; const int v = hafen_rn(40) + (want.size ? q->w * q->h / 2 : 60 - q->w * q->h) + 10 * (q->w > 3); if (v > score) { score = v; best = k; } }
    if (best >= 0) { *out = best; return true; }
    static const int W[4] = { 5, 4, 3, 3 }, H[4] = { 4, 3, 3, 2 }; Spot s; const int z = hafen_z(floor);
    for (int k = 0; k < 4 && hafen_p.nslot < 56; k++) {
        hafen_in(floor); bool there = b_spot(1, 1, 21, 21, z, W[k], H[k], &s); int o = 0; if (there && !s_rm[b_abs(s.x - DX[s.d], s.y - DY[s.d], z)]) there = false; if (there) { o = b_spotsite(&s); b_end(); } b_end();
        if (there) { hafen_slot(floor, s.x0 - (s.d == 1), s.y0 - (s.d == 2), W[k], H[k], s.d, false, o); *out = hafen_p.nslot - 1; return true; }
    }
    return false;
}
/* a way back of its own: a lift from inside the wing, else a door that opens only from within */
static bool hafen_back(int w, int h, int o, int z, int up)
{
    if (s_nlift < 5 && up > z && b_findlift(-1, -1, w, h - 1, z, up, NULL, NULL)) return true;
    int got = 0, bx = 0, by = 0, bd = 0, bn = 0;
    if (s_ndoor > 14 || s_nlock > 9) return false;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int d = 0; d < 4; d++) {
        if (!b_stand(x, y, z) || (s_fl[b_abs(x, y, z)] & (F_FIX | F_TAKEN)) || abs(x - o) + abs(y - h) < 4) continue;
        int n = 1; while (n < 6 && diggable(0, x + n * DX[d], y + n * DY[d], z) && rock(0, x + n * DX[d] + DY[d], y + n * DY[d] + DX[d], z) && rock(0, x + n * DX[d] - DY[d], y + n * DY[d] - DX[d], z)) n++;
        const int X = x + n * DX[d], Y = y + n * DY[d];
        if (n < 2 || n > 5 || !standsat(0, X, Y, z) || (s_fl[b_abs(X, Y, z)] & F_KEEP) || airy(b_abs(x, y, z) - AREA)) continue;
        if (lot(&got)) { bx = x; by = y; bd = d; bn = n; }
    }
    if (!got) return false;
    const int l = b_lock(LK_SWITCH, bx + DX[bd], by + DY[bd], z, bd); b_extra(l);
    if (bn > 2) b_way(bx + 2 * DX[bd], by + 2 * DY[bd], bx + (bn - 1) * DX[bd], by + (bn - 1) * DY[bd], z, R_PLATE);
    b_plate(l, bx, by, z);
    return true;
}
static bool hafen_sealwing(int s, int other)                                   /* a wing where seal s is broken */
{
    static const char *const NAME[3] = { "Fluegel des ersten Schlosses", "Fluegel des zweiten Schlosses", "Fluegel des dritten Schlosses" };
    const int f = other > -9 ? other : hafen_p.at[s], z = hafen_z(f), gate = hafen_p.gated[s], up = f > 0 ? hafen_p.d[f - 1].z : GROUND; const bool key = hafen_p.what[s] == LK_KEY || hafen_p.what[s] == LK_FLOOR;
    if (f == HAFEN_UPPER && hafen_p.walk) {                         /* in the post beside the gate, at the end of the walk; the one on the other side is a store of arms */
        const int side = hafen_rn(2), x0 = 11 - hafen_p.cw - 1, y1 = hafen_p.c0 - 1, y0 = y1 - 1 < 1 ? 1 : y1 - 1; b_site(0, 0, MW, MW, 0, side != 0);
        if (gate >= 0) { hafen_p.seal[gate] = b_lock(hafen_p.what[gate], x0, y1 + 1, z, 0); b_beside(x0, y1 + 1, z, 0, SG_LOCK); b_shut(x0 - 1, y0, x0 + 1, y1, z); }
        if (hafen_p.what[s] == LK_KEY) b_key(hafen_p.seal[s], x0 + 1, y0, z); else b_press(hafen_p.seal[s], x0 + 1, y0, z, 0);
        b_end(); return true;
    }
    if (f == HAFEN_UPPER && hafen_p.room >= 0) {                    /* in the upper room of a tower */
        const int r0 = hafen_p.h0 + 1; b_site(0, 0, MW, MW, 0, hafen_p.room != 0); b_beat(NAME[s], 3, 1); b_use(s_rm[b_abs(5, r0 + 1, z)], T_GUARD);
        hafen_p.what[s] == LK_KEY ? b_key(hafen_p.seal[s], 4, r0 + 2, z) : (void)b_press(hafen_p.seal[s], 4, r0 + 2, z, 2);
        if (gate >= 0) { hafen_p.seal[gate] = b_lock(hafen_p.what[gate], 7, r0 + 1, z, 3); b_beside(7, r0 + 1, z, 3, SG_LOCK); b_shut(4, r0, 6, r0 + 2, z); } else { b_arch(7, r0 + 1, z, 3); hafen_mark(7, r0 + 1, z, 3, SG_WARN); for (int y = r0; y < r0 + 3; y++) for (int x = 4; x < 7; x++) s_fl[b_abs(x, y, z)] &= (uint8_t)~F_SHUT; }
        b_end(); return true;
    }
    if (f >= 0 && hafen_p.pen == f + 1 && gate < 0) {    /* the pens leave no room for a wing: then one of them has it */
        const HafenDeck *q = &hafen_p.d[f]; const int w = 5, y = q->k - 7 + 4 * (hafen_rn(2) ? 3 : 0); hafen_in(f); b_beat(NAME[s], 4, 1); b_use(s_rm[b_abs(8, y, z)], T_GUARD); hafen_p.pen = 0;
        if (hafen_p.what[s] == LK_KEY) b_key(hafen_p.seal[s], 9 - w, y, z); else b_press(hafen_p.seal[s], 9 - w, y, z, 0);
        b_end(); return true;
    }
    int i; if (!hafen_take(f, &i)) {                                /* no room left on this floor: another one */
        if (other > -9) return false;
        if (f == hafen_p.nd - 1 && s_gate) FAIL("nichts zu tun in der Tiefe");
        for (int g = hafen_p.nd - 1; g >= HAFEN_GROUND; g--) if (g != f && hafen_sealwing(s, g)) return true;
        FAIL("zu wenige Fluegel");
    }
    HafenSlot *q = &hafen_p.slot[i];
    b_beat(NAME[s], s ? 3 : 4, 1);
    q->used = true; hafen_begin(q);
    if (want.puzzles && !hafen_p.lane && !key && q->w >= 4 && q->h >= 3 && q->w <= 9) { q->kind = HAFEN_LAB; hafen_open(q->o, q->h, z, SG_PUSH, gate); hafen_lane(q->w, q->h, z, hafen_p.seal[s]); }
    else {
        q->kind = hafen_choose(q, z); hafen_open(q->o, q->h, z, hafen_sign(q->kind, HAFEN_SEAL), gate); hafen_wing(q->kind, q->w, q->h, q->o, z, HAFEN_SEAL, s);
        if (gate < 0) hafen_back(q->w, q->h, q->o, z, up);
    }
    if (gate >= 0) b_shut(-1, -1, q->w, q->h, z);
    hafen_done();
    return true;
}
static bool hafen_wings(void)
{
    int role[8] = { HAFEN_STORE, HAFEN_NEST, HAFEN_ARMOURY, HAFEN_NEST, HAFEN_PEACE, HAFEN_NEST, HAFEN_STORE, HAFEN_NEST };
    for (int s = 0; s < hafen_p.nseal; s++) if (!hafen_sealwing(s, -9)) return false;
    if (!want.safe) b_mix(role, 8);
    int lo, hi, n = 0; b_range(&lo, &hi); const int goal = lo + (hi - lo) * b_by(want.levels > 1 ? -30 : 8, 30, 50, want.size) / 100;
    for (;; n++) {
        int best = -1, score = -1;
        for (int i = 0; i < hafen_p.nslot; i++) { const HafenSlot *q = &hafen_p.slot[i]; if (q->used || !hafen_free(q)) continue; const int v = hafen_rn(30) + (want.size == 2 && !want.levels ? q->w * q->h : 0) + (q->pair >= 0 && hafen_p.slot[q->pair].used ? 100 : 0); if (v > score) { score = v; best = i; } }
        if (best < 0) break;
        HafenSlot *q = &hafen_p.slot[best]; const int c = role[n & 7], z = hafen_z(q->deck);
        if (b_cells() + q->w * q->h > (score >= 100 ? goal + 15 + 25 * want.size : goal)) break;
        b_beat(c == HAFEN_NEST ? "Nebenraeume" : "Lager", c == HAFEN_NEST ? 3 : 1, c == HAFEN_NEST ? 1 : 2);
        q->used = true; hafen_begin(q);
        q->kind = hafen_choose(q, z);
        hafen_open(q->o, q->h, z, hafen_sign(q->kind, c), -1);
        hafen_wing(q->kind, q->w, q->h, q->o, z, c, 0);
        hafen_done();
    }
    return true;
}

/* ---------------------------------------------------------------- what is still missing, in the coordinates of the whole map */
static bool hafen_hidden(void)                                      /* contraband nobody is told about; a crate on a switch or a button far away opens it */
{
    const bool lane = !hafen_p.lane; Spot s = { 0 }, c = { 0 }; int z = 0; bool ok = false;
    for (int f = 0; f < hafen_p.nd && !ok; f++) { z = hafen_p.d[f].z; b_save(2); ok = b_spot(1, 1, 21, 21, z, 1, lane ? 4 : 1, &s); if (!ok) continue;
        const int dx = DX[s.d], dy = DY[s.d], n = lane ? 4 : 1;
        b_way(s.x, s.y, s.x + n * dx, s.y + n * dy, z, R_PLATE); for (int k = 0; k <= n; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
        ok = b_spot(1, 1, 21, 21, z, 3, 2, &c); if (!ok) b_undo(2); }
    if (!ok) { if (lane) FAIL("kein Platz fuer ein Kistenraetsel"); return true; }
    const int dx = DX[s.d], dy = DY[s.d], o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l);
    b_beat("Foyer", 0, 3);
    hafen_wing(HAFEN_LAB, 3, 2, o, z, HAFEN_ARMOURY, 0);
    b_shut(0, 0, 2, 2, z);
    b_end();
    if (lane) { b_crates(l, s.x, s.y, z, s.d, 3); hafen_mark(s.x, s.y, z, s.d, SG_PUSH); hafen_p.lane = true; }
    else b_button(l, s.x + 2 * dx, s.y + 2 * dy, z);
    return true;
}
/* a passage through the rock from one place on a deck to another, with one or two bends or none: a round way, no blind end. pair: the same on the other side of the axis */
static bool hafen_link(int z, bool pair)
{
    static uint8_t end_[MW][MW], dg[MW][MW], rk[MW][MW]; static int from[AREA]; int nf = 0, got = 0, best = 0, bx = 0, by = 0, leg[3][2] = { { 0 } };
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        const int i = b_abs(x, y, z); end_[y][x] = standsat(0, x, y, z) && !(s_fl[i] & (F_KEEP | F_TAKEN)) && s_rm[i] && !s_room[s_rm[i]].sky; dg[y][x] = diggable(0, x, y, z); rk[y][x] = rock(0, x, y, z);
    }
    if (pair) for (int y = 0; y < MW; y++) for (int x = 0; x < 12; x++) { end_[y][x] = end_[y][x] && end_[y][22 - x] && x < 11; dg[y][x] = dg[y][x] && dg[y][22 - x] && x < 10; rk[y][x] = rk[y][x] && rk[y][22 - x]; }
    for (int y = 1; y < 22; y++) for (int x = 1; x < (pair ? 11 : 22); x++) if (end_[y][x]) from[nf++] = y * MW + x;
    #define HAFEN_IN(x, y, d) (dg[y][x] && rk[(y) + DX[d]][(x) + DY[d]] && rk[(y) - DX[d]][(x) - DY[d]])
    #define HAFEN_TAKE(v_, A, a, B, b, C, c) do { const int v = (v_) > 12 ? 12 : (v_); if (v > best) { best = v; got = 0; } if (v == best && lot(&got)) { bx = x; by = y; leg[0][0] = A; leg[0][1] = a; leg[1][0] = B; leg[1][1] = b; leg[2][0] = C; leg[2][1] = c; } } while (0)
    for (int t = 0; t < 70 + 50 * (want.size == 2) && nf; t++) {
        const int at_ = want.safe ? t % nf : b_rn(nf), x = from[at_] % MW, y = from[at_] / MW;
        for (int d = 0; d < 4; d++) {
            int n = 0, X = x + DX[d], Y = y + DY[d];
            while (n < 8 && HAFEN_IN(X, Y, d)) {
                n++; const int fx = X + DX[d], fy = Y + DY[d];
                if (n > 1 && rk[fy][fx]) for (int t1 = 1; t1 < 4; t1 += 2) {
                    const int e = (d + t1) & 3; int m = 0, U = X + DX[e], V = Y + DY[e]; if (!rk[Y - DY[e]][X - DX[e]]) continue;
                    while (m < 8 && HAFEN_IN(U, V, e)) {
                        m++;
                        if (m > 1 && rk[V + DY[e]][U + DX[e]]) for (int t2 = 1; t2 < 4; t2 += 2) {
                            const int f = (e + t2) & 3; int k = 0, P = U + DX[f], Q = V + DY[f]; if (!rk[V - DY[f]][U - DX[f]]) continue;
                            while (k < 8 && HAFEN_IN(P, Q, f)) { k++; P += DX[f]; Q += DY[f]; }
                            if (k && n + m + k < 16 && end_[Q][P]) HAFEN_TAKE(n + m + k, d, n, e, m, f, k);
                        }
                        U += DX[e]; V += DY[e];
                    }
                    if (m > 1 && end_[V][U]) HAFEN_TAKE(n + m, d, n, e, m, 0, 0);
                }
                X += DX[d]; Y += DY[d];
            }
            if (n > 3 && end_[Y][X]) HAFEN_TAKE(n, d, n, 0, 0, 0, 0);
        }
    }
    #undef HAFEN_IN
    #undef HAFEN_TAKE
    if (best < 4) return false;
    b_beat("Rohrgang", 1, 1); if (pair) b_sym(SYM_X);
    for (int k = 0; k < 3 && leg[k][1]; k++) { const int d = leg[k][0], ex = bx + leg[k][1] * DX[d], ey = by + leg[k][1] * DY[d]; b_way(bx + DX[d], by + DY[d], ex, ey, z, R_PLATE | (k ? R_ADD : 0)); bx = ex; by = ey;
        if (k == (leg[2][1] > 0) && best > 7 && hafen_p.gifts < b_by(2, 4, 7, want.gear) + want.size) { b_box(ex, ey, z, 0, 0); hafen_p.gifts += 1 + pair; } }         /* at a bend something lies about */
    b_sym(SYM_NONE);
    return true;
}
static int hafen_size(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i) && stands(i); return n; }
static int hafen_even(int f, int more)                              /* how much of a level has its image across its axis, in percent, once so many cells are added on one side only; 100 for all but the largest */
{
    const int z = hafen_z(f), all = hafen_size(z) + more; int twin = 0, most = 0; const bool turn = f >= 0 && hafen_p.d[f].turn;
    for (int g = -1; g < hafen_p.nd; g++) if (g != f) { const int n = hafen_size(hafen_z(g)); if (n > most) most = n; }
    if (all * 100 < most * 95 || !all) return 100;
    for (int a = 0; a < AREA; a++) { const int i = z * AREA + a, j = turn ? z * AREA + (22 - a / MW) * MW + a % MW : i - 2 * (a % MW) + 22; twin += s_rm[i] && airy(i) && stands(i) && s_rm[j] && airy(j) && stands(j); }
    return twin * 100 / all;
}
static bool hafen_fill(void)                                        /* until the map has its size: chambers in pairs where there are too many passages; passages, lockers and rounds where there are too few */
{
    static const int W[8] = { 7, 6, 5, 5, 4, 3, 3, 3 }, H[8] = { 6, 4, 5, 3, 3, 4, 3, 2 }, TW[7] = { 7, 3, 5, 3, 5, 3, 3 }, TH[7] = { 5, 8, 6, 6, 5, 5, 4 };
    const int nz = hafen_p.nd + 1, blind = hafen_blind(); bool full[2][4][15] = { 0 }; int links[4] = { 0 };
    int lo, hi, no = 0; b_range(&lo, &hi);
    const int goal = lo + (hi - lo) * ((want.size ? 15 : 8) + hafen_rn(30)) / 100;
    for (int k = 0; k < 90 && no < 3 * nz; k++) {
        const int cells = b_cells(), narrow = hafen_narrow(), aim = want.size == 2 && !want.levels ? 44 : cells < lo + 20 ? 41 : 39, c = k % nz, f_ = c - 1, z = hafen_z(f_); const bool single = no >= nz, thin = narrow < aim; bool ok = false; Spot s;
        if ((cells >= goal && !thin) || cells > hi - (want.size ? 50 : 90)) break;
        hafen_in(f_);
        if (thin && links[c] < 11 + 5 * (want.size == 2) && ((k / nz & 1) || no >= nz)) {
            const bool alone = (k & 2 || cells < lo) && hafen_even(f_, 9) > 82;
            ok = c && (hafen_link(z, !alone) || (!alone && hafen_even(f_, 9) > 82 && hafen_link(z, false))); links[c] += ok ? 1 : 4;
        }
        if (!single && !ok) b_sym(SYM_X);
        for (int f = thin ? want.size == 2 ? 8 : 10 : hafen_rn(4); f < (thin ? 15 : 8) && !ok; f++) {
            const int t = f - 8, w = thin ? TW[t] : W[f], h = thin ? TH[t] : H[f]; const bool comb = thin && w == 3;
            if (full[single][c][f] || (comb && hafen_p.ends + (single ? h - 1 : 2 * h - 2) > blind) || (single && hafen_even(f_, thin ? 2 * h : w * h) < 83)) continue;
            if (!b_spot(1, 1, 21, 21, z, w, h, &s)) { full[single][c][f] = true; continue; }
            const int role = (k & 1) || (want.monsters > 1 && (k & 2)) ? HAFEN_NEST : hafen_pct(50) ? HAFEN_STORE : HAFEN_PEACE, o = b_spotsite(&s);
            const int kind_ = comb ? HAFEN_COMB : thin ? HAFEN_LOOP : hafen_fits(HAFEN_PUMPS, w, h, z) && hafen_pct(50) ? HAFEN_PUMPS : HAFEN_LAB;
            b_beat(role == HAFEN_NEST ? "Nebenraeume" : "Lager", role == HAFEN_NEST ? 3 : 1, role == HAFEN_NEST ? 1 : 2);
            b_arch(o, h, z, 0); if (!thin) hafen_mark(o, h, z, 0, hafen_sign(kind_, role));
            hafen_wing(kind_, w, h, o, z, role, 0);
            b_end(); ok = true; memset(full[0][c], 0, sizeof full[0][c]); memset(full[1][c], 0, sizeof full[1][c]);
        }
        b_sym(SYM_NONE); b_end();
        no = ok ? 0 : no + 1;
    }
    return true;
}
static bool hafen_bare(int i)                                       /* nothing to look at within three steps */
{
    const int near = want.size == 2 && !want.levels ? 3 : 4;
    for (int b = -3; b < 4; b++) for (int a = -3; a < 4; a++) { const int x = cx(i) + a, y = cy(i) + b, j = x >= 0 && y >= 0 && x < MW && y < MW ? ci(x, y, cz(i)) : -1; if (abs(a) + abs(b) < near && j >= 0 && (kind(j) == B_PIPE || kind(j) == B_SCENERY || kind(j) == B_REPEL || s_sg[j] || (C1[j] & (C_PANEL | C_MOVES)) || (airy(j) && (C1[j] & C_AUX)))) return false; }
    return true;
}
static void hafen_conduits(void)                                    /* pipes let into the walls of the passages, every few steps */
{
    halls();
    for (int z = 1; z <= GROUND; z++) for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {
        const int i = ci(x, y, z); bool done = false; if (!s_rm[i] || !airy(i) || !stands(i) || s_hall[i] || wetc(i) || (s_fl[i] & (F_SHUT | F_SKY)) || s_room[s_rm[i]].sky || !hafen_bare(i)) continue;
        for (int k = 0; k < 4; k++) {
            const int d = (k + x + y) & 3, e = (d + 1) & 3, X = x + DX[d], Y = y + DY[d], j = ci(X, Y, z);
            if (!diggable(0, X, Y, z) || !rock(0, X, Y, z - 1) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z)) continue;
            dig(j); C1[j] = C_BLOCK | (uint32_t)B_PIPE << 11 | C_FLOOR; s_fl[j] |= F_IN; done = true; break;
        }
        if (!done && !(s_fl[i] & F_FIX) && (x + y) % 3 == 0) C1[i] |= C_FLOOR | 3u << 9;            /* no wall to spare: at least a grating in the floor */
    }
    for (int i = AREA; i < CELLS; i++) if (kind(i) == B_PIPE && kind(i - AREA) < 0) C1[i] |= C_FLOOR;       /* a pipe over the ceiling of a deck stands on a plate: no hole, no water that hangs in the air */
}
static bool hafen_build(void)
{
    static const int PAIR[5][2] = { { 9, 5 }, { 1, 15 }, { 11, 5 }, { 9, 15 }, { 12, 5 } };         /* machines, or what came with the last ship and what hunts it */
    hafen_plan();
    const int p = b_rn(5), shark = b_pct(25); b_family(PAIR[p][0], hafen_p.q >= 4 && shark ? 17 : PAIR[p][1]);
    b_shut(0, 0, 22, 0, GROUND); b_shut(0, 22, 22, 22, GROUND); b_shut(0, 0, 0, 22, GROUND); b_shut(22, 0, 22, 22, GROUND);
    hafen_court(); hafen_front();
    hafen_foyer(); hafen_bridge();
    hafen_trench();
    hafen_basin(1); hafen_basin(2);
    if (!hafen_ladder(true)) return false;
    hafen_lamps(); hafen_bollards();
    hafen_sluice();
    for (int f = 0; f < hafen_p.nd; f++) hafen_deck(f);
    hafen_blast();
    b_start(10, hafen_p.c1 - 1, 12, hafen_p.c1, GROUND, 0);
    if (hafen_p.t1) { b_join(11 - hafen_p.cw, hafen_p.t0 + 1, hafen_p.d[0].z); }
    for (int i = (GROUND + 1) * AREA; i < CELLS - AREA; i++) if (!s_rm[i] && airy(i) && stands(i) && !(s_fl[i] & F_FIX)) s_fl[i] |= F_SHUT;         /* the top of a wall is no floor: nothing leads there */
    if (hafen_p.crow && !hafen_ways(GROUND + 2, GROUND + 4, hafen_p.h0, 21, 1, 5)) return false;
    if (hafen_p.upper && !hafen_ways(GROUND, GROUND + 2, hafen_p.h0, 21, 2, 5)) return false;
    for (int f = 0; f < hafen_p.nd; f++) if (!hafen_ways(hafen_p.d[f].z, f ? hafen_p.d[f - 1].z : GROUND, f ? 1 : hafen_p.h0, 21, 2, 5)) return false;
    if (!want.water) {                                              /* a hatch in the floor of an empty basin */
        int a = 0, b = 0, x = 0, y = 0; const int lo = hafen_p.d[0].z, hi = GROUND - hafen_p.deep; b_save(3); b_beat("Rohrgang", 1, 1);
        if (b_findclimb(1, 1, 21, 21, lo, hi, CL_LOW | CL_OPEN, &a, &b, &x, &y) && (!s_rm[b_abs(x, y, hi)] || !hafen_tie(a, b, lo))) b_undo(3);
    }
    if (!hafen_wings()) return false;
    if (want.puzzles && !hafen_hidden()) return false;
    if (!hafen_fill()) return false;
    hafen_conduits(); b_niches(7, SG_RAYS);
    return b_ok();
}
