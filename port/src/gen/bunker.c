/* The bunker: a military store in the rock. Its only entrance is a narrow cleft in a cliff, the gate of the exit lies right beside it.
 *
 * THE MISSION   one arrives in a clearing at the foot of the cliff and sees all of it at once: the cleft that splits the rock from top to bottom, lit loopholes high above, and beside the
 *               cleft the gate with EXIT on both sides, shut, two guards asleep before it. Through the cleft, through a sluice with two doors, into the ammunition store: a gift, nobody
 *               is there. From there on everything is built with a ruler: a gun gallery behind the loopholes, from which one looks down on the gate; below it floor by floor quarters,
 *               shooting ranges, halls, the command post. What opens the gate lies in the command room on the lowest floor; more seals close armoured doors on the way to it, each of them
 *               is lifted on another floor. Whoever sets the gate free sets off the alarm: the guards outside wake up. An emergency exit leads from down there straight up into the clearing,
 *               its door opens from inside only: one comes out beside the gate, and what was asleep is awake. A first aid room to rest lies on the way.
 * WHAT CHANGES  outside, where nothing is ruled: the clearing, the line of the cliff (straight, slanting, a bay, a bastion, a step), its foot (sheer, fallen rock, a ledge), whether its upper
 *               half stands back behind battlements, what crowns it (a cupola with a lit slit, needles of rock, a watch tower beside it), the cleft (a wedge, leaning, a slit, with a stone
 *               stuck in it), on which side of it the gate lies and what that is (flush between posts, in a block of concrete, in a vault, up a flight of steps), what lies before it (teeth
 *               against tanks, wire, crates, boulders, a trench with planks, a crater full of rain), whether one arrives on the same level or on higher ground above the steps.
 *               Inside: which way the sluice turns, the store and its racks; one to three floors, on each one to three of nine plans (quarters along a passage, a block between two
 *               passages, a hall, sunk or not, a shooting range, a command post with a passage round it, a crossing, a loading street with bays, a row of halls, a cistern), their size,
 *               where they lie and how they are turned; half floors and a post on the crest; what the rooms are for, what seals there are and where they are broken.
 * HOW           the outside on paper (bunker_course), then in rock; store, plans, emergency exit, ways, gallery, seals; every plan leaves openings (bunker_add) behind which a room may lie,
 *               as large as the rock allows (bunker_fit); they are filled until the map has its size, at last passages, shelves and frames until the ways are as narrow as they should be. */

enum { BUNKER_STRAIGHT, BUNKER_SLANT, BUNKER_BAY, BUNKER_BASTION, BUNKER_STEP, BUNKER_LINES };                          /* lines of the cliff */
enum { BUNKER_WEDGE, BUNKER_LEAN, BUNKER_SLIT, BUNKER_STUCK, BUNKER_CLEFTS };                                           /* the cleft */
enum { BUNKER_FLUSH, BUNKER_BLOCK, BUNKER_RECESS, BUNKER_RAMP, BUNKER_GATES };                                          /* the gate */
enum { BUNKER_TEETH, BUNKER_WIRE, BUNKER_BOULDERS, BUNKER_CARGO, BUNKER_TRENCH, BUNKER_CRATER, BUNKER_YARDS };          /* what lies before the cliff */
enum { BUNKER_SHEER, BUNKER_TALUS, BUNKER_LEDGE };                  /* the foot of the cliff */
enum { BUNKER_BARE, BUNKER_TURRET, BUNKER_TOWER, BUNKER_NEEDLES, BUNKER_CROWNS };       /* what stands on it or beside it */
enum { BUNKER_QUARTERS, BUNKER_BARRACK, BUNKER_HALL, BUNKER_RANGE, BUNKER_CORE, BUNKER_CROSS, BUNKER_STREET, BUNKER_ROW, BUNKER_CISTERN, BUNKER_PLANS };      /* plans of a floor */
enum { BUNKER_BUNKS, BUNKER_RACKS, BUNKER_COMMAND, BUNKER_ENGINE, BUNKER_CELLS, BUNKER_LANES, BUNKER_POOL, BUNKER_PLAIN, BUNKER_KINDS };                      /* furniture of a room */
enum { BUNKER_SEAL, BUNKER_STORE, BUNKER_NEST, BUNKER_PEACE };      /* what it is for */
enum { BUNKER_MAXSLOT = 90 };
typedef struct { int x, y, z, d, w, h, floor; bool core, used; } BunkerSlot;      /* room for a room: the cell of its opening, the way one walks in, how wide and deep it may be */
typedef struct { int x, y, w, h, o; } BunkerFit;                    /* the free rectangle behind an opening, and where in its front that lies */
static struct {
    int line, cleft, gate, yard, foot, crown, high, back; bool dark, merlons, hill;      /* hill: one arrives one level higher; foot and crown of the cliff, the height of the ridge, how many rows its upper half stands back (0: one sheer wall); bars instead of light in the loopholes of the gate */
    int c, f, gx, fx, side;         /* the column of the arrival; the row of the cliff; the columns of gate and cleft; +1: the cleft is in the east */
    int face[MW]; uint8_t air[MW][MW];      /* last row of rock in every column; the clearing */
    int gy;                         /* the row of the exit */
    int ex, ey, ed;                 /* the inner end of the cleft, the way the sluice leads from there */
    int nfl, z[5], plan[5];         /* the floors below, from top to bottom */
    int up, crest;                  /* the level of the gun gallery and of the post on the crest, 0 = none */
    int pool, sunk, flood;          /* the floor with the cistern, with a sunk hall, the one that stands under water; + 1, 0 = none */
    int most, least;                /* levels */
    int nseal, nin, seal[4], what[4], gated[4];      /* all seals; nin of them in the gate; gated[s]: the seal of the door before the room where s is broken, -1 = none */
    int nslot; BunkerSlot slot[BUNKER_MAXSLOT];
    int kind; bool broad, lane, peace;     /* the kind of room made last; a crate has been pushed for a seal; there is a place to rest */
    uint32_t more;                  /* small levels between the floors */
    int need, ends;                 /* cells of the great hall; blind ends so far */
} bunker_p;

static int bunker_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int bunker_g(int x) { return bunker_p.face[bunker_lim(x, 1, 21)]; }

/* ---------------------------------------------------------------- the plan */
static void bunker_levels(void)
{
    const int lev = want.levels, size = want.size, wet = want.water; int more[5] = { 0, 1, 2, 3, 4 };
    bunker_p.least = b_by(3, 5, 7, lev); bunker_p.most = b_by(4, 6, size ? 9 : 8, lev);
    int used = 1, n = lev == 0 ? 1 + (size > 0) : lev == 1 ? 2 : 3;
    if (lev || size == 2 || (size && b_pct(70)) || b_pct(35)) { bunker_p.up = 14; used++; }
    if (lev == 0 && size == 2) n = 2;
    if (lev == 1 && size && b_pct(35)) n = 3;
    bunker_p.nfl = n; for (int k = 0; k < n; k++) bunker_p.z[k] = 8 - 3 * k;
    used += n;
    if (used < bunker_p.most && !want.safe && b_pct(want.water ? 30 : 45)) { bunker_p.hill = true; used++; }
    if (wet) {                                                      /* a cistern has a level of its own; where there may not be another one the lowest floor stands under water */
        if (used < bunker_p.most) { bunker_p.pool = 1 + b_rn(n); used++; }
        else bunker_p.flood = n;
        if (bunker_p.yard == BUNKER_CRATER && used < bunker_p.most) used++; else if (bunker_p.yard == BUNKER_CRATER) bunker_p.yard = b_rn(4);
    } else if (bunker_p.yard == BUNKER_CRATER) bunker_p.yard = b_rn(5);
    if (bunker_p.yard == BUNKER_TRENCH) { if (used < bunker_p.most) used++; else bunker_p.yard = b_rn(4); }
    b_mix(more, 5);
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 5; k++) {
        if (used >= bunker_p.least && (pass || !b_pct(35))) continue;
        if (used >= bunker_p.most) break;
        if (more[k] == 0 && !bunker_p.sunk) { int f = b_rn(n); if (f + 1 == bunker_p.pool) f = (f + 1) % n; if (f + 1 != bunker_p.pool && f + 1 != bunker_p.flood) { bunker_p.sunk = f + 1; used++; } }
        if (more[k] == 1 && bunker_p.up && !bunker_p.crest) { bunker_p.crest = 17; used++; }
        if (more[k] == 2 && bunker_p.yard < BUNKER_TRENCH && want.size) { bunker_p.yard = BUNKER_TRENCH; used++; }
        if (more[k] == 4 && !bunker_p.hill) { bunker_p.hill = true; used++; }
        if (more[k] == 3 && bunker_p.nfl < 3) { bunker_p.z[bunker_p.nfl] = 8 - 3 * bunker_p.nfl; bunker_p.nfl++; used++; }
    }
}
static void bunker_plan(void)
{
    memset(&bunker_p, 0, sizeof bunker_p);
    bunker_p.line = b_rn(BUNKER_LINES); bunker_p.cleft = b_rn(BUNKER_CLEFTS); bunker_p.gate = b_rn(BUNKER_GATES); bunker_p.yard = b_rn(BUNKER_YARDS);
    bunker_p.need = want.size ? 84 : 48;
    bunker_p.foot = b_rn(3); bunker_p.crown = b_rn(BUNKER_CROWNS); bunker_p.high = 15 + b_rn(2); bunker_p.dark = b_pct(40);
    { static const int BACK[6] = { 0, 0, 2, 2, 3, 3 }; bunker_p.back = BACK[b_rn(6)]; bunker_p.merlons = b_pct(60); }
    if (want.safe) { bunker_p.line = BUNKER_STRAIGHT; bunker_p.gate = BUNKER_FLUSH; bunker_p.yard = BUNKER_WIRE; }
    bunker_levels();
    /* the seals */
    bunker_p.nseal = b_by(1, 2, 3, want.puzzles); if (bunker_p.nseal == 1 && want.size && b_pct(50)) bunker_p.nseal = 2;
    if (want.safe) bunker_p.nseal = 1;
    bunker_p.nin = bunker_p.nseal > 1 && b_pct(bunker_p.nseal == 2 ? 45 : 60) ? 2 : 1;
    if (bunker_p.nin == 2 && bunker_p.gate == BUNKER_RAMP) bunker_p.gate = b_rn(3);         /* two locks behind each other up there would be a level of their own */
    int kind[3] = { LK_KEY, LK_SWITCH, LK_WALL }; b_mix(kind, 3);
    for (int s = 0; s < 4; s++) { bunker_p.what[s] = kind[s % 3]; bunker_p.gated[s] = -1; }
    if (bunker_p.nin == 2 || b_pct(30)) bunker_p.what[bunker_p.nin - 1] = LK_FIELD;            /* the outer one of two can be seen through */
    for (int s = 0; s < bunker_p.nin; s++) if (bunker_p.what[s] == LK_WALL) bunker_p.what[s] = b_rn(2) ? LK_KEY : LK_SWITCH;      /* a gate looks like a gate */
    for (int s = bunker_p.nin; s < bunker_p.nseal; s++) bunker_p.gated[s - bunker_p.nin] = s;      /* what is not in the gate closes the rooms where the others are broken */
    /* the floors: no plan twice */
    int plan[8] = { BUNKER_QUARTERS, BUNKER_BARRACK, BUNKER_HALL, BUNKER_RANGE, BUNKER_CORE, BUNKER_CROSS, BUNKER_STREET, BUNKER_ROW }; b_mix(plan, 8);
    for (int k = 0; k < bunker_p.nfl; k++) bunker_p.plan[k] = plan[k];
    if (bunker_p.pool) { bunker_p.plan[bunker_p.pool - 1] = BUNKER_CISTERN; bunker_p.broad = bunker_p.nfl == 1 || b_pct(45); }
    if (bunker_p.sunk) { for (int k = 0; k < bunker_p.nfl; k++) if (bunker_p.plan[k] == BUNKER_HALL) bunker_p.plan[k] = plan[6]; bunker_p.plan[bunker_p.sunk - 1] = BUNKER_HALL; }
}

