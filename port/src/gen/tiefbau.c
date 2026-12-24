/* The deep works: a great hall with a floor of glass, and under the glass what was dug there: a shaft through all floors, galleries round it, a cistern or a hall at its bottom.
 * The axis of the place is x = 11, one arrives in the south and looks north, over the glass, at the gate of the exit. The glass lies round 11, k.
 *
 * THE MISSION   one arrives and sees two things at once: the way out, shut, and under the glass before it the deep. What opens the gate lies down there. The way down is part of the picture:
 *               stairs that dive under the glass, and later one stands below, looks up and sees the hall one has come from. Every floor has its walk round the shaft and its own business:
 *               cages, pumps, stores with crates, basins; the last solution lies at the bottom of the shaft, in the light that falls through the glass, or in the control room high above it.
 *               Whoever enters the wing of the first seal opens a cage in the hall: it was shut on the way down and stands open on the way back. A room without eggs before the end.
 * WHAT CHANGES  where one arrives (a works yard before a front with an open portal; a lobby inside; an open yard with a hoist over the glass; a stand high over the hall), the gate (on the axis,
 *               beside it, in a block in the middle of the glass, high on the far wall at the end of a broken footbridge), the figure of the glass (ten of them), the way down (two stairs
 *               along the glass, one broad stair on the axis, stairs and lifts at the side), the front, how deep the shaft goes and what stands at its bottom, the plans of one to three
 *               floors, a gallery with a control room, and which of them holds what. */

enum { TIEFBAU_FRONT, TIEFBAU_LOBBY, TIEFBAU_YARD, TIEFBAU_STAND };                      /* where one arrives */
enum { TIEFBAU_AXIS, TIEFBAU_ASIDE, TIEFBAU_KIOSK, TIEFBAU_HIGH };                       /* where the gate of the exit is */
enum { TIEFBAU_PANE, TIEFBAU_CROSS, TIEFBAU_LOZENGE, TIEFBAU_RING, TIEFBAU_TWO, TIEFBAU_STRIPS, TIEFBAU_BARS, TIEFBAU_CHECKER, TIEFBAU_FOUR, TIEFBAU_PANES };        /* figures of the glass */
enum { TIEFBAU_PLAIN, TIEFBAU_SIDES, TIEFBAU_BROAD };                                    /* the way down */
enum { TIEFBAU_PYLONS, TIEFBAU_PORCH, TIEFBAU_TIERS, TIEFBAU_TOWERS, TIEFBAU_GLAZED, TIEFBAU_TUBES, TIEFBAU_FACES };         /* fronts */
enum { TIEFBAU_CNONE, TIEFBAU_CRING, TIEFBAU_CSIDES, TIEFBAU_CARMS, TIEFBAU_CENDS, TIEFBAU_CIRCUITS };        /* the passages of a floor */
enum { TIEFBAU_CISTERN, TIEFBAU_COLUMNS, TIEFBAU_ENGINES, TIEFBAU_PEN };                 /* the bottom of the shaft */
enum { TIEFBAU_CAGES, TIEFBAU_CRATES, TIEFBAU_PUMPS, TIEFBAU_BASIN, TIEFBAU_DRILL, TIEFBAU_LOOP, TIEFBAU_DUCTS, TIEFBAU_SHELVES, TIEFBAU_CHAMBER, TIEFBAU_KINDS };         /* wings */
enum { TIEFBAU_SEAL, TIEFBAU_STORE, TIEFBAU_NEST, TIEFBAU_PEACE };                       /* what a wing is for */
enum { TIEFBAU_WING, TIEFBAU_HEART, TIEFBAU_CONTROL };                                   /* where a seal is broken */
static struct {
    int form, exit, glass, dive, face, bottom, causeway, court; bool side, crest;       /* side: what stands beside the axis stands in the east */
    int a, b, k;                    /* the shaft: half its width and depth, its middle row */
    bool serve;                     /* a service passage behind the side walls of the hall */
    bool single;                    /* only one of the two stairs beside the glass */
    int hw, h0, h1, hh, top;        /* the hall: half its width, its rows, how high it is; the highest level of the building */
    int f, yw, y1;                  /* the row of the front, half the width of the yard, its last row */
    int nfl, z[3], wb, g[3], way[3];/* the floors; the one where the shaft ends; how wide the walk round it is; their passages */
    int zb; bool sunk, gal, dip;    /* the level of the bottom; one level lower than its floor; a gallery with a control room; a loading pit in the yard */
    bool drown;                     /* few levels, many cells: there is no room for a basin, the lowest floor itself stands under water */
    int lack;                       /* so many levels are still missing: a basin in a wing makes one */
    int pool, pond, least, most;    /* quarters of water at the bottom of the shaft and in the yard; how many levels there have to be and may be */
    int nseal, nin, seal[4], what[4], where[4], at[4], gate[4];     /* the locks, nin of them at the exit; where each is broken, on which floor; gate[s]: the seal that closes the wing where s is broken, -1 = none */
    int cage; bool deepcage, lane, peace, pillars;      /* the lock of the cage, -1 = none; it stands at the bottom of the shaft; a crate has been pushed; there is a place to rest */
    int kinds[TIEFBAU_KINDS], nkind, loops;
    int desk[2], knob[2];           /* where the button of the control room and that at the bottom of the shaft will be */
    int foot[3][2][2], nfoot[3];    /* the lower ends of the ways down on every floor */
} tiefbau_p;

static int tiefbau_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int tiefbau_span(int a, int b) { return b <= a ? a : a + tiefbau_rn(b - a + 1); }
static bool tiefbau_pct(int p) { return !want.safe && b_pct(p); }
static int tiefbau_least(int a, int b) { return a < b ? a : b; }

