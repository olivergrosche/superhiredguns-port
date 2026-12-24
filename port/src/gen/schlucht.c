/* The gorge: a broken bridge over a deep cut in the rock, the exit and its guards in plain sight on the other side.
 *
 * THE MISSION   one arrives at the head of the bridge and sees across the gap: columns, guards, the lit niche of the exit. Pieces of the bridge are missing. Every seal that is broken
 *               somewhere in the rock pushes one of them in, and one sees it on every way back, for all ways come out at the gorge again: halls in the rock behind the terrace, caves
 *               at the bottom, a high footbridge that crosses it all, vaults deep below. A shelter to rest beside the bridge, then over it, to the guards.
 * WHAT CHANGES  the course of the gorge (straight, slanting, winding; an elbow; a chasm that begins in the middle; a round basin with the exit on a rock in its middle; two arms with a
 *               rock between them and two bridges), its width, its depth, where the bridge lies, the river or its dry bed with fords, the terrace that follows the edge, the path down the
 *               rock face, the high footbridge, and in which rock there is room for which halls: they are cut to the shape of what the gorge has left.
 * HOW           gorge, river, bridge; the shelter; the wings, one for every seal; a gallery with windows over the gorge; the hidden store behind a crate; then side rooms, passages,
 *               blocks of fallen rock and hollows in the walls until the map has the size and the narrow ways the sliders ask for. Whatever is added is asked at once whether the map still
 *               works (schlucht_sound: solution, no traps, no way round a seal, also for somebody who jumps and swims), and taken back when it does not (schlucht_save, schlucht_undo). */

enum { SCHLUCHT_LONG, SCHLUCHT_ELBOW, SCHLUCHT_HEAD, SCHLUCHT_BASIN, SCHLUCHT_FORK };       /* courses */
enum { SCHLUCHT_ROCK, SCHLUCHT_CUT, SCHLUCHT_LAND, SCHLUCHT_GOAL, SCHLUCHT_ISLE };          /* what a cell of the plan is */
enum { SCHLUCHT_HALL, SCHLUCHT_CELLS, SCHLUCHT_RING, SCHLUCHT_CAVE, SCHLUCHT_ROOMS, SCHLUCHT_LAKE, SCHLUCHT_LOOP, SCHLUCHT_CHAMBER };      /* plans of the spaces in the rock */
typedef struct { int x, y, d, n; } SchluchtLink;                    /* a straight way out of a space: its first cell in the rock, the direction, how many cells to dig */
static struct {
    int form, by, x0, x1, gh, gd;   /* the row of the bridge, the first and last column of the gorge in it; the goal: half its width, its depth */
    int cut, isle;                  /* where the second arm begins (fork), 0 = one arm; half the length of the rock between them */
    int f, m, h, h2, d, d2;         /* levels: floor of the gorge, ledge on the way down, high footbridge, halls above it, vaults, lower vaults; 0 = none */
    int bed, q; bool lake;          /* the river: how many levels deep, how many quarters of water; a lake in a cave */
    int nb, nseal, seal[8], what[8];        /* pieces of the bridge, all locks on the way to the exit: the pieces first, then the gate */
    int nall, inner, of[8]; bool gated; int known;     /* with the locks inside the wings, behind which a solution lies: how many of those may still come, whose solution they guard; the wing built last has one; how many solutions had been looked for when all of them were found last */
    int need, gorge, dead, lane;    /* the size of the great hall that has to be somewhere; the room of the gorge; blind ends dug so far; where the crate is pushed */
    int far, at, store, hoard;      /* how many steps from the arrival a solution has to lie at least; where the last one was put; the lock of the hidden store + 1 and its room */
    int rings, combs;               /* plain rings and long passages with cells so far: one of each is enough */
    int posts;                      /* columns in rows in the largest space that has any */
    int least, most, used; uint32_t plan;   /* how many levels there have to be, may be, are planned, and which */
    bool wide;                      /* what was built last lies open to the air or has water: somebody who jumps and swims is asked, too */
    int sx, sy, sd;                 /* the head of the path down, its direction */
    uint8_t a[MW][MW], side[MW][MW], step[MW][MW];     /* the plan; 1 = the side of the arrival, 2 = beyond; path down the rock face: level + 1 */
} schlucht_p;

static int schlucht_rn(int n) { return n < 2 ? 0 : b_rn(n); }
static int schlucht_span(int a, int b) { return b <= a ? a : a + schlucht_rn(b - a + 1); }
static bool schlucht_pct(int p) { return b_pct(p); }
static int schlucht_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int schlucht_at(int x, int y) { return x < 1 || y < 1 || x > 21 || y > 21 ? SCHLUCHT_ROCK : schlucht_p.a[y][x]; }

/* ---------------------------------------------------------------- the plan */
static void schlucht_level(int z) { if (!(schlucht_p.plan >> z & 1)) { schlucht_p.plan |= 1u << z; schlucht_p.used++; } }
static void schlucht_levels(void)
{
    const int size = want.size, lev = want.levels, wet = want.water, depth = b_by(2, 3, 4, lev) + schlucht_rn(2);
    const bool plain = want.safe, either = schlucht_pct(50);        /* the air over the gorge costs room: a large map with few levels needs the vaults below it */
    bool deep = size || lev || schlucht_pct(60), low = size == 2 || (size && !lev && either), high = lev == 2 || (lev && schlucht_pct(60)) || (size == 1 && !lev && !either), top = false, dry = false; int more[6] = { 0, 1, 2, 3, 4, 5 };
    schlucht_p.least = b_by(3, 5, 7, lev); schlucht_p.most = b_by(4, 6, 9, lev); schlucht_p.f = GROUND - depth;
    if (lev == 2) schlucht_p.m = GROUND - 2;
    int used = 2 + deep + high + low + (schlucht_p.m > 0);
    if (wet && deep && (used >= schlucht_p.most || schlucht_pct(35))) schlucht_p.bed = 2;       /* the bed of the river lies as deep as the vaults */
    else if (wet) { schlucht_p.bed = 1; used++; }
    b_mix(more, 6);
    for (int k = 0; k < 12 && used < schlucht_p.most; k++) {
        const bool also = !plain && k < 6 && schlucht_pct(40);
        if (used >= schlucht_p.least && !also) continue;
        switch (more[k % 6]) {
        case 0: if (!high) { high = true; used++; } break;
        case 1: if (!deep) { deep = true; used++; } break;
        case 2: if (deep && !low && !schlucht_p.lake && lev) { low = true; used++; } break;
        case 3: if (!schlucht_p.bed) { schlucht_p.bed = 1; dry = true; used++; } break;
        case 4: if (high && !top && lev) { top = true; used++; } break;
        default: if (wet && deep && !low && !schlucht_p.lake && lev) { schlucht_p.lake = true; used++; }
        }
    }
    static const int QUARTERS[3][3] = { { 0, 0, 0 }, { 0, 2, 4 }, { 0, 6, 8 } }; const int less = schlucht_rn(2);
    schlucht_p.q = dry ? 0 : QUARTERS[schlucht_p.bed][wet] + (wet == 1 && schlucht_p.bed == 1 ? less : 0);
    if (high) schlucht_p.h = GROUND + 2 + (lev == 2 && !top && less);
    if (top) schlucht_p.h2 = schlucht_p.h + 3;
    if (deep) schlucht_p.d = schlucht_p.f - 2 - (schlucht_p.bed == 1);
    if (deep && !low && !schlucht_p.lake && schlucht_p.bed != 2 && schlucht_p.d > 4 && schlucht_pct(40)) schlucht_p.d--;
    if (low && schlucht_p.d > 2) schlucht_p.d2 = schlucht_p.d - 2;
    if (schlucht_p.d2 > 2 && lev && schlucht_pct(40)) schlucht_p.d2--;
    if (schlucht_p.lake && schlucht_p.d < 3) schlucht_p.lake = false;
    const int all[9] = { GROUND, schlucht_p.f, schlucht_p.m, schlucht_p.h, schlucht_p.h2, schlucht_p.d, schlucht_p.d2, schlucht_p.bed ? schlucht_p.f - schlucht_p.bed : 0, schlucht_p.lake ? schlucht_p.d - 1 : 0 };
    for (int k = 0; k < 9; k++) if (all[k]) schlucht_level(all[k]);
}
static void schlucht_plan(void)
{
    memset(&schlucht_p, 0, sizeof schlucht_p);
    static const int FORMS[8] = { SCHLUCHT_LONG, SCHLUCHT_LONG, SCHLUCHT_LONG, SCHLUCHT_ELBOW, SCHLUCHT_ELBOW, SCHLUCHT_HEAD, SCHLUCHT_BASIN, SCHLUCHT_FORK };
    static const int KINDS[4] = { LK_KEY, LK_FIELD, LK_KEY, LK_SWITCH };       /* never a wall: one is to see the exit from the first moment on */
    schlucht_p.form = want.safe ? SCHLUCHT_LONG : FORMS[schlucht_rn(8)];
    schlucht_p.nseal = b_by(1, 2, 3, want.puzzles); if (schlucht_p.nseal == 1 && want.size && schlucht_pct(50)) schlucht_p.nseal = 2;
    if (want.safe) schlucht_p.nseal = 1;
    schlucht_p.nb = schlucht_p.nseal == 1 || (schlucht_p.nseal == 2 && schlucht_pct(35)) ? 1 : 2;
    for (int k = 0; k < schlucht_p.nseal; k++) schlucht_p.what[k] = k < schlucht_p.nb ? LK_FLOOR : KINDS[schlucht_rn(4)];
    static const int LOCKS[3][3] = { { 1, 2, 3 }, { 2, 3, 4 }, { 3, 4, 5 } };      /* by puzzles and size: the more of them, the longer the way */
    schlucht_p.nall = schlucht_p.nseal; schlucht_p.inner = want.safe ? 0 : schlucht_lim(LOCKS[want.puzzles][want.size] - schlucht_p.nseal, 0, 3);
    const bool gate = schlucht_p.nseal > schlucht_p.nb;
    /* where the bridge lies and how far it reaches */
    const int wd = (schlucht_p.nb == 2 ? 5 : 4) + schlucht_rn(3), more = schlucht_rn(3); int odd = schlucht_rn(2);
    schlucht_p.gh = 2 + schlucht_rn(2); schlucht_p.by = schlucht_span(8, 14); schlucht_p.x0 = schlucht_span(7, 16 - gate - wd);
    if (schlucht_p.form == SCHLUCHT_ELBOW) { schlucht_p.by = schlucht_span(5, 7); schlucht_p.gh = 2; }
    if (schlucht_p.form == SCHLUCHT_HEAD) schlucht_p.by = schlucht_span(10, 14);
    if (schlucht_p.form == SCHLUCHT_BASIN) { schlucht_p.x0 = 6 + odd; schlucht_p.by = schlucht_span(8, 13); }
    if (schlucht_p.form == SCHLUCHT_FORK) { if (gate) odd = 0; schlucht_p.x0 = 5 + odd; schlucht_p.cut = schlucht_p.x0 + 7; schlucht_p.isle = schlucht_span(2, 3); }
    schlucht_p.x1 = schlucht_p.x0 + (schlucht_p.cut ? 11 : schlucht_p.form == SCHLUCHT_BASIN && wd > 6 ? 6 : wd) - 1;
    schlucht_p.gd = schlucht_p.form == SCHLUCHT_BASIN ? 4 - gate : schlucht_lim(19 - gate - schlucht_p.x1, 3, 3 + more);
    schlucht_p.need = want.size ? 84 : 48;
    schlucht_levels();
}

/* ---------------------------------------------------------------- the course of the gorge, on paper */
static void schlucht_stamp(int x, int y, int w) { for (int b = y - w / 2; b < y - w / 2 + w; b++) for (int a = x - w / 2; a < x - w / 2 + w; a++) if (a > 0 && b > 0 && a < 22 && b < 22) schlucht_p.a[b][a] = SCHLUCHT_CUT; }
static void schlucht_course(int x0, int y0, int x1, int y1, int w0, int w1)
{
    const int ax = abs(x1 - x0), ay = abs(y1 - y0), n = ax > ay ? ax : ay;
    for (int k = 0; k <= n; k++) schlucht_stamp(n ? x0 + (x1 - x0) * k / n : x0, n ? y0 + (y1 - y0) * k / n : y0, n ? w0 + (w1 - w0) * k / n : w0);
}
static bool schlucht_near(int x, int y, int what) { for (int d = 0; d < 4; d++) if (schlucht_at(x + DX[d], y + DY[d]) == what) return true; return false; }
static void schlucht_draw(void)
{
    const int by = schlucht_p.by, x0 = schlucht_p.x0, x1 = schlucht_p.x1, gh = schlucht_p.gh, cb = (x0 + x1 + 1) / 2, wd = x1 - x0 + 1, wn = schlucht_span(4, 6), ws = schlucht_span(4, 6);
    int a = schlucht_span(-6, 5), b = schlucht_span(-6, 5); const int cn = schlucht_lim(cb + a, 4, 18), cs = schlucht_lim(cb + b, 4, 18), more = schlucht_rn(3), bend = schlucht_rn(3);
    switch (schlucht_p.form) {
    case SCHLUCHT_ELBOW: {                                          /* round the corner where the goal stands */
        const int ry = by + gh + 5 + (more > 1);
        schlucht_course(schlucht_lim(cn, cb - 2, cb + 2), 0, cb, by, wn, wd); schlucht_course(cb, by, cb, ry, wd, 5); schlucht_course(cb, ry, 22, ry + bend, 5, ws);
        break; }
    case SCHLUCHT_HEAD: {                                           /* it begins under a wall of rock, wide, and leaves to the south */
        const int top = schlucht_span(3, by - 5);
        schlucht_course(cb, top + 2, cb, by, 6 + more, wd); schlucht_course(cb, by, cs, 22, wd, ws);
        break; }
    case SCHLUCHT_BASIN: {                                          /* all round the rock of the goal, one or two ways out of it */
        const int gx = x1 + 6, y0 = by - gh - 3 - (more > 1); const bool two = schlucht_pct(50); a = schlucht_span(6, 16); b = schlucht_span(6, 16);
        for (int y = y0; y <= by + gh + 3; y++) for (int x = x0; x <= (gx + 3 > 21 ? 21 : gx + 3); x++) if (y > 0 && y < 22) schlucht_p.a[y][x] = SCHLUCHT_CUT;
        if (by > 11 || two) schlucht_course(cb + 3, by - gh - 2, a, 0, 5, 4);
        if (by <= 11 || two) schlucht_course(cb + 3, by + gh + 2, b, 22, 5, 4);
        break; }
    case SCHLUCHT_FORK: {
        const int is = schlucht_p.isle, c2 = schlucht_p.cut + 1, mid = x0 + 5; const bool spit = schlucht_pct(45);
        for (int y = by - is - 2; y <= by + is + 2; y++) for (int k = 0; k < 4; k++) schlucht_p.a[y][x0 + k] = schlucht_p.a[y][schlucht_p.cut + k] = SCHLUCHT_CUT;
        schlucht_course(x0 + 1, by + is + 2, c2, by + is + 2, 4, 4); schlucht_course(mid, by + is + 3, schlucht_lim(cs, 7, 15), 22, 6, ws);
        if (!spit) { schlucht_course(x0 + 1, by - is - 2, c2, by - is - 2, 4, 4); schlucht_course(mid, by - is - 3, schlucht_lim(cn, 7, 15), 0, 6, wn); }
        break; }
    default: schlucht_course(cn, 0, cb, by - 2, wn, wd); schlucht_course(cb, by - 2, cb, by + 2, wd, wd); schlucht_course(cb, by + 2, cs, 22, wd, ws);
    }
    /* water does not cut along a ruler */
    static uint8_t t[MW][MW]; memcpy(t, schlucht_p.a, sizeof t);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (abs(y - by) > gh + 1 && !t[y][x] && schlucht_near(x, y, SCHLUCHT_CUT) && schlucht_pct(28)) t[y][x] = SCHLUCHT_CUT;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (t[y][x]) {        /* but it leaves few notches with nothing in them */
        int n = 0; for (int d = 0; d < 4; d++) { const int X = x + DX[d], Y = y + DY[d]; n += X > 0 && Y > 0 && X < 22 && Y < 22 && t[Y][X]; }
        if (n < 2 && schlucht_pct(100 - 30 * want.gear)) t[y][x] = SCHLUCHT_ROCK;
    }
    memcpy(schlucht_p.a, t, sizeof t);
    /* the bridge and both its heads */
    for (int y = by - gh; y <= by + gh; y++) for (int x = x0 - 3; x <= x1 + 1; x++) if (x > 1) schlucht_p.a[y][x] = x < x0 || x > x1 ? SCHLUCHT_ROCK : SCHLUCHT_CUT;
    const int back = schlucht_p.form == SCHLUCHT_BASIN ? x1 + 6 : x1 + schlucht_p.gd + 3;
    for (int y = by - gh - (schlucht_p.form != SCHLUCHT_BASIN); y <= by + gh + (schlucht_p.form != SCHLUCHT_BASIN); y++) for (int x = x1 + 1; x <= back && x < 22; x++) schlucht_p.a[y][x] = SCHLUCHT_ROCK;
    for (int y = by - gh; y <= by + gh; y++) for (int x = x1 + 1; x <= x1 + schlucht_p.gd; x++) {
        const bool corner = abs(y - by) == gh && (x == x1 + schlucht_p.gd || (gh > 2 && x == x1 + 1));
        if (!corner || schlucht_p.form == SCHLUCHT_BASIN || schlucht_pct(40)) schlucht_p.a[y][x] = SCHLUCHT_GOAL;
    }
    if (schlucht_p.form == SCHLUCHT_BASIN) for (int y = by - gh; y <= by + gh; y++) for (int x = x1 + schlucht_p.gd + 1; x <= back; x++) if (abs(y - by) > 1) schlucht_p.a[y][x] = SCHLUCHT_GOAL;
    if (schlucht_p.cut) for (int y = by - schlucht_p.isle; y <= by + schlucht_p.isle; y++) for (int x = x0 + 4; x <= x0 + 6; x++) schlucht_p.a[y][x] = SCHLUCHT_ISLE;
}
/* the two sides: whatever one gets to from the head of the bridge without crossing the gorge */
static void schlucht_sides(void)
{
    static int q[AREA]; int h = 0, t = 0; const int by = schlucht_p.by, x0 = schlucht_p.x0, line = schlucht_p.form == SCHLUCHT_HEAD ? (x0 + schlucht_p.x1) / 2 : schlucht_p.form == SCHLUCHT_FORK ? x0 + 4 : 99;
    memset(schlucht_p.side, 0, sizeof schlucht_p.side);
    schlucht_p.side[by][x0 - 1] = 1; q[t++] = by * MW + x0 - 1;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (x < 1 || y < 1 || x > 21 || y > 21 || x > line || schlucht_p.side[y][x] || schlucht_p.a[y][x] == SCHLUCHT_CUT || schlucht_p.a[y][x] > SCHLUCHT_LAND) continue; schlucht_p.side[y][x] = 1; q[t++] = y * MW + x; } }
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (!schlucht_p.side[y][x] && schlucht_p.a[y][x] != SCHLUCHT_CUT) schlucht_p.side[y][x] = 2;
}
static bool schlucht_ring(int x, int y)                             /* the terrace stays in one piece without this cell: what lies around it hangs together */
{
    static const int RX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, RY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 }; bool o[8]; int arcs = 0;
    for (int k = 0; k < 8; k++) o[k] = schlucht_at(x + RX[k], y + RY[k]) == SCHLUCHT_LAND;
    for (int k = 0; k < 8; k += 2) arcs += o[k] && !(o[(k + 7) & 7] && o[(k + 6) & 7]);
    return arcs < 2;
}
static void schlucht_onepiece(void)                                 /* the terrace is what hangs together with the head of the bridge */
{
    static uint8_t m[MW][MW]; static int q[AREA]; int h = 0, t = 0; memset(m, 0, sizeof m);
    q[t++] = schlucht_p.by * MW + schlucht_p.x0 - 1; m[schlucht_p.by][schlucht_p.x0 - 1] = 1;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (schlucht_at(x, y) == SCHLUCHT_LAND && !m[y][x]) { m[y][x] = 1; q[t++] = y * MW + x; } } }
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_p.a[y][x] == SCHLUCHT_LAND && !m[y][x]) schlucht_p.a[y][x] = SCHLUCHT_ROCK;
}
static int schlucht_sight(int x, int y, int d) { int n = 0; while (schlucht_at(x += DX[d], y += DY[d]) != SCHLUCHT_ROCK) n++; return n; }
/* everybody looks to where he sees farthest, and that has to be the bridge: where the view to another side is as long, a spur of rock closes it */
static bool schlucht_spurs(void)
{
    const int by = schlucht_p.by;
    for (int k = 0; k < 6; k++) for (int d = 0; d < 4; d++) {
        const int x = schlucht_p.x0 - 3 + (k & 1), y = by - 1 + k / 2, far = schlucht_sight(x, y, 1); int n = 0, best = 0;
        if (d == 1 || schlucht_sight(x, y, d) < far - 1) continue;
        for (int t = 2; t < far - 1; t++) { const int X = x + t * DX[d], Y = y + t * DY[d]; if (schlucht_at(X, Y) == SCHLUCHT_LAND && abs(Y - by) > (d == 3 ? -1 : 2) && schlucht_ring(X, Y) && (b_rn(++n) == 0)) best = t; }
        if (!best) return false;
        schlucht_p.a[y + best * DY[d]][x + best * DX[d]] = SCHLUCHT_ROCK; schlucht_p.side[y + best * DY[d]][x + best * DX[d]] = 1;
    }
    return true;
}
static void schlucht_terrace(void)                                  /* a terrace along the edge, here wide, there a ledge, in some places nothing at all */
{
    static const int WIDTH[3][8] = { { 1, 1, 2, 2, 1, 0, 2, 1 }, { 1, 2, 2, 3, 1, 0, 3, 2 }, { 1, 3, 2, 3, 1, 2, 3, 4 } };
    static uint8_t near[MW][MW]; int t[6][6]; const int by = schlucht_p.by, x0 = schlucht_p.x0;
    for (int b = 0; b < 6; b++) for (int a = 0; a < 6; a++) t[b][a] = WIDTH[want.size][b_rn(8)];
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) near[y][x] = schlucht_p.a[y][x] == SCHLUCHT_CUT ? 0 : 99;
    for (int k = 1; k < 6; k++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (near[y][x] == 99) for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) if (near[y + b][x + a] == k - 1 && y + b > 0 && x + a > 0 && y + b < 22 && x + a < 22) near[y][x] = (uint8_t)k;
    for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) if (schlucht_p.side[y][x] == 1 && near[y][x] <= t[(y + 1) / 4 % 6][(x + 1) / 4 % 6]) schlucht_p.a[y][x] = SCHLUCHT_LAND;
    for (int y = by - 2; y <= by + 2; y++) for (int x = x0 - (abs(y - by) > 1 ? 3 : 4); x < x0; x++) if (x > 0) schlucht_p.a[y][x] = SCHLUCHT_LAND;
    schlucht_onepiece();
}

