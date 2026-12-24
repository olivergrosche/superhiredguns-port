/* The skeleton ship: a hull of bones that has run aground in the rock. One stands under its ribs (or before its skull) and sees the way out: shut. The axis of the ship is x = 11 or it lies
 * across the map; the bow is in the north, the heart in the south.
 *
 * THE MISSION   the belly is the great hall: ribs left and right, the keel in the floor, at its end a face of bone with glowing eyes and the gate to the exit. Behind the other end lies the
 *               heart: a quiet chamber with supplies, and in it, between two glowing walls, what opens the gate. The heart is shut, too. What opens it (and what opens a second gate, or pushes
 *               the missing pieces over a crack in the hull) lies in the wings: the holds below, each with a plan of its own, and the walk behind the ribs, high above the belly, from
 *               where one jumps back into it. Or its door opens only from within: then a lift in the deepest hold comes out in the heart.
 *               THE TRAP: whoever reaches for the last key treads on the sinews of the ship: the hull breaks open between the ribs, step by step, on both sides, and lets out the crew (never more
 *               than 16). The way back to the gate leads past all of them.
 * WHAT CHANGES  how one arrives (under the ribs; on the quarterdeck, looking down into the belly; in a hollow before the skull, whose maw is the way in; beside the ship, before a breach in
 *               its flank), the hull (six outlines, length, beam, ribs whole under a backbone, broken off, or a closed belly), the face, the masts, basins along the keel, a crack across it,
 *               the walk behind the ribs, how the heart is entered, one to four holds below with five plans, turned and shifted, their order, and which wing opens what.
 * HOW           schiff_plan() rolls everything; the outline on paper (schiff_hull), rock, belly, face, walk; galleries and heart; holds and the ways between them; solutions; then side rooms in
 *               pairs, cabins and passages until size and narrow ways are right. */

enum { SCHIFF_STERN, SCHIFF_DECK, SCHIFF_MAW, SCHIFF_FLANK };                          /* how one arrives */
enum { SCHIFF_SPINDLE, SCHIFF_BARGE, SCHIFF_WHALE, SCHIFF_ARROW, SCHIFF_WAIST, SCHIFF_FINS };          /* outlines */
enum { SCHIFF_WHOLE, SCHIFF_WRECK, SCHIFF_CLOSED };                                    /* the ribs under a backbone; broken off; a roof over them */
enum { SCHIFF_HOLD, SCHIFF_CABINS, SCHIFF_BLADDERS, SCHIFF_BILGE, SCHIFF_PEN };        /* plans below */
enum { SCHIFF_STORE, SCHIFF_NEST, SCHIFF_PEACE, SCHIFF_SEAL };                         /* what a chamber is for */
typedef struct { int x, y, z, d; bool set, used; } SchiffGoal;                          /* a place where something can be solved: one stands at x, y and looks to d */
static struct {
    int type, form, roof, face, W, n0, n1, c0, c1;      /* the belly: half its beam, its rows; its columns when it lies across */
    uint8_t a[MW][MW];              /* the plan of level GROUND: 1 belly, 2 hollow before the ship */
    int yh, top, hd, hw;            /* half the width of the hollow; the rock reaches up to this level; depth and half the width of the heart */
    bool deck, high, twin, below, both; int crack;      /* the walk behind the ribs; one arrives on a ledge; two gates before the exit; the heart is entered from below; stairs on both sides, no lift; the row of the crack, 0 = none */
    int nseal, heart, third, last, what[3], seal[3], at[3];        /* the numbers of the locks: of the heart, of the second gate or the crack, of the exit; -1 = none. at: the hold where each is opened, 4 = up on the walk, -1 = a chamber somewhere */
    int side, gy, gs;               /* on which side the stairs are; the rows of the ways down: before the ship, in the belly */
    int nfl, fl[4], plan[4], look[4], row[4], turn[4]; bool flip[4], tile[4];
    bool drown;                     /* the deepest hold has run full: no level can be spared for basins */
    bool two;                       /* two plans on every level below */
    int pond;                       /* quarters of water in the basins of the belly or before the ship, 0 = none */
    int rib, phase, mast;           /* a rib every so many rows, from this one on; what stands along the keel */
    int trap[4], ntrap;             /* the locks that make the hull break open */
    SchiffGoal goal[5]; bool lane;
} schiff_p;

static int schiff_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int schiff_span(int a, int b) { return b <= a ? a : a + schiff_rn(b - a + 1); }
static bool schiff_pct(int p) { return !want.safe && b_pct(p); }
static int schiff_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int schiff_high(int x0, int y0, int x1, int y1, int z) { return b_high(x0, y0, x1, y1, z, 3) > 2 ? 2 : 1; }        /* the roof has to stay rock, too: there may be water above it */
static bool schiff_in(int x, int y, int what) { return x > 0 && y > 0 && x < 22 && y < 22 && schiff_p.a[y][x] == what; }

/* ---------------------------------------------------------------- the plan */
static int schiff_outline(int y)
{
    const int W = schiff_p.W, L = schiff_p.n1 - schiff_p.n0, i = y - schiff_p.n0, j = L - i, least = i < 1 ? 2 : 3; int w = W;
    switch (schiff_p.form) {
    case SCHIFF_SPINDLE: w = W - (i < 3 ? 3 - i : 0) - (j < 2 ? 2 - j : 0); break;
    case SCHIFF_WHALE: w = i < 1 ? W - 1 : i < 6 ? W : W - (i - 4) / 2; break;
    case SCHIFF_ARROW: w = 1 + (i * 2 + 1) * W / (L + 2); if (w > W) w = W; break;
    case SCHIFF_WAIST: w = abs(2 * i - L) < 5 ? W - 2 : i < 1 ? W - 1 : W; break;
    case SCHIFF_FINS: w = abs(2 * i - L + 2) < 4 ? W + 1 : W - 1 - (i < 1); break;
    default: w = W - (i < 1);
    }
    if (schiff_p.roof == SCHIFF_CLOSED && !i && w < 4) w = 4;       /* room for the face */
    if (schiff_p.type == SCHIFF_MAW && i < 2) w = 2 + i;            /* behind the skull there is its neck: the exit lies beside it */
    if (schiff_p.deck && j < 6 && w < 4) w = 4;                     /* room beside the stairs */
    return schiff_lim(w, least, W + 1);
}
static int schiff_beam(int y)                                       /* half the beam in row y; the hull is straight beside the ways down */
{
    const int w = schiff_outline(y), g = abs(y - schiff_p.gs) == 1 && schiff_p.gs ? schiff_outline(schiff_p.gs) : 99;
    return w < g ? w : g;
}
static void schiff_plan(void)
{
    memset(&schiff_p, 0, sizeof schiff_p);
    const int size = want.size, lev = want.levels, wet = want.water, way = schiff_rn(20);
    schiff_p.type = way < 6 || (way < 10 && !lev && (wet || size == 2)) ? SCHIFF_STERN : way < 10 ? SCHIFF_DECK : way < 15 ? SCHIFF_MAW : SCHIFF_FLANK; const int type = schiff_p.type;
    schiff_p.form = schiff_rn(6); schiff_p.face = schiff_rn(6); const int over = schiff_rn(8); schiff_p.roof = over < 4 ? SCHIFF_WHOLE : over < 6 ? SCHIFF_WRECK : SCHIFF_CLOSED;
    if (type == SCHIFF_FLANK && schiff_p.roof == SCHIFF_CLOSED) schiff_p.roof = SCHIFF_WHOLE;
    schiff_p.W = b_by(4, 5, 5, size) + schiff_rn(2);
    if (schiff_p.form == SCHIFF_FINS && schiff_p.W > 5) schiff_p.W = 5;
    schiff_p.nseal = b_by(1, 2, 3, want.puzzles); if (schiff_p.nseal == 1 && size && (size == 2 || schiff_pct(50))) schiff_p.nseal = 2;
    const int n = schiff_p.nseal;
    schiff_p.deck = type == SCHIFF_DECK || (type != SCHIFF_FLANK && (lev == 2 || schiff_pct(lev ? 60 : 40)));
    if (!lev && type != SCHIFF_DECK && (size == 2 || wet)) schiff_p.deck = false;         /* few levels have to hold a large map */
    schiff_p.high = type == SCHIFF_FLANK && (lev == 2 || (lev && schiff_pct(50)));
    /* the locks: the heart may have none, then one comes into it from below */
    schiff_p.below = n == 1 || (n == 2 && schiff_pct(45)); schiff_p.heart = schiff_p.third = -1; int k = 0;
    if (!schiff_p.below) schiff_p.heart = k++;
    if (k < n - 1) schiff_p.third = k++;
    schiff_p.last = k;
    if (schiff_p.third >= 0) { if (type == SCHIFF_STERN && !schiff_p.deck && (size || lev) && schiff_pct(70)) schiff_p.crack = 1; else schiff_p.twin = true; }
    int kind[3] = { LK_KEY, LK_FIELD, LK_SWITCH }; if (!want.safe) b_mix(kind, 3);
    if (schiff_pct(60) || want.safe) for (int q = 0; q < 3; q++) if (kind[q] == LK_KEY) { kind[q] = kind[schiff_p.last]; kind[schiff_p.last] = LK_KEY; break; }
    if (schiff_p.twin) for (int q = 0; q < 3; q++) if (kind[q] == LK_FIELD) { kind[q] = kind[schiff_p.third]; kind[schiff_p.third] = LK_FIELD; break; }            /* through the outer gate one sees the inner one */
    for (int q = 0; q < n; q++) schiff_p.what[q] = kind[q];
    if (schiff_p.crack) schiff_p.what[schiff_p.third] = LK_FLOOR;
    /* rows */
    schiff_p.hd = schiff_p.below ? 4 : type == SCHIFF_FLANK || schiff_p.crack || schiff_p.twin ? 3 : 4 - schiff_rn(2); schiff_p.hw = schiff_p.below ? 3 : type == SCHIFF_FLANK ? 2 : 2 + schiff_rn(2);
    schiff_p.n1 = 20 - schiff_p.hd;
    if (type == SCHIFF_MAW) schiff_p.n0 = 10;
    else schiff_p.n0 = schiff_p.twin ? 6 : 4 + (schiff_p.crack ? 0 : schiff_rn(2));
    if (type == SCHIFF_FLANK) { schiff_p.n0 = schiff_p.twin ? 5 : 4; schiff_p.n1 = schiff_p.n0 + (size ? 7 : 5 + schiff_rn(2)); schiff_p.c0 = 2 + schiff_p.hd; schiff_p.c1 = 20 - schiff_p.hd; }
    if (schiff_p.crack) schiff_p.crack = schiff_p.n0 + 2;
    schiff_p.gs = type == SCHIFF_FLANK ? 0 : type == SCHIFF_MAW ? schiff_p.n1 : schiff_p.n1 - (schiff_p.deck ? 4 : 3); schiff_p.gy = type == SCHIFF_MAW ? 7 : schiff_p.n1 + 3;
    schiff_p.both = schiff_p.crack && want.puzzles;
    schiff_p.side = schiff_rn(2); schiff_p.yh = 6 + schiff_rn(2);
    schiff_p.top = schiff_p.roof == SCHIFF_CLOSED ? 16 : schiff_p.deck ? 14 : 12 + schiff_rn(2);
    schiff_p.rib = 3 + schiff_rn(2); schiff_p.phase = schiff_rn(schiff_p.rib); schiff_p.mast = schiff_rn(4);
    /* the levels */
    const int most = b_by(4, 6, 8, lev), least = b_by(3, 5, 7, lev); int used = 1 + schiff_p.deck + schiff_p.high; bool bilge = false;
    if (wet) { const int where = schiff_rn(2); if (where && !schiff_p.crack && !(size && !lev)) { schiff_p.pond = 2 * wet; schiff_p.yh = 7; } else if (size == 2 && !lev) schiff_p.drown = true; else bilge = true; used += !schiff_p.drown; }
    if (!bilge && lev && used + 4 < least) { bilge = true; used++; }
    int goal = schiff_span(least, most); if (size && lev < size) goal = most;
    schiff_p.nfl = schiff_lim(goal - used, 1, 4); if (!bilge && used + schiff_p.nfl < least) { bilge = true; used++; }
    if (lev && !bilge && used + schiff_p.nfl < most && schiff_pct(50)) bilge = true;
    int z = schiff_p.crack || (!schiff_p.pond && schiff_pct(35)) ? 9 : 8;
    const int gap = z - 3 * (schiff_p.nfl - 1) - bilge >= 1 ? 3 : 2;
    for (int f = 0; f < schiff_p.nfl; f++) schiff_p.fl[f] = z - gap * f;
    schiff_p.two = size == 2 && lev < 2;
    int plan[4] = { SCHIFF_HOLD, SCHIFF_CABINS, SCHIFF_BLADDERS, SCHIFF_PEN }, rows[4] = { 8, 14, 11, 10 }; if (!want.safe) { b_mix(plan, 4); b_mix(rows, 4); }
    for (int f = 0; f < 4; f++) { schiff_p.plan[f] = plan[f]; const int o = schiff_rn(3); schiff_p.row[f] = rows[f] + o - 1; schiff_p.look[f] = schiff_rn(3); schiff_p.turn[f] = schiff_rn(2); schiff_p.flip[f] = schiff_rn(2); schiff_p.tile[f] = schiff_rn(2); }
    if (bilge) schiff_p.plan[schiff_p.nfl - 1] = SCHIFF_BILGE;
    if (type <= SCHIFF_DECK && !schiff_p.crack) schiff_p.row[0] = 7 + schiff_rn(3);
    if (schiff_p.crack) { schiff_p.turn[0] = 0; if (schiff_p.row[0] < 12) schiff_p.row[0] = 12; }        /* the hold under the crack lies south of it */
    /* where they are opened: the deepest hold has always something to give, so that nobody goes down for nothing */
    const int last = schiff_p.nfl - 1; int w[3] = { 0 }; bool deep = schiff_p.below, up = !schiff_p.deck; int f = 0;
    for (int q = 0; q < schiff_p.last; q++) {
        if (!deep) { w[q] = last; deep = true; } else if (!up) { w[q] = 4; up = true; } else { w[q] = f < last ? f : -1; f++; }
    }
    if (schiff_p.last == 2 && schiff_pct(50)) { const int t = w[0]; w[0] = w[1]; w[1] = t; }
    for (int q = 0; q < schiff_p.last; q++) schiff_p.at[q] = w[q];
}

