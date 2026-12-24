/* The castle in the woods: a timber fort behind a moat, towers, battlements with a walk behind them, and a drawbridge that is up.
 *
 * THE MISSION   one arrives on a meadow before the moat and sees the front, the way out (EXIT beside the gate, over it, or high on the keep) and the gap where the bridge should be. The switch
 *               for the bridge is on this side: under the meadow and the moat lie the old siege galleries. One gets into them by the watch house (winding stairs or a lift) or, when the moat is dry,
 *               from its bottom, and out again by a lift beside the road. A wide moat has two gaps, each with a switch of its own; with "many puzzles" the gate is shut as well.
 *               Bridge down, one sees it from the road: into the court. The last door wants something from the dungeon, the walk on the wall or the hall; with "many puzzles" the innermost part
 *               of the dungeon is locked, too, and what opens it lies on the walk. Behind the last door a guard room without eggs, then the exit.
 * EVERY WING    has a way back of its own: galleries - lift; wall walk - one jumps down into the court or into the moat; dungeon - lift or a second flight of stairs; moat - the ramp.
 * WHAT CHANGES  the ground plan (square with corner towers, cut corners, towers standing in the moat, a long front with two gate towers, a tall house alone in a lake), its size, how wide and deep the
 *               moat is, where the exit is (keep, top of the keep, great hall, over the gate, gallery of the house), gate house or none, the height and the roofs of the towers, a well or a hall
 *               in the court, how far away one arrives, what lines the road; how one gets into the galleries; the rows of spaces below (halls, cells, stores, rings, cisterns, winding passages) and
 *               their order; the dungeon below the court or beside the moat, a deeper level of galleries; which wing holds which solution.
 * HOW           plan, a raster of land, moat and fort, then the bodies on it; the levels below are bands from north to south, each of another kind, linked by openings in the walls between them;
 *               then the ways between the levels, each tried and taken back when something would be cut off (burg_whole, burg_below, burg_round); side rooms until the map has its size; the solutions.
 * HEIGHTS       11 meadow, court, gate; 12 wall walk (13 upper hall of the house); 15 top of the keep, roof; moat 10, 9 or 8; dungeon two below the moat or beside it; galleries three below that.
 *               Stone under the feet shows planks, a plate shows grass. */

enum { BURG_WOOD, BURG_LAND, BURG_MOAT, BURG_FORT };                                                /* what a cell of the raster is */
enum { BURG_SQUARE, BURG_EIGHT, BURG_BASTION, BURG_FRONT, BURG_HOUSE };                             /* ground plans */
enum { BURG_UP = 12 };                                                                              /* the walk on the wall */
enum { BURG_KEEP, BURG_TOP, BURG_PALACE, BURG_BALCONY };                                            /* where the exit is */
enum { BURG_HALL, BURG_ROOMS, BURG_CELLS, BURG_RING, BURG_WIND, BURG_CISTERN, BURG_STORE, BURG_KINDS };         /* the bands below */
typedef struct { int x0, y0, y1, kind; } burg_Band;
static struct {
    int form, x0, y0, y1, cut, side, back, front;   /* the fort: first column, rows, cut corners; how wide the moat is */
    int land, sy;                   /* half the width of the meadow, first row of the four */
    int exit, m, q, k, t, t2;       /* bottom of the moat, quarters of water; dungeon, galleries, the ones below; 0 = none */
    bool high, moatway, twin, pools, lean, piles, tall, stairs, well, walk, porch; int road, rings;        /* top of the keep in use; ...; one gets into the galleries from the moat; two towers beside the gate */
    int nlock, bridge, bridge2, port, last, cellar; /* locks, -1 = none */
    int crown;                      /* how the towers end */
    int court, moat, gx;            /* rooms; where the ramp begins */
    int foot[4][2], head[4][2], feet, wall;           /* where the stairs to the cellar arrive */
    uint8_t a[MW][MW], d[MW][MW];   /* raster; distance from the edge of the fort, 1 = the outer wall */
} burg_;

static int burg_at(int x, int y) { return x < 1 || y < 1 || x > 21 || y > 21 ? BURG_WOOD : burg_.a[y][x]; }
static int burg_d(int x, int y) { return x < 0 || y < 0 || x > 22 || y > 22 ? 0 : burg_.d[y][x]; }

/* ---------------------------------------------------------------- the plan */
static void burg_plan(void)
{
    const int s = want.size, lev = want.levels, wet = want.water; const bool safe = want.safe;
    memset(&burg_, 0, sizeof burg_); burg_.bridge = burg_.bridge2 = burg_.port = burg_.last = burg_.cellar = -1;
    static const int FORM[10] = { BURG_SQUARE, BURG_SQUARE, BURG_EIGHT, BURG_EIGHT, BURG_BASTION, BURG_BASTION, BURG_FRONT, BURG_FRONT, BURG_HOUSE, BURG_HOUSE };
    int f = safe ? BURG_SQUARE : FORM[b_rn(10)];
    burg_.form = f;
    const int r1 = b_rn(2), r2 = b_rn(2), r3 = b_rn(3), r4 = b_rn(5), edge = 15 + (r4 > 1);
    int w = 13 + 2 * r1, d = 9 + r2 + (s > 0);
    burg_.side = 2; burg_.front = 4 + r2;
    switch (f) {
    case BURG_SQUARE: if (s == 2 && r4 & 1) { w = 17; burg_.side = 1; } break;
    case BURG_EIGHT: w = 15; burg_.cut = 3 + (r3 > 1); d = 12; burg_.front = 4; break;
    case BURG_BASTION: w = 13; burg_.side = 3; burg_.front = 4; d = 9 + r1; break;
    case BURG_FRONT: w = s == 2 ? 21 : 17 + 2 * r1; d = 9 + r2 + (s == 2 && r1); burg_.front = 4 + r2; burg_.side = 0; break;
    case BURG_HOUSE: w = r1 ? 11 : 9; d = 8; burg_.side = 4 + (r3 > 1) - (w > 9); burg_.front = 5 + (r3 == 1); break;
    }
    if (f == BURG_HOUSE) { burg_.front = edge - 8 - r2 - !s; burg_.side -= !s; }              /* alone in a wide lake: from afar one sees all of it */
    burg_.y1 = edge - burg_.front; burg_.y0 = burg_.y1 - d + 1; { const int least = f == BURG_BASTION ? 3 : 1; if (burg_.y0 < least) burg_.y0 = least; }
    if (f == BURG_FRONT && (burg_.y0 < 3 || w == 21)) burg_.y0 = 1;    /* nobody falls into the woods behind it */
    burg_.back = f == BURG_FRONT ? 0 : burg_.y0 - 1 > 3 ? 3 : burg_.y0 - 1;
    burg_.x0 = 11 - w / 2; burg_.sy = (f == BURG_SQUARE || f == BURG_EIGHT) && r3 ? edge + 2 : 20 - b_rn(2);        /* near the water only where no tower stands in the way */ burg_.road = b_rn(3); burg_.land = b_by(5, 8, 9, s) + (s == 1 && r1);
    /* the levels */
    burg_.m = wet == 2 ? 9 : wet ? 9 + r1 : 9 - (r1 && !lev); burg_.q = wet == 2 ? 4 : wet ? 2 : 0;
    /* six cells of stairs and shafts make a level of their own. Medium: either the dungeon, or no dungeon but the top of the keep and a cistern */
    const bool cellar = b_pct(60), pool = b_pct(60), court = f != BURG_HOUSE, below = s == 2 || (s && pool); burg_.walk = true;
    if (lev == 2) { burg_.high = true; burg_.k = burg_.m - 2; burg_.t = burg_.k - 3; burg_.t2 = burg_.t - 3; }
    else if (lev == 1 && cellar && s < 2) { burg_.lean = true; burg_.k = burg_.m - 2; burg_.t = burg_.k - 3; }
    else {                                                          /* the cellar beside the moat, a wall between them: no level of its own */
        if (burg_.m == 8 && s && court) burg_.m = 9;
        burg_.t = burg_.m - 3; burg_.lean = true; if (s && court) burg_.k = burg_.m;
        if (lev == 1) { burg_.high = !court || s < 2 || cellar; if (s == 2) burg_.t2 = burg_.t - 3; else burg_.pools = pool && s; }
        else if (below && court) { burg_.walk = false; burg_.t2 = burg_.t - 3; }        /* no way up on the wall, but another level below */
    }
    /* the exit */
    const int e = b_rn(3);
    if (!court) burg_.exit = e ? BURG_BALCONY : BURG_PALACE;
    else if (!burg_.walk) burg_.exit = e ? BURG_KEEP : BURG_PALACE;
    else if (burg_.high) burg_.exit = e == 0 ? BURG_BALCONY : e == 1 && !want.puzzles ? BURG_PALACE : BURG_TOP;
    else burg_.exit = e == 0 ? BURG_KEEP : e == 1 ? BURG_PALACE : BURG_BALCONY;
    if (!want.puzzles && s == 2 && burg_.exit != BURG_TOP && burg_.walk) burg_.exit = BURG_BALCONY;     /* a large map wants a way through the fort */
    if (safe && burg_.walk) burg_.exit = BURG_BALCONY;
    if (lev == 2 && court && burg_.exit == BURG_BALCONY) burg_.pools = true;      /* here the top of the keep is missing */
    burg_.well = court && burg_.exit == BURG_BALCONY && b_rn(2); burg_.piles = b_rn(2); burg_.porch = b_rn(5) > 1; burg_.tall = b_rn(2); burg_.crown = b_rn(3); burg_.moatway = !wet && b_pct(75); burg_.twin = f == BURG_FRONT;
}
static void burg_raster(void)
{
    const int x0 = burg_.x0, y0 = burg_.y0, y1 = burg_.y1, c = burg_.cut, edge = y1 + burg_.front;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const int ax = x < 12 ? x : 22 - x, in = ax - x0, up = y - y0, dn = y1 - y; bool fort = in >= 0 && up >= 0 && dn >= 0 && in + up >= c && in + dn >= c;
        if (burg_.form == BURG_BASTION) { const int t = ax - (x0 - 1); fort |= t >= 0 && t < 4 && ((y >= y0 - 1 && y < y0 + 3) || (y <= y1 + 1 && y > y1 - 3)); }
        if (burg_.form == BURG_HOUSE) { const int t = ax - (x0 - 2); fort |= t >= 0 && t < 3 && y <= y1 + 2 && y >= y1; }
        if (burg_.form == BURG_FRONT && burg_.twin) fort |= ax > 6 && ax < 10 && y == y1 + 1;
        const int s = burg_.side, k = c && s + burg_.back > 2 ? c + 1 : c; bool moat = in >= -s && up >= -burg_.back && y <= edge && in + s + up + burg_.back >= k && in + s + edge - y >= k;
        if (burg_.form == BURG_FRONT) moat = y > y1 && y <= edge;
        burg_.a[y][x] = fort ? BURG_FORT : moat ? BURG_MOAT : y > edge && ax >= 11 - burg_.land ? BURG_LAND : BURG_WOOD;
    }
    const int foot = 11 - burg_.m > 2 ? 2 : 3; burg_.gx = foot;
    for (int x = foot; x <= 22 - foot; x++) if (burg_.a[edge][x] != BURG_FORT) burg_.a[edge][x] = BURG_MOAT;       /* the row where the ramp ends */
    for (int k = 1; k < 9; k++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_.a[y][x] == BURG_FORT && !burg_.d[y][x]) {
        bool near = false; for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) near |= k == 1 ? burg_at(x + a, y + b) != BURG_FORT : burg_d(x + a, y + b) == k - 1;
        if (near) burg_.d[y][x] = (uint8_t)k;
    }
}