/* ---------------------------------------------------------------- the plan */
static int tiefbau_used(void)                                       /* how many levels the plan has up to now */
{
    const int f = tiefbau_p.form;
    return 1 + tiefbau_p.nfl + (tiefbau_p.gal || f == TIEFBAU_STAND) + (tiefbau_p.pool > 0) + tiefbau_p.sunk + (tiefbau_p.pond > 0 || tiefbau_p.dip) + 2 * (tiefbau_p.dive == TIEFBAU_BROAD);         /* stairs three wide are two levels themselves */
}
static bool tiefbau_rows(void)                                      /* where everything lies between north and south; false: this does not fit together */
{
    const int size = want.size, form = tiefbau_p.form, ex = tiefbau_p.exit, two = tiefbau_p.nin == 2; int mn = size ? tiefbau_span(2, 3) : 2, ms = size ? tiefbau_span(2, 3) : 2, mx = size ? tiefbau_span(2, 3) : 2;
    if (tiefbau_p.gal || (tiefbau_p.dive == TIEFBAU_SIDES && size)) mx = 3;
    if (form == TIEFBAU_YARD && size) mx = 3;
    if (tiefbau_p.dive == TIEFBAU_BROAD) ms = 8;
    int least = ex == TIEFBAU_KIOSK ? 2 : ex == TIEFBAU_HIGH ? 2 + two : two ? 5 : 3;
    if (form == TIEFBAU_YARD && ex != TIEFBAU_KIOSK && least < 4) least = 4;
    int most = form == TIEFBAU_FRONT ? 14 : form == TIEFBAU_LOBBY ? 17 : form == TIEFBAU_YARD ? 20 : 17, need = mn + ms + 2 * tiefbau_p.b + 1;
    if (tiefbau_p.dive == TIEFBAU_SIDES && need < 9) { ms += 9 - need; need = 9; }
    const int bay = tiefbau_p.dive == TIEFBAU_BROAD ? 10 : 6; if (form == TIEFBAU_YARD && ms < bay) { need += bay - ms; ms = bay; }                        /* room to arrive in */
    if (form == TIEFBAU_STAND && need < 8) { ms += 8 - need; need = 8; }
    if (tiefbau_p.gal && need < 9) { ms += 9 - need; need = 9; }
    if (least + need - 1 > most) return false;
    int room = most - (least + need - 1); if (room > 3) room = 3;
    tiefbau_p.h0 = least + tiefbau_rn(room + 1); tiefbau_p.h1 = tiefbau_p.h0 + need - 1; tiefbau_p.k = tiefbau_p.h0 + mn + tiefbau_p.b; tiefbau_p.hw = tiefbau_p.a + mx;
    if (form == TIEFBAU_STAND || form == TIEFBAU_LOBBY) { const int far = most - tiefbau_p.h1; if (far > 2) { const int more = far - 2; tiefbau_p.h0 += more; tiefbau_p.h1 += more; tiefbau_p.k += more; } }
    tiefbau_p.f = tiefbau_p.h1 + 1; tiefbau_p.y1 = form == TIEFBAU_FRONT ? tiefbau_least(21, tiefbau_p.f + 5 + (size > 0) + tiefbau_rn(2)) : form == TIEFBAU_YARD ? tiefbau_p.h1 : tiefbau_least(21, tiefbau_p.f + 3 + tiefbau_rn(2));
    tiefbau_p.yw = b_by(5, 6, 7, size) + tiefbau_rn(2); if (tiefbau_p.yw < tiefbau_p.hw) tiefbau_p.yw = tiefbau_p.hw;
    return true;
}
static bool tiefbau_plan(void)
{
    memset(&tiefbau_p, 0, sizeof tiefbau_p); tiefbau_p.cage = -1;
    const int size = want.size, lev = want.levels, wet = want.water;
    tiefbau_p.least = b_by(3, 5, 7, lev); tiefbau_p.most = b_by(4, 6, 9, lev);
    tiefbau_p.nseal = b_by(1, 2, 3, want.puzzles); if (tiefbau_p.nseal == 1 && size && tiefbau_pct(size == 2 ? 100 : 50)) tiefbau_p.nseal = 2;
    static const int EXITS[4][5] = { { TIEFBAU_AXIS, TIEFBAU_AXIS, TIEFBAU_ASIDE, TIEFBAU_ASIDE, TIEFBAU_KIOSK }, { TIEFBAU_AXIS, TIEFBAU_ASIDE, TIEFBAU_ASIDE, TIEFBAU_AXIS, TIEFBAU_KIOSK },
        { TIEFBAU_AXIS, TIEFBAU_ASIDE, TIEFBAU_AXIS, TIEFBAU_ASIDE, TIEFBAU_KIOSK }, { TIEFBAU_HIGH, TIEFBAU_HIGH, TIEFBAU_HIGH, TIEFBAU_AXIS, TIEFBAU_ASIDE } };
    static const int DIVES[6] = { TIEFBAU_SIDES, TIEFBAU_SIDES, TIEFBAU_BROAD, TIEFBAU_BROAD, TIEFBAU_BROAD, TIEFBAU_PLAIN };
    for (int t = 0; ; t++) {                                        /* what is seen first; again when it does not fit between north and south */
        if (t == 40) return false;
        if (!(t % 7)) { tiefbau_p.form = tiefbau_rn(!lev && wet && size ? 3 : 4); tiefbau_p.exit = EXITS[tiefbau_p.form][tiefbau_rn(5)]; }
        tiefbau_p.dive = lev == 2 && tiefbau_pct(35) ? TIEFBAU_BROAD : DIVES[tiefbau_rn(6)];
        tiefbau_p.a = size == 2 && !lev ? 3 : size ? tiefbau_span(2, 3) : 2; tiefbau_p.b = size ? tiefbau_span(2, 3) : tiefbau_span(1, 2);
        if (!size && lev == 2 && tiefbau_p.exit == TIEFBAU_KIOSK) tiefbau_p.exit = TIEFBAU_AXIS;        /* the block needs a large shaft */
        if (tiefbau_p.exit == TIEFBAU_KIOSK) tiefbau_p.a = tiefbau_p.b = 3;
        if (tiefbau_p.dive == TIEFBAU_BROAD && tiefbau_p.b < 2) tiefbau_p.b = 2;
        tiefbau_p.nin = tiefbau_p.nseal > 1 && tiefbau_p.exit != TIEFBAU_KIOSK && tiefbau_pct(60) ? 2 : 1;
        tiefbau_p.gal = tiefbau_p.form != TIEFBAU_STAND && (lev == 2 || (lev == 1 && tiefbau_pct(45)) || (!lev && !wet && size < 2 && tiefbau_pct(35)));
        if (tiefbau_p.dive == TIEFBAU_BROAD && !lev && (size || tiefbau_p.form == TIEFBAU_STAND || wet)) tiefbau_p.dive = tiefbau_p.form == TIEFBAU_YARD || tiefbau_pct(70) ? TIEFBAU_SIDES : TIEFBAU_PLAIN;
        if (tiefbau_p.dive == TIEFBAU_BROAD && lev == 1 && wet) { tiefbau_p.gal = false; if (tiefbau_p.form == TIEFBAU_STAND) tiefbau_p.dive = TIEFBAU_SIDES; }
        if (tiefbau_p.dive == TIEFBAU_BROAD && tiefbau_p.form == TIEFBAU_LOBBY) tiefbau_p.dive = TIEFBAU_SIDES;       /* it would push the glass too far away */
        if (tiefbau_rows()) break;
        if (want.safe) return false;
    }
    const int form = tiefbau_p.form; const bool high = tiefbau_p.exit == TIEFBAU_HIGH, up = tiefbau_p.gal || form == TIEFBAU_STAND, yard = form == TIEFBAU_FRONT || (form == TIEFBAU_YARD && tiefbau_p.hw < 8);
    tiefbau_p.side = tiefbau_rn(2); tiefbau_p.crest = tiefbau_pct(50); tiefbau_p.face = tiefbau_rn(TIEFBAU_FACES); tiefbau_p.causeway = tiefbau_rn(3); tiefbau_p.court = tiefbau_rn(4);
    tiefbau_p.glass = tiefbau_p.exit == TIEFBAU_KIOSK ? TIEFBAU_PANE : tiefbau_rn(TIEFBAU_PANES); if (tiefbau_p.b < 2 && tiefbau_p.glass != TIEFBAU_PANE) tiefbau_p.glass = tiefbau_pct(50) ? TIEFBAU_TWO : TIEFBAU_STRIPS;
    tiefbau_p.hh = form == TIEFBAU_YARD ? 3 : form == TIEFBAU_STAND ? 5 : tiefbau_p.gal ? 4 : 3 + tiefbau_rn(2);
    tiefbau_p.top = GROUND + tiefbau_p.hh; if (tiefbau_p.gal && tiefbau_p.top < 15) tiefbau_p.top = 15;
    /* the levels: floors first, then what makes them more */
    tiefbau_p.nfl = lev == 2 ? 3 : lev == 1 ? 2 + (size == 2 || tiefbau_pct(35)) : 1 + (size || !up || tiefbau_pct(50)); if (!lev && size == 2 && !up && !wet) tiefbau_p.nfl = 3;
    if (!lev && tiefbau_p.nfl > 1 && ((up && wet && !size) || tiefbau_p.dive == TIEFBAU_BROAD)) tiefbau_p.nfl = 1;
    if (!lev && size == 2 && wet && !up) { tiefbau_p.drown = true; tiefbau_p.nfl = 3; }
    while (tiefbau_p.nfl > 1 && tiefbau_used() > tiefbau_p.most) tiefbau_p.nfl--;
    tiefbau_p.single = !lev || tiefbau_pct(25);
    const int spare = tiefbau_p.most - tiefbau_used();
    bool below = tiefbau_pct(65) || !yard || form == TIEFBAU_YARD;
    if (wet && spare > 0 && !tiefbau_p.drown) { if (below) tiefbau_p.pool = wet == 1 ? 2 : 4; else tiefbau_p.pond = wet == 1 ? 2 : 4; if (spare > 1 && form == TIEFBAU_FRONT && below && (size == 2 || tiefbau_pct(35))) tiefbau_p.pond = tiefbau_p.pool; }
    /* where the shaft ends */
    tiefbau_p.wb = tiefbau_p.nfl == 1 ? 0 : tiefbau_p.nfl == 2 ? tiefbau_rn(2) : tiefbau_span(1, 2); if (tiefbau_p.nfl > 2 && tiefbau_pct(20)) tiefbau_p.wb--;
    if (tiefbau_p.drown && tiefbau_pct(70)) tiefbau_p.wb = 2;
    for (int i = 0; i < 3; i++) tiefbau_p.z[i] = 8 - 3 * i;
    if (tiefbau_used() < tiefbau_p.least && !tiefbau_p.pool && tiefbau_p.nfl > 1 && !tiefbau_p.wb && tiefbau_p.dive != TIEFBAU_PLAIN) tiefbau_p.wb = 1;
    const bool can = !(tiefbau_p.wb == 0 && tiefbau_p.dive != TIEFBAU_PLAIN) && !tiefbau_p.pool;
    if (can && tiefbau_used() < tiefbau_p.most && (tiefbau_used() < tiefbau_p.least || tiefbau_pct(40))) tiefbau_p.sunk = true;
    if (form == TIEFBAU_FRONT && !tiefbau_p.pond && tiefbau_used() < tiefbau_p.most && (tiefbau_used() < tiefbau_p.least || tiefbau_pct(25))) tiefbau_p.dip = true;
    tiefbau_p.lack = tiefbau_p.least - tiefbau_used(); tiefbau_p.zb = tiefbau_p.z[tiefbau_p.wb] - tiefbau_p.sunk;
    tiefbau_p.bottom = tiefbau_p.pool ? TIEFBAU_CISTERN : tiefbau_p.exit != TIEFBAU_KIOSK && tiefbau_p.a > 1 && tiefbau_p.b > 1 && !tiefbau_p.sunk && (!tiefbau_p.wb || lev == 2) && tiefbau_pct(45) ? TIEFBAU_PEN : tiefbau_span(TIEFBAU_COLUMNS, TIEFBAU_ENGINES);
    int way[5] = { TIEFBAU_CRING, TIEFBAU_CSIDES, TIEFBAU_CARMS, TIEFBAU_CENDS, TIEFBAU_CRING }; if (!want.safe) b_mix(way, 5);
    for (int i = 0; i < 3; i++) { tiefbau_p.way[i] = way[i]; tiefbau_p.g[i] = i == tiefbau_p.wb ? 2 : 1; }
    if (tiefbau_p.wb) tiefbau_p.g[0] = tiefbau_p.dive == TIEFBAU_SIDES ? 2 : 1;
    tiefbau_p.serve = form != TIEFBAU_STAND && tiefbau_p.hw < 7 && tiefbau_pct(50);
    /* the seals: the outermost is one that can be seen through */
    int kind[3] = { LK_KEY, LK_SWITCH, LK_WALL }; if (!want.safe) b_mix(kind, 3);
    for (int s = 0; s < 3; s++) { tiefbau_p.what[s] = kind[s]; tiefbau_p.gate[s] = -1; }
    if (high) tiefbau_p.what[0] = LK_FLOOR; else if (tiefbau_pct(60) || tiefbau_p.what[0] == LK_WALL) { if (tiefbau_p.what[0] != LK_WALL) for (int s = 1; s < 3; s++) if (tiefbau_p.what[s] == LK_WALL) tiefbau_p.what[s] = tiefbau_p.what[0]; tiefbau_p.what[0] = LK_FIELD; }
    if (tiefbau_p.nin == 2 && !high && tiefbau_p.what[0] != LK_FIELD) { for (int s = 1; s < 3; s++) if (tiefbau_p.what[s] == LK_WALL) tiefbau_p.what[s] = tiefbau_p.what[0]; tiefbau_p.what[0] = LK_FIELD; }      /* of two gates the outer one can be seen through */
    if (tiefbau_p.nin == 2 && tiefbau_p.what[1] == LK_WALL) tiefbau_p.what[1] = LK_KEY;
    for (int s = tiefbau_p.nin; s < tiefbau_p.nseal; s++) tiefbau_p.gate[s == tiefbau_p.nin ? tiefbau_rn(tiefbau_p.nin) : s - 1] = s;
    /* where they are broken: the bottom of the shaft, the control room, wings on different floors */
    const int last = tiefbau_p.nfl - 1; const bool heart = tiefbau_p.bottom != TIEFBAU_PEN && tiefbau_pct(size ? 65 : 50), control = tiefbau_p.gal && tiefbau_p.nseal > 1; int floor[3] = { last, last - 1 < 0 ? 0 : last - 1, last - 2 < 0 ? 0 : last - 2 };
    for (int s = 0; s < 3; s++) { tiefbau_p.where[s] = TIEFBAU_WING; tiefbau_p.at[s] = floor[s]; }
    if (tiefbau_p.nseal > 1 && tiefbau_pct(50)) { const int t = tiefbau_p.at[0]; tiefbau_p.at[0] = tiefbau_p.at[1]; tiefbau_p.at[1] = t; }
    int free_ = 0, pick[3]; for (int s = 0; s < tiefbau_p.nseal; s++) if (tiefbau_p.gate[s] < 0 && tiefbau_p.what[s] != LK_KEY) pick[free_++] = s;       /* these may be solved in the open: with a button, without a gate before it */
    if (free_ && (heart || control)) {
        const int s = pick[tiefbau_rn(free_)];
        if (heart && (tiefbau_p.wb == last || tiefbau_p.nseal > 1)) { tiefbau_p.where[s] = TIEFBAU_HEART; tiefbau_p.at[s] = tiefbau_p.wb; if (tiefbau_p.wb != last) for (int q = 0; q < tiefbau_p.nseal; q++) if (q != s) { tiefbau_p.at[q] = last; break; } }
    }
    if (control) for (int s = tiefbau_p.nseal - 1; s >= 0; s--) if (tiefbau_p.where[s] == TIEFBAU_WING && tiefbau_p.gate[s] < 0) {
        int deep = 0; for (int q = 0; q < tiefbau_p.nseal; q++) deep += q != s && tiefbau_p.at[q] == last;
        if (!deep) for (int q = 0; q < tiefbau_p.nseal; q++) if (q != s && tiefbau_p.where[q] == TIEFBAU_WING) { tiefbau_p.at[q] = last; deep = 1; break; }
        if (deep) { tiefbau_p.where[s] = TIEFBAU_CONTROL; break; }
    }
    int kinds[4] = { TIEFBAU_CAGES, TIEFBAU_CRATES, TIEFBAU_PUMPS, TIEFBAU_DRILL }; if (!want.safe) b_mix(kinds, 4);
    if (wet || lev) tiefbau_p.kinds[tiefbau_p.nkind++] = TIEFBAU_BASIN;
    for (int i = 0; i < 4; i++) tiefbau_p.kinds[tiefbau_p.nkind++] = kinds[i];
    return true;
}

/* ---------------------------------------------------------------- the glass */
static bool tiefbau_pane(int x, int y)                              /* is there glass at this place of the hall? */
{
    const int a = tiefbau_p.a, b = tiefbau_p.b, dx = abs(x - 11), dy = abs(y - tiefbau_p.k); if (dx > a || dy > b) return false;
    switch (tiefbau_p.glass) {
    case TIEFBAU_CROSS: return dx <= a / 2 || dy <= b / 2;
    case TIEFBAU_LOZENGE: return dx + dy <= (a > b ? a : b);
    case TIEFBAU_RING: return dx > a - 2 + (a < 3) || dy > b - 2 + (b < 3);
    case TIEFBAU_TWO: return dx > 0;
    case TIEFBAU_STRIPS: return !(dx & 1);
    case TIEFBAU_BARS: return !(dy & 1);
    case TIEFBAU_CHECKER: return !((dx + dy) & 1);
    case TIEFBAU_FOUR: return dx && dy;
    default: return true;
    }
}
static void tiefbau_shaft(void)                                     /* open from the bottom to the glass; draws the glass. After all rooms round it */
{
    const int a = tiefbau_p.a, b = tiefbau_p.b, k = tiefbau_p.k;
    b_clear(11 - a, k - b, 11 + a, k + b, tiefbau_p.zb + 1, GROUND - 1);
    for (int f = 0; f < tiefbau_p.wb; f++) for (int y = k - b; y <= k + b; y++) for (int x = 11 - a; x <= 11 + a; x++) b_keep(x, y, tiefbau_p.z[f]);
    if (tiefbau_p.wb > 0 && tiefbau_p.dive == TIEFBAU_BROAD) b_floor(11 - a, k + b, 11 + a, k + b, tiefbau_p.z[0]);        /* where the broad stairs arrive */
    for (int y = k - b; y <= k + b; y++) for (int x = 11 - a; x <= 11 + a; x++) {
        if (!tiefbau_pane(x, y)) { b_fill(x, y, x, y, GROUND - 1, GROUND - 1); b_floor(x, y, x, y, GROUND); b_keep(x, y, GROUND); continue; }        /* beams carry the panes */
        b_clear(x, y, x, y, GROUND, GROUND); b_put(x, y, GROUND - 1, 1, P_FIELD); b_keep(x, y, GROUND);
    }
}
static void tiefbau_window(int x, int y, int z, int h) { b_clear(x, y, x, y, z, z + h - 1); b_put(x, y, z, h, P_FIELD); }