/* ---------------------------------------------------------------- the outline on paper, then in the rock */
static void schiff_hull(void)
{
    if (schiff_p.type == SCHIFF_FLANK) {
        const int form = schiff_p.form % 3, r0 = schiff_p.n1 + 2, bite = schiff_rn(2);
        for (int x = schiff_p.c0; x <= schiff_p.c1; x++) {
            const int e = x - schiff_p.c0 < schiff_p.c1 - x ? x - schiff_p.c0 : schiff_p.c1 - x, t = form == 0 ? (e < 2 ? 2 - e : 0) : form == 1 ? e < 1 : e < 2 ? 3 - 2 * e : 0;
            for (int y = schiff_p.n0 + t; y <= schiff_p.n1 - t; y++) schiff_p.a[y][x] = 1;
        }
        for (int y = r0; y < 22; y++) for (int x = 11 - schiff_p.yh; x <= 11 + schiff_p.yh; x++) { const int e = schiff_p.yh - abs(x - 11), g = 21 - y; if (e + g > bite && !(e == 0 && ((y + bite) % 4 == 0 || schiff_p.pond))) schiff_p.a[y][x] = 2; }
        return;
    }
    for (int y = schiff_p.n0; y <= schiff_p.n1; y++) { const int w = schiff_beam(y); for (int x = 11 - w; x <= 11 + w; x++) schiff_p.a[y][x] = 1; }
    if (schiff_p.type == SCHIFF_MAW) { const int bite = 1 + schiff_rn(2); for (int y = 1; y < 8; y++) for (int x = 11 - schiff_p.yh; x <= 11 + schiff_p.yh; x++) { const int e = schiff_p.yh - abs(x - 11), g = y - 1; if (e + g > bite && !(e == 0 && (y == 2 + bite || schiff_p.pond))) schiff_p.a[y][x] = 2; } }
}
static int schiff_carve(int what, int h, unsigned how)              /* the cells of the plan become one room */
{
    int r = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schiff_p.a[y][x] == what) {
        int e = x; while (schiff_in(e + 1, y, what)) e++;
        if (how & R_SKY) b_clear(x, y, e, y, GROUND, 18);
        const int q = b_room(x, y, e, y, GROUND, h, how | (r ? R_ADD : 0)); if (!r) r = q;
        x = e;
    }
    return r;
}
static void schiff_eye(int x, int y, int z) { b_clear(x, y, x, y, z, z); b_put(x, y, z, 1, P_FIELD); b_hollow(x, y, x, y, z, z); }
static void schiff_visage(int y, int fw, int t, int o)                     /* a face of bone on the wall y, looking out over the gate: eyes that glow; t: its highest level; o: the level of the eyes */
{
    b_sym(SYM_X);
    switch (schiff_p.face) {
    case 0: schiff_eye(8, y, o); schiff_eye(9, y, o); b_fill(11 - fw, y, 11 - fw, y, 14, t + 1); break;                        /* a skull */
    case 1: for (int x = 10; x < 12; x++) { schiff_eye(x, y, o); schiff_eye(x, y, o + 1); } break;                             /* one eye */
    case 2: for (int z = 13; z < o + 2; z++) schiff_eye(9, y, z); schiff_eye(7, y, o); schiff_eye(7, y, o + 1); break;         /* slits */
    case 3: schiff_eye(9, y, o); for (int q = 0; q < 2; q++) b_fill(11 - fw + q, y, 11 - fw + q, y, 14, t + 2 - q); break;     /* horns */
    case 4: for (int x = 7; x < 12; x += 2) schiff_eye(x, y, o); break;                                     /* a row of lights */
    default: schiff_eye(8, y, o + 1); schiff_eye(9, y, o); b_clear(11 - fw, y, 12 - fw, y, t, t);           /* slanting, angry */
    }
    b_sym(SYM_NONE);
}
static void schiff_shell(void)                                      /* rock, belly, the hollow, the face */
{
    const int z = GROUND, n0 = schiff_p.n0, n1 = schiff_p.n1, type = schiff_p.type, T = schiff_p.top; const bool shut = schiff_p.roof == SCHIFF_CLOSED;
    b_fill(0, 0, 22, 22, z, T);
    if (!shut) { b_sym(SYM_X); for (int q = 0; q < 12;) { const int e = schiff_rn(2), s = schiff_rn(3); b_fill(q, 0, q, 0, T + 1, T + 1 + e); b_fill(0, 2 * q, 0, 2 * q, T + 1, T + 1 + e); b_fill(q, 22, q, 22, T + 1, T + 1); q += 1 + s; } b_sym(SYM_NONE); }
    if (type == SCHIFF_MAW || type == SCHIFF_FLANK) { b_beat("Ankunft", 0, 1); b_use(schiff_carve(2, 1, R_SKY), T_NONE); }
    b_beat("Bauch", 1, 1);
    b_use(schiff_carve(1, shut ? 5 : 1, shut ? 0 : R_SKY), T_HALL);
    if (type == SCHIFF_MAW) {                                       /* the skull: a wall as high as a tower, a maw with fangs, behind its eyes one can walk */
        const int fw = 4 + schiff_rn(2);
        b_sym(SYM_X); for (int q = 0; q <= fw; q++) b_fill(11 - q, 8, 11 - q, 8, z, 16 - (q > fw - 2 ? q - fw + 2 : 0)); b_sym(SYM_NONE);
        schiff_visage(8, fw, 16, 13);
        const int wide = schiff_p.mast == 1 ? 3 : schiff_p.mast == 3 ? 2 : 1;                      /* fangs; a comb of whalebone right across a wide mouth; tusks that stand out on both sides; a low jaw, wide open */
        b_room(11 - wide, 8, 11 + wide, 8, z, schiff_p.mast == 3 ? 1 : 2, R_PLATE); b_room(10, 9, 12, 9, z, schiff_p.mast == 3 ? 1 : 2, R_PLATE | R_ADD); if (wide > 1) b_room(12 - wide, 9, 10 + wide, 9, z, 1, R_PLATE | R_ADD);
        b_sym(SYM_X);
        if (schiff_p.mast == 0) b_put(10, 8, z + 1, 1, P_PIPE);
        if (schiff_p.mast == 1) { b_put(10, 8, z, 2, P_PIPE); b_put(8, 8, z, 2, P_PIPE); }
        if (schiff_p.mast == 2) { b_put(10, 8, z + 1, 1, P_PIPE); b_fill(8, 7, 8, 7, z, z + 2); b_fill(8, 6, 8, 6, z + 1, z + 2); b_fill(8, 5, 8, 5, z + 2, z + 3); }
        b_sym(SYM_NONE);
    } else if (type == SCHIFF_FLANK) {                              /* a breach in the flank; opposite the face over the gate */
        b_clear(10, n1 + 1, 12, n1 + 1, z, 18); b_room(10, n1 + 1, 12, n1 + 1, z, 1, R_SKY | R_PLATE);
        b_fill(6, n0 - 1, 16, n0 - 1, z, 16); schiff_visage(n0 - 1, 5, 16, 14);
    } else {
        const int y = n0 - 1 - schiff_p.deck, fw = schiff_beam(n0) + 1; b_fill(11 - fw, y, 11 + fw, y, z, 16); b_fill(12 - fw, y - 1, 10 + fw, y - 1, z, 15); schiff_visage(y, fw, 16, 14);
    }
    for (int y = n0; y <= n1; y++) b_keep(11, y, z);                /* the keel: nothing stands on it, and one sees along it */
    if (type == SCHIFF_FLANK) b_floor(10, n0, 12, n1 + 5, z); else if (schiff_p.phase & 1) b_floor(11, n0, 11, n1, z); else b_floor(10, n0, 12, n1, z);
    if (type == SCHIFF_MAW) { b_floor(10, 1, 12, 7, z); for (int y = 1; y < 10; y++) b_keep(11, y, z); }
}
static void schiff_walk(void)                                       /* the walk behind the ribs all round the belly, the quarterdeck over the heart */
{
    if (!schiff_p.deck) return;
    const bool shut = schiff_p.roof == SCHIFF_CLOSED; const int n0 = schiff_p.n0, n1 = schiff_p.n1, type = schiff_p.type, h = shut ? 2 : 1; const unsigned how = shut ? R_PLATE : R_SKY | R_PLATE; int r = 0;
    #define WALK_(x0, y0, x1, y1) do { if (!shut) b_clear(x0, y0, x1, y1, 13, 18); if (r) s_newest = r; const int q_ = b_room(x0, y0, x1, y1, 13, h, how | (r ? R_ADD : 0)); if (!r) r = q_; } while (0)
    b_beat("Rippengang", 2, 1);
    for (int y = 1; y <= n1 + 1; y++) for (int x = 1; x < 22; x++) {
        if (schiff_p.a[y][x] == 1 || (type == SCHIFF_MAW && y < 9)) continue;
        bool by = false; for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) by |= schiff_in(x + a, y + b, 1);
        if (by) WALK_(x, y, x, y);
    }
    b_use(r, T_CELLS);
    for (int y = n0 + 1 + (schiff_p.phase & 1); y < n1; y += 3) for (int s = -1; s < 2; s += 2) {           /* bays to stand aside */
        const int w = schiff_beam(y), x = 11 + s * (w + 2); if (w < 8 && schiff_beam(y - 1) == w && schiff_beam(y + 1) == w) { WALK_(x, y, x, y); if ((y - n0) / 3 != 1) b_put(x, y, 13, shut ? 2 : 1 + (schiff_p.mast & 1), schiff_p.mast > 1 ? P_PIPE : P_STATUE); else b_egg(x, y, 13, 1); }
    }
    if (type == SCHIFF_MAW) { const int s = schiff_p.side ? -1 : 1, w = schiff_beam(11), x = 11 + s * (w + 3); WALK_(s < 0 ? x : x - 1, 11, s < 0 ? x + 1 : x, 11); schiff_p.goal[4] = (SchiffGoal){ x, 11, 13, s < 0 ? 3 : 1, true, false }; }
    else schiff_p.goal[4] = (SchiffGoal){ 11, n0 - 1, 13, 0, true, false };
    WALK_(8, n1 + 1, 14, n1 + 1);
    #undef WALK_
    b_shut(1, 1, 21, n1 + 1, 13);
    if (!schiff_p.last || (schiff_p.last == 1 && schiff_p.at[0] != 4)) {            /* nothing is opened up here: then somebody has hidden his share of the cargo here */
        const SchiffGoal *g = &schiff_p.goal[4]; const bool m = type == SCHIFF_MAW; const int a = m ? (g->d == 3 ? 1 : -1) : 1;
        b_box(g->x, g->y, 13, 0, 0); if (m) b_box(g->x + a, g->y, 13, 0, 0); else { b_box(g->x - 1, g->y, 13, 0, 0); b_box(g->x + 1, g->y, 13, 0, 0); }
        if (!m) { b_egg(g->x - 3, g->y, 13, 2); b_egg(g->x + 3, g->y, 13, 2); }
    }
    if (type == SCHIFF_DECK) b_beat("Ankunft", 0, 1); else b_beat("Lager", 1, 2);
    if (!shut) b_clear(8, n1 + 2, 14, 21, 13, 18);
    b_use(b_room(8, n1 + 2, 14, 21, 13, h, how), type == SCHIFF_DECK ? T_NONE : T_STORE);
    b_sym(SYM_X); b_steps(8, n1 - 3, 8, n1 - 3, GROUND, 2, 2); b_sym(SYM_NONE);
    for (int y = n1 + 1; y < 21; y++) b_keep(11, y, 13);
}