/* ---------------------------------------------------------------- the ground */
typedef bool (*burg_Is)(int x, int y);
static bool burg_island(int x, int y) { return burg_at(x, y) == BURG_LAND; }
static bool burg_ismoat(int x, int y) { return burg_at(x, y) == BURG_MOAT; }
static bool burg_iscourt(int x, int y) { return burg_d(x, y) > 2; }
static bool burg_iswalk(int x, int y) { return burg_d(x, y) == 1 || burg_d(x, y) == 2; }
static int burg_rows(burg_Is is, int z, int h, unsigned how, int room)       /* every cell of a kind, in one room */
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (is(x, y)) {
        int e = x; while (e < 21 && is(e + 1, y)) e++;
        const int r = b_room(x, y, e, y, z, h, how | (room ? R_ADD : 0)); if (!room) room = r;
        x = e;
    }
    return room;
}
static void burg_ground(void)
{
    const int g = GROUND, edge = burg_.y1 + burg_.front, m = burg_.m, n = g - m;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_.a[y][x] == BURG_WOOD) b_put(x, y, g, 1, P_STATUE);
    for (int i = GROUND * AREA; i < CELLS; i++) if ((cx(i) == 0 || cy(i) == 0 || cx(i) == MW - 1 || cy(i) == MW - 1) && !C1[i]) C1[i] = C_OPAQUE;       /* the sky begins at the edge: nobody is counted who would walk there */
    b_beat("Wiese", 0, 1);
    b_use(burg_rows(burg_island, g, 1, R_SKY | R_PLATE, 0), T_WAY);
    b_beat("Graben", 2, 1);
    burg_.moat = burg_rows(burg_ismoat, m, g + 1 - m, R_SKY | (burg_.q ? 0 : R_PLATE), 0);
    /* the ramp: a cutting in the bank, its foot at the bottom of the moat */
    const int y = edge + 1; b_site(0, 0, 23, 23, 0, true);          /* on the side of the lift, the watch house needs the other one */
    const int fx = burg_.gx;
    b_clear(fx, y, fx + 2 * n, y, g, g);
    b_room(fx, y, fx, y, m, n + 1, R_SKY | R_ADD);
    for (int k = 1; k <= 2 * n; k++) b_clear(fx + k, y, fx + k, y, m + (k - 1) / 2, g);
    b_stairs(fx + 1, y, m, 1, n);
    for (int x = fx + 2 * n + 1; x <= 11; x++) if (burg_.a[y][x] == BURG_WOOD) { b_clear(x, y, x, y, g, g); b_room(x, y, x, y, g, 1, R_SKY | R_PLATE); }
    b_end();
    b_use(burg_.moat, burg_.q > 3 ? T_POOL : T_HALL);
    if (burg_.q > 3) s_room[burg_.moat].wet = true;
    if (burg_.q) b_flood(burg_.moat, burg_.q);
}