/* ---------------------------------------------------------------- above the ground */
static void tiefbau_front(void)                                     /* the front of the hall towards the yard: never a plain wall */
{
    const int f = tiefbau_p.f, hw = tiefbau_p.hw, yw = tiefbau_p.yw, z = GROUND, top = tiefbau_p.top, tall = top - z;
    b_sym(SYM_X);
    b_room(10, f, 11, f, z, tall > 3 ? 3 : 2, R_PLATE); for (int y = f; y <= f + 2; y++) for (int x = 10; x <= 11; x++) b_keep(x, y, z);
    b_beside(10, f, z, 0, SG_NONE);
    switch (tiefbau_p.face) {
    case TIEFBAU_PYLONS:                                            /* piers, bands of glass between them */
        for (int x = 9, n = 0; x >= 11 - yw; x -= 3, n++) b_fill(x, f + 1, x, f + 1, z, top + (n ? 0 : 2) - (n > 1));
        for (int x = 8; x >= 11 - hw; x--) if ((11 - x) % 3 != 2) tiefbau_window(x, f, z + 1, 2);
        if (tiefbau_p.crest) b_fill(9, f, 11, f, top + 1, top + 1);
        break;
    case TIEFBAU_PORCH:                                             /* a roof on columns before it */
        for (int x = 9; x >= 11 - yw + 1; x -= 2) b_put(x, f + 2, z, 3, P_PIPE);
        b_fill(11 - yw, f + 1, 11, f + 2, z + 3, z + 3); if (tiefbau_p.crest) b_fill(8, f + 1, 11, f + 2, z + 4, z + 4);
        for (int x = 8; x >= 11 - hw; x -= 2) tiefbau_window(x, f, z, 2);
        break;
    case TIEFBAU_TIERS:                                             /* in steps, the middle highest */
        b_fill(11 - yw, f + 1, 7, f + 1, z, z + 1); b_fill(11 - yw, f + 1, 11 - yw + 1, f + 2, z, z); b_fill(8, f, 11, f, top + 1, top + 2); b_put(9, f, top + 3, 2, P_PIPE);
        for (int x = 8; x >= 11 - hw; x--) if (b_solid(x, f, z + 2)) tiefbau_window(x, f, z + 2, 1);
        b_put(9, f + 1, z, tall, P_PIPE);
        break;
    case TIEFBAU_TOWERS: {                                          /* two towers beside the portal, a strip of light in each */
        b_fill(6, f + 1, 8, f + 2, z, top + 2); b_clear(7, f + 2, 7, f + 2, z + 1, top + 1); b_put(7, f + 2, z + 1, tall + 1, P_FIELD); b_put(6, f + 2, top + 3, 2, P_PIPE);
        for (int x = 5; x >= 11 - hw; x--) tiefbau_window(x, f, z + 1, 1);
        if (tiefbau_p.crest) b_fill(9, f + 1, 11, f + 1, z + 3, z + 3);
        break; }
    case TIEFBAU_GLAZED:                                            /* all of it glass between pipes */
        for (int x = 9; x >= 11 - hw; x--) tiefbau_window(x, f, z, tall > 3 ? 3 : 2);
        for (int x = 9; x >= 11 - yw; x -= 2) b_put(x, f + 1, z, tall + 1, P_PIPE);
        b_fill(8, f, 11, f, top + 1, top + 1 + tiefbau_p.crest);
        break;
    default:                                                        /* tubes as in an organ, higher towards the middle */
        for (int x = 9; x >= 11 - yw; x--) if ((11 - x) % 4 != 1) b_put(x, f + 1, z, tall + 3 - (11 - x) / 2, P_PIPE);
        for (int x = 11 - 5; x >= 11 - hw; x -= 4) tiefbau_window(x, f, z, 2);
        if (tiefbau_p.crest) b_fill(9, f, 11, f, top + 1, top + 2);
    }
    b_sym(SYM_NONE);
}
static void tiefbau_yard(void)                                      /* what stands to both sides of the way to the portal */
{
    const int f = tiefbau_p.f, x0 = 11 - tiefbau_p.yw, y1 = tiefbau_p.y1, y0 = f + 3 + (tiefbau_p.face == TIEFBAU_PORCH || tiefbau_p.face == TIEFBAU_TOWERS), deep = y1 - y0 + 1, z = GROUND;
    b_beat("Ankunft", 0, 1);
    for (int y = f + 1; y <= y1; y++) for (int x = 10; x <= 12; x++) b_keep(x, y, z);
    b_sym(SYM_X);
    b_stain(11, f + 1, 11, y1, z);
    if ((tiefbau_p.pond || tiefbau_p.dip) && deep >= 3) {
        const int x1 = 8, a = x0 + (x1 - x0 > 4), e = tiefbau_least(y1, y0 + 3);        /* long enough for its steps */
        if (tiefbau_p.pond) { b_use(b_pool(a, y0, x1, e, z, tiefbau_p.pond), T_POOL); b_poolsteps(9, e, z, 1); for (int x = a; x <= x1; x += 3) b_put(x, y0 - 1, z, 2, P_PIPE); }
        else {                                                      /* a loading pit */
            b_beat("Ladegrube", 1, 2); b_use(b_room(a, y0, x1, e, z - 1, 1, R_SKY | R_PLATE), T_STORE); b_clear(a, y0, x1, e, z, z); for (int y = y0; y <= e; y++) for (int x = a; x <= x1; x++) b_keep(x, y, z);
            b_stairs(x1 - 1, e, z - 1, 1, 1); b_put(a, y0, z - 1, 4, P_PIPE);
        }
    } else switch (tiefbau_p.court) {
    case 0: for (int y = y0; y <= y1; y += 3) b_put(8, y, z, 3, P_PIPE); if (x0 < 6 && deep > 2) { b_fill(x0 + 1, y0 + 1, x0 + 2, y0 + 2, z, z + 1); b_put(x0 + 1, y0 + 1, z + 2, 1, P_FIELD); b_put(x0 + 2, y0 + 1, z + 2, 1, P_FIELD); } break;
    case 1: for (int y = y0; y <= y1; y += 2) for (int x = 8; x > x0; x -= 3) if (s_ncrate < 8 && b_open(x, y, z)) b_crate(x, y, z); break;
    case 2: if (deep > 2) { b_fill(7, y0, 8, y0 + 1, z, z + 2); b_sign(8, y0 + 1, z, SG_WARN); if (x0 < 5) { b_fill(4, y0, 5, y0 + 1, z, z + 1); b_put(4, y0, z + 2, 2, P_PIPE); } } break;
    default: for (int x = 8; x > x0; x -= 2) b_put(x, y0 + 1, z, 1, P_STATUE);
    }
    b_sym(SYM_NONE);
}
static void tiefbau_hoist(void)                                     /* in the open: four legs, beams and a winch over the glass */
{
    const int a = tiefbau_p.a + 1, b = tiefbau_p.b + 1, k = tiefbau_p.k, z = GROUND, h = 5; int leg = 11 - a;
    if (tiefbau_p.dive == TIEFBAU_SIDES) leg--;                     /* the stairs run where they would stand */
    b_sym(SYM_X);
    for (int s = -1; s < 2; s += 2) b_put(leg, k + s * b, z, h, P_PIPE);
    if (kind(b_abs(leg, k - b, z)) == B_PIPE && kind(b_abs(leg, k + b, z)) == B_PIPE) {
        const int t = z + h;
        if (tiefbau_p.crest) { b_floor(leg, k - b, 11, k - b, t); b_floor(leg, k + b, 11, k + b, t); b_floor(11, k - b, 11, k + b, t); }
        else { b_floor(leg, k - b, leg, k + b, t); b_floor(leg, k, 11, k, t); }
        b_fill(11, k, 11, k, t, t + 1); if (tiefbau_p.exit != TIEFBAU_KIOSK) b_put(11, k, t - 1, 1, P_PIPE);
        b_floor(10, k, 11, k, t);
    }
    b_sym(SYM_NONE);
}
static void tiefbau_hall(void)
{
    const int hw = tiefbau_p.hw, h0 = tiefbau_p.h0, h1 = tiefbau_p.h1, z = GROUND, form = tiefbau_p.form, y1 = tiefbau_p.y1;
    b_fill(1, 1, 21, 21, z, tiefbau_p.top); if (form == TIEFBAU_LOBBY || form == TIEFBAU_STAND) b_fill(1, 22, 21, 22, z, tiefbau_p.top);          /* a wall behind those who arrive */
    if (form == TIEFBAU_FRONT) {
        b_beat("Ankunft", 0, 1);
        b_clear(11 - tiefbau_p.yw, tiefbau_p.f + 1, 11 + tiefbau_p.yw, y1, z, 18); b_room(11 - tiefbau_p.yw, tiefbau_p.f + 1, 11 + tiefbau_p.yw, y1, z, 1, R_SKY | R_PLATE);
        if (tiefbau_p.top > 14) { b_clear(1, tiefbau_p.f + 1, 21, 21, 14, 18); }        /* the walls of the yard are lower than the hall */
    } else if (form == TIEFBAU_LOBBY) {
        const int w = 2 + (hw > 5 && tiefbau_p.crest);
        b_beat("Ankunft", 0, 1); b_room(11 - w, h1 + 1, 11 + w, y1, z, 3, R_PLATE);
        b_sym(SYM_X); b_put(11 - w, h1 + 1, z, 3, P_PIPE); if (y1 > h1 + 3) b_put(11 - w, h1 + 3, z, 3, P_PIPE); b_sym(SYM_NONE);
    }
    b_beat("Halle", 1, 1);
    int r;
    if (form == TIEFBAU_YARD) {                                     /* the glass lies in the open, buildings all round */
        b_clear(11 - hw, h0, 11 + hw, h1, z, 18); r = b_room(11 - hw, h0, 11 + hw, h1, z, 1, R_SKY | R_PLATE);
    } else r = b_room(11 - hw, h0, 11 + hw, h1, z, tiefbau_p.hh, R_PLATE);
    b_use(r, T_HALL); b_alone(r);
    if (form == TIEFBAU_STAND) {                                    /* one arrives high over the hall */
        b_beat("Ankunft", 0, 1); b_room(11 - hw, h1 + 1, 11 + hw, y1, z + 2, 3, R_PLATE);
        b_sym(SYM_X); b_stairs(11 - hw, h1 - 3, z, 2, 2); b_put(tiefbau_p.crest ? 9 : 8, h1 + 1, z + 2, 3, P_PIPE); b_sym(SYM_NONE);
        for (int y = h1 + 1; y <= y1; y++) for (int x = 10; x <= 12; x++) b_keep(x, y, z + 2);
    }
    if (form == TIEFBAU_YARD) {                                     /* the north side is a front of its own */
        b_sym(SYM_X);
        for (int x = 11 - hw; x < 9; x += 3) b_fill(x, h0, x, h0, z, tiefbau_p.top + 1);
        b_fill(8, h0 - 1, 11, h0 - 1, tiefbau_p.top + 1, tiefbau_p.top + 1 + tiefbau_p.crest);
        if (!tiefbau_p.gal) for (int x = 11 - hw + 1; x < 9; x++) if ((x - 11 + hw) % 3) { b_clear(x, h0 - 1, x, h0 - 1, z + 1, z + 2); b_put(x, h0 - 1, z + 1, 2, P_FIELD); }
        b_sym(SYM_NONE);
    }
}
/* pipes from the floor to the ceiling of the hall, in rows along the glass or along the walls */
static void tiefbau_posts(void)
{
    if (tiefbau_p.dive == TIEFBAU_SIDES || tiefbau_p.form == TIEFBAU_YARD) {        /* two pairs that frame the view along the axis */
        const int up = tiefbau_p.exit == TIEFBAU_KIOSK || tiefbau_p.form == TIEFBAU_YARD ? 1 : tiefbau_p.hh;
        b_sym(SYM_X); if (tiefbau_p.form != TIEFBAU_YARD) b_put(9, tiefbau_p.h1 - (tiefbau_p.form != TIEFBAU_STAND), GROUND, tiefbau_p.form == TIEFBAU_STAND ? 2 : tiefbau_p.hh, P_PIPE); else b_put(8, tiefbau_p.h1 - 4, GROUND, 2, P_PIPE);
        if (tiefbau_p.exit != TIEFBAU_HIGH) b_put(9, tiefbau_p.h0 + 1, GROUND, up > 1 ? up : 2, P_PIPE);
        b_sym(SYM_NONE);
    }
    const int a = tiefbau_p.a, b = tiefbau_p.b, k = tiefbau_p.k, hw = tiefbau_p.hw, z = GROUND, h = tiefbau_p.hh;
    if (tiefbau_p.form == TIEFBAU_YARD) { tiefbau_hoist(); return; }
    b_sym(SYM_X);
    if (tiefbau_p.dive != TIEFBAU_SIDES && tiefbau_p.exit != TIEFBAU_HIGH) for (int s = -1; s < 2; s += 2) { b_put(10 - a, k + s * (b + 1), z, h, P_PIPE); if (b > 2) b_put(10 - a, k + s, z, h, P_PIPE); }
    else if (hw > a + 2 && !tiefbau_p.gal) for (int y = tiefbau_p.h0 + 1; y < tiefbau_p.h1 - 3; y += 3) b_put(12 - hw, y, z, h, P_PIPE);
    b_sym(SYM_NONE);
}
static void tiefbau_dive(void)                                      /* the stairs that go down under the glass */
{
    const int a = tiefbau_p.a, b = tiefbau_p.b, k = tiefbau_p.k, z = tiefbau_p.z[0];
    if (tiefbau_p.dive == TIEFBAU_SIDES) {
        const int lo = k - b - 1 > tiefbau_p.h0 ? k - b - 1 : tiefbau_p.h0, y = tiefbau_least(lo, tiefbau_p.h1 - 7);
        const int x = tiefbau_p.single && tiefbau_p.side ? 12 + a : 10 - a;
        if (!tiefbau_p.single) b_sym(SYM_X);
        b_stairs(x, y + 1, z, 2, 3); b_sym(SYM_NONE);
        tiefbau_p.foot[0][0][0] = x; tiefbau_p.foot[0][0][1] = y; tiefbau_p.nfoot[0] = 1;
    } else if (tiefbau_p.dive == TIEFBAU_BROAD) {
        b_sym(SYM_X); b_steps(10, k + b + 1, 11, k + b + 1, z, 2, 3); b_sym(SYM_NONE);
        tiefbau_p.foot[0][0][0] = 11; tiefbau_p.foot[0][0][1] = k + b; tiefbau_p.nfoot[0] = 1;
    }
}
static void tiefbau_gate(int s, int x, int y, int z, int d, int sign) { tiefbau_p.seal[s] = b_lock(tiefbau_p.what[s], x, y, z, d); if (sign) b_beside(x, y, z, d, sign); }
static void tiefbau_sluice(void)                                    /* the exit and the seals before it */
{
    const int h0 = tiefbau_p.h0, k = tiefbau_p.k, two = tiefbau_p.nin == 2, z = GROUND;
    if (tiefbau_p.exit == TIEFBAU_KIOSK) {                          /* a block in the middle of the glass, on a pillar that goes down to the bottom */
        b_fill(10, k - 1, 12, k + 1, tiefbau_p.zb - (tiefbau_p.pool > 0), z + 2);
        b_exit(11, k, z, 2); tiefbau_gate(0, 11, k + 1, z, 0, SG_EXIT);
        const int open = tiefbau_p.form == TIEFBAU_YARD, up = open ? z + 4 : z + tiefbau_p.hh - 1;
        b_sym(SYM_X);
        switch (tiefbau_p.face % 3) {
        case 0: b_put(10, k - 1, z + 3, 2, P_PIPE); if (tiefbau_p.crest) b_put(10, k + 1, z + 3, 1, P_FIELD); break;         /* a block with chimneys */
        case 1:                                                     /* a roof on pipes, glass between them */
            for (int s = -1; s < 2; s += 2) { b_clear(10, k + s, s < 0 ? 11 : 10, k + s, z + 1, z + 1); b_put(10, k + s, z + 1, 1, P_PIPE); if (s < 0) b_put(11, k + s, z + 1, 1, P_FIELD); }      /* the lintel of the gate stays */
            b_clear(10, k, 10, k, z + 1, z + 1); b_put(10, k, z + 1, 1, P_FIELD); if (tiefbau_p.crest && open) b_put(11, k, z + 3, 3, P_PIPE);
            break;
        default:                                                    /* a pillar as high as the hall, light in its faces */
            b_fill(10, k - 1, 12, k + 1, z + 3 < up ? z + 3 : up, up); tiefbau_window(11, k + 1, z + 2, 1); tiefbau_window(11, k - 1, z + 2, 1); tiefbau_window(10, k, z + 2, 1);
        }
        b_sym(SYM_NONE);
        return;
    }
    if (tiefbau_p.exit == TIEFBAU_HIGH) {
        const int y = h0 - 1, u = z + 2;
        b_floor(9, h0, 13, h0, u); b_floor(11, h0 + 1, 11, tiefbau_p.h1, u);
        if (two) { b_exit(11, y - 1, u, 2); tiefbau_gate(1, 11, y, u, 0, SG_EXIT); } else b_exit(11, y, u, 2);
        tiefbau_p.seal[0] = b_lock(LK_FLOOR, 11, h0 + 2, u, 0);
        for (int y_ = h0 + 3; y_ <= tiefbau_p.h1; y_++) b_keep(11, y_, u);
        b_shut(9, h0, 13, h0, u);
        b_sym(SYM_X); b_put(9, h0, z, 2, P_PIPE); b_sym(SYM_NONE);
        return;
    }
    const int x = tiefbau_p.exit == TIEFBAU_AXIS ? 11 : tiefbau_p.form == TIEFBAU_LOBBY ? 8 : tiefbau_p.form == TIEFBAU_FRONT ? 9 : 11 - tiefbau_p.hw + (tiefbau_p.form == TIEFBAU_YARD ? tiefbau_p.dive != TIEFBAU_SIDES : tiefbau_p.gal ? 2 : 1);        /* never behind a leg of the hoist */
    b_site(0, 0, MW, MW, 0, tiefbau_p.side);
    if (tiefbau_p.form == TIEFBAU_YARD) { b_fill(x - 1, h0 - 1, x + 1, h0 - 1, z, z + 2); if (tiefbau_p.exit == TIEFBAU_ASIDE) b_clear(x, h0, x, h0, z, z + 5), b_floor(x, h0, x, h0, z); }
    if (two) {
        b_exit(x, h0 - 4, z, 2); b_way(x, h0 - 2, x, h0 - 2, z, R_PLATE);
        tiefbau_gate(1, x, h0 - 3, z, 0, SG_NONE); tiefbau_gate(0, x, h0 - 1, z, 0, SG_EXIT);
    } else { b_exit(x, h0 - 2, z, 2); tiefbau_gate(0, x, h0 - 1, z, 0, SG_EXIT); }
    for (int y = h0; y < h0 + 2; y++) b_keep(x, y, z);
    for (int q = -2; q <= 2; q++) if (b_open(x + q, h0, z)) b_keep(x + q, h0, z);          /* no other opening beside the gate: EXIT hangs there */
    b_shut(x, h0 - 1 - 2 * two, x, h0 - 1, z);
    b_end();
}