/* ---------------------------------------------------------------- the way out */
static void schiff_solve(int s, int x, int y, int z, int d) { if (schiff_p.what[s] == LK_KEY) b_key(schiff_p.seal[s], x, y, z); else b_press(schiff_p.seal[s], x, y, z, d); }
static void schiff_gate(int s, int x, int y, int z, int d, int sign) { schiff_p.seal[s] = b_lock(schiff_p.what[s], x, y, z, d); if (sign) b_beside(x, y, z, d, sign); }
static void schiff_way_out(void)
{
    const int z = GROUND, n0 = schiff_p.n0;
    if (schiff_p.type == SCHIFF_MAW) {                              /* beside the skull */
        const int x = schiff_p.side ? 16 : 6;
        b_floor(x, 6, x, 7, z); for (int y = 3; y < 8; y++) b_keep(x, y, z);              /* one has to see it */
        b_exit(x, 9 + schiff_p.twin, z, 0);
        if (schiff_p.twin) { schiff_gate(schiff_p.third, x, 8, z, 2, SG_EXIT); schiff_gate(schiff_p.last, x, 9, z, 2, SG_NONE); } else schiff_gate(schiff_p.last, x, 8, z, 2, SG_EXIT);
        return;
    }
    if (schiff_p.twin) { const int w = schiff_p.type == SCHIFF_FLANK ? 2 : 3; b_exit(11, n0 - w - 1, z, 2); schiff_gate(schiff_p.third, 11, n0 - 1, z, 0, SG_EXIT); schiff_gate(schiff_p.last, 11, n0 - w, z, 0, w > 2 ? SG_EXIT : SG_NONE); if (w > 2) b_shut(11, n0 - 2, 11, n0 - 2, z); }
    else { b_exit(11, n0 - 2, z, 2); schiff_gate(schiff_p.last, 11, n0 - 1, z, 0, SG_EXIT); }
}
static void schiff_split(void)                                      /* the crack across the hull: one looks down into the hold, two pieces of the keel are missing */
{
    const int c = schiff_p.crack; int r = 0; if (!c) return;
    b_beat("Bauch", 2, 1);
    for (int y = c; y < c + 2; y++) { const int w = schiff_beam(y), q = b_room(11 - w, y, 11 + w, y, 9, 2, R_PLATE | (r ? R_ADD : 0)); if (!r) r = q; b_clear(11 - w, y, 11 + w, y, GROUND, GROUND); }
    b_use(r, T_HALL);
    schiff_p.seal[schiff_p.third] = b_lock(LK_FLOOR, 11, c + 1, GROUND, 0);
    b_shut(1, schiff_p.n0, 21, c - 1, GROUND);
    b_sym(SYM_X); b_put(9, c + 2, GROUND, 3, P_PIPE); b_sym(SYM_NONE);
}