/* the path down the rock face: flights of stairs along the wall of the gorge, open to it, with a landing half way. The wall is straightened for them where that costs least */
typedef struct { int x, y, d, s, cost; } SchluchtRun;               /* the head, the way down, the side of the wall */
static int schlucht_runlen(int *n1, int *land, int *n2) { *n1 = schlucht_p.m ? GROUND - schlucht_p.m : GROUND - schlucht_p.f; *land = schlucht_p.m ? 3 : 0; *n2 = schlucht_p.m ? schlucht_p.m - schlucht_p.f : 0; return 2 * *n1 + *land + 2 * *n2; }
static int schlucht_runcost(int x, int y, int d, int s)
{
    int n1, land, n2, cost = 0; const int len = schlucht_runlen(&n1, &land, &n2), wx = DX[(d + s) & 3], wy = DY[(d + s) & 3], by = schlucht_p.by;
    if (schlucht_at(x, y) != SCHLUCHT_LAND || abs(y - by) < 2 || (!(d & 1) && (x == schlucht_p.x0 - 3 || x == schlucht_p.x0 - 2))) return 999;       /* nor in line with those who arrive */
    for (int k = 1; k <= len + 1; k++) {
        const int X = x + k * DX[d], Y = y + k * DY[d], c = schlucht_at(X, Y), w = schlucht_at(X + wx, Y + wy), o = schlucht_at(X - wx, Y - wy); const bool under = abs(Y - by) < 2;
        if (X < 1 || Y < 1 || X > 21 || Y > 21 || c > SCHLUCHT_LAND || w > SCHLUCHT_LAND || o > SCHLUCHT_LAND) return 999;
        if (under && (k < 2 * n1 + 2 || X >= schlucht_p.x1 - 1 || c != SCHLUCHT_CUT)) return 999;       /* below the bridge only when it is low enough */
        if (c != SCHLUCHT_CUT && schlucht_p.side[Y][X] != 1) return 999;
        if (k > len) { if (c != SCHLUCHT_CUT) return 999; break; }
        cost += (c != SCHLUCHT_CUT) + (w == SCHLUCHT_CUT) * (under ? 50 : 1) + (o != SCHLUCHT_CUT) * 2;
    }
    return cost;
}
static int schlucht_flow(uint8_t m[MW][MW], uint8_t done[MW][MW], int from, int *q)      /* all cells of the piece that `from` belongs to */
{
    int h = 0, t = 0; done[from / MW][from % MW] = 1; q[t++] = from;
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (m[y][x] && !done[y][x]) { done[y][x] = 1; q[t++] = y * MW + x; } } }
    return t;
}
static bool schlucht_whole(void)                                    /* the bottom of the gorge is still one piece, but for small corners */
{
    static uint8_t m[MW][MW], done[MW][MW]; static int q[AREA]; int all = 0, most = 0; memset(m, 0, sizeof m); memset(done, 0, sizeof done);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) all += m[y][x] = schlucht_p.a[y][x] == SCHLUCHT_CUT && !schlucht_p.step[y][x];
    for (int k = 0; k < AREA; k++) if (m[k / MW][k % MW] && !done[k / MW][k % MW]) { const int t = schlucht_flow(m, done, k, q); if (t > most) most = t; }
    return most > all - 9;
}
static bool schlucht_path(void)
{
    static SchluchtRun r[600]; int n = 0, n1, land, n2; const int len = schlucht_runlen(&n1, &land, &n2);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) for (int d = 0; d < 4; d++) for (int s = 1; s < 4; s += 2) { const int c = schlucht_runcost(x, y, d, s); if (c < 22 && n < 600) r[n++] = (SchluchtRun){ x, y, d, s, c }; }
    static uint8_t old[MW][MW]; memcpy(old, schlucht_p.a, sizeof old);
    for (int t = 0; t < 12 && n; t++) {
        int best = 999, at_ = 0, num = 0;
        for (int k = 0; k < n; k++) if (r[k].cost < best) best = r[k].cost;
        for (int k = 0; k < n; k++) if (r[k].cost <= best + 2 && (b_rn(++num) == 0)) at_ = k;
        const SchluchtRun q = r[at_]; r[at_] = r[--n];
        const int wx = DX[(q.d + q.s) & 3], wy = DY[(q.d + q.s) & 3];
        for (int k = 1; k <= len; k++) {
            const int X = q.x + k * DX[q.d], Y = q.y + k * DY[q.d], a = k <= 2 * n1 ? GROUND - (k + 1) / 2 : k <= 2 * n1 + land ? schlucht_p.m : schlucht_p.m - (k - 2 * n1 - land + 1) / 2;
            schlucht_p.a[Y][X] = SCHLUCHT_CUT; schlucht_p.step[Y][X] = (uint8_t)(a + 1);
            if (schlucht_p.a[Y + wy][X + wx] == SCHLUCHT_CUT) { schlucht_p.a[Y + wy][X + wx] = SCHLUCHT_ROCK; schlucht_p.side[Y + wy][X + wx] = 1; }
        }
        schlucht_onepiece();
        if (schlucht_p.a[q.y][q.x] == SCHLUCHT_LAND && schlucht_whole()) { schlucht_p.sx = q.x; schlucht_p.sy = q.y; schlucht_p.sd = q.d; return true; }
        memcpy(schlucht_p.a, old, sizeof old); memset(schlucht_p.step, 0, sizeof schlucht_p.step);
    }
    return false;
}

static bool schlucht_descent(void)
{
    if (schlucht_path()) return true;
    if (!schlucht_p.m) return false;
    schlucht_p.plan &= ~(1u << schlucht_p.m); schlucht_p.used--; schlucht_p.m = 0;       /* no room for a landing */
    return schlucht_path();
}

/* ---------------------------------------------------------------- the river */
static bool schlucht_calm(int x, int y)                             /* banks on both sides: nothing but gorge around */
{
    for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) if (schlucht_at(x + a, y + b) != SCHLUCHT_CUT || schlucht_p.step[y + b][x + a]) return false;
    return x > 1 && y > 1 && x < 21 && y < 21;
}
static bool schlucht_river(int seal, int area)
{
    (void)seal; (void)area; schlucht_p.wide = true;
    static uint8_t m[MW][MW], done[MW][MW]; const int bed = schlucht_p.bed, by = schlucht_p.by; int ford[6];
    memset(m, 0, sizeof m); memset(done, 0, sizeof done);
    for (int k = 0; k < 6; k++) ford[k] = schlucht_span(2, 6) + 7 * (k % 3);        /* three rows and three columns where one gets across */
    ford[1] = by + (schlucht_pct(50) ? 2 : -2);
    const int less = schlucht_rn(2) * 2; const bool two = bed > 1 || schlucht_pct(60);
    if (two) { ford[less] = ford[1]; ford[3 + less] = ford[4]; }    /* long stairs need long pieces, and a river is no row of basins */
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const bool lies = schlucht_p.form == SCHLUCHT_ELBOW ? x > schlucht_p.x1 + 1 : schlucht_p.form == SCHLUCHT_BASIN && x > schlucht_p.x1 + 1 && abs(y - by) <= schlucht_p.gh + 5;     /* here it flows from west to east */
        m[y][x] = schlucht_calm(x, y) && !(y == by && x > schlucht_p.x0 && x < schlucht_p.x1) && !(lies ? x == ford[3] || x == ford[4] || x == ford[5] : y == ford[0] || y == ford[1] || y == ford[2]);
    }
    for (int pass = 0; pass < 3; pass++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (m[y][x] && !((m[y][x - 1] || m[y][x + 1]) && (m[y - 1][x] || m[y + 1][x])) && !(m[y - 1][x] && m[y + 1][x]) && !(m[y][x - 1] && m[y][x + 1])) m[y][x] = 0;
    static int q[AREA]; static int from[AREA];
    for (int guard = 0; guard < 20; guard++) {                      /* the banks have to hang together: where they do not, one more ford */
        int h = 0, t = 0, end = -1; static uint8_t s[MW][MW]; memset(s, 0, sizeof s);
        for (int k = 0; k < AREA && !t; k++) if (schlucht_at(k % MW, k / MW) == SCHLUCHT_CUT && !m[k / MW][k % MW]) { q[t++] = k; s[k / MW][k % MW] = 1; from[k] = -1; }
        for (int pass = 0; pass < 2 && end < 0; pass++) {
            const int have = t; if (pass) h = 0;
            while (h < t && end < 0) { const int a = q[h++]; for (int d = 0; d < 4 && end < 0; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d], j = y * MW + x; if (schlucht_at(x, y) != SCHLUCHT_CUT || s[y][x] || (!pass && m[y][x])) continue; s[y][x] = 1; from[j] = pass && h <= have ? -1 : a; q[t++] = j; if (!m[y][x] && pass) end = a; } }
        }
        if (end < 0) break;
        for (int k = end; k >= 0; k = from[k]) m[k / MW][k % MW] = 0;
    }
    for (int pass = 0; pass < 2; pass++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {      /* no bank is straight for long: corners wash away */
        const bool washed = schlucht_pct(50); const int a = m[y][x - 1] ? -1 : 1, b = m[y - 1][x] ? -1 : 1;      /* a true corner, and what lies beside it stays broad */
        if (washed && m[y][x] && m[y][x + a] && m[y + b][x] && !m[y][x - a] && !m[y - b][x] && m[y + b][x + a] && m[y][x + 2 * a] && m[y + 2 * b][x]) m[y][x] = 0;
    }
    for (;;) {                                                      /* too many pieces, or a puddle: the smallest goes, for every one needs its own steps */
        int least = 999, at_ = 0, left = 0; memset(done, 0, sizeof done);
        for (int k = 0; k < AREA; k++) if (m[k / MW][k % MW] && !done[k / MW][k % MW]) { const int t = schlucht_flow(m, done, k, q); left++; if (t < least) { least = t; at_ = k; } }
        if (left < 2 || (left <= (bed > 1 ? 2 : 3) && least > 9)) break;
        memset(done, 0, sizeof done); const int t = schlucht_flow(m, done, at_, q);
        for (int k = 0; k < t; k++) m[q[k] / MW][q[k] % MW] = 0;
    }
    memset(done, 0, sizeof done);
    for (int Y = 1; Y < 22; Y++) for (int X = 1; X < 22; X++) if (m[Y][X] && !done[Y][X]) {       /* piece by piece: each has its own steps, or it is no water */
        const int t = schlucht_flow(m, done, Y * MW + X, q); int n = 0, bx = 0, b_y = 0, bd = 0;
        for (int k = 0; k < t; k++) for (int d = 0; d < 4; d++) {
            const int ex = q[k] % MW + DX[d], ey = q[k] / MW + DY[d]; bool ok = !m[ey][ex] && schlucht_at(ex, ey) == SCHLUCHT_CUT && !schlucht_p.step[ey][ex];
            for (int l = 1; l <= 2 * bed + 1 && ok; l++) { const int x = ex - l * DX[d], y = ey - l * DY[d]; ok = x > 0 && y > 0 && m[y][x]; }
            if (ok && (b_rn(n + 1) == 0)) { bx = ex; b_y = ey; bd = d; }
            n += ok;
        }
        if (!n) { for (int k = 0; k < t; k++) m[q[k] / MW][q[k] % MW] = 0; continue; }
        int pool = 0;
        for (int k = 0; k < t; k++) {                               /* rows of equal length are dug together, the whole of it is one basin */
            const int x = q[k] % MW, y = q[k] / MW; if (!m[y][x] || m[y][x] == 2) continue;
            int a = x, b = x, e = y; while (m[y][a - 1] == 1) a--; while (m[y][b + 1] == 1) b++;
            for (bool more = true; more && e < 20;) { for (int c = a - 1; c <= b + 1; c++) more &= (m[e + 1][c] == 1) == (c >= a && c <= b); e += more; }
            for (int v = y; v <= e; v++) for (int c = a; c <= b; c++) m[v][c] = 2;
            if (schlucht_p.q) {
                const int part = b_pool(a, y, b, e, schlucht_p.f, schlucht_p.q); if (!pool) { pool = part; b_use(pool, T_POOL); continue; }
                Room *whole = &s_room[pool]; for (int l = 1; l <= bed; l++) for (int v = y; v <= e; v++) for (int c = a; c <= b; c++) s_rm[b_abs(c, v, schlucht_p.f - l)] = (uint8_t)pool;
                if (a < whole->x0) whole->x0 = a;
                if (b > whole->x1) whole->x1 = b;
                if (e > whole->y1) whole->y1 = e;
            }
            else { b_use(b_room(a, y, b, e, schlucht_p.f - bed, bed, R_SKY), T_NONE); b_clear(a, y, b, e, schlucht_p.f, schlucht_p.f); for (int v = y; v <= e; v++) for (int c = a; c <= b; c++) b_keep(c, v, schlucht_p.f); }
        }
        if (schlucht_p.q) b_poolsteps(bx, b_y, schlucht_p.f, bd); else b_stairs(bx - 2 * bed * DX[bd], b_y - 2 * bed * DY[bd], schlucht_p.f - bed, bd, bed);
    }
    return true;
}