/* ---------------------------------------------------------------- outside: the clearing and the cliff */
static void bunker_course(void)                                     /* on paper */
{
    int *const face = bunker_p.face; const int wide = b_by(want.levels ? 5 : 4, 6, 8, want.size), s = bunker_p.side = b_rn(2) ? 1 : -1;
    bunker_p.f = 10 + b_rn(3); bunker_p.c = 11 + b_span(-2, 2);
    const int c = bunker_p.c, f = bunker_p.f, eye = c - 1, far = 3, near = 2 + b_rn(2);
    bunker_p.fx = eye + s * near; bunker_p.gx = eye - s * far;      /* the first of the four stands there: both lie in his view */
    const int wl = b_span(wide - 1, wide + 1), wr = b_span(wide - 1, wide + 1), tilt = b_rn(2) ? 1 : -1, more = b_rn(2), deep = 2 + more;
    int x0 = c - wl, x1 = c + wr; const int lo = (bunker_p.fx < bunker_p.gx ? bunker_p.fx - 2 : bunker_p.gx - 3), hi = (bunker_p.fx > bunker_p.gx ? bunker_p.fx + 2 : bunker_p.gx + 3);
    if (x0 > lo) x0 = lo;
    if (x1 < hi) x1 = hi;
    x0 = bunker_lim(x0, 1, 21); x1 = bunker_lim(x1, 1, 21);
    for (int x = 0; x < MW; x++) {
        int o = 0;
        switch (bunker_p.line) {
        case BUNKER_SLANT: o = tilt * (x - c) / 3; break;
        case BUNKER_BAY: o = abs(x - c) > 3 ? (abs(x - c) - 2) / 2 : 0; break;
        case BUNKER_BASTION: o = abs(x - bunker_p.gx) <= 2 ? deep : 0; break;
        case BUNKER_STEP: o = (x - (bunker_p.fx - s)) * s > 0 ? 0 : deep; if (deep > 2 && abs(x - bunker_p.gx) > 2) o--; break;
        default: break;
        }
        const int bump = b_rn(100); if (bunker_p.line != BUNKER_BASTION && abs(x - bunker_p.gx) > 2 && abs(x - bunker_p.fx) > 1) o += bump < 22 ? 1 : bump > 84 ? -1 : 0;
        face[x] = bunker_lim(f + bunker_lim(o, -2, abs(x - c) < 2 ? 1 : 3), 9, abs(x - bunker_p.gx) < 3 ? 12 : 14);        /* the guards must not lie before anybody's feet */
    }
    for (int x = bunker_p.gx - 2; x <= bunker_p.gx + 2; x++) if (x > 0 && x < 22) face[x] = face[bunker_p.gx];
    face[bunker_p.fx - 1] = face[bunker_p.fx + 1] = face[bunker_p.fx];
    /* the clearing: narrow where one arrives, wider towards the cliff, and no side like the other */
    int l = 5, r = 5;
    for (int y = 21; y > 0; y--) {
        const int a = b_rn(3), b = b_rn(3);
        if (y < 20) { l += a - (l > wl); r += b - (r > wr); if (l < 5) l = 5; if (r < 5) r = 5; }
        if (c - l < x0 || y < bunker_p.f + 4) l = c - x0;
        if (c + r > x1 || y < bunker_p.f + 4) r = x1 - c;
        for (int x = c - l; x <= c + r; x++) if (x > 0 && x < 22 && y > face[x]) bunker_p.air[y][x] = 1;
    }
    for (int k = 0; k < 6; k++) {                                   /* and its edge is worn */
        const int x = b_span(1, 21), y = b_span(bunker_p.f + 1, 21); int n = 0; for (int d = 0; d < 4; d++) { const int X = x + DX[d], Y = y + DY[d]; n += X > 0 && X < 22 && Y > 0 && Y < 22 && bunker_p.air[Y][X]; }
        if (n > 1 && y < 19 && y > face[x]) bunker_p.air[y][x] = 1;
    }
}
static void bunker_rock(void)                                       /* the cliff stands high, two needles beside the cleft, the ground around the clearing falls away to the south */
{
    int lump[8][8]; for (int b = 0; b < 8; b++) for (int a = 0; a < 8; a++) lump[b][a] = b_rn(3);
    const int fx = bunker_p.fx, tall = b_rn(2);
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) if (!bunker_p.air[y][x]) {
        const int bump = lump[(y + 1) / 3 % 8][(x + 1) / 3 % 8], f = bunker_g(x), over = y - f, by = abs(x - fx); const int high = bunker_p.crest ? 15 : bunker_p.high; int top = high + (over < -4 && bump > 1);
        if (over > 0) top = over > 5 ? 11 + (bump > 0) : over > 2 ? 12 + (bump > 1) : 13 + bump;       /* the shoulders */
        else if (by > 1 && over > -bunker_p.back) top = over == 0 && bunker_p.merlons && ((x ^ fx) & 1) ? 14 : 13;
        else if (by == 1 && over > -3) top = high + 1 + (tall && bump > 0);
        else if (by < 4 && over > -5) top = high + (bump > 0);
        if (over <= -bunker_p.back && over > -3 - bunker_p.back && bunker_p.crown == BUNKER_NEEDLES && !bunker_p.crest && by > 2 && (x * 5 + bunker_p.fx) % 7 < 2) top = high + 2 + (x & 1);
        if (over > 0 && (x == 0 || x == 22 || y == 22) && top < 12) top = 12;
        if (bunker_p.hill && y > 16 && top < 13) top = 13;
        b_fill(x, y, x, y, GROUND, top);
    }
    b_beat("Ankunft", 0, 1); int r = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (bunker_p.air[y][x]) {
        int e = x; while (e < 21 && bunker_p.air[y][e + 1]) e++;
        const int q = b_room(x, y, e, y, GROUND, 1, R_SKY | (r ? R_ADD : 0)); if (!r) r = q;
        x = e;
    }
    b_use(r, T_WAY);
    if (bunker_p.hill) {                                            /* the ground on which one arrives lies higher, broad steps lead down from it */
        for (int y = 19; y < 22; y++) for (int x = 1; x < 22; x++) if (bunker_p.air[y][x]) b_fill(x, y, x, y, GROUND, GROUND);
        int h = 0; for (int y = 19; y < 22; y++) for (int x = 1; x < 22; x++) if (bunker_p.air[y][x]) { int e = x; while (e < 21 && bunker_p.air[y][e + 1]) e++; const int q = b_room(x, y, e, y, GROUND + 1, 1, R_SKY | (h ? R_ADD : 0)); if (!h) h = q; x = e; }
        b_use(h, T_WAY); b_steps(bunker_p.c - 1, 17, bunker_p.c, 17, GROUND, 2, 1);
    }
}
static void bunker_split(void)                                      /* the cleft: one cell wide at the bottom, a bend in it, then the sluice */
{
    const int fx = bunker_p.fx, f = bunker_p.face[fx], n = 2, away = bunker_p.fx > bunker_p.gx ? 1 : -1, turn = b_pct(55); int x = fx, y = f, k = 0, room = 0, last = f;
    b_beat("Ankunft", 0, 1);
    for (;;) {
        const int q = b_way(x, y, x, y, GROUND, R_SKY | (room ? R_ADD : 0)); if (!room) room = q;
        for (int z = GROUND + 1; z < 19; z++) {
            const int up = z - GROUND; int a = 0, b = 0;
            switch (bunker_p.cleft) {
            case BUNKER_WEDGE: a = b = up > 4 ? 2 : up > 2 ? 1 : 0; break;
            case BUNKER_LEAN: a = up > 1 ? -(up / 2) + 1 : 0; b = up / 2; if (a < 0) a = 0; a = -a; break;
            case BUNKER_STUCK: a = b = up > 3; break;
            default: b = up > 4;
            }
            if (k > 1) { if (a > 0) a--; if (b > 0) b--; }          /* it closes towards its end */
            if (k > 3) a = b = 0;
            const int l = away > 0 ? -a : -b, r = away > 0 ? b : a;
            for (int X = x + l; X <= x + r; X++) if (X > 0 && X < 22 && !(bunker_p.cleft == BUNKER_STUCK && k == 0 && z == GROUND + 3)) b_clear(X, y, X, y, z, z);
        }
        if (x == fx) last = y;
        if (++k > n + turn) break;
        if (k == 2 && turn) x += away; else y--;
    }
    for (int Y = last - 1; Y >= 0; Y--) { const int lean = bunker_p.cleft == BUNKER_LEAN ? away : 0; b_clear(fx, Y, fx, Y, GROUND + 3, 18); if (fx + lean > 0 && fx + lean < 22) b_clear(fx + lean, Y, fx + lean, Y, GROUND + 4, 18); if (bunker_p.cleft == BUNKER_WEDGE && !lean) b_clear(fx - 1, Y, fx + 1, Y, GROUND + 5, 18); }      /* high up it goes through the whole ridge: one sees the sky in it */
    bunker_p.ex = x; bunker_p.ey = y; bunker_p.ed = turn && b_pct(50) ? (away > 0 ? 1 : 3) : b_pct(60) ? 0 : (away > 0 ? 1 : 3);
    if ((bunker_p.ed == 1 && x > 13) || (bunker_p.ed == 3 && x < 9) || y < 7) bunker_p.ed = y > 7 ? 0 : x > 11 ? 3 : 1;
    if ((bunker_p.ed == 1 && fx < bunker_p.gx && y >= bunker_p.face[bunker_p.gx] - 4 && x + 8 > bunker_p.gx) || (bunker_p.ed == 3 && fx > bunker_p.gx && y >= bunker_p.face[bunker_p.gx] - 4 && x - 8 < bunker_p.gx)) bunker_p.ed = 0;
}
static void bunker_exit(void)                                       /* the gate right beside the cleft, the guards before it */
{
    const int x = bunker_p.gx, g = GROUND, two = bunker_p.nin == 2; int y = bunker_p.face[x], z = g;
    b_beat("Ankunft", 0, 1);
    b_site(x - 3, 0, 7, MW, 0, false);
    switch (bunker_p.gate) {
    case BUNKER_BLOCK:                                              /* concrete before the rock, loopholes in it */
        b_fill(1, y + 1, 5, y + 1, g, g + 1); b_fill(2, y + 1, 4, y + 1, g + 2, g + 2); y++;
        b_sym(SYM_X); b_clear(1, y, 1, y, g + 1, g + 1); b_put(1, y, g + 1, 1, bunker_p.dark ? P_PIPE : P_FIELD); b_sym(SYM_NONE);
        break;
    case BUNKER_RECESS:                                             /* a vault in the rock, open to the front */
        b_room(2, y - 1, 4, y, g, 2, R_PLATE | R_SKY); b_sym(SYM_X); b_put(2, y, g, 2, P_PIPE); b_sym(SYM_NONE); y -= 2;
        break;
    case BUNKER_RAMP:
        b_fill(2, y + 1, 4, y + 1, g, g); b_way(3, y + 1, 3, y + 1, g + 1, R_SKY); b_stairs(3, y + 3, g, 0, 1); z = g + 1;
        b_sym(SYM_X); b_put(2, y + 1, g + 1, 1, P_PIPE); b_put(1, y + 1, g, 3, P_PIPE); b_sym(SYM_NONE);
        break;
    default: b_sym(SYM_X); b_put(1, y + 1, g, 3, P_PIPE); b_sym(SYM_NONE);
    }
    b_exit(3, y - 1 - 2 * two, z, 2); bunker_p.gy = y - 1 - 2 * two;
    if (two) { b_way(3, y - 1, 3, y - 1, z, R_PLATE); bunker_p.seal[0] = b_lock(bunker_p.what[0], 3, y - 2, z, 0); }
    bunker_p.seal[two] = b_lock(bunker_p.what[two], 3, y, z, 0); b_beside(3, y, z, 0, SG_EXIT);
    const int row = y + (bunker_p.gate == BUNKER_RECESS ? 4 : 2);
    b_sym(SYM_X); bunker_p.seal[3] = b_lock(LK_EGG, 2, row, g, 0); b_sym(SYM_NONE);          /* they sleep until somebody breaks the first seal of the gate */
    for (int v = y + 1; v <= row + 1; v++) for (int u = 2; u < 5; u++) if (b_open(u, v, g)) b_keep(u, v, g);
    b_end();
}
static bool bunker_sight(int x, int y)                              /* lies this cell where the first of the four sees cleft and gate? */
{
    const int eye = bunker_p.c - 1, deep = 20 - y, all = 20 - bunker_p.f, l = bunker_p.gx < bunker_p.fx ? bunker_p.gx - 2 : bunker_p.fx - 1, r = bunker_p.gx < bunker_p.fx ? bunker_p.fx + 1 : bunker_p.gx + 2;
    return (x - eye) * all >= (l - eye) * deep - all / 2 && (x - eye) * all <= (r - eye) * deep + all / 2;
}
static bool bunker_onview(int x, int y)                             /* or even right before the gate? */
{
    const int eye = bunker_p.c - 1, all = 20 - bunker_p.face[bunker_p.gx], v = (x - eye) * all - (bunker_p.gx - eye) * (20 - y); return v <= all * 3 / 2 && v >= -all * 3 / 2;
}
static bool bunker_yardfree(int x, int y) { return x > 0 && y > 0 && x < 22 && y < 22 && b_stand(x, y, GROUND) && s_rm[b_abs(x, y, GROUND)] && !(s_fl[b_abs(x, y, GROUND)] & (F_KEEP | F_FIX | F_TAKEN)) && thing_(b_abs(x, y, GROUND)) < 0 && !cuts(b_abs(x, y, GROUND)); }
static void bunker_road(void)                                       /* plates lead from the arrival to the cleft */
{
    int x = bunker_p.c, y = bunker_p.hill ? 16 : 21; const int to = bunker_p.face[bunker_p.fx] + 1, bend = b_span(to + 1, bunker_p.hill ? 15 : 18);
    for (; y > bend; y--) { b_floor(x, y, x, y, GROUND); b_keep(x, y, GROUND); }
    for (;; x += bunker_p.fx > x ? 1 : -1) { b_floor(x, y, x, y, GROUND); b_keep(x, y, GROUND); if (x == bunker_p.fx) break; }
    for (; y >= to; y--) { b_floor(x, y, x, y, GROUND); b_keep(x, y, GROUND); }
}
static void bunker_yard(void)
{
    for (int x = bunker_p.c - 1; x <= bunker_p.c; x++) for (int y = bunker_p.face[x] + 1; y < 20; y++) b_keep(x, y, GROUND);          /* the view stays free */
    const int f = bunker_p.f, g = GROUND, r0 = f + 3 + (bunker_p.gate == BUNKER_RAMP); const int odd = b_rn(2), q = want.water == 2 ? 4 : 2 + b_rn(2);
    b_beat("Lichtung", 1, 1);
    for (int x = 1; x < 22; x++) {                                  /* what has come down lies along the cliff, or a ledge runs along it; never before the gate and the cleft */
        const int y = bunker_p.face[x] + 1, dice = b_rn(100); if (bunker_p.foot == BUNKER_SHEER || abs(x - bunker_p.gx) < 4 || abs(x - bunker_p.fx) < 2 || y > 17 || !b_open(x, y, g)) continue;
        if (bunker_p.foot == BUNKER_LEDGE) { if (bunker_yardfree(x, y)) b_fill(x, y, x, y, g, g + 1 + (dice > 80)); }
        else if (dice < 60) { if (bunker_yardfree(x, y)) b_fill(x, y, x, y, g, g + dice % 2); if (dice < 25 && bunker_yardfree(x, y + 1)) b_fill(x, y + 1, x, y + 1, g, g); }
    }
    if (bunker_p.crown == BUNKER_TURRET && !bunker_p.crest) {       /* a cupola of concrete over the gate, light in its slit */
        const int x = bunker_p.gx, y = bunker_p.face[x] - bunker_p.back, z = bunker_p.high + 1; b_fill(x - 2, y - 3, x + 2, y - 1, z - 1, z); b_fill(x - 1, y - 3, x + 1, y - 1, z + 1, z + 1); b_clear(x - 1, y - 1, x + 1, y - 1, z, z);
        for (int a = -1; a < 2; a++) b_put(x + a, y - 1, z, 1, P_FIELD);
        b_put(x, y - 2, z + 2, 1, P_PIPE);
    }
    if (bunker_p.crown == BUNKER_TOWER) {                           /* a watch tower at the edge of the clearing */
        int n = 0, bx = 0, by = 0;
        for (int y = f + 2; y < 17; y++) for (int x = 1; x < 20; x++) {
            bool ok = true, wall = false; for (int b = 0; b < 3 && ok; b++) for (int a = 0; a < 3 && ok; a++) ok = bunker_yardfree(x + a, y + b) && !bunker_sight(x + a, y + b);
            for (int b = 0; b < 3; b++) wall |= b_solid(x - 1, y + b, g) || b_solid(x + 3, y + b, g);
            if (ok && wall && b_rn(++n) == 0) { bx = x; by = y; }
        }
        if (n) { b_fill(bx, by, bx + 2, by + 2, g, g + 2); b_fill(bx, by, bx + 2, by, g + 3, g + 3); for (int a = 0; a < 3; a += 2) b_fill(bx + a, by + 1, bx + a, by + 2, g + 3, g + 3); b_put(bx + 1, by + 1, g + 3, 1, P_FIELD); b_fill(bx, by, bx + 2, by + 2, g + 4, g + 4); b_put(bx + 1, by + 1, g + 5, 2, P_PIPE); }
    }
    switch (bunker_p.yard) {
    case BUNKER_TEETH:                                              /* rows of blocks, one row in the gaps of the other */
        for (int y = r0; y <= r0 + 3 && y < 19; y += 3) for (int x = 2 + odd + (y > r0); x < 21; x += 3) if (!bunker_onview(x, y) && bunker_yardfree(x, y)) b_fill(x, y, x, y, g, g);
        break;
    case BUNKER_WIRE:                                               /* posts of an entanglement */
        for (int y = r0; y <= r0 + 2 && y < 18; y += 2) for (int x = 1 + odd; x < 22; x += 2) if (bunker_yardfree(x, y)) b_put(x, y, g, 1, P_PIPE);
        break;
    case BUNKER_CARGO:
        for (int y = r0; y <= r0 + 2 && y < 18; y += 2) for (int x = 2 + odd; x < 21; x += 2 + (x & 1)) if (s_ncrate < 7 && !bunker_onview(x, y) && bunker_yardfree(x, y) && bunker_yardfree(x + 1, y)) b_crate(x, y, g);
        break;
    case BUNKER_TRENCH: {                                           /* from one side to the other, planks where the road is, steps up on one side */
        int y = r0 + 1, r = 0, n = 0, bx = 0, bd = 0; if (y > (bunker_p.hill ? 14 : 17)) y = bunker_p.hill ? 14 : 17;
        for (int x = 2; x < 21; x++) for (int d = 0; d < 3; d += 2) { bool ok = bunker_p.air[y][x]; for (int k = 1; k < 4 && ok; k++) ok = b_stand(x, y + k * DY[d], g) && !(s_fl[b_abs(x, y + k * DY[d], g)] & (F_KEEP | F_FIX | F_TAKEN)); if (ok && b_rn(++n) == 0) { bx = x; bd = d; } }
        if (!n) { for (int x = 1 + odd; x < 22; x += 2) if (bunker_yardfree(x, y)) b_put(x, y, g, 1, P_PIPE); break; }
        int a = bx, b = bx; while (a > 1 && bunker_p.air[y][a - 1] && b_open(a - 1, y, g)) a--;
        while (b < 21 && bunker_p.air[y][b + 1] && b_open(b + 1, y, g)) b++;
        for (int x = a; x <= b; x++) {
            const bool keep = s_fl[b_abs(x, y, g)] & F_KEEP; const int way = b_way(x, y, x, y, g - 1, R_SKY | (r ? R_ADD : 0)); if (!r) r = way;
            b_clear(x, y, x, y, g, g); if (keep) b_floor(x, y, x, y, g);
        }
        b_stairs(bx, y + DY[bd], g - 1, bd, 1);
        break; }
    case BUNKER_CRATER: {                                           /* what a shell has left, full of rain */
        const int side = b_rn(2), rx = b_span(2, 3), x = side ? bunker_p.c + 1 + rx : bunker_p.c - 2 - rx; b_save(0);
        const int l = b_lake(x, r0 + 2, rx, 2, g, q); if (l) b_use(l, T_POOL);
        if (!l || s_room[l].x1 - s_room[l].x0 < 2 || !b_shore(x, r0 + 2, g)) { b_undo(0); for (int X = 1 + odd; X < 22; X += 2) if (bunker_yardfree(X, r0)) b_put(X, r0, g, 1, P_PIPE); }
        break; }
    default: break;
    }
    /* boulders that have come down */
    const int most = bunker_p.yard == BUNKER_BOULDERS ? 9 : 3;
    for (int k = 0, n = 0; k < 40 && n < most; k++) {
        const int x = b_span(1, 21), y = b_span(f + 2, 17), tall = b_rn(3); const bool seen = bunker_sight(x, y) || bunker_sight(x - 1, y) || bunker_sight(x + 1, y); if (!bunker_yardfree(x, y) || (seen && (bunker_p.yard != BUNKER_BOULDERS || y > 16 || n > 3 || bunker_onview(x, y))) || abs(x - bunker_p.c) < 2 + (y > 14) || (y > 15 && abs(x - bunker_p.c) < 5)) continue;
        b_fill(x, y, x, y, g, g + (tall > 1 && !seen)); n++;
        const int d = b_rn(4), X = x + DX[d], Y = y + DY[d]; if (bunker_yardfree(X, Y) && !bunker_sight(X, Y) && Y < 18) b_fill(X, Y, X, Y, g, g);
    }
}
static bool bunker_view(void)                                       /* everybody looks to where he sees farthest, and that has to be the cliff: where a side view is as long a boulder lies */
{
    for (int k = 0; k < 4; k++) for (int d = 1; d < 4; d++) {
        const int i = s_startc[k], far = sight(i, 0); if (sight(i, d) < far) continue;
        int best = -1, score = 99, j = i;
        for (int n = 1; n < far; n++) { j = stepc(j, d); if (cz(j) == GROUND && bunker_yardfree(cx(j), cy(j))) { const int v = abs(n - 4); if (v < score && n > 1) { score = v; best = j; } } }
        if (best < 0) continue;                                     /* the kit finds something */
        b_fill(cx(best), cy(best), cx(best), cy(best), GROUND, GROUND);
    }
    return true;
}