/* ---------------------------------------------------------------- the gallery and the control room */
static bool tiefbau_gallery(void)
{
    const int hw = tiefbau_p.hw, h0 = tiefbau_p.h0, h1 = tiefbau_p.h1, z = GROUND, u = z + 2, w = 11 - hw, foot = tiefbau_p.form == TIEFBAU_YARD ? h0 + 9 : h1, end = foot - 5;
    if (end < h0) FAIL("kein Platz fuer die Galerie");
    const bool yard = tiefbau_p.form == TIEFBAU_YARD, round = tiefbau_p.crest && !yard;
    b_beat("Galerie", 2, 1);
    b_site(0, 0, MW, MW, 0, !tiefbau_p.side);
    if (round) b_sym(SYM_X);
    b_stairs(w, foot - 1, z, 0, 2);                                 /* up along the wall */
    b_room(w, h0, w, end, u, 1, R_PLATE | (yard ? R_SKY : 0));
    if (round) b_room(w + 1, h0, 11, h0, u, 1, R_PLATE | R_ADD);
    b_sym(SYM_NONE);
    /* the control room beside it, windows to the glass */
    const int deep = w - 3 > 4 ? 4 : w - 3, y0 = h0, y1 = end - h0 > 4 ? h0 + 4 : end; int s = -1;
    for (int q = 0; q < tiefbau_p.nseal; q++) if (tiefbau_p.where[q] == TIEFBAU_CONTROL) s = q;
    if (deep >= 2 && y1 - y0 >= 1) {
        const int x1 = w - 2, x0 = x1 - deep + 1, door = y1;
        b_beat("Leitstand", s >= 0 ? 3 : 0, 2);
        const int r = b_room(x0, y0, x1, y1, u, 1, R_PLATE); b_use(r, s >= 0 ? T_GUARD : T_REST); if (s < 0) tiefbau_p.peace = true;
        b_arch(w - 1, door, u, 3); for (int y = y0; y < door - 1; y++) tiefbau_window(w - 1, y, u, 1);
        if (deep > 2) for (int y = y0 + 1; y < y1; y += 2) b_put(x0 + 1, y, u, 1, P_STATUE);
        if (s >= 0) { tiefbau_p.desk[0] = x0; tiefbau_p.desk[1] = (y0 + y1) / 2; b_keep(x0, tiefbau_p.desk[1], u); b_sign(x0 - 1, tiefbau_p.desk[1] - 1, u, SG_EYE); }
    } else if (s >= 0) { b_end(); FAIL("kein Platz fuer den Leitstand"); }
    b_end();
    return true;
}