/* ---------------------------------------------------------------- rock, gorge, terraces */
static void schlucht_rows(int what, int z, int h, unsigned how, int *room)
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_p.a[y][x] == what) {
        int e = x; while (e < 21 && schlucht_p.a[y][e + 1] == what) e++;
        const int r = b_room(x, y, e, y, z, h, how | (*room ? R_ADD : 0)); if (!*room) *room = r;
        x = e;
    }
}
static void schlucht_ground(void)
{
    const int g = GROUND, high = schlucht_p.h2 ? schlucht_p.h2 : schlucht_p.h, base = high ? high + 2 : g + 2; int n1, land, n2;
    /* the rock stands higher than the terrace, stepped and uneven */
    int lump[6][6]; for (int b = 0; b < 6; b++) for (int a = 0; a < 6; a++) lump[b][a] = schlucht_rn(3);
    b_fill(0, 0, 22, 0, g, base + 2); b_fill(0, 22, 22, 22, g, base + 2); b_fill(0, 1, 0, 21, g, base + 2); b_fill(22, 1, 22, 21, g, base + 2);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_p.a[y][x] == SCHLUCHT_ROCK) {
        int top = base + lump[(y + 2) / 4 % 6][(x + 1) / 4 % 6]; bool edge = false;
        for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) edge |= x + a > 0 && y + b > 0 && x + a < 22 && y + b < 22 && schlucht_p.a[y + b][x + a] != SCHLUCHT_ROCK;
        if (edge && schlucht_pct(45)) top = high ? high + 1 : g + 1;
        b_fill(x, y, x, y, g, top);
    }
    b_beat("Ankunft", 0, 1);
    int yard = 0; schlucht_rows(SCHLUCHT_LAND, g, 1, R_SKY, &yard); b_use(yard, T_WAY);
    b_beat("Schluchtgrund", 2, 1);
    schlucht_rows(SCHLUCHT_CUT, schlucht_p.f, g - schlucht_p.f + 1, R_SKY, &schlucht_p.gorge); b_use(schlucht_p.gorge, T_HALL);
    if (schlucht_p.cut) { int isle = 0; schlucht_rows(SCHLUCHT_ISLE, g, 1, R_SKY, &isle); b_use(isle, T_NONE); }
    /* the path down */
    if (schlucht_p.sx) {
        const int d = schlucht_p.sd, up = (d + 2) & 3, len = schlucht_runlen(&n1, &land, &n2), sx = schlucht_p.sx, sy = schlucht_p.sy;
        for (int k = 2 * n1 + 1; k <= 2 * n1 + land; k++) { b_fill(sx + k * DX[d], sy + k * DY[d], sx + k * DX[d], sy + k * DY[d], schlucht_p.f, schlucht_p.m - 1); }
        if (land) { b_way(sx + (2 * n1 + 1) * DX[d], sy + (2 * n1 + 1) * DY[d], sx + (2 * n1 + land) * DX[d], sy + (2 * n1 + land) * DY[d], schlucht_p.m, R_SKY); }
        if (land) b_stairs(sx + len * DX[d], sy + len * DY[d], schlucht_p.f, up, n2);
        b_stairs(sx + 2 * n1 * DX[d], sy + 2 * n1 * DY[d], GROUND - n1, up, n1);
    }
}

/* ---------------------------------------------------------------- the bridge and what waits behind it */
/* a column on the terrace, unless it would close the way: what one can walk on around it has to stay in one piece */
static bool schlucht_column(int x, int y, int h)
{
    static const int RX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, RY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 }; bool o[8]; int arcs = 0;
    if (!b_stand(x, y, GROUND) || (s_fl[b_abs(x, y, GROUND)] & F_KEEP)) return false;
    for (int k = 0; k < 8; k++) o[k] = b_stand(x + RX[k], y + RY[k], GROUND);
    for (int k = 0; k < 8; k += 2) arcs += o[k] && !(o[(k + 7) & 7] && o[(k + 6) & 7]);
    if (arcs > 1) return false;
    b_put(x, y, GROUND, h, P_PIPE);
    return true;
}
static void schlucht_span_(int a, int b, int first, int n)          /* columns a .. b from rock to rock, n pieces of two plates missing, the first of them is seal `first` */
{
    const int g = GROUND, by = schlucht_p.by, wd = b - a + 1; int x = a;
    if (n == 2) {                                                   /* two gaps with a pier between them */
        const int lead = wd - 5 > 0 ? schlucht_rn(wd - 4) : 0; x = a + lead;
        b_fill(x + 2, by, x + 2, by, schlucht_p.f, g - 1);
        b_floor(a, by, b, by, g);
        const int swap = schlucht_rn(2);
        schlucht_p.seal[first + swap] = b_lock(LK_FLOOR, x, by, g, 1); schlucht_p.seal[first + 1 - swap] = b_lock(LK_FLOOR, x + 3, by, g, 1);
    } else {
        x = a + (wd > 2 ? 1 + schlucht_rn(wd - 3) : 0); if (wd < 4) x = a;
        b_floor(a, by, b, by, g);
        if (n) schlucht_p.seal[first] = b_lock(LK_FLOOR, x, by, g, 1);
        if (wd > 5 || !n) b_fill((a + b) / 2 + (n && x <= (a + b) / 2 && x + 1 >= (a + b) / 2 ? (x > a + 1 ? -2 : 2) : 0), by, (a + b) / 2 + (n && x <= (a + b) / 2 && x + 1 >= (a + b) / 2 ? (x > a + 1 ? -2 : 2) : 0), by, schlucht_p.f, g - 1);
    }
    /* what is left of its full width */
    const bool l = b_open(a, by, g) && (C1[b_abs(a, by, g)] & C_FLOOR), r = C1[b_abs(b, by, g)] & C_FLOOR;       /* never beside a gap: that would make it shorter */
    for (int s = -1; s < 2; s += 2) { if (l && schlucht_pct(60)) b_floor(a, by + s, a, by + s, g); if (r && schlucht_pct(60)) b_floor(b, by + s, b, by + s, g); }
}
static void schlucht_bridge(void)
{
    const int g = GROUND, by = schlucht_p.by, x0 = schlucht_p.x0, x1 = schlucht_p.x1, gh = schlucht_p.gh, gd = schlucht_p.gd, tall = 2 + schlucht_rn(2);
    if (schlucht_p.cut) { const int near = schlucht_p.nb > 1 ? 1 : schlucht_rn(2); schlucht_span_(x0, x0 + 3, 0, near); schlucht_span_(schlucht_p.cut, x1, near, schlucht_p.nb - near); }
    else schlucht_span_(x0, x1, 0, schlucht_p.nb);
    b_stain(x0 - 2, by, x0 - 1, by, g);
    /* the goal */
    int r = 0; b_beat("Waechter", 4, 0);
    schlucht_rows(SCHLUCHT_GOAL, g, 1, R_SKY, &r); b_use(r, T_NONE);
    const int e = x1 + gd + 1; const bool gate = schlucht_p.nseal > schlucht_p.nb;
    if (schlucht_p.form == SCHLUCHT_BASIN) b_fill(e, by - 1, x1 + 6, by + 1, g, g + 2);         /* a shrine that stands free on its rock */
    else b_fill(e, by - 1, e + 1 + gate > 21 ? 21 : e + 1 + gate, by + 1, g, g + 2);
    b_exit(e + gate, by, g, 3);
    if (gate) { schlucht_p.seal[schlucht_p.nb] = b_lock(schlucht_p.what[schlucht_p.nb], e, by, g, 1); b_beside(e, by, g, 1, SG_EXIT); }
    b_floor(x1 + 1, by, x1 + gd, by, g);
    for (int s = -1; s < 2; s += 2) {
        for (int x = x1 + 1; x <= x1 + gd; x++) b_keep(x, by, g);
        b_put(x1 + 1, by + 2 * s, g, tall, P_PIPE); if (gd > 3) b_put(x1 + gd - 1, by + 2 * s, g, tall, P_PIPE);
        b_egg(x1 + (gd > 4 ? 3 : 2), by + s, g, 4); if (gd > 3 || want.monsters) b_egg(x1 + gd, by + s, g, 4);
        if (want.monsters > 1 && gh > 2) b_egg(x1 + 2, by + 3 * s, g, 4);
        schlucht_column(x0 - 1, by + 2 * s, tall);
    }
    for (int y = by - gh; y <= by + gh; y++) for (int x = x1 + 1; x <= x1 + gd + 3 && x < 22; x++) b_shut(x, y, x, y, g);
}