/* ---------------------------------------------------------------- the bodies of the fort */
static void burg_roof(int x0, int y0, int x1, int y1, int z)        /* how a tower ends */
{
    const bool wide = x1 - x0 > 1 && y1 - y0 > 1;
    if (burg_.crown == 0) { b_fill(x0, y0, x1, y1, z, z); if (wide) b_fill(x0 + 1, y0 + 1, x1 - 1, y1 - 1, z + 1, z + 1); }
    else if (burg_.crown == 1) { b_put(x0, y0, z, 1, P_STONE); b_put(x1, y0, z, 1, P_STONE); b_put(x0, y1, z, 1, P_STONE); b_put(x1, y1, z, 1, P_STONE); }
    else { b_put(x0, y0, z, 1, P_PIPE); b_put(x1, y0, z, 1, P_PIPE); b_put(x0, y1, z, 1, P_PIPE); b_put(x1, y1, z, 1, P_PIPE); b_fill(x0, y0, x1, y1, z + 1, z + 1); if (wide) b_fill(x0 + 1, y0 + 1, x1 - 1, y1 - 1, z + 2, z + 2); }
}
/* a tower on the wall, `high` levels above the walk: a chamber, two openings (x, y, direction) */
static void burg_turret(int x0, int y0, int x1, int y1, int high, int ax, int ay, int ad, int bx, int by, int bd)
{
    b_fill(x0, y0, x1, y1, BURG_UP, BURG_UP + high - 1);
    if (!burg_.walk) { burg_roof(x0, y0, x1, y1, BURG_UP + high); return; }
    b_use(b_room(x0 + 1, y0 + 1, x1 - 1, y1 - 1, BURG_UP, 1, 0), T_GUARD);
    if (ax) b_arch(ax, ay, BURG_UP, ad);
    b_arch(bx, by, BURG_UP, bd);
    burg_roof(x0, y0, x1, y1, BURG_UP + high);
}
static void burg_walls(void)                                        /* a wall two cells thick and one level high, the walk on top of it behind battlements */
{
    const int g = GROUND, y1 = burg_.y1, f = burg_.form;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_.a[y][x] == BURG_FORT) b_fill(x, y, x, y, g, g + (f == BURG_HOUSE));
    if (f == BURG_HOUSE) return;
    b_beat("Burghof", 2, 1);
    const bool lawn = b_pct(50);
    burg_.court = burg_rows(burg_iscourt, g, 2, R_SKY | (lawn ? R_PLATE : 0), 0); b_use(burg_.court, T_HALL);
    b_room(11, y1 - 1, 11, y1 - 1, g, 1, R_ADD);
    b_beat("Wehrgang", 2, 1);
    if (burg_.walk) b_use(burg_rows(burg_iswalk, BURG_UP, 1, R_SKY, 0), T_HALL);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_d(x, y) == 1 && ((x + y) ^ (11 + y1)) & 1) if ((abs(x - 11) > 2 || y < y1)) b_put(x, y, BURG_UP, 1, P_STONE);
    if (burg_.piles) for (int x = burg_.x0 + 1; x < 9; x += 2) if (burg_d(x, y1) == 1 && burg_at(x, y1 + 1) == BURG_MOAT) { b_put(x, y1 + 1, burg_.m, g + 1 - burg_.m, P_PIPE); b_put(22 - x, y1 + 1, burg_.m, g + 1 - burg_.m, P_PIPE); }
}
static void burg_corners(void)                                      /* a gap between merlons that belongs to nobody: one could fall in and never get out */
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_d(x, y) == 1 && b_stand(x, y, BURG_UP)) { bool alone = true; for (int d = 0; d < 4; d++) alone &= !b_stand(x + DX[d], y + DY[d], BURG_UP); if (alone && !(s_fl[b_abs(x, y, BURG_UP)] & F_FIX)) b_fill(x, y, x, y, BURG_UP, BURG_UP); }
}
static void burg_exitdoor(int x, int y, int z, int d);
static void burg_turrets(void)                                      /* with the exit over the gate the walk between the front towers is behind the last lock: the east tower has no opening to it */
{
    const int x0 = burg_.x0, y0 = burg_.y0, y1 = burg_.y1, f = burg_.form, o = f == BURG_BASTION; const bool balcony = burg_.exit == BURG_BALCONY;
    b_beat("Tuerme", 3, 2); b_sym(SYM_X);
    if (f == BURG_SQUARE || o) burg_turret(x0 - o, y0 - o, x0 + 2, y0 + 2, 1 + (burg_.tall || o), burg_.well || (x0 < 6 && (burg_.exit == BURG_TOP || burg_.exit == BURG_KEEP)) ? x0 + 2 : 0, y0 + 1, 1, x0 + 1, y0 + 2, 2);
    const bool shut = balcony && want.puzzles, corner = f == BURG_SQUARE || o, side = f == BURG_FRONT && x0 < 4;
    for (int e = 0; e < 1 + shut; e++) {                            /* each side for itself when they differ */
        if (shut) { b_sym(SYM_NONE); b_site(0, 0, 23, 23, 0, e); }
        if (corner || side) burg_turret(x0 - o, y1 - 2, x0 + 2, y1 + o, 1 + burg_.tall, corner && shut ? 0 : x0 + 2, y1 - 1, 1, x0 + 1, y1 - 2, 0);
        if (corner && shut && !e) burg_exitdoor(x0 + 2, y1 - 1, BURG_UP, 1);
        if (f == BURG_FRONT) { burg_turret(7, y1 - 2, 9, y1 + 1, 1 + burg_.tall, shut ? 0 : 7, y1 - 1, 3, 9, balcony ? y1 : y1 - 1, 1); if (shut && !e) burg_exitdoor(7, y1 - 1, BURG_UP, 1); }
        if (f == BURG_EIGHT && shut) { b_fill(8, y1 - 2, 8, y1, BURG_UP, BURG_UP + 1); if (!e) burg_exitdoor(8, y1 - 1, BURG_UP, 1); }
        if (shut) b_end();
    }
    if (shut) { const int x = f == BURG_FRONT ? 9 : f == BURG_EIGHT ? 8 : x0 + 2; b_fill(x, y1 - 2, 22 - x, y1 - 2, BURG_UP, BURG_UP); }      /* nobody jumps across a corner of the court */
    b_sym(SYM_NONE);
    if (balcony) return;
    if (f != BURG_FRONT && burg_.exit != BURG_TOP && burg_.porch) {                /* a gate house over the way in */
        b_fill(9, y1 - 2, 13, y1, BURG_UP, BURG_UP + 1);
        if (burg_.walk) { b_use(b_room(10, y1 - 1, 12, y1 - 1, BURG_UP, 1, 0), T_REST); b_arch(9, y1 - 1, BURG_UP, 1); b_arch(13, y1 - 1, BURG_UP, 3); }
        burg_roof(9, y1 - 2, 13, y1, BURG_UP + 2);
    }
}
static int burg_what(void) { static const int KIND[4] = { LK_KEY, LK_FIELD, LK_KEY, LK_SWITCH }; for (int l = 0; l < s_nlock; l++) if (s_lock[l].what == LK_FIELD) return b_rn(2) ? LK_KEY : LK_SWITCH; return want.safe ? LK_KEY : KIND[b_rn(4)]; }
static void burg_exitdoor(int x, int y, int z, int d)               /* the last door, if there is one */
{
    if (want.puzzles) { const int what = burg_what(); burg_.last = b_lock(what, x, y, z, d); } else b_arch(x, y, z, d);
    if (burg_.exit != BURG_BALCONY) b_beside(x, y, z, d, SG_EXIT); else if (want.puzzles) b_beside(x, y, z, d, SG_LOCK);
}
static void burg_balcony(void)                                      /* over the gate: the exit looks out to those who arrive */
{
    const int y1 = burg_.y1, z = BURG_UP;
    b_fill(10, y1 - 2, 12, y1 - 1, z, z + 2); b_fill(11, y1 - 2, 11, y1 - 1, z + 3, z + 3);
    for (int x = 9; x < 14; x++) b_keep(x, y1, z);
    b_exit(11, y1 - 1, z, 2);
}
/* stairs between walls, a door at their side: the only way up. x: their column, ys: the foot, they climb n levels to the north; e: the side of the door */
static void burg_flight(int x, int ys, int e, int n, bool locked)
{
    const int g = GROUND, top = ys - 2 * n - 1;
    b_fill(x + e, top, x + e, ys + 1, g, g + n - 1); b_fill(x, ys + 1, x, ys + 1, g, g + n - 1); b_fill(x - e, top, x - e, ys + 1, g, g + n - 1); b_fill(x, top, x, top, g, g + n - 1);
    b_room(x, ys, x, ys, g, 1, 0);
    if (burg_.form != BURG_HOUSE) b_room(x, top, x, top, BURG_UP, 1, R_SKY);
    for (int y = top; y < ys + 1; y++) if (burg_.form != BURG_HOUSE && burg_d(x - 1, y) == 1 && !b_open(x - 1, y, BURG_UP) && !(s_fl[b_abs(x - 1, y, BURG_UP)] & F_FIX) && !b_solid(x - 1, y, BURG_UP + 1)) b_room(x - 1, y, x - 1, y, BURG_UP, 1, R_SKY);      /* one gets past the stairwell */
    b_stairs(x, ys - 1, g, 0, n);
    if (locked) burg_exitdoor(x + e, ys, g, e > 0 ? 3 : 1); else b_arch(x + e, ys, g, e > 0 ? 3 : 1);
}
static bool burg_round(void)                                        /* once there are stairs to it: every place in the fort is reached with all locks open, the walk on both sides, too */
{
    if (!burg_.stairs) return true;
    int lost[8], n = 0; kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, DRY);
    for (int i = GROUND * AREA; i < 16 * AREA; i++) if (s_rm[i] && s_vis[i] < 0 && burg_at(cx(i), cy(i)) == BURG_FORT && airy(i) && stands(i)) {
        if (cz(i) != BURG_UP || burg_d(cx(i), cy(i)) > 2 || s_fl[i] & F_FIX || n > 7) return false;
        lost[n++] = i;                                              /* a gap in the battlements that nobody gets to */
    }
    for (int k = 0; k < n; k++) b_fill(cx(lost[k]), cy(lost[k]), cx(lost[k]), cy(lost[k]), BURG_UP, BURG_UP);
    return true;
}
static uint8_t burg_in[MW][MW];
static bool burg_whole(int hx, int hy)                                        /* everything on the ground of the fort still hangs together with the gate */
{
    #define in burg_in
    static int q[AREA]; const int g = GROUND, y1 = burg_.y1; int h = 0, t = 0; memset(in, 0, sizeof in);
    q[t++] = (y1 - 1) * MW + 11; in[y1 - 1][11] = 1;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (burg_at(x, y) != BURG_FORT || in[y][x] || !b_open(x, y, g) || !b_stand(x, y, g)) continue; in[y][x] = 1; q[t++] = y * MW + x; } }
    if (hx && !in[hy][hx]) return false;
    for (int k = 0; k < burg_.feet; k++) if (!in[burg_.head[k][1]][burg_.head[k][0]]) return false;
    int lost[AREA], n = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_at(x, y) == BURG_FORT && b_stand(x, y, g) && !in[y][x] && !stairlo(b_abs(x, y, g)) && s_rm[b_abs(x, y, g)] == burg_.court) lost[n++] = y * MW + x;
    if (n > 16) return false;
    for (int k = 0; k < n; k++) { if (s_fl[g * AREA + lost[k]] & (F_FIX | F_KEEP)) return false; b_fill(lost[k] % MW, lost[k] / MW, lost[k] % MW, lost[k] / MW, g, g + (burg_d(lost[k] % MW, lost[k] / MW) > 2)); }      /* a corner that has been cut off is wall, a post in it, too */
    for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) if (burg_d(x, y) > 1 && kind(b_abs(x, y, g)) == B_PIPE && !in[y - 1][x] && !in[y + 1][x] && !in[y][x - 1] && !in[y][x + 1]) b_fill(x, y, x, y, g, g);
    #undef in
    return true;
}
static bool burg_findstep(int x0, int x1, int *px, int *py, int *pd)          /* three cells of court in a row, the walk behind them */
{
    int n = 0; const int g = GROUND, u = BURG_UP;
    for (int y = 2; y < 21; y++) for (int x = x0; x <= x1; x++) for (int d = 0; d < 4; d++) {
        bool ok = true;
        for (int k = 0; k < 3 && ok; k++) { const int X = x + k * DX[d], Y = y + k * DY[d]; ok = X != 11 && burg_d(X, Y) > 2; if (ok) { const int i = b_abs(X, Y, g); ok = i >= 0 && b_stand(X, Y, g) && !(s_fl[i] & F_KEEP) && b_open(X, Y, u); } }
        const int X = x + 3 * DX[d], Y = y + 3 * DY[d], w = burg_d(X, Y); const int e = d & 1 ? 0 : 1;
        ok = ok && X != 11 && !(burg_.exit == BURG_BALCONY && Y > burg_.y1 - 3) && (b_stand(X, Y, u) || (w == 3 && b_open(X, Y, u) && b_open(X, Y, g) && !(s_fl[b_abs(X, Y, g)] & F_KEEP) && (b_stand(X + DX[e], Y + DY[e], u) || b_stand(X - DX[e], Y - DY[e], u))));
        if (ok && lot(&n)) { *px = x; *py = y; *pd = d; }
    }
    return n > 0;
}
static void burg_step(int x, int y, int d)
{
    const int X = x + 3 * DX[d], Y = y + 3 * DY[d], g = GROUND, u = BURG_UP;
    if (!b_stand(X, Y, u)) { b_fill(X, Y, X, Y, g, g); b_room(X, Y, X, Y, u, 1, R_SKY); }
    b_stairs(x + DX[d], y + DY[d], g, d, 1);
}
static bool burg_openstairs(void)                                   /* from the court up to the walk; the lock before the exit over the gate parts the walk, then each side has its own */
{
    b_save(1); burg_.stairs = true;
    for (int t = 0; t < 9; t++) {
        const bool must = burg_.exit == BURG_BALCONY && want.puzzles, two = must || (t < 3 && (want.size > 0 || b_pct(50))); int x, y, d, X, Y, D;
        if (!burg_findstep(2, 10, &x, &y, &d)) { if (must || !burg_findstep(12, 20, &x, &y, &d)) return false; }
        X = 22 - x; Y = y; D = d & 1 ? d ^ 2 : d; burg_step(x, y, d);
        if (two && t > 4 && !burg_findstep(12, 20, &X, &Y, &D)) { b_undo(1); continue; }        /* first the same on both sides, then as it fits */
        if (two) burg_step(X, Y, D);
        if (!s_bad && burg_whole(x, y) && (!two || burg_in[Y][X]) && burg_round()) return true;
        b_undo(1);
    }
    return false;
}
static bool burg_free(int x, int y) { const int i = b_abs(x, y, GROUND); return (hard(i) && !shaftat(i)) || (!(s_fl[i] & F_KEEP) && s_rm[i] == burg_.court && airy(i)) || kind(i) == B_PIPE; }        /* wall or court, but no room of a building */
static bool burg_anyflight(bool locked)                             /* the stairs between walls, wherever the court has room for them */
{
    b_save(1);
    for (int t = 0; t < 6; t++) {
        int n = 0, bx = 0, by = 0;
        for (int y = 5; y < 21; y++) for (int x = 2; x < 9; x++) {
            const int w = burg_d(x, y - 3); bool ok = burg_d(x + 1, y) > 1 && burg_d(x + 2, y) > 1 && b_stand(x + 2, y, GROUND) && (w == 2 || (w == 3 && burg_d(x - 1, y - 3) == 2)) && b_stand(w == 2 ? x : x - 1, y - 3, BURG_UP);
            for (int k = -3; k < 2 && ok; k++) ok = burg_d(x, y + k) > (k < 1) && burg_d(x - 1, y + k) && burg_d(x + 1, y + k) && x + 1 < 11 && !(s_fl[b_abs(x + 1, y + k, GROUND)] & F_KEEP) && !(s_fl[b_abs(x - 1, y + k, GROUND)] & F_KEEP) && (k > 0 || (burg_free(x, y + k) && !b_solid(x, y + k, BURG_UP)));
            if (ok && lot(&n)) { bx = x; by = y; }
        }
        if (!n) return false;
        burg_flight(bx, by, 1, 1, locked);
        if (!s_bad && burg_whole(bx + 2, by) && burg_round()) return true;
        b_undo(1); if (locked) burg_.last = -1;
    }
    return false;
}
static bool burg_join(int x, int y, int z)                          /* b_join() says no when there is nothing but the room the cell lies in already */
{
    const int i = b_abs(x, y, z); int same = 0; for (int a = z * AREA; a < (z + 1) * AREA && s_rm[i]; a++) same += s_rm[a] == s_rm[i] && airy(a);
    return same > 1 || b_join(x, y, z);
}