/* ---------------------------------------------------------------- inside: rooms for rooms */
static uint8_t bunker_crust[CELLS];                                 /* rock beside the open air: nothing may be dug there while the inside is built */
static void bunker_guard(bool on)
{
    if (!on) { for (int i = 0; i < CELLS; i++) if (bunker_crust[i]) { s_fl[i] &= (uint8_t)~F_FIX; bunker_crust[i] = 0; } return; }
    memset(bunker_crust, 0, sizeof bunker_crust);
    for (int i = GROUND * AREA; i < 18 * AREA; i++) if (!hard(i) && (!(s_fl[i] & F_IN) || (s_fl[i] & F_SHUT))) {
        if (airy(i)) s_fl[i] |= F_SHUT;
        if (cz(i) != GROUND && cz(i) != GROUND + 3) continue;
        for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) { const int j = ci(cx(i) + a, cy(i) + b, cz(i)); if (j >= 0 && hard(j) && !(s_fl[j] & F_FIX)) { s_fl[j] |= F_FIX; bunker_crust[j] = 1; } }
    }
    for (int i = AREA; i < 18 * AREA; i++) if (stairlo(i)) for (int u = 0; u < 2; u++) for (int l = 0; l < 2; l++) for (int e = 1; e < 4; e++) {       /* nor beside a flight of stairs */
        const int d = thing_(i) - 8, c = (u ? stepc(i, d) : i) + l * AREA, j = stepc(c, (d + e) & 3); if (e == 2 && (u || !l)) continue;
        if (j >= 0 && hard(j) && !(s_fl[j] & F_FIX)) { s_fl[j] |= F_FIX; bunker_crust[j] = 1; }
    }
    for (int y = bunker_p.gy - 1; y <= bunker_p.face[bunker_p.gx]; y++) for (int x = bunker_p.gx - 2; x <= bunker_p.gx + 2; x++) {       /* the same round the gate */
        const int i = ci(x, y, GROUND); if (i < 0) continue;
        if (airy(i)) s_fl[i] |= F_SHUT; else if (hard(i) && !(s_fl[i] & F_FIX)) { s_fl[i] |= F_FIX; bunker_crust[i] = 1; }
    }
}
static int bunker_hard[MW + 1][MW + 1], bunker_soft[MW + 1][MW + 1];
static void bunker_survey(int z)
{
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        const int i = ci(x, y, z);
        bunker_hard[y + 1][x + 1] = bunker_hard[y][x + 1] + bunker_hard[y + 1][x] - bunker_hard[y][x] + (hard(i) && !(s_fl[i] & F_FIX));
        bunker_soft[y + 1][x + 1] = bunker_soft[y][x + 1] + bunker_soft[y + 1][x] - bunker_soft[y][x] + (hard(i) && diggable(0, x, y, z));
    }
}
static int bunker_sum(int s[MW + 1][MW + 1], int x0, int y0, int x1, int y1) { return x0 < 0 || y0 < 0 || x1 > 22 || y1 > 22 ? -1 : s[y1 + 1][x1 + 1] - s[y0][x1 + 1] - s[y1 + 1][x0] + s[y0][x0]; }
static bool bunker_fit(const BunkerSlot *q, int wmin, int hmin, BunkerFit *out)          /* the largest room behind this opening; bunker_survey() first, site of the whole map */
{
    const int dx = DX[q->d], dy = DY[q->d], ax = q->d == 0 ? 1 : q->d == 2 ? -1 : 0, ay = q->d == 1 ? 1 : q->d == 3 ? -1 : 0; int best = 0;       /* ax, ay: along the front, from column 0 to column w-1 */
    if (!standsat(0, q->x - dx, q->y - dy, q->z) || (s_fl[ci(q->x - dx, q->y - dy, q->z)] & F_KEEP) || !diggable(0, q->x, q->y, q->z)) return false;
    for (int w = q->w; w >= wmin; w--) for (int h = q->h; h >= hmin; h--) for (int o = 0; o < w; o++) {
        const int v = w * h * 8 - abs(2 * o - w + 1); if (v <= best) continue;
        const int px = q->x + dx - o * ax, py = q->y + dy - o * ay, qx = px + (w - 1) * ax + (h - 1) * dx, qy = py + (w - 1) * ay + (h - 1) * dy;
        const int x0 = px < qx ? px : qx, x1 = px < qx ? qx : px, y0 = py < qy ? py : qy, y1 = py < qy ? qy : py;
        if (x0 < 1 || y0 < 1 || x1 > 21 || y1 > 21 || bunker_sum(bunker_soft, x0, y0, x1, y1) != w * h || bunker_sum(bunker_hard, x0 - 1, y0 - 1, x1 + 1, y1 + 1) != (w + 2) * (h + 2)) continue;
        best = v; *out = (BunkerFit){ q->d == 1 ? x0 - 1 : x0, q->d == 2 ? y0 - 1 : y0, w, h, o };
    }
    return best > 0;
}
static void bunker_begin(const BunkerSlot *q, const BunkerFit *f) { b_site(f->x, f->y, f->w, f->h + 1, q->d, false); }
static int bunker_now;                                              /* the floor that is drawn: 0 .. nfl-1, -1 the ground, -2 the gallery */
static void bunker_add(int x, int y, int z, int d, int w, int h)    /* an opening in the coordinates of the plan, at all its images */
{
    for (int k = 0; k < s_nim; k++) {
        const int i = at(k, x, y, z); if (i < 0 || bunker_p.nslot >= BUNKER_MAXSLOT) continue;
        const BunkerSlot q = { cx(i), cy(i), z, dirof(k, d), w, h, bunker_now, false, false }; bool there = q.x < 2 || q.y < 2 || q.x > 20 || q.y > 20;
        for (int n = 0; n < bunker_p.nslot && !there; n++) there = bunker_p.slot[n].x == q.x && bunker_p.slot[n].y == q.y && bunker_p.slot[n].z == z;
        if (!there) bunker_p.slot[bunker_p.nslot++] = q;
    }
}