/* ---------------------------------------------------------------- the floors */
static void tiefbau_floor(int f)                                    /* the walk round the shaft, or the hall at its bottom */
{
    const int a = tiefbau_p.a, b = tiefbau_p.b, k = tiefbau_p.k, z = tiefbau_p.z[f], g = tiefbau_p.g[f];
    if (f > tiefbau_p.wb) return;
    if (f < tiefbau_p.wb) { b_beat("Umgang", 1, 1); b_use(b_room(10 - a - g + 1, k - b - g, 11 + a + g, k + b + g, z, 2, R_PLATE), g > 1 ? T_HALL : T_WAY); return; }
    b_beat("Grund des Schachts", 3, 1);
    const int x0 = 11 - a - g, y0 = k - b - g, y1 = k + b + g, zb = tiefbau_p.zb;
    b_use(b_room(x0, y0, 22 - x0, y1, zb, 2 + tiefbau_p.sunk, R_PLATE), T_HALL);
    if (tiefbau_p.sunk) {                                           /* a ledge along the walls, steps down from it */
        b_sym(SYM_X); b_floor(x0, y0, 11, y0, z); b_floor(x0, y1, 11, y1, z); b_floor(x0, y0, x0, y1, z);
        b_stairs(x0 + 2, k, zb, 3, 1); b_sym(SYM_NONE);
    }
}
static void tiefbau_bottom(void)                                    /* what stands in the light under the glass: after the shaft and the exit */
{
    const int a = tiefbau_p.a, b = tiefbau_p.b, k = tiefbau_p.k, zb = tiefbau_p.zb, broad = tiefbau_p.dive == TIEFBAU_BROAD && tiefbau_p.wb == 0, core = tiefbau_p.exit == TIEFBAU_KIOSK ? 1 : 0; int heart = -1;
    for (int s = 0; s < tiefbau_p.nseal; s++) if (tiefbau_p.where[s] == TIEFBAU_HEART) heart = s;
    b_beat("Grund des Schachts", 3, 1);
    if (tiefbau_p.bottom == TIEFBAU_CISTERN) {
        const int y1 = k + b - broad;
        b_sym(SYM_X);
        if (tiefbau_p.causeway == 1 && a > 2 && b > 1 && !broad) {  /* the causeway runs across, or both ways */
            b_sym(SYM_NONE); b_use(b_pool(11 - a, k - b, 11 + a, k - 1, zb, tiefbau_p.pool), T_POOL);
            b_use(b_pool(11 - a, k + 1, 11 + a, k + b, zb, tiefbau_p.pool), T_POOL);
            b_poolsteps(10 - a, k - b, zb, 3); b_poolsteps(12 + a, k + b, zb, 1);
        } else {
            b_use(b_pool(11 - a, k - b, 10, y1, zb, tiefbau_p.pool), T_POOL);
            b_poolsteps(11 - a, k - b - 1, zb, 0);
        }
        b_sym(SYM_NONE);
    }
    if (core) {                                                     /* the pillar under the block, pipes at its corners */
        b_fill(10, k - 1, 12, k + 1, zb - (tiefbau_p.pool > 0), GROUND - 1);
        for (int q = 0; q < 4; q++) { const int x = q & 1 ? 12 : 10, y = q & 2 ? k + 1 : k - 1; b_clear(x, y, x, y, zb, GROUND - 2); b_put(x, y, zb, GROUND - 1 - zb, P_PIPE); }
    }
    else if (heart >= 0) { b_fill(11, k, 11, k, zb - (tiefbau_p.pool > 0), zb + 1); b_put(11, k, zb + 2, 1, P_FIELD); }
    if (heart >= 0) {
        const bool across = tiefbau_p.bottom == TIEFBAU_CISTERN && tiefbau_p.causeway == 1 && a > 2 && b > 1 && !broad;
        tiefbau_p.knob[0] = across && core ? 10 : 11; tiefbau_p.knob[1] = across && core ? k : k + core; if (core) { b_keep(tiefbau_p.knob[0] - (across && core), tiefbau_p.knob[1] + !(across && core), zb); }
    }
    if (tiefbau_p.bottom == TIEFBAU_PEN && tiefbau_p.cage < 0 && !broad) {      /* a cage of glass, seen from the hall */
        b_fence(9, k - 2, 13, k + 2, zb, 1, P_FIELD); for (int y = k - 1; y <= k + 1; y++) for (int x = 10; x <= 12; x++) b_put(x, y, zb + 1, 1, P_FIELD);
        tiefbau_p.cage = b_lock(LK_FIELD, 11, k + 2, zb, 0); b_extra(tiefbau_p.cage); tiefbau_p.deepcage = true;
        b_beat("Kaefig", 4, 2); b_use(b_room(10, k - 1, 12, k + 1, zb, 1, R_PLATE), T_NEST); b_shut(10, k - 1, 12, k + 1, zb);
    }
    if (tiefbau_p.bottom == TIEFBAU_ENGINES && !core && heart < 0) { b_sym(SYM_X); b_fill(9, k - 1, 9, k + 1 - broad, zb, zb); b_put(9, k, zb + 1, 1, P_FIELD); b_put(9, k - 1, zb + 1, 1, P_PIPE); b_sym(SYM_NONE); }
    b_sym(SYM_X);                                                   /* columns at the corners of the shaft */
    const int h = 2, m = a + 1;
    for (int s = -1; s < 2; s += 2) { b_put(11 - m, k + s * (b + 1), zb, h + tiefbau_p.sunk, P_PIPE); if (b > 2) b_put(11 - m, k + s, zb, h + tiefbau_p.sunk, P_PIPE); }
    b_sym(SYM_NONE);
}
/* a passage that leads round, along or away from the room in the middle of a floor. Where it runs beside that room there are windows, so that one always sees the light of the shaft */
static void tiefbau_peep(int x, int y, int z) { if (rock(0, x, y, z) && !(s_fl[b_abs(x, y, z)] & F_KEEP) && !s_sg[b_abs(x, y, z)]) tiefbau_window(x, y, z, 1); }
static void tiefbau_circuit(int f)
{
    const int k = tiefbau_p.k, z = tiefbau_p.z[f], over = f > tiefbau_p.wb, gx = over ? 1 + tiefbau_rn(2) : tiefbau_p.a + tiefbau_p.g[f], gy = over ? 1 : tiefbau_p.b + tiefbau_p.g[f]; int x0 = 11 - gx, y0 = k - gy, y1 = k + gy, how = tiefbau_p.way[f];
    if (over) {                                                     /* below the bottom of the shaft: a hall of its own, with a grid of columns */
        const int w = want.size ? tiefbau_span(4, 6) : 3, h = want.size ? tiefbau_span(3, 4) : 3; int m = tiefbau_span(7, 15); if (m - h < 2) m = h + 2;
        x0 = 11 - w; y0 = m - h; y1 = m + h;
        b_beat("Tiefe Halle", 4, 1); const int r = b_room(x0, y0, 22 - x0, y1, z, b_high(x0, y0, 22 - x0, y1, z, 2), R_PLATE); b_use(r, T_HALL);
        b_pillars(x0 + 1, y0 + 1, 21 - x0, y1 - 1, z, 2, w > 4 ? 3 : 2, P_PIPE);
        if (how == TIEFBAU_CNONE) how = TIEFBAU_CENDS;
    }
    const int mid = (y0 + y1) / 2, xl = x0 - 2, yt = y0 - 2, yb = y1 + 2; const bool n = yt > 1, s = yb < 21;
    b_beat("Gaenge", 1, 1);
    b_sym(SYM_X);
    switch (how) {
    case TIEFBAU_CRING:
        if (xl < 2 || (!n && !s)) goto ends;
        b_way(xl, n ? yt : y0, xl, s ? yb : y1, z, R_PLATE);
        if (n) b_way(xl, yt, 11, yt, z, R_PLATE);
        if (s) b_way(xl, yb, 11, yb, z, R_PLATE);
        if (n && s) { b_arch(11, y0 - 1, z, 0); b_arch(11, y1 + 1, z, 2); tiefbau_peep(x0 - 1, mid, z); tiefbau_peep(x0 - 1, mid - 1, z); }
        else { b_arch(x0 - 1, n ? y1 : y0, z, 3); b_arch(11, n ? y0 - 1 : y1 + 1, z, 0); tiefbau_peep(x0 - 1, mid, z); }
        break;
    case TIEFBAU_CSIDES:                                            /* two long passages, joined with the middle at different heights; a jog in each */
        if (xl < 3) goto ends;
        { const int up = y0 - 3 < 2 ? 2 : y0 - 3, down = y1 + 3 > 20 ? 20 : y1 + 3;
          b_way(xl, up, xl, mid, z, R_PLATE); b_way(xl, mid, xl - 1, mid, z, R_PLATE); b_way(xl - 1, mid, xl - 1, down, z, R_PLATE); }
        b_arch(x0 - 1, y0 + 1, z, 3); b_way(xl - 1, y1 - 1, x0 - 1, y1 - 1, z, R_PLATE);
        break;
    case TIEFBAU_CARMS:                                             /* to all four sides */
        for (int x = x0 - 1; x >= 3 && x >= x0 - 5; x--) b_way(x, mid, x, mid, z, R_PLATE);
        if (y0 > 4) b_way(11, y0 - 1, 11, y0 - 4 < 2 ? 2 : y0 - 4, z, R_PLATE);
        if (y1 < 18) b_way(11, y1 + 1, 11, y1 + 4 > 20 ? 20 : y1 + 4, z, R_PLATE);
        break;
    case TIEFBAU_CENDS: ends:                                       /* passages before the two short sides */
        for (int side = 0; side < 2; side++) {
            const int y = side ? yb : yt, w = side ? y1 + 1 : y0 - 1, far = x0 - 2 < 2 ? 2 : x0 - 2, at_ = 11 - (11 - x0) / 2; if (y < 2 || y > 20) continue;
            b_way(far, y, 11, y, z, R_PLATE); b_arch(side ? 11 : at_, w, z, side ? 2 : 0); tiefbau_peep(side ? at_ : 11, w, z);
        }
        break;
    default: ;
    }
    b_sym(SYM_NONE);
}
static void tiefbau_opening(int o, int h, int z, int sign, int gate);
static void tiefbau_wing(int kind_, int w, int h, int o, int z, int role, int s);
static void tiefbau_sump(int f)                                     /* a basin beside the passages before anything lies below it: its bottom is one of the levels the slider asks for */
{
    static const int W[4] = { 7, 6, 5, 5 }, H[4] = { 5, 5, 5, 4 }; const int z = tiefbau_p.z[f]; Spot q;
    if (z < 5 || (f == tiefbau_p.wb && (tiefbau_p.pool || tiefbau_p.sunk))) return;        /* that level is there already */
    for (int t = 0; t < 4; t++) if (b_spot(1, 1, 21, 21, z, W[t], H[t], &q)) {
        const int o = b_spotsite(&q); bool ok = true; for (int y = 0; y < H[t]; y++) for (int x = 0; x < W[t]; x++) ok = ok && b_solid(x, y, z - 1) && b_solid(x, y, z - 2);
        if (ok) { b_beat("Maschinen", 3, 1); tiefbau_opening(o, H[t], z, want.water ? SG_WATER : SG_WARN, -1); tiefbau_wing(TIEFBAU_BASIN, W[t], H[t], o, z, TIEFBAU_NEST, 0); tiefbau_p.lack--; }
        b_end(); if (ok) return;
    }
}
static bool tiefbau_crowded(int z, bool stairs)                     /* would one more way up from this level make a level of its own out of what lies between the floors? Only if there may not be one more */
{
    if (tiefbau_used() < tiefbau_p.most) return false;
    int n = 0; for (int i = (z + 1) * AREA; i < (z + 2) * AREA; i++) n += airy(i) && ((stands(i) && kind(i - AREA) != B_REPEL) || s_lf[i]) && (s_rm[i] || (s_fl[i] & F_FIX));
    return n + 1 + stairs > 5;
}
/* two ways down to floor f, a lift and stairs, as far apart as they can be */
static bool tiefbau_ways(int f)
{
    const int z = tiefbau_p.z[f], up = f ? tiefbau_p.z[f - 1] : GROUND, most = want.levels == 2 ? 5 : 4; int x = 0, y = 0, n = 0;
    b_beat("Gaenge", 1, 1);
    if (!f && tiefbau_p.nfoot[0]) { x = tiefbau_p.foot[0][0][0]; y = tiefbau_p.foot[0][0][1]; n = 1; }
    for (int way = n; way < 2; way++) {
        const bool lift = way ? s_nlift <= f : tiefbau_pct(40); const int x0 = n && x < 11 ? 12 : 1, x1 = n && x > 11 ? 10 : 21;
        bool ok = false; int a = x, b = y;
        for (int t = 0; t < 4 && !ok; t++) {
            const int l = t & 2 ? 1 : x0, h = t & 2 ? 21 : x1; const bool open = tiefbau_pct(50);
            if (tiefbau_crowded(z, lift == (t & 1))) continue;
            if (lift != (t & 1)) ok = s_nlift < most && b_findlift(l, 1, h, 21, z, up, &a, &b);
            else ok = b_findclimb(l, 1, h, 21, z, up, CL_LOW | (open ? CL_OPEN : 0), &a, &b, NULL, NULL) || b_findclimb(l, 1, h, 21, z, up, CL_LOW | (open ? 0 : CL_OPEN), &a, &b, NULL, NULL);
        }
        for (int t = 0; t < 2 && !ok && !n; t++) {                  /* both ends in the rock: a passage leads there above, too */
            int c, d; ok = t != lift ? s_nlift < most && b_findshaft(1, 1, 21, 21, z, up, CL_LOW | CL_HIGH, &a, &b, &c, &d) : b_findclimb(1, 1, 21, 21, z, up, CL_LOW | CL_HIGH, &a, &b, &c, &d);
            if (ok && !b_join(c, d, up)) FAIL("kein Weg von oben");
        }
        if (ok && !b_join(a, b, z)) FAIL("kein Weg in der Tiefe");
        if (ok) { x = a; y = b; if (tiefbau_p.nfoot[f] < 2) { tiefbau_p.foot[f][tiefbau_p.nfoot[f]][0] = a; tiefbau_p.foot[f][tiefbau_p.nfoot[f]++][1] = b; } n = 1; }
        if (!n) FAIL("kein Weg in die Tiefe");
    }
    return true;
}