static bool burg_below(int x, int y, int z)                         /* everything on the level of the cellar hangs together with this cell, but what lies behind the lock */
{
    static uint8_t in[MW][MW]; static int q[AREA]; int h = 0, t = 0; memset(in, 0, sizeof in); q[t++] = y * MW + x; in[y][x] = 1;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int X = a % MW + DX[d], Y = a / MW + DY[d], i = b_abs(X, Y, z); if (i < 0 || in[Y][X] || hard(i) || (s_fl[i] & F_SHUT) || s_lk[i] || stairlo(i) || (kind(i) >= 0 && kind(i) < B_DOOR)) continue; in[Y][X] = 1; q[t++] = Y * MW + X; } }
    for (int Y = burg_.y0; Y < 22; Y++) for (int X = 1; X < 22; X++) { const int i = b_abs(X, Y, z); if (!in[Y][X] && s_rm[i] && s_rm[i] != burg_.moat && airy(i) && !(s_fl[i] & F_SHUT) && !stairlo(i)) return false; }
    return t > 1;
}
/* the stairs to the cellar lie in the wall: down along the side of the court, the last cells of them already below the moat; they climb to the north */
static bool burg_cellar(void)
{
    const int g = GROUND, k = burg_.k, n = g - k, two = 0; int made = 0, first = b_rn(2); b_save(1);
    bool no[MW][MW] = { { false } };
    for (int s = 0, t = 0; s < 2 && made < 1 + two; t < 5 ? t++ : (s++, t = 0)) {
        int num = 0, bx = 0, by = 0; const bool right = s ^ first;
        for (int x = burg_.x0 + 1; x < 9; x++) for (int y = burg_.y0 + 1; y + 2 * n + 1 < 18; y++) {       /* the head */
            const int hx = right ? 22 - x : x; bool grass = false, ok = !no[y][hx] && burg_d(x, y) > 1 && burg_d(x, y) < 5 && !(s_fl[b_abs(hx, y, g)] & F_FIX) && !(s_fl[b_abs(hx, y, g)] & F_KEEP) && burg_free(hx, y) && burg_free(hx, y + 1) && burg_free(hx, y + 2) && (b_stand(hx, y, g) || b_stand(hx + (right ? -1 : 1), y, g) || b_stand(hx, y - 1, g));
            if (ok) { const int i = b_abs(hx, y + 2 * n + 1, k); ok = i >= 0 && !(s_fl[i] & F_FIX) && !(k == burg_.m && burg_d(x, y + 2 * n + 1) < 2) && y + 2 * n - 1 > burg_.wall; }       /* beside the moat its foot has to stay behind the wall */
            for (int q = 1; q <= 2 * n && ok; q++) { const int z = g - (q + 1) / 2, i = b_abs(hx, y + q, z + 1); ok = i >= 0 && !(s_fl[i] & F_FIX) && !(s_fl[i - AREA] & F_FIX) && !(z + 1 < g && s_fl[i + AREA] & F_FIX) && !(z + 1 == g && s_fl[i] & F_KEEP) && (z + 1 < burg_.m || (burg_d(x, y + q) > 1 && x != 11)); if (ok && z + 1 == g && !(b_solid(hx, y + q, g + 1) || !b_solid(hx, y + q, g))) grass = true; }
            if (ok && !(grass && t < 3) && lot(&num)) { bx = hx; by = y; }
        }
        if (!num && t < 3) { t = 2; continue; }       /* below the walk only when the court has no room: plates have to carry it there */
        if (!num) { t = 5; continue; }
        b_beat("Kellergewoelbe", 2, 1);
        if (!b_stand(bx, by, g)) b_room(bx, by, bx, by, g, 1, 0);
        b_room(bx, by + 1, bx, by + 2, g, 1, 0);
        b_stairs(bx, by + 2 * n, k, 0, n); b_way(bx, by + 2 * n + 1, bx, by + 2 * n + 1, k, 0);
        if (s_bad || !burg_whole(bx, by) || !burg_join(bx, by + 2 * n + 1, k) || !burg_below(bx, by + 2 * n + 1, k)) { b_undo(1); no[by][bx] = true; continue; }
        burg_.head[burg_.feet][0] = bx; burg_.head[burg_.feet][1] = by; burg_.foot[burg_.feet][0] = bx; burg_.foot[burg_.feet++][1] = by + 2 * n + 1; made++; b_save(1); t = 5;
    }
    return made > 0;
}
static void burg_keep(void)                                         /* the great tower at the back wall */
{
    const int g = GROUND, y = burg_.y0; const bool top = burg_.high;
    b_fill(9, y, 13, y + 4 + top, g, 14);
    if (!top) {                                                     /* the exit on its ground floor, straight ahead behind the gate */
        b_beat("Bergfried", 0, 1); b_use(b_room(10, y + 2, 12, y + 3, g, 1, 0), T_REST);
        burg_exitdoor(11, y + 4, g, 0); b_exit(11, y + 1, g, 2);
        b_fill(9, y, 13, y + 4, 15, 15); burg_roof(9, y, 13, y + 4, 16);
        return;
    }
    int tx, ty; const bool exit = burg_.exit == BURG_TOP;
    b_beat("Bergfried", 0, 1); b_use(b_room(10, y + 4, 12, y + 4, g, 1, 0), T_REST);
    b_site(10, y + 1, 3, 3, 3, false); b_spiral(0, 0, g, 4, &tx, &ty); b_end();
    b_beat("Tuerme", 3, 2); b_use(b_room(9, y, 9, y + 5, 15, 1, R_SKY), T_NONE); b_room(13, y, 13, y + 5, 15, 1, R_SKY | R_ADD); b_room(10, y + 5, 12, y + 5, 15, 1, R_SKY | R_ADD);
    b_fill(10, y + 4, 12, y + 4, 15, 16); b_fill(10, y, 12, y, 15, 15); b_fill(9, y, 13, y + 3, 16, 16); b_fill(10, y, 12, y + 4, 17, 17);
    b_put(9, y, 15, 1, P_STONE); b_put(13, y, 15, 1, P_STONE);
    if (exit) { burg_exitdoor(11, y + 5, g, 0);                  /* it stands on a corbel over the door */
        b_fill(9, y + 6, 13, y + 6, 14, 14); b_room(9, y + 6, 13, y + 6, 15, 1, R_SKY); b_fill(10, y + 5, 12, y + 5, 15, 16); b_exit(11, y + 5, 15, 2);
    } else b_arch(11, y + 5, g, 0);
}
static void burg_palace(bool goal)                                  /* the great hall along the back wall, two levels high */
{
    const int g = GROUND, y = burg_.y0; int x0 = burg_.form == BURG_FRONT ? 5 + (burg_.x0 > 1) : burg_.cut ? 9 : burg_.x0 + 3;
    if (x0 > 9) x0 = 9;
    b_sym(SYM_X);
    b_fill(x0, y, 11, y + 4, g, 13); b_fill(x0 + 1, y + 1, 11, y + 3, 14, 14); if (x0 < 8 || burg_.tall) b_fill(x0 + 2, y + 2, 11, y + 2, 15, 15);
    b_beat(goal ? "Bergfried" : "Palas", goal ? 0 : 2, 2); b_use(b_room(x0 + 1, y + 1, 11, y + 3, g, 2, 0), goal ? T_REST : T_STORE);
    if (x0 < 8) for (int x = x0 + 2; x < 10; x += 2) b_put(x, y + 2, g, 2, P_PIPE);
    b_sym(SYM_NONE);
    if (goal) { burg_exitdoor(11, y + 4, g, 0); b_exit(11, y + 1, g, 2); b_fill(10, y + 1, 12, y + 1, g + 1, g + 1); } else b_arch(11, y + 4, g, 0);
}
static bool burg_house(void)                                        /* a tall house with two towers before it, alone in the water: hall, upper hall, roof */
{
    const int g = GROUND, x0 = burg_.x0, x1 = 22 - x0, y0 = burg_.y0, y1 = burg_.y1; const bool balcony = burg_.exit == BURG_BALCONY, top = burg_.high;
    b_fill(x0, y0, x1, y1, 13, 14);
    b_sym(SYM_X); b_fill(x0 - 2, y1, x0, y1 + 2, 13, 13 + burg_.tall); b_sym(SYM_NONE);
    b_beat("Burghalle", 3, 1); burg_.court = b_room(x0 + 1, y0 + 1, x1 - 1, y1 - 1, g, 1, 0); b_use(burg_.court, T_HALL);
    const int up = b_room(x0 + 1, y0 + 1, x1 - 1, y1 - 1, 13, 1, 0); b_use(up, T_GUARD);
    burg_flight(x0 + 1, y0 + 6, 1, 2, balcony);
    if (balcony) {                                                  /* a gallery on posts before the upper hall */
        b_fill(x0 + 2, y1 + 1, 20 - x0, y1 + 1, 12, 12); b_use(b_room(x0 + 2, y1 + 1, 20 - x0, y1 + 1, 13, 1, R_SKY), T_NONE);
        b_sym(SYM_X); b_put(x0 + 2, y1 + 1, burg_.m, 12 - burg_.m, P_PIPE); b_arch(9 - (x0 < 7), y1, 13, 2); b_fill(x0 + 2, y1 + 1, 11, y1 + 1, 14, 14); b_sym(SYM_NONE);
        b_exit(11, y1, 13, 2);
    } else {
        b_sym(SYM_X); b_fill(9, y1 + 1, 11, y1 + 1, 12, 12); b_put(9, y1 + 1, burg_.m, 12 - burg_.m, P_PIPE); b_sym(SYM_NONE);       /* a roof over the gate */
        b_fill(10, y0 + 1, 12, y0 + 3, g, 12); b_use(b_room(11, y0 + 2, 11, y0 + 2, g, 1, 0), T_REST); burg_exitdoor(11, y0 + 3, g, 0); b_exit(11, y0 + 1, g, 2);
        for (int x = x0 + 3; x < 12; x += 2) { b_clear(x, y1, x, y1, 13, 13); b_clear(22 - x, y1, 22 - x, y1, 13, 13); }
    }
    b_sym(SYM_X); b_put(9, y1 - 2, g, 1, P_PIPE); b_put(9, y1 - 2, 13, 1, P_PIPE); if (x0 < 7) { b_put(8, y1 - 4, g, 1, P_PIPE); b_put(8, y1 - 4, 13, 1, P_PIPE); }
    if (top) {                                                      /* one gets out on the roof */
        b_beat("Tuerme", 3, 2); b_use(b_room(x0 + 1, y0 + 1, 11, y1 - 1, 15, 1, R_SKY), T_HALL); b_room(x0 + 2, y0, 11, y0, 15, 1, R_SKY | R_ADD); b_room(x0 + 2, y1, 11, y1, 15, 1, R_SKY | R_ADD); b_room(x0, y0 + 2, x0, y1 - 2, 15, 1, R_SKY | R_ADD);
        for (int y = y0; y <= y1; y++) for (int x = x0; x < 12; x++) if ((x == x0 || y == y0 || y == y1) && b_stand(x, y, 15) && !((x + y + 11 + y1) & 1)) b_put(x, y, 15, 1, P_STONE);
        b_fill(10, y0 + 2, 11, y0 + 3, 15, 16); b_fill(11, y0 + 2, 11, y0 + 3, 17, 17);
        b_sym(SYM_NONE);
        b_fill(x1 - 1, y0 + 1, x1 - 1, y0 + 6, 14, 14); b_stairs(x1 - 1, y0 + 2, 13, 2, 2);
    } else {
        b_fill(x0 + 1, y0 + 1, 11, y1 - 1, 15, 15); b_fill(x0 + 2, y0 + 2, 11, y1 - 2, 16, 16); if (burg_.tall) b_fill(x0 + 3, y0 + 3, 11, y1 - 3, 17, 17);
        b_sym(SYM_NONE);
    }
    b_sym(SYM_X); burg_roof(x0 - 2, y1, x0, y1 + 2, 14 + burg_.tall); b_sym(SYM_NONE);
    return true;
}
static void burg_gate(void)                                         /* the gate, the bridge and the gap in it */
{
    const int g = GROUND, y1 = burg_.y1, f = burg_.front, edge = y1 + f;
    b_beat("Wiese", 0, 1);
    const bool two = want.puzzles && f > 4, port = want.puzzles == 2 || (want.puzzles == 1 && want.size == 2 && !two);
    if (port) { const int dice = b_rn(3), what = dice || (burg_.last >= 0 && s_lock[burg_.last].what == LK_FIELD) ? LK_SWITCH : LK_FIELD; burg_.port = b_lock(what, 11, y1, g, 0); } else b_arch(11, y1, g, 0);
    if (burg_.exit != BURG_BALCONY) b_beside(11, y1, g, 0, SG_EXIT);
    for (int y = y1 + 3; y <= edge; y++) {
        if (two && (y == y1 + 4 || y == y1 + 5)) continue;
        b_fill(11, y, 11, y, g - 1, g - 1); b_way(11, y, 11, y, g, R_SKY); b_put(11, y, burg_.m, g - 1 - burg_.m, P_PIPE); }
    burg_.bridge = b_lock(LK_FLOOR, 11, y1 + 2, g, 0);
    if (two) burg_.bridge2 = b_lock(LK_FLOOR, 11, y1 + 5, g, 0);
    b_keep(11, edge + 1, g); b_keep(11, edge + 2, g);
}