/* ---------------------------------------------------------------- the crew: galleries behind the hull, and the heart */
static bool schiff_ribrow(int q) { return (q - schiff_p.phase) % schiff_p.rib == 0; }
static bool schiff_galleries(void)
{
    const bool across = schiff_p.type == SCHIFF_FLANK; const int z = GROUND, h = schiff_p.deck ? 1 : 2, plates = schiff_p.hd - 1 - schiff_p.below; int wm = 0, n = 0, q[4], wide[4], x0, x1;
    if (!across) {
        const int lo = schiff_p.type == SCHIFF_MAW ? 12 : schiff_p.crack ? schiff_p.crack + 3 : schiff_p.n0 + 1, hi = schiff_p.gs - 2; int found = 0, most = 0;
        for (int pass = 0; pass < 2; pass++) for (int m = 3; m < 8; m++) for (int y = lo; y <= hi; y++) {     /* as many stalls as there are plates, behind a stretch of hull that is straight */
            int k = 0, t[4], u = y; for (; u <= hi && k < plates; u++) { if (schiff_beam(u) > m) break; if (schiff_beam(u) == m && schiff_beam(u - 1) <= m && schiff_beam(u + 1) <= m && !schiff_ribrow(u) && (!k || u > t[k - 1] + 1)) t[k++] = u; }
            if (!k || t[0] != y) continue;
            if (schiff_p.pond && schiff_p.type != SCHIFF_MAW) { bool dry = true; for (int v = y; v <= schiff_p.gs; v++) dry = dry && schiff_beam(v) > 3; if (!dry) continue; }          /* between the basins and the hull there has to be a way along */
            if (!pass) { if (k > most) most = k; } else if (k == most && lot(&found)) { n = k; wm = m; memcpy(q, t, sizeof q); }
        }
        x1 = 9 - wm; x0 = x1 - 2 < 1 ? 1 : x1 - 2;
        for (int k = 0; k < n; k++) wide[k] = q[k] + 1 <= hi && schiff_beam(q[k] + 2) <= wm && (k + 1 == n || q[k + 1] > q[k] + 2);
    } else {
        for (int x = 9; x > 3 && n < plates; x--) if (schiff_in(x, schiff_p.n0, 1) && (!n || x < q[n - 1] - 1)) q[n++] = x;
        x0 = 1; x1 = schiff_p.n0 - 2; for (int k = 0; k < n; k++) wide[k] = k + 1 == n || q[k + 1] < q[k] - 2;
    }
    if (n < 1) FAIL("die Galerien haben keine Wand");
    schiff_p.ntrap = n;
    /* stalls between the ribs, one behind each wall that will open; the crew stands in ranks, on both sides alike; whoever clears a stall finds what they had with them */
    int left = b_by(3, 5, 8, want.monsters) - (!want.size && want.monsters == 2), each = (left + n - 1) / n;
    b_beat("Galerien", 4, 1);
    for (int k = 0; k < n; k++) {
        const int a = q[k], b = across ? a - wide[k] : a + wide[k];
        b_sym(SYM_X); if (across) b_use(b_room(b, x0, a, x1, z, h, R_PLATE), T_NONE); else b_use(b_room(x0, a, x1, b, z, h, R_PLATE), T_NONE); b_sym(SYM_NONE);
        const int bx = across ? a : 10 - wm, by = across ? schiff_p.n0 - 1 : a, l = b_lock(LK_WALL, bx, by, z, across ? 0 : 3), m = b_abs(22 - bx, by, z);          /* one plate opens the wall on the left when somebody steps on it, that on the right when he leaves it */
        b_extra(l); schiff_p.trap[k] = l; neck(m, across ? 0 : 1, true); s_rm[m] = 0; b_also(l, LK_WALL, 22 - bx, by, z);
        b_sym(SYM_X); if (across) b_shut(b, x0, a, x1, z); else b_shut(x0, a, x1, b, z); b_sym(SYM_NONE);
        if (across) { b_box(b, x0, z, 0, 0); b_box(22 - b, x0, z, 0, 0); } else { b_box(x0, b, z, 0, 0); b_box(22 - x0, b, z, 0, 0); }
        int here = each < left ? each : left;
        for (int c = 0; c < 6 && here > 0; c++) {
            const int deep = x1 - c / 2, row = c & 1 ? b : a, x = across ? row : deep, y = across ? deep : row; if (deep < x0 || ((c & 1) && b == a)) continue;
            const int i = b_abs(x, y, z); if (!airy(i) || (s_fl[i] & F_TAKEN) || (C1[i] & C_AUX)) continue;
            b_egg(x, y, z, 2); b_egg(22 - x, y, z, 2); left--; here--;
        }
        b_sym(SYM_X); if (across) b_sign(a - 1, schiff_p.n0 - 1, z, SG_RAYS); else if (schiff_beam(a - 1) == wm) b_sign(10 - wm, a - 1, z, SG_RAYS); b_sym(SYM_NONE);            /* something lives behind the wall */
    }
    return true;
}
static void schiff_bow(void)                                        /* the other end of a hull that lies across: a chamber like the heart, a lift goes down from it */
{
    if (schiff_p.type != SCHIFF_FLANK) return;
    const int c = (schiff_p.n0 + schiff_p.n1) / 2, a = schiff_p.c0 - 1, z = GROUND;
    b_site(0, 0, MW, MW, 0, !schiff_p.side); b_beat("Lager", 1, 2); b_use(b_room(a - 3, c - 2, a - 1, c + 2, z, 2, R_PLATE), T_STORE); b_arch(a, c, z, 3); b_beside(a, c, z, 3, SG_NO2); b_end();
}
static void schiff_heartsite(void)
{
    const int hw = schiff_p.hw, hd = schiff_p.hd;
    if (schiff_p.type == SCHIFF_FLANK) b_site(schiff_p.side ? schiff_p.c1 + 1 : schiff_p.c0 - 1 - hd, (schiff_p.n0 + schiff_p.n1) / 2 - hw, 2 * hw + 1, hd + 1, schiff_p.side ? 3 : 1, false);
    else b_site(11 - hw, schiff_p.n1 + 1, 2 * hw + 1, hd + 1, 0, false);
}
static void schiff_heart(void)                                      /* in its own coordinates: row 0 is the gate, the belly lies north of it */
{
    const int z = GROUND, hw = schiff_p.hw, hd = schiff_p.hd, h = schiff_p.deck ? 1 : 2, from = 1 + schiff_p.below;
    schiff_heartsite();
    b_beat("Herzkammer", 0, 3);
    b_use(b_room(0, 1, 2 * hw, hd - schiff_p.below, z, h, R_PLATE), T_REST); if (schiff_p.below) b_room(hw - 1, hd, hw + 1, hd, z, h, R_PLATE | R_ADD);        /* the corners stay rock: the lift comes up in one of them */
    b_sym(SYM_X); for (int y = 2; y <= hd; y++) b_put(hw - 1, y, z, h, schiff_p.phase == 1 ? P_PIPE : P_FIELD); b_sym(SYM_NONE);
    if (schiff_p.below) { const int l = b_lock(LK_SWITCH, hw, 0, z, 0); b_extra(l); b_plate(l, hw, 1, z); b_beside(hw, 0, z, 2, SG_LOCK); }
    else schiff_gate(schiff_p.heart, hw, 0, z, 2, SG_LOCK);
    schiff_solve(schiff_p.last, hw, hd, z, 2);
    for (int k = 0; k < schiff_p.ntrap; k++) b_plate(schiff_p.trap[k], hw, from + k, z);
    b_shut(0, 1, 2 * hw, hd, z);
    b_end();
}