/* ---------------------------------------------------------------- spaces in the rock */
static bool schlucht_free(int x, int y, int z) { return diggable(0, x, y, z) && !(s_fl[b_abs(x, y, z)] & F_SHUT); }
/* the largest rectangle of untouched rock in this part of the map, `high` levels free, at most wmax x hmax and about `area` cells; side: 1 only on the side of the arrival, 2 only beyond */
static bool schlucht_box(int side, int x0, int y0, int x1, int y1, int z, int high, int wmin, int hmin, int wmax, int hmax, int area, Box *out)
{
    static int s[MW + 1][MW + 1], m[MW + 1][MW + 1]; int best = 0;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        bool ok = schlucht_free(x, y, z) && (!side || schlucht_p.side[y][x] == side); for (int l = -1; l < high; l++) ok &= z + l < 0 || b_solid(x, y, z + l);
        s[y + 1][x + 1] = s[y][x + 1] + s[y + 1][x] - s[y][x] + ok; m[y + 1][x + 1] = m[y][x + 1] + m[y + 1][x] - m[y][x] + b_solid(x, y, z);
    }
    for (int pass = 0; pass < 2; pass++) { int n = 0; for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int h = hmin; h <= hmax && y + h - 1 <= y1; h++) for (int w = wmin; w <= wmax && x + w - 1 <= x1; w++) {
        const int k = w * h; if (k > area || k * 100 < best * 85) continue;
        if (s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x] != k) break;
        if (m[y + h + 1][x + w + 1] - m[y - 1][x + w + 1] - m[y + h + 1][x - 1] + m[y - 1][x - 1] != (w + 2) * (h + 2)) continue;
        if (!pass) { if (k > best) best = k; } else if (b_rn(++n) == 0) *out = (Box){ x, y, x + w - 1, y + h - 1 };
    } }
    return best > 0;
}
/* what one gets to while all the seals still hold: only what is connected with that is worth a passage */
/* What one gets to is asked again and again while nothing has been built, or what was built has been taken back: then an older answer still holds. */
static struct { bool set; uint32_t mask, c1[CELLS]; uint8_t lk[CELLS], piece[CELLS], gap[CELLS]; int8_t kb[CELLS]; int lifts, locks, vis[CELLS]; } schlucht_last[4]; static int schlucht_next;
static void schlucht_flood(uint32_t mask)
{
    for (int k = 0; k < 4; k++) if (schlucht_last[k].set && schlucht_last[k].mask == mask && schlucht_last[k].lifts == s_nlift && schlucht_last[k].locks == s_nlock && !memcmp(schlucht_last[k].c1, C1, sizeof C1) && !memcmp(schlucht_last[k].lk, s_lk, sizeof s_lk)) {
        memcpy(s_vis, schlucht_last[k].vis, sizeof s_vis); memcpy(s_kb, schlucht_last[k].kb, sizeof s_kb); memcpy(s_piece, schlucht_last[k].piece, sizeof s_piece); memcpy(s_gap, schlucht_last[k].gap, sizeof s_gap); return;
    }
    kinds(); reach(mask, WADE); const int k = schlucht_next; schlucht_next = (k + 1) & 3;
    schlucht_last[k].set = true; schlucht_last[k].mask = mask; schlucht_last[k].lifts = s_nlift; schlucht_last[k].locks = s_nlock; memcpy(schlucht_last[k].c1, C1, sizeof C1); memcpy(schlucht_last[k].lk, s_lk, sizeof s_lk); memcpy(schlucht_last[k].vis, s_vis, sizeof s_vis);
    memcpy(schlucht_last[k].kb, s_kb, sizeof s_kb); memcpy(schlucht_last[k].piece, s_piece, sizeof s_piece); memcpy(schlucht_last[k].gap, s_gap, sizeof s_gap);
}
static bool schlucht_late;                                          /* all wings are there: what lies behind a lock is shut, so what is added may ask with all of them open, and one answer does for everything */
/* Whoever knows how far one came before goes on from there: a new way begins near a changed cell, so only what lies there is looked at again. reach() from the start says the same and takes five times as long. */
static uint8_t schlucht_low[AREA], schlucht_peak[AREA];              /* the lowest and the highest changed cell of every column, MH and 0 = none */
static void schlucht_spread(const uint8_t *from, uint8_t *to, int by, bool least)       /* the least or the most within so many cells */
{
    static uint8_t row[AREA];
    for (int a = 0; a < AREA; a++) { const int x = a % MW; int v = from[a]; for (int d = x < by ? -x : -by; d <= by && x + d < MW; d++) if (least ? from[a + d] < v : from[a + d] > v) v = from[a + d]; row[a] = (uint8_t)v; }
    for (int a = 0; a < AREA; a++) { const int y = a / MW; int v = row[a]; for (int d = y < by ? -y : -by; d <= by && y + d < MW; d++) if (least ? row[a + d * MW] < v : row[a + d * MW] > v) v = row[a + d * MW]; to[a] = (uint8_t)v; }
}
static void schlucht_onward(uint32_t mask, int mode)                /* s_vis holds what was reached before; it grows by what is reached now */
{
    static uint8_t low[AREA], top[AREA], under[AREA]; static int old[CELLS]; int n = 0;
    schlucht_spread(schlucht_low, low, 4, true); schlucht_spread(schlucht_peak, top, 4, false); schlucht_spread(schlucht_low, under, 1, true);      /* one leaps four cells far and three down, and falls as deep as it goes one step ahead */
    open_(mask, mode); s_qn = 0; s_narc = 0;
    for (int z = 0; z < MH; z++) for (int a = 0; a < AREA; a++) {
        const int i = z * AREA + a; if (s_vis[i] < 0) continue;
        if (low[a] < MH && z + 2 >= low[a] && (z <= top[a] + 4 || under[a] < MH)) s_q[s_qn++] = i; else old[n++] = i;
    }
    spread_(0, mode);
    for (int k = 0; k < n; k++) s_q[s_qn++] = old[k];
}
static void schlucht_touch(int i) { const int a = i % AREA, z = cz(i); if (z < schlucht_low[a]) schlucht_low[a] = (uint8_t)z; if (z > schlucht_peak[a]) schlucht_peak[a] = (uint8_t)z; }
static bool schlucht_openedby(uint32_t was, uint32_t now)             /* what is near the locks that have opened; false: ask from the start */
{
    memset(schlucht_low, MH, sizeof schlucht_low); memset(schlucht_peak, 0, sizeof schlucht_peak);
    for (int i = AREA; i < CELLS - AREA; i++) if (s_lk[i] && lockopen(i, now) != lockopen(i, was)) { if (!hard(i + AREA) && !(C1[i + AREA] & C_FLOOR)) return false; schlucht_touch(i); }
    return true;
}
typedef struct { bool set; uint32_t c1[CELLS]; int8_t kb[CELLS]; uint8_t lk[CELLS], lf[CELLS], ow[CELLS], cr[CELLS], gap[CELLS]; } SchluchtMap;
static bool schlucht_grown(const SchluchtMap *o)                    /* where has the map changed since this was noted? */
{
    memset(schlucht_low, MH, sizeof schlucht_low); memset(schlucht_peak, 0, sizeof schlucht_peak);
    if (!o->set) return false;
    for (int i = 0; i < CELLS; i++) {
        if (C1[i] == o->c1[i] && s_lk[i] == o->lk[i] && s_lf[i] == o->lf[i] && s_ow[i] == o->ow[i] && s_gap[i] == o->gap[i] && s_kb[i] == o->kb[i] && s_cr[i] == o->cr[i]) continue;
        if (o->kb[i] != B_WALL || o->lk[i] || s_kb[i] != B_WALL || s_lk[i]) schlucht_touch(i);
    }
    return true;
}
static void schlucht_noted(SchluchtMap *o)
{
    o->set = true; memcpy(o->c1, C1, sizeof C1); memcpy(o->kb, s_kb, sizeof s_kb); memcpy(o->lk, s_lk, sizeof s_lk); memcpy(o->lf, s_lf, sizeof s_lf); memcpy(o->ow, s_ow, sizeof s_ow); memcpy(o->cr, s_cr, sizeof s_cr); memcpy(o->gap, s_gap, sizeof s_gap);
}
static void schlucht_look(void) { schlucht_flood(schlucht_late && s_nlock ? (1u << s_nlock) - 1 : 0); }
static bool schlucht_seen(int x, int y, int z) { const int i = b_abs(x, y, z); return i >= 0 && s_vis[i] >= 0; }
/* b_spot() for many sizes on one level: the rock is surveyed once, and only a wall that one gets to counts */
static int schlucht_hard[MW + 1][MW + 1], schlucht_soft[MW + 1][MW + 1]; static uint8_t schlucht_front[MW][MW];
static void schlucht_survey(int z)
{
    schlucht_look();
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        const bool dug = diggable(0, x, y, z);
        schlucht_hard[y + 1][x + 1] = schlucht_hard[y][x + 1] + schlucht_hard[y + 1][x] - schlucht_hard[y][x] + rock(0, x, y, z);
        schlucht_soft[y + 1][x + 1] = schlucht_soft[y][x + 1] + schlucht_soft[y + 1][x] - schlucht_soft[y][x] + dug;
        schlucht_front[y][x] = dug ? 2 : schlucht_seen(x, y, z) && standsat(0, x, y, z) && !(s_fl[b_abs(x, y, z)] & F_KEEP) && !wetc(b_abs(x, y, z));
    }
}
static int schlucht_sum(int s[MW + 1][MW + 1], int x0, int y0, int x1, int y1) { return s[y1 + 1][x1 + 1] - s[y0][x1 + 1] - s[y1 + 1][x0] + s[y0][x0]; }
static bool schlucht_spot(int z, int w, int h, Spot *s)
{
    int n = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_front[y][x] == 2) for (int d = 0; d < 4; d++) {
        if (schlucht_front[y - DY[d]][x - DX[d]] != 1) continue;
        const int e = (d + 1) & 3;
        for (int side = 0; side < w; side++) {                      /* the opening may lie anywhere along the front */
            const int ax = x + DX[d] - DX[e] * side, ay = y + DY[d] - DY[e] * side, bx = ax + DX[d] * (h - 1) + DX[e] * (w - 1), by = ay + DY[d] * (h - 1) + DY[e] * (w - 1);
            const int x0 = ax < bx ? ax : bx, y0 = ay < by ? ay : by, x1 = ax < bx ? bx : ax, y1 = ay < by ? by : ay;
            if (x0 < 1 || y0 < 1 || x1 > 21 || y1 > 21 || schlucht_sum(schlucht_soft, x0, y0, x1, y1) != w * h || schlucht_sum(schlucht_hard, x0 - 1, y0 - 1, x1 + 1, y1 + 1) != (w + 2) * (h + 2)) continue;
            if (b_rn(++n) == 0) *s = (Spot){ x, y, z, d, x0, y0, x1, y1, w };
        }
    }
    return n > 0;
}
/* rock where a passage may run: it opens neither to the air over the gorge nor to what is meant to stay shut */
static bool schlucht_inner(int x, int y, int z)
{
    if (!schlucht_free(x, y, z)) return false;
    for (int d = 0; d < 4; d++) { const int a = b_abs(x + DX[d], y + DY[d], z); if (a >= 0 && !hard(a) && (!stands(a) || wetc(a) || (s_fl[a] & F_SHUT))) return false; }
    return true;
}
/* the way straight out of a rectangle to something that is reached, the shortest or, with away, the one farthest from ax, ay */
static bool schlucht_link(Box b, int z, bool away, int ax, int ay, SchluchtLink *out)
{
    int best = -999, n = 0;
    for (int y = b.y0; y <= b.y1; y++) for (int x = b.x0; x <= b.x1; x++) for (int d = 0; d < 4; d++) {
        const int e = (d + 1) & 3; int X = x + DX[d], Y = y + DY[d], k = 0;
        if ((X >= b.x0 && X <= b.x1 && Y >= b.y0 && Y <= b.y1) || !b_stand(x, y, z) || thing_(b_abs(x, y, z)) >= 0) continue;
        while (k < 7 && schlucht_free(X, Y, z) && b_solid(X + DX[e], Y + DY[e], z) && b_solid(X - DX[e], Y - DY[e], z)) { X += DX[d]; Y += DY[d]; k++; }
        if (!k || !standsat(0, X, Y, z) || !schlucht_seen(X, Y, z) || (s_fl[b_abs(X, Y, z)] & F_KEEP) || thing_(b_abs(X, Y, z)) >= 0) continue;
        const int v = away ? (abs(x - ax) + abs(y - ay)) * 2 - k : -k * 2;
        if (v > best) { best = v; n = 0; }
        if (v == best && (b_rn(++n) == 0)) *out = (SchluchtLink){ x + DX[d], y + DY[d], d, k };
    }
    return n > 0;
}
/* a passage from what hangs together with x, y to the nearest place on the level that is reached already (or, on the side that is still cut off, to the nearest that is not); few bends, away from other rooms */
static bool schlucht_dig(int x, int y, int z, bool seen)
{
    static uint8_t mine[AREA]; static int dist[AREA * 4], from[AREA * 4], q[AREA * 64]; int h = 0, t = 0, best = -1, r = 0; const int s = b_abs(x, y, z);
    if (hard(s)) b_way(x, y, x, y, z, R_PLATE);
    memset(mine, 0, sizeof mine); mine[s % AREA] = 1; q[t++] = s;
    while (h < t) { const int i = q[h++]; if (stands(i) && i != s && s_rm[i] && (s_vis[i] >= 0) == seen) return true; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !mine[j % AREA] && !hard(j)) { mine[j % AREA] = 1; q[t++] = j; } } }
    static int first[AREA]; const int n = t; memcpy(first, q, (size_t)n * sizeof *q); h = t = 0;
    for (int k = 0; k < AREA * 4; k++) dist[k] = 1 << 28;
    for (int k = 0; k < n; k++) if (stands(first[k]) && airy(first[k]) && !(s_fl[first[k]] & F_FIX)) for (int d = 0; d < 4; d++) { const int j = first[k] % AREA * 4 + d; dist[j] = 0; from[j] = -1; q[t++] = j; }
    while (h < t) {
        const int st = q[h++], i = z * AREA + st / 4, d0 = st & 3;
        if (!mine[st / 4] && !hard(i)) continue;
        for (int d = 0; d < 4; d++) {
            const int j = stepc(i, d); if (j < 0 || mine[j % AREA]) continue;
            const bool goal = !hard(j); int c = 2 + (d != d0 ? 3 : 0);
            if (goal ? !standsat(0, cx(j), cy(j), z) || !s_rm[j] || (s_vis[j] >= 0) != seen || wetc(j) : !schlucht_inner(cx(j), cy(j), z)) continue;
            if (!goal) for (int e = 0; e < 4; e++) { const int a = stepc(j, e); if (a >= 0 && a != i && !hard(a)) c += mine[a % AREA] ? 8 : (s_vis[a] >= 0) == seen ? 1 : 30; }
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
static void schlucht_open(const SchluchtLink *l, int z, int sign, int how)      /* how: 0 a frame, 1 a door, 2 a door that opens only from inside */
{
    const int ex = l->x + (l->n - 1) * DX[l->d], ey = l->y + (l->n - 1) * DY[l->d];
    if (l->n > 1) b_way(l->x, l->y, ex, ey, z, 0);
    if (how == 2) b_oneway(l->x, l->y, z, l->d); else if (how == 1) b_door(l->x, l->y, z, l->d); else b_arch(ex, ey, z, l->d);
    if (sign) b_beside(ex, ey, z, (l->d + 2) & 3, sign);
}
static int schlucht_broad(bool thin)                                 /* b_hall() and b_narrow(), counted once for as long as nothing is built */
{
    static struct { bool set; uint32_t c1[CELLS]; uint8_t rm[CELLS], fl[CELLS]; int hall, thin; } o;
    if (!o.set || memcmp(o.c1, C1, sizeof C1) || memcmp(o.rm, s_rm, sizeof s_rm) || memcmp(o.fl, s_fl, sizeof s_fl)) {
        o.set = true; memcpy(o.c1, C1, sizeof C1); memcpy(o.rm, s_rm, sizeof s_rm); memcpy(o.fl, s_fl, sizeof s_fl);
        o.hall = b_hall(); o.thin = b_narrow();
    }
    return thin ? o.thin : o.hall;
}
static bool schlucht_door(void) { return s_ndoor < 9 && b_cells() > 45 * (s_ndoor + 2) && schlucht_pct(50); }
static void schlucht_reach(Box b, int x, int y, int z, int d)       /* from the edge of a space straight on, then to its middle, until something is open */
{
    const int mx = (b.x0 + b.x1 + 1) / 2, my = (b.y0 + b.y1 + 1) / 2;
    while (!b_open(x, y, z)) {
        b_way(x, y, x, y, z, R_PLATE);
        if (d & 1 ? x != mx : y != my) { x += DX[d]; y += DY[d]; } else if (x != mx) x += mx > x ? 1 : -1; else if (y != my) y += my > y ? 1 : -1; else break;
    }
}
/* A passage as water leaves it: two arms that wind through the rock and meet again at both ends */
static int schlucht_loop(Box b, int z)
{
    const int w = b.x1 - b.x0 + 1, h = b.y1 - b.y0 + 1, len = w > h ? w : h, s = w > h ? h : w; const bool lies = w > h; int r = 0, end[2][2] = { { 0 } };
    #define SCHLUCHT_LINE(a0, c0, a1, c1) do { const int w_ = lies ? b_way(b.x0 + (a0), b.y0 + (c0), b.x0 + (a1), b.y0 + (c1), z, R_PLATE | (r ? R_ADD : 0)) : b_way(b.x0 + (c0), b.y0 + (a0), b.x0 + (c1), b.y0 + (a1), z, R_PLATE | (r ? R_ADD : 0)); if (!r) r = w_; } while (0)
    for (int arm = 0; arm < 2; arm++) {
        const int lo = arm ? s / 2 + 1 : 0, hi = arm ? s - 1 : (s - 1) / 2 - 1; int c = schlucht_span(lo, hi), from = 0; end[arm][0] = c;
        for (int a = 3 + schlucht_rn(2); a < len - 2; a += 3 + schlucht_rn(3)) {
            const int n = schlucht_span(lo, hi); if (n == c) continue;
            SCHLUCHT_LINE(from, c, a, c); SCHLUCHT_LINE(a, c, a, n); from = a; c = n;
        }
        SCHLUCHT_LINE(from, c, len - 1, c); end[arm][1] = c;
    }
    SCHLUCHT_LINE(0, end[0][0], 0, end[1][0]); SCHLUCHT_LINE(len - 1, end[0][1], len - 1, end[1][1]);
    return r;
}
static int schlucht_part(Box b, int z, int kind, int task)          /* one space; returns its room */
{
    const int w = b.x1 - b.x0 + 1, h = b.y1 - b.y0 + 1, high = b_high(b.x0, b.y0, b.x1, b.y1, z, 2), mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2, post = schlucht_pct(60) ? P_PIPE : P_STONE; int r = 0;
    const bool lies = w > h;
    if (kind == SCHLUCHT_RING && (w < 7 || h < 7) && schlucht_p.rings++) kind = SCHLUCHT_LOOP;
    if (kind == SCHLUCHT_CELLS && (w > 7 || h > 7) && schlucht_p.combs++) kind = w > 4 && h > 4 ? SCHLUCHT_LOOP : SCHLUCHT_ROOMS;
    switch (kind) {
    case SCHLUCHT_LOOP: r = schlucht_loop(b, z); break;
    case SCHLUCHT_HALL: {
        const bool stone = post == P_STONE && w > 8 && h > 8 && (w - 1) * (h - 1) > schlucht_p.need + 8;
        const bool soft = w * h > schlucht_p.need + 8 && schlucht_pct(40); r = b_room(b.x0, b.y0, b.x1, b.y1, z, high, R_PLATE | (soft ? R_ROUND : 0));
        if (w * h > 44 && h > 5 && w > 5) schlucht_p.posts = 4;
        if (w > 6 && h > 6) { const int gap = stone ? 4 : 2 + schlucht_rn(2); b_pillars(b.x0 + 1 + stone, b.y0 + 1 + stone, b.x1 - 1 - stone, b.y1 - 1 - stone, z, high, gap, stone ? P_STONE : P_PIPE); }
        else if (lies) for (int x = b.x0 + 1; x < b.x1; x += 2 + (w > 9)) { b_put(x, b.y0 + 1, z, high, P_PIPE); if (h > 4) b_put(x, b.y1 - 1, z, high, P_PIPE); }
        else for (int y = b.y0 + 1; y < b.y1; y += 2 + (h > 9)) { b_put(b.x0 + 1, y, z, high, P_PIPE); if (w > 4) b_put(b.x1 - 1, y, z, high, P_PIPE); }
        break; }
    case SCHLUCHT_CELLS: {                                          /* a passage, small cells on both sides of it */
        const int m = lies ? my : mx, a0 = lies ? b.x0 : b.y0, a1 = lies ? b.x1 : b.y1, s0 = lies ? b.y0 : b.x0, s1 = lies ? b.y1 : b.x1;
        r = lies ? b_way(a0, m, a1, m, z, R_PLATE) : b_way(m, a0, m, a1, z, R_PLATE);
        for (int k = a0 + schlucht_rn(2); k <= a1; k += 2 + (a1 - a0 > 4 && schlucht_pct(45))) for (int s = 0; s < 2; s++) {       /* none like the next: water has made them */
            int c0 = s ? m + 1 : s0, c1 = s ? s1 : m - 1; if (c1 < c0 || (k > a0 && k < a1 && schlucht_pct(20))) continue;
            if (c1 > c0 && schlucht_pct(45)) { if (s) c1 -= 1 + schlucht_rn(c1 - c0); else c0 += 1 + schlucht_rn(c1 - c0); }
            schlucht_p.dead++;
            if (lies) b_way(k, s ? c0 : c1, k, s ? c1 : c0, z, R_PLATE | R_ADD); else b_way(s ? c0 : c1, k, s ? c1 : c0, k, z, R_PLATE | R_ADD);
        }
        if (task != T_GUARD) task = T_CELLS;
        break; }
    case SCHLUCHT_RING: {                                           /* a passage round a chamber or round a block with niches */
        r = b_way(b.x0, b.y0, b.x1, b.y0, z, R_PLATE); b_way(b.x1, b.y0 + 1, b.x1, b.y1, z, R_PLATE | R_ADD); b_way(b.x1 - 1, b.y1, b.x0, b.y1, z, R_PLATE | R_ADD); b_way(b.x0, b.y1 - 1, b.x0, b.y0 + 1, z, R_PLATE | R_ADD);
        if (w > 6 && h > 6) {
            const int c = b_room(b.x0 + 2, b.y0 + 2, b.x1 - 2, b.y1 - 2, z, high, R_PLATE); b_use(c, T_NEST);
            const int d = schlucht_rn(4); b_arch(d == 1 ? b.x1 - 1 : d == 3 ? b.x0 + 1 : mx, d == 0 ? b.y0 + 1 : d == 2 ? b.y1 - 1 : my, z, d); if (w * h > 80) b_arch(d == 3 ? b.x1 - 1 : d == 1 ? b.x0 + 1 : mx, d == 2 ? b.y0 + 1 : d == 0 ? b.y1 - 1 : my, z, (d + 2) & 3);
        } else if (w > 4 && h > 4) {                                /* a niche in the block, something lies in it */
            const int d = schlucht_rn(4), x = d == 1 ? b.x1 - 1 : d == 3 ? b.x0 + 1 : mx, y = d == 0 ? b.y0 + 1 : d == 2 ? b.y1 - 1 : my; schlucht_p.dead++;
            b_way(x, y, x - DX[d], y - DY[d], z, R_PLATE | R_ADD);
        }
        break; }
    case SCHLUCHT_CAVE: { const int open = schlucht_span(40, 45); r = b_cave(b.x0, b.y0, b.x1, b.y1, z, high, open); break; }
    case SCHLUCHT_LAKE: {                                           /* a lake under the rock, a path all round it */
        r = b_room(b.x0, b.y0, b.x1, b.y1, z, high, R_PLATE); const int d = lies ? schlucht_rn(2) * 2 + 1 : schlucht_rn(2) * 2, q = want.water == 2 ? 4 : 2 + schlucht_rn(2);
        b_use(b_pool(b.x0 + 1, b.y0 + 1, b.x1 - 1, b.y1 - 1, z, q), T_POOL);
        b_poolsteps(d == 1 ? b.x1 : d == 3 ? b.x0 : mx, d == 0 ? b.y0 : d == 2 ? b.y1 : my, z, d);
        schlucht_p.lake = false; break; }
    case SCHLUCHT_ROOMS: {                                          /* chambers in a row, their openings never in line */
        const int len = lies ? w : h, n = (len + 1) / 4, wide = lies ? h : w; int p = lies ? b.x0 : b.y0, last = -1;
        for (int k = 0; k < n; k++) {
            const int e = k == n - 1 ? (lies ? b.x1 : b.y1) : p + 2 + (len - 4 * n + 1 > 0 && k == 0), R = lies ? b_room(p, b.y0, e, b.y1, z, high, R_PLATE) : b_room(b.x0, p, b.x1, e, z, high, R_PLATE);
            if (!r) r = R;
            b_use(R, k & 1 ? T_STORE : task == T_GUARD ? T_NEST : task);
            if (k) { int o = schlucht_rn(wide); if (o == last) o = (o + 1) % wide; if (lies) b_arch(p - 1, b.y0 + o, z, 1); else b_arch(b.x0 + o, p - 1, z, 2); last = o; }
            p = e + 2;
        }
        return r; }
    default:
        r = b_room(b.x0, b.y0, b.x1, b.y1, z, high, R_PLATE);
        if (w > 4 && h > 2) { b_put(b.x0 + 1, b.y0 + 1, z, high, P_PIPE); b_put(b.x1 - 1, b.y0 + 1, z, high, P_PIPE); if (h > 4) { b_put(b.x0 + 1, b.y1 - 1, z, high, P_PIPE); b_put(b.x1 - 1, b.y1 - 1, z, high, P_PIPE); } }
    }
    b_use(r, task);
    return r;
}
/* ways that end: each needs something at its end, and three quarters of all finds are the most that may lie in such places */
static int schlucht_blind(void)
{
    int n = 0; schlucht_flood(s_nlock ? (1u << s_nlock) - 1 : 0); memcpy(s_dist, s_vis, sizeof s_dist);
    for (int i = AREA; i < CELLS; i++) if (s_vis[i] >= 7 && deadend(i)) { bool paid = somethingat(i); for (int d = 0; d < 4; d++) paid |= somethingat(stepc(i, d)); n += !paid; }
    return n;
}
static bool schlucht_ends(int more)                                 /* is there still something to lie at the end of that many more ways? */
{
    static const int MOST[3][3] = { { 7, 13, 22 }, { 10, 19, 31 }, { 14, 26, 41 } };
    return schlucht_p.dead + more <= MOST[want.size][want.gear];
}
static int schlucht_kind(int w, int h, int before)                  /* what fits here and the map is still short of */
{
    const int s = w < h ? w : h, l = w < h ? h : w, thin = schlucht_broad(true) + (want.size && !want.levels ? 2 : 0);       /* few levels for so many cells: rooms bring more of them than passages */
    if (schlucht_broad(false) < schlucht_p.need && w * h >= schlucht_p.need && s > 5) return SCHLUCHT_HALL;
    if (schlucht_p.posts < 4 && w * h >= 48 && s > 5) return SCHLUCHT_HALL;
    int k[8], n = 0;
    if (thin < 43) { if (s > 2 && s < 8 && l < 14 && schlucht_ends(l + 3)) k[n++] = SCHLUCHT_CELLS; if (s > 4 && (w * h < 56 || thin < 32)) k[n++] = SCHLUCHT_LOOP; if (s > 6) k[n++] = SCHLUCHT_RING; }
    if (thin > 38) { if (s > 4) k[n++] = SCHLUCHT_HALL; if (s > 2 && l > 6) k[n++] = SCHLUCHT_ROOMS; if (s > 5) k[n++] = SCHLUCHT_CAVE; }
    if (!n) return SCHLUCHT_CHAMBER;
    int c = k[schlucht_rn(n)]; if (c == before && n > 1) c = k[schlucht_rn(n)];
    return c;
}
/* the solution of a seal: in this rectangle the farthest place from sx, sy that has a wall to look at */
static bool schlucht_solve(int s, Box b, int z, int sx, int sy)
{
    static int dist[MW][MW], q[AREA]; int h = 0, t = 0, best = -1, n = 0, bx = 0, b_y = 0, bd = 0; const bool key = schlucht_p.what[s] == LK_KEY;
    memset(dist, -1, sizeof dist); dist[sy][sx] = 0; q[t++] = sy * MW + sx;
    while (h < t) { const int a = q[h++], x = a % MW, y = a / MW; for (int d = 0; d < 4; d++) { const int X = x + DX[d], Y = y + DY[d]; if (X < b.x0 || Y < b.y0 || X > b.x1 || Y > b.y1 || dist[Y][X] >= 0 || !b_stand(X, Y, z)) continue; dist[Y][X] = dist[y][x] + 1; q[t++] = Y * MW + X; } }
    for (int k = 1; k < t; k++) for (int d = 0; d < 4; d++) {
        const int x = q[k] % MW, y = q[k] / MW, i = b_abs(x, y, z), X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
        if ((s_fl[i] & (F_FIX | F_TAKEN)) || thing_(i) >= 0 || !b_solid(X, Y, z) || !rock(0, X, Y, z)) continue;
        bool ok = true; for (int c = 0; c < 4 && ok; c++) if (c != ((d + 2) & 3)) ok = b_solid(X + DX[c], Y + DY[c], z);
        if (!ok) continue;
        int view = 0; while (view < 5 && b_open(x - (view + 1) * DX[d], y - (view + 1) * DY[d], z)) view++;
        const int v = dist[y][x] * 3 + view * 2 + (b_solid(X + DX[e], Y + DY[e], z) && b_open(x + DX[e], y + DY[e], z)) * 2 + (b_solid(X - DX[e], Y - DY[e], z) && b_open(x - DX[e], y - DY[e], z)) * 2 + schlucht_rn(4);
        if (v > best) { best = v; bx = x; b_y = y; bd = d; n = 1; }
    }
    if (!n) return false;
    const int X = bx + DX[bd], Y = b_y + DY[bd], e = (bd + 1) & 3; schlucht_p.at = b_abs(bx, b_y, z);
    if (key) b_key(schlucht_p.seal[s], bx, b_y, z); else if (!b_press(schlucht_p.seal[s], bx, b_y, z, bd)) return false;
    b_sign(X + DX[e], Y + DY[e], z, SG_EYE); b_sign(X - DX[e], Y - DY[e], z, SG_EYE); if (key) b_sign(X, Y, z, SG_LOCK);

    return true;
}
/* A wing: a rectangle of rock becomes a row of different spaces. seal < 0: none is broken here. first, last: its two ends, where the ways in and out begin */
static bool schlucht_site(int side, int z, int least, int longest, int area, Box *b)
{
    if (schlucht_broad(false) < schlucht_p.need && schlucht_box(side, 1, 1, 21, 21, z, 1, 6, 6, longest, longest, area > schlucht_p.need + 12 ? area : schlucht_p.need + 12, b) && (b->x1 - b->x0 + 1) * (b->y1 - b->y0 + 1) >= schlucht_p.need) return true;
    if (schlucht_p.posts < 4 && area >= 48 && schlucht_box(side, 1, 1, 21, 21, z, 1, 6, 6, longest, longest, area > 62 ? 62 : area, b) && (b->x1 - b->x0 + 1) * (b->y1 - b->y0 + 1) >= 48) return true;
    return schlucht_box(side, 1, 1, 21, 21, z, 2, least, least, longest, longest, area, b) || schlucht_box(side, 1, 1, 21, 21, z, 1, least, least, longest, longest, area, b);
}
static void schlucht_wing(const char *name, const char *end, Box b, int z, int seal, bool turned, Box *first, Box *last)
{
    const int w = b.x1 - b.x0 + 1, h = b.y1 - b.y0 + 1, area = w * h; const bool lies = w > h; const int len = lies ? w : h; Box part[4]; int cut[5], n = area > 150 ? 3 : area > 62 || (seal >= 0 && schlucht_p.inner > 0 && area > 34) ? 2 : 1, before = -1; schlucht_p.gated = false;
    if (len < 4 * n + 3) n = len < 9 ? 1 : 2;
    const bool great = schlucht_broad(false) < schlucht_p.need && area >= schlucht_p.need && (lies ? h : w) > 5; const int across = lies ? h : w; int big = great ? (schlucht_p.need + across - 1) / across : 0;
    if (great && len - big < 4) { n = 1; big = len; }
    if (great && n > 1) { n = 2; }                                  /* the great hall and what is left */
    cut[0] = -1; cut[n] = len;
    if (great && n == 2) { const bool front = schlucht_pct(50); if (len - big > 9 && front) big += schlucht_rn(3); cut[1] = front ? big : len - big - 1; }
    else for (int k = 1; k < n; k++) cut[k] = len * k / n + schlucht_span(-1, 1);
    for (int k = 0; k < n; k++) part[k] = lies ? (Box){ b.x0 + cut[k] + 1, b.y0, b.x0 + cut[k + 1] - 1, b.y1 } : (Box){ b.x0, b.y0 + cut[k] + 1, b.x1, b.y0 + cut[k + 1] - 1 };
    if (turned) for (int k = 0; k < n / 2; k++) { const Box t = part[k]; part[k] = part[n - 1 - k]; part[n - 1 - k] = t; }
    static const int TASK[4] = { T_HALL, T_NEST, T_GRAVES, T_HALL };
    for (int k = 0; k < n; k++) {
        const int pw = part[k].x1 - part[k].x0 + 1, ph = part[k].y1 - part[k].y0 + 1; int kind = schlucht_kind(pw, ph, before); const bool goal = k == n - 1 && seal >= 0;
        if (goal && kind == SCHLUCHT_CELLS && schlucht_pct(50)) kind = SCHLUCHT_CHAMBER;
        if (schlucht_p.lake && z == schlucht_p.d && !goal && (pw > ph ? ph > 3 && pw > 4 : pw > 3 && ph > 4)) kind = SCHLUCHT_LAKE;
        const bool tiny = area < 25 && seal < 0; if (tiny) kind = SCHLUCHT_CHAMBER;
        if (k == n - 1) b_beat(end, seal >= 0 ? 4 : 2, 1); else b_beat(name, 2 + (k > 0), 1);
        const int what = schlucht_rn(4), find = schlucht_rn(3);
        schlucht_part(part[k], z, kind, goal ? T_GUARD : (tiny && find) || (want.monsters < 2 && kind == SCHLUCHT_LOOP && find) || (!want.monsters && !find) ? T_STORE : TASK[what]); before = kind;   /* nobody walks around for nothing */
        if (k) {                                                    /* the opening in the wall between them; a wide one has two */
            const Box p = turned ? part[k] : part[k - 1]; const int q = lies ? p.x1 + 1 : p.y1 + 1, c0 = lies ? b.y0 : b.x0, c1 = lies ? b.y1 : b.x1; int tries = c1 - c0 > 7 ? 2 : 1;
            const bool shut = k == n - 1 && seal >= 0 && schlucht_p.inner > 0 && schlucht_p.nall < 8; if (shut) tries = 1;
            for (int made = -9, t = 0; t < tries; t++) {
                int num = 0, o = -1;
                for (int c = c0; c <= c1; c++) if (abs(c - made) > 3 && (lies ? b_stand(q - 1, c, z) && b_stand(q + 1, c, z) : b_stand(c, q - 1, z) && b_stand(c, q + 1, z)) && (b_rn(++num) == 0)) o = c;
                if (o < 0 && t) break;
                if (o < 0) { o = (c0 + c1) / 2; if (lies) { schlucht_reach(b, q - 1, o, z, 3); schlucht_reach(b, q + 1, o, z, 1); } else { schlucht_reach(b, o, q - 1, z, 0); schlucht_reach(b, o, q + 1, z, 2); } }
                if (shut) {                                         /* the solution lies behind a lock of its own, and what opens that in another wing */
                    static const int KINDS[4] = { LK_KEY, LK_FIELD, LK_SWITCH, LK_WALL }; const int what = KINDS[schlucht_rn(4)], d = lies ? (turned ? 3 : 1) : turned ? 0 : 2, x = lies ? q : o, y = lies ? o : q;
                    schlucht_p.seal[schlucht_p.nall] = b_lock(what, x, y, z, d); schlucht_p.what[schlucht_p.nall] = what; schlucht_p.of[schlucht_p.nall++] = seal; schlucht_p.inner--; schlucht_p.gated = true;
                    b_beside(x, y, z, d, SG_LOCK); b_shut(part[k].x0, part[k].y0, part[k].x1, part[k].y1, z);
                } else if (!t && schlucht_door()) b_door(lies ? q : o, lies ? o : q, z, lies ? 1 : 2); else b_arch(lies ? q : o, lies ? o : q, z, lies ? 1 : 2);
                made = o;
            }
        }
    }
    *first = part[0]; *last = part[n - 1];
}
static bool schlucht_inside(Box b, int z, int *x, int *y)           /* some open cell of a space */
{
    int n = 0; for (int v = b.y0; v <= b.y1; v++) for (int u = b.x0; u <= b.x1; u++) if (b_stand(u, v, z) && !(s_fl[b_abs(u, v, z)] & F_FIX) && (b_rn(++n) == 0)) { *x = u; *y = v; }
    return n > 0;
}
static Box schlucht_grow(Box b, int n) { return (Box){ schlucht_lim(b.x0 - n, 1, 21), schlucht_lim(b.y0 - n, 1, 21), schlucht_lim(b.x1 + n, 1, 21), schlucht_lim(b.y1 + n, 1, 21) }; }

/* a wing that opens to the gorge or to the terrace on its own level: in at one end, out at the other */
static bool schlucht_flat(const char *name, const char *end, int side, int z, int seal, int area)
{
    Box b, first, last; SchluchtLink in = { 0 }, out; int sx = 0, sy = 0;
    if (!schlucht_site(side, z, area < 45 ? 2 : 3, area > 150 ? 17 : 13, area, &b)) FAIL("kein Fels");
    const bool turned = schlucht_pct(50); schlucht_wing(name, end, b, z, seal, turned, &first, &last);
    const bool one = first.x0 == last.x0 && first.y0 == last.y0;
    if (schlucht_look(), schlucht_link(first, z, false, 0, 0, &in)) { const int leaf = schlucht_door(); schlucht_open(&in, z, seal >= 0 ? SG_WARN : SG_WHIRL, leaf); sx = in.x - DX[in.d]; sy = in.y - DY[in.d]; }
    else { if (!schlucht_inside(first, z, &sx, &sy) || !schlucht_dig(sx, sy, z, true)) FAIL("kein Gang"); in.x = sx; in.y = sy; }
    if (!schlucht_p.gated && schlucht_link(last, z, true, in.x, in.y, &out) && abs(out.x - in.x) + abs(out.y - in.y) > 3) { const int leaf = s_ndoor < 9 && seal >= 0 && schlucht_pct(60) ? 2 : 0; schlucht_open(&out, z, SG_NONE, leaf); }
    if (seal < 0) return true;
    if (!one && !schlucht_inside(last, z, &sx, &sy)) FAIL("kein Inneres");
    if (!schlucht_solve(seal, last, z, sx, sy)) FAIL("keine Wand fuer die Loesung");
    return true;
}
/* Everything that is added is tried first: when it is not sound it is taken back and rolled again. slot 0: a whole wing, 1: a passage in it */
static struct { uint32_t c1[CELLS], c3[CELLS]; uint8_t fl[CELLS], sg[CELLS], lk[CELLS], ow[CELLS], lf[CELLS], rm[CELLS]; Room room[MAXROOM + 1]; Lock lock[MAXLOCK]; LiftT lift[MAXDEV]; DoorT door[MAXDEV]; SwitchT sw[MAXDEV]; int crate[MAXDEV]; uint8_t plate[sizeof s_plate], btn[sizeof s_btn], egg[sizeof s_egg1], plan[sizeof schlucht_p]; int n[17]; } schlucht_old[2];
static int *const schlucht_count[17] = { &s_nroom, &s_newest, &s_now, &s_nbeat, &s_nlock, &s_nkey, &s_nlift, &s_ndoor, &s_nsw, &s_ncrate, &s_nplate, &s_nbtn, &s_negg1, &s_nstairs, &s_nbox, &s_exitc, &s_nflood };
#define SCHLUCHT_STATE(F) F(c1, C1) F(c3, C3) F(fl, s_fl) F(sg, s_sg) F(lk, s_lk) F(ow, s_ow) F(lf, s_lf) F(rm, s_rm) F(room, s_room) F(lock, s_lock) F(lift, s_lift) F(door, s_door) F(sw, s_sw) F(crate, s_crate) F(plate, s_plate) F(btn, s_btn) F(egg, s_egg1)
static void schlucht_save(int slot)
{
    #define SCHLUCHT_PUT(to, from) memcpy(schlucht_old[slot].to, from, sizeof from);
    SCHLUCHT_STATE(SCHLUCHT_PUT) memcpy(schlucht_old[slot].plan, &schlucht_p, sizeof schlucht_p);
    for (int k = 0; k < 17; k++) schlucht_old[slot].n[k] = *schlucht_count[k];
}
static void schlucht_undo(int slot)
{
    #define SCHLUCHT_GET(to, from) memcpy(from, schlucht_old[slot].to, sizeof from);
    SCHLUCHT_STATE(SCHLUCHT_GET) memcpy(&schlucht_p, schlucht_old[slot].plan, sizeof schlucht_p);
    for (int k = 0; k < 17; k++) *schlucht_count[k] = schlucht_old[slot].n[k];
    s_bad = NULL; s_nsite = 1; images();
}
static bool schlucht_back(uint32_t mask, int mode)                  /* from everything one gets to with these locks open one also gets back to the start */
{
    static int first[CELLS + 1], pos[CELLS], from[MAXARC], q[CELLS]; static uint8_t ok[CELLS]; int h = 0, t = 0;
    s_keeparcs = true; reach(mask, mode); s_keeparcs = false;
    if (s_narc >= MAXARC) return true;
    memset(first, 0, sizeof first); memset(ok, 0, sizeof ok);
    for (int k = 0; k < s_narc; k++) first[s_arc[k].b + 1]++;
    for (int i = 0; i < CELLS; i++) first[i + 1] += first[i];
    memcpy(pos, first, sizeof pos);
    for (int k = 0; k < s_narc; k++) from[pos[s_arc[k].b]++] = s_arc[k].a;
    for (int k = 0; k < 4; k++) { ok[s_startc[k]] = 1; q[t++] = s_startc[k]; }
    while (h < t) { const int i = q[h++]; for (int k = first[i]; k < first[i + 1]; k++) if (!ok[from[k]]) { ok[from[k]] = 1; q[t++] = from[k]; } }
    for (int n = 0; n < s_qn; n++) if (!ok[s_q[n]] && s_kb[s_q[n]] != B_EXIT) { const int i = s_q[n]; trail(i, mask, mode); return false; }
    return true;
}
/* Is all of it reached with dry feet, does nobody get stuck, are the seals still needed? What the kit asks of the finished map, asked after every step */
/* The short form of masonry() for what is cut into full rock: doors, stairs and shafts keep their walls, nothing hangs. What stands in the open air is asked in full. */
static bool schlucht_walls(void)
{
    for (int k = 0; k < s_nlift; k++) for (int z = s_lift[k].z0; z <= s_lift[k].z1; z++) if (C1[ci(s_lift[k].x, s_lift[k].y, z)] & C_BLOCK) return false;
    for (int i = AREA; i < CELLS - AREA; i++) {
        const int b = kind(i), a = thing_(i);
        if (b >= B_DOOR) { const int e = b - B_DOOR; if (!hard(stepc(i, e ? 0 : 3)) || !hard(stepc(i, e ? 2 : 1)) || hard(stepc(i, e)) || hard(stepc(i, e + 2)) || (!hard(i + AREA) && !(C1[i + AREA] & C_FLOOR))) return false; }
        else if (b < 0 && a >= 0 && a < 8) { if (!stands(i) && !wetc(i)) return false; }
        else if (stairlo(i)) { const int up = stepc(i, a - 8); if (up < 0 || kind(up) != 8 + a || !airy(up + AREA) || !airy(i + AREA) || ((C1[i + AREA] | C1[up + AREA]) & C_FLOOR)) return false; }
    }
    return true;
}
/* what a jumper gets to while one lock holds, and the map for which that was found; one set for the inner locks, one for the seals, which are asked less often */
static struct { SchluchtMap map; int lock[8]; uint8_t in[8][CELLS]; } schlucht_was[2];
static bool schlucht_guards(int from, int to, bool seals)           /* does every one of these locks still guard its solution, or the exit, also from somebody who jumps and swims? */
{
    static int lock[8]; static uint8_t in[8][CELLS]; const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0;
    crates(); memset(lock, 0, sizeof lock); const bool grown = schlucht_grown(&schlucht_was[seals].map);
    for (int k = from; k < to; k++) {
        const int l = schlucht_p.seal[k], of = seals ? -1 : schlucht_p.seal[schlucht_p.of[k]]; if (of >= 0 && !s_lock[of].by) continue;
        if (of >= 0) nearlock(of);
        bool quick = grown && schlucht_was[seals].lock[k] == l + 1, holds = false;
        for (; !holds; quick = false) {                             /* what has been walled up since then still counts as reached: so only a no has to be asked again from the start */
            if (quick) { for (int i = 0; i < CELLS; i++) s_vis[i] = schlucht_was[seals].in[k][i] ? 0 : -1; schlucht_onward(all & ~(1u << l), WIDE); }
            else reach(all & ~(1u << l), WIDE);
            holds = seals ? s_vis[s_exitc] < 0 : !worked(of, WIDE);
            if (!holds && !quick) { if (seals) trail(s_exitc, all & ~(1u << l), WIDE); FAIL(seals ? "Siegel umgangen" : "inneres Schloss umgangen"); }
        }
        lock[k] = l + 1; for (int i = 0; i < CELLS; i++) in[k][i] = s_vis[i] >= 0;
    }
    schlucht_noted(&schlucht_was[seals].map); memcpy(schlucht_was[seals].lock, lock, sizeof lock); memcpy(schlucht_was[seals].in, in, sizeof in);
    return true;
}
static bool schlucht_nooks;                                         /* the last thing built is a chamber with one opening: it leads round no lock */
static bool schlucht_last_one;
static bool schlucht_sound(bool quick)
{
    const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0;
    if (s_bad || s_nsite != 1 || !(schlucht_p.wide ? masonry() : schlucht_walls())) return false;
    for (int k = 0; k < s_nlift; k++) if (!hard(ci(s_lift[k].x, s_lift[k].y, s_lift[k].z0 - 1))) FAIL("Aufzug ohne Grund");       /* while it is up one would fall into what lies below */
    if (schlucht_nooks) schlucht_flood(all); else kinds();
    uint32_t can = 0;                                               /* every solution there is is reached, those behind an inner lock once that is open; what opens a lock that has none yet is still to come */
    int solved = 0; for (int l = 0; l < s_nlock; l++) if (!s_lock[l].by) can |= 1u << l; else solved++;
    if (schlucht_late && solved == schlucht_p.known) can = all;                      /* no new one: what is dug since then takes no way from anybody, and the last question of all is the full one */
    uint32_t was = can;
    for (int turn = 0; !schlucht_nooks; turn++) {
        if (turn && schlucht_openedby(was, can)) schlucht_onward(can, DRY); else reach(can, DRY);
        if (can == all) break;
        uint32_t now = 0; for (int l = 0; l < s_nlock; l++) if (!(can >> l & 1) && worked(l, DRY)) now |= 1u << l;
        if (!now) break;
        was = can; can |= now;
    }
    if (!schlucht_nooks && can != all) FAIL("Loesung nicht erreicht");
    schlucht_p.known = solved;
    for (int i = AREA; i < CELLS; i++) if (s_rm[i] && s_rm[i] != schlucht_p.lane && s_vis[i] < 0 && airy(i) && ((C1[i] & C_FLOOR) || hard(i - AREA)) && !s_room[s_rm[i]].wet) FAIL(whyat("nicht erreicht", i));
    for (int k = 0; k < s_nlift; k++) if (s_vis[ci(s_lift[k].x, s_lift[k].y, s_lift[k].z0)] < 0) FAIL("Aufzug nicht erreicht");
    if (s_vis[s_exitc] < 0) FAIL("Ausgang nicht erreicht");
    for (int k = 0; k < 4; k++) for (int d = 0; d < 4; d++) if (d != 1 && sight(s_startc[k], d) >= sight(s_startc[k], 1)) FAIL("Startblick");       /* everybody looks to where he sees farthest: that stays the bridge */
    if (!quick && !schlucht_back(0, WADE)) FAIL("kein Weg zurueck");
    if (schlucht_p.store) {                                         /* the hidden store has no way in but its lock: no stair comes up beside it, from where one could jump in; and the way of the crate has nothing but its door */
        const int l = s_lock[schlucht_p.store - 1].cell[0], z0 = l / AREA * AREA;
        for (int i = z0; i < z0 + AREA; i++) if (s_rm[i] == schlucht_p.lane && !hard(i) && kind(i) < B_DOOR) { for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (!hard(j) && kind(j) < B_DOOR && s_rm[j] != schlucht_p.lane) FAIL("Kistengang offen"); } }
        for (int i = z0; i < z0 + 4 * AREA && i < CELLS - AREA; i++) if (s_rm[i] == schlucht_p.hoard && airy(i)) {
            for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j != l && !hard(j) && s_rm[j] != schlucht_p.hoard) FAIL("Versteck offen"); }
            if ((i < z0 + AREA && !(C1[i] & C_FLOOR)) || (s_rm[i + AREA] != schlucht_p.hoard && !hard(i + AREA) && !(C1[i + AREA] & C_FLOOR))) FAIL("Versteck offen");
        }
    }
    if (schlucht_last_one) return true;                             /* what jumps and swims can get round the kit asks of the finished map anyway, with the same questions */
    if (schlucht_p.nall > schlucht_p.nseal && !schlucht_nooks) {    /* the dearest question last */
        static int vis[CELLS]; memcpy(vis, s_vis, sizeof vis);
        if (!schlucht_guards(schlucht_p.nseal, schlucht_p.nall, false)) return false;
        memcpy(s_vis, vis, sizeof vis);
    }
    if (!schlucht_p.wide) return true;
    if (!schlucht_guards(0, schlucht_p.nseal, true)) return false;
    if (!schlucht_back(0, WIDE)) FAIL("Falle fuer Schwimmer");
    return true;
}
typedef bool (*SchluchtWork)(int seal, int area);                   /* adds something, false when there is no room for it */
static int schlucht_storeys(bool shafts);
static bool schlucht_try(SchluchtWork work, int seal, int area, int times)
{
    for (int t = 0; t < times; t++) {
        schlucht_save(0); schlucht_p.wide = false;
        g_genwhy = "kein Platz"; const bool made = work(seal, area);
        bool near = false; if (made && seal >= 0 && schlucht_p.far) { schlucht_flood(s_nlock ? (1u << s_nlock) - 1 : 0); near = s_vis[schlucht_p.at] < schlucht_p.far * (times - t) / times; if (near) g_genwhy = "Loesung zu nah"; }       /* asked first, it costs least */
        if (made && !near && schlucht_sound(false)) {
            schlucht_p.dead = schlucht_blind();
            if (schlucht_storeys(true) > schlucht_p.most) g_genwhy = "zu viele Ebenen";
            else return true;
        }
        schlucht_undo(0);
    }
    return false;
}
/* stairs and lifts leave cells on every level they pass, and six of them make it a level of its own: is that still allowed? */
static bool schlucht_passes(int z0, int z1, int more)
{
    for (int z = z0 + 1; z < z1; z++) {
        int n = more; if (schlucht_p.plan >> z & 1) continue;
        for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_vis[i] >= 0 && !s_lf[i];
        for (int k = 0; k < s_nlift; k++) n += s_lift[k].z0 <= z && s_lift[k].z1 >= z;
        if (n < 6) continue;
        if (schlucht_p.used >= schlucht_p.most) return false;
        schlucht_level(z);
    }
    return true;
}
/* Stairs or a lift between two levels, whose ends may lie in the rock: then a passage leads from there to whatever is nearest */
static void schlucht_dist(int z, bool seen, uint8_t *o)
{
    static int q[AREA]; int h = 0, t = 0; memset(o, 255, AREA);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (standsat(0, x, y, z) && s_rm[z * AREA + y * MW + x] && schlucht_seen(x, y, z) == seen) { o[y * MW + x] = 0; q[t++] = y * MW + x; }
    while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d], j = y * MW + x; if (x < 1 || y < 1 || x > 21 || y > 21 || o[j] < 255 || !schlucht_inner(x, y, z)) continue; o[j] = (uint8_t)(o[a] + 1); q[t++] = j; } }
}
static bool schlucht_same;                                           /* nothing has been built since the ways were measured: they need not be measured again */
static bool schlucht_updown(Box r, int z0, int z1, int cut, bool lift, int most)       /* cut: the level that is not reached yet, 0 = both are */
{
    static uint8_t lo[AREA], hi[AREA]; static int known[4]; const int fl = z1 - z0, len = lift ? 0 : 2 * fl; int best = 999, n = 0, bx = 0, by = 0, b0 = 0, b1 = 0;
    if (!schlucht_same || known[0] != z0 || known[1] != z1 || known[2] != cut) { schlucht_look(); schlucht_dist(z0, cut != z0, lo); schlucht_dist(z1, cut != z1, hi); known[0] = z0; known[1] = z1; known[2] = cut; }
    schlucht_same = true;
    if (!schlucht_passes(z0, z1, lift ? 1 : 2)) return false;
    for (int y = r.y0; y <= r.y1; y++) for (int x = r.x0; x <= r.x1; x++) for (int d0 = 0; d0 < 4; d0++) for (int d1 = 0; d1 < 4; d1++) {
        /* lift: x, y is the shaft, d0 and d1 its fronts; stairs: x, y is the foot, d0 the way up */
        if (!lift && d1) break;
        const int e = (d0 + 1) & 3, ax = lift ? x + DX[d0] : x, ay = lift ? y + DY[d0] : y, cx_ = lift ? x + DX[d1] : x + DX[d0] * (len + 1), cy_ = lift ? y + DY[d1] : y + DY[d0] * (len + 1);
        if (ax < 1 || ay < 1 || ax > 21 || ay > 21 || cx_ < 1 || cy_ < 1 || cx_ > 21 || cy_ > 21) continue;
        const int c = lo[ay * MW + ax] + hi[cy_ * MW + cx_]; if (c > most || c > best || (!lo[ay * MW + ax] && (s_fl[b_abs(ax, ay, z0)] & F_KEEP)) || (!hi[cy_ * MW + cx_] && (s_fl[b_abs(cx_, cy_, z1)] & F_KEEP))) continue;
        bool ok = true;
        if (lift) {
            ok = rock(0, x, y, z0 - 1) && schlucht_free(x, y, z1);
            for (int z = z0; z <= z1 && ok; z++) { ok = rock(0, x, y, z); for (int d = 0; d < 4 && ok; d++) if (!(z == z0 && d == d0) && !(z == z1 && d == d1)) ok = rock(0, x + DX[d], y + DY[d], z); }
            ok = ok && panels(b_abs(x, y, z0), d0, -1) && panels(b_abs(x, y, z1), d1, -1);
        } else for (int q = 0; q < len && ok; q++) {
            const int X = x + DX[d0] * (q + 1), Y = y + DY[d0] * (q + 1), z = z0 + q / 2;
            ok = schlucht_free(X, Y, z + 1); for (int l = z0; l <= z && ok; l++) ok = rock(0, X, Y, l);        /* the kit walls up what lies below a stair */
            for (int l = 0; l < 2 && ok; l++) ok = rock(0, X + DX[e], Y + DY[e], z + l) && rock(0, X - DX[e], Y - DY[e], z + l);
        }
        if (!ok) continue;
        if (c < best) { best = c; n = 0; }
        if (b_rn(++n) == 0) { bx = x; by = y; b0 = d0; b1 = d1; }
    }
    if (!n) return false;
    schlucht_same = false;
    const int ax = lift ? bx + DX[b0] : bx, ay = lift ? by + DY[b0] : by, ux = lift ? bx + DX[b1] : bx + DX[b0] * (len + 1), uy = lift ? by + DY[b1] : by + DY[b0] * (len + 1);
    if (best) {                                                     /* the passages first, the place itself is taken meanwhile */
        static uint8_t was[CELLS]; memcpy(was, s_fl, sizeof was);
        for (int q = 0; q <= (lift ? 0 : len - 1); q++) for (int s = -1; s < 2; s++) for (int z = z0; z <= z1; z++) {
            const int k = lift ? 0 : q + 1, e = (b0 + 1) & 3;
            for (int d = 0; d < (lift && !s ? 4 : 1); d++) { const int X = lift ? bx + (s ? 0 : DX[d]) : bx + DX[b0] * k + DX[e] * s, Y = lift ? by + (s ? 0 : DY[d]) : by + DY[b0] * k + DY[e] * s, i = b_abs(X, Y, z); if (i >= 0 && hard(i)) s_fl[i] |= F_FIX; }
        }
        if (lift) { s_fl[b_abs(ax, ay, z0)] = was[b_abs(ax, ay, z0)]; s_fl[b_abs(ux, uy, z1)] = was[b_abs(ux, uy, z1)]; }
        const bool a = lo[ay * MW + ax] ? schlucht_dig(ax, ay, z0, cut != z0) : true, b = hi[uy * MW + ux] ? schlucht_dig(ux, uy, z1, cut != z1) : true;
        for (int i = 0; i < CELLS; i++) if ((s_fl[i] & F_FIX) && !(was[i] & F_FIX) && hard(i)) s_fl[i] = was[i];
        if (!a || !b) return false;
    }
    if (lift) b_lift(bx, by, z0, z1, b0, b1); else b_stairs(bx + DX[b0], by + DY[b0], z0, b0, fl);
    return true;
}
/* ways between two levels, one near every end of a wing, a lift and stairs in turn */
static bool schlucht_ways(Box first, Box last, int z, int to, int least, bool liftless)
{
    int n = 0; const int lo = z < to ? z : to, hi = z < to ? to : z;
    for (int k = 0; k < 2; k++) {
        const Box b = schlucht_grow(k ? last : first, 3); const bool lift = !liftless && s_nlift < 6 && (!s_nlift || schlucht_pct(50)); bool ok = false; schlucht_same = false;
        for (int t = 0; t < 6 && !ok; t++) { const bool l = lift != (t & 1); if (l && (liftless || s_nlift > 5)) continue; ok = schlucht_updown(t < 2 || (n && t < 4) ? b : (Box){ 1, 1, 21, 21 }, lo, hi, n ? 0 : z, l, t < 2 ? 0 : t < 4 ? 5 : 20); }
        n += ok;
    }
    return n >= least;
}
/* a wing on a level of its own: stairs and lifts lead to it, one near each end */
static bool schlucht_deep(int z, int up, int seal, const char *name, const char *end, int side, int area)
{
    Box b, first, last; int sx, sy; const int longest = want.size == 2 ? 19 : 15; const bool turned = schlucht_pct(50);
    if (!schlucht_site(side, z, area < 45 ? 3 : 4, longest, area, &b)) FAIL("kein Fels");
    schlucht_wing(name, end, b, z, seal, turned, &first, &last);
    const int to[4] = { up, z < up ? up : schlucht_p.f, GROUND, schlucht_p.f }; bool ok = false;
    for (int k = 0; k < 4 && !ok; k++) if (to[k] != z && (!k || to[k] != to[k - 1])) { schlucht_save(1); ok = schlucht_ways(first, schlucht_p.gated ? first : last, z, to[k], 1, false); if (!ok) schlucht_undo(1); }
    if (!ok) FAIL("kein Weg zwischen den Ebenen");
    if (seal < 0) return true;
    if (!schlucht_inside(last, z, &sx, &sy) || !schlucht_solve(seal, last, z, sx, sy)) FAIL("keine Wand fuer die Loesung");
    return true;
}
/* the high footbridge: a tower on this side, halls beyond, the path across it all and never near the goal or the rock between two bridges: from above one could jump */
typedef struct { int x, y, d, n; } SchluchtSpan;                    /* the last cell of rock before it, the direction, its length */
static bool schlucht_far(int x, int y)
{
    for (int b = -4; b <= 4; b++) for (int a = -4; a <= 4; a++) if (schlucht_at(x + a, y + b) > SCHLUCHT_LAND) return false;
    return true;
}
static bool schlucht_crossing(int z, SchluchtSpan *s)
{
    int n = 0;
    for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) for (int d = 0; d < 4; d++) {
        if (schlucht_p.side[y][x] != 1 || !b_solid(x, y, z)) continue;
        int k = 0, over = 0, X = x + DX[d], Y = y + DY[d]; bool ok = true;
        while (ok && X > 1 && Y > 1 && X < 21 && Y < 21 && !b_solid(X, Y, z)) { over += schlucht_at(X, Y) == SCHLUCHT_CUT; ok = schlucht_far(X, Y); k++; X += DX[d]; Y += DY[d]; }
        if (ok && over > 2 && k < 14 && X > 1 && Y > 1 && X < 21 && Y < 21 && schlucht_p.side[Y][X] == 2 && (b_rn(++n) == 0)) *s = (SchluchtSpan){ x, y, d, k };
    }
    return n > 0;
}
static bool schlucht_high(int seal, int area)
{
    const int z = schlucht_p.h; Box b, first, last, t; SchluchtSpan s = { 0 }; int sx, sy; bool cross = schlucht_crossing(z, &s);
    const bool turned = schlucht_pct(50); schlucht_p.wide = true;
    if (cross && !schlucht_box(2, 1, 1, 21, 21, z, 1, 3, 3, 13, 13, area, &b)) cross = false;
    if (!cross && !schlucht_box(0, 1, 1, 21, 21, z, 1, 3, 3, 13, 13, area, &b)) return false;
    schlucht_wing("Hochsteg", "Hohe Hallen", b, z, seal, turned, &first, &last); const Box end = schlucht_p.gated ? first : last;
    if (cross) {
        const int dx = DX[s.d], dy = DY[s.d], ex = s.x + (s.n + 1) * dx, ey = s.y + (s.n + 1) * dy; const Box e = { s.x, s.y, s.x, s.y };
        schlucht_look(); if (!schlucht_dig(ex, ey, z, false)) return false;
        b_beat("Hochsteg", want.monsters > 0, 1);                     /* few monsters stand together, none alone */
        const bool tower = schlucht_box(1, 1, 1, 21, 21, z, 1, 3, 3, 8, 8, b_by(12, 25, 40, want.size), &t);
        if (!b_open(s.x, s.y, z)) b_way(s.x, s.y, s.x, s.y, z, R_PLATE);
        if (tower) { schlucht_part(t, z, SCHLUCHT_CHAMBER, T_NEST); schlucht_look(); if (!schlucht_inside(t, z, &sx, &sy) || !schlucht_dig(sx, sy, z, false)) return false; }
        if (schlucht_pct(50)) b_fill(s.x + dx, s.y + dy, s.x + dx, s.y + dy, z - 1, z - 1);
        const bool arch = schlucht_pct(50);                         /* a natural arch, or plates between columns */
        for (int k = 1; k <= s.n && arch; k++) b_fill(s.x + k * dx, s.y + k * dy, s.x + k * dx, s.y + k * dy, z - 1, z - 1);
        b_way(s.x + dx, s.y + dy, ex - dx, ey - dy, z, R_SKY | R_PLATE);
        for (int k = 1; k <= s.n; k++) { const int x = s.x + k * dx, y = s.y + k * dy; if (schlucht_at(x, y) == SCHLUCHT_LAND && schlucht_near(x, y, SCHLUCHT_CUT)) for (int o = 1; o < 4; o += 2) if (schlucht_at(x + DX[(s.d + o) & 3], y + DY[(s.d + o) & 3]) == SCHLUCHT_LAND) b_put(x + DX[(s.d + o) & 3], y + DY[(s.d + o) & 3], GROUND, z - GROUND + 1, P_PIPE); }
        if (!schlucht_ways(tower ? t : e, tower ? t : e, z, GROUND, 1, false) && !schlucht_ways(tower ? t : e, tower ? t : e, z, schlucht_p.f, 1, false)) return false;
        schlucht_same = false; if (s_nlift < 5) schlucht_updown((Box){ 1, 1, 21, 21 }, schlucht_p.f, z, 0, true, 6);
    } else if (!schlucht_ways(first, end, z, GROUND, 1, false) && !schlucht_ways(first, end, z, schlucht_p.f, 1, false)) return false;
    if (seal < 0) return true;
    if (!schlucht_inside(last, z, &sx, &sy) || !schlucht_solve(seal, last, z, sx, sy)) return false;
    return true;
}