/* ---------------------------------------------------------------- the wings. All of them: the free rectangle is 0..w-1, 0..h-1, the opening lies at o, h */
static void tiefbau_solve(int s, int x, int y, int z)
{
    if (tiefbau_p.what[s] == LK_KEY) b_key(tiefbau_p.seal[s], x, y, z); else b_press(tiefbau_p.seal[s], x, y, z, 0);
    b_sign(x - 1, y - 1, z, SG_OPEN); b_sign(x + 1, y - 1, z, SG_OPEN);
}
static int tiefbau_task(int role) { return role == TIEFBAU_SEAL ? T_GUARD : role == TIEFBAU_STORE ? T_STORE : role == TIEFBAU_PEACE ? T_REST : T_NEST; }
static int tiefbau_sign(int kind_, int role) { return role == TIEFBAU_PEACE ? SG_FOOD : kind_ == TIEFBAU_CAGES ? SG_HOLD : kind_ == TIEFBAU_BASIN && want.water ? SG_WATER : kind_ == TIEFBAU_DRILL ? SG_LASER : kind_ == TIEFBAU_PUMPS ? SG_WARN : role == TIEFBAU_NEST ? SG_MONSTER : SG_NONE; }
static bool tiefbau_fits(int kind_, int w, int h, int z)
{
    switch (kind_) {
    case TIEFBAU_CAGES: return w >= 5 && h >= 4;
    case TIEFBAU_CRATES: return w >= 4 && h >= 3 && s_ncrate < 20 && !(z > GROUND && tiefbau_p.exit == TIEFBAU_HIGH);       /* whoever pushes enough of them down from there needs no bridge */
    case TIEFBAU_PUMPS: case TIEFBAU_LOOP: return w >= 5 && h >= 3;
    case TIEFBAU_DRILL: return w >= 5 && h >= 4;
    case TIEFBAU_BASIN: {
        if (w < 5 || h < 4 || z < 3 || z > 9) return false;
        int there = 0; for (int i = (z - 1) * AREA; i < z * AREA; i++) there += airy(i) && stands(i);
        if (there < 6 && (b_levels() >= tiefbau_p.most || tiefbau_used() - (tiefbau_p.lack < 0 ? 0 : tiefbau_p.lack) >= tiefbau_p.most)) return false;
        for (int l = 1; l < 3; l++) for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) if (!b_solid(x, y, z - l)) return false;
        return true; }
    default: return true;
    }
}
static void tiefbau_wing(int kind_, int w, int h, int o, int z, int role, int s)
{
    const int m = w / 2, high = b_high(0, 0, w - 1, h - 1, z, 2), task = tiefbau_task(role); int r;
    if (kind_ == TIEFBAU_LOOP) {                                    /* round a tank that glows, with something in every corner of the way */
        r = b_way(0, h - 1, w - 1, h - 1, z, R_PLATE); b_way(0, h - 2, 0, 0, z, R_PLATE | R_ADD); b_way(w - 1, h - 2, w - 1, 0, z, R_PLATE | R_ADD); b_way(1, 0, w - 2, 0, z, R_PLATE | R_ADD);
        if (w >= 7 && h > 3) b_way(m, h - 2, m, 1, z, R_PLATE | R_ADD);
        else { b_clear(1, 1, w - 2, h - 2, z, z); for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) b_put(x, y, z, 1, P_FIELD); }
        for (int y = 1; y < h - 1; y += 2) { b_niche(0, y, z, 3, SG_NONE); b_niche(w - 1, y, z, 1, SG_NONE); }
        b_use(r, T_CELLS);
        if (role == TIEFBAU_SEAL) tiefbau_solve(s, o < m ? w - 1 : 0, 0, z);
        return;
    }
    if (kind_ == TIEFBAU_DUCTS) {                                   /* a low passage of its own before a small room: one goes round a corner to get there */
        const int in = o < m ? w - 1 : 0, deep = h - 2;
        b_way(o, h - 1, in, h - 1, z, R_PLATE);
        r = b_room(0, 0, w - 1, deep - 1, z, high, R_PLATE); b_use(r, task); b_arch(in, deep, z, 0);
        for (int x = 1; x < w - 1; x++) if (x != in && (x & 1)) tiefbau_window(x, deep, z, 1);
        if (w > 4 && deep > 2) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); }
        if (role == TIEFBAU_SEAL) tiefbau_solve(s, m, 0, z);
        return;
    }
    if (kind_ == TIEFBAU_CAGES) {                                   /* a passage along cages, each with a window of glass and an open gate */
        r = b_way(0, h - 1, w - 1, h - 1, z, R_PLATE); int n = 0; const int deep = h - 2 > 3 ? 3 : h - 2, y0 = h - 2 - deep;
        for (int x = 0; x < w - 1; x += 3, n++) {
            const int e = x + 4 >= w ? w - 1 : x + 1, c = b_room(x, y0, e, h - 3, z, 1, R_PLATE), gate = n & 1 ? e : x; const bool last = e == w - 1, first = !n;
            const bool here = role == TIEFBAU_SEAL && (o > m ? first : last);
            b_use(c, here ? T_GUARD : role == TIEFBAU_PEACE ? T_REST : (n + (role == TIEFBAU_STORE)) & 1 ? T_STORE : T_NEST);
            b_clear(x, h - 2, e, h - 2, z, z); for (int q = x; q <= e; q++) if (q == gate) { b_floor(q, h - 2, q, h - 2, z); b_way(q, h - 2, q, h - 2, z, R_PLATE); } else b_put(q, h - 2, z, 1, P_FIELD);
            b_keep(gate, h - 2, z); b_keep(gate, h - 3, z); b_keep(gate, h - 1, z);
            if (here) tiefbau_solve(s, gate == x ? e : x, y0, z);
            if (last) break;
        }
        b_use(r, T_WAY);
        return;
    }
    r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE); b_use(r, task);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    switch (kind_) {
    case TIEFBAU_SHELVES:                                           /* long shelves, aisles between them, a gap in the middle of each */
        for (int y = 1; y < h - 1; y += 2) for (int x = 1; x < w - 1; x++) if (w < 6 || x != (y & 2 ? m - (w & 1 ? 0 : 1) : m)) { s_fl[b_abs(x, y, z)] &= (uint8_t)~F_KEEP; b_fill(x, y, x, y, z, z); }
        for (int x = 1; x < w - 1; x += 3) for (int y = 1; y < h - 1; y += 2) if (high > 1 && b_solid(x, y, z)) b_put(x, y, z + 1, 1, P_PIPE);
        b_use(r, role == TIEFBAU_NEST ? T_CELLS : task);
        break;
    case TIEFBAU_BASIN: {                                           /* a basin, or the dry pit of one */
        const int x0 = 1, x1 = w - 2, y1 = h - 2 - (h > 4);
        if (want.water) { b_use(b_pool(x0, 1, x1, y1, z, want.water == 2 ? 4 : 2), T_POOL); b_poolsteps(x1 + 1, 1, z, 1); }
        else {
            b_use(b_room(x0, 1, x1, y1, z - 1, 1, R_PLATE), T_GRAVES); b_clear(x0, 1, x1, y1, z, z); for (int y = 1; y <= y1; y++) for (int x = x0; x <= x1; x++) b_keep(x, y, z);
            b_stairs(x1 - 1, 1, z - 1, 1, 1);
        }
        break; }
    case TIEFBAU_PUMPS: for (int x = 1; x < w - 1; x += 2) if (x != o) { b_put(x, 1, z, high, P_PIPE); if (h > 4) b_put(x, h - 2, z, high, P_PIPE); } break;
    case TIEFBAU_DRILL: {                                           /* the drill: a long body, a glowing head */
        const int x0 = w > 8 ? 3 : w > 5 ? 2 : 1, x1 = w - 1 - x0 - (w <= 5 ? 1 : 0), y = h > 5 ? 2 : 1, y1 = h > 5 ? h - 3 : h - 2;
        for (int q = y; q <= y1; q++) for (int x = x0; x <= x1; x++) if (!(s_fl[b_abs(x, q, z)] & F_KEEP)) b_fill(x, q, x, q, z, z);
        if (high > 1) for (int x = x0; x <= x1; x += 2) b_put(x, y, z + 1, 1, x + 2 > x1 ? P_FIELD : P_PIPE);
        b_sign(x1, y1, z, SG_FUSION);
        break; }
    case TIEFBAU_CRATES: for (int y = 1; y < h - 1; y += 2) for (int x = 1; x < w - 1; x += 2) if (abs(x - o) > (w > 5) && s_ncrate < 20 && b_open(x, y, z)) b_crate(x, y, z); break;
    default: if (w >= 5 && h >= 3) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h >= 5) { b_put(1, 3, z, high, P_PIPE); b_put(w - 2, 3, z, high, P_PIPE); } }
    }
    if (role == TIEFBAU_SEAL) tiefbau_solve(s, m, 0, z);
}
static int tiefbau_choose(int w, int h, int z)                      /* the kind that has waited longest */
{
    if (tiefbau_p.lack > 0 && tiefbau_fits(TIEFBAU_BASIN, w, h, z)) { tiefbau_p.lack--; return TIEFBAU_BASIN; }
    for (int k = 0; k < tiefbau_p.nkind; k++) if (tiefbau_fits(tiefbau_p.kinds[k], w, h, z)) {
        const int c = tiefbau_p.kinds[k]; for (int j = k; j + 1 < tiefbau_p.nkind; j++) tiefbau_p.kinds[j] = tiefbau_p.kinds[j + 1];
        tiefbau_p.kinds[tiefbau_p.nkind - 1] = c; return c;
    }
    return TIEFBAU_CHAMBER;
}
static bool tiefbau_site(int z, int f, bool big, Spot *best)        /* rock for a wing, far from where one comes down */
{
    static const int W[7] = { 7, 6, 5, 5, 4, 4, 3 }, H[7] = { 5, 4, 5, 4, 4, 3, 3 }; int far = -1; Spot s;
    for (int q = big ? 0 : 2, tries = 0; q < 7 && tries < (far < 0 ? 9 : 3); q++) {
        if (!b_spot(1, 1, 21, 21, z, W[q], H[q], &s)) continue;
        tries++; int d = 99; for (int n = 0; f >= 0 && n < tiefbau_p.nfoot[f]; n++) d = tiefbau_least(d, abs(s.x - tiefbau_p.foot[f][n][0]) + abs(s.y - tiefbau_p.foot[f][n][1]));
        if (d > far) { far = d; *best = s; }
    }
    return far >= 0;
}
static void tiefbau_mark(int x, int y, int z, int d, int sign)      /* b_beside(), but no sign takes the place of another one */
{
    const int e = (d + 1) & 3, i = b_abs(x + DX[e], y + DY[e], z), j = b_abs(x - DX[e], y - DY[e], z);
    if (sign && i >= 0 && j >= 0 && !s_sg[i] && !s_sg[j]) b_beside(x, y, z, d, sign);
}
static void tiefbau_opening(int o, int h, int z, int sign, int gate)
{
    if (gate >= 0) { tiefbau_p.seal[gate] = b_lock(tiefbau_p.what[gate], o, h, z, 0); b_beside(o, h, z, 0, SG_LOCK); return; }
    if (b_cells() > 40 * (s_ndoor + 2) && s_ndoor < 12 && tiefbau_pct(45)) b_door(o, h, z, 0); else b_arch(o, h, z, 0);
    tiefbau_mark(o, h, z, 0, sign);
}
static bool tiefbau_sealwing(int s)
{
    static const char *const NAME[3] = { "Fluegel des ersten Siegels", "Fluegel des zweiten Siegels", "Fluegel des dritten Siegels" };
    const int f = tiefbau_p.at[s], z = tiefbau_p.z[f], gate = tiefbau_p.gate[s]; const bool key = tiefbau_p.what[s] == LK_KEY || tiefbau_p.what[s] == LK_FLOOR; Spot q;
    if (!tiefbau_site(z, f, want.size > 0, &q)) FAIL("zu wenige Fluegel");
    b_beat(NAME[s], s ? 3 : 4, 1);
    const int o = b_spotsite(&q), w = q.w, h = q.d & 1 ? q.x1 - q.x0 + 1 : q.y1 - q.y0 + 1;
    if (want.puzzles && !tiefbau_p.lane && !key && w >= 4 && h >= 3) {      /* a crate onto a switch at the end of its lane */
        tiefbau_opening(o, h, z, SG_PUSH, gate);
        const int r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE); b_use(r, T_NEST); b_way(0, 1, 0, 0, z, R_PLATE); b_crates(tiefbau_p.seal[s], 0, 0, z, 1, w - 2); b_sign(0, -1, z, SG_PUSH); tiefbau_p.lane = true;
    } else {
        const int c = tiefbau_choose(w, h, z);
        tiefbau_opening(o, h, z, tiefbau_sign(c, TIEFBAU_NEST), gate); tiefbau_wing(c, w, h, o, z, TIEFBAU_SEAL, s);
        if (gate < 0 && s_nlift < 5 && tiefbau_pct(60) && !tiefbau_crowded(z, false)) b_findlift(-1, -1, w, h - 1, z, f ? tiefbau_p.z[f - 1] : GROUND, NULL, NULL);        /* a way back of its own */
    }
    if (tiefbau_p.cage >= 0 && s_lock[tiefbau_p.cage].by == BY_NONE && !(s_fl[b_abs(o, h - 1, z)] & F_FIX) && b_stand(o, h - 1, z) && thing_(b_abs(o, h - 1, z)) < 0) b_plate(tiefbau_p.cage, o, h - 1, z);        /* whoever comes in opens the cage */
    if (gate >= 0) b_shut(0, 0, w - 1, h, z);
    b_end();
    return true;
}
static bool tiefbau_wings(void)
{
    int s = 0;
    for (; s < tiefbau_p.nseal; s++) if (tiefbau_p.where[s] == TIEFBAU_WING && !tiefbau_sealwing(s)) return false;
    for (s = 0; s < tiefbau_p.nseal; s++) {                         /* last, for these may open the wings of others */
        if (tiefbau_p.where[s] == TIEFBAU_HEART) b_button(tiefbau_p.seal[s], tiefbau_p.knob[0], tiefbau_p.knob[1], tiefbau_p.zb);
        if (tiefbau_p.where[s] == TIEFBAU_CONTROL) {
            b_site(0, 0, MW, MW, 0, !tiefbau_p.side);
            if (tiefbau_p.what[s] == LK_KEY) b_key(tiefbau_p.seal[s], tiefbau_p.desk[0], tiefbau_p.desk[1], GROUND + 2); else b_press(tiefbau_p.seal[s], tiefbau_p.desk[0], tiefbau_p.desk[1], GROUND + 2, 3);
            b_end();
        }
    }
    return true;
}