/* ---------------------------------------------------------------- ways down */
static bool schiff_foot(int x, int y, int z) { const int i = b_abs(x, y, z); return b_join(cx(i), cy(i), z); }
static bool schiff_massive(int x, int y, int z) { for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) if (!rock(0, x + a, y + b, z)) return false; return true; }
static bool schiff_stairs(int xw, int y, bool east, int sign)       /* through the wall in column xw (of the west side), then along it down; false = no room for them there */
{
    const int z = GROUND, to = schiff_p.fl[0], n = z - to, X = xw - 1; int way = 0;
    b_site(0, 0, MW, MW, 0, east);
    for (int s = 1; s > -2 && !way; s -= 2) {
        bool ok = X > 0 && y + s * (2 * n + 1) > 0 && y + s * (2 * n + 1) < 22 && rock(0, X, y, z) && rock(0, X, y - s, z);
        for (int q = 1; q <= 2 * n && ok; q++) { const int l = z - 1 - (q - 1) / 2; ok = rock(0, X, y + s * q, l) && rock(0, X - 1, y + s * q, l) && rock(0, X + 1, y + s * q, l) && diggable(0, X, y + s * q, l + 1) && rock(0, X - 1, y + s * q, l + 1) && rock(0, X + 1, y + s * q, l + 1); }
        const int i = b_abs(X, y + s * (2 * n + 1), to); if (ok && (diggable(0, X, y + s * (2 * n + 1), to) || (airy(i) && stands(i) && !(s_fl[i] & F_FIX)))) way = s;
    }
    if (way) { b_arch(xw, y, z, 3); b_beside(xw, y, z, 3, sign); b_way(X, y, X, y, z, R_PLATE); b_stairs(X, y + way * 2 * n, to, way > 0 ? 0 : 2, n); way = schiff_foot(X, y + way * (2 * n + 1), to); }
    b_end();
    return way;
}
static bool schiff_hoist(int x, int y, int d, bool east, int sign)  /* a lift in the shaft x, y, open to the side d */
{
    const int z = GROUND, to = schiff_p.fl[0]; bool ok;
    b_site(0, 0, MW, MW, 0, east);
    ok = rock(0, x, y, to - 1);
    for (int l = to; l <= z && ok; l++) { ok = rock(0, x, y, l); for (int e = 0; e < 4 && ok; e++) if (e != d || (l != to && l != z)) ok = rock(0, x + DX[e], y + DY[e], l); }
    const int i = b_abs(x + DX[d], y + DY[d], to); ok = ok && (diggable(0, x + DX[d], y + DY[d], to) || (airy(i) && stands(i) && !(s_fl[i] & F_FIX)));
    if (ok) { b_way(x + DX[d], y + DY[d], x + DX[d], y + DY[d], to, R_PLATE); b_lift(x, y, to, z, d, d); if (sign) b_beside(x, y, z, (d + 2) & 3, sign); ok = schiff_foot(x + DX[d], y + DY[d], to); }
    b_end();
    return ok;
}
static bool schiff_climb(int x0, int x1, int low, int up, bool lift)          /* some way between two levels, connected at both ends: from one room to the other if that can be, else its ends are dug */
{
    for (int t = 0; t < 5; t++) {
        int a = 0, b = 0, c = 0, d = 0; const unsigned how = t < 2 ? CL_LOW : CL_LOW | CL_HIGH; const bool hoist = t < 4 && lift != (t & 1);
        if (!(hoist ? s_nlift < 5 && b_findshaft(x0, 1, x1, 21, low, up, how, &a, &b, &c, &d) : b_findclimb(x0, 1, x1, 21, low, up, t < 4 ? how : CL_LOW | CL_OPEN, &a, &b, &c, &d))) continue;
        return b_join(a, b, low) && (t < 2 || t > 3 || b_join(c, d, up));
    }
    return false;
}
static bool schiff_down(void)
{
    const int z = GROUND, type = schiff_p.type, y = schiff_p.gs, w = type == SCHIFF_FLANK ? 0 : schiff_beam(y); const bool e = schiff_p.side; bool one, two;
    b_beat("Gaenge", 1, 1);
    one = type == SCHIFF_STERN || type == SCHIFF_DECK ? schiff_stairs(10 - w, y, e, SG_NO1) : schiff_stairs(10 - schiff_p.yh, schiff_p.gy, type == SCHIFF_MAW ? !e : e, SG_NO1);
    if (schiff_p.both) two = schiff_stairs(10 - w, y, !e, SG_NO2);
    else if (type != SCHIFF_FLANK) two = schiff_hoist(10 - w, y, 1, type == SCHIFF_MAW ? e : !e, SG_NO2);
    else two = schiff_hoist(schiff_p.c0 - 3, (schiff_p.n0 + schiff_p.n1) / 2 + 3, 0, !e, SG_NONE);
    for (int t = 0; t < 2; t++) if (!(t ? two : one)) {              /* something is in the way there: then wherever there is room */
        if (!schiff_climb(1, 21, schiff_p.fl[0], z, t && !schiff_p.both)) { if (t && one) continue; FAIL("kein Weg hinunter"); }
        if (t) two = true; else one = true;
    }
    return true;
}
/* ---------------------------------------------------------------- the holds. Every plan has a goal: the place where something can be solved */
static unsigned schiff_how(int z) { for (int f = 0; f < schiff_p.nfl; f++) if (z == schiff_p.fl[f] && schiff_p.tile[f]) return 0; return R_PLATE; }
static void schiff_mark(int f, int x, int y, int z, int d) { const int i = b_abs(x, y, z); b_keep(x, y, z); schiff_p.goal[f] = (SchiffGoal){ cx(i), cy(i), z, dirof(0, d), true, false }; }
static int schiff_belly(int hl, int hs, int k, int z, int point)               /* a hall with the outline of a hull, its long axis along x */
{
    int r = 0; const int h = schiff_high(11 - hl, k - hs, 11 + hl, k + hs, z);
    for (int x = 11 - hl; x <= 11 + hl; x++) { const int e = hl - abs(x - 11), t = e < point ? point - e : 0, q = b_room(x, k - hs + t, x, k + hs - t, z, h, schiff_how(z) | (r ? R_ADD : 0)); if (!r) r = q; }
    return r;
}
static void schiff_hold(int f, int k)                               /* cargo in rows; or pillars; or benches for those who rowed */
{
    const int size = want.size, z = schiff_p.fl[f], look = schiff_p.look[f], hl = b_by(5, 7, 8, size), hs = b_by(3, 4, 4 - schiff_p.two, size);
    b_beat("Laderaum", 3, 1); b_use(schiff_belly(hl, hs, k, z, 2), T_GUARD); const int h = b_open(11, k, z + 1) ? 2 : 1;
    schiff_mark(f, 11 + hl, k, z, 1); b_keep(10 + hl, k, z);
    b_sym(SYM_X);
    if (look == 0) for (int x = 13 - hl; x < 11; x += 3) { b_fill(x, k - 2, x, k - hs + 2, z, z); b_fill(x, k - hs + 2, x, k - 2, z, z); b_fill(x, k + 2, x, k + hs - 2, z, z); b_fill(x, k + hs - 2, x, k + 2, z, z); }
    else if (look == 1) for (int x = 13 - hl; x < 12; x += 3) { b_put(x, k - hs + 1 + (hs > 3), z, h, P_PIPE); b_put(x, k + hs - 1 - (hs > 3), z, h, P_PIPE); }
    else for (int x = 13 - hl; x < 11; x += 2) { b_put(x, k - 2, z, 1, P_STATUE); b_put(x, k + 2, z, 1, P_STATUE); }
    b_sym(SYM_NONE);
}
static void schiff_bilge(int f, int k)                              /* the bilge: two long basins, the keel is a dam between them; dry, there are bones in them */
{
    const int size = want.size, z = schiff_p.fl[f], hl = b_by(5, 7, 8, size), hs = b_by(3, 4, 4 - schiff_p.two, size), wet = schiff_p.pond ? 0 : want.water, a = 13 - hl, e = 9 + hl;
    b_beat("Bilge", 3, 1); b_use(schiff_belly(hl, hs, k, z, 1), T_GUARD);
    schiff_mark(f, 11 + hl, k, z, 1); b_keep(10 + hl, k, z);
    for (int s = 0; s < 2; s++) {
        const int y0 = s ? k + 1 : k - hs + 1, y1 = s ? k + hs - 1 : k - 1, row = s ? k + 1 : k - 1;
        if (wet) { b_use(b_pool(a, y0, e, y1, z, 2 * wet), T_POOL); b_poolsteps(s ? e + 1 : a - 1, row, z, s ? 1 : 3); }
        else { b_beat("Nester", 3, 1); b_use(b_room(a, y0, e, y1, z - 1, 1, R_PLATE), schiff_p.look[f] ? T_GRAVES : T_NEST); b_clear(a, y0, e, y1, z, z); b_stairs(s ? e - 1 : a + 1, row, z - 1, s ? 1 : 3, 1); }
    }
}
static void schiff_cell(int x, int y, int w, int h, int z, int ax, int ay, int d, int n)     /* a cabin and the frame of its door */
{
    b_use(b_room(x, y, x + w - 1, y + h - 1, z, 1, schiff_how(z)), n % 3 == 1 ? T_STORE : T_NEST); b_arch(ax, ay, z, d);
}
static bool schiff_middle(int f) { return want.size == 2 || schiff_p.look[f] == 2 || (schiff_p.crack && !f); }           /* the captain lives in the middle: then left and right are alike, else fore and aft */
static bool schiff_cross(int c) { return c && schiff_p.turn[c - 1] != (schiff_p.plan[c - 1] == SCHIFF_CABINS && !schiff_middle(c - 1)); }          /* c: 0 the belly, then the holds: their halves lie north and south of row 11, not left and right of column 11 */
static void schiff_cabins(int f, int k)                             /* a passage like a backbone, cabins on both sides like ribs, the captain's at its end; in a large ship in its middle */
{
    const int z = schiff_p.fl[f], look = schiff_p.look[f], hl = b_by(6, 8, 9, want.size), xl = 11 - hl, xr = 11 + hl, e = xr - 2; int n = schiff_rn(3), r;
    k = schiff_lim(k, 5, 17);
    if (schiff_middle(f)) {
        const int g = 1 + (want.size > 0);
        b_beat("Wachstube", 4, 1); r = b_room(11 - g, k - 2, 11 + g, k + 2, z, schiff_high(11 - g, k - 2, 11 + g, k + 2, z), schiff_how(z)); b_use(r, T_GUARD); schiff_mark(f, 11, k - 2, z, 0);
        b_beat("Kojen", 2, 2); b_sym(SYM_X); b_use(b_way(xl, k, 9 - g, k, z, schiff_how(z)), T_WAY); b_arch(10 - g, k, z, 3); b_beside(10 - g, k, z, 3, SG_MONSTER);
        for (int x = xl, q = 0; x + 1 < 10 - g; x += 3, n++, q++) { const int deep = 2 + (look == 0 && q); schiff_cell(x, k - 1 - deep, 2, deep, z, x, k - 1, 0, n); schiff_cell(x, k + 2, 2, deep, z, x + 1, k + 1, 2, n + 1); }
        b_sym(SYM_NONE); return;
    }
    k = 11; b_beat("Kojen", 2, 2); b_use(b_way(xl, k, e - 2, k, z, schiff_how(z)), T_WAY);
    for (int x = xl + (hl & 1), q = 0; x + 1 <= e - 2; x += 3, n++, q++) {
        const int deep = 2 + (look == 1 && q > 0 && x + 4 < e);     /* the longest ribs in the middle */
        schiff_cell(x, k - 1 - deep, 2, deep, z, x, k - 1, 0, n); schiff_cell(x, k + 2, 2, deep, z, x + 1, k + 1, 2, n + 1);
    }
    b_beat("Wachstube", 4, 1); r = b_room(e, k - 2, xr, k + 2, z, schiff_high(e, k - 2, xr, k + 2, z), schiff_how(z)); b_use(r, T_GUARD); b_arch(e - 1, k, z, 1); b_beside(e - 1, k, z, 1, SG_MONSTER);
    schiff_mark(f, e + 1, k - 2, z, 0);
}
static void schiff_bladders(int f, int k)                           /* four round chambers round a crossing */
{
    const int size = want.size, z = schiff_p.fl[f], q = size ? 4 : 3, ox = b_by(4, 5, 6, size), oy = b_by(4, 4, 5, size), look = schiff_p.look[f], pick = schiff_rn(4); static const int USE[4] = { T_NEST, T_STORE, T_GRAVES, T_NEST };
    k = schiff_lim(k, oy + 4, 18 - oy);
    b_beat("Kojen", 2, 2); b_use(b_room(10, k - 1, 12, k + 1, z, 1, schiff_how(z)), T_NONE); if (look) b_put(11, k, z, 1, P_STATUE);
    if (look < 2) { b_beat("Gaenge", 1, 1); b_way(11 - ox, k, 9, k, z, schiff_how(z)); b_way(13, k, 11 + ox, k, z, schiff_how(z)); }
    for (int c = 0; c < 4; c++) {
        const int x = c & 1 ? 11 + ox : 11 - ox, y = c & 2 ? k + oy : k - oy, x0 = x - 1 - (q > 3 && !(c & 1)), y0 = y - 1 - (q > 3 && !(c & 2)), x1 = x0 + q - 1, y1 = y0 + q - 1;
        b_beat(c == pick ? "Wachstube" : "Kojen", c == pick ? 4 : 2, c == pick ? 1 : 2);
        const int r = b_room(x0, y0, x1, y1, z, schiff_high(x0, y0, x1, y1, z), schiff_how(z) | (q > 3 ? R_ROUND : 0)); b_use(r, c == pick ? T_GUARD : USE[(c + look) & 3]);
        if (c == pick) schiff_mark(f, x, c & 2 ? y1 : y0, z, c & 2 ? 2 : 0);
        b_beat("Gaenge", 1, 1);
        if (look < 2) { b_way(x, k, x, c & 2 ? y0 - 2 : y1 + 2, z, schiff_how(z)); b_arch(x, c & 2 ? y0 - 1 : y1 + 1, z, c & 2 ? 2 : 0); }
        else { b_way(c & 1 ? 12 : 10, k + (c & 2 ? 2 : -2), c & 1 ? x0 - 2 : x1 + 2, y, z, schiff_how(z)); b_arch(c & 1 ? x0 - 1 : x1 + 1, y, z, c & 1 ? 1 : 3); }
    }
}
static void schiff_pen(int f, int k)                                /* a pen of light with something in it, wings with cabins to both sides */
{
    const int z = schiff_p.fl[f], hl = b_by(7, 8, 9, want.size), xl = 11 - hl, look = schiff_p.look[f], g = 2 + (want.size > 0), w = 9 - g - xl > 3 ? 3 : 2;
    k = schiff_lim(k, g + 2, 20 - g);
    b_beat("Wachstube", 4, 1); b_use(b_room(11 - g, k - g, 11 + g, k + g, z, schiff_high(11 - g, k - g, 11 + g, k + g, z), schiff_how(z) | (g > 2 ? R_ROUND : 0)), T_GUARD);
    schiff_mark(f, 11, k - g, z, 0);
    b_put(11, k, z, 1, P_STATUE); for (int y = k - (g > 2); y <= k + (g > 2); y++) for (int x = 10; x < 13; x++) if (x != 11 || y != k) b_put(x, y, z, 1, P_FIELD);
    b_beat("Kojen", 2, 2);
    b_sym(SYM_X); b_use(b_way(xl, k, 9 - g, k, z, schiff_how(z)), T_WAY); b_arch(10 - g, k, z, 3); b_beside(10 - g, k, z, 3, SG_MONSTER);
    if (look != 1) schiff_cell(xl, k - 3, w, 2, z, xl + 1, k - 1, 0, 1);
    if (look != 2) schiff_cell(xl, k + 2, w, 2, z, xl, k + 1, 2, 2);
    b_sym(SYM_NONE);
}
static void schiff_draw(int f, int plan, int k)
{
    const int hs = b_by(3, 4, 4, want.size), q = schiff_lim(k, hs + 2, 20 - hs);
    switch (plan) {
    case SCHIFF_HOLD: schiff_hold(f, q); break;
    case SCHIFF_BILGE: schiff_bilge(f, q); break;
    case SCHIFF_CABINS: schiff_cabins(f, k); break;
    case SCHIFF_BLADDERS: schiff_bladders(f, k); break;
    default: schiff_pen(f, k);
    }
}
static bool schiff_floor(int f)
{
    const int plan = schiff_p.plan[f]; bool ok = true;
    b_site(0, 0, MW, MW, schiff_p.turn[f], schiff_p.flip[f]);
    if (schiff_p.two && !(schiff_p.crack && !f) && plan != SCHIFF_BLADDERS) {      /* few levels in a large ship: two plans side by side on each */
        static const int OTHER[5][2] = { { SCHIFF_CABINS, SCHIFF_CABINS }, { SCHIFF_PEN, SCHIFF_HOLD }, { 0, 0 }, { SCHIFF_CABINS, SCHIFF_CABINS }, { SCHIFF_CABINS, SCHIFF_CABINS } };
        const bool south = schiff_p.row[f] > 10; const int k = south ? 16 : 6, o = OTHER[plan][schiff_p.look[f] & 1];
        schiff_draw(f, o, 22 - k); const int x = 11, y = o == SCHIFF_HOLD ? 22 - k + (south ? 3 : -3) : 22 - k + (south ? 2 + (o == SCHIFF_PEN) : -2 - (o == SCHIFF_PEN));
        schiff_draw(f, plan, k); const int i = b_abs(x, y, schiff_p.fl[f]); b_end();
        ok = b_join(cx(i), cy(i), schiff_p.fl[f]);
        return ok;
    }
    schiff_draw(f, plan, schiff_p.row[f]);
    b_end();
    return ok;
}
static bool schiff_ways(int f)                                      /* two ways from hold f up to the one above, as far from each other as they can be */
{
    const int z = schiff_p.fl[f], up = schiff_p.fl[f - 1], west = schiff_rn(2); const bool lift = schiff_pct(30);
    b_beat("Gaenge", 1, 1);
    const bool a = schiff_climb(west ? 1 : 12, west ? 10 : 21, z, up, lift), b = schiff_climb(west ? 12 : 1, west ? 21 : 10, z, up, !lift);
    if (!a && !b && !schiff_climb(1, 21, z, up, lift)) FAIL("kein Weg in die Tiefe");
    return true;
}
static int schiff_wall[400], schiff_nwall;                          /* the rock round everything that lies behind a lock: nobody digs there while the rest of the ship is built */
static void schiff_guard(bool on)
{
    if (!on) { for (int k = 0; k < schiff_nwall; k++) s_fl[schiff_wall[k]] &= (uint8_t)~F_FIX; schiff_nwall = 0; return; }
    schiff_nwall = 0;
    for (int i = GROUND * AREA; i < (GROUND + 1) * AREA; i++) {
        bool by = false; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); by |= j >= 0 && !hard(j) && (s_fl[j] & F_SHUT); }
        by |= s_sg[i] == SG_EXIT || s_sg[i] == SG_LOCK;
        if (by && hard(i) && !(s_fl[i] & F_FIX) && schiff_nwall < 400) { s_fl[i] |= F_FIX; schiff_wall[schiff_nwall++] = i; }
    }
}
static bool schiff_lift(void)                                       /* from the deepest hold straight into the heart, in one of its corners */
{
    if (!schiff_p.below) return true;
    const int z = GROUND, hw = schiff_p.hw, hd = schiff_p.hd, first = schiff_rn(2); int fx = 0, fy = 0, fz = 0;
    schiff_heartsite();
    b_beat("Gaenge", 1, 1);
    for (int f = schiff_p.nfl - 1; f >= 0 && !fz; f--) for (int t = 0; t < 8 && !fz; t++) {
        const int to = schiff_p.fl[f], x = (t >> 2) ^ first ? 2 * hw : 0, y = hd, d = t & 3, fxl = x + DX[d], fyl = y + DY[d], i = b_abs(fxl, fyl, to); bool ok = rock(0, x, y, to - 1) && i >= 0;
        for (int l = to; l <= z && ok; l++) { ok = rock(0, x, y, l); for (int e = 0; e < 4 && ok; e++) if (!(l == to && e == d) && !(l == z && !e)) ok = rock(0, x + DX[e], y + DY[e], l); }
        if (!ok || !(diggable(0, fxl, fyl, to) || (airy(i) && stands(i) && !(s_fl[i] & F_FIX))) || !panels(b_abs(x, y, to), dirof(0, d), -1) || !panels(b_abs(x, y, z), dirof(0, 0), -1)) continue;
        b_way(fxl, fyl, fxl, fyl, to, R_PLATE); b_lift(x, y, to, z, d, 0); fx = cx(i); fy = cy(i); fz = to;
    }
    b_end();
    if (!fz || !b_join(fx, fy, fz)) FAIL("kein Aufzug ins Herz");
    return true;
}