/* ---------------------------------------------------------------- the rooms: a rectangle 0..w-1, 0..h-1, the opening at o, h */
static bool bunker_fits(int kind, int w, int h)
{
    switch (kind) {
    case BUNKER_BUNKS: return w >= 3 && h >= 3;
    case BUNKER_RACKS: return w >= 3 && h >= 4;
    case BUNKER_COMMAND: return w >= 4 && h >= 4;
    case BUNKER_ENGINE: return w >= 5 && h >= 3;
    case BUNKER_CELLS: return w >= 4 && h >= 3 && w < 8;
    case BUNKER_LANES: return w >= 5 && h >= 4 && (w & 1);
    default: return true;
    }
}
static int bunker_task(int role) { return role == BUNKER_SEAL ? T_GUARD : role == BUNKER_STORE ? T_STORE : role == BUNKER_PEACE ? T_REST : T_NEST; }
static void bunker_solve(int s, int w, int h, int o, int z, bool console)          /* on a console in the middle of the room, or at its back wall */
{
    const bool key = bunker_p.what[s] == LK_KEY; const int m = w / 2;
    if (console) {
        const int y = h > 4 ? h / 2 - 1 : 1;
        if (key) { b_key(bunker_p.seal[s], m, y, z); return; }
        b_fill(m, y, m, y, z, z); b_button(bunker_p.seal[s], m, y, z);
        return;
    }
    int x = m; if (!b_stand(x, 0, z) || thing_(b_abs(x, 0, z)) >= 0) x = o;
    if (key) b_key(bunker_p.seal[s], x, 0, z); else b_press(bunker_p.seal[s], x, 0, z, 0);
    b_sign(x - 1, -1, z, SG_OPEN); b_sign(x + 1, -1, z, SG_OPEN);
}
static int bunker_room(int kind, int w, int h, int o, int z, int role, int s)
{
    const int high = b_high(0, 0, w - 1, h - 1, z, 2), m = w / 2; int r;
    if (!bunker_fits(kind, w, h)) kind = BUNKER_PLAIN;
    bunker_p.kind = kind;
    if (kind == BUNKER_CELLS) {                                     /* a passage, narrow cells on both sides */
        bunker_p.ends += (h + 1) / 2 * ((o > 0) + (o < w - 1));
        r = b_way(o, h - 1, o, 0, z, R_PLATE);
        for (int y = 0; y < h; y += 2) for (int side = 0; side < 2; side++) { const int e = side ? w - 1 : 0; if (e != o) b_way(o + (side ? 1 : -1), y, e, y, z, R_PLATE | R_ADD); }
        b_use(r, role == BUNKER_SEAL ? T_GUARD : role == BUNKER_STORE || role == BUNKER_PEACE ? T_STORE : T_CELLS);
        if (role == BUNKER_SEAL) bunker_solve(s, w, h, o, z, false);
        return r;
    }
    r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE); b_use(r, bunker_task(role));
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    switch (kind) {
    case BUNKER_BUNKS:                                              /* beds along the walls */
        for (int y = 0; y < h - 1; y += 2) { b_fill(0, y, 0, y, z, z); if (w > 3) b_fill(w - 1, y, w - 1, y, z, z); }
        break;
    case BUNKER_RACKS:                                              /* shelves with aisles between them, one can walk round every one */
        for (int x = 1; x < w - 1; x += 2) if (x != o || h > 4) b_fill(x, 1, x, h - 2 - (x == o), z, z);
        break;
    case BUNKER_ENGINE:
        for (int x = 1; x < w - 1; x += 2) { if (h > 3 || x != o) b_put(x, 1, z, high, P_PIPE); if (h > 4) b_put(x, h - 2, z, high, P_PIPE); }
        break;
    case BUNKER_LANES:                                              /* a small range: lanes with windows between them */
        for (int x = 1; x < w - 1; x += 2) for (int y = 1; y < h - 1 - (x == o); y++) b_put(x, y, z, high, y & 1 ? P_STONE : P_FIELD);
        break;
    case BUNKER_COMMAND:
        if (role != BUNKER_SEAL) { b_fill(m, h / 2 - 1, m, h / 2 - 1, z, z); if (high > 1) b_put(m, h / 2 - 1, z + 1, 1, P_FIELD); }
        if (w > 5 && h > 4) { b_put(0, 0, z, high, P_PIPE); b_put(w - 1, 0, z, high, P_PIPE); b_put(0, h - 1, z, high, P_PIPE); b_put(w - 1, h - 1, z, high, P_PIPE); }
        break;
    default:
        if (w >= 5 && h >= 3) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h > 4) { b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); } }
    }
    if (role == BUNKER_SEAL) bunker_solve(s, w, h, o, z, kind == BUNKER_COMMAND);
    return r;
}
static void bunker_lane(int w, int h, int z, int s)                 /* a crate that has to be pushed onto a switch at the end of its lane, before the eyes of the guard */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE); b_way(0, 1, 0, 0, z, R_PLATE); b_crates(bunker_p.seal[s], 0, 0, z, 1, w - 2);
    b_sign(0, -1, z, SG_PUSH); b_sign(1, 1, z, SG_PUSH); b_use(r, T_NEST); bunker_p.lane = true;
}
static int bunker_sign(int role, int kind) { return role == BUNKER_STORE || role == BUNKER_PEACE ? SG_NONE : kind == BUNKER_CELLS ? SG_HOLD : kind == BUNKER_ENGINE ? SG_RAYS : SG_MONSTER; }
static void bunker_open(int o, int h, int z, int gate, int sign)    /* the way into a room: a frame, a door, or an armoured door that a seal opens */
{
    if (gate >= 0) { bunker_p.seal[gate] = b_lock(bunker_p.what[gate], o, h, z, 0); b_beside(o, h, z, 0, SG_LOCK); return; }
    if (b_cells() > 42 * (s_ndoor + 2) && s_ndoor < 20 && b_pct(55)) b_door(o, h, z, 0); else b_arch(o, h, z, 0);
    if (sign) b_beside(o, h, z, 0, sign);
}

/* ---------------------------------------------------------------- the plans of the floors, each in a site of its own, w cells across and l deep */
static void bunker_quarters(int w, int l, int z)                    /* rooms in step along a passage, a square in its middle */
{
    const int m = l / 2, c = w / 2, a = w > 15 ? 2 : 1;
    b_beat("Gaenge", 1, 1); b_use(b_way(0, m, w - 1, m, z, R_PLATE), T_WAY);
    b_sym(SYM_XY);
    b_use(b_room(c - a, m - 1, c, m + 1, z, 2, R_PLATE), T_HALL); b_arch(c - a - 1, m, z, 1);
    for (int x = 1; x < c - a - 1; x += 4) bunker_add(x, m - 1, z, 0, 3, 4);
    bunker_add(c, m - 2, z, 0, 5, 5); bunker_add(-1, m, z, 3, 5, 5);
    b_sym(SYM_NONE);
}
static void bunker_barrack(int w, int l, int z)                     /* a block of rooms between two passages */
{
    const int m = l / 2, c = w / 2, both = b_rn(2); const bool mid = w == 13;
    b_beat("Gaenge", 1, 1);
    b_way(0, 0, w - 1, 0, z, R_PLATE); b_way(w - 1, 1, w - 1, l - 1, z, R_PLATE | R_ADD); b_way(w - 2, l - 1, 0, l - 1, z, R_PLATE | R_ADD); b_way(0, l - 2, 0, 1, z, R_PLATE | R_ADD); b_use(s_newest, T_WAY);
    if (mid) b_way(c, 1, c, l - 2, z, R_PLATE);
    b_beat("Mannschaftsraeume", 3, 1);
    for (int x = 2, n = 0; x + 2 < w - 1; x += 4 + 2 * mid, n++) {
        const bool top = n & 1; b_site(x, top ? 1 : 2, 3, l - 3, top ? 2 : 0, false);
        bunker_room(n % 3 == 2 ? BUNKER_RACKS : BUNKER_BUNKS, 3, l - 4, 1, z, n % 3 == 1 ? BUNKER_STORE : BUNKER_NEST, 0);
        bunker_open(1, l - 4, z, -1, SG_NONE); if (both) b_arch(1, -1, z, 0);
        b_end();
    }
    b_sym(SYM_XY); for (int x = 3; x <= c; x += 4) bunker_add(x, -1, z, 0, 3, 4);
    bunker_add(-1, m, z, 3, 5, 4); b_sym(SYM_NONE);
}
static void bunker_hall(int w, int l, int z)                        /* a great hall; with a sunk floor a gallery runs along its walls */
{
    const bool sunk = bunker_now >= 0 && bunker_p.sunk == bunker_now + 1; const int c = w / 2, m = l / 2, look = b_rn(4), zf = z - sunk, h = 2 + sunk;
    b_beat("Hallen", 3, 1);
    const int r = b_room(0, 0, w - 1, l - 1, zf, h, R_PLATE); b_use(r, T_HALL);
    b_sym(SYM_XY);
    if (sunk) { b_floor(0, 0, c, 0, z); b_floor(0, 0, 0, m, z); }
    if (sunk) for (int k = 1; k <= c || k <= m; k += 4) { if (k <= c) b_put(k, 1, zf, h, P_PIPE); if (k <= m) b_put(1, k, zf, h, P_PIPE); }         /* columns along the balustrade */
    else {                                                          /* columns in two rows, never so near to each other that the hall falls apart */
        const bool stone = look == 1 && w > 10 && l > 8;
        b_put(2, 2, zf, h, stone ? P_STONE : P_PIPE); if (w > 10) b_put(c, 2, zf, h, stone ? P_STONE : P_PIPE); if (l > 10) b_put(2, m, zf, h, stone ? P_STONE : P_PIPE);
        if (look == 2 && w > 8 && l > 8) b_fill(c - 1, m, c, m, zf, zf);
        if (look == 3 && w > 8 && l > 8) b_put(c, m, zf, h, P_FIELD);           /* what the generator below glows with */
    }
    b_sym(SYM_NONE);
    if (sunk) { b_sym(SYM_180); b_stairs(2, m, zf, 3, 1); b_sym(SYM_NONE); }
    b_sym(SYM_XY); bunker_add(c, -1, z, 0, 5, 5); bunker_add(2, -1, z, 0, 3, 4); if (w > 12) bunker_add(5, -1, z, 0, 3, 4);
    bunker_add(-1, m, z, 3, 5, 5); if (l > 8) bunker_add(-1, 1, z, 3, 3, 4);
    b_sym(SYM_NONE);
}
static void bunker_range(int w, int l, int z)                       /* the shooting range: the stand, lanes with windows between them, the pit of the targets */
{
    const int c = w / 2, last = l - 4; b_beat("Hallen", 3, 1);
    b_use(b_room(0, 0, w - 1, last, z, 2, R_PLATE), T_NEST); b_beat("Vorraeume", 2, 1); b_use(b_room(0, l - 3, w - 1, l - 1, z, 2, R_PLATE), T_HALL);
    const bool fine = b_pct(65);                                    /* narrow lanes for one each, or broad ones */
    for (int x = fine ? 1 : 3; x < w; x += fine ? 2 : 4) for (int y = 2; y <= last; y++) { const bool window = y > 2 && y < last && ((y - 2) & 1); for (int k = 0; k < 2; k++) b_put(x, y, z + k, 1, window ? P_FIELD : P_STONE); }
    for (int x = 0; x < w && !fine; x++) if (x % 4 == 1) b_keep(x, last, z); else if (x % 4 != 3) b_put(x, last, z, 1, P_PIPE);
    b_sym(SYM_X);
    bunker_add(-1, l - 2, z, 3, 3, 4); bunker_add(c, l, z, 2, 5, 5); bunker_add(1, l, z, 2, 3, 4); bunker_add(-1, 1, z, 3, 3, 5); bunker_add(c, -1, z, 0, 5, 4); bunker_add(1, -1, z, 0, 3, 3);
    if (l > 10) bunker_add(-1, 5, z, 3, 3, 4);
    b_sym(SYM_NONE);
}
static void bunker_core(int w, int l, int z)                        /* a passage round the command post; its windows follow when the room is there */
{
    const int c = w / 2, m = l / 2, n = bunker_p.nslot; b_beat("Gaenge", 1, 1);
    b_way(0, 0, w - 1, 0, z, R_PLATE); b_way(w - 1, 1, w - 1, l - 1, z, R_PLATE | R_ADD); b_way(w - 2, l - 1, 0, l - 1, z, R_PLATE | R_ADD); b_way(0, l - 2, 0, 1, z, R_PLATE | R_ADD); b_use(s_newest, T_WAY);
    bunker_add(c, l - 2, z, 0, w - 4, l - 4); if (bunker_p.nslot > n) bunker_p.slot[n].core = true;
    b_sym(SYM_XY); bunker_add(2, -1, z, 0, 3, 4); if (w > 11) bunker_add(c, -1, z, 0, 3, 4); bunker_add(-1, m, z, 3, 5, 5); b_sym(SYM_NONE);
}
static void bunker_windows(int w, int h, int z)                     /* loopholes with a field in them in the walls of a room, wherever somebody stands on the other side */
{
    for (int side = 0; side < 4; side++) for (int k = 1; k < (side & 1 ? h : w) - 1; k += 2) {
        const int x = side == 0 || side == 2 ? k : side == 1 ? w : -1, y = side & 1 ? k : side ? h : -1, d = side, e = (d + 1) & 3;
        if (!diggable(0, x, y, z) || !b_solid(x + DX[e], y + DY[e], z) || !b_solid(x - DX[e], y - DY[e], z) || !b_stand(x + DX[d], y + DY[d], z) || !b_stand(x - DX[d], y - DY[d], z) || (s_fl[b_abs(x, y, z)] & F_FIX) || s_sg[b_abs(x, y, z)]) continue;
        b_way(x, y, x, y, z, R_PLATE | R_ADD); b_put(x, y, z, 1, P_FIELD);
    }
}
static void bunker_cross(int w, int l, int z)                       /* a crossing, wings between its arms */
{
    const int c = w / 2, m = l / 2; const bool broad = b_pct(40);
    b_beat("Vorraeume", 2, 1); b_use(b_room(c - 2, m - 2, c + 2, m + 2, z, 2, R_PLATE), T_HALL);
    b_beat("Gaenge", 1, 1);
    b_sym(SYM_XY);
    b_way(0, m, c - 3, m, z, R_PLATE); b_arch(c - 3, m, z, 1);
    if (broad) b_use(b_room(c - 1, 0, c, m - 3, z, 2, R_PLATE), T_HALL); else { b_way(c, 0, c, m - 3, z, R_PLATE); b_arch(c, m - 3, z, 0); }
    b_put(c - 1, m - 1, z, 2, P_PIPE);
    for (int x = c - 5; x > 0; x -= 4) bunker_add(x, m - 1, z, 0, 3, 4);
    for (int y = m - 5; y > 0; y -= 4) bunker_add(c - 1 - broad, y, z, 3, 3, 4);
    bunker_add(-1, m, z, 3, 5, 5); bunker_add(c, -1, z, 0, 5, 5);
    b_sym(SYM_NONE);
}
static void bunker_street(int w, int l, int z)                      /* a loading street, bays in step on both sides */
{
    b_beat("Vorraeume", 2, 1); b_use(b_room(0, 0, w - 1, l - 1, z, 2, R_PLATE), T_HALL);
    for (int y = 3; y < l - 1; y += 4) b_put(w / 2, y, z, w > 3 ? 2 : 1, P_PIPE);
    b_sym(SYM_X); for (int y = 1; y < l; y += 4) bunker_add(-1, y, z, 3, 3, 3 + (want.size > 0)); b_sym(SYM_Y); bunker_add(w / 2, -1, z, 0, 5, 5); b_sym(SYM_NONE);
}
static void bunker_row(int w, int l, int z)                         /* three halls in a row, a service passage behind them */
{
    const int a = w > 16 ? 5 : 4, b = w - 2 * a - 2, h = l - 2, y0 = b_rn(2) ? 1 : h - 2;
    b_beat("Hallen", 3, 1);
    b_use(b_room(0, 0, a - 1, h - 1, z, 2, R_PLATE), T_HALL); b_use(b_room(a + 1, 0, a + b, h - 1, z, 2, R_PLATE), T_HALL); b_use(b_room(w - a, 0, w - 1, h - 1, z, 2, R_PLATE), T_HALL);
    b_sym(SYM_X); b_arch(a, y0, z, 1); b_put(a + 2, 1, z, 2, P_PIPE); if (h > 4) b_put(a + 2, h - 2, z, 2, P_PIPE);
    b_beat("Gaenge", 1, 1); b_way(a / 2, l - 1, w / 2, l - 1, z, R_PLATE); b_way(a / 2, h, a / 2, h, z, R_PLATE); b_arch(a / 2, h, z, 2);
    bunker_add(a / 2, -1, z, 0, 3, 4); bunker_add(w / 2, -1, z, 0, 5, 4); bunker_add(-1, h / 2, z, 3, 5, 4); bunker_add(a / 2 + 3, l, z, 2, 3, 4); bunker_add(w / 2, l, z, 2, 5, 5);
    b_sym(SYM_NONE);
}
static void bunker_cistern(int w, int l, int z)                     /* water to put out fires: two basins, a walk between them and all round */
{
    const int c = w / 2, q = want.water == 2 ? 4 : 2 + b_rn(2); b_beat("Vorraeume", 2, 1);
    b_use(b_room(0, 0, w - 1, l - 1, z, 2, R_PLATE), T_HALL);
    if (bunker_p.broad) {                                           /* one basin, a broad walk round it with columns at its corners */
        b_use(b_pool(2, 2, w - 3, l - 3, z, q), T_POOL); b_poolsteps(c, l - 2, z, 2); b_sym(SYM_XY); b_put(1, 1, z, 2, P_PIPE); b_sym(SYM_NONE);
    } else if (w < 9) { b_use(b_pool(1, 1, w - 2, l - 2, z, q), T_POOL); b_poolsteps(w / 2, l - 1, z, 2); }
    else { b_sym(SYM_X); b_use(b_pool(1, 1, c - 1, l - 2, z, q), T_POOL); b_poolsteps(1 + (c > 4), l - 1, z, 2); b_sym(SYM_NONE); }
    b_sym(SYM_XY); bunker_add(c, -1, z, 0, 5, 4); bunker_add(2, -1, z, 0, 3, 4); bunker_add(-1, l / 2, z, 3, 5, 5); b_sym(SYM_NONE);
}
static void bunker_dims(int plan, int big, int *w, int *l)          /* big 0..2 */
{
    int W = 9, L = 9; const int more = b_rn(2);
    switch (plan) {
    case BUNKER_QUARTERS: W = big == 0 ? 11 : big == 1 ? 13 + 2 * more : 17 + 2 * more; L = 3; break;
    case BUNKER_BARRACK: W = big == 0 ? 11 : big == 1 ? 13 + 2 * more : 15 + 4 * more; L = big == 0 ? 7 : 8 + more; break;
    case BUNKER_HALL: W = big == 0 ? 7 + 2 * more : big == 1 ? 9 + 2 * more : 11 + 2 * more; L = big == 0 ? 7 : 9 + 2 * (big == 2 && more); if (want.size && bunker_now > -3) { if (W < 11) W = 11; if (L < 9) L = 9; } break;
    case BUNKER_RANGE: W = big == 0 ? 7 : big == 1 ? 11 : 11 + 4 * more; L = 9 + big + more; break;
    case BUNKER_CORE: W = big == 0 ? 9 : big == 1 ? 11 : 11 + 2 * more; L = big == 0 ? 8 : 9 + 2 * (big == 2 && more); break;
    case BUNKER_CROSS: W = big == 0 ? 11 : big == 1 ? 13 + 2 * more : 17 + 2 * more; L = big == 0 ? 9 : 13 + 2 * (big - 1); break;
    case BUNKER_STREET: W = big == 0 ? 3 : 3 + 2 * more; L = big == 0 ? 11 : big == 1 ? 11 + 4 * more : 15 + 4 * more; break;
    case BUNKER_ROW: W = big == 0 ? 15 : big == 1 ? 17 : 19; L = 6 + (big > 0) + more; break;
    default: if (bunker_p.broad) { W = 9 + 2 * (more && big); L = 9; break; }
             W = big == 0 ? 7 : big == 1 ? 9 + 2 * more : 11 + 2 * more; L = big == 0 ? 7 : 7 + 2 * more;
    }
    *w = W; *l = L;
}
static void bunker_draw(int plan, int w, int l, int z)
{
    switch (plan) {
    case BUNKER_QUARTERS: bunker_quarters(w, l, z); break;
    case BUNKER_BARRACK: bunker_barrack(w, l, z); break;
    case BUNKER_HALL: bunker_hall(w, l, z); break;
    case BUNKER_RANGE: bunker_range(w, l, z); break;
    case BUNKER_CORE: bunker_core(w, l, z); break;
    case BUNKER_CROSS: bunker_cross(w, l, z); break;
    case BUNKER_STREET: bunker_street(w, l, z); break;
    case BUNKER_ROW: bunker_row(w, l, z); break;
    default: bunker_cistern(w, l, z);
    }
}
static bool bunker_place(int plan, int big, int floor, int z)       /* somewhere on this level, turned somehow; what is dug deeper than its level needs rock there, too */
{
    static uint8_t ok[MW][MW]; const int deep = plan == BUNKER_CISTERN || (floor >= 0 && plan == BUNKER_HALL && bunker_p.sunk == floor + 1) ? 2 : 1;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { bool r = true; for (int k = z - deep; k < z + 2 && r; k++) r = rock(0, x, y, k); ok[y][x] = r; }
    for (; big >= 0; big--) for (int t = 0; t < 3; t++) {
        int w, l, n = 0, bx = 0, by = 0; bunker_dims(plan, big, &w, &l); const int turn = b_rn(4), W = turn & 1 ? l : w, L = turn & 1 ? w : l;
        for (int y = 1; y + L - 1 <= 21; y++) for (int x = 1; x + W - 1 <= 21; x++) {
            bool r = true; for (int b = y - 1; b <= y + L && r; b++) for (int a = x - 1; a <= x + W && r; a++) r = ok[b][a];
            if (r && b_rn(++n) == 0) { bx = x; by = y; }
        }
        if (!n) continue;
        bunker_now = floor; b_site(bx, by, w, l, turn, false); bunker_draw(plan, w, l, z); b_end();
        return true;
    }
    return false;
}