static bool burg_shaft(void)                                        /* a lift to the cellar in a corner of the court or the hall, walls on three sides of it */
{
    const int g = GROUND, k = burg_.k; bool no[MW][MW] = { { false } }; b_save(1);
    for (int t = 0; t < 6; t++) {
    int least = 9, n = 0, bx = 0, by = 0, bd = 0; burg_whole(0, 0);
    for (int y = burg_.y0 + 1; y < burg_.y1; y++) for (int x = burg_.x0 + 1; x < 22 - burg_.x0; x++) for (int d = 0; d < 4; d++) {
        const int fx = x + DX[d], fy = y + DY[d]; int cost = burg_d(x, y) > 2; bool ok = !no[y][x] && burg_free(x, y) && burg_free(fx, fy) && fy > burg_.wall && burg_d(x, y) > 1 && burg_d(fx, fy) > 1 && b_stand(fx, fy, g) && burg_in[fy][fx] && !(s_fl[b_abs(fx, fy, g)] & F_FIX) && x != 11;
        for (int e = 0; e < 4 && ok; e++) { const int i = b_abs(x + DX[e], y + DY[e], g), j = b_abs(x, y, g); ok = i >= 0 && !(s_fl[j] & (F_FIX | F_KEEP)); if (ok && e != d && !hard(i)) { ok = !(s_fl[i] & (F_FIX | F_KEEP)) && !(C1[i] & C_BLOCK); cost++; } }
        if (ok && burg_.walk && burg_.form != BURG_HOUSE && burg_d(x, y) == 2) {   /* its head will stand on the walk: there has to be room to get past it */
            ok = b_open(x, y, BURG_UP) && !(s_fl[b_abs(x, y, BURG_UP)] & F_FIX);
        }
        for (int z = k - 1; z < g && ok; z++) { ok = rock(0, x, y, z); for (int e = 0; e < 4 && ok && z >= k; e++) ok = (b_solid(x + DX[e], y + DY[e], z) && !(C1[b_abs(x + DX[e], y + DY[e], z)] & C_PANEL)) || (z == k && e == d && standsat(0, fx, fy, k)); }
        if (!ok || cost > least) continue;
        if (cost < least) { least = cost; n = 0; }
        if (lot(&n)) { bx = x; by = y; bd = d; }
    }
    if (!n) return false;
    for (int e = 0; e < 4; e++) if (e != bd) b_fill(bx + DX[e], by + DY[e], bx + DX[e], by + DY[e], g, g);
    b_lift(bx, by, k, g, bd, bd);
    if (burg_.walk && burg_.form != BURG_HOUSE && burg_d(bx, by) == 2) for (int e = 0; e < 4; e++) if (burg_d(bx + DX[e], by + DY[e]) == 1) for (int q = -1; q < 2; q++) { const int X = bx + DX[e] + q * DX[(e + 1) & 3], Y = by + DY[e] + q * DY[(e + 1) & 3]; if (burg_d(X, Y) == 1 && !b_open(X, Y, BURG_UP) && !b_solid(X, Y, BURG_UP + 1) && !(s_fl[b_abs(X, Y, BURG_UP)] & F_FIX)) b_room(X, Y, X, Y, BURG_UP, 1, R_SKY); }      /* its head stands on the walk: one gets past */
    bool past = true; if (burg_.walk && burg_.form != BURG_HOUSE && burg_d(bx, by) == 2) for (int e = 0; e < 4; e++) if (burg_d(bx + DX[e], by + DY[e]) == 1) for (int q = -1; q < 2; q++) past &= b_stand(bx + DX[e] + q * DX[(e + 1) & 3], by + DY[e] + q * DY[(e + 1) & 3], BURG_UP);
    if (s_bad || !past || !burg_whole(bx + DX[bd], by + DY[bd]) || !burg_join(bx + DX[bd], by + DY[bd], k) || !burg_below(bx + DX[bd], by + DY[bd], k) || !burg_round()) { b_undo(1); no[by][bx] = true; continue; }
    burg_.head[burg_.feet][0] = bx + DX[bd]; burg_.head[burg_.feet][1] = by + DY[bd]; burg_.foot[burg_.feet][0] = bx + DX[bd]; burg_.foot[burg_.feet++][1] = by + DY[bd];
    return true;
    }
    return false;
}

static int burg_held[AREA], burg_nheld;
static void burg_seal(int x0, int y0, int x1, int y1, int z)        /* nobody digs beside this: behind a lock, or a lane whose crate could be a step up at the bridge */
{
    for (int y = y0 - 1; y <= y1 + 1; y++) for (int x = x0 - 1; x <= x1 + 1; x++) { const int i = b_abs(x, y, z); if (i >= 0 && hard(i) && !(s_fl[i] & F_FIX) && burg_nheld < AREA) { s_fl[i] |= F_FIX; burg_held[burg_nheld++] = i; } }
}
static void burg_release(void) { for (int k = 0; k < burg_nheld; k++) if (hard(burg_held[k]) && !(C1[burg_held[k]] & C_PANEL)) s_fl[burg_held[k]] &= (uint8_t)~F_FIX; burg_nheld = 0; }