/* ---------------------------------------------------------------- chambers, in the coordinates of a free rectangle: rows 0 .. h-1, the opening in row h, column o */
static void schiff_chamber(int w, int h, int o, int z, int role, int s)
{
    const int high = schiff_high(0, 0, w - 1, h - 1, z), look = schiff_rn(3); const bool round = w > 4 && h > 3 && o > 0 && o < w - 1 && schiff_pct(50), crate = !(schiff_p.crack && z == GROUND) && want.puzzles;
    const int r = b_room(0, 0, w - 1, h - 1, z, high, schiff_how(z) | (round ? R_ROUND : 0));
    b_use(r, role == SCHIFF_SEAL ? T_GUARD : role == SCHIFF_STORE ? T_STORE : role == SCHIFF_PEACE ? T_REST : look && w > 4 && h > 3 ? T_GRAVES : T_NEST);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    if (role == SCHIFF_SEAL) { b_keep(w / 2, 0, z); schiff_solve(s, w / 2, 0, z, 0); }
    if (w >= 5 && h >= 3) {
        if (look == 0) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h > 4) { b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); } }
        else if (look == 1 && role != SCHIFF_SEAL) b_fill(2, 1, w - 3, h > 3 ? h - 3 : 1, z, z);
        else if (crate && s_ncrate < 14) { b_crate(1, 1, z); b_crate(w - 2, 1, z); }
    }
}
static void schiff_comb(int o, int h, int z)                        /* a backbone with ribs: a passage of narrow bunks, alternately to the left and right; a free strip 3 cells wide, the opening in column o */
{
    const int r = b_way(o, h - 1, o, 0, z, schiff_how(z)); b_use(r, T_CELLS);
    for (int y = 0; y < h - 1; y += 2) { const int x = o != 1 ? 1 : y & 2 ? 2 : 0; b_way(x, y, x == 1 && y & 2 ? 2 - o : x, y, z, schiff_how(z) | R_ADD); }
}
static void schiff_block(int o, int z, int n)                       /* four cabins and the passage between them; a free rectangle of 7 x 6 */
{
    const int r = b_way(o, 5, 3, 5, z, schiff_how(z)); b_way(3, 4, 3, 0, z, schiff_how(z) | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 4; q++) { const int x = q & 1 ? 5 : 0, y = q & 2 ? 3 : 0; b_use(b_room(x, y, x + 1, y + 1, z, 1, schiff_how(z)), (q + n) % 3 == 1 ? T_STORE : T_NEST); b_arch(q & 1 ? 4 : 2, y, z, q & 1 ? 1 : 3); }
}
static void schiff_pair(int o, int z, int n)                        /* two cabins on one side of a passage; a free rectangle of 4 x 6 */
{
    const bool m = o > 1; const int c = m ? 3 : 0, r = b_way(o, 5, c, 5, z, R_PLATE); b_way(c, 4, c, 0, z, R_PLATE | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 2; q++) { const int y = 3 * q; b_use(b_room(m ? 0 : 2, y, m ? 1 : 3, y + 1, z, 1, R_PLATE), (q + n) & 1 ? T_STORE : T_NEST); b_arch(m ? 2 : 1, y, z, 1); }
}
static void schiff_lane(int w, int h, int z, int s)                 /* a crate that has to be pushed onto a switch at the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, schiff_how(z)); b_way(0, 1, 0, 0, z, schiff_how(z)); b_crates(s, 0, 0, z, 1, w - 2); b_sign(0, -1, z, SG_PUSH); b_use(r, T_NEST); schiff_p.lane = true;
}
static bool schiff_side(int z, int s, bool lane)                    /* a chamber of its own for lock s somewhere on this level */
{
    static const int W[5] = { 5, 5, 4, 4, 3 }, H[5] = { 4, 3, 4, 3, 2 }; Spot q;
    for (int k = 0; k < 5 - lane; k++) if (b_spot(1, 1, 21, 21, z, W[k], H[k], &q)) {
        if (lane) { bool ok = true; for (int y = q.y0 - 1; y <= q.y1 + 1; y++) for (int x = q.x0 - 1; x <= q.x1 + 1; x++) ok = ok && b_solid(x, y, z - 1); if (!ok) continue; }
        const int o = b_spotsite(&q); b_beat("Wachstube", 4, 1); b_arch(o, H[k], z, 0); b_beside(o, H[k], z, 0, lane ? SG_PUSH : SG_MONSTER);
        if (lane) schiff_lane(W[k], H[k], z, schiff_p.seal[s]); else schiff_chamber(W[k], H[k], o, z, SCHIFF_SEAL, s);
        b_end(); return true;
    }
    return false;
}
static bool schiff_solutions(void)                                  /* which wing opens what */
{
    for (int s = 0; s < schiff_p.last; s++) {
        const int a = schiff_p.at[s]; SchiffGoal *g = a >= 0 && schiff_p.goal[a].set ? &schiff_p.goal[a] : NULL; const int z = g ? g->z : schiff_p.fl[schiff_p.nfl - 1];
        const bool press = schiff_p.what[s] != LK_KEY && schiff_p.what[s] != LK_FLOOR;
        if (a < 4 && want.puzzles && press && !schiff_p.lane && schiff_side(z, s, true)) continue;
        if (g && !g->used) { g->used = true; schiff_solve(s, g->x, g->y, z, g->d); continue; }
        if (!schiff_side(z, s, false)) FAIL("kein Platz fuer eine Loesung");
    }
    return true;
}
static bool schiff_hidden(void)                                     /* the paymaster's hold: a crate on a switch opens it */
{
    const int z = schiff_p.fl[schiff_p.nfl > 1]; Spot s, c; int dx = 0, dy = 0; bool ok = false;
    for (int t = 0; t < 6 && !ok; t++) {
        if (!b_spot(1, 1, 21, 21, z, 1, 4, &s)) break;
        dx = DX[s.d]; dy = DY[s.d]; ok = true; for (int k = 1; k < 5; k++) ok = ok && b_solid(s.x + k * dx, s.y + k * dy, z - 1);
    }
    if (!ok) FAIL("kein Platz fuer eine Kistenbahn");
    b_way(s.x, s.y, s.x + 4 * dx, s.y + 4 * dy, z, R_PLATE); for (int k = 0; k < 5; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) FAIL("kein Platz fuer ein Kistenraetsel");
    const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l); b_beside(o, 2, z, 0, SG_STORE);
    b_beat("Lager", 1, 2); b_use(b_room(0, 0, 2, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, 2, 2, z); b_end();
    b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); schiff_p.lane = true;
    return true;
}
static bool schiff_link(int z, bool any)                            /* a short passage, straight or with one corner, between two rooms; not from passage to passage unless nothing else is left: that would be a maze */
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
static struct { bool known; int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; } schiff_rock[5];
static int schiff_count(int s[MW + 1][MW + 1], int x, int y, int w, int h) { return s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x]; }
static bool schiff_free(int c, int z, int w, int h, bool pair, Spot *out)        /* pair: with its mirror image, on a hold that lies across the map the other way round */
{
    const bool cross = schiff_cross(c);
    int (*rk)[MW + 1] = schiff_rock[c].rk, (*dg)[MW + 1] = schiff_rock[c].dg; bool any = false;
    if (!schiff_rock[c].known) {
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + rock(0, x, y, z); dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + diggable(0, x, y, z); }
        schiff_rock[c].known = true;
    }
    for (int turn = 0; turn < 2 && !any; turn++) {
        const int a = turn ? h : w, b = turn ? w : h, last = pair && !cross ? 11 - a : 22 - a;
        for (int y = 1; y + b < (pair && cross ? 12 : MW) && !any; y++) for (int x = 1; x <= last && !any; x++)
            any = schiff_count(dg, x, y, a, b) == a * b && schiff_count(rk, x - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2) && (!pair || (schiff_count(dg, cross ? x : MW - x - a, cross ? MW - y - b : y, a, b) == a * b && schiff_count(rk, (cross ? x : MW - x - a) - 1, (cross ? MW - y - b : y) - 1, a + 2, b + 2) == (a + 2) * (b + 2)));
    }
    return any && b_spot(1, 1, 21, 21, z, w, h, out);
}
static void schiff_fill(int share, int aim, int more)               /* side rooms until the map has its size, in pairs as long as there is room for pairs: chambers where there are too many passages, bunks and passages where there are too few */
{
    static const int W[9] = { 8, 7, 6, 5, 5, 4, 4, 3, 3 }, H[9] = { 5, 4, 4, 4, 3, 4, 3, 3, 2 }; int lo, hi, no = 0; b_range(&lo, &hi);
    static bool full[2][5][16]; memset(full, 0, sizeof full); for (int c = 0; c < 5; c++) schiff_rock[c].known = false;
    const int goal = lo + more + (hi - lo) * share / 100, nz = schiff_p.nfl + 1; int combs = b_by(4, 6, 10, want.gear) + 2 * want.size + 4 * (want.size == 2 && !schiff_p.deck), high = 2, links[5] = { 0 };
    for (int f = 0; f < schiff_p.nfl; f++) links[f + 1] = (want.size == 2 ? 5 : 3) + 3 * !schiff_p.deck;
    int cells = b_cells(), thin = b_narrow();
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        const int c = k % nz, z = c ? schiff_p.fl[c - 1] : GROUND, room = hi + more - 40 - cells; bool ok = false; Spot s;
        if ((cells >= goal && thin >= aim) || room < 0) break;
        for (int turn = 0; turn < 4 && !ok; turn++) {
            const bool one = turn > 1; bool *f_ = full[one][c];
            if (one && c == 0 && cells > lo && thin > 30) continue;
            if (!one) b_sym(schiff_cross(c) ? SYM_Y : SYM_X);
            if ((thin < aim + 2) == !(turn & 1)) {
                if (room > 40 * (2 - one) && !f_[9] && !(f_[9] = !schiff_free(c, z, 7, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Kojen", 2, 2); b_arch(o, 6, z, 0); schiff_block(o, z, k); b_end(); ok = true; }
                if (!ok && room > 20 * (2 - one) && !f_[10] && !(f_[10] = !schiff_free(c, z, 4, 6, !one, &s))) { const int o = b_spotsite(&s); b_beat("Kojen", 2, 2); b_arch(o, 6, z, 0); schiff_pair(o, z, k); b_end(); ok = true; }
                if (one && c && links[c] > 0 && (k & 4 || combs < 1) && schiff_link(z, false)) { links[c]--; ok = true; continue; }
                if (!ok && combs > 0 && (c || high > 0)) for (int h = 7; h > 3 && !ok; h--) if (!f_[8 + h] && !(f_[8 + h] = !schiff_free(c, z, 3, h, !one, &s))) {
                    const int o = b_spotsite(&s); b_beat("Kojen", 2, 2); b_arch(o, h, z, 0); schiff_comb(o, h, z); ok = true; combs -= 2 - one; high -= !c; b_end();
                }
            } else if (thin >= (cells < lo + 20 ? 30 : 32)) for (int f = want.size == 2 ? 0 : 2 + schiff_rn(3); f < 9 && !ok; f++) {
                if (f_[f] || (2 - one) * W[f] * H[f] > room + 20 || (f_[f] = !schiff_free(c, z, W[f], H[f], !one, &s))) continue;
                const int role = k & 1 ? SCHIFF_NEST : schiff_pct(60) ? SCHIFF_STORE : SCHIFF_PEACE, o = b_spotsite(&s);
                b_beat(role == SCHIFF_NEST ? "Nester" : "Lager", role == SCHIFF_NEST ? 3 : 1, role == SCHIFF_NEST ? 1 : 2);
                if (s_ndoor < 9 && cells > 45 * (s_ndoor + 2) && schiff_pct(50)) b_door(o, H[f], z, 0); else b_arch(o, H[f], z, 0);
                if (role == SCHIFF_STORE) b_sign(o - 1, H[f], z, SG_STORE);
                schiff_chamber(W[f], H[f], o, z, role, 0); b_end(); ok = true;
            }
            b_sym(SYM_NONE);
        }
        b_sym(SYM_NONE);
        if (!ok && c && thin < 34 && links[c] > 0 && no >= nz && schiff_link(z, true)) { links[c]--; ok = true; }
        if (ok) { cells = b_cells(); thin = b_narrow(); for (int f = 0; f < 5; f++) schiff_rock[f].known = false; for (int q = cells < lo ? 0 : 9; q < 16; q++) full[0][c][q] = full[1][c][q] = false; }
        no = ok ? 0 : no + 1;
    }
}

/* ---------------------------------------------------------------- what stands in the belly */
static void schiff_bone(int q, int p, int l) { if (schiff_p.type == SCHIFF_FLANK) b_fill(q, p, q, p, l, l); else b_fill(p, q, p, q, l, l); }     /* q along the ship, p across it */
static void schiff_ribs(void)
{
    const bool fk = schiff_p.type == SCHIFF_FLANK, shut = schiff_p.roof == SCHIFF_CLOSED, wreck = schiff_p.roof == SCHIFF_WRECK; const int z = GROUND, q0 = fk ? schiff_p.c0 + 1 : schiff_p.n0 + 1, q1 = fk ? 11 : schiff_p.n1 - schiff_p.deck, mid = fk ? (schiff_p.n0 + schiff_p.n1 + 1) / 2 : 11;
    int s0 = 99, s1 = 0;
    if (fk) b_sym(SYM_X);
    for (int q = q0; q <= q1; q++) {
        if (!schiff_ribrow(q) || (fk && q > 9)) continue;
        int lo = 0, hi = 0, high = 15; for (int p = 1; p < 22; p++) if (fk ? schiff_in(q, p, 1) : schiff_in(p, q, 1)) { if (!lo) lo = p; hi = p; }
        if (schiff_p.deck && q > schiff_p.n1 - 4 && hi - lo < 9) continue;           /* the stairs need the room */
        if (wreck) { const int m = schiff_rn(5); if (m > 1) high = 10 + m; }          /* here and there one still spans the belly */
        for (int e = 0; e < 2; e++) {                               /* a rib whose foot is in the way of something begins higher up in the hull */
            const int p = e ? hi : lo, o = e ? -1 : 1, c = fk ? b_abs(q, p, z) : b_abs(p, q, z); if (!airy(c)) continue;
            const bool foot = !(s_fl[c] & (F_KEEP | F_FIX | F_TAKEN)) && !(C1[c] & (C_AUX | C_WATER)) && stands(c) && !(hi - lo < 9 && schiff_p.pond && !fk && schiff_p.type != SCHIFF_MAW);
            if (!foot && schiff_p.top < 13) continue;
            static const int IN[5][2] = { { 0, 0 }, { 0, 0 }, { 0, 1 }, { 1, 2 }, { 2, 3 } };          /* how far it leans in on every level */
            for (int l = foot ? z : 13; l <= high; l++) for (int m = IN[l - z][0]; m <= IN[l - z][1]; m++) schiff_bone(q, p + m * o, l);
            if (!shut && high > 14) { for (int m = p + 3 * o; o > 0 ? m <= mid : m >= mid; m += o) schiff_bone(q, m, 15); if (q < s0) s0 = q; if (q > s1) s1 = q; }
        }
    }
    b_sym(SYM_NONE);
    if (fk) s1 = 22 - s0;
    if (!wreck && !shut && s1 > s0) { if (fk) b_fill(s0, mid, s1, mid, 16, 16); else b_fill(11, s0, 11, s1, 16, 16); }          /* the backbone */
}
static void schiff_basins(void)                                     /* water along the keel, or in the hollow before the ship */
{
    if (!schiff_p.pond) return;
    const int z = GROUND, q = schiff_p.pond, a = 12 - schiff_p.yh; b_beat("Bauch", 2, 1); b_sym(SYM_X);
    if (schiff_p.type == SCHIFF_MAW) { b_use(b_pool(a, 3, 8, 5, z, q), T_POOL); b_poolsteps(9, 4, z, 1); }
    else if (schiff_p.type == SCHIFF_FLANK) { const int y0 = schiff_p.n1 + 5, e = schiff_p.high ? 7 : 8; b_use(b_pool(a, y0, e, y0 + (schiff_p.high ? 3 : 2) > 19 ? 19 : y0 + (schiff_p.high ? 3 : 2), z, q), T_POOL); b_poolsteps(e + 1, y0, z, 1); }
    else { const int len = b_by(4, 5, 6, want.size), y1 = schiff_p.gs - 1, y0 = y1 - len + 1 < schiff_p.n0 + 1 ? schiff_p.n0 + 1 : y1 - len + 1; b_use(b_pool(8, y0, 9, y1, z, q), T_POOL); b_poolsteps(9, y0 - 1, z, 0); }
    b_sym(SYM_NONE);
}
static void schiff_masts(void)                                      /* stumps of masts, old cages, whatever stood along the keel */
{
    const int z = GROUND, m = schiff_p.mast, type = schiff_p.type, h = m == 0 ? 1 : 2 + (m == 3 && schiff_p.roof != SCHIFF_CLOSED), what = m == 0 ? P_STATUE : P_PIPE;
    b_sym(SYM_X);
    if (type == SCHIFF_FLANK) { b_put(8, schiff_p.n0 + 2, z, h, what); b_put(8, schiff_p.n1 - 2, z, h, what); if (!schiff_p.pond) for (int y = schiff_p.n1 + 4; y < 21; y += 3) b_put(8 - (m > 1), y, z, 1, P_STATUE); }
    else if (!schiff_p.pond || type == SCHIFF_MAW || schiff_p.W > 5) for (int y = schiff_p.n0 + 2; y <= schiff_p.n1 - (type == SCHIFF_STERN ? 7 : 4); y += 2 + (m > 1)) { const int x = schiff_p.pond && type != SCHIFF_MAW ? 7 : 9 - (m & 1); if (b_stand(x, y, z)) b_put(x, y, z, h, what); }
    if (type == SCHIFF_MAW && !schiff_p.pond) for (int y = 4; y < 8; y += 2 + (m & 1)) b_put(m > 1 ? 5 : 7, y, z, m > 1 ? 2 : 1, m > 1 ? P_PIPE : P_STATUE);
    b_sym(SYM_NONE);
}
static bool schiff_clear(int x, int y, int z)                       /* dry floor all round, and nothing is cut off by what stands there */
{
    const int i = b_abs(x, y, z);
    #define DRY_(a, b) (b_stand(x + (a), y + (b), z) && !(C1[i + (b) * MW + (a)] & C_WATER))
    return !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) && DRY_(0, 0) && DRY_(1, 0) && DRY_(-1, 0) && DRY_(0, 1) && DRY_(0, -1) && ((DRY_(1, 1) && DRY_(-1, -1)) || (DRY_(-1, 1) && DRY_(1, -1)));
    #undef DRY_
}
static void schiff_columns(void)                                    /* four things in rows in one hall: the belly, else a hold; on both sides of the ship alike where that can be */
{
    Figures F; b_figures(&F); if (F.pillars >= 4) return;
    halls();
    for (int go = 0; go < 3; go++) for (int c = 0; c <= schiff_p.nfl; c++) {
        static bool ok[MW][MW]; const bool even = !go; const int z = c ? schiff_p.fl[c - 1] : GROUND; int n = 0, bx = 0, by = 0, bs = 0, bt = 0, size[AREA] = { 0 };
        for (int a = 0; a < AREA; a++) if (s_hall[z * AREA + a] < AREA) size[s_hall[z * AREA + a]]++;
        for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) { const int h = s_hall[z * AREA + y * MW + x]; ok[y][x] = h && h < AREA && !(z == GROUND && ((x > 9 && x < 13) || abs(y - cy(s_startc[0])) < (go < 2 ? 5 : abs(x - 11) < 5 ? 4 : 0))) && size[h] >= 47 && schiff_clear(x, y, z); }
        for (int y = 2; y < 20; y++) for (int x = 2; x < 20; x++) if (ok[y][x]) for (int t = 2; t < 8 && y + t < 21; t++) if (ok[y + t][x]) for (int q = 2; q < (even ? 17 : 8) && x + q < 21; q++)
            if (ok[y][x + q] && ok[y + t][x + q] && (!even || 2 * x + q == 22) && s_hall[z * AREA + y * MW + x] == s_hall[z * AREA + (y + t) * MW + x + q] && lot(&n)) { bx = x; by = y; bs = q; bt = t; }
        if (n) { for (int q = 0; q < 4; q++) b_put(q & 1 ? bx + bs : bx, q & 2 ? by + bt : by, z, 1, P_STATUE); return; }
    }
}
static bool schiff_bare(int i)                                      /* a cell of a way one cell wide beside which there is nothing at all */
{
    if (s_hall[i] || (C1[i] & (C_BLOCK | C_AUX | C_WATER)) || !stands(i) || (s_fl[i] & (F_FIX | F_TAKEN)) || s_lf[i]) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d), k = j < 0 ? -1 : kind(j); if (j >= 0 && ((k > 0) || s_lf[j] || s_sg[j] || (C1[j] & C_PANEL) || (k < 0 && (C1[j] & (C_AUX | C_WATER))) || (s_fl[j] & F_TAKEN))) return false; }
    return true;
}
static void schiff_bones(void)                                      /* no way through the ship is bare for long: bones stand in the walls, always where the next thing to see is farthest */
{
    static int far[AREA], q[AREA]; halls();
    for (int z = 1; z < 14; z++) for (int n = 0; n < 9; n++) {
        const int o = z * AREA; int h = 0, t = 0, best = -1, bd = 0;
        for (int a = 0; a < AREA; a++) { const int i = o + a; far[a] = -1; if (airy(i) && stands(i) && !s_hall[i] && (s_rm[i] || (s_fl[i] & F_FIX)) && !schiff_bare(i)) { far[a] = 0; q[t++] = a; } }
        while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(o + a, d); if (j >= 0 && far[j - o] < 0 && s_rm[j] && schiff_bare(j)) { far[j - o] = far[a] + 1; q[t++] = j - o; } } }
        for (int a = 0; a < AREA; a++) if (far[a] < 0 && s_rm[o + a] && schiff_bare(o + a)) { int k = 0; for (int d = 0; d < 4; d++) { const int j = stepc(o + a, d); k += j >= 0 && schiff_bare(j); } if (k > 1) { far[a] = 9; q[t++] = a; } }          /* a way with nothing in it at all */
        for (int k = t - 1; k >= 0 && best < 0; k--) {
            const int i = o + q[k]; if (far[q[k]] < 3) break;
            for (int e = 0; e < 4 && best < 0; e++) {
                const int d = (e + (int)(i % 3)) & 3, j = stepc(i, d); if (j < 0 || !hard(j) || cx(j) < 1 || cy(j) < 1 || cx(j) > 21 || cy(j) > 21 || !diggable(0, cx(j), cy(j), z)) continue;
                bool ok = true; for (int c = 0; c < 4 && ok; c++) { const int m = stepc(j, c); ok = m == i || (m >= 0 && hard(m)); }
                if (ok) { best = j; bd = i; }
            }
        }
        if (best < 0) {                                             /* walls too thin for that: a sign, if anything */
            for (int k = t - 1; k >= 0 && best < 0 && far[q[k]] > 3; k--) for (int d = 0; d < 4 && best < 0; d++) { const int j = stepc(o + q[k], d); if (j >= 0 && hard(j) && !(s_fl[j] & F_FIX) && !s_sg[j]) best = j; }
            if (best < 0) break;
            b_sign(cx(best), cy(best), z, SG_EYE); continue;
        }
        const int x = cx(best), y = cy(best); const bool sky = z > GROUND && (s_fl[bd] & F_SKY);
        if (sky) b_clear(x, y, x, y, z, 18);
        roomcell(s_rm[bd], best, sky ? R_SKY | R_PLATE : R_PLATE); b_put(x, y, z, 1, P_STATUE);
    }
}
static void schiff_arrive(void)
{
    const int z = GROUND, n1 = schiff_p.n1;
    switch (schiff_p.type) {
    case SCHIFF_MAW: b_start(10, 2, 12, 1, z, 2); break;
    case SCHIFF_DECK: b_start(10, n1 + 2, 12, n1 + 3, 13, 0); break;
    case SCHIFF_FLANK:
        if (schiff_p.high) { b_fill(8, 20, 14, 21, z, 12); b_clear(8, 20, 14, 21, 13, 18); b_beat("Ankunft", 0, 1); b_use(b_room(8, 20, 14, 21, 13, 1, R_SKY | R_PLATE), T_NONE); b_steps(10, 16, 12, 16, z, 2, 2); }
        b_start(10, 20, 12, 21, schiff_p.high ? 13 : z, 0);
        break;
    default: b_start(10, n1 - 2, 12, n1 - 1, z, 0);
    }
}
static bool schiff_build(void)
{
    static const int PAIR[7][2] = { { 4, 7 }, { 4, 19 }, { 4, 3 }, { 4, 6 }, { 10, 7 }, { 18, 3 }, { 4, 17 } };             /* the crew, and what has moved in since */
    schiff_plan();
    int p = schiff_rn(7); if (p == 6 && want.water < 2) p = 0;
    b_family(PAIR[p][0], PAIR[p][1]);
    schiff_hull();
    schiff_shell();
    schiff_walk();
    schiff_way_out();
    schiff_split();
    if (!schiff_galleries()) return false;
    schiff_heart();
    schiff_bow();
    schiff_arrive();
    schiff_basins();
    schiff_masts();
    schiff_ribs();
    schiff_guard(true);
    for (int f = 0; f < schiff_p.nfl; f++) {                        /* a hold and the ways to it; where they do not fit together it is turned and shifted */
        bool ok = false; b_save(0);
        for (int t = 0; t < 4 && !ok; t++) {
            if (t) { b_undo(0); schiff_p.lane = false; schiff_p.turn[f] ^= 1; schiff_p.row[f] = 7 + schiff_rn(9); if (t > 1) schiff_p.flip[f] = !schiff_p.flip[f]; if (!f && schiff_p.crack) { schiff_p.turn[0] = 0; schiff_p.row[0] = 12 + schiff_rn(3); } }
            ok = schiff_floor(f) && (f ? schiff_ways(f) : schiff_down()); ok = ok && !s_bad;
        }
        if (!ok) return false;
    }
    if (schiff_p.crack && !b_join(11, schiff_p.crack, schiff_p.fl[0])) FAIL("der Riss hat keinen Anschluss");
    schiff_guard(false);
    if (!schiff_lift()) return false;
    schiff_guard(true);
    if (!schiff_solutions()) return false;
    if (want.puzzles && !schiff_p.lane && !schiff_hidden()) return false;
    const int share = 15 + schiff_rn(30); int aim = 36, more = 0, lo, hi; b_range(&lo, &hi);
    for (int t = 0; t < 3; t++) {                                   /* what is really reached is less than what has been dug, and some of it is wider than it looks */
        schiff_fill(share, aim, more); if (t > 1) break;
        Figures F; b_figures(&F); if (F.narrow > 31 && F.cells >= lo + 5) break;
        aim = b_narrow() + 34 - F.narrow; more = b_cells() - F.cells; if (aim < 35) aim = 35;
    }
    schiff_guard(false);
    if (schiff_p.drown) { const int q = schiff_rn(2); b_wet(want.water == 1 ? 1 + q : 3); }
    schiff_columns();
    schiff_bones();
    return b_ok();
}