static void tiefbau_service(void)                                   /* a passage behind each side wall of the hall, windows to the glass, a way in at both ends */
{
    const int x = 9 - tiefbau_p.hw, y0 = tiefbau_p.h0 + (tiefbau_p.gal ? 0 : 1), y1 = tiefbau_p.h1 - (tiefbau_p.gal ? 0 : 1), z = GROUND;
    if (!tiefbau_p.serve || x < 2) return;
    for (int side = 0; side < 2; side++) {
        b_site(0, 0, MW, MW, 0, side != 0); bool ok = true; int a = -1, b = -1;
        for (int y = y0 - 1; y <= y1 + 1 && ok; y++) for (int q = -1; q < 2 && ok; q++) ok = rock(0, x + q, y, z) && (q || y < y0 || y > y1 || diggable(0, x, y, z));
        for (int y = y0; y <= y1; y++) if (standsat(0, x + 2, y, z) && rock(0, x + 1, y - 1, z) && rock(0, x + 1, y + 1, z)) { if (a < 0) a = y; b = y; }
        if (ok && b - a > 3) {
            b_beat("Gaenge", 1, 1); b_way(x, y0, x, y1, z, R_PLATE); b_arch(x + 1, a, z, 3); b_arch(x + 1, b, z, 3);
            for (int y = a + 2; y < b - 1; y += 2) if (kind(b_abs(x + 2, y, z)) < 0) tiefbau_window(x + 1, y, z, 1);
        }
        b_end();
    }
}
/* ---------------------------------------------------------------- the cage in the hall, what is hidden, and side rooms */
static bool tiefbau_cage(void)
{
    if (tiefbau_p.cage >= 0 || want.safe) return true;
    bool wing = false; for (int s = 0; s < tiefbau_p.nseal; s++) wing |= tiefbau_p.where[s] == TIEFBAU_WING;
    if (!wing) return true;
    const int hw = tiefbau_p.hw, x = 10 - hw, z = GROUND, deep = tiefbau_least(3, x - 1); int row = 0, n = 0;
    if (deep < 2) return true;
    b_site(0, 0, MW, MW, 0, tiefbau_p.side);
    for (int y = tiefbau_p.h0 + 1; y < tiefbau_p.h1; y++) {
        bool ok = true; for (int q = -2; q <= 2 && ok; q++) for (int c = 0; c <= deep + 1 && ok; c++) ok = rock(0, x - c, y + q, z) && (c == 0 || c > deep || q < -1 || q > 1 || diggable(0, x - c, y + q, z));
        for (int q = -1; q <= 1 && ok; q++) ok = standsat(0, x + 1, y + q, z);
        if (ok && lot(&n)) row = y;
    }
    if (n) {
        b_beat("Kaefig", 4, 2);
        tiefbau_p.cage = b_lock(LK_FIELD, x, row, z, 3); b_extra(tiefbau_p.cage);
        b_use(b_room(x - deep, row - 1, x - 1, row + 1, z, 1, R_PLATE), T_NEST); b_shut(x - deep, row - 1, x - 1, row + 1, z);
        tiefbau_window(x, row - 1, z, 1); tiefbau_window(x, row + 1, z, 1);
        b_sign(x, row - 2, z, SG_HOLD); b_sign(x, row + 2, z, SG_HOLD);
    }
    b_end();
    if (n && tiefbau_pct(65)) {                                     /* its twin across the glass has been open for long */
        b_site(0, 0, MW, MW, 0, !tiefbau_p.side); bool ok = true;
        for (int q = -2; q <= 2 && ok; q++) for (int c = 0; c <= deep + 1 && ok; c++) ok = rock(0, x - c, row + q, z) && (c == 0 || c > deep || q < -1 || q > 1 || diggable(0, x - c, row + q, z));
        if (ok && standsat(0, x + 1, row, z)) { b_beat("Lager", 0, 2); b_arch(x, row, z, 3); b_use(b_room(x - deep, row - 1, x - 1, row + 1, z, 1, R_PLATE), T_STORE); tiefbau_window(x, row - 1, z, 1); tiefbau_window(x, row + 1, z, 1); }
        b_end();
    }
    return true;
}
static bool tiefbau_hidden(void)                                    /* a store behind a wall: a crate on a switch or a button elsewhere opens it */
{
    const bool lane = !tiefbau_p.lane; Spot s, c; const int z = tiefbau_p.z[tiefbau_p.nfl > 1 ? tiefbau_rn(2) : 0];
    if (!b_spot(1, 1, 21, 21, z, 1, lane ? 4 : 1, &s)) { if (lane) FAIL("kein Platz fuer ein Kistenraetsel"); return true; }
    const int dx = DX[s.d], dy = DY[s.d], n = lane ? 4 : 1;
    b_way(s.x, s.y, s.x + n * dx, s.y + n * dy, z, R_PLATE); for (int k = 0; k <= n; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) { if (lane) FAIL("kein Platz fuer ein Kistenraetsel"); return true; }
    const int o = b_spotsite(&c); const int l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l);
    b_beat("Lager", 0, 2); tiefbau_wing(TIEFBAU_CHAMBER, 3, 2, o, z, TIEFBAU_STORE, 0); b_shut(0, 0, 2, 2, z); b_end();
    if (lane) { b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); tiefbau_p.lane = true; }
    else b_button(l, s.x + 2 * dx, s.y + 2 * dy, z);
    return true;
}
static int tiefbau_size(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i) && stands(i); return n; }
static int tiefbau_even(int z, int more)                            /* how much of a level has its image across the axis once so many cells are added on one side only; 100 for all but the largest */
{
    const int all = tiefbau_size(z) + more; int twin = 0, most = 0;
    for (int f = -1; f < tiefbau_p.nfl; f++) { const int q = f < 0 ? GROUND : tiefbau_p.z[f]; if (q != z) { const int n = tiefbau_size(q); if (n > most) most = n; } }
    if (all * 100 < most * 95) return 100;
    for (int a = 0; a < AREA; a++) { const int i = z * AREA + a, j = i - 2 * (a % MW) + 22; twin += s_rm[i] && airy(i) && stands(i) && s_rm[j] && airy(j) && stands(j); }
    return twin * 100 / all;
}
static bool tiefbau_link(int z, int x, int y, int d, int n)         /* rock for a passage straight from one open place to another, n cells long? */
{
    const int e = (d + 1) & 3;
    if (!standsat(0, x, y, z) || !standsat(0, x + (n + 1) * DX[d], y + (n + 1) * DY[d], z) || wetc(b_abs(x, y, z)) || thing_(b_abs(x, y, z)) >= 0 || thing_(b_abs(x + (n + 1) * DX[d], y + (n + 1) * DY[d], z)) >= 0) return false;
    for (int q = 1; q <= n; q++) { const int X = x + q * DX[d], Y = y + q * DY[d]; if (!diggable(0, X, Y, z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z)) return false; }
    return true;
}
static bool tiefbau_links(int z)                                    /* one more passage on this level, on both sides of the axis if there is room */
{
    int n = 0, bx = 0, by = 0, bd = 0, bn = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 12; x++) for (int d = 1; d < 3; d++) for (int len = 3; len < 7; len++) {
        if (d == 1 && x + len + 1 > 11 && x + len + 1 != 22 - x) continue;
        if (tiefbau_link(z, x, y, d, len)) { if (lot(&n)) { bx = x; by = y; bd = d; bn = len; } break; }
    }
    if (!n) return false;
    b_beat("Gaenge", 1, 1); b_way(bx + DX[bd], by + DY[bd], bx + bn * DX[bd], by + bn * DY[bd], z, R_PLATE);
    const int mx = 22 - bx, md = (4 - bd) & 3;
    if (tiefbau_link(z, mx, by, md, bn)) b_way(mx + DX[md], by + DY[md], mx + bn * DX[md], by + bn * DY[md], z, R_PLATE);
    return true;
}
static void tiefbau_fill(void)                                      /* side rooms in pairs until the map has its size, narrow ones where there are too few narrow ways */
{
    static const int W[9] = { 7, 6, 5, 5, 4, 5, 3, 4, 3 }, H[9] = { 5, 5, 5, 4, 4, 3, 4, 2, 2 };
    const int nz = tiefbau_p.nfl + 1 + (tiefbau_p.gal || tiefbau_p.form == TIEFBAU_STAND), aim = 41; bool full[2][5][9] = { 0 }; int lo, hi, no = 0, turn = tiefbau_rn(4); b_range(&lo, &hi);
    const int goal = lo + (hi - lo) * (22 + tiefbau_rn(35)) / 100;
    for (int k = 0; k < 80 && no < 2 * nz && (b_cells() < goal || (b_narrow() < aim - 2 && b_cells() < hi - 60)); k++) {
        const int c = (k + turn) % nz, z = c < tiefbau_p.nfl ? tiefbau_p.z[c] : c == tiefbau_p.nfl ? GROUND : GROUND + 2, thin = b_narrow() < aim || (z == GROUND && want.size), single = no >= nz; bool ok = false; Spot s;
        if (!single) b_sym(SYM_X);
        for (int q = thin ? 0 : tiefbau_rn(4); q < 9 && !ok; q++) {
            if (thin && (H[q] < 3 || W[q] < 5) && q < 7) continue;
            if (full[single][c][q] || (single && tiefbau_even(z, W[q] * H[q]) < 83)) continue;
            if (!b_spot(1, 1, 21, 21, z, W[q], H[q], &s)) { full[single][c][q] = true; continue; }
            const int role = !tiefbau_p.peace && z != GROUND + 2 ? TIEFBAU_PEACE : k & 1 ? TIEFBAU_NEST : tiefbau_pct(65) ? TIEFBAU_STORE : TIEFBAU_PEACE, o = b_spotsite(&s);
            int kind_ = role == TIEFBAU_PEACE ? TIEFBAU_CHAMBER : tiefbau_choose(W[q], H[q], z);
            if (thin && W[q] >= 5 && H[q] >= 3) kind_ = H[q] > 3 && tiefbau_pct(55) ? TIEFBAU_CAGES : tiefbau_p.loops < 2 ? TIEFBAU_LOOP : H[q] > 3 ? TIEFBAU_CAGES : TIEFBAU_CHAMBER;
            if (thin && H[q] > 3 && (tiefbau_p.loops > 1 || tiefbau_pct(50))) kind_ = TIEFBAU_DUCTS;
            if (W[q] >= 5 && (H[q] & 1) && W[q] + H[q] > 8 && tiefbau_pct(thin ? 60 : 15)) kind_ = TIEFBAU_SHELVES;
            tiefbau_p.loops += kind_ == TIEFBAU_LOOP; if (role == TIEFBAU_PEACE) tiefbau_p.peace = true;
            b_beat(role == TIEFBAU_NEST ? "Maschinen" : role == TIEFBAU_PEACE ? "Pause" : "Lager", role == TIEFBAU_NEST ? 3 : 0, role == TIEFBAU_NEST ? 1 : 2);
            b_arch(o, H[q], z, 0); tiefbau_mark(o, H[q], z, 0, tiefbau_sign(kind_, role));
            tiefbau_wing(kind_, W[q], H[q], o, z, role, 0);
            b_end(); ok = true; memset(full[0][c], 0, sizeof full[0][c]); memset(full[1][c], 0, sizeof full[1][c]);
        }
        b_sym(SYM_NONE);
        no = ok ? 0 : no + 1;
    }
    /* passages from room to room: they make the ways round and fill what is left of the rock */
    for (int t = 0, miss = 0; t < 24 && miss <= tiefbau_p.nfl && (b_narrow() < aim || b_cells() < goal) && b_cells() < hi - 25; t++) { const int c = (t + turn) % (tiefbau_p.nfl + 1); miss = tiefbau_links(c < tiefbau_p.nfl ? tiefbau_p.z[c] : GROUND) ? 0 : miss + 1; }
    static const int FX[6] = { 8, 14, 9, 13, 9, 13 }, FY[6] = { 1, 1, 2, 2, 0, 0 };         /* first supplies beside those who arrive */
    for (int q = 0, n = 0; q < 6 && n < 2 && tiefbau_p.form != TIEFBAU_STAND; q++) { const int i = b_abs(FX[q], tiefbau_p.y1 - FY[q], GROUND); if (b_stand(FX[q], tiefbau_p.y1 - FY[q], GROUND) && thing_(i) < 0 && !(s_fl[i] & F_FIX)) { b_box(FX[q], tiefbau_p.y1 - FY[q], GROUND, 0, 0); n++; } }
    Figures F;                                                      /* counted as the test does: a few more narrow ways are cheaper than another map */
    for (int t = 0; t < 4; t++) {
        b_figures(&F); if (F.narrow > 32 || F.cells > hi - 15) break;
        for (int c = 0; c <= tiefbau_p.nfl; c++) {
            const int z = c < tiefbau_p.nfl ? tiefbau_p.z[c] : GROUND; Spot s; tiefbau_links(z);
            b_sym(SYM_X); if (((c + t) & 1) && b_spot(1, 1, 21, 21, z, 1, 3, &s)) { b_beat("Gaenge", 1, 1); const int dx = DX[s.d], dy = DY[s.d]; b_way(s.x, s.y, s.x + 3 * dx, s.y + 3 * dy, z, R_PLATE); } b_sym(SYM_NONE);
        }
    }
    /* still too wide: more stairs between the floors, then niches one goes into for what lies at their end */
    for (int t = 0; t < 6 && b_narrow() < aim - 4; t++) {
        const int f = t % tiefbau_p.nfl, z = tiefbau_p.z[f]; Spot s;
        if (t < 3 && f && !tiefbau_crowded(z, true) && b_findclimb(tiefbau_p.foot[f][0][0] < 11 ? 12 : 1, 1, tiefbau_p.foot[f][0][0] < 11 ? 21 : 10, 21, z, tiefbau_p.z[f - 1], 0, NULL, NULL, NULL, NULL)) continue;
        b_sym(SYM_X);
        if (b_spot(1, 1, 21, 21, z, 1, 3, &s)) { b_beat("Gaenge", 1, 1); const int dx = DX[s.d], dy = DY[s.d]; b_way(s.x, s.y, s.x + 3 * dx, s.y + 3 * dy, z, R_PLATE); }
        b_sym(SYM_NONE);
    }
}
/* lamps in the walls of the hall: what glows there and how it is laid out makes one hall another; and pipes that rise in the walls of long passages */
static bool tiefbau_lamp(int x, int y, int z, int d)                /* in the wall one looks at in direction d */
{
    const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3, i = b_abs(x, y, z);
    if (i < 0 || !airy(i) || hard(b_abs(x, y, z - 1)) || !rock(0, X, Y, z) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X, Y, z + 1) || !hard(b_abs(X, Y, z - 1)) || s_sg[b_abs(X, Y, z)] || backof(b_abs(X, Y, z))) return false;
    if ((!rock(0, X + DX[e], Y + DY[e], z) && kind(b_abs(X + DX[e], Y + DY[e], z)) != B_REPEL) || (!rock(0, X - DX[e], Y - DY[e], z) && kind(b_abs(X - DX[e], Y - DY[e], z)) != B_REPEL)) return false;
    for (int q = 0; q < 4; q++) { const int j = b_abs(X + DX[q], Y + DY[q], z); if (q != ((d + 2) & 3) && kind(j) != B_REPEL && !hard(j)) return false; }
    tiefbau_window(X, Y, z, 1);
    return true;
}
static void tiefbau_lamps(void)
{
    const int hw = tiefbau_p.hw, h0 = tiefbau_p.h0, h1 = tiefbau_p.h1, hh = tiefbau_p.hh, far = 1 + tiefbau_rn(5), side = tiefbau_rn(4), top = GROUND + (tiefbau_p.form == TIEFBAU_YARD ? tiefbau_p.top - GROUND : hh) - 1, hi = top - (tiefbau_p.exit == TIEFBAU_HIGH ? 0 : tiefbau_rn(2));
    for (int x = 12 - hw; x <= 10 + hw; x++) {
        const int dx = abs(x - 11);
        if (far == 1 && hi > GROUND + 1) tiefbau_lamp(x, h0, hi, 0);                                    /* a band */
        if (far == 2 && dx % 3 == 2) for (int z = top; z > GROUND + 1; z--) tiefbau_lamp(x, h0, z, 0);        /* upright strips */
        if (far == 3 && dx < 2) for (int z = top; z > GROUND + 2; z--) tiefbau_lamp(x, h0, z, 0);              /* a large eye over the gate */
        if (far == 4 && !((dx + top) & 1)) tiefbau_lamp(x, h0, top, 0);                                      /* dots */
        if (far == 5 && dx > hw - 3) for (int z = top; z > GROUND + 1; z--) tiefbau_lamp(x, h0, z, 0);         /* two towers of light in the corners */
    }
    for (int s = 0; s < 2; s++) for (int y = h0 + 1; y < h1; y++) {
        const int x = s ? 11 + hw : 11 - hw, d = s ? 1 : 3, k = y - h0;
        if (side == 1 && k % 3 == 1) for (int z = top; z > GROUND + 1; z--) tiefbau_lamp(x, y, z, d);
        if (side == 2) tiefbau_lamp(x, y, top, d);
        if (side == 3 && !(k & 1)) tiefbau_lamp(x, y, top - 1, d);
    }
}
static void tiefbau_risers(void)
{
    halls();
    for (int f = -1; f < tiefbau_p.nfl; f++) {
        const int z = f < 0 ? GROUND : tiefbau_p.z[f];
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
            const int i = ci(x, y, z); if (!standsat(0, x, y, z) || s_hall[i] || !s_rm[i] || (s_fl[i] & F_SKY)) continue;
            for (int d = (x + y) & 3, n = 0; n < 4; n++, d = (d + 1) & 3) {
                const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3; if (!diggable(0, X, Y, z) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z) || !rock(0, X, Y, z + 1)) continue;
                bool near = false; for (int b = -4; b <= 4 && !near; b++) for (int a = -4; a <= 4 && !near; a++) { const int j = ci(x + a, y + b, z); near = j >= 0 && (abs(a) < 2 || abs(b) < 2) && (kind(j) == B_PIPE || s_sg[j]); }
                if (!near) { b_clear(X, Y, X, Y, z, z); b_put(X, Y, z, 1, P_PIPE); }
                break;
            }
        }
    }
}
static bool tiefbau_build(void)
{
    static const int PAIR[6][2] = { { 12, 5 }, { 10, 3 }, { 18, 5 }, { 9, 5 }, { 12, 15 }, { 11, 3 } };            /* what lives in the dark, and what was built to work there */
    if (!tiefbau_plan()) FAIL("Halle passt nicht");
    const int p = tiefbau_rn(6); if (want.water == 2 && tiefbau_pct(35)) b_family(PAIR[p][0], 17); else b_family(PAIR[p][0], PAIR[p][1]);
    for (int z = GROUND; z < GROUND + 3; z += 2) { b_shut(0, 0, 22, 0, z); b_shut(0, 22, 22, 22, z); b_shut(0, 0, 0, 22, z); b_shut(22, 0, 22, 22, z); }
    tiefbau_hall();
    if (tiefbau_p.form == TIEFBAU_FRONT) { tiefbau_front(); tiefbau_yard(); }
    if (tiefbau_p.form != TIEFBAU_STAND) for (int y = tiefbau_p.y1 - 3; y <= tiefbau_p.y1; y++) for (int x = 9; x <= 13; x++) b_keep(x, y, GROUND);        /* no stairs come up under the feet of those who arrive */
    for (int f = 0; f < tiefbau_p.nfl; f++) tiefbau_floor(f);
    tiefbau_shaft();
    tiefbau_dive();
    tiefbau_sluice();
    if (tiefbau_p.gal && !tiefbau_gallery()) return false;
    tiefbau_posts();
    tiefbau_bottom();
    tiefbau_service();
    for (int f = 0; f < tiefbau_p.nfl; f++) { tiefbau_circuit(f); if (tiefbau_p.lack > 0) tiefbau_sump(f); }
    if (!tiefbau_p.serve) tiefbau_cage();
    for (int f = 0; f < tiefbau_p.nfl; f++) if (!tiefbau_ways(f)) return false;
    if (!tiefbau_wings()) return false;
    if (tiefbau_p.cage >= 0 && s_lock[tiefbau_p.cage].by == BY_NONE) FAIL("Kaefig ohne Schalter");
    if (want.puzzles && !tiefbau_hidden()) return false;
    const int y = tiefbau_p.form == TIEFBAU_STAND ? tiefbau_p.f + 1 : tiefbau_p.y1, z = tiefbau_p.form == TIEFBAU_STAND ? GROUND + 2 : GROUND;
    b_start(10, y - 1, 12, y, z, 0);
    tiefbau_fill();
    if (!s_nlift) for (int f = tiefbau_p.nfl - 1; f >= 0 && !s_nlift; f--) b_findlift(1, 1, 21, 21, tiefbau_p.z[f], f ? tiefbau_p.z[f - 1] : GROUND, NULL, NULL);
    tiefbau_lamps(); tiefbau_risers();
    b_niches(7, SG_RAYS);
    if (tiefbau_p.drown && b_wet(want.water + 1) < b_by(12, 12, 24, want.water)) FAIL("die unterste Sohle laeuft nicht voll");
    return b_ok();
}