/* ---------------------------------------------------------------- the gallery */
/* A narrow path in the rock that follows the gorge at arm's length, bend for bend, with windows to it: from there one sees the bridge and what is still missing */
static bool schlucht_gallery(int seal, int area)
{
    static uint8_t near[MW][MW], m[MW][MW], done[MW][MW]; static int q[AREA], from[AREA], way[AREA]; int z[3], nz = 0, n = 0; (void)seal; schlucht_p.wide = true;
    if (schlucht_p.h) z[nz++] = schlucht_p.h;
    if (want.size) z[nz++] = GROUND;
    z[nz++] = schlucht_p.f;
    const int l = z[schlucht_rn(nz)]; memset(m, 0, sizeof m); memset(done, 0, sizeof done);
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) near[y][x] = schlucht_at(x, y) == SCHLUCHT_CUT || (l > GROUND && schlucht_at(x, y) != SCHLUCHT_ROCK) ? 0 : 9;
    for (int k = 1; k < 3; k++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (near[y][x] == 9) for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) if (near[y + b][x + a] == k - 1) near[y][x] = (uint8_t)k;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) m[y][x] = near[y][x] == 2 && schlucht_inner(x, y, l) && b_solid(x - 1, y, l) && b_solid(x + 1, y, l) && b_solid(x, y - 1, l) && b_solid(x, y + 1, l) && (l != GROUND || schlucht_p.side[y][x] == 2);
    int best = 8, at_ = -1;
    for (int k = 0; k < AREA; k++) if (m[k / MW][k % MW] && !done[k / MW][k % MW]) { const int t = schlucht_flow(m, done, k, q); if (t > best) { best = t; at_ = k; } }
    if (at_ < 0) FAIL("kein Fels");
    for (int pass = 0; pass < 2; pass++) {                          /* from the end farthest from anywhere to the end farthest from that */
        int h = 0, t = 0; memset(done, 0, sizeof done); done[at_ / MW][at_ % MW] = 1; from[at_] = -1; q[t++] = at_;
        while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d], j = y * MW + x; if (m[y][x] && !done[y][x]) { done[y][x] = 1; from[j] = a; q[t++] = j; } } }
        at_ = q[t - 1];
    }
    for (int k = at_; k >= 0; k = from[k]) way[n++] = k;
    const int skip = n > area ? schlucht_rn(n - area + 1) : 0; if (n > area) n = area;
    if (n < 8) FAIL("kein Fels");
    int r = 0; b_beat(l == schlucht_p.f ? "Grotten" : l == GROUND ? "Felshallen" : "Hochsteg", 2, 1);
    for (int k = 0; k < n; k++) { const int x = way[skip + k] % MW, y = way[skip + k] / MW, w = b_way(x, y, x, y, l, R_PLATE | (r ? R_ADD : 0)); if (!r) r = w; }
    b_use(r, want.monsters ? T_WAY : T_NONE);
    for (int k = 1 + schlucht_rn(3), last = -9; k < n - 1; k++) for (int d = 0; d < 4 && k - last > 2; d++) {
        const int x = way[skip + k] % MW + DX[d], y = way[skip + k] / MW + DY[d], X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
        if (near[y][x] != 1 || X < 1 || Y < 1 || X > 21 || Y > 21 || near[Y][X] || !schlucht_free(x, y, l) || b_solid(X, Y, l) || !b_solid(x + DX[e], y + DY[e], l) || !b_solid(x - DX[e], y - DY[e], l)) continue;
        b_way(x, y, x, y, l, R_PLATE | R_ADD); b_put(x, y, l, 1, P_PIPE); last = k;
    }
    const int ax = way[skip] % MW, ay = way[skip] / MW, bx = way[skip + n - 1] % MW, by = way[skip + n - 1] / MW; const Box a = { ax, ay, ax, ay }, b = { bx, by, bx, by }; SchluchtLink o;
    if (l == schlucht_p.f) { schlucht_look(); if (!schlucht_dig(ax, ay, l, true)) FAIL("kein Gang"); }
    else if (!schlucht_ways(a, b, l, l == GROUND ? schlucht_p.f : GROUND, 1, false)) FAIL("kein Weg zwischen den Ebenen");
    for (int k = 0; k < 2; k++) { schlucht_look(); if (schlucht_link(k ? a : b, l, false, 0, 0, &o)) schlucht_open(&o, l, SG_NONE, 0); }
    return true;
}