/* ---------------------------------------------------------------- the levels below: bands from north to south, the axis is x = 11 */
static int burg_draw(int kind, int x0, int y0, int y1, int z, int task)       /* one band, its left half (the right one follows by symmetry); returns its main room */
{
    const int h = y1 - y0 + 1, my = (y0 + y1) / 2, high = z == burg_.k ? 1 : b_high(x0, y0, 22 - x0, y1, z, 2); int r = 0;
    switch (kind) {
    case BURG_HALL: {                                               /* posts in rows carry the ceiling */
        r = b_room(x0, y0, 11, y1, z, high, 0); b_use(r, task);
        const int step = 2 + b_rn(2); for (int x = x0 + 1 + (x0 < 4); x < 11; x += step) { b_put(x, y0 + 1, z, high, P_PIPE); if (h > 4) b_put(x, y1 - 1, z, high, P_PIPE); if (h > 6) b_put(x, my, z, high, P_PIPE); }
        break; }
    case BURG_CISTERN: {                                            /* basins to both sides of a causeway; without water a pit where bones lie */
        const int a = x0 + 1, b = 9, q = want.water == 2 ? 4 : 2 + b_rn(2), at_ = b_rn(2);
        r = b_room(x0, y0, 11, y1, z, high, 0); b_use(r, task);
        if (want.water) { b_use(b_pool(a, y0 + 1, b, y1 - 1, z, q), T_POOL); b_poolsteps(at_ ? x0 : 10, my, z, at_ ? 3 : 1); }
        else { b_clear(a, y0 + 1, b, y1 - 1, z, z); b_use(b_room(a, y0 + 1, b, y1 - 1, z - 1, 1, R_SKY), T_GRAVES); for (int y = y0 + 1; y < y1; y++) for (int x = a; x <= b; x++) b_keep(x, y, z); if (at_) b_stairs(a + 1, my, z - 1, 3, 1); else b_stairs(b - 1, my, z - 1, 1, 1); }
        break; }
    case BURG_ROOMS: {                                              /* a room in the middle, chambers beside it */
        const int c = x0 < 4 ? 8 : 9, e = c - 2;
        r = b_room(c, y0, 11, y1, z, high, 0); b_use(r, task); if (h > 4) { b_put(c + 1, y0 + 1, z, high, P_PIPE); b_put(c + 1, y1 - 1, z, high, P_PIPE); }
        if (e - x0 > 4) {
            const int w = (x0 + e) / 2, s = b_room(x0, y0, w - 1, y1, z, high, 0), t = b_room(w + 1, y0, e, y1, z, high, 0); b_use(s, T_STORE); b_use(t, T_NEST);
            const int at_ = b_rn(h); b_arch(w, y0 + at_, z, 3);
        } else { const int what = b_rn(2) ? T_STORE : T_NEST; b_use(b_room(x0, y0, e, y1, z, high, 0), what); }
        b_arch(c - 1, my, z, 3);
        break; }
    case BURG_CELLS: {                                              /* the dungeon: a corridor, cells to both sides */
        r = b_way(x0, my, 11, my, z, 0);
        for (int x = x0; x < 11; x += 2) { if (my > y0) b_way(x, y0, x, my - 1, z, R_ADD); if (my < y1) b_way(x, my + 1, x, y1, z, R_ADD); }
        b_use(r, T_CELLS);
        break; }
    case BURG_RING: {                                               /* a passage round a guard room */
        r = b_way(11, y0, x0, y0, z, 0); b_way(x0, y0 + 1, x0, y1, z, R_ADD); b_way(x0 + 1, y1, 11, y1, z, R_ADD); b_use(r, T_WAY);
        if (h > 4) { const int in = b_room(x0 + 2, y0 + 2, 11, y1 - 2, z, h > 5 ? high : 1, 0), side = b_rn(3); b_use(in, task); if (side) b_arch(11, side > 1 ? y0 + 1 : y1 - 1, z, 0); else b_arch(x0 + 1, my, z, 1); if (h > 6) for (int x = x0 + 3; x < 11; x += 3) b_put(x, my, z, 1, P_PIPE); }
        else { b_way(x0 + 3, y0 + 1, x0 + 3, y1 - 1, z, R_ADD); if (x0 < 5) b_way(x0 + 6, y0 + 1, x0 + 6, y1 - 1, z, R_ADD); }
        break; }
    case BURG_WIND: {                                               /* sappers dug this: it winds from the middle to both sides */
        int x = 11, up = b_rn(2); r = b_way(11, y0, 11, y1, z, 0);
        while (x - 2 >= x0) { b_way(x, up ? y0 : y1, x - 2, up ? y0 : y1, z, R_ADD); x -= 2; b_way(x, y0, x, y1, z, R_ADD); up = !up; }
        b_use(r, T_WAY);
        break; }
    default: {                                                      /* a store: racks with aisles between them */
        r = b_room(x0, y0, 11, y1, z, 1, 0); b_use(r, T_STORE);
        for (int x = x0 + 1; x < 11; x += 2) b_fill(x, y0 + 1, x, y1 - 1, z, z);
        }
    }
    return r;
}
static bool burg_link(int yw, int x0, int z, int how)               /* openings in the wall between two bands; how: 0 frames, 1 doors, 2 only one, on the axis, for a lock */
{
    int col[MW], n = 0;
    if (how == 2) { b_sym(SYM_NONE); if (!b_stand(11, yw - 1, z)) b_join(11, yw - 1, z); if (!b_stand(11, yw + 1, z)) b_join(11, yw + 1, z); b_sym(SYM_X); return true; }
    for (int x = x0; x < 12; x++) if (b_stand(x, yw - 1, z) && b_stand(x, yw + 1, z)) col[n++] = x;
    if (!n) return false;
    b_mix(col, n); int made = 0, last = -9;
    for (int k = 0; k < n && made < 1 + (n > 4); k++) if (abs(col[k] - last) > 3 && !(s_fl[b_abs(col[k], yw - 1, z)] & F_FIX) && !(s_fl[b_abs(col[k], yw + 1, z)] & F_FIX)) { last = col[k]; if (how) b_door(last, yw, z, 0); else b_arch(last, yw, z, 0); made++; }
    return made > 0;
}
/* a level: rows y0 .. y1, `n` bands; lock: the bands north of the first wall lie behind it */
static bool burg_level(const char *name, const char *deep, int x0, int y0, int y1, int z, int n, bool hall, int *wall)
{
    int kind[4], pool[BURG_KINDS], np = 0, h[4], y = y0; const int room = y1 - y0 + 1 - (n - 1);
    for (int k = 0; k < BURG_KINDS; k++) if (k != BURG_HALL && k != BURG_CISTERN && !(k == BURG_ROOMS && (x0 > 5 || !want.size)) && !(k == BURG_CELLS && !want.gear && hall)) pool[np++] = k;     /* cells want something to lie in them */
    b_mix(pool, np); for (int k = 0; k < n; k++) kind[k] = pool[k % np];
    const int big = b_rn(n); if (hall) kind[big] = BURG_HALL; else if (n > 2) kind[big] = b_rn(2) ? BURG_HALL : BURG_ROOMS;      /* not everything down there is narrow */
    if (burg_.pools && z > 2 && x0 < 7) { int c = n > 1 ? (big + 1) % n : 0; kind[c] = BURG_CISTERN; burg_.pools = false; }
    for (int k = 0; k < n; k++) h[k] = room / n;
    for (int k = 0; k < room % n; k++) h[hall ? (big + k) % n : k]++;
    if (hall && h[big] < 5) for (int k = 0; k < n && h[big] < 5; k++) if (k != big && h[k] > 3) { h[k]--; h[big]++; }
    b_sym(SYM_X); int at_[4];
    for (int k = 0; k < n; k++) {
        const int more = b_rn(2), in = kind[k] == BURG_HALL || want.size == 0 ? 0 : more;
        b_beat(k ? name : deep, 2 + !k, 1); if (kind[k] == BURG_CISTERN && h[k] < 4) kind[k] = BURG_STORE;
        burg_draw(kind[k], x0 + in, y, y + h[k] - 1, z, k ? T_HALL : T_GUARD); y += h[k]; at_[k] = y++;
    }
    for (int k = 0; k + 1 < n; k++) if (!burg_link(at_[k], x0, z, wall && !k ? 2 : 0)) { b_sym(SYM_NONE); FAIL("Reihen ohne Verbindung"); }
    if (wall) *wall = at_[0];
    b_sym(SYM_NONE);
    return true;
}

/* ---------------------------------------------------------------- the houses on the meadow, the ways down */
static bool burg_watch(void)                                        /* winding stairs to the galleries */
{
    if (burg_.lean) {                                               /* few levels: a lift takes less room on those between */
        b_beat("Wiese", 0, 1); b_fill(2, 17, 5, 21, GROUND, 12); b_fill(2, 18, 4, 20, 13, 13); b_lift(5, 19, burg_.t, GROUND, 1, 1);
        return burg_join(6, 19, burg_.t);
    }
    const int g = GROUND, n = g - burg_.t; const bool turn = n % 8 == 4 || n % 8 == 7 || n % 8 == 0; int tx, ty;
    b_beat("Wiese", 0, 1);
    b_fill(2, 17, 6, 21, g, 12); b_fill(3, 18, 5, 20, 13, 13);
    b_site(3, 18, 3, 3, 0, turn); b_spiral(0, 0, burg_.t, n, &tx, &ty); const bool ok = burg_join(-1, 0, burg_.t); b_end();
    b_door(6, 18 + ty, g, 3);
    return ok;
}
static bool burg_hoist(void)                                        /* a lift beside the road */
{
    const int g = GROUND;
    b_beat("Wiese", 0, 1);
    b_fill(17, 18, 20, 20, g, 12); b_fill(18, 18, 20, 20, 13, 13);
    b_lift(17, 19, burg_.t, g, 3, 3);
    return burg_join(16, 19, burg_.t);
}
static bool burg_climb(int x0, int y0, int x1, int y1, int lo, int hi)          /* stairs or a lift down to a level, joined to it */
{
    int x, y; const bool lift = s_nlift < 4 && b_rn(2);
    for (int t = 0; t < 4; t++) {
        const bool l = lift != (t & 1); if (l && s_nlift > 5) continue;
        const bool ok = l ? b_findshaft(x0, y0, x1, y1, lo, hi, CL_LOW, &x, &y, NULL, NULL) : b_findclimb(x0, y0, x1, y1, lo, hi, CL_LOW | (t > 1 ? CL_OPEN : 0), &x, &y, NULL, NULL);
        if (ok) return burg_join(x, y, lo);
    }
    return false;
}