/* ---------------------------------------------------------------- what connects them */
static void bunker_measure(void) { kinds(); reach(s_nlock ? (1u << s_nlock) - 1 : 0, DRY); }       /* s_vis: steps from the arrival */
static int bunker_storeys(void)                                     /* levels in use: those of the plan, and those that stairs and shafts pass with six cells or more */
{
    uint32_t plan = bunker_p.more | 1u << GROUND | (bunker_p.up ? 1u << bunker_p.up : 0) | (bunker_p.hill ? 1u << (GROUND + 1) : 0) | (bunker_p.pool ? 1u << (bunker_p.z[bunker_p.pool - 1] - 1) : 0) | (bunker_p.sunk ? 1u << (bunker_p.z[bunker_p.sunk - 1] - 1) : 0); int all = 0;
    for (int f = 0; f < bunker_p.nfl; f++) plan |= 1u << bunker_p.z[f];
    bunker_measure();
    for (int z = 1; z < MH; z++) { int n = plan >> z & 1 ? 6 : 0; for (int i = z * AREA; i < (z + 1) * AREA && n < 6; i++) n += s_lf[i] || s_vis[i] >= 0; all += n >= 6; }
    return all;
}
/* a passage from what hangs together with x, y through the rock to the nearest place on this level that does not; reached: to one that people get to already. Few bends, not along other rooms */
static bool bunker_dig(int x, int y, int z, bool reached)
{
    static uint8_t mine[AREA]; static int dist[AREA * 4], from[AREA * 4], q[AREA * 64]; int h = 0, t = 0, best = -1, r = 0; const int s = ci(x, y, z);
    if (hard(s)) b_way(x, y, x, y, z, R_PLATE);
    memset(mine, 0, sizeof mine); mine[s % AREA] = 1; q[t++] = s;
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j < 0 || mine[j % AREA] || hard(j) || (s_lf[j] && !s_lf[i])) continue; mine[j % AREA] = 1; q[t++] = j; if (reached ? s_vis[j] >= 0 && stands(j) : s_rm[j] && s_rm[j] != s_rm[s] && standsat(0, cx(j), cy(j), z) && t > 3) return true; } }
    static int first[AREA]; const int n = t; memcpy(first, q, (size_t)n * sizeof *q); h = t = 0;
    for (int k = 0; k < AREA * 4; k++) dist[k] = 1 << 28;
    for (int k = 0; k < n; k++) if (stands(first[k]) && airy(first[k]) && !(s_fl[first[k]] & (F_FIX | F_SHUT)) && !wetc(first[k])) for (int d = 0; d < 4; d++) { const int j = first[k] % AREA * 4 + d; dist[j] = 0; from[j] = -1; q[t++] = j; }
    while (h < t) {
        const int st = q[h++], i = z * AREA + st / 4, d0 = st & 3; if (!mine[st / 4] && !hard(i)) continue;
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); if (j < 0 || mine[j % AREA]) continue;
            const bool goal = !hard(j); int c = 2 + (d != d0 && !mine[st / 4] ? 3 : 0);
            if (goal ? !standsat(0, cx(j), cy(j), z) || !s_rm[j] || (reached && s_vis[j] < 0) : !diggable(0, cx(j), cy(j), z)) continue;
            if (!goal) { bool beside = false; for (int e = 0; e < 4; e++) { const int a = stepc(j, e); if (a < 0 || a == i || hard(a)) continue; beside |= (s_fl[a] & F_FIX) && (stairlo(a) || !stands(a)); c += mine[a % AREA] ? 6 : 1; } if (beside) continue; }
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
static bool bunker_climb(int zlow, int zhigh, bool lift, int x0, int y0, int x1, int y1, int *hx, int *hy)       /* stairs or a lift: between places that are there, or else with a passage of their own */
{
    static const unsigned HOW[4] = { 0, CL_LOW, CL_HIGH, CL_LOW | CL_HIGH }; int lx, ly;
    for (int k = 0; k < 4; k++) {
        if (!(lift ? b_findshaft(x0, y0, x1, y1, zlow, zhigh, HOW[k], &lx, &ly, hx, hy) : b_findclimb(x0, y0, x1, y1, zlow, zhigh, HOW[k], &lx, &ly, hx, hy))) continue;
        if (((HOW[k] & CL_LOW) == 0 || bunker_dig(lx, ly, zlow, false)) && ((HOW[k] & CL_HIGH) == 0 || bunker_dig(*hx, *hy, zhigh, false))) return true;
        return false;
    }
    return false;
}
static int bunker_count(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i); return n; }
static bool bunker_ways(int zlow, int zhigh, int n, int xa, int xb, int *px, int *py)          /* n ways between two levels, each far from the place one comes from; no long passages only to get there */
{
    int x = *px, y = *py, made = 0; const int most = want.puzzles > 1 ? 2 : 4, yb = zhigh == GROUND ? bunker_p.f - 1 : zlow == GROUND ? bunker_p.f + 1 : 21; b_beat("Gaenge", 1, 1);
    for (int k = 0; k < n; k++) {
        const bool lift = !s_nlift || (s_nlift < most && b_pct(45)); bool ok = false; int hx = 0, hy = 0;
        for (int t = 0; t < 12 && !ok; t++) {
            const bool l = lift != (t & 1); if (l && s_nlift > most) continue;
            int x0 = 1, y0 = 1, x1 = 21, y1 = yb;
            if (t < 2) { if (x < 11) x0 = 11; else x1 = 11; if (y < 11) y0 = yb < 13 ? 1 : 9; else y1 = yb < 13 ? yb : 13; }
            else if (t < 4) { if (abs(x - 11) > abs(y - 11) || yb < 13) { if (x < 11) x0 = 11; else x1 = 11; } else if (y < 11) y0 = 11; else y1 = 11; }
            if (x0 < xa) x0 = xa;
            if (x1 > xb) x1 = xb;
            const int was = bunker_count(zlow) + bunker_count(zhigh);
            b_save(1); ok = x0 <= x1 && bunker_climb(zlow, zhigh, l, x0, y0, x1, y1, &hx, &hy) && !s_bad && bunker_count(zlow) + bunker_count(zhigh) - was < (t < 4 ? 8 : t < 6 ? 13 : 99) && bunker_storeys() <= bunker_p.most; if (!ok) b_undo(1);
        }
        if (!ok) break;
        bunker_guard(false); bunker_guard(true);
        made++; x = hx; y = hy; if (k == 0) { *px = hx; *py = hy; }
    }
    g_genwhy = "kein Weg zwischen zwei Geschossen";
    return made > 0;
}
static bool bunker_link(int z)                                      /* what is not reached on this level gets a passage to the rest */
{
    for (int t = 0; t < 6; t++) {
        bunker_measure(); int at_ = -1; for (int i = z * AREA; i < (z + 1) * AREA && at_ < 0; i++) if (s_rm[i] && s_vis[i] < 0 && standsat(0, cx(i), cy(i), z)) at_ = i;
        if (at_ < 0) return true;
        if (!bunker_dig(cx(at_), cy(at_), z, true)) return false;
    }
    return false;
}
static bool bunker_short(int z, int least)                          /* a straight passage through the rock between two places that are far from each other on foot */
{
    int n = 0, bx = 0, by = 0, bd = 0, bk = 0; bunker_measure(); bunker_survey(z);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (standsat(0, x, y, z) && !(s_fl[ci(x, y, z)] & F_KEEP) && s_vis[ci(x, y, z)] >= 0) for (int d = 1; d < 3; d++) {
        const int e = d == 1 ? 2 : 1; int k = 1;
        while (k < 9 && bunker_sum(bunker_soft, x + k * DX[d], y + k * DY[d], x + k * DX[d], y + k * DY[d]) == 1 && rock(0, x + k * DX[d] + DX[e], y + k * DY[d] + DY[e], z) && rock(0, x + k * DX[d] - DX[e], y + k * DY[d] - DY[e], z)) k++;
        const int X = x + k * DX[d], Y = y + k * DY[d], j = ci(X, Y, z);
        if (k < 2 || k > 8 || j < 0 || !standsat(0, X, Y, z) || (s_fl[j] & F_KEEP) || s_vis[j] < 0 || abs(s_vis[j] - s_vis[ci(x, y, z)]) < least) continue;
        if (b_rn(++n) == 0) { bx = x; by = y; bd = d; bk = k; }
    }
    if (!n) return false;
    b_beat("Gaenge", 1, 1);
    if (bk > 2) b_way(bx + DX[bd], by + DY[bd], bx + (bk - 1) * DX[bd], by + (bk - 1) * DY[bd], z, R_PLATE);
    const int mid = bk > 4 ? bk / 2 : 1; b_arch(bx + mid * DX[bd], by + mid * DY[bd], z, bd);
    return true;
}