/* ---------------------------------------------------------------- what is still missing */
static bool schlucht_hidden(int seal, int area)                                   /* a stone pushed onto a plate opens a hidden store */
{
    const int LEVEL[6] = { schlucht_p.d ? schlucht_p.d : schlucht_p.f, schlucht_p.f, GROUND, schlucht_p.h ? schlucht_p.h : GROUND, schlucht_p.d2, schlucht_p.h2 };
    (void)seal; (void)area; schlucht_p.wide = true;
    for (int t = 0; t < 6; t++) {
        const int z = LEVEL[t]; Spot s, c; if (!z) continue;
        if (schlucht_survey(z), !schlucht_spot(z, 1, 5, &s)) continue;
        const int dx = DX[s.d], dy = DY[s.d];
        b_beat("Versteck", 0, 3);
        schlucht_p.lane = b_way(s.x + dx, s.y + dy, s.x + 5 * dx, s.y + 5 * dy, z, R_PLATE);
        b_door(s.x, s.y, z, s.d); s.x += dx; s.y += dy;                 /* no stone goes through a door: carried to the bridge it would be a step up */
        for (int k = 0; k <= 4; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
        if (schlucht_survey(z), !schlucht_spot(z, 3, 2, &c)) return false;
        const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l);
        schlucht_part((Box){ 0, 0, 2, 1 }, z, SCHLUCHT_CHAMBER, T_STORE); schlucht_p.store = l + 1; schlucht_p.hoard = s_rm[b_abs(1, 0, z)];
        b_end();
        b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH);
        return true;
    }
    return false;
}
static bool schlucht_beside(int x0, int y0, int x1, int y1, int z)  /* behind the next wall lies something that is locked, or what opens a lock */
{
    for (int l = z - 2; l < z + 3; l++) for (int y = y0 - 2; y <= y1 + 2; y++) for (int x = x0 - 2; x <= x1 + 2; x++) {
        const int i = l < 1 ? -1 : b_abs(x, y, l); if (i < 0) continue;
        if ((s_fl[i] & F_SHUT) || (s_rm[i] && s_rm[i] == schlucht_p.lane)) return true;
        for (int l = 0; l < s_nlock; l++) if (s_lock[l].by && s_lock[l].sol == i) return true;
    }
    return false;
}
static bool schlucht_nook(int z, int thin)                          /* a side chamber, or when ways are short a small maze of cells and loops, behind an arch in a wall */
{
    static const int W[11] = { 7, 5, 5, 5, 4, 3, 3, 3, 2, 4, 2 }, H[11] = { 5, 5, 4, 3, 3, 4, 3, 2, 4, 2, 3 }; Spot s; schlucht_survey(z);
    for (int f = thin ? 0 : schlucht_rn(4); f < (thin ? 7 : 11); f++) {
        const bool full = !schlucht_ends(W[f] + 1); if (thin && full && H[f] < 5) break;       /* cells only as long as something can lie in them */
        if (!schlucht_spot(z, W[f], H[f], &s) || s_vis[b_abs(s.x - DX[s.d], s.y - DY[s.d], z)] < 9) continue;
        if (schlucht_beside(s.x0, s.y0, s.x1, s.y1, z)) { schlucht_nooks = false; schlucht_p.known = -1; }
        const int o = b_spotsite(&s), dice = schlucht_rn(3), role = W[f] * H[f] < 12 && !dice ? 2 : dice, sign = thin && !dice ? SG_WHIRL : !thin && role == 0 ? SG_WARN : SG_NONE; const Box b = { 0, 0, W[f] - 1, H[f] - 1 };
        const bool big = W[f] > 4 && H[f] > 3, half = schlucht_pct(60);
        if (thin) schlucht_part(b, z, H[f] > 4 && (full || (big && half)) ? (role ? SCHLUCHT_LOOP : SCHLUCHT_RING) : SCHLUCHT_CELLS, want.monsters < 2 && dice ? T_STORE : T_CELLS);
        else schlucht_part(b, z, W[f] > 5 && H[f] > 3 && half ? SCHLUCHT_CAVE : SCHLUCHT_CHAMBER, role == 0 ? T_NEST : role == 1 ? T_REST : T_STORE);
        schlucht_reach(b, o, H[f] - 1, z, 0);
        b_arch(o, H[f], z, 0); if (sign) b_beside(o, H[f], z, 0, sign);
        b_end();
        return true;
    }
    return false;
}
static void schlucht_measure(int *cells, int *thin)                /* what one gets to, and how much of it is one cell wide, as the kit counts it in the end */
{
    int all = 0, narrow = 0, rows = 0; schlucht_flood(s_nlock ? (1u << s_nlock) - 1 : 0); halls();
    for (int z = 1; z < MH; z++) {
        int c = 0, w = 0, more = 0;
        for (int i = z * AREA; i < (z + 1) * AREA; i++) {
            if (s_vis[i] >= 0) { c++; w += !s_hall[i]; continue; }
            if (kind(i) != B_PIPE && kind(i) != B_SCENERY) continue;
            bool by = false; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); by |= j >= 0 && s_vis[j] >= 0; }
            if (by) { more++; w += !s_hall[i]; }
        }
        all += c; if (c > 5) { rows += c + more; narrow += w; }
    }
    *cells = all; *thin = rows ? narrow * 100 / rows : 0;
}
/* a gallery from one part of a level through the rock to another that is far on foot: a round way, no blind end */
static bool schlucht_tunnel_from(int z)
{
    static int dist[AREA * 4], from[AREA * 4], q[AREA * 32]; int h = 0, t = 0, n = 0, best = -1, r = 0, a0 = 0; schlucht_look();
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_seen(x, y, z) && standsat(0, x, y, z) && s_rm[b_abs(x, y, z)] && !wetc(b_abs(x, y, z)) && !(s_fl[b_abs(x, y, z)] & (F_KEEP | F_FIX)) && (b_rn(++n) == 0)) a0 = y * MW + x;
    if (!n) FAIL("kein Anfang");
    for (int k = 0; k < AREA * 4; k++) dist[k] = 1 << 28;
    for (int d = 0; d < 4; d++) { dist[a0 * 4 + d] = 0; from[a0 * 4 + d] = -1; q[t++] = a0 * 4 + d; }
    const int v0 = s_vis[z * AREA + a0]; n = 0;
    while (h < t) {
        const int st = q[h++], a = st / 4, d0 = st & 3; if (a != a0 && !hard(z * AREA + a)) continue;
        for (int d = 0; d < 4; d++) {
            const int x = a % MW + DX[d], y = a / MW + DY[d], j = b_abs(x, y, z), k = (y * MW + x) * 4 + d, c = 1 + (d != d0 && a != a0 ? 2 : 0); if (j < 0 || x < 1 || y < 1 || x > 21 || y > 21) continue;
            if (hard(j) ? !schlucht_inner(x, y, z) : a == a0 || !standsat(0, x, y, z) || s_vis[j] < 0 || !s_rm[j] || wetc(j) || (s_fl[j] & (F_KEEP | F_FIX))) continue;
            if (hard(j)) { bool alone = true; for (int e = 0; e < 4; e++) { const int u = stepc(j, e); alone &= u < 0 || u == z * AREA + a || hard(u) || (s_vis[u] >= 0 && abs(s_vis[u] - v0) > 9) || u == z * AREA + a0; } if (!alone) continue; }
            if (dist[st] + c >= dist[k] || t >= AREA * 32) continue;
            dist[k] = dist[st] + c; from[k] = st; q[t++] = k;
            if (!hard(j) && dist[k] > 5 && dist[k] < 24 && abs(s_vis[j] - v0) > 9 && (b_rn(++n) == 0)) best = k;
        }
    }
    if (best < 0) FAIL("kein Ziel");
    for (int k = from[best]; k >= 0 && k / 4 != a0; k = from[k]) { b_way(k / 4 % MW, k / 4 / MW, k / 4 % MW, k / 4 / MW, z, R_PLATE | (r ? R_ADD : 0)); r = 1; }
    return true;
}
static bool schlucht_tunnel(int z) { for (int t = 0; t < 5; t++) if (schlucht_tunnel_from(z)) return true; return false; }
/* a block of rock stays in the middle of a hall, up to its ceiling: a way around it, no blind end */
static int schlucht_ceiling(int x, int y, int z)                    /* how many levels of air there are over this floor when nothing else is there, 0 = something is in the way */
{
    int n = 0; for (; n < 5; n++) { const int i = b_abs(x, y, z + n); if (i < 0) return 0; if (hard(i)) return n; if (kind(i) >= 0 || thing_(i) >= 0 || wetc(i) || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN | F_SKY)) || (n && (s_vis[i] >= 0 || (C1[i] & C_FLOOR)))) return 0; }
    return 0;
}
static bool schlucht_block(int z)
{
    static int8_t up[MW][MW]; static uint8_t way[MW][MW]; int n = 0, bx = 0, by = 0, bw = 0, bh = 0, best = 0; schlucht_look();
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        const int i = b_abs(x, y, z); const bool in = x > 0 && y > 0 && x < 22 && y < 22;
        way[y][x] = in && schlucht_seen(x, y, z) && s_rm[i] && !wetc(i) && kind(i) < 0; up[y][x] = way[y][x] ? (int8_t)schlucht_ceiling(x, y, z) : 0;
    }
    for (int h = 1; h < 10; h++) for (int w = 1; w < 10; w++) for (int y = 2; y + h < 22; y++) for (int x = 2; x + w < 22; x++) {
        if (w * h < 2 || w * h > 24 || !up[y][x]) continue;
        bool ok = true; int by_wall = 0;
        for (int b = -1; b <= h && ok; b++) for (int a = -1; a <= w && ok; a++) ok = way[y + b][x + a] && (a < 0 || b < 0 || a == w || b == h || up[y + b][x + a] == up[y][x]);
        if (!ok) continue;
        for (int b = -1; b <= h; b++) by_wall += b_solid(x - 2, y + b, z) + b_solid(x + w + 1, y + b, z);
        for (int a = -1; a <= w; a++) by_wall += b_solid(x + a, y - 2, z) + b_solid(x + a, y + h + 1, z);
        if (by_wall < best || by_wall < w + h + 2) continue;
        if (by_wall > best) { best = by_wall; n = 0; }
        if (b_rn(++n) == 0) { bx = x; by = y; bw = w; bh = h; }
    }
    if (!n) FAIL("kein Platz fuer einen Block");
    b_fill(bx, by, bx + bw - 1, by + bh - 1, z, z + up[by][bx] - 1);
    return true;
}
/* The walls of a hall in the rock are not ruled with a ruler: here and there a hollow, two to five cells long and one deep.  Returns how many cells that brought. */
static int schlucht_hollows(int z, int most, bool ways)
{
    int cells = 0; schlucht_look(); halls();
    for (int t = 0; t < most; t++) {
        int n = 0, bi = 0, bd = 0, bl = 0;
        for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) for (int d = 0; d < 4; d++) {
            const int e = d & 1 ? 2 : 1, i = b_abs(x, y, z), room = s_rm[stepc(i, d ^ 2)]; int len = 0;       /* d leads into the rock, e along the wall */
            if (!room || !hard(i) || s_room[room].sky || s_room[room].wet || hard(stepc(i, d ^ 2))) continue;
            for (int j = i; len < 5; j = stepc(j, e), len++) {
                const int in = stepc(j, d ^ 2), out = stepc(j, d);
                if (!hard(j) || !hard(out) || !hard(j - AREA) || !hard(j + AREA) || s_rm[in] != room || (!s_hall[in] && !ways) || s_vis[in] < 7 || kind(in) >= 0 || (s_fl[in] & (F_KEEP | F_FIX)) || !schlucht_inner(cx(j), cy(j), z)) break;
            }
            if (len < 2) continue;
            const int most_ = len; len = 2 + b_rn(most_ - 1);
            const int a = stepc(i, e ^ 2); int b = i; for (int k = 0; k < len; k++) b = stepc(b, e);
            if (!hard(a) || !hard(b)) continue;
            if (b_rn(++n) == 0) { bi = i; bd = e; bl = len; }
        }
        if (!n) break;
        const int at_ = bi; int room = 0; for (int d = 0; d < 4 && !room; d++) if (d != bd && d != (bd ^ 2) && !hard(stepc(at_, d))) room = s_rm[stepc(at_, d)];
        for (int k = 0, j = bi; k < bl; k++, j = stepc(j, bd)) { roomcell(room, j, R_PLATE); s_vis[j] = 9; cells++; }
    }
    return cells;
}
static bool schlucht_lost(void)                                     /* has something dug since then cut a way to a solution?  Such an attempt never comes right again: better to know at once than after all the work */
{
    reach(s_nlock ? (1u << s_nlock) - 1 : 0, DRY);
    for (int l = 0; l < s_nlock; l++) if (s_lock[l].by && !worked(l, DRY)) return true;
    return false;
}
static void schlucht_fill(void)                                     /* until the map has its size: where most rock is left, and as wide or narrow as the ways need it */
{
    int z[10], nz = 0, lo, hi, no = 0; b_range(&lo, &hi);
    for (int l = MH - 2; l > 0; l--) if (nz < 9 && (schlucht_p.plan >> l & 1) && l != schlucht_p.f - schlucht_p.bed && !(schlucht_p.lake && l == schlucht_p.d - 1)) z[nz++] = l;
    if (schlucht_p.bed == 2 && schlucht_p.d) z[nz++] = schlucht_p.d;
    const int goal = lo + (hi - lo) * (9 + schlucht_rn(16)) / 100;
    b_beat("Nebenhoehlen", 2, 2);
    int lost[10] = { 0 }, dug = 0, cells = 0, narrow = 0; bool grown = true;  /* how often in a row nothing found room on this level */
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        if (lost[k % nz] > 2) { no++; continue; }
        if (grown) schlucht_measure(&cells, &narrow);
        const int l = z[k % nz]; const bool thin = narrow < 35, first = k < nz;
        if (cells > goal && narrow > 32) break;
        schlucht_save(0); schlucht_p.wide = false;
        const bool full = cells > hi - 50; const int most = cells < lo + 12 && !first ? 41 : 34;      /* too small a map takes a passage rather than nothing */
        const bool big = cells < goal - 60 && first; schlucht_nooks = !big; if (big) schlucht_p.known = -1;
        bool ok = !full && (big ? schlucht_flat("Nebenhoehlen", "Nebenhoehlen", 0, l, -1, 60) : schlucht_nook(l, thin));
        if (ok) ok = schlucht_sound(!big);
        schlucht_nooks = false;
        if (!ok && !full && narrow < most) { schlucht_undo(0); ok = schlucht_tunnel(l); schlucht_nooks = true; ok = ok && schlucht_sound(true); schlucht_nooks = false; }
        if (!ok && narrow < 34) { schlucht_undo(0); ok = schlucht_block(l); schlucht_p.known = -1; ok = ok && schlucht_sound(true) && (schlucht_broad(false) >= schlucht_p.need || cells < schlucht_p.need); }
        if (!ok) { schlucht_undo(0); ok = !first && !full && (cells < goal || narrow > 32) && schlucht_flat("Nebenhoehlen", "Nebenhoehlen", 0, l, -1, 36) && schlucht_sound(false); if (!ok) schlucht_undo(0); }
        if (!ok && lost[k % nz] == 2 && cells < lo + 12) { schlucht_save(0); ok = schlucht_hollows(l, 4, false) > 0 && schlucht_sound(true); if (!ok) schlucht_undo(0); }
        no = ok ? 0 : no + 1; lost[k % nz] = ok ? 0 : lost[k % nz] + 1; grown = ok; if (ok) schlucht_p.dead = schlucht_blind();
        if (ok && s_gate && !(++dug & 3) && schlucht_lost()) return;
    }
    for (int k = 0; k < 7; k++) {                                   /* no rock is left for another room, but the walls still give: those of the halls, then those of the passages */
        schlucht_measure(&cells, &narrow); if (cells > lo + 4 || (k && narrow < 33)) break;
        schlucht_save(0); int more = 0; for (int l = 0; l < nz; l++) more += schlucht_hollows(z[l], k ? 1 : 4, k > 0);
        if (!more || !schlucht_sound(true)) schlucht_undo(0);
    }
}
static void schlucht_pockets(void)                                  /* corners of the gorge that the stairs have cut off stay rock */
{
    schlucht_look();
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (schlucht_p.a[y][x] == SCHLUCHT_CUT && b_stand(x, y, schlucht_p.f) && !schlucht_seen(x, y, schlucht_p.f) && b_open(x, y, GROUND) && !b_stand(x, y, GROUND)) { b_fill(x, y, x, y, schlucht_p.f, GROUND); schlucht_p.a[y][x] = SCHLUCHT_ROCK; }
}
static void schlucht_piers(void)                                    /* what carried the bridge when it was wide: one level short of it, nobody gets across on them */
{
    for (int arm = 0; arm < (schlucht_p.cut ? 2 : 1); arm++) for (int s = -2; s < 3; s += 4) for (int k = 0; k < 2; k++) {
        const int a = arm ? schlucht_p.cut : schlucht_p.x0, b = arm || !schlucht_p.cut ? schlucht_p.x1 : schlucht_p.x0 + 3, x = k ? b - 1 : a + 1, y = schlucht_p.by + s;
        if (b - a > 2 && b_stand(x, y, schlucht_p.f) && !(s_fl[b_abs(x, y, schlucht_p.f)] & F_KEEP)) b_put(x, y, schlucht_p.f, GROUND - schlucht_p.f - 1, P_PIPE);
    }
}
static bool schlucht_ledge(int seal, int area)                                    /* half way down: a hole in the wall behind the landing */
{
    static const int W[5] = { 5, 4, 4, 3, 3 }, H[5] = { 4, 4, 3, 3, 2 }; Spot s; (void)seal; (void)area;
    schlucht_survey(schlucht_p.m);
    for (int k = schlucht_rn(3); k < 5; k++) if (schlucht_spot(schlucht_p.m, W[k], H[k], &s)) {
        const int o = b_spotsite(&s), z = schlucht_p.m; const Box b = { 0, 0, W[k] - 1, H[k] - 1 };
        const int kind = W[k] > 3 && H[k] > 3 && schlucht_pct(50) ? SCHLUCHT_RING : SCHLUCHT_CHAMBER; schlucht_part(b, z, kind, T_NEST); schlucht_reach(b, o, H[k] - 1, z, 0); b_arch(o, H[k], z, 0); b_beside(o, H[k], z, 0, SG_WARN); b_end();
        return true;
    }
    return false;
}
static void schlucht_needles(int z)                                 /* what has not yet fallen: broken columns in rows at the bottom of the gorge or in a hall, never where they would close a way */
{
    int most = 0, bx = 0, by = 0, step = 4, tall[AREA];
    for (int k = 0; k < AREA; k++) tall[k] = schlucht_rn(3);
    #define SCHLUCHT_ROOMY(x, y) ((x) > 1 && (y) > 1 && (x) < 21 && (y) < 21 && !(s_fl[b_abs(x, y, z)] & F_KEEP) && !wetc(b_abs(x, y, z)) && thing_(b_abs(x, y, z)) < 0 && b_stand((x) - 1, (y) - 1, z) && b_stand(x, (y) - 1, z) && b_stand((x) + 1, (y) - 1, z) && b_stand((x) - 1, y, z) && b_stand(x, y, z) && b_stand((x) + 1, y, z) && b_stand((x) - 1, (y) + 1, z) && b_stand(x, (y) + 1, z) && b_stand((x) + 1, (y) + 1, z))
    for (int s = 4; s > 1 && most < 4; s--) for (int b = 0; b < s; b++) for (int a = 0; a < s; a++) {
        int n = 0; for (int y = 2 + b; y < 21; y += s) for (int x = 2 + a; x < 21; x += s) n += SCHLUCHT_ROOMY(x, y);
        if (n > most) { most = n; bx = 2 + a; by = 2 + b; step = s; }
    }
    for (int y = by; most && y < 21; y += step) for (int x = bx; x < 21; x += step) if (SCHLUCHT_ROOMY(x, y)) { int air = 1; while (air < 3 && z + air < GROUND && !b_solid(x, y, z + air)) air++; schlucht_p.posts++; b_put(x, y, z, z == schlucht_p.f ? 1 + tall[y * MW + x] % air : air, P_PIPE); }
}
static int schlucht_posts(void)                                      /* columns in rows in the hall that has most of them: at least four belong into every map */
{
    static int size[CELLS], got[CELLS]; static uint8_t post[CELLS]; int most = 0; halls(); memset(size, 0, sizeof size); memset(got, 0, sizeof got); memset(post, 0, sizeof post);
    for (int i = AREA; i < CELLS; i++) {
        size[s_hall[i]]++; const int b = kind(i); if (b < 0 || b == B_EXIT || b >= B_DOOR || (C1[i] & C_MOVES)) continue;
        int id = 0; bool ok = true; for (int d = 0; d < 4 && ok; d++) { const int j = stepc(i, d); ok = j >= 0 && s_hall[j] && kind(j) < 0 && (!id || id == s_hall[j]); if (ok) id = s_hall[j]; }
        post[i] = ok;
    }
    for (int i = AREA; i < CELLS; i++) if (post[i]) {
        bool row = false; for (int d = 0; d < 4; d++) for (int k = 2, j = stepc(stepc(i, d), d); k < 8 && j >= 0; k++, j = stepc(j, d)) row |= post[j];
        const int id = s_hall[stepc(i, 0)]; if (row && size[id] > 46 && ++got[id] > most) most = got[id];
    }
    return most;
}
static void schlucht_dress(void)                                    /* broken columns along the edge, stones and dead trees at the bottom */
{
    for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {
        const int a = schlucht_p.a[y][x];
        if (a == SCHLUCHT_LAND && schlucht_near(x, y, SCHLUCHT_CUT) && !((x + y) & 1)) {
            int free = 0; for (int b = -1; b < 2; b++) for (int c = -1; c < 2; c++) free += schlucht_at(x + c, y + b) == SCHLUCHT_LAND;
            if (free > 5 && abs(y - schlucht_p.by) > 2 && schlucht_pct(55)) { const int tall = 1 + schlucht_rn(3); schlucht_column(x, y, tall); }
        }
    }
}
static int schlucht_storeys(bool shafts)                            /* levels where one gets to at least six cells; with the shafts of lifts that pass them */
{
    int n = 0; schlucht_flood(s_nlock ? (1u << s_nlock) - 1 : 0);
    for (int z = 1; z < MH; z++) { int c = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) c += s_vis[i] >= 0; for (int k = 0; shafts && k < s_nlift; k++) c += s_lift[k].z0 < z && s_lift[k].z1 > z; n += c > 5; }
    return n;
}
/* the wings, each in the form schlucht_try() wants */
static bool schlucht_rocks(int seal, int area) { return schlucht_flat("Felshallen", "Hintere Halle", 1, GROUND, seal, area); }
static bool schlucht_caves(int seal, int area) { return schlucht_flat("Grotten", "Brutgrotte", 0, schlucht_p.f, seal, area); }
static bool schlucht_vaults(int seal, int area) { return schlucht_deep(schlucht_p.d, schlucht_p.f, seal, "Tiefe", "Unterste Halle", 0, area); }
static bool schlucht_beyond(int seal, int area) { return schlucht_deep(GROUND, schlucht_p.f, seal, "Felshallen", "Hintere Halle", 2, area); }
static bool schlucht_top(int seal, int area) { return schlucht_deep(schlucht_p.h2, schlucht_p.h, seal, "Hochsteg", "Hohe Hallen", 0, area); }
static bool schlucht_lowest(int seal, int area) { return schlucht_deep(schlucht_p.d2, schlucht_p.d, seal, "Tiefe", "Nebenhoehlen", 0, area); }
static bool schlucht_shelter(int seal, int area)                    /* a place to rest beside the bridge */
{
    Spot s; (void)seal; (void)area; b_beat("Unterstand", 0, 3);
    if (!b_spot(1, schlucht_p.by - 4, schlucht_p.x0 - 1, schlucht_p.by + 4, GROUND, 3, 2, &s)) return false;
    const int o = b_spotsite(&s); b_arch(o, 2, GROUND, 0); schlucht_part((Box){ 0, 0, 2, 1 }, GROUND, SCHLUCHT_CHAMBER, T_REST); b_end();
    return true;
}
static bool schlucht_shaft(int seal, int most) { (void)seal; schlucht_same = false; return schlucht_updown((Box){ 1, 1, 21, 21 }, schlucht_p.f, GROUND, 0, true, most); }
static bool schlucht_between(int seal, int area)                    /* a small level half way: for maps that need many of them */
{
    int z[MH], n = 0; (void)seal;
    for (int l = 2; l < MH - 3; l++) if (!(schlucht_p.plan >> l & 1) && ((schlucht_p.plan >> (l - 1) & 1) || (schlucht_p.plan >> (l + 1) & 1))) z[n++] = l;
    if (!n) return false;
    const int l = z[schlucht_rn(n)], to = schlucht_p.plan >> (l - 1) & 1 ? l - 1 : l + 1;
    schlucht_level(l);
    return schlucht_deep(l, to, -1, "Nebenhoehlen", "Nebenhoehlen", 0, area);
}
/* the gorge itself, before anything is cut into the rock */
static bool schlucht_open_air(void)
{
    static const int PAIR[5][2] = { { 10, 3 }, { 12, 3 }, { 18, 19 }, { 4, 19 }, { 10, 6 } };       /* what lives in a gorge */
    bool path = false;
    for (int t = 0; t < 24 && !path; t++) {                         /* a course that leaves no room for the path or for the view is drawn again */
        if (t % 6 == 0) schlucht_plan();
        memset(schlucht_p.a, 0, sizeof schlucht_p.a); memset(schlucht_p.step, 0, sizeof schlucht_p.step);
        schlucht_draw(); schlucht_sides(); schlucht_terrace();
        path = schlucht_spurs() && schlucht_descent();
    }
    if (!path) FAIL("kein Verlauf mit einem Weg hinab");
    const int pair = schlucht_rn(5); const bool swim = schlucht_pct(40); b_family(PAIR[pair][0], schlucht_p.q >= 4 && swim ? 17 : PAIR[pair][1]);
    schlucht_ground(); schlucht_bridge();
    b_start(schlucht_p.x0 - 2, schlucht_p.by - 1, schlucht_p.x0 - 3, schlucht_p.by + 1, GROUND, 1);      /* the first of them stands in front */
    schlucht_pockets();
    if (!schlucht_sound(false)) return false;
    if (schlucht_p.bed && !schlucht_river(0, 0)) FAIL("kein Platz fuer den Fluss");
    schlucht_piers(); schlucht_needles(schlucht_p.f); schlucht_dress(); schlucht_p.wide = true;
    return schlucht_sound(false);
}
/* does it keep to the figures of the plan?  Asked before the last and dearest questions, so that an attempt that fails costs less */
static bool schlucht_figures(void)
{
    int lo, hi, cells, narrow; b_range(&lo, &hi); schlucht_measure(&cells, &narrow); const int posts = schlucht_posts();
    if (s_gate && schlucht_broad(false) < (want.size ? 80 : 45)) { s_misfit = 20; FAIL("zu kleine Halle"); }
    const int off = (cells < lo + 3 ? (lo + 3 - cells) * 100 / lo + 1 : cells > hi - 15 ? (cells - hi + 15) * 100 / hi + 1 : 0) + (narrow < 31 ? (31 - narrow) * 3 : 0) + (posts < 4 ? 9 : 0);
    if (!off || !s_gate) return true;
    s_misfit = off; FAIL(posts < 4 ? "zu wenige Saeulen" : narrow < 31 ? "zu wenige schmale Wege" : cells < lo + 3 ? "zu wenige Felder" : "zu viele Felder");
}
/* no passage without a rhythm: wherever one would walk more than a few cells between bare walls, a column stands in the wall, crystal glows, somebody has not got any further */
static bool schlucht_told(int i)                                     /* is there something at this cell or beside it? */
{
    for (int dy = -1; dy < 2; dy++) for (int dx = -1; dx < 2; dx++) {
        const int j = ci(cx(i) + dx, cy(i) + dy, cz(i)); if (j < 0) continue;
        if (thing_(j) >= 0 || kind(j) > 0) return true;
        if (dx * dy == 0 && (hard(j) ? s_sg[j] || (C1[j] & C_PANEL) : wetc(j) || (j >= AREA && wetc(j - AREA)))) return true;
    }
    return false;
}
static void schlucht_rhythm(void)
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
                if (!T[a] || schlucht_told(z * AREA + a)) { D[a] = 0; q[t++] = a; }
            }
            while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + a, d) - z * AREA; if (j >= 0 && F[j] && D[j] == 99) { D[j] = (uint8_t)(D[a] + 1); q[t++] = j; } } }
            for (int a = 0; a < AREA; a++) if (F[a] && T[a] && !no[a] && D[a] > 2 && (best < 0 || abs(D[a] - 4) < abs(D[best] - 4))) best = a;
            if (best < 0) break;
            const int x = best % MW, y = best / MW, i = z * AREA + best; no[best] = 1;
            if (s_fl[i] & F_SKY) continue;                          /* in the gorge one looks at other things */
            for (int n = 0; n < 4 && !done; n++) {
                const int d = (d0 + n) & 3, X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
                if (X < 1 || Y < 1 || X > MW - 2 || Y > MW - 2 || !diggable(0, X, Y, z) || !hard(ci(X, Y, z - 1)) || !hard(ci(X, Y, z + 1)) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z) || schlucht_beside(X, Y, X, Y, z)) continue;
                b_clear(X, Y, X, Y, z, z); b_put(X, Y, z, 1, look ? P_PIPE : P_FIELD); done = true;
            }
            if (!done && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN))) C1[i] |= C_AUX | (uint32_t)(look & 1 ? 14 : 15) << 28;         /* somebody has not got any further */
        }
    }
}
static bool schlucht_build(void)
{
    int lo, hi; b_range(&lo, &hi);
    bool open = false; for (int k = 0; k < 4; k++) schlucht_last[k].set = false;
    schlucht_was[0].map.set = schlucht_was[1].map.set = false;
    for (int t = 0; t < 5 && !open; t++) { schlucht_save(0); open = schlucht_open_air(); if (!open) schlucht_undo(0); }
    if (!open) return false;
    schlucht_try(schlucht_shelter, -1, 0, 2);
    bool hidden = false; const int soon = b_rn(3); if (want.puzzles && soon) hidden = schlucht_try(schlucht_hidden, -1, 0, 4);       /* the straight way for the stone is easiest found while the rock is whole */
    if (schlucht_p.m) schlucht_try(schlucht_ledge, -1, 0, 3);
    /* the wings: whoever comes first breaks a seal, as long as there are any; which one that is the dice say. A lock inside a wing joins the queue: another wing opens it.
     * What lies deepest and highest is asked first, so that no level is there for nothing; a wing that opens nothing stays small. */
    static const SchluchtWork WING[7] = { schlucht_rocks, schlucht_caves, schlucht_high, schlucht_vaults, schlucht_beyond, schlucht_lowest, schlucht_top };
    int wing[7], n = 0, todo[8], left = schlucht_p.nseal; const bool flat = want.size == 2 && !want.levels;       /* much room on few levels: every wing has to be a large one */
    const int area = flat ? 200 : b_by(want.levels > 1 ? 46 : 56, 110, 150, want.size);
    for (int k = 0; k < left; k++) todo[k] = k;
    b_mix(todo, left); const bool up = schlucht_pct(50);
    for (int k = 0; k < 2; k++) if ((k == 0) == up) { if (schlucht_p.h) wing[n++] = 2; if (schlucht_p.h2) wing[n++] = 6; } else { if (schlucht_p.d) wing[n++] = 3; if (schlucht_p.d2) wing[n++] = 5; }
    const int first = n; if (want.size) wing[n++] = 4;
    wing[n++] = 1; wing[n++] = 0; b_mix(wing + first, n - first);
    for (int round = 0; round < 5 && (!round || left); round++) for (int k = 0; k < n; k++) {
        const int w = wing[k]; schlucht_p.far = b_by(left > 1 ? 0 : 36, left > 1 ? 26 : 42, left > 1 ? 36 : 52, want.size) * (3 - round) / 3; if (schlucht_p.far < 0) schlucht_p.far = 0;       /* a solution has to be worth the way */
        const int room = schlucht_lim(hi - b_cells() - 90, 50, flat ? 250 : 180), of = w == 3 || w == 5 ? room : w == 2 || w == 4 || w == 6 ? (flat ? 170 : b_by(50, 80, 110, want.size)) : area, had = schlucht_p.nall;
        if (round && !left) break;
        if (!round && k == 2 && want.puzzles && !hidden) hidden = schlucht_try(schlucht_hidden, -1, 0, 4);          /* once more while there still is room */
        if (left && schlucht_try(WING[w], todo[0], round ? of / (round < 3 ? round + 1 : 3) : of, 3)) { left--; for (int j = 0; j < left; j++) todo[j] = todo[j + 1]; if (schlucht_p.nall > had) todo[left++] = had; }
        else if (!round && (w < 5 || flat || schlucht_storeys(false) < schlucht_p.least)) { static const int IDLE[3][3] = { { 54, 50, 48 }, { 80, 65, 50 }, { 170, 90, 60 } }; const int most = IDLE[want.size][want.levels]; schlucht_try(WING[w], -1, of > most ? most : of, 2); }
    }
    if (left) FAIL("zu wenige Fluegel");
    if (want.puzzles && !hidden && !schlucht_try(schlucht_hidden, -1, 0, 9)) FAIL("kein Platz fuer ein Kistenraetsel");
    schlucht_try(schlucht_gallery, -1, b_by(14, 19, 24, want.size), 4);
    if (schlucht_p.d2 && schlucht_storeys(false) < schlucht_p.least) schlucht_try(schlucht_lowest, -1, 36, 3);
    if (schlucht_p.h2 && schlucht_storeys(false) < schlucht_p.least) schlucht_try(schlucht_top, -1, 36, 3);
    for (int k = 0; k < 6 && schlucht_storeys(false) < schlucht_p.least; k++) schlucht_try(schlucht_between, -1, 20, 2);
    if (s_gate && schlucht_storeys(false) < schlucht_p.least) { s_misfit = 15; FAIL("zu wenige Ebenen"); }
    if (s_nlift < 5 && (!s_nlift || schlucht_pct(60))) schlucht_try(schlucht_shaft, -1, s_nlift ? 4 : 12, 2);
    schlucht_save(0); for (int l = 2; l < MH - 3; l++) if (schlucht_p.plan >> l & 1) schlucht_hollows(l, 3 + want.size, false);
    if (!schlucht_sound(true)) schlucht_undo(0);
    schlucht_late = true; schlucht_fill(); schlucht_late = false;
    if (s_gate && schlucht_lost()) FAIL("Loesung nicht erreicht");
    for (int l = MH - 3; l > 1 && schlucht_posts() < 5; l--) if (schlucht_p.plan >> l & 1) { schlucht_save(0); schlucht_needles(l); if (!schlucht_sound(false)) schlucht_undo(0); }
    if (!schlucht_figures()) return false;
    schlucht_p.wide = true; schlucht_p.known = -1; schlucht_last_one = true; const bool sound = schlucht_sound(false); schlucht_last_one = false; if (!sound) return false;
    if (schlucht_storeys(true) > schlucht_p.most) FAIL("zu viele Ebenen");
    schlucht_p.dead = schlucht_blind(); if (!schlucht_ends(0)) FAIL("zu viele Enden");
    for (int i = AREA; i < CELLS; i++) if (kind(i) == B_PIPE && kind(i - AREA) < 0) C1[i] |= C_FLOOR;      /* a column over the space below has a floor to stand on: no hole beside it */
    b_niches(7, SG_NONE); schlucht_rhythm();
    return b_ok();
}