/* ---------------------------------------------------------------- what opens the locks */
static bool burg_solve(int l, int z, int x0, int y0, int x1, int y1, uint32_t mask)      /* as far as possible from the way in, with a wall to look at */
{
    int best = -1, bx = 0, by = 0, bd = 0; const bool key = s_lock[l].what == LK_KEY;
    kinds(); reach(mask, DRY);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int d = 0; d < 4; d++) {
        const int i = b_abs(x, y, z), X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
        if (i < 0 || s_vis[i] < 9 || !s_rm[i] || !b_stand(x, y, z) || (s_fl[i] & (F_FIX | F_TAKEN | F_KEEP)) || (l == burg_.last && burg_.cellar >= 0 && !(s_fl[i] & F_SHUT)) || thing_(i) >= 0 || wetc(i) || !rock(0, X, Y, z)) continue;
        bool ok = true; for (int c = 0; c < 4 && ok; c++) if (c != ((d + 2) & 3)) ok = b_solid(X + DX[c], Y + DY[c], z);
        if (!ok && !key && !b_stand(x - DX[d], y - DY[d], z)) continue;
        int view = 0; while (view < 5 && b_open(x - (view + 1) * DX[d], y - (view + 1) * DY[d], z)) view++;
        const int v = s_vis[i] * 3 + view * 2 + (b_open(x + DX[e], y + DY[e], z) && b_open(x - DX[e], y - DY[e], z)) * 3 + b_rn(6) - (ok || key ? 0 : 20);
        if (v > best) { best = v; bx = x; by = y; bd = d; }
    }
    if (best < 0) return false;
    const int i = b_abs(bx, by, z), e = (bd + 1) & 3; if (s_room[s_rm[i]].task != T_CELLS && !s_room[s_rm[i]].way) s_room[s_rm[i]].task = T_GUARD;
    if (key) b_key(l, bx, by, z); else if (!b_press(l, bx, by, z, bd)) return false;
    if (z < GROUND) b_sign(bx + DX[bd] + DX[e], by + DY[bd] + DY[e], z, SG_WARN);
    if (z < GROUND) b_sign(bx + DX[bd] - DX[e], by + DY[bd] - DY[e], z, SG_WARN);
    return true;
}
static uint32_t burg_bit(int l) { return l < 0 ? 0 : 1u << l; }
static bool burg_locks(void)
{
    const uint32_t gate = burg_bit(burg_.bridge) | burg_bit(burg_.bridge2) | burg_bit(burg_.port), in = gate | burg_bit(burg_.cellar); const int far = burg_.t2 ? burg_.t2 : burg_.t;
    if (!burg_solve(burg_.bridge, far, 1, 1, 21, 21, 0)) FAIL("kein Platz fuer den Schalter der Bruecke");
    const int other = burg_.port >= 0 ? burg_.port : burg_.bridge2;
    if (other >= 0) {                                               /* in the other half of the galleries, or a level higher */
        const int sol = s_lock[burg_.bridge].sol, x = cx(sol), y = cy(sol); bool ok = false;
        if (burg_.t2) ok = burg_solve(other, burg_.t, 1, 1, 21, 21, 0);
        else for (int k = 0; k < 3 && !ok; k++) ok = k == 0 ? burg_solve(other, far, x < 11 ? 12 : 1, 1, x < 11 ? 21 : 10, 21, 0) : k == 1 ? burg_solve(other, far, 1, y < 9 ? 10 : 1, 21, y < 9 ? 21 : 8, 0) : false;
        if (!ok) FAIL("kein Platz fuer den Schalter des Tors");
        if (burg_.port >= 0 && burg_.bridge2 >= 0 && !burg_solve(burg_.bridge2, burg_.t, 8, 9, 14, 21, 0) && !burg_solve(burg_.bridge2, burg_.t, 1, 1, 21, 21, 0)) FAIL("kein Platz fuer den dritten Schalter");
    }
    if (burg_.last < 0) return true;
    /* the last door: from the dungeon, the walk, the top of the keep, the upper hall, or a corner of the court */
    int z[5], n = 0; if (burg_.k) z[n++] = burg_.k; const int up = burg_.form == BURG_HOUSE ? 13 : BURG_UP; if (burg_.walk && (burg_.exit != BURG_BALCONY || burg_.form != BURG_HOUSE)) { z[n++] = up; if (burg_.high && burg_.exit != BURG_TOP) z[n++] = 15; }
    if (burg_.cellar >= 0) { if (!burg_solve(burg_.last, burg_.k, 1, 1, 21, 21, in)) FAIL("kein Platz fuer den letzten Schluessel"); }
    else { const bool dungeon = burg_.k && b_rn(4); if (!dungeon) b_mix(z, n);      /* mostly in the dungeon: it is there for that */
        bool ok = !n && burg_solve(burg_.last, burg_.t, 1, 1, 21, 15, 0); z[n++] = GROUND;      /* nothing else in the fort yet: it lies in the galleries, too */
        for (int k = 0; k < n && !ok; k++) ok = burg_solve(burg_.last, z[k], burg_.x0 - 1, burg_.y0 - 1, 23 - burg_.x0, burg_.y1 + 1, gate); if (!ok) FAIL("kein Platz fuer den letzten Schluessel"); }
    if (burg_.cellar >= 0) { bool ok = false; if (burg_.walk && (burg_.exit != BURG_BALCONY || burg_.form != BURG_HOUSE)) ok = burg_solve(burg_.cellar, up, burg_.x0 - 1, burg_.y0 - 1, 23 - burg_.x0, burg_.y1 + 1, gate); if (!ok) ok = burg_solve(burg_.cellar, GROUND, burg_.x0, burg_.y0, 22 - burg_.x0, burg_.y1, gate) || burg_solve(burg_.cellar, burg_.k, 1, burg_.wall + 1, 21, 21, gate); if (!ok) FAIL("kein Platz fuer den Kellerschluessel"); }
    return true;
}
static bool burg_hidden(void)                                       /* a crate pushed onto a switch opens a hidden store */
{
    int z[3], n = 0; z[n++] = burg_.t; if (burg_.k) z[n++] = burg_.k; if (burg_.t2) z[n++] = burg_.t2;
    b_mix(z, n);
    for (int k = 0; k < n; k++) {
        Spot s, c; b_save(1);
        const int low = 16; int len = 0;        /* below the houses on the meadow the ways down are still to come */
        for (int t = 0; t < 6 && !len; t++) if (b_spot(1, 1, 21, low, z[k], 1, 5 - t / 3, &s) && s.y1 <= low) len = 5 - t / 3;
        if (!len) continue;
        const int dx = DX[s.d], dy = DY[s.d];
        b_beat("Versteck", 0, 3); b_way(s.x + dx, s.y + dy, s.x + len * dx, s.y + len * dy, z[k], 0); b_door(s.x, s.y, z[k], s.d);
        for (int q = 0; q <= len; q++) b_keep(s.x + q * dx, s.y + q * dy, z[k]);
        bool store = false; for (int t = 0; t < 4 && !store; t++) store = b_spot(1, 1, 21, low, z[k], 3, 2, &c) && c.y1 <= low;
        if (!store) { b_undo(1); continue; }
        const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z[k], 0), r = b_room(0, 0, 2, 1, z[k], 1, 0); b_extra(l); b_use(r, T_STORE); b_shut(0, 0, 2, 1, z[k]); b_end();
        b_crates(l, s.x + dx, s.y + dy, z[k], s.d, len - 2); b_beside(s.x, s.y, z[k], s.d, SG_PUSH); burg_seal(s.x0, s.y0, s.x1, s.y1, z[k]); for (int q = 1; q <= len; q++) b_shut(s.x + q * dx, s.y + q * dy, s.x + q * dx, s.y + q * dy, z[k]);
        if (!s_bad) return true;
        b_undo(1);
    }
    return false;
}

static bool burg_magazine(void)                                     /* the same as a plan of its own, below the meadow */
{
    const int z = burg_.t; b_beat("Versteck", 0, 3);
    b_use(b_room(8, 17, 10, 18, z, 1, 0), T_REST);
    const int row = 17 + b_rn(2), l = b_lock(LK_WALL, 11, row, z, 1); b_extra(l); b_use(b_room(12, 17, 14, 18, z, 1, 0), T_STORE); b_shut(12, 17, 14, 18, z);
    if (b_stand(9, 15, z)) b_arch(9, 16, z, 0); else if (!b_join(9, 17, z)) return false;      /* before the lane is there: nothing may lead into that but its door */
    b_way(8, 20, 12, 20, z, 0); b_door(8, 19, z, 2); b_crates(l, 8, 20, z, 1, 3); b_beside(8, 19, z, 2, SG_PUSH); b_shut(8, 20, 12, 20, z); burg_seal(8, 20, 12, 20, z); burg_seal(12, 17, 14, 18, z);
    return !s_bad;
}

/* ---------------------------------------------------------------- side rooms until the map has its size */
static bool burg_nook(int z, bool thin, int left)
{
    static const int W[2][8] = { { 7, 6, 5, 5, 4, 3, 3, 2 }, { 7, 7, 5, 5, 3, 3, 5, 3 } }, H[2][8] = { { 5, 4, 5, 3, 4, 4, 3, 3 }, { 7, 5, 7, 5, 6, 5, 3, 3 } };
    for (int f = b_rn(3); f < 8; f++) {
        const int w = W[thin][f], h = H[thin][f]; Spot s; const bool in = z == burg_.m; if ((thin && !want.gear && w < 5) || w * h > left + 12 || !b_spot(in ? burg_.x0 : 1, in ? burg_.y0 : 1, in ? 22 - burg_.x0 : 21, in ? burg_.y1 : 21, z, w, h, &s)) continue;
        const int o = b_spotsite(&s), high = z == burg_.k ? 1 : b_high(0, 0, w - 1, h - 1, z, 2), role = b_rn(4); int r;
        b_beat("Nebenraeume", 2, 2);
        if (!thin) {
            r = b_room(0, 0, w - 1, h - 1, z, high, 0); b_use(r, role == 0 ? T_STORE : role == 1 ? T_REST : role == 2 ? T_GRAVES : T_NEST);
            if (w > 4 && h > 4 && role != 2) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); }
        } else if (w > 4 && h > 4 && burg_.rings++ < (want.gear ? 2 : 4)) {     /* a passage round a small chamber where something lies */
            r = b_way(0, 0, w - 1, 0, z, 0); b_way(w - 1, 1, w - 1, h - 1, z, R_ADD); b_way(w - 2, h - 1, 0, h - 1, z, R_ADD); b_way(0, h - 2, 0, 1, z, R_ADD); b_use(r, T_WAY);
            if (w > 5 || h > 5) { b_use(b_room(2, 2, w - 3, h - 3, z, 1, 0), role ? T_STORE : T_NEST); if (role & 1) b_arch(w / 2, 1, z, 0); else b_arch(w > 5 ? 1 : w - 2, h / 2, z, 1); }
            else b_way(2, 1, 2, 2, z, R_ADD);
        } else {                                                    /* cells beside a passage */
            r = b_way(o, h - 1, o, 0, z, 0); b_use(r, T_CELLS); for (int y = 0; y < h; y += 2) { if (o) b_way(o > 3 ? o - 3 : 0, y, o - 1, y, z, R_ADD); if (o < w - 1) b_way(o + 1, y, o + 3 < w ? o + 3 : w - 1, y, z, R_ADD); }
        }
        b_arch(o, h, z, 0); b_end();
        return true;
    }
    return false;
}
static bool burg_fill(void)
{
    int z[3], n = 0, lo, hi, none = 0, cells = 0, thin = 0, off = 0; b_range(&lo, &hi); z[n++] = burg_.t; if (burg_.t2) z[n++] = burg_.t2;
    if (burg_.k) z[n++] = burg_.k;
    const int share = 12 + b_rn(22), goal = lo + (hi - lo) * share / 100;
    for (int k = 0; k < 40 && none < 2 * n; k++) {
if (!none && (k % 4 == 0 || cells > hi - 70 || cells > goal)) { Figures f; b_figures(&f); cells = f.cells; thin = f.narrow; off = thin - b_narrow(); } else if (!none) thin = b_narrow() + off;
        if (cells > goal && thin > 32 && thin < 43) break;
        if (cells > hi - 40) break;
        const bool pair = z[k % n] != burg_.k && b_rn(3); const int before = b_cells();
        if (pair) b_sym(SYM_X);                                     /* the great levels stay even */
        const bool ok = burg_nook(z[k % n], thin < 37, (hi - 30 - cells) / (1 + pair));
        b_sym(SYM_NONE);
        const bool alone = !ok && ((pair && burg_nook(z[k % n], thin < 37, hi - 30 - cells)) || (cells < goal && thin > 31 && thin < 43 && burg_nook(z[k % n], thin >= 37, hi - 30 - cells)));
        none = ok || alone ? 0 : none + 1; cells += b_cells() - before;
    }
    if (!s_gate) return true;                                       /* other dice may do better: said before the dearest questions are asked */
    Figures f; b_figures(&f); const int most = b_by(4, 6, 10, want.levels);
    const int miss = (f.cells < lo + 2 ? (lo + 2 - f.cells) * 100 / lo + 1 : 0) + (f.cells > hi ? (f.cells - hi) * 100 / hi + 1 : 0) + (f.narrow < 30 ? (30 - f.narrow) * 3 : f.narrow > 45 ? (f.narrow - 45) * 2 : 0) + (f.levels > most ? (f.levels - most) * 100 / most : 0) + (f.straight < 50 ? 50 - f.straight : 0) + (f.alike > 60 ? f.alike - 60 : 0) + (f.symmetry < 81 ? 81 - f.symmetry : 0);
    if (miss) { s_misfit = miss; FAIL("Mass verfehlt"); }
    return true;
}