/* ---------------------------------------------------------------- the parts of the mission */
static bool bunker_store(int *px, int *py)                          /* the sluice, and behind it at once the ammunition store: a gift */
{
    const int d = bunker_p.ed, x = bunker_p.ex, y = bunker_p.ey, g = GROUND, dx = DX[d], dy = DY[d], e = (d + 1) & 3, big = b_rn(2), more = b_rn(3);
    BunkerSlot q = { x + 3 * dx, y + 3 * dy, g, d, b_by(5, 7, 7, want.size) + 2 * big, b_by(4, 5, 5, want.size) + more, -1, false, true }; BunkerFit f;
    b_beat("Ankunft", 0, 1); bunker_guard(false);
    for (int k = 1; k < 4; k++) for (int s = -1; s < 2; s++) if (!rock(0, x + k * dx + s * DX[e], y + k * dy + s * DY[e], g)) FAIL("kein Platz fuer die Schleuse");
    b_way(x + dx, y + dy, x + 2 * dx, y + 2 * dy, g, R_PLATE); bunker_guard(true);
    for (int s = -1; s < 2; s++) { const int i = ci(q.x + s * DX[e], q.y + s * DY[e], g); if (bunker_crust[i]) { bunker_crust[i] = 0; s_fl[i] &= (uint8_t)~F_FIX; } }
    bunker_survey(g); if (!bunker_fit(&q, 4, 3, &f)) FAIL("kein Platz fuer das Munitionslager");
    b_beat("Munitionslager", 0, 3); bunker_now = -1;
    bunker_begin(&q, &f);
    const int w = f.w, h = f.h, r = b_room(0, 0, w - 1, h - 1, g, 2, R_PLATE), look = b_rn(3); b_use(r, T_STORE);
    b_keep(f.o, h - 1, g); b_keep(f.o, h - 2, g);
    if (look == 0 && h > 3) { for (int a = 1; a < w - 1; a += 2) if (a != f.o) b_fill(a, 1, a, h - 3, g, g); }
    else if (look == 1) { for (int a = 1; a < w - 1; a += 2) if (a != f.o) { b_put(a, 1, g, 2, P_PIPE); if (h > 4) b_put(a, h - 2, g, 2, P_PIPE); } }
    else { b_put(0, 0, g, 2, P_PIPE); b_put(w - 1, 0, g, 2, P_PIPE); if (h > 4) { if (f.o > 2) b_fill(1, h / 2 - 1, f.o - 2, h / 2 - 1, g, g); if (f.o + 2 < w - 1) b_fill(f.o + 2, h / 2 - 1, w - 2, h / 2 - 1, g, g); } }
    bunker_add(-1, h / 2, g, 3, 5, 5); bunker_add(w, h / 2, g, 1, 5, 5); bunker_add(w / 2, -1, g, 0, 5, 4); bunker_add(0, -1, g, 0, 3, 3); bunker_add(w - 1, -1, g, 0, 3, 3); bunker_add(-1, 0, g, 3, 3, 4); bunker_add(w, 0, g, 1, 3, 4);
    const int i = b_abs(w / 2, 0, g); *px = cx(i); *py = cy(i);
    b_end();
    bunker_guard(false);
    b_door(x + 3 * dx, y + 3 * dy, g, d); b_door(x + dx, y + dy, g, d); b_beside(x + dx, y + dy, g, d, SG_WARN);
    bunker_guard(true);
    if (s_bad) g_genwhy = s_bad;
    return !s_bad;
}
static int bunker_behind(int x) { const int a = bunker_g(x - 1), b = bunker_g(x), c = bunker_g(x + 1); return (a < b ? a < c ? a : c : b < c ? b : c) - 1 - bunker_p.back; }
static bool bunker_gallery(void)                                    /* behind the loopholes, high in the cliff: from here one sees the gate and what sleeps before it */
{
    const int z = bunker_p.up, s = bunker_p.gx > bunker_p.fx ? 1 : -1, x0 = bunker_p.fx + 3 * s, most = b_by(9, 12, 15, want.size); int r = 0, n = 0, last = 0;
    b_beat("Geschuetzgalerie", 2, 1); bunker_now = -2;
    for (int x = x0; x > 1 && x < 21; x += s) n++;
    if (n < 5) return false;
    if (n > most) n = most;
    const int all = n; n = 0;
    for (int x = x0; n < all; x += s, n++) {
        const int f = bunker_behind(x);
        if (!n) r = b_way(x, f, x, f, z, R_PLATE);
        else if (f >= last) b_way(x, last, x, f, z, R_PLATE | R_ADD);           /* where the cliff steps back or forward the passage follows it */
        else { b_way(x - s, last, x - s, f, z, R_PLATE | R_ADD); b_way(x, f, x, f, z, R_PLATE | R_ADD); }
        last = f;
    }
    b_use(r, T_WAY);
    for (int k = 0; k < n; k++) {
        const int X = x0 + k * s, f = bunker_g(X) - bunker_p.back, y = bunker_behind(X); if (!(k & 1) && y == f - 1 && b_open(X, f + 1, z)) { b_clear(X, f, X, f, z, z); b_put(X, f, z, 1, P_FIELD); }
        if (k % 4 == 1) bunker_add(X, y - 1, z, 0, 3 + 2 * (want.size > 0), 5);
    }
    bunker_add(x0 + n * s, last, z, s > 0 ? 1 : 3, 3, 4);
    return true;
}
static bool bunker_escape(int px, int py)                           /* straight up from the lowest floor, through a door that opens from inside only, out into the clearing, as near to the gate as the rock allows */
{
    const int g = GROUND; int best = -1, bx = 0, by = 0, bd = 0, bo = 0, bk = 0, bz = 0; bunker_measure(); bunker_guard(false);
    for (int fl = bunker_p.nfl - 1; fl >= 0 && best < 0; fl--) for (int v = 2; v < 18; v++) for (int u = 1; u < 22; u++) for (int o = 0; o < 4; o++) {       /* u, v: the cell outside; o: from there into the rock */
        const int out = ci(u, v, g), e = (o + 1) & 3, z0 = bunker_p.z[fl]; if (!airy(out) || !stands(out) || s_vis[out] < 0 || (s_fl[out] & (F_FIX | F_TAKEN | F_IN)) || !hard(stepc(out, o))) continue;
        for (int back = 4; back < 8; back++) {
            const int x = u + back * DX[o], y = v + back * DY[o]; if (x < 2 || y < 2 || x > 20 || y > 20) break;
            bool ok = true;
            for (int k = 1; k <= back + 1 && ok; k++) for (int s = -1; s < 2 && ok; s++) {
                const int X = u + k * DX[o] + s * DX[e], Y = v + k * DY[o] + s * DY[e]; ok = rock(0, X, Y, g) && !s_sg[ci(X, Y, g)] && (s || k >= back || diggable(0, X, Y, g)) && !(abs(X - bunker_p.gx) < 3 && Y >= bunker_p.gy - 1 && Y <= bunker_p.face[bunker_p.gx]);
            }
            for (int z = z0 - 1; z < g && ok; z++) { ok = rock(0, x, y, z); for (int d = 0; d < 4 && ok && z > z0; d++) ok = rock(0, x + DX[d], y + DY[d], z); }
            for (int d = 0; d < 4 && ok; d++) {
                const int X = x + DX[d], Y = y + DY[d]; bool shut = standsat(0, X, Y, z0) || diggable(0, X, Y, z0); for (int c = 0; c < 4 && shut; c++) if (c != d) shut = rock(0, x + DX[c], y + DY[c], z0);
                if (!shut || !panels(ci(x, y, z0), d, -1)) continue;
                const int w = 200 - abs(X - px) - abs(Y - py) - 3 * back - 3 * (abs(u - bunker_p.gx) + abs(v - bunker_p.face[bunker_p.gx])) + b_rn(8); if (w > best) { best = w; bx = u; by = v; bo = o; bk = back; bd = d; bz = z0; }
            }
        }
    }
    if (best < 0) { bunker_guard(true); return false; }
    const int dx = DX[bo], dy = DY[bo], x = bx + bk * dx, y = by + bk * dy, down = (bo + 2) & 3; b_beat("Ankunft", 0, 1);
    b_way(x - dx, y - dy, bx + 2 * dx, by + 2 * dy, g, R_PLATE); b_way(x + DX[bd], y + DY[bd], x + DX[bd], y + DY[bd], bz, R_PLATE);
    b_lift(x, y, bz, g, bd, down); b_oneway(bx + dx, by + dy, g, down); for (int k = 2; k < bk; k++) b_shut(bx + k * dx, by + k * dy, bx + k * dx, by + k * dy, g);
    bunker_guard(true);
    return bunker_dig(x + DX[bd], y + DY[bd], bz, false) && !s_bad;
}
static bool bunker_crestpost(void)                                  /* a post on the crest under the open sky */
{
    const int z = 16, w = b_span(3, 4), h = 3; int n = 0, bx = 0, by = 0, lx, ly, hx, hy;
    for (int y = 1; y + h + 2 < bunker_p.f; y++) for (int x = 2; x + w + 2 < 22; x++) {
        bool ok = true; for (int b = y; b < y + h + 2 && ok; b++) for (int a = x - 1; a <= x + w + 2 && ok; a++) ok = hard(ci(a, b, 15)) && abs(a - bunker_p.fx) > 2 && b < bunker_g(a) - 1;
        if (ok && b_rn(++n) == 0) { bx = x; by = y; }
    }
    if (!n) return false;
    b_beat("Lichtung", 1, 1);
    b_fill(bx - 1, by, bx + w + 2, by + h + 1, z, z); b_use(b_room(bx + 1, by + 1, bx + w, by + h, z, 1, R_SKY | R_PLATE), T_HALL); b_clear(bx + 1, by + 1, bx + w, by + h, z + 1, z + 2); b_put(bx + 1, by + 1, z, 3, P_PIPE);
    return b_findshaft(bx - 1, by, bx + w + 2, by + h + 1, bunker_p.up, z, CL_LOW, &lx, &ly, &hx, &hy) && bunker_dig(lx, ly, bunker_p.up, false);
}
static bool bunker_take(int floor, int wmin, int hmin, bool far, BunkerSlot **out, BunkerFit *f)       /* a room of this floor, the farthest or by dice */
{
    int best = -1, score = -1, z = -1; BunkerFit g; if (far) bunker_measure();
    for (int k = 0; k < bunker_p.nslot; k++) {
        BunkerSlot *q = &bunker_p.slot[k]; if (q->used || q->floor != floor) continue;
        if (q->z != z) bunker_survey(z = q->z);
        if (!bunker_fit(q, wmin, hmin, &g)) continue;
        const int v = b_rn(20) + (far ? 3 * s_vis[ci(q->x - DX[q->d], q->y - DY[q->d], z)] : 0) + g.w * g.h + (q->core ? 60 : 0); if (v > score) { score = v; best = k; *f = g; }
    }
    if (best < 0) return false;
    *out = &bunker_p.slot[best]; (*out)->used = true;
    return true;
}
static bool bunker_sealroom(int s, int floor, int *px, int *py)     /* where seal s is broken; the armoured door before it if another one closes it */
{
    BunkerSlot *q; BunkerFit f; const int gate = bunker_p.gated[s]; const bool key = bunker_p.what[s] == LK_KEY;
    if (!bunker_take(floor, 4, 3, true, &q, &f) && !bunker_take(floor, 3, 3, true, &q, &f)) FAIL("kein Raum fuer ein Siegel");
    const bool lane = want.puzzles > 1 && !key && !bunker_p.lane && s && f.w >= 4 && f.h >= 4;
    b_beat(s ? "Wachkommando" : "Kommandoraum", s ? 3 : 4, 1);
    bunker_begin(q, &f); if (lane && gate < 0) { b_door(f.o, f.h, q->z, 0); b_beside(f.o, f.h, q->z, 0, SG_PUSH); } else bunker_open(f.o, f.h, q->z, gate, q->floor == -2 ? SG_NONE : s ? SG_MONSTER : SG_HOLD);
    if (lane) bunker_lane(f.w, f.h, q->z, s);
    else {
        const int plain = b_rn(100), kind = bunker_fits(BUNKER_COMMAND, f.w, f.h) && (!s || q->core || plain < 40) ? BUNKER_COMMAND : plain & 1 ? BUNKER_CELLS : BUNKER_PLAIN;
        bunker_room(kind, f.w, f.h, f.o, q->z, BUNKER_SEAL, s); if (q->core) bunker_windows(f.w, f.h, q->z);
    }
    if (!s) b_plate(bunker_p.seal[3], f.o, f.h - 1, q->z);          /* whoever comes in here sets off the alarm: the guards at the gate wake up */
    if (gate >= 0 || !s) b_shut(0, 0, f.w - 1, f.h, q->z);          /* and there is no other way in */
    b_end(); *px = q->x; *py = q->y; g_genwhy = s_bad;
    if (s_bad) g_genwhy = s_bad;
    return !s_bad;
}
static int bunker_choose(int w, int h, int role, int thin)
{
    static const int WHAT[4][4] = { { BUNKER_PLAIN, BUNKER_PLAIN, BUNKER_PLAIN, BUNKER_PLAIN }, { BUNKER_RACKS, BUNKER_PLAIN, BUNKER_RACKS, BUNKER_CELLS }, { BUNKER_BUNKS, BUNKER_ENGINE, BUNKER_COMMAND, BUNKER_LANES }, { BUNKER_BUNKS, BUNKER_PLAIN, BUNKER_BUNKS, BUNKER_PLAIN } };
    static const int MOST[3][3] = { { 5, 11, 20 }, { 8, 17, 28 }, { 12, 24, 38 } }; const bool full = bunker_p.ends + (h + 1) / 2 * 2 > MOST[want.size][want.gear];       /* something has to lie at every end */
    if (thin < 39 && role != BUNKER_PEACE && full) { if (bunker_fits(BUNKER_RACKS, w, h)) return BUNKER_RACKS; if (bunker_fits(BUNKER_LANES, w, h)) return BUNKER_LANES; }
    else if (thin < 39 && role != BUNKER_PEACE) { static const int THIN[3] = { BUNKER_CELLS, BUNKER_RACKS, BUNKER_LANES }; const int k = b_rn(3); for (int t = 0; t < 3; t++) if (bunker_fits(THIN[(k + t) % 3], w, h)) return THIN[(k + t) % 3]; }
    for (int t = 0; t < 4; t++) { const int k = WHAT[role][b_rn(4)]; if (k != bunker_p.kind && bunker_fits(k, w, h) && !(k == BUNKER_CELLS && full)) return k; }
    return BUNKER_PLAIN;
}
static void bunker_wing(BunkerSlot *q, const BunkerFit *f, int role)
{
    static const char *const NAME[4] = { "Lager", "Lager", "Mannschaftsraeume", "Revier" };
    b_beat(NAME[role], role == BUNKER_NEST ? 3 : role == BUNKER_STORE ? 1 : 0, role == BUNKER_NEST ? 1 : role == BUNKER_PEACE ? 3 : 2);
    const int kind = bunker_choose(f->w, f->h, role, b_narrow()); q->used = true;
    bunker_begin(q, f); bunker_open(f->o, f->h, q->z, -1, q->floor == -2 ? SG_NONE : bunker_sign(role, kind)); bunker_room(kind, f->w, f->h, f->o, q->z, role, 0); if (q->core) bunker_windows(f->w, f->h, q->z); b_end();
}
static bool bunker_hidden(void)                                     /* an armoury nobody is told about; a crate on a switch opens it */
{
    for (int k = 0; k <= bunker_p.nfl; k++) {
        const int z = k < bunker_p.nfl ? bunker_p.z[k] : GROUND; Spot s, c;
        b_save(1);
        if (!b_spot(1, 1, 21, 21, z, 1, 5, &s)) continue;
        const int dx = DX[s.d], dy = DY[s.d]; b_beat("Lager", 1, 2);
        b_way(s.x, s.y, s.x + 5 * dx, s.y + 5 * dy, z, R_PLATE); for (int n = 0; n <= 5; n++) b_keep(s.x + n * dx, s.y + n * dy, z);
        b_door(s.x, s.y, z, s.d); s.x += dx; s.y += dy;              /* no crate goes through a door: carried about it would be a step up somewhere */
        if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) { b_undo(1); continue; }
        const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l); b_use(b_room(0, 0, 2, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, 2, 2, z); b_end();
        b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH);
        return !s_bad;
    }
    return false;
}
static int bunker_widen(int most)                                   /* no rock is left for another room, but some can grow by a row on one side; returns the new cells */
{
    int all = 0; const int turn = b_rn(4);
    for (int side = 0; side < 4 && all < most; side++) for (int r = 1; r <= s_nroom && all < most; r++) {
        Room *q = &s_room[r]; const int d = (side + turn + r) & 3, z = q->z; if (q->way || q->sky || q->wet || q->x1 - q->x0 < 2 || q->y1 - q->y0 < 2 || z >= GROUND + 3) continue;
        const int x0 = d == 1 ? q->x1 + 1 : d == 3 ? q->x0 - 1 : q->x0, x1 = d == 1 ? x0 : d == 3 ? x0 : q->x1, y0 = d == 0 ? q->y0 - 1 : d == 2 ? q->y1 + 1 : q->y0, y1 = d == 0 || d == 2 ? y0 : q->y1; bool ok = x0 > 0 && y0 > 0 && x1 < 22 && y1 < 22, high = q->h > 1;
        for (int y = y0; y <= y1 && ok; y++) for (int x = x0; x <= x1 && ok; x++) ok = diggable(0, x, y, z) && standsat(0, x - DX[d], y - DY[d], z) && s_rm[ci(x - DX[d], y - DY[d], z)] == r && !(C1[ci(x, y, z - 1)] & C_PANEL);
        for (int y = y0 - 1; y <= y1 + 1 && ok; y++) for (int x = x0 - 1; x <= x1 + 1 && ok; x++) if ((x - x0) * DX[d] + (y - y0) * DY[d] >= 0) { ok = rock(0, x, y, z); high = high && rock(0, x, y, z + 1) && rock(0, x, y, z + 2); }
        if (!ok) continue;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { roomcell(r, ci(x, y, z), R_PLATE); if (high) roomcell(r, ci(x, y, z + 1), R_PLATE); all++; }
    }
    return all;
}
static void bunker_fill(void)                                       /* the rooms that are still free, floor by floor, until the map has its size */
{
    static const int ROLE[6] = { BUNKER_NEST, BUNKER_STORE, BUNKER_NEST, BUNKER_PEACE, BUNKER_NEST, BUNKER_STORE }, W[8] = { 7, 5, 5, 3, 4, 3, 3, 3 }, H[8] = { 6, 6, 4, 5, 4, 4, 3, 2 };
    int lo, hi, turn = b_rn(6); b_range(&lo, &hi); const int goal = lo + (hi - lo) * (22 + b_rn(35)) / 100;
    for (int k = 0; k < bunker_p.nslot; k++) if (!bunker_p.slot[k].used && bunker_p.slot[k].core) { BunkerFit f; bunker_survey(bunker_p.slot[k].z); if (bunker_fit(&bunker_p.slot[k], 3, 3, &f)) bunker_wing(&bunker_p.slot[k], &f, BUNKER_NEST); }      /* a passage round nothing would be nothing */
    int order[7], n = 0; for (int f = -2; f < bunker_p.nfl; f++) if (f > -2 || bunker_p.up) order[n++] = f;
    for (int k = 0, miss = 0; k < 90 && miss < n && b_cells() < goal; k++) {
        BunkerSlot *q; BunkerFit f; const int role = !bunker_p.peace ? BUNKER_PEACE : ROLE[turn++ % 6];
        if (!bunker_take(order[k % n], 3, 2, false, &q, &f)) { miss++; continue; }
        miss = 0; bunker_wing(q, &f, role); if (role == BUNKER_PEACE) bunker_p.peace = true;
    }
    bool full[7][9] = { { false } };                                /* this size (8: a passage) has found no room on this floor, and nothing has been dug there since */
    int c = 0, thin = 0;
    for (int k = 0, miss = 0; k < 140 && miss < 2 * n + 1; k++) {        /* then wherever there is rock left: rooms, or passages between what is far apart */
        const int f = order[k % n], z = f == -2 ? bunker_p.up : f == -1 ? GROUND : bunker_p.z[f]; bool ok = false; Spot s; if (!miss) { c = b_cells(); thin = b_narrow(); }
        if ((c > goal && thin > 33) || c > hi - 45) break;
        if (!full[k % n][8] && thin < 38 && (thin < 31 || (c > lo && (k & 1)))) { ok = bunker_short(z, 6); full[k % n][8] = !ok; }
        for (int t = c < lo + 40 ? 0 : 3; t < 8 && !ok; t++) if (!full[k % n][t]) {
            if (!b_spot(1, 1, 21, 21, z, W[t], H[t], &s)) { full[k % n][t] = true; continue; }
            BunkerSlot q = { s.x, s.y, z, s.d, W[t], H[t], f, false, false }; const int o = b_spotsite(&s); b_end();
            const BunkerFit g = { s.x0 - (s.d == 1), s.y0 - (s.d == 2), W[t], H[t], o }; bunker_wing(&q, &g, ROLE[turn++ % 6]); ok = true;
        }
        miss = ok ? 0 : miss + 1; if (ok) memset(full[k % n], 0, sizeof full[0]);
    }
    for (int k = 0; k < 3; k++) { c = b_cells(); if (c > lo + 20 || !bunker_widen(lo + 30 - c)) break; }
    for (int k = 0, miss = 0; k < 40 && miss < n; k++) {            /* no rock is left for another room, but for a passage there is */
        const int f = order[k % n]; if (!miss) { c = b_cells(); thin = b_narrow(); }
        if ((c > lo + 25 && thin > 33) || thin > 42 || c > hi - 25) break;
        miss = bunker_short(f == -2 ? bunker_p.up : f == -1 ? GROUND : bunker_p.z[f], 3) ? 0 : miss + 1;
    }
}
/* a passage is no tube: where one would walk more than seven cells past bare walls a frame stands in it, or a niche with a pipe */
static void bunker_rhythm(void)
{
    static uint8_t bare[CELLS], in[CELLS], skip[CELLS]; static int q[AREA], from[CELLS]; memset(skip, 0, sizeof skip);
    for (int round = 0; round < 40; round++) {
        int best = 7, end = -1; halls(); memset(in, 0, sizeof in);
        for (int i = 0; i < CELLS; i++) {
            bare[i] = i >= AREA && airy(i) && stands(i) && !s_hall[i] && s_rm[i] && thing_(i) < 0 && !s_lf[i] && !wetc(i) && !skip[i];
            for (int d = 0; d < 4 && bare[i]; d++) { const int j = stepc(i, d); if (j >= 0 && (thing_(j) >= 0 || s_sg[j] || (C1[j] & C_PANEL) || s_lf[j] || (!hard(j) && (kind(j) >= 0 || !stands(j))) || wetc(j))) bare[i] = 0; }
        }
        for (int s = AREA; s < CELLS; s++) if (bare[s] && !in[s]) for (int pass = 0, a = s; pass < 2; pass++) {
            int h = 0, t = 0; static int far[CELLS]; if (!pass) memset(far, -1, sizeof far); else for (int i = cz(s) * AREA; i < (cz(s) + 1) * AREA; i++) far[i] = -1;
            far[a] = 1; from[a] = -1; q[t++] = a;
            while (h < t) { const int i = q[h++]; in[i] = 1; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && bare[j] && far[j] < 0) { far[j] = far[i] + 1; from[j] = i; q[t++] = j; } } }
            a = q[t - 1]; if (pass && far[a] > best) { best = far[a]; end = a; }
        }
        if (end < 0) break;
        static int way[CELLS]; int n = 0; for (int k = end; k >= 0; k = from[k]) way[n++] = k;
        bool done = false;
        for (int k = 0; k < n - 2 && !done; k++) {                  /* the middle first */
            const int at_ = n / 2 + (k & 1 ? (k + 1) / 2 : -(k / 2)); if (at_ < 1 || at_ >= n - 1) continue;
            const int i = way[at_], x = cx(i), y = cy(i), z = cz(i); int d = -1; for (int e = 0; e < 2; e++) if (hard(stepc(i, e)) && hard(stepc(i, e + 2)) && !hard(stepc(i, e + 1)) && !hard(stepc(i, (e + 3) & 3))) d = e + 1;
            if (d < 0 || (s_fl[i] & F_FIX)) continue;
            if (round % 3 == 2 && !(s_fl[i] & F_KEEP)) { const int side = (d + 1) & 3, X = x + DX[side], Y = y + DY[side]; if (b_niche(x, y, z, side, SG_NONE)) { b_put(X, Y, z, 1, P_PIPE); done = true; } }
            if (!done && (hard(i + AREA) || (C1[i + AREA] & C_FLOOR))) { b_arch(x, y, z, d); done = true; }
        }
        if (!done) for (int k = 0; k < n; k++) skip[way[k]] = 1;
    }
}
static bool bunker_roomy(int x, int y, int z)                       /* halls() first */
{
    const int i = b_abs(x, y, z); if (!airy(i) || !stands(i) || !s_hall[i] || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) || wetc(i) || thing_(i) >= 0 || !s_rm[i] || cuts(i)) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (s_hall[j] != s_hall[i] || !airy(j)) return false; }
    int n = 0; for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) n += b_stand(x + a, y + b, z);
    return n > 6;
}
static void bunker_posts(void)                                      /* columns in rows: every map has a place that is carried by some */
{
    Figures f; b_figures(&f); if (f.pillars >= 4) return;
    halls();
    static uint8_t ok[MW][MW]; int bz = 0, x[2] = { 0 }, y[2] = { 0 }; static int size[CELLS]; memset(size, 0, sizeof size); for (int i = 0; i < CELLS; i++) size[s_hall[i]]++;
    for (int k = bunker_p.nfl; k >= 0 && !bz; k--) {                /* four of them at the corners of a rectangle, below if there is a hall for them, else outside as posts of an old fence */
        const int z = k ? bunker_p.z[k - 1] : GROUND; int n = 0, wide = 0;
        for (int b = 0; b < MW; b++) for (int a = 0; a < MW; a++) ok[b][a] = a > 1 && b > 1 && a < 21 && b < 21 && bunker_roomy(a, b, z) && size[s_hall[ci(a, b, z)]] > 48 && (k || (b < 18 && (b < 16 || abs(a - bunker_p.c) > 2)));
        for (int b = 2; b < 20; b++) for (int a = 2; a < 20; a++) if (ok[b][a]) for (int v = b + 2; v < 21 && v < b + 8; v++) for (int u = a + 2; u < 21 && u < a + 8; u++) {
            if (!ok[b][u] || !ok[v][a] || !ok[v][u] || s_hall[z * AREA + b * MW + a] != s_hall[z * AREA + v * MW + u]) continue;
            const int f_ = (u - a) * (v - b); if (f_ < wide) continue;
            if (f_ > wide) { wide = f_; n = 0; }
            if (b_rn(++n) == 0) { bz = z; x[0] = a; x[1] = u; y[0] = b; y[1] = v; }
        }
    }
    for (int k = 0; bz && k < 4; k++) b_put(x[k & 1], y[k >> 1], bz, bz != GROUND && b_open(x[k & 1], y[k >> 1], bz + 1) && !(C1[ci(x[k & 1], y[k >> 1], bz + 1)] & C_FLOOR) ? 2 : 1, P_PIPE);
}
static void bunker_ribs(int most)                                   /* pipes that run up in slots of the wall, in step, in the halls below */
{
    halls();
    for (int step = 3; step > 1; step--) for (int k = -1; k < bunker_p.nfl && most > 0; k++) for (int y = 2; y < 21; y++) for (int x = 2; x < 21 && most > 0; x++) {
        const int z = k < 0 ? GROUND : bunker_p.z[k], i = z * AREA + y * MW + x; if (!airy(i) || !stands(i) || !s_hall[i] || !(s_fl[i] & F_IN) || !s_rm[i] || s_room[s_rm[i]].wet || wetc(i) || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) || thing_(i) >= 0) continue;
        for (int d = 0; d < 4 && most > 0; d++) if ((d & 1 ? y : x) % step == 1 && hard(stepc(i, d)) && b_niche(x, y, z, d, SG_NONE)) { b_put(x + DX[d], y + DY[d], z, 1, P_PIPE); most--; break; }
    }
}
static int bunker_shelve(int spare)                                      /* the largest room that is still bare becomes a store with aisles: long shelves, or stacks in step when no more than `spare` cells may go */
{
    int best = 0, area = 24;
    for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int w = q->x1 - q->x0 + 1, h = q->y1 - q->y0 + 1; if (q->way || q->sky || q->wet || w < 5 || h < 5 || w * h <= area || w * h > 70 || q->task == T_GUARD || q->task == T_REST) continue;
        bool ok = true; for (int y = q->y0 + 1; y < q->y1 && ok; y++) for (int x = q->x0 + 1; x < q->x1 && ok; x++) { const int i = q->z * AREA + y * MW + x; ok = s_rm[i] == r && airy(i) && stands(i) && thing_(i) < 0 && !(s_fl[i] & (F_FIX | F_TAKEN)); }
        if (ok && ((w - 1) / 2) * ((h - 1) / 2) <= spare) { best = r; area = w * h; }
    }
    if (!best) return 0;
    const Room *q = &s_room[best]; const bool lies = q->x1 - q->x0 >= q->y1 - q->y0; const int a0 = lies ? q->y0 : q->x0, a1 = lies ? q->y1 : q->x1, b0 = lies ? q->x0 : q->y0, b1 = lies ? q->x1 : q->y1;
    const bool rows = b_pct(60) && (a1 - a0) / 2 * (b1 - b0 - 1) <= spare;
    for (int a = a0 + 1; a < a1; a += 2) for (int b = b0 + 1; b < b1; b += rows ? 1 : 2) if (!rows || b1 - b0 < 7 || b != (b0 + b1) / 2) { const int x = lies ? b : a, y = lies ? a : b; if (!(s_fl[ci(x, y, q->z)] & F_KEEP)) b_fill(x, y, x, y, q->z, q->z); }
    return 1;
}
/* the floors: where they lie and which plans they have; somewhere there is one great hall. A large map has two or three plans side by side */
static bool bunker_floors(int big)
{
    b_save(3); const int first = bunker_p.nslot;
    for (int t = 0;; t++) {
        for (int f = 0; f < bunker_p.nfl; f++) if (!bunker_place(bunker_p.plan[f], big, f, bunker_p.z[f])) FAIL("kein Platz fuer ein Geschoss");
        bool posts = bunker_p.pool && bunker_p.broad; for (int f = 0; f < bunker_p.nfl; f++) posts |= bunker_p.plan[f] == BUNKER_HALL;
        if ((posts && b_hall() >= bunker_p.need) || (t && bunker_p.nfl == 1)) break;
        if (t == 2) FAIL("keine grosse Halle");
        b_undo(3); bunker_p.nslot = first; int f = b_rn(bunker_p.nfl); if (f + 1 == bunker_p.pool) f = (f + 1) % bunker_p.nfl;
        if (f + 1 != bunker_p.pool) bunker_p.plan[f] = BUNKER_HALL;
    }
    if (want.size == 2) for (int t = 0; t < 2; t++) for (int f = 0; f < bunker_p.nfl; f++) if (b_cells() < 740) {
        static const int THIN[4] = { BUNKER_QUARTERS, BUNKER_BARRACK, BUNKER_CORE, BUNKER_CROSS };
        int plan = b_narrow() < 36 ? THIN[b_rn(4)] : b_rn(8); for (int k = 0; k < bunker_p.nfl; k++) if (bunker_p.plan[k] == plan) { plan = (plan + 1) % 8; k = -1; }
        bunker_place(plan, 1 - t, f, bunker_p.z[f]);
    }
    return true;
}
static bool bunker_build(void)
{
    static const int PAIR[6][2] = { { 9, 15 }, { 9, 5 }, { 12, 15 }, { 11, 2 }, { 10, 5 }, { 9, 2 } };       /* war machines, or rats and bats and what still stands on guard */
    const int p = b_rn(6); int px, py; b_family(PAIR[p][0], PAIR[p][1]);
    bunker_plan(); bunker_course(); bunker_rock(); bunker_split(); bunker_exit(); bunker_road();
    b_start(bunker_p.c - 1, 20, bunker_p.c, 21, GROUND + bunker_p.hill, 0);
    bunker_yard();
    if (!bunker_view()) return false;
    bunker_measure(); for (int i = GROUND * AREA; i < (GROUND + 1) * AREA; i++) if (s_rm[i] && airy(i) && stands(i) && s_vis[i] < 0 && !(s_fl[i] & F_FIX)) b_fill(cx(i), cy(i), cx(i), cy(i), GROUND, GROUND);       /* corners nobody gets to */
    bunker_guard(true);
    b_save(2); const int nslot = bunker_p.nslot; bool made = bunker_store(&px, &py);
    for (int d = 0; d < 4 && !made; d++) if (d != 2) { b_undo(2); bunker_p.nslot = nslot; bunker_p.ed = d; made = bunker_store(&px, &py); }
    if (!made) return false;
    /* the floors, then the ways down: every one far from the last */
    const int big = want.levels == 0 ? 1 + (want.size > 0) : want.size == 0 ? 0 : want.size == 1 ? want.levels < 2 : 2 - (want.levels == 2); int qx = px, qy = py; const int nslot0 = bunker_p.nslot;
    for (int t = 0;; t++) {                                         /* they leave room for the emergency exit, or they are laid once more */
        if (!bunker_floors(big)) return false;
        const int slots = bunker_p.nslot; b_save(2); if (bunker_escape(11, 11)) break;
        if (t == 2) { if (s_gate) FAIL("kein Notausstieg"); b_undo(2); bunker_p.nslot = slots; break; }
        b_undo(3); bunker_p.nslot = nslot0;
    }
    for (int f = 0; f < bunker_p.nfl; f++) {
        const int n = 1 + (want.levels > 0 && b_pct(40));
        if (!bunker_ways(bunker_p.z[f], f ? bunker_p.z[f - 1] : GROUND, n, 1, 21, &qx, &qy)) FAIL("kein Weg hinab");
        if (!bunker_link(bunker_p.z[f])) FAIL("Geschoss zerfaellt");
    }
    if (bunker_p.up) {
        const bool east = bunker_p.gx > bunker_p.fx;                /* the ridge is split: up here everything lies on the side of the gate */
        bunker_guard(false); const bool there = bunker_gallery(); bunker_guard(true);
        if (!there && !bunker_place(want.size ? BUNKER_ROW : BUNKER_QUARTERS, 0, -2, bunker_p.up)) FAIL("kein Platz fuer die Galerie");
        if (!bunker_ways(GROUND, bunker_p.up, 1, east ? bunker_p.fx + 2 : 1, east ? 21 : bunker_p.fx - 2, &px, &py)) FAIL("kein Weg zur Galerie");
        if (!bunker_link(bunker_p.up)) FAIL("Galerie zerfaellt");
        if (bunker_p.crest) { b_save(2); if (!bunker_crestpost() || s_bad) b_undo(2); }
    }
    for (int k = 0, order[4] = { 1, 4, 7, 3 }; k < 4 && bunker_storeys() < bunker_p.least; k++) {          /* a cellar for cables, a store half a floor up */
        if (!k) b_mix(order, 3);
        const int z = order[k] == 1 ? 1 : order[k] + 2, from = z == 1 ? 2 : z - 1; bool there = false; for (int f = 0; f < bunker_p.nfl; f++) there |= bunker_p.z[f] == from; if (!there || (z == 1 && bunker_p.pool == bunker_p.nfl)) continue;
        b_save(2); const int nslot = bunker_p.nslot; int ax = 11, ay = 11;
        if (bunker_place(b_rn(2) ? BUNKER_QUARTERS : BUNKER_HALL, 0, -3, z)) { bunker_p.more |= 1u << z; if (bunker_ways(z < from ? z : from, z < from ? from : z, 1, 1, 21, &ax, &ay) && bunker_link(z)) continue; bunker_p.more &= ~(1u << z); }
        b_undo(2); bunker_p.nslot = nslot;
    }
    /* the seals: the first one deepest down, the others on other floors */
    int where[4] = { 0 }, n = 0; for (int f = bunker_p.up ? -2 : 0; f < bunker_p.nfl - 1; f++) if (f != -1) where[n++] = f;
    b_mix(where, n);
    for (int s = 0; s < bunker_p.nseal; s++) { int x, y; bool ok = bunker_sealroom(s, !s || !n ? bunker_p.nfl - 1 : where[(s - 1) % n], &x, &y);
        for (int f = bunker_p.nfl - 1; f >= -1 && !ok && !s_bad; f--) ok = bunker_sealroom(s, f, &x, &y);
        if (!ok) return false; }
    if (want.puzzles && !bunker_hidden()) FAIL("kein Platz fuer ein Kistenraetsel");
    bunker_fill();
    int lo, hi; b_range(&lo, &hi);
    for (int k = 0; k < 5; k++) {
        Figures f; b_figures(&f); if (f.narrow > 32 || f.narrow < 1) break;
        int made = 0; for (int q = bunker_p.nfl - 1; q >= -1; q--) made += bunker_short(q < 0 ? GROUND : bunker_p.z[q], 2);
        if (k || f.narrow < 28) made += bunker_shelve(f.cells - lo - 4);
        if (!made || k == 4) { bunker_ribs((34 - f.narrow) * f.cells / 70 + 2); break; }
    }
    bunker_guard(false);
    bunker_posts();
    if (bunker_p.flood) { const int z = bunker_p.z[bunker_p.flood - 1], q = want.water; for (int i = z * AREA; i < (z + 1) * AREA; i++) if (!hard(i)) C1[i] |= wetness(q); }      /* the lowest floor has run full, to the knees */
    bunker_rhythm();
    for (int k = 0; k < s_ndoor; k++) for (int d = 0; d < 4; d++) {  /* where a way ends right beside a door nothing is put that somebody at the door would brush against */
        const int f = stepc(s_door[k].cell, d); if (hard(f)) continue;
        for (int e = 1; e < 4; e += 2) { const int j = stepc(f, d + e); if (j >= 0 && airy(j) && thing_(j) < 0 && hard(stepc(j, d + e)) && hard(stepc(j, d)) && hard(stepc(j, d + 2))) keepc(j); }
    }
    return b_ok();
}