static void burg_frames(void)                                       /* props in the long passages below: no way is bare for more than a few steps */
{
    static uint8_t near[CELLS]; halls(); memset(near, 0, sizeof near);
    for (int i = AREA; i < GROUND * AREA; i++) if (s_rm[i] || kind(i) >= 0) {
        if (thing_(i) < 0 && !(kind(i) > 0) && !(hard(i) && (C1[i] & C_PANEL))) continue;
        for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) { const int j = ci(cx(i) + a, cy(i) + b, cz(i)); if (j >= 0 && abs(a) + abs(b) < 4) near[j] = 1; }
    }
    for (int i = AREA; i < GROUND * AREA; i++) {
        if (near[i] || !s_rm[i] || !airy(i) || s_hall[i] || !stands(i) || wetc(i) || (s_fl[i] & (F_FIX | F_KEEP | F_TAKEN))) continue;
        for (int d = 0; d < 2; d++) {
            const int f = stepc(i, d), b = stepc(i, d + 2);
            if (!hard(stepc(i, d + 1)) || !hard(stepc(i, (d + 3) & 3)) || !airy(f) || !airy(b) || !stands(f) || !stands(b) || !s_rm[f] || !s_rm[b] || !hard(i + AREA) || deadend(f) || deadend(b)) continue;
            b_arch(cx(i), cy(i), cz(i), d);
            for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) { const int j = ci(cx(i) + x, cy(i) + y, cz(i)); if (j >= 0 && abs(x) + abs(y) < 5) near[j] = 1; }
            break;
        }
    }
}

/* ---------------------------------------------------------------- the mission */
static bool burg_build(void)
{
    static const int LAND[5][2] = { { 4, 7 }, { 4, 19 }, { 10, 3 }, { 18, 7 }, { 12, 19 } };
    burg_plan(); burg_raster(); burg_nheld = 0; b_start(11, burg_.sy, 12, burg_.sy + 1, GROUND, 0);
    const int pair = b_rn(5), swim = b_pct(55), s = want.size, edge = burg_.y1 + burg_.front, e = burg_.exit; b_family(LAND[pair][0], burg_.q > 3 && swim ? 17 : LAND[pair][1]);
    burg_ground(); burg_walls();
    /* the fort */
    if (burg_.form == BURG_HOUSE) burg_house();
    else {
        if (e == BURG_PALACE) burg_palace(true);
        else if (e == BURG_KEEP || e == BURG_TOP) burg_keep();
        else if (!burg_.well) burg_palace(false);
        else { const int m = (burg_.y0 + burg_.y1) / 2 - 1; b_fill(10, m, 12, m + 2, 13, 13); b_put(10, m, GROUND, 2, P_PIPE); b_put(12, m, GROUND, 2, P_PIPE); b_put(10, m + 2, GROUND, 2, P_PIPE); b_put(12, m + 2, GROUND, 2, P_PIPE); b_fill(11, m + 1, 11, m + 1, 14, 14); }      /* a roof over the well */
        burg_turrets(); burg_corners();
        if (e == BURG_BALCONY) burg_balcony();
    }
    burg_gate();
    /* below */
    const int tx = b_by(5, 2, 1, s) + (burg_.t2 && s == 1) + (burg_.k && s == 0), ty = b_by(burg_.t2 ? 7 : burg_.k ? 6 : 4, 2, 1, s);
    if (!burg_level("Belagerungsstollen", "Tiefe Stollen", tx, ty, 15, burg_.t, b_by(2, 3, 3, s), true, NULL)) return false;
    const bool magazine = want.puzzles && b_rn(2);
    if (magazine && !burg_magazine()) FAIL("kein Magazin");
    if (s && !want.puzzles) { b_beat("Belagerungsstollen", 2, 1); const int r = b_room(8, 17, 14, 20, burg_.t, 1, 0); b_use(r, T_NEST); b_join(11, 17, burg_.t); if (b_stand(11, 15, burg_.t)) b_arch(11, 16, burg_.t, 0); }
    int wall = 0; const bool chain = want.puzzles == 2 && burg_.k && burg_.last >= 0 && s && burg_.y1 - burg_.y0 > 8;
    if (burg_.k) {
        
        const bool beside = burg_.k == burg_.m; const int y0 = burg_.y0 + (s < 2 || beside), y1 = s == 2 && !beside ? edge : burg_.y1 - 1, x0 = burg_.x0 + (burg_.cut ? burg_.cut : 2);
        if (beside) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (burg_d(x, y) == 1) burg_seal(x + 1, y + 1, x - 1, y - 1, burg_.k);        /* nothing is dug into the outer wall */
        if (!burg_level("Kellergewoelbe", "Verlies", x0, y0, y1, burg_.k, y1 - y0 > 6 + 3 * !s ? 2 : 1, false, chain ? &wall : NULL)) return false;
        burg_.wall = wall;
        if (chain && wall < y1) { const int what = b_rn(2) ? LK_SWITCH : LK_KEY; burg_.cellar = b_lock(what, 11, wall, burg_.k, 0); b_shut(1, y0, 21, wall - 1, burg_.k); burg_seal(x0, y0, 22 - x0, wall - 1, burg_.k); }
        const bool lift = burg_.lean && burg_.k == burg_.m && burg_shaft(), stairs = lift || burg_cellar();
        if (!stairs && !burg_shaft()) FAIL("kein Weg in den Keller");
    }
    if (burg_.form != BURG_HOUSE && burg_.walk && !burg_openstairs() && !burg_anyflight(false)) FAIL("kein Platz fuer die Treppe zum Wehrgang");
    if (burg_.k && !burg_.lean && !burg_shaft()) burg_cellar();      /* the way back is another one */
    if (burg_.t2 && !burg_level("Unterste Gewoelbe", "Unterste Halle", b_by(6, 4, 1, s), b_by(7, 5, 2, s), b_by(15, 17, 19, s), burg_.t2, b_by(1, 2, 4, s), false, NULL)) return false;
    if (want.puzzles && !magazine && !burg_hidden() && !burg_magazine()) FAIL("kein Platz fuer ein Kistenraetsel");
    /* the ways between them */
    if (!burg_hoist()) FAIL("kein Weg zum Aufzug");
    int x, y; bool down = false;
    if (burg_.moatway && b_findclimb(1, 1, 21, edge, burg_.t, burg_.m, CL_LOW, &x, &y, NULL, NULL)) down = burg_join(x, y, burg_.t);
    if (!down && !burg_watch()) FAIL("kein Weg in die Stollen");
    if (burg_.t2) { if (!burg_climb(1, 1, 21, 21, burg_.t2, burg_.t)) FAIL("kein Weg nach ganz unten"); b_save(1); if (!burg_climb(1, 1, 21, 21, burg_.t2, burg_.t)) b_undo(1); }
    b_start(11, burg_.sy, 12, burg_.sy + 1, GROUND, 0);
    for (int i = AREA; i < CELLS; i++) {                            /* what stands over a hollow has a floor: nobody slips past it, nobody falls through a door */
        const int k = kind(i), a = thing_(i); bool piece = false; if (stands(i)) continue;
        for (int l = 0; l < s_nlock; l++) piece |= s_lock[l].what == LK_FLOOR && (s_lock[l].cell[0] == i || s_lock[l].cell[1] == i);
        if (!piece && (k == B_PIPE || k >= B_DOOR || s_lk[i] || (k < 0 && a > 11))) C1[i] |= C_FLOOR;
    }
    if (!burg_fill()) return false;
    burg_release(); b_save(0);
    bool done = false; for (int t = 0; t < 4 && !done; t++) { if (t) b_undo(0); done = burg_locks() && b_solved(); }        /* the button may be in reach from somewhere it was not meant to be */
    if (!done) return false;
    b_clear(11, edge + 2, 11, 21, GROUND, GROUND);
    for (int y = burg_.y0; y <= burg_.y1; y++) for (int x = 1; x < 22; x++) if (burg_.walk && burg_iswalk(x, y) && C1[b_abs(x, y, BURG_UP)] & C_FLOOR && airy(b_abs(x, y, BURG_UP)) && FLOORT(C1[b_abs(x, y, BURG_UP)]) == 0) b_stain(x, y, x, y, BURG_UP);       /* no grass grows on the walk */
    b_sym(SYM_X);                                                   /* what lines the road */
    for (int k = 0; k < 2; k++) {
        const int x = burg_.road == 1 ? 9 : 8, y = burg_.road == 1 ? edge + 1 : edge + 2 + 2 * k; bool ok = burg_.road && (burg_.road > 1 || !k) && y < 22;
        for (int e = 0; e < 2 && ok; e++) { const int i = b_abs(e ? 22 - x : x, y, GROUND); ok = stands(i) && airy(i) && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)); }      /* on both sides or not at all */
        if (ok) b_put(x, y, GROUND, burg_.road == 1 ? 2 : 1, burg_.road == 1 ? P_PIPE : P_STATUE);
    }
    b_sym(SYM_NONE);
    kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, COUNT); memcpy(s_dist, s_vis, sizeof s_dist); burg_frames();
    b_niches(7, SG_NONE);
    return b_ok();
}
