/* The space port: a launch field between hangars, a control tower over it, ships of stone and light on it and in the hangars; below it docks, fuel tanks and the ducts for the fire of the engines.
 *
 * THE MISSION   one arrives at the southern end of the field and sees what one has come for: the way out, with EXIT on both sides, shut. It is the gate in the foot of the control tower, or
 *               the hatch of a great ship that stands ready to start, or the hatch of a rocket across its launch pit, and the gangway to it is missing. The wings, each with a danger and a way
 *               back of its own: the western hangar (guards round a ship, one can go aboard or up to the gallery), the eastern hangar (often shut, it opens before everybody's eyes when
 *               its seal is broken), the control room on top of the tower (a winding stair, the view over everything), the floors below the field, whose deepest always holds a
 *               solution, guarded by the strongest pack. From down there a service lift goes up into a booth on the field: its door opens from inside only, one comes out in the light, and
 *               sees the gate that has just opened. A crew room to rest lies on the way, the exit itself is quiet.
 * WHAT CHANGES  the shape of the port (two hangars side by side with the tower between them; a runway between hangars that face each other, the tower at its end; a great ship in the middle
 *               of the field; a rocket in a launch pit; the tower in the middle and the hangars in opposite corners, everything turned by half), the great ship (transport, saucer, freighter,
 *               lander), the ships in the hangars (fighter, shuttle, launch, pod, one still in ribs), roofs and gates of the hangars, the tower and its head, what stands on the field;
 *               one to three floors below in any order, each lying another way round: docks with ships in them, fuel tanks, fire ducts, pumps, quarters; how many seals there are, of what
 *               kind, and in which wing each is broken.
 * HOW           hangar_plan() rolls everything, hangar_field() and the buildings draw it, every one in coordinates of its own; ships are small drawings, level by level (hangar_art);
 *               then the floors, the ways between them, the solutions, and side rooms in pairs until size and narrow ways are right. */

enum { HANGAR_FRONT, HANGAR_LANE, HANGAR_PAD, HANGAR_PIT, HANGAR_TURN, HANGAR_FORMS };             /* shapes of the port */
enum { HANGAR_OPEN, HANGAR_HALF, HANGAR_CURTAIN, HANGAR_GLASS, HANGAR_GATES };                     /* gates of a hangar */
enum { HANGAR_DOCK, HANGAR_TANKS, HANGAR_DUCT, HANGAR_PUMPS, HANGAR_CREW, HANGAR_PLANS };          /* what a floor below is */
enum { HANGAR_ATGATE, HANGAR_ATBRIDGE, HANGAR_ATHALL };                                            /* where a seal is */
enum { HANGAR_G0, HANGAR_G1, HANGAR_G2, HANGAR_GTOP, HANGAR_GWEST, HANGAR_GEAST, HANGAR_GOALS };   /* where it is broken: on a floor, in the control room, in a hangar */
enum { HANGAR_STORE, HANGAR_NEST, HANGAR_PEACE, HANGAR_SEAL };                                     /* what a chamber is for */
typedef struct { int x, y, z, d, room; bool set, used; } HangarGoal;                               /* one stands at x, y and looks to d, in the coordinates of the map */
typedef struct { int len; bool raised, in; int sy, ax, ay, ad, gy; const char *a[3]; } HangarShip; /* five cells wide, the nose in the last row; sy: foot of a ramp, -1 = none; ax..: the hatch; gy: the seat of the pilot */
typedef struct { int w, h, gx, gy, gz; const char *a[7]; } HangarGreat;                            /* gx, gy: its hatch, gz levels above the ground, behind it at least four rows of hull */
static struct {
    int form, x0, x1, y0, y1;       /* the field */
    int d, w, hy; bool bay;  /* the hangars: depth, width, first row; bay: beside the arrival */
    int roof[2], gate[2], ship[2]; bool gallery[2];
    int tx, ty, tn, head; bool top, tside;      /* the tower: its north west corner, how high the control room lies, the shape of the head; can one go up; is its door on the right */
    int great, gx0, gy0, dress, ground, wall;
    int pc, zp;                     /* the pit: its middle row, its level */
    int ns, nk, what[4], where[4], at[4], seal[4];      /* the seals, the gates of the exit from outside inwards; nk: how many of them are gates of the exit */
    int nfl, fl[3], plan[3], alt[3], row[3], turn[3]; bool flip[3], low[3], tile[3];
    HangarGoal goal[HANGAR_GOALS];
    int bx, by; bool lane;          /* the booth of the service lift; a crate has been pushed */
    int sx, sy;
} hangar_p;

static int hangar_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static bool hangar_pct(int p) { return !want.safe && b_pct(p); }
static int hangar_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- the ships. # hull  o light  | pipe  . inside; rows from tail to nose, levels from the ground up */
static const HangarShip hangar_small[] = {
    { 6, false, false, -1, 0, 0, 0, 0, { "     / # # / | | /     /  |  /     ", " # # /#####/#####/ ### / ### /  #  ", "#   #/#   #/  #  /  o  /     /     " } },                    /* fighter */
    { 6, false, true, -1, 3, 3, 1, 4, { " ### / #.# /##.##/ #.# / #.# / #o# ", "#   #/#####/#####/ ### / #o# /  #  ", "#   #/# # #/  #  /     /     /     " } },                       /* shuttle, lies on its belly */
    { 7, true, true, 0, 0, 0, 0, 5, { "     /|   |/     /     / | | /     /     ", "#   #/## ##/##.##/##.##/ #.# / #.# / #o# ", "#   #/#   #/ ### / ### / ### / #o# /     " } },      /* launch with a ramp at its tail */
    { 6, false, false, -1, 0, 0, 0, 0, { "| # |/     /| # |/     /| # |/     ", "|###|/  #  /|###|/  #  /|###|/  #  ", "|   |/     /|   |/     /|   |/     " } },                    /* one in ribs */
    { 4, false, true, -1, 3, 1, 1, 2, { " ### /##.# /##.##/ #o# ", "#   #/ ### / #o# /     ", "#   #/     /     /     " } } };                                                                    /* pod */
enum { HANGAR_FIGHTER, HANGAR_SHUTTLE, HANGAR_LAUNCH, HANGAR_RIBS, HANGAR_POD };
static const HangarGreat hangar_big[] = {
    { 11, 9, 5, 7, 1, { "           /  |     |  /           /           /  |     |  /           /    | |    /           /    ###    ",       /* transport: wings, two engines, tail fins */
        "  ##   ##  / #### #### /###########/###########/###########/ ######### /   #####   /   #####   /           ",
        "  o#   #o  /  ##   ##  /   #####   /   #####   /   #####   /   #####   /   #####   /   #####   /           ",
        "  #     #  /  #     #  /    ###    /     #     /           /    ###    /   #ooo#   /           /           ", "  #     #  /           /           /           /           /           /           /           /           " } },
    { 9, 9, 4, 7, 1, { "         /  |   |  /         /    |    /   | |   /         /  |   |  /         /   ###   ",                          /* saucer: a disc on legs, a ring of light, a dome */
        "  #####  / ####### /#########/#########/#########/#########/ ####### /  #####  /         ",
        "         /  #####  / #ooooo# / #o###o# / #o###o# / #o###o# / #ooooo# /         /         ",
        "         /         /   ooo   /  o###o  /  o###o  /  o###o  /   ooo   /         /         ", "         /         /         /   ###   /   ###   /   ###   /         /         /         ", "         /         /         /         /    |    /         /         /         /         " } },
    { 9, 10, 4, 8, 1, { "         /| |   | |/         /   | |   /         /   | |   /         /   | |   /         /   ###   ",            /* freighter: a spine with containers on both sides, the bridge in front */
        "#o#   #o#/#########/#########/  #####  /#########/#########/#########/  #####  /  #####  /         ",
        "###   ###/###   ###/  #####  /   ###   /## ### ##/## ### ##/## ### ##/  #####  /  #####  /         ",
        " #     # /         /         /         /##     ##/##     ##/         /  #####  /  #ooo#  /         ", "         /         /         /         /         /         /         /  |###|  /         /         " } },
    { 9, 9, 4, 6, 2, { "#       #/         /         /    |    /   | |   /         /         /         /#       #",                              /* lander: a drum high on four bent legs */
        "#       #/ |     | /         /    |    /   | |   /         /         / |     | /#       #",
        " |     | / ####### / ####### / ####### / ####### / ####### / ####### / |     | /         ",
        "         /  #####  / ####### / ####### / ####### / ####### /  #####  /         /         ",
        "         /         /  #####  /  #####  /  #####  /  ooooo  /         /         /         ", "         /         /         /   ###   /   ###   /         /         /         /         " } } };
enum { HANGAR_TRANSPORT, HANGAR_SAUCER, HANGAR_FREIGHTER, HANGAR_LANDER, HANGAR_BIGS };
/* Hulls are of steel: the crate of the setting, but one that nobody can push. It is light where all walls are dark, so one sees a ship from afar. For the kit it is no wall: whatever is dug or
 * hung with signs has to be stone */
static void hangar_steel(int x0, int y0, int x1, int y1, int z0, int z1)
{
    for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int k = 0; k < s_nim; k++) {
        const int i = at(k, x, y, z); if (i < 0 || cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21 || (s_fl[i] & F_FIX)) continue;
        wall_(i); C1[i] = C_BLOCK | C_OPAQUE | (uint32_t)B_CRATE << 11;
    }
}
static int hangar_inside;                                           /* the room inside the ship drawn last */
static void hangar_art(const char *s, int ox, int oy, int z)
{
    for (int x = 0, y = 0; *s; s++) {
        if (*s == '/') { x = 0; y++; continue; }
        const int X = ox + x, Y = oy + y; x++;
        if (*s == '#') hangar_steel(X, Y, X, Y, z, z);
        else if (*s == 'o') { b_clear(X, Y, X, Y, z, z); b_put(X, Y, z, 1, P_FIELD); }
        else if (*s == '|') b_put(X, Y, z, 1, P_PIPE);
        else if (*s == '.') { const int r = b_room(X, Y, X, Y, z, 1, R_PLATE | (hangar_inside ? R_ADD : 0)); if (!hangar_inside) hangar_inside = r; }
    }
}
static void hangar_mark(int g, int x, int y, int z, int d, int room)
{
    const int i = b_abs(x, y, z); if (i < 0) { bad("Ziel ausserhalb der Karte"); return; }
    hangar_p.goal[g] = (HangarGoal){ cx(i), cy(i), z, dirof(0, d), room, true, false };
}
static void hangar_smallship(int kind, int ox, int oy, int z, int goal)          /* goal: the seat of the pilot is a place to solve something, -1 = it is not */
{
    const HangarShip *q = &hangar_small[kind]; hangar_inside = 0;
    for (int l = 0; l < 3; l++) hangar_art(q->a[l], ox, oy, z + l);
    if (!q->in) return;
    b_use(hangar_inside, goal >= 0 ? T_GUARD : T_STORE);
    if (q->sy >= 0) b_stairs(ox + 2, oy + q->sy, z, 2, 1); else b_arch(ox + q->ax, oy + q->ay, z, q->ad);
    if (goal >= 0) hangar_mark(goal, ox + 2, oy + q->gy, z + q->raised, 2, hangar_inside);
}

/* ---------------------------------------------------------------- the plan */
static void hangar_seals(void)                                      /* which seals there are, and which wing breaks which */
{
    const int last = hangar_p.nfl - 1; int n = 0, kind[3] = { LK_FIELD, LK_KEY, LK_SWITCH }; if (!want.safe) b_mix(kind, 3);
    hangar_p.ns = b_by(1, 2, 3, want.puzzles); hangar_p.nk = 0;
    const bool hall = hangar_p.ns > 1 && (hangar_p.ns > 2 || hangar_pct(50));
    if (hangar_p.form == HANGAR_PIT) { hangar_p.where[n] = HANGAR_ATBRIDGE; hangar_p.what[n++] = LK_FLOOR; }
    while (n < hangar_p.ns - hall) { hangar_p.where[n] = HANGAR_ATGATE; hangar_p.what[n] = kind[hangar_p.nk % 3]; hangar_p.nk++; n++; }
    if (hall) {                                                     /* a field once on a map, and rather before the exit */
        hangar_p.where[n] = HANGAR_ATHALL; hangar_p.what[n] = kind[2];
        if (kind[2] == LK_FIELD) { hangar_p.what[n] = LK_SWITCH; for (int s = 0; s < n; s++) if (hangar_p.what[s] == LK_SWITCH) hangar_p.what[s] = LK_FIELD; }
        n++;
    }
    /* the deepest floor always has one, the shut hangar always hides one */
    int may[5], nf = 0;
    if (last > 0) may[nf++] = HANGAR_G0;
    if (hangar_p.top) may[nf++] = HANGAR_GTOP;
    if ((hangar_p.gallery[0] || hangar_small[hangar_p.ship[0]].in)) may[nf++] = HANGAR_GWEST;
    if (last > 1) may[nf++] = HANGAR_G1;
    if (!hall && (hangar_p.gallery[1] || hangar_small[hangar_p.ship[1]].in)) may[nf++] = HANGAR_GEAST;
    if (!want.safe && nf > 1) b_mix(may, nf);
    int order[4] = { 0, 1, 2, 3 }; const int m = n - hall; if (!want.safe && m > 1) b_mix(order, m);
    int f = 0;
    if (hall && m < 2) { hangar_p.at[0] = HANGAR_GEAST; hangar_p.at[1] = last; return; }            /* below, then the hangar, then the exit */
    for (int k = 0; k < m; k++) hangar_p.at[order[k]] = k == 0 ? last : k == 1 && hall ? HANGAR_GEAST : f < nf ? may[f++] : last;
    if (hall) hangar_p.at[n - 1] = f < nf ? may[f++] : last;
}
static void hangar_plan(void)
{
    memset(&hangar_p, 0, sizeof hangar_p);
    const int size = want.size, lev = want.levels, wet = want.water;
    /* which shapes carry the size and the number of levels that are asked for */
    static const uint8_t CAN[3][3] = { { 0x0F, 0x0F, 0x03 }, { 0x17, 0x1F, 0x1F }, { 0x17, 0x1F, 0x1F } }; const bool tight = !size && lev == 2;
    unsigned can = CAN[size][lev]; if (!lev && wet && size) can &= ~(1u << HANGAR_PAD); if (!lev && wet && size == 2) can = 1u << HANGAR_FRONT | 1u << HANGAR_TURN;
    int may_[2 * HANGAR_FORMS], forms = 0; for (int k = 0; k < HANGAR_FORMS; k++) if (can >> k & 1) { may_[forms++] = k; if (k != HANGAR_LANE) may_[forms++] = k; }
    const int form = may_[hangar_rn(forms)]; hangar_p.form = form;
    hangar_p.w = 9; hangar_p.d = form == HANGAR_LANE ? 9 : tight ? 10 : 9 + hangar_rn(size ? 3 : 2);
    hangar_p.bay = form == HANGAR_PAD || form == HANGAR_PIT; if (hangar_p.bay) { hangar_p.d = 7; }
    for (int s = 0; s < 2; s++) { hangar_p.roof[s] = hangar_rn(4); hangar_p.gate[s] = hangar_rn(HANGAR_GATES); }
    if (hangar_pct(60)) hangar_p.roof[1] = hangar_p.roof[0];
    hangar_p.head = hangar_rn(4); hangar_p.dress = hangar_rn(5); if (hangar_p.bay && hangar_p.dress == 2) hangar_p.dress = 4;         /* crates would fill the pit or stand on the ramp of the ship */
    hangar_p.ground = hangar_rn(3); hangar_p.wall = hangar_rn(3);
    hangar_p.great = hangar_rn(HANGAR_BIGS); hangar_p.tn = hangar_pct(form == HANGAR_PAD || form == HANGAR_PIT ? 60 : 25) ? 6 : 3; hangar_p.tside = hangar_rn(2);
    /* levels: ground, floors, then what fits */
    const int least = b_by(3, 5, 7, lev), most = b_by(4, 6, 9, lev); int used;
    hangar_p.nfl = tight && (wet || form == HANGAR_FRONT) ? 2 : b_by(1 + (size > 0), 2, 3, lev); if (size == 2 && lev == 1) hangar_p.nfl = form == HANGAR_FRONT || form == HANGAR_TURN ? 2 + hangar_rn(2) : 3;
    if (size == 2 && !lev && (form == HANGAR_LANE || form == HANGAR_PAD)) hangar_p.nfl = 3;
    used = 1 + hangar_p.nfl + (form == HANGAR_PIT || (tight && form == HANGAR_FRONT)); const int slack = form == HANGAR_PAD;      /* the cabin of a ship and the stairs on both sides make a level */
    bool basin = wet && form != HANGAR_PIT; used += basin;
    int more[2] = { 0, 1 }; if (!want.safe) b_mix(more, 2);
    for (int k = 0; k < 2; k++) if (used + slack < most && (used < least || hangar_pct(lev ? 85 : 45))) {
        if (more[k]) { hangar_p.top = true; used++; } else if (!hangar_p.bay) { const int s = hangar_rn(2); hangar_p.gallery[s] = true; hangar_p.gallery[!s] = lev == 2 || hangar_pct(30 * lev); used++; }
    }
    if (used < least) { basin = true; used++; }                     /* without water the duct lies lower than its ledges all the same */
    /* ships that fit */
    for (int s = 0; s < 2; s++) {
        int may[5], n = 0; const int room = hangar_p.d - 3;
        for (int k = 0; k < 5; k++) if (hangar_small[k].len <= room && !(hangar_small[k].raised && (used >= most || (lev < 2 && (s || hangar_p.gallery[0] || hangar_p.gallery[1])))) && (k != HANGAR_POD || room < 6) && !(s && k == hangar_p.ship[0] && room > 5)) may[n++] = k;
        hangar_p.ship[s] = n ? may[hangar_rn(n)] : HANGAR_POD;
    }
    if (tight && form == HANGAR_FRONT) hangar_p.ship[0] = HANGAR_LAUNCH;
    if (!hangar_p.gallery[1] && !hangar_small[hangar_p.ship[1]].in) {  /* the eastern one has to hold something */
        if (hangar_small[hangar_p.ship[0]].in) { const int t = hangar_p.ship[0]; hangar_p.ship[0] = hangar_p.ship[1]; hangar_p.ship[1] = t; } else hangar_p.ship[1] = hangar_p.bay ? HANGAR_POD : HANGAR_SHUTTLE;
    }
    /* the floors: docks where there are no hangars above */
    int plan[4] = { HANGAR_TANKS, HANGAR_DUCT, HANGAR_PUMPS, HANGAR_CREW }, rows[3] = { 7 + hangar_rn(3), 13 + hangar_rn(3), 10 + hangar_rn(3) }; if (!want.safe) { b_mix(plan, 4); b_mix(rows, 3); }
    const bool docks = hangar_pct(!size ? 0 : hangar_p.bay ? 75 : 35); const int dock = docks ? hangar_rn(hangar_p.nfl) : -1;
    for (int f = 0, k = 0; f < hangar_p.nfl && k < 5; f++) {
        hangar_p.fl[f] = 8 - 3 * f; if (!size && plan[k] == HANGAR_TANKS && k < 3 && hangar_rn(3)) k++;          /* a small map is better off with passages than with halls */
        hangar_p.plan[f] = f == dock ? HANGAR_DOCK : plan[k++]; hangar_p.alt[f] = hangar_rn(3); if (!size && hangar_p.plan[f] == HANGAR_DUCT) hangar_p.alt[f] = 0;
        hangar_p.row[f] = rows[f]; hangar_p.turn[f] = hangar_rn(4); hangar_p.flip[f] = hangar_rn(2); hangar_p.tile[f] = hangar_rn(2);
        if (f && ((hangar_p.turn[f] ^ hangar_p.turn[f - 1]) & 1) == 0 && !want.safe) hangar_p.turn[f] ^= 1;
    }
    if (basin) {                                                    /* one floor with basins in it */
        int f = -1; for (int k = 0; k < hangar_p.nfl; k++) if (hangar_p.plan[k] != HANGAR_DOCK && hangar_p.plan[k] != HANGAR_CREW && !(wet == 2 && hangar_p.plan[k] == (size ? HANGAR_PUMPS : HANGAR_TANKS)) && !(wet == 2 && size && hangar_p.plan[k] == HANGAR_TANKS) && (f < 0 || hangar_rn(2))) f = k;
        if (f < 0) { f = dock == 0 && hangar_p.nfl > 1 ? 1 : 0; hangar_p.plan[f] = HANGAR_DUCT; }
        hangar_p.low[f] = true;
    }
    bool rich = form != HANGAR_LANE && form != HANGAR_PIT;                                /* on the runway there is no room for columns: then below */
    for (int f = 0; f < hangar_p.nfl; f++) rich |= hangar_p.plan[f] == HANGAR_CREW || hangar_p.plan[f] == HANGAR_PUMPS || (hangar_p.plan[f] == HANGAR_DUCT && !hangar_p.low[f]) || ((hangar_p.plan[f] == HANGAR_TANKS) == (hangar_p.alt[f] != 1) && hangar_p.plan[f] != HANGAR_DUCT && !(hangar_p.plan[f] == HANGAR_DOCK && hangar_p.alt[f] != 0));
    if (!rich) { const int f = hangar_p.nfl - 1; if (hangar_p.plan[f] != HANGAR_DOCK) hangar_p.plan[f] = HANGAR_TANKS; hangar_p.alt[f] = 0; }
    hangar_seals();
    for (int s = 0; s < hangar_p.ns; s++) if (hangar_p.where[s] == HANGAR_ATHALL) hangar_p.gate[1] = HANGAR_GLASS;
    /* where everything stands */
    const int hw = b_by(form == HANGAR_FRONT ? 9 : 8, 9, 10, size), td = 6 + hangar_p.nk; hangar_p.x0 = 11 - hw; hangar_p.x1 = 11 + hw; hangar_p.y0 = 1; hangar_p.y1 = 21; hangar_p.sx = 10; hangar_p.sy = 20;
    switch (form) {
    case HANGAR_FRONT: {
        if (!size) { hangar_p.y1 = 19; hangar_p.sy = 18; }
        const int out = hangar_rn(3) - 1; hangar_p.y0 = hangar_p.d; hangar_p.tx = 9; hangar_p.ty = hangar_lim(hangar_p.d + out - td, 0, 5); 
        hangar_p.tside = false; hangar_p.bx = hangar_p.x1 - 2; hangar_p.by = size ? hangar_p.y1 - 2 - hangar_rn(4) : 13; break; }
    case HANGAR_LANE:
        hangar_p.tx = 9; hangar_p.ty = 0; hangar_p.hy = td + 1; hangar_p.y0 = td; if (hangar_p.hy > 10) hangar_p.hy = 10;
        hangar_p.bx = hangar_p.x1 - 2; hangar_p.by = 20; break;
    case HANGAR_PAD: case HANGAR_PIT:
        hangar_p.tx = 1; hangar_p.ty = 1 + hangar_rn(2); hangar_p.pc = 7; hangar_p.zp = 9; hangar_p.x0 = size ? 1 : 5; hangar_p.x1 = 22 - hangar_p.x0; hangar_p.hy = 13; hangar_p.tside = true;
        hangar_p.gx0 = 11 - hangar_big[hangar_p.great].gx; hangar_p.gy0 = 2 + hangar_rn(2);
        hangar_p.bx = 19; hangar_p.by = 10; break;
    default:
        hangar_p.x0 = 1; hangar_p.x1 = 21; hangar_p.tx = 9; hangar_p.ty = 6 + hangar_rn(2); hangar_p.sx = 6; if (!size) { hangar_p.x0 = hangar_p.y0 = 2; hangar_p.x1 = hangar_p.y1 = 20; hangar_p.sy = 19; }
    }
}

/* ---------------------------------------------------------------- the field */
static void hangar_field(void)
{
    const int x0 = hangar_p.x0, x1 = hangar_p.x1, y0 = hangar_p.y0, y1 = hangar_p.y1, z = GROUND, form = hangar_p.form, T = z + (hangar_p.wall > 0); int r;
    b_fill(0, 0, 22, 22, z, T);
    if (hangar_p.wall == 2) for (int k = 0; k < 23; k += 3) { b_fill(k, 22, k, 22, T + 1, T + 1); b_fill(0, k, 0, k, T + 1, T + 1); b_fill(22, k, 22, k, T + 1, T + 1); }
    const int cut = form == HANGAR_TURN ? 16 : y1 - 2; const unsigned how = R_SKY | (hangar_p.ground == 1 ? 0 : R_PLATE);
    b_beat("Ankunft", 0, 1);
    if (form == HANGAR_LANE) {
        const int s0 = hangar_p.hy + hangar_p.w;
        b_clear(9, y0, 13, y1, z, 18); b_clear(x0, s0, x1, y1, z, 18); b_room(x0, cut, x1, y1, z, 1, how);
        b_beat("Startfeld", 2, 1); r = b_room(9, y0, 13, cut - 1, z, 1, how); if (s0 < cut) b_room(x0, s0, x1, cut - 1, z, 1, how | R_ADD); b_use(r, T_HALL);
        b_sym(SYM_X); b_clear(8, 1, 8, y0, z, 18); const int l = b_way(8, 1, 8, y0, z, how); b_use(l, T_CELLS); b_sym(SYM_NONE);          /* a passage on both sides of the tower */
    } else if (hangar_p.bay) {
        b_clear(x0, y0, x1, 12, z, 18); b_clear(7, 13, 15, y1, z, 18); b_room(7, cut, 15, y1, z, 1, how);
        b_beat("Startfeld", 2, 1); r = b_room(x0, y0, x1, 12, z, 1, how); b_room(7, 13, 15, cut - 1, z, 1, how | R_ADD); b_use(r, T_HALL);
    } else {
        b_clear(x0, y0, x1, y1, z, 18); b_room(x0, cut, form == HANGAR_TURN ? 9 : x1, y1, z, 1, how);
        b_beat("Startfeld", 2, 1); r = b_room(x0, y0, x1, cut - 1, z, 1, how); if (form == HANGAR_TURN) b_room(10, cut, x1, y1, z, 1, how | R_ADD);
        if (form == HANGAR_FRONT && !want.size) { b_sym(SYM_X); b_fill(x0, hangar_p.by + 2, 6, y1, z, T); b_sym(SYM_NONE); }          /* a small field is narrow where one arrives */
        if (form == HANGAR_FRONT) { b_clear(9, y0 - 1, 13, y0 - 1, z, 18); b_room(9, y0 - 1, 13, y0 - 1, z, 1, how | R_ADD); }          /* the tower may stand back a little */
        b_use(r, T_HALL);
    }
}
static void hangar_ring(int x, int y, int k)                        /* a landing circle on the ground */
{
    for (int b = -k; b <= k; b++) for (int a = -k; a <= k; a++) if (((abs(a) == k || abs(b) == k) && abs(a) + abs(b) < 2 * k) || (!a && !b)) if (b_stand(x + a, y + b, GROUND)) b_stain(x + a, y + b, x + a, y + b, GROUND);
}
static bool hangar_clearat(int x, int y, int w, int h)              /* open field with a free cell all round, at every image */
{
    for (int k = 0; k < s_nim; k++) for (int b = -1; b <= h; b++) for (int a = -1; a <= w; a++) {
        const int i = at(k, x + a, y + b, GROUND); const bool in = a >= 0 && b >= 0 && a < w && b < h;
        if (i < 0 || !airy(i) || !stands(i) || thing_(i) >= 0 || (s_fl[i] & F_FIX) || !(s_fl[i] & F_SKY) || (in && ((s_fl[i] & F_KEEP) || hard(i + AREA)))) return false;
    }
    return true;
}
static void hangar_dress(void)                                      /* what stands about on the field, always in pairs */
{
    const int z = GROUND, turn = hangar_p.form == HANGAR_TURN; int n = 0;
    b_beat("Startfeld", 2, 1); b_sym(turn ? SYM_180 : SYM_X);
    for (int y = 2; y < (turn ? 12 : hangar_p.bay ? 12 : hangar_p.y1 - 1); y++) for (int x = 1; x < (turn ? 22 : 10); x++) if (turn ? x < 4 || x > 18 : hangar_p.bay ? x < 8 : y < hangar_p.sy - 4 || x < 6) switch (hangar_p.dress) {        /* the first look stays free */
        case 0: if ((x - hangar_p.x0) % 4 == 2 && (y - hangar_p.y0) % 4 == 2 && hangar_clearat(x, y, 1, 1)) b_put(x, y, z, 3, P_PIPE); break;                 /* lamp masts */
        case 1: if (n < 2 && hangar_clearat(x, y, 2, 2)) { hangar_steel(x, y, x + 1, y + 1, z, z + 1); b_put(x, y, z + 2, 1, P_PIPE); n++; } break;                 /* fuel bunkers */
        case 2: if (n < 4 && s_ncrate < 14 && (x + y) % 3 == 0 && hangar_clearat(x, y, 1, 1)) { b_crate(x, y, z); n++; } break;                               /* cargo */
        case 3: if (n < 3 && hangar_clearat(x, y, 3, 1)) { b_fill(x, y, x + 2, y, z, z); b_put(x, y, z + 1, 1, P_PIPE); b_put(x + 2, y, z + 1, 1, P_PIPE); n++; } break;      /* blast walls */
        default: if ((x - hangar_p.x0) % 3 == 1 && (y - hangar_p.y0) % 3 == 1 && hangar_clearat(x, y, 1, 1)) { b_put(x, y, z, 1, P_PIPE); b_put(x, y, z + 1, 1, P_FIELD); }            /* lights on posts */
    }
    b_sym(SYM_NONE);
}
static void hangar_parked(void)                                     /* two ships that wait on the field before the hangars, tails to the gates */
{
    const int y = hangar_p.d + 2, kind = hangar_rn(2) ? HANGAR_FIGHTER : HANGAR_SHUTTLE, L = hangar_small[kind].len;
    b_sym(SYM_X); const bool ok = y + L < hangar_p.y1 - 1 && hangar_clearat(2, y, 5, L); b_sym(SYM_NONE); if (!ok) return;
    b_beat("Kammern", 2, 2);
    for (int s = 0; s < 2; s++) { b_site(s ? 16 : 2, y, 5, L, 0, s); hangar_smallship(kind, 0, 0, GROUND, -1); b_end(); }
}
static void hangar_marks(void)                                      /* lines and circles of paint, and what has to stay free */
{
    const int form = hangar_p.form, z = GROUND, y1 = hangar_p.y1;
    if (form == HANGAR_TURN) {
        for (int y = hangar_p.d; y <= y1; y++) for (int x = hangar_p.sx; x < hangar_p.sx + 3; x++) b_keep(x, y, z);
        b_sym(SYM_180); hangar_ring(4, hangar_p.d + 3, 2); b_sym(SYM_NONE); return;
    }
    int top = y1; while (top > 1 && b_open(11, top - 1, z)) top--;
    for (int y = top; y < y1 - 1; y++) for (int x = 10; x < 13; x++) if (b_stand(x, y, z) && (hangar_p.ground == 2 ? ((y ^ top) & 1) == 0 : x == 11)) b_stain(x, y, x, y, z);        /* not over the pit: paint has a floor */
    for (int y = top; y <= y1; y++) for (int x = 10; x < 13; x++) if (b_open(x, y, z)) b_keep(x, y, z);
    if (form == HANGAR_FRONT) { b_sym(SYM_X); hangar_ring(4, hangar_p.d + 3, 2); b_sym(SYM_NONE); }
    if (form == HANGAR_PAD) hangar_ring(11, hangar_p.gy0 + 4, 6);
}

/* ---------------------------------------------------------------- hangars, in their own coordinates: the gate is in the last row */
static void hangar_shed(int s, int x, int y, int turn, bool mirror)
{
    const int w = hangar_p.w, d = hangar_p.d, z = GROUND, m = w / 2, T = z + 3, g = HANGAR_GWEST + s, kind = hangar_p.ship[s], gate = hangar_p.gate[s], how = hangar_p.ground ? R_PLATE : 0; int r, lock = -1;
    bool aim = false; for (int k = 0; k < hangar_p.ns; k++) { aim |= hangar_p.at[k] == g; if (s && hangar_p.where[k] == HANGAR_ATHALL) lock = k; }
    b_site(x, y, w, d, turn, mirror);
    b_beat("Hangar", 3, 1);
    b_fill(0, 0, w - 1, d - 1, z, T);
    switch (hangar_p.roof[s]) {
    case 0: b_fill(1, 0, w - 2, d - 1, T + 1, T + 1); b_fill(3, 0, w - 4, d - 1, T + 2, T + 2); break;                            /* a barrel */
    case 1: for (int k = d - 1; k >= 0; k -= 3) { b_fill(0, k, w - 1, k, T + 1, T + 1); b_put(1, k, T + 2, 1, P_PIPE); b_put(w - 2, k, T + 2, 1, P_PIPE); } break;            /* ribs */
    case 2: b_fill(m - 1, 0, m + 1, d - 1, T + 1, T + 1); for (int k = 1; k < d; k += 2) for (int e = -1; e < 2; e += 2) { b_clear(m + e, k, m + e, k, T + 1, T + 1); b_put(m + e, k, T + 1, 1, P_FIELD); } b_fill(m, 0, m, d - 1, T + 2, T + 2); break;      /* a skylight */
    default: b_fill(0, 0, 0, d - 1, T + 1, T + 1); b_fill(w - 1, 0, w - 1, d - 1, T + 1, T + 1); b_fill(0, d - 1, w - 1, d - 1, T + 1, T + 1); for (int k = 0; k < w; k += w - 1) b_fill(k, d - 1, k, d - 1, T + 2, T + 3);            /* a parapet, two posts */
    }
    r = b_room(1, 1, w - 2, d - 2, z, 3, (unsigned)how); b_use(r, T_HALL);
    /* the gate, framed with steel; where the nose of the ship comes close to it one goes in beside it */
    const int len = hangar_small[kind].len, gap = d - 3 > len, in_ = gap ? m : m + 2;
    hangar_steel(m - 3, d - 1, m - 3, d - 1, z, T); hangar_steel(m + 3, d - 1, m + 3, d - 1, z, T); hangar_steel(m - 2, d - 1, m + 2, d - 1, T, T);
    if (gate == HANGAR_GLASS || lock >= 0) {
        for (int k = m - 2; k <= m + 2; k++) for (int l = 0; l < 3; l++) if (l == 2 || (abs(k - in_) > 1 && l < 2)) { b_clear(k, d - 1, k, d - 1, z + l, z + l); b_put(k, d - 1, z + l, 1, P_FIELD); }
        if (lock >= 0) { hangar_p.seal[lock] = b_lock(hangar_p.what[lock], in_, d - 1, z, 0); b_beside(in_, d - 1, z, 0, SG_LOCK); } else b_door(in_, d - 1, z, 0);
    } else {
        const int a = gate == HANGAR_HALF ? m - 1 : m - 2; b_room(a, d - 1, m + 2, d - 1, z, gate == HANGAR_HALF ? 2 : 3, R_ADD | (unsigned)how);
        if (gate == HANGAR_CURTAIN) for (int k = m - 2; k <= m + 2; k++) b_put(k, d - 1, k == in_ ? z + 2 : z, k == in_ ? 1 : 3, P_FIELD);
    }
    /* the ship: its nose shines through the gate */
    const int oy = d - 1 - len - gap;
    hangar_smallship(kind, m - 2, oy, z, aim ? g : -1);
    if (hangar_p.gallery[s]) {
        b_beat("Laufsteg", 2, 1);
        r = b_room(1, 1, w - 2, 1, z + 2, 1, R_PLATE); b_room(1, 2, 1, 2, z + 2, 1, R_PLATE | R_ADD); b_room(w - 2, 2, w - 2, d - 3, z + 2, 1, R_PLATE | R_ADD);
        b_stairs(1, 6, z, 0, 2); b_use(r, T_CELLS);
        if (aim && !hangar_small[kind].in) hangar_mark(g, w - 2, d - 3, z + 2, 2, r);
    }
    if (hangar_p.form == HANGAR_TURN && lock < 0) b_arch(w - 1, 2, z, 1);         /* the way to the other half of the field leads through the hangar */
    if (lock >= 0) b_shut(1, 1, w - 2, d - 2, z);
    b_end();
}

/* ---------------------------------------------------------------- gates of the exit, from the outside inwards; the last cell is the exit */
static void hangar_exit(int x, int y, int z)
{
    int k = 0;
    for (int s = 0; s < hangar_p.ns; s++) if (hangar_p.where[s] == HANGAR_ATGATE) { hangar_p.seal[s] = b_lock(hangar_p.what[s], x, y - k, z, 0); if (!k) b_beside(x, y, z, 0, SG_EXIT); k++; }
    b_exit(x, y - k, z, 2);
}
/* the tower: a winding stair behind, the exit in front, the control room on top */
static void hangar_tower(bool out)
{
    const int z = GROUND, n = hangar_p.tn, Z = z + n, td = out ? 6 + hangar_p.nk : 5, hf = td < 7 ? 7 : td, style = hangar_p.head, o = style != 1; int tx = 3, ty = 3;       /* o: the head stands out on all sides */
    b_site(hangar_p.tx, hangar_p.ty, 5, td, 0, hangar_p.tside);
    b_beat("Kontrollturm", 3, 2);
    b_fill(0, 0, 4, td - 1, z, Z - 1); b_fill(-o, 0, 4 + o, hf, Z - 1, Z + 1);
    hangar_steel(0, td - 1, 0, td - 1, z, Z - 2); hangar_steel(4, td - 1, 4, td - 1, z, Z - 2);           /* edges and head of steel */
    hangar_steel(-o, hf, 4 + o, hf, Z - 1, Z + 1); for (int e = 0; e < 2; e++) hangar_steel(e ? 4 + o : -o, 4, e ? 4 + o : -o, hf, Z - 1, Z + 1);
    if (hangar_p.top) {
        b_spiral(1, 1, z, n, &tx, &ty);
        b_door(0, 1, z, 1);
        const int r = b_room(1 - o, 4, 3 + o, hf - 1, Z, 1, R_PLATE); b_use(r, T_GUARD); hangar_mark(HANGAR_GTOP, 2, hf - 1, Z, 2, r);
        if (n == 3) b_way(1, 4, 1, 4, Z, R_PLATE | R_ADD);
    }
    for (int k = 1 - o; k <= 3 + o; k++) { b_clear(k, hf, k, hf, Z, Z); b_put(k, hf, Z, 1, P_FIELD); }         /* windows over the field */
    for (int k = 4; k < hf; k += 1 + (style > 1)) for (int e = 0; e < 2; e++) { const int X = e ? 4 + o : -o, i = b_abs(X, k, Z); if (i < 0 || cx(i) < 2 || cx(i) > 20 || !b_open(e ? X + 1 : X - 1, k, Z)) continue; b_clear(X, k, X, k, Z, Z); b_put(X, k, Z, 1, P_FIELD); }
    if (Z + 2 < 18) { b_put(2, 2, Z + 2, 16 - Z, P_PIPE); if (style == 2) { b_fill(1, 4, 3, hf - 2, Z + 2, Z + 2); b_put(2, 5, Z + 3, 1, P_FIELD); } if (style == 3) { b_put(0, 0, Z + 2, 2, P_PIPE); b_put(4, 0, Z + 2, 2, P_PIPE); } }
    if (out) for (int l = z + 2; l < Z - 1; l += 2) { b_clear(2, td - 1, 2, td - 1, l, l); b_put(2, td - 1, l, 1, P_FIELD); }           /* a row of lights down to the gate */
    b_end();
    if (out) hangar_exit(hangar_p.tx + 2, hangar_p.ty + td - 1, z);
}
static void hangar_silo(void)                                       /* what stands opposite a tower at the side: a round tank for fuel */
{
    const int x = 18 - hangar_p.tx, y = hangar_p.ty, z = GROUND;
    hangar_steel(x, y, x + 4, y + 4, z, z + 3); for (int k = 0; k < 4; k++) { const int X = x + (k & 1) * 4, Y = y + (k & 2) * 2; b_clear(X, Y, X, Y, z, z + 3); b_put(X, Y, z, 5, P_PIPE); }
    hangar_steel(x + 1, y + 1, x + 3, y + 3, z + 4, z + 4);
}

/* ---------------------------------------------------------------- the great ship, the rocket */
static void hangar_greatship(void)
{
    const HangarGreat *q = &hangar_big[hangar_p.great]; const int z = GROUND, ox = hangar_p.gx0, oy = hangar_p.gy0, gx = ox + q->gx, gy = oy + q->gy, zg = z + q->gz;
    for (int l = 0; l < 7 && q->a[l]; l++) hangar_art(q->a[l], ox, oy, z + l);
    b_beat("Rampe", 4, 0);
    b_fill(gx - 1, gy + 1, gx + 1, gy + 1, z, zg - 1); const int r = b_room(gx - 1, gy + 1, gx + 1, gy + 1, zg, 1, R_SKY | R_PLATE); b_use(r, T_NONE); b_sym(SYM_NONE); b_put(gx - 1, gy + 1, zg, 1, P_PIPE); b_put(gx + 1, gy + 1, zg, 1, P_PIPE);      /* rails */
    b_stairs(gx, gy + 1 + 2 * q->gz, z, 0, q->gz);
    b_sym(SYM_X); b_egg(gx - 2, gy + 3, z, 4); b_sym(SYM_NONE);
    b_fill(gx - 1, gy - hangar_p.nk - 1, gx + 1, gy, zg, zg); hangar_exit(gx, gy, zg);
}
static void hangar_rocket(void)                                     /* it stands in its pit; the hatch is as high as the field, the gangway to it is gone */
{
    const int c = hangar_p.pc, zp = hangar_p.zp, z = GROUND, tip = 18;
    b_beat("Tiefe", 3, 1);
    const int r = b_room(7, c - 4, 15, c + 4, zp, 2, R_SKY | R_PLATE); b_clear(7, c - 4, 15, c + 4, z, 18); b_use(r, T_HALL);
    b_stairs(hangar_p.roof[0] & 1 ? 7 : 15, c - 1, zp, 0, 2);
    const int kind = hangar_p.great;
    if (kind == 1) {                                                /* slim and round, four boosters round it */
        hangar_steel(10, c - 2, 12, c + 2, zp, tip - 3); hangar_steel(9, c - 1, 13, c + 1, zp, tip - 3); hangar_steel(10, c - 1, 12, c + 1, tip - 2, tip - 1); b_put(11, c, tip, 1, P_PIPE);
        for (int k = 0; k < 4; k++) { const int X = k & 1 ? 13 : 9, Y = k & 2 ? c + 2 : c - 2; b_put(X, Y, zp, tip - 3 - zp, P_PIPE); }
        for (int k = 10; k < 13; k++) { b_clear(k, c + 2, k, c + 2, tip - 3, tip - 3); b_put(k, c + 2, tip - 3, 1, P_FIELD); }
    } else if (kind == 2) {                                         /* a glider standing on its tail: wide wings below, a tank on both sides */
        hangar_steel(10, c - 2, 12, c + 2, zp, tip - 2); hangar_steel(11, c - 1, 11, c + 1, tip - 1, tip); hangar_steel(9, c, 13, c, zp, z + 3); hangar_steel(8, c, 14, c, zp, z + 1);
        for (int e = -1; e < 2; e += 2) { hangar_steel(11 + 2 * e, c - 1, 11 + 2 * e, c - 1, zp, tip - 4); b_put(11 + 2 * e, c - 1, tip - 3, 1, P_FIELD); }
        b_clear(11, c + 2, 11, c + 2, tip - 3, tip - 2); b_put(11, c + 2, tip - 3, 2, P_FIELD);
    } else {                                                        /* a fat one with fins at its corners, above them the hull is round; kind 3: in stages, dark rings between them */
        hangar_steel(9, c - 2, 13, c + 2, zp, tip - 2 - (kind == 3)); if (kind == 3) hangar_steel(10, c - 2, 12, c + 2, tip - 2, tip - 2); hangar_steel(10, c - 1, 12, c + 1, tip - 1, tip - 1); hangar_steel(11, c, 11, c, tip, tip);
        if (kind == 3) for (int l = z + 2; l < tip - 1; l += 2) b_fill(9, c - 2, 13, c + 2, l, l);
        for (int k = 0; k < 4; k++) {
            const int X = k & 1 ? 13 : 9, Y = k & 2 ? c + 2 : c - 2, a = k & 1 ? 1 : -1, b = k & 2 ? 1 : -1; b_clear(X, Y, X, Y, z + 3, tip - 2); hangar_steel(X + a, Y + b, X + a, Y + b, zp, z + 1);
            if (hangar_p.head & 1) b_put(X, Y, z + 3, 2, P_PIPE);
        }
        if (hangar_p.head > 1) for (int k = 10; k < 13; k++) { b_clear(k, c + 2, k, c + 2, tip - 3, tip - 3); b_put(k, c + 2, tip - 3, 1, P_FIELD); }
    }
    b_fill(10, c + 1 - hangar_p.nk, 12, c + 2, z, z);
    if (kind != 1) for (int l = z + 2; l < tip - 4; l += 2) { b_clear(11, c + 2, 11, c + 2, l, l); b_put(11, c + 2, l, 1, P_FIELD); }
    if (want.water) b_flood(r, want.water == 1 ? 2 : 3);
    b_beat("Rampe", 4, 0); b_sym(SYM_X); b_put(9, c + 6, z, 3, P_PIPE); b_egg(8, c + 6, z, 4); b_sym(SYM_NONE);
    hangar_exit(11, c + 2, z);
    for (int s = 0; s < hangar_p.ns; s++) if (hangar_p.where[s] == HANGAR_ATBRIDGE) hangar_p.seal[s] = b_lock(LK_FLOOR, 11, c + 4, z, 0);
}

/* ---------------------------------------------------------------- the booth of the service lift, and its twin, a store */
static void hangar_boothsite(int s)
{
    if (hangar_p.form == HANGAR_TURN) { b_site(s ? 2 : 18, s ? 18 : 1, 3, 4, s ? 2 : 0, false); return; }
    const int y = hangar_p.by - 1; b_site(s ? 20 - hangar_p.bx : hangar_p.bx - 1, y, 3, 4, s ? 3 : 1, false);
}
static void hangar_boothstore(void) { b_use(b_room(1, 1, 1, 2, GROUND, 1, R_PLATE), T_STORE); b_door(1, 3, GROUND, 0); }
static void hangar_booths(void)                                     /* four deep, three wide: back wall, shaft, a cell with a switch in its floor, the door */
{
    b_beat("Lager", 1, 2);
    for (int s = 0; s < 2; s++) {
        hangar_boothsite(s); b_fill(0, 0, 2, 3, GROUND, GROUND + 1); b_fill(0, 0, 2, 1, GROUND + 2, GROUND + 2); b_put(1, 0, GROUND + 3, 1, P_PIPE);
        if (s && hangar_p.form != HANGAR_TURN) hangar_boothstore(); else if (!s) b_keep(1, 4, GROUND);
        b_end();
    }
}
static void hangar_reserve(bool on)                                /* nothing else may be dug where the shaft is to be */
{
    hangar_boothsite(0);
    for (int z = 1; z < GROUND + 3; z++) for (int y = 0; y < (z < GROUND ? 3 : 4); y++) for (int x = 0; x < 3; x++) { const int i = b_abs(x, y, z); if (i < 0 || !hard(i)) continue; if (on && !(s_fl[i] & F_FIX)) s_fl[i] |= F_FIX | F_TAKEN; else if (!on && (s_fl[i] & (F_FIX | F_TAKEN)) == (F_FIX | F_TAKEN)) s_fl[i] &= (uint8_t)~(F_FIX | F_TAKEN); }
    b_end();
    if (hangar_p.form == HANGAR_PIT) for (int z = hangar_p.zp; z < GROUND; z++) for (int y = hangar_p.pc - 5; y <= hangar_p.pc + 5; y++) for (int x = 6; x < 17; x++) {        /* no stair breaks into the pit */
        const int i = ci(x, y, z); if (!hard(i)) continue;
        if (on && !(s_fl[i] & F_FIX)) s_fl[i] |= F_FIX | F_TAKEN; else if (!on && (s_fl[i] & (F_FIX | F_TAKEN)) == (F_FIX | F_TAKEN)) s_fl[i] &= (uint8_t)~(F_FIX | F_TAKEN);
    }
}
static bool hangar_service(int z)                                   /* the shaft from floor z up into the booth */
{
    hangar_boothsite(0); bool ok = false;
    for (int t = 0, d = hangar_rn(4); t < 4 && !ok; t++) {
        const int e = (d + t) & 3, u = 1 + DX[e], v = 1 + DY[e]; bool way = b_solid(1, 1, z - 1);
        for (int l = z; l < GROUND && way; l++) for (int q = 0; q < 5; q++) { const int i = b_abs(1 + (q < 4 ? DX[q] : 0), 1 + (q < 4 ? DY[q] : 0), l); way = way && i >= 0 && !(s_fl[i] & (F_FIX | F_TAKEN | F_KEEP)) && hard(i); }
        const int i = b_abs(u, v, z); if (!way) break;
        if (cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21) continue;
        b_save(2); b_lift(1, 1, z, GROUND, e, 2);
        if (!s_bad && b_join(u, v, z) && !s_bad) { const int door = b_lock(LK_SWITCH, 1, 3, GROUND, 2); b_extra(door); b_plate(door, 1, 2, GROUND); ok = !s_bad; }
        if (!ok) b_undo(2);
    }
    b_end();
    return ok;
}

/* ---------------------------------------------------------------- the floors below, drawn round the axis x = 11 of a site as large as the map; k: their middle row */
static unsigned hangar_how(int f) { return hangar_p.tile[f] && !hangar_p.low[f] ? 0 : R_PLATE; }
static void hangar_quad(int x, int y, int k, int z, int h, int what)
{
    b_put(x, y, z, h, what); b_put(22 - x, y, z, h, what); b_put(x, 2 * k - y, z, h, what); b_put(22 - x, 2 * k - y, z, h, what);
}
static int hangar_tall(int x0, int y0, int x1, int y1, int z, int most) { return z < 2 ? 1 : b_high(x0, y0, x1, y1, z, most); }
static void hangar_basin(int x0, int y0, int x1, int y1, int z)     /* one level deep; without water it is only the lower floor (hangar_drain() when its steps are built) */
{
    b_use(b_pool(x0, y0, x1, y1, z, want.water ? 2 * want.water : 4), T_POOL);
}
static void hangar_drain(int z)
{
    if (want.water) return;
    for (int i = (z - 1) * AREA; i < z * AREA; i++) if (C1[i] & C_WATER) C1[i] &= ~(C_WATER | 3u << 17);
    for (int r = 1; r <= s_nroom; r++) if (s_room[r].wet && s_room[r].z == z - 1) { s_room[r].wet = false; s_room[r].task = T_HALL; }
}
static void hangar_dock(int f, int k)                               /* ships under repair, in a hall as high as it can be */
{
    static const char *const BARGE[3] = { "  ###  / ##### /##...##/##...##/##...##/ ##### /  #o#  ", " ##### /#######/#######/#######/#######/ #ooo# /       ", "  # #  /  # #  /       /       /       /       /       " };
    const int z = hangar_p.fl[f], alt = hangar_p.alt[f], hx = want.size ? 7 : 6, hy = 4;
    k = hangar_lim(k, 6, 16); b_beat("Tiefe", 3, 1);
    int most = 3; for (int y = k - hy - 1; y <= k + hy + 1; y++) for (int x = 10 - hx; x <= 12 + hx; x++) { const int i = b_abs(x, y, GROUND); if (i < 0 || (!hard(i) && (!airy(i) || !s_rm[i] || thing_(i) >= 0 || (s_fl[i] & F_FIX)))) most = 2; }
    const int h = hangar_tall(11 - hx, k - hy, 11 + hx, k + hy, z, most), r = b_room(11 - hx, k - hy, 11 + hx, k + hy, z, h, hangar_how(f)); b_use(r, T_GUARD);
    b_beat("Kammern", 2, 2); hangar_inside = 0;
    if (alt == 0) {                                                 /* a barge in the middle, its hold is open on both sides */
        for (int l = 0; l < h; l++) hangar_art(BARGE[l], 8, k - 3, z + l);
        b_use(hangar_inside, T_STORE); b_sym(SYM_X); b_way(8, k, 9, k, z, R_PLATE); b_arch(9, k, z, 1); b_sym(SYM_NONE); hangar_quad(6, k - 2, k, z, h, P_PIPE);
    } else {                                                        /* two side by side */
        const int a = alt == 1 ? HANGAR_FIGHTER : HANGAR_SHUTTLE, L = hangar_small[a].len;
        for (int s = 0; s < 2; s++) {
            b_site(s ? 13 : 5, k - 3, 5, L, 0, s); hangar_inside = 0;
            for (int l = 0; l < h; l++) hangar_art(hangar_small[a].a[l], 0, 0, z + l);
            if (hangar_inside) { b_use(hangar_inside, T_STORE); b_arch(3, 3, z, 1); }
            b_end();
        }
    }
    hangar_mark(f, 11, k - hy, z, 0, r);
}
static void hangar_tanks(int f, int k)                              /* the fuel */
{
    const int z = hangar_p.fl[f], size = want.size, hx = size ? 7 : 6, hy = size == 2 ? 5 : size ? 4 : 3, alt = !size && hangar_p.alt[f] == 1 ? 0 : hangar_p.alt[f]; const bool low = hangar_p.low[f];
    k = hangar_lim(k, hy + 2, 20 - hy); b_beat("Tiefe", 3, 1);
    const int h = hangar_tall(11 - hx, k - hy, 11 + hx, k + hy, z, 2), r = b_room(11 - hx, k - hy, 11 + hx, k + hy, z, h, hangar_how(f)); b_use(r, T_GUARD);
    b_sym(SYM_X);
    if (alt == 0) {                                                 /* two rows of small ones */
        for (int x = size ? 5 : 6; x < 9; x += 3) for (int s = 0; s < 2; s++) { const int y = s ? k + hy - 2 : k - hy + 1; hangar_steel(x, y, x + 1, y + 1, z, z + h - 1); }
    } else if (alt == 1) {                                          /* two great round ones, a door in each: they are empty */
        b_fill(5, k - 2, 9, k + 2, z, z + h - 1);
        for (int q = 0; q < 4; q++) { const int X = 5 + (q & 1) * 4, Y = k - 2 + (q & 2) * 2; b_clear(X, Y, X, Y, z, z + h - 1); b_put(X, Y, z, h, P_PIPE); }
        b_beat("Kammern", 2, 2); b_use(b_room(6, k - 1, 8, k + 1, z, 1, R_PLATE), T_STORE); b_arch(7, k + 2, z, 0);
    } else for (int y = k - hy + 1; y < k + hy; y += 3) {           /* long ones lying side by side */
        hangar_steel(12 - hx, y, 8, y, z, z); if (h > 1) { b_put(12 - hx, y, z + 1, 1, P_PIPE); b_put(8, y, z + 1, 1, P_PIPE); }
    }
    b_sym(SYM_NONE);
    if (low) { hangar_basin(10, k - hy + 2, 12, k + hy - 1, z); b_floor(10, k, 12, k, z); b_poolsteps(11, k + hy, z, 2); hangar_drain(z); }
    b_sign(11, k - hy - 1, z, SG_RAYS);
    hangar_mark(f, 11, k - hy, z, 0, r);
}
static void hangar_duct(int f, int k)                               /* where the fire of the engines goes: a long channel, ledges on both sides */
{
    const int z = hangar_p.fl[f], alt = hangar_p.alt[f], hx = want.size ? 8 : 6; const bool low = hangar_p.low[f];
    k = hangar_lim(k, 6, 16); b_beat("Tiefe", 3, 1);
    const int h = hangar_tall(11 - hx, k - 2, 11 + hx, k + 2, z, 2), r = b_room(11 - hx, k - 2, 11 + hx, k + 2, z, h, hangar_how(f)); b_use(r, T_GUARD);
    if (alt) { b_room(9, k - 5, 13, k - 3, z, 1, hangar_how(f) | R_ADD); if (alt == 2) b_room(9, k + 3, 13, k + 5, z, 1, hangar_how(f) | R_ADD); }
    if (low) {
        hangar_basin(12 - hx, k - 1, 10 + hx, k + 1, z);
        b_floor(11, k - 1, 11, k + 1, z); b_sym(SYM_X); b_poolsteps(11 - hx, k, z, 3); b_sym(SYM_NONE); hangar_drain(z);
    } else { b_sym(SYM_X); for (int x = 13 - hx; x < 11; x += 3) for (int y = k - 1; y < k + 2; y += 2) b_put(x, y, z, h, P_PIPE); b_sym(SYM_NONE); }
    hangar_mark(f, 11, alt ? k - 5 : k - 2, z, 0, r);
}
static void hangar_pumps(int f, int k)                              /* a pump in the middle, four machine rooms, passages between them all */
{
    const int z = hangar_p.fl[f], alt = hangar_p.alt[f], c = 3, w = want.size || hangar_p.form == HANGAR_LANE || hangar_p.form == HANGAR_PIT ? 4 : 3, m0 = want.size ? 0 : 1, x0 = want.size ? 2 : 3; const bool low = hangar_p.low[f];
    k = hangar_lim(k, 8, 14); b_beat("Tiefe", 3, 1);
    const int h = hangar_tall(11 - w, k - c, 11 + w, k + c, z, 2), r = b_room(11 - w, k - c, 11 + w, k + c, z, h, hangar_how(f)); b_use(r, T_GUARD);
    b_put(11, k, z, h, P_PIPE); hangar_quad(9 - (w > 3), k - 2, k, z, h, P_PIPE); for (int d = 0; d < 4; d++) { b_put(11 + DX[d], k + DY[d], z, h, P_FIELD); if (alt != 1) b_put(11 + DX[d] + DX[(d + 1) & 3], k + DY[d] + DY[(d + 1) & 3], z, h, P_STONE); }
    b_beat("Kammern", 2, 2); b_sym(SYM_X);
    for (int s = 0; s < 2; s++) {
        const int y0 = s ? k + 3 : k - 6, y = s ? k + 5 : k - 5, m = b_room(x0 + m0, y0 + (s ? m0 : 0), x0 + 3, y0 + 3 - (s ? 0 : m0), z, 1, hangar_how(f)); b_use(m, s ? T_NEST : T_STORE);
        b_use(b_way(x0 + 5, y, 11, y, z, hangar_how(f)), T_WAY); b_arch(x0 + 4, y, z, 3); b_way(11, s ? k + 4 : k - 4, 11, s ? k + 4 : k - 4, z, hangar_how(f));
    }
    if (low) { b_use(b_room(2, k - 1, 5, k + 1, z, 1, hangar_how(f)), T_WAY); hangar_basin(2, k - 1, 4, k + 1, z); b_poolsteps(5, k, z, 1); b_arch(6, k, z, 1); }
    else { b_use(b_way(4, k - 1, 4, k + 1, z, hangar_how(f)), T_WAY); b_way(5, k, 10 - w, k, z, hangar_how(f) | R_ADD); }
    b_sym(SYM_NONE); if (low) hangar_drain(z);
    hangar_mark(f, 11, k + c, z, 2, r);
}
static void hangar_crew(int f, int k)                               /* quarters on both sides of a passage, a mess at its end */
{
    static const int USE[4] = { T_STORE, T_NEST, T_CELLS, T_NEST };
    const int z = hangar_p.fl[f], size = want.size, alt = hangar_p.alt[f], n = size == 2 ? 3 : 2; int q = hangar_rn(4);
    k = hangar_lim(k, 2 * n + 1, 18 - 2 * n); const int y0 = k - 2 * n, y1 = k + 2 * n - 2;
    b_beat("Kammern", 2, 2); b_use(b_way(11, y0, 11, y1, z, hangar_how(f)), T_WAY);
    b_sym(SYM_X);
    for (int i = 0; i < n; i++) {
        const int y = y0 + 4 * i, a = y + ((i + alt) & 1) * 2, e = b_room(6, y, 9, y + 2, z, 1, hangar_how(f)); b_use(e, USE[q & 3]); b_use(e + 1, USE[(q + 1) & 3]); q += 2;
        if (alt == 1 && s_ndoor < 8) b_door(10, a, z, 3); else b_arch(10, a, z, 3);
    }
    if (alt == 2) { b_use(b_way(4, y0, 4, y1, z, hangar_how(f)), T_WAY); for (int i = 0; i < n; i++) b_arch(5, y0 + 4 * i + 1, z, 3); }
    b_sym(SYM_NONE);
    b_beat("Wachstube", 4, 1); const int hx = size || hangar_p.form == HANGAR_LANE || hangar_p.form == HANGAR_PIT ? 6 : 4, t = y1 + 2, h = hangar_tall(11 - hx, t, 11 + hx, t + 3, z, 2), r = b_room(11 - hx, t, 11 + hx, t + 3, z, h, hangar_how(f)); b_use(r, T_GUARD); b_arch(11, t - 1, z, 2);
    for (int x = 2; x < hx; x += 2) hangar_quad(11 - x, t + 1, t + 1, z, h, P_PIPE);
    hangar_mark(f, 11, t + 3, z, 2, r);
}
static void hangar_floor(int f)
{
    b_site(0, 0, MW, MW, hangar_p.turn[f], hangar_p.flip[f]);
    const int k = hangar_p.row[f];
    switch (hangar_p.plan[f]) {
    case HANGAR_DOCK: hangar_dock(f, k); break;
    case HANGAR_TANKS: hangar_tanks(f, k); break;
    case HANGAR_DUCT: hangar_duct(f, k); break;
    case HANGAR_PUMPS: hangar_pumps(f, k); break;
    default: hangar_crew(f, k);
    }
    b_end();
}

/* ---------------------------------------------------------------- ways up and down */
static int hangar_foot[2];                                          /* where the last way down arrived */
static bool hangar_link(int x0, int y0, int x1, int y1, int lo, int hi, bool lift)      /* whichever end is in the rock is joined to what is nearest */
{
    static const unsigned HOW[3] = { 0, CL_LOW, CL_LOW | CL_HIGH }; const bool air = hi >= GROUND;
    if (lift && s_nlift > 4) return false;
    for (int t = 0; t < 6; t++) {
        const unsigned how = HOW[t / 2] & (air ? (unsigned)CL_LOW : ~0u); int lx = 11, ly = 11, hx = 0, hy = 0; if (air && t > 3) break;
        b_save(2);
        const bool ok = lift ? b_findshaft(x0, y0, x1, y1, lo, hi, how, &lx, &ly, &hx, &hy) : b_findclimb(x0, y0, x1, y1, lo, hi, how | (air ? CL_OPEN : 0), &lx, &ly, &hx, &hy);
        if (!ok) { t |= 1; continue; }
        if ((!(how & CL_LOW) || b_join(lx, ly, lo)) && (!(how & CL_HIGH) || b_join(hx, hy, hi)) && !s_bad) { hangar_foot[0] = lx; hangar_foot[1] = ly; return true; }
        b_undo(2);
    }
    return false;
}
static bool hangar_ways(void)
{
    b_beat("Gaenge", 1, 1); hangar_reserve(true);
    /* from the ground: out of a hangar, out of the field */
    const int z = hangar_p.fl[0]; int n = 0; const int l0 = hangar_rn(2); const bool shut = hangar_p.where[hangar_p.ns - 1] == HANGAR_ATHALL;
    int box[3][4] = { { 1, 1, 9, 21 }, { 13, 1, 21, 21 }, { 1, 1, 21, 21 } }; if (hangar_p.form == HANGAR_FRONT) { box[0][3] = hangar_p.d - 1; if (!shut) box[1][3] = hangar_p.d - 1; }
    if (hangar_rn(2)) for (int k = 0; k < 4; k++) { const int t = box[0][k]; box[0][k] = box[1][k]; box[1][k] = t; }
    const int two = 1 + hangar_pct(40);
    for (int t = 0; t < 6 && n < two; t++) { const int *q = box[t < 2 ? t : 2]; n += hangar_link(q[0], q[1], q[2], q[3], z, GROUND, (t + l0) & 1); }
    if (!n) FAIL("kein Weg unter das Feld");
    for (int f = 1; f < hangar_p.nfl; f++) {
        /* down again at the other end of the floor: one walks through it, and past what it is for */
        const int lo = hangar_p.fl[f], hi = hangar_p.fl[f - 1], fx = hangar_foot[0], fy = hangar_foot[1], ax = fx < 11 ? 12 : 1, ay = fy < 11 ? 12 : 1, more = hangar_pct(25); int m = 0; const bool lift = hangar_pct(40);
        for (int t = 0; t < 8 && m < 1 + more; t++) m += t < 2 ? hangar_link(ax, ay, ax + 9, ay + 9, lo, hi, (t & 1) ^ lift) : t < 4 ? hangar_link(ax, 1, ax + 9, 21, lo, hi, (t & 1) ^ lift) : t < 6 ? hangar_link(1, ay, 21, ay + 9, lo, hi, (t & 1) ^ lift) : hangar_link(1, 1, 21, 21, lo, hi, t & 1);
        if (!m) FAIL("kein Weg in die Tiefe");
    }
    hangar_reserve(false); bool ok = false; for (int f = hangar_p.nfl - 1; f >= 0 && !ok; f--) ok = hangar_service(hangar_p.fl[f]);
    if (!ok) {                                                      /* no room for the shaft: another way back then */
        const int f = hangar_p.nfl - 1, fx = hangar_foot[0]; if (f) for (int t = 0; t < 4; t++) if (hangar_link(t < 2 ? (fx < 11 ? 12 : 1) : 1, 1, t < 2 ? (fx < 11 ? 21 : 10) : 21, 21, hangar_p.fl[f], hangar_p.fl[f - 1], t & 1)) break;
        b_beat("Lager", 1, 2); hangar_boothsite(0); hangar_boothstore(); b_end();
    }
    return true;
}

/* ---------------------------------------------------------------- chambers, in the coordinates of a free rectangle: rows 0 .. h-1, the opening in row h, column o */
static void hangar_solve(int s, int x, int y, int z, int d)
{
    if (hangar_p.what[s] == LK_KEY) b_key(hangar_p.seal[s], x, y, z); else b_press(hangar_p.seal[s], x, y, z, d);
}
static void hangar_chamber(int w, int h, int o, int z, int role, int s)
{
    const int high = hangar_tall(0, 0, w - 1, h - 1, z, 2), look = hangar_rn(4), r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE);
    b_use(r, role == HANGAR_SEAL ? T_GUARD : role == HANGAR_STORE ? T_STORE : role == HANGAR_PEACE ? T_REST : T_NEST);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    if (role == HANGAR_SEAL) { b_keep(w / 2, 0, z); hangar_solve(s, w / 2, 0, z, 0); }
    if (w >= 5 && h >= 3) {
        if (look == 0) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); if (h > 4) { b_put(1, h - 2, z, high, P_PIPE); b_put(w - 2, h - 2, z, high, P_PIPE); } }
        else if (look == 1 && role != HANGAR_SEAL) b_fill(2, 1, w - 3, h > 3 ? h - 3 : 1, z, z);
        else if (look == 2 && role != HANGAR_SEAL) b_put(w / 2, 1, z, high, P_FIELD);
        else if (s_ncrate < 12 && hangar_p.form != HANGAR_PIT) { b_crate(1, 1, z); b_crate(w - 2, 1, z); }
    }
}
static void hangar_comb(int o, int h, int z)                        /* a passage with niches, left and right in turn; a free strip three wide */
{
    const int r = b_way(o, h - 1, o, 0, z, R_PLATE); b_use(r, T_CELLS);
    for (int y = 0; y < h - 1; y += 2) { const int x = o == 0 ? 1 : o == 2 ? 1 : y & 2 ? 2 : 0; b_way(x, y, x == 1 && y & 2 ? 2 - o : x, y, z, R_PLATE | R_ADD); }
}
static void hangar_block(int o, int z, int n)                       /* four cells and the passage between them; a free rectangle of 7 x 6 */
{
    const int r = b_way(o, 5, 3, 5, z, R_PLATE); b_way(3, 4, 3, 0, z, R_PLATE | R_ADD); b_use(r, T_WAY);
    for (int q = 0; q < 4; q++) { const int x = q & 1 ? 5 : 0, y = q & 2 ? 3 : 0; b_use(b_room(x, y, x + 1, y + 1, z, 1, R_PLATE), (q + n) % 3 == 1 ? T_STORE : T_NEST); b_arch(q & 1 ? 4 : 2, y, z, q & 1 ? 1 : 3); }
}
static void hangar_lane(int w, int h, int z, int s)                 /* a crate that has to be pushed onto a switch at the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE); b_way(0, 1, 0, 0, z, R_PLATE); b_crates(s, 0, 0, z, 1, w - 2); b_sign(0, -1, z, SG_PUSH); b_use(r, T_NEST); hangar_p.lane = true;
}
static bool hangar_side(int z, int s, bool lane)                    /* a chamber of its own for seal s somewhere on this level */
{
    static const int W[5] = { 5, 5, 4, 4, 3 }, H[5] = { 4, 3, 4, 3, 2 }; Spot q = { 0 };
    for (int k = 0; k < 5 - lane; k++) if (b_spot(1, 1, 21, 21, z, W[k], H[k], &q)) {
        if (lane) { bool ok = true; for (int y = q.y0 - 1; y <= q.y1 + 1; y++) for (int x = q.x0 - 1; x <= q.x1 + 1; x++) ok = ok && b_solid(x, y, z - 1); if (!ok) continue; }
        const int o = b_spotsite(&q); b_beat("Wachstube", 4, 1); b_arch(o, H[k], z, 0); b_beside(o, H[k], z, 0, lane ? SG_PUSH : SG_MONSTER);
        if (lane) hangar_lane(W[k], H[k], z, hangar_p.seal[s]); else hangar_chamber(W[k], H[k], o, z, HANGAR_SEAL, s);
        b_end(); return true;
    }
    return false;
}
static void hangar_far(int f)                                       /* the place on floor f where somebody who comes down has the longest way to, in a room of its plan, before a thick wall */
{
    HangarGoal *g = &hangar_p.goal[f]; const int z = hangar_p.fl[f]; int best = -1; const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0;
    static uint32_t c[CELLS]; memcpy(c, C1, sizeof c); if (ground()) reach(all, DRY); memcpy(C1, c, sizeof c);
    for (int i = z * AREA; i < (z + 1) * AREA; i++) if (s_rm[i] && !s_room[s_rm[i]].way && s_vis[i] > 0 && airy(i) && stands(i) && thing_(i) < 0 && !wetc(i) && !(s_fl[i] & (F_FIX | F_TAKEN | F_KEEP))) for (int d = 0; d < 4; d++) {
        const int w = stepc(i, d), u = stepc(i, d ^ 2); bool ok = w >= 0 && hard(w) && !(s_fl[w] & F_FIX) && !s_sg[w] && !(C1[w] & C_PANEL) && airy(u) && stands(u);
        for (int e = 0; e < 4 && ok; e++) if (e != (d ^ 2)) ok = hard(stepc(w, e));
        const int v = s_vis[i] * 3 + (ok ? b_rn(8) : 0); if (ok && v > best) { best = v; *g = (HangarGoal){ cx(i), cy(i), z, d, s_rm[i], true, false }; }
    }
    if (best >= 0) { const int now = s_now; b_beat("Wachstube", 4, 1); s_room[g->room].beat = s_now; s_now = now; b_use(g->room, T_GUARD); }
}
static bool hangar_solutions(void)
{
    for (int f = 0; f < hangar_p.nfl; f++) hangar_far(f);
    for (int s = 0; s < hangar_p.ns; s++) {
        const int a = hangar_p.at[s]; HangarGoal *g = &hangar_p.goal[a]; const int z = hangar_p.fl[a <= HANGAR_G2 ? a : 0]; const bool press = hangar_p.what[s] != LK_KEY && hangar_p.what[s] != LK_FLOOR;
        if (a <= HANGAR_G2 && want.puzzles && press && !hangar_p.lane && hangar_side(z, s, true)) continue;
        if (g->set && !g->used) { g->used = true; hangar_solve(s, g->x, g->y, g->z, g->d); continue; }
        if (!hangar_side(z, s, false)) FAIL("kein Platz fuer eine Loesung");
    }
    return !s_bad;
}
static bool hangar_hidden(void)                                     /* contraband behind a wall; a crate on a switch opens it */
{
    for (int f = hangar_p.nfl - 1; f >= 0; f--) {
        const int z = hangar_p.fl[f]; Spot s = { 0 }, c = { 0 }; int dx = 0, dy = 0; bool ok = false;
        for (int t = 0; t < 4 && !ok; t++) {
            if (!b_spot(1, 1, 21, 21, z, 1, 4, &s)) break;
            dx = DX[s.d]; dy = DY[s.d]; ok = true; for (int k = 1; k < 5; k++) ok = ok && b_solid(s.x + k * dx, s.y + k * dy, z - 1);
        }
        if (!ok) continue;
        b_save(2); b_way(s.x, s.y, s.x + 4 * dx, s.y + 4 * dy, z, R_PLATE); for (int k = 0; k < 5; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
        if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) { b_undo(2); continue; }
        const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l);
        b_beat("Lager", 1, 2); b_use(b_room(0, 0, 2, 1, z, 1, R_PLATE), T_STORE); b_shut(0, 0, 2, 2, z); b_end();
        b_crates(l, s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); hangar_p.lane = true;
        return !s_bad;
    }
    FAIL("kein Platz fuer ein Kistenraetsel");
}
static bool hangar_short(int z)                                     /* a short passage, straight or with a corner, between two rooms */
{
    static uint8_t dg[MW][MW], rk[MW][MW], st[MW][MW], rm[MW][MW]; int n = 0, b[6] = { 0 };
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int i = b_abs(x, y, z); dg[y][x] = diggable(0, x, y, z); rk[y][x] = rock(0, x, y, z); rm[y][x] = s_rm[i]; st[y][x] = standsat(0, x, y, z) && !(s_fl[i] & F_KEEP) && rm[y][x]; }
    #define HANGAR_CLEAN(X, Y, e) (dg[Y][X] && rk[(Y) + DX[e]][(X) + DY[e]] && rk[(Y) - DX[e]][(X) - DY[e]])
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (st[y][x]) for (int d = 0; d < 4; d++) {
        int X = x, Y = y;
        for (int k = 1; k < 7; k++) {
            X += DX[d]; Y += DY[d];
            if (X < 1 || Y < 1 || X > 21 || Y > 21) break;
            if (st[Y][X]) { if (k > 3 && rm[Y][X] != rm[y][x] && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k - 1; b[5] = 0; } break; }
            if (!dg[Y][X]) break;
            if (k > 1 && rk[Y + DY[d]][X + DX[d]]) for (int t = 1; t < 4; t += 2) {
                const int e = (d + t) & 3; if (!rk[Y - DY[e]][X - DX[e]]) continue;
                int A = X, B = Y;
                for (int m = 1; m < 7; m++) {
                    A += DX[e]; B += DY[e]; if (A < 1 || B < 1 || A > 21 || B > 21) break;
                    if (st[B][A]) { if (m > 2 && rm[B][A] != rm[y][x] && lot(&n)) { b[0] = x; b[1] = y; b[2] = d; b[3] = k; b[4] = e; b[5] = m - 1; } break; }
                    if (!HANGAR_CLEAN(A, B, e)) break;
                }
            }
            if (!HANGAR_CLEAN(X, Y, d)) break;
        }
    }
    #undef HANGAR_CLEAN
    if (!n) return false;
    b_beat("Gaenge", 1, 1);
    const int X = b[0] + b[3] * DX[b[2]], Y = b[1] + b[3] * DY[b[2]]; b_way(b[0] + DX[b[2]], b[1] + DY[b[2]], X, Y, z, R_PLATE);
    if (b[5]) b_way(X + DX[b[4]], Y + DY[b[4]], X + b[5] * DX[b[4]], Y + b[5] * DY[b[4]], z, R_PLATE);
    return true;
}
/* a quick look first whether there is enough rock at all: b_spot() is slow, and most of its calls would find nothing */
static struct { bool known; int rk[MW + 1][MW + 1], dg[MW + 1][MW + 1]; } hangar_rock[4];
static int hangar_count(int s[MW + 1][MW + 1], int x, int y, int w, int h) { return s[y + h][x + w] - s[y][x + w] - s[y + h][x] + s[y][x]; }
static bool hangar_free(int c, int z, int w, int h, Spot *out)
{
    int (*rk)[MW + 1] = hangar_rock[c].rk, (*dg)[MW + 1] = hangar_rock[c].dg; bool any = false;
    if (!hangar_rock[c].known) {
        for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int i = ci(x, y, z); const bool r = hard(i) && !(s_fl[i] & F_FIX), g = r && x && y && x < 22 && y < 22 && !s_sg[i] && (hard(i + AREA) || (C1[i + AREA] & C_FLOOR)); rk[y + 1][x + 1] = rk[y][x + 1] + rk[y + 1][x] - rk[y][x] + r; dg[y + 1][x + 1] = dg[y][x + 1] + dg[y + 1][x] - dg[y][x] + g; }
        hangar_rock[c].known = true;
    }
    for (int turn = 0; turn < 2 && !any; turn++) {
        const int a = turn ? h : w, b = turn ? w : h;
        for (int y = 1; y + b < MW && !any; y++) for (int x = 1; x + a < MW && !any; x++) any = hangar_count(dg, x, y, a, b) == a * b && hangar_count(rk, x - 1, y - 1, a + 2, b + 2) == (a + 2) * (b + 2);
    }
    return any && b_spot(1, 1, 21, 21, z, w, h, out);
}
static bool hangar_even(int z)                                      /* may this level get something on one side only? Not if it is one of the largest and hardly mirrored any more; in the site of its floor */
{
    int n[MH] = { 0 }, most = 0, same = 0; for (int i = AREA; i < CELLS; i++) n[cz(i)] += s_rm[i] && airy(i) && stands(i);
    for (int k = 0; k < MH; k++) if (n[k] > most) most = n[k];
    if (n[z] * 100 < most * 88) return true;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int i = b_abs(x, y, z), j = b_abs(22 - x, y, z); same += s_rm[i] && airy(i) && stands(i) && s_rm[j] && airy(j) && stands(j); }
    return same * 100 >= n[z] * 85;
}
static void hangar_fill(int share, int aim, int more)               /* side rooms until the map has its size, in pairs as long as there is room for pairs: chambers where there are too many passages, passages with cells where there are too few */
{
    static const int W[9] = { 8, 7, 6, 5, 5, 4, 4, 3, 3 }, H[9] = { 5, 4, 4, 4, 3, 4, 3, 3, 2 }; int lo, hi, no = 0; b_range(&lo, &hi); static bool full[2][4][16]; memset(full, 0, sizeof full);
    const int goal = lo + more + (hi - lo) * share / 100, nz = hangar_p.nfl; int combs = b_by(4, 9, 12, want.gear) + want.size * b_by(2, 4, 6, want.gear), links[3]; for (int c = 0; c < 3; c++) links[c] = want.size ? 7 : 14;       /* every niche wants a find in it */ for (int c = 0; c < 4; c++) hangar_rock[c].known = false;
    int cells = b_cells(), thin = b_narrow(); bool rest = false;
    for (int k = 0; k < 120 && no < 3 * nz; k++) {
        const int c = k % nz, z = hangar_p.fl[c], room = hi + more - 40 - cells; bool ok = false; Spot s = { 0 };
        if ((cells >= goal && thin >= aim) || room < 0) break;
        b_site(0, 0, MW, MW, hangar_p.turn[c], hangar_p.flip[c]);
        const bool even = !hangar_even(z);
        for (int turn = 0; turn < (even ? 2 : 4) && !ok; turn++) {
            const bool one = turn > 1; bool *f_ = full[one][c]; if (!one) b_sym(SYM_X);
            if ((thin < aim + 2) == !(turn & 1)) {
                if (!ok && one && links[c] > 0 && (k & 2 || combs < 1 || !want.size) && hangar_short(z)) { links[c]--; ok = true; }
                if (!ok && room > 40 * (2 - one) && !f_[9] && !(f_[9] = !hangar_free(c, z, 7, 6, &s))) { const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, 6, z, 0); hangar_block(o, z, k); b_end(); ok = true; }
                if (!ok && combs > 0) for (int h = 7; h > 3 && !ok; h--) if (!f_[8 + h] && !(f_[8 + h] = !hangar_free(c, z, 3, h, &s))) {
                    const int o = b_spotsite(&s); b_beat("Kammern", 2, 2); b_arch(o, h, z, 0); hangar_comb(o, h, z); ok = true; combs -= 2 - one; b_end();
                }
            } else if (thin >= (cells < lo + 20 ? 30 : 32)) for (int f = want.size == 2 ? 0 : 2 + hangar_rn(3); f < 9 && !ok; f++) {
                if (f_[f] || (2 - one) * W[f] * H[f] > room + 20 || (f_[f] = !hangar_free(c, z, W[f], H[f], &s))) continue;
                const int role = !rest && one ? HANGAR_PEACE : k & 1 ? HANGAR_NEST : hangar_pct(65) ? HANGAR_STORE : HANGAR_PEACE, o = b_spotsite(&s); rest |= role == HANGAR_PEACE;
                b_beat(role == HANGAR_NEST ? "Nester" : role == HANGAR_PEACE ? "Atempause" : "Lager", role == HANGAR_NEST ? 3 : role == HANGAR_PEACE ? 0 : 1, role == HANGAR_NEST ? 1 : 2);
                if (s_ndoor < 9 && cells > 45 * (s_ndoor + 2) && hangar_pct(50)) b_door(o, H[f], z, 0); else b_arch(o, H[f], z, 0);
                hangar_chamber(W[f], H[f], o, z, role, 0); b_end(); ok = true;
            }
            b_sym(SYM_NONE);
        }
        b_end();
        if (ok) { cells = b_cells(); thin = b_narrow(); for (int f = 0; f < 4; f++) hangar_rock[f].known = false; for (int q = 9; q < 16; q++) full[0][c][q] = full[1][c][q] = false; }
        no = ok ? 0 : no + 1;
    }
}

static bool hangar_shelve(void)                                     /* racks in a bare room below: where there were too many wide floors there are aisles now */
{
    int n = 0, pick = 0;
    for (int q = 1; q <= s_nroom; q++) {
        const Room *o = &s_room[q]; const int w = o->x1 - o->x0 + 1, h = o->y1 - o->y0 + 1; if (o->way || o->sky || o->wet || o->z >= GROUND || w < 3 || h < 3 || w * h < 9 || w * h > 48 || o->task == T_REST) continue;
        bool ok = true; for (int y = o->y0; y <= o->y1 && ok; y++) for (int x = o->x0; x <= o->x1 && ok; x++) { const int i = ci(x, y, o->z); ok = i >= 0 && s_rm[i] == q && airy(i) && stands(i) && thing_(i) < 0 && !(s_fl[i] & (F_FIX | F_TAKEN | F_SHUT)); }
        if (ok && lot(&n)) pick = q;
    }
    if (!pick) return false;
    const Room o = s_room[pick]; const bool turn = o.y1 - o.y0 > o.x1 - o.x0; const int len = turn ? o.y1 - o.y0 : o.x1 - o.x0, deep = turn ? o.x1 - o.x0 : o.y1 - o.y0;
    for (int b = 1; b < deep; b++) if ((b & 1) || deep == 3) for (int a = 1; a < len; a++) {
        const int x = o.x0 + (turn ? b : a), y = o.y0 + (turn ? a : b); if (len > 6 && a == len / 2) continue;              /* an aisle across a long rack */
        hangar_steel(x, y, x, y, o.z, o.z);
    }
    b_use(pick, T_STORE);
    return true;
}
static void hangar_settle(void)                                     /* steel that nobody sees is rock like everything round it */
{
    static uint8_t m[CELLS]; static int q[CELLS]; int h = 0, t = 0; memset(m, 0, sizeof m);
    for (int i = 0; i < CELLS; i++) if (kind(i) != B_WALL && kind(i) != B_CRATE) { m[i] = 1; q[t++] = i; }
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 6; d++) { const int j = d < 4 ? stepc(i, d) : d == 4 ? i + AREA : i - AREA; if (j >= 0 && j < CELLS && !m[j] && kind(j) == B_CRATE) { m[j] = 1; q[t++] = j; } } }
    for (int i = 0; i < CELLS; i++) if (kind(i) == B_CRATE && !m[i] && !(C1[i] & C_MOVES)) wall_(i);
}
static void hangar_bed(void)                                        /* docks reach up to the ground: what stands on it gets a plate before anything is dug below */
{
    for (int i = GROUND * AREA; i < (GROUND + 1) * AREA; i++) if (!hard(i) && hard(i - AREA) && (s_rm[i] || (s_fl[i] & F_FIX) || kind(i) >= 0) && !(C1[i] & C_FLOOR)) C1[i] |= C_FLOOR;
}
static void hangar_ribs(void)                                       /* ribs of steel in the walls of all rooms below, in step */
{
    for (int i = AREA; i < GROUND * AREA; i++) {
        if (!hard(i) || (s_fl[i] & (F_FIX | F_TAKEN)) || s_sg[i] || s_lk[i] || (C1[i] & C_PANEL) || backof(i) || shaftat(i) || cx(i) < 1 || cy(i) < 1 || cx(i) > 21 || cy(i) > 21) continue;
        int face = 0, room = 0; bool ok = !hard(i + AREA) ? (C1[i + AREA] & C_FLOOR) != 0 : true;
        for (int d = 0; d < 4 && ok; d++) { const int j = stepc(i, d); if (j < 0) continue; ok = !(s_fl[j] & F_FIX) && kind(j) < B_DOOR && !s_lf[j]; if (airy(j)) { const int q = s_rm[j] ? j : j - AREA; face++; if (s_rm[q] && !s_room[s_rm[q]].way && s_room[s_rm[q]].x1 - s_room[s_rm[q]].x0 > 3 && s_room[s_rm[q]].y1 - s_room[s_rm[q]].y0 > 2) { const Room *o = &s_room[s_rm[q]]; room = d & 1 ? 1 + (cy(i) - o->y0) % 3 : 1 + (cx(i) - o->x0) % 3; } } }
        if (ok && face == 1 && room == 2 && !(s_fl[i - AREA] & F_FIX)) { C1[i] = C_BLOCK | C_OPAQUE | (uint32_t)B_CRATE << 11; }
    }
}
static void hangar_rhythm(void)                                     /* no bare passage: where one is seven cells from the last thing to look at, a light glows behind a pane in the wall */
{
    static int far[CELLS], q[CELLS]; static uint8_t bare[CELLS], done[CELLS]; memset(bare, 0, sizeof bare); memset(done, 0, sizeof done);
    #define HANGAR_FREE(j) ((j) >= 0 && airy(j) && !rimc(j) && stands(j))
    for (int i = AREA; i < GROUND * AREA + AREA; i++) if (s_rm[i] && HANGAR_FREE(i)) {
        bool wide = false; for (int d = 0; d < 4 && !wide; d++) { const int a = stepc(i, d), b = stepc(i, d + 1); wide = HANGAR_FREE(a) && HANGAR_FREE(b) && HANGAR_FREE(stepc(a, d + 1)); }
        bool seen = thing_(i) >= 0 || wetc(i); for (int d = 0; d < 4 && !seen; d++) { const int j = stepc(i, d); seen = j >= 0 && ((hard(j) ? s_sg[j] || (C1[j] & C_PANEL) : kind(j) >= 0) || thing_(j) >= 0 || s_lf[j]); }
        bare[i] = !wide && !seen;
    }
    #undef HANGAR_FREE
    for (int round = 0; round < 60; round++) {
        int h = 0, t = 0, best = -1; for (int i = 0; i < CELLS; i++) far[i] = -1;
        for (int i = AREA; i < GROUND * AREA + AREA; i++) if (bare[i]) { bool edge = false; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); edge |= j >= 0 && !hard(j) && !bare[j]; } if (edge) { far[i] = 1; q[t++] = i; } }
        while (h < t) { const int i = q[h++]; if (!done[i] && far[i] >= 3 && (best < 0 || far[i] > far[best])) best = i; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && bare[j] && far[j] < 0) { far[j] = far[i] + 1; q[t++] = j; } } }
        if (best < 0) break;
        done[best] = 1;
        for (int k = 0, e = hangar_rn(4); k < 4; k++) {
            const int d = (e + k) & 3, w = stepc(best, d); bool ok = w >= 0 && hard(w) && !(s_fl[w] & (F_FIX | F_TAKEN)) && !s_sg[w] && !backof(w) && !shaftat(w) && !s_lk[w] && cx(w) > 0 && cy(w) > 0 && cx(w) < 22 && cy(w) < 22 && (hard(w + AREA) || (C1[w + AREA] & C_FLOOR));
            for (int a = 0; a < 4 && ok; a++) if (a != (d ^ 2)) { const int j = stepc(w, a); ok = !(s_fl[j] & F_FIX) && (hard(j) || (a == d && airy(j) && s_rm[j] && !((s_fl[j] ^ s_fl[best]) & F_SHUT))); }          /* or a window to the passage beside it */
            if (!ok) continue;
            C1[w] = C_BLOCK | C_FLOOR | (uint32_t)B_REPEL << 11; bare[best] = 0; break;
        }
    }
}
static void hangar_lights(void)                                     /* lamps in the walls round the field */
{
    const int z = GROUND + 1; if (!hangar_p.wall) return;
    for (int y = 3; y < 20; y++) for (int x = 1; x < 22; x++) {
        const int i = ci(x, y, z); bool face = false; if (((x + y * 2) % 5) || (hangar_p.bay && abs(x - 11) < 3) || !hard(i) || (s_fl[i] & F_FIX) || s_sg[i]) continue;
        for (int d = 1; d < 4; d += 2) { const int j = stepc(i, d), k = stepc(i, d ^ 2); face |= j >= 0 && airy(j) && !s_rm[j] && (s_fl[j] & F_SKY) && s_rm[j - AREA] && hard(k); }
        if (face && hard(i - AREA)) C1[i] = C_BLOCK | (uint32_t)B_REPEL << 11;
    }
}
static bool hangar_post(int i, bool near_)                          /* may a mast stand here, with free floor on all sides? */
{
    if (i < 0 || !airy(i) || !stands(i) || wetc(i) || thing_(i) >= 0 || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) || cuts(i)) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j < 0 || !airy(j) || !stands(j) || wetc(j) || stairlo(j) || (near_ && s_startc[0] && abs(cx(j) - 11) < 5 && cy(j) > hangar_p.sy - 6)) return false; }
    return true;
}
static void hangar_columns(void)                                    /* four masts in two pairs somewhere: on the field, else in a hall below */
{
    Figures F; b_figures(&F); if (F.pillars >= 4) return;
    for (int c = 0; c <= hangar_p.nfl; c++) {
        const int z = c ? hangar_p.fl[c - 1] : GROUND; int room = 0, first = -1, m = 0; b_save(2);
        for (int p = 0; p < 2; p++) {
            int n = 0, a = -1, b = -1;
            for (int i = z * AREA; i < (z + 1) * AREA; i++) if (s_rm[i] && !s_room[s_rm[i]].way && (!room || s_rm[i] == room) && s_room[s_rm[i]].x1 - s_room[s_rm[i]].x0 > 3 && hangar_post(i, !c)) for (int d = 1; d < 3; d++) {
                int j = stepc(i, d); for (int k = 2; k < 7 && j >= 0; k++) { j = stepc(j, d); if (j < 0) break; if (s_rm[j] == s_rm[i] && hangar_post(j, !c) && (first < 0 || (towards(i, first) > 1 && towards(j, first) > 1)) && lot(&n)) { a = i; b = j; } }
            }
            if (a < 0) break;
            room = s_rm[a]; first = a; m++; b_put(cx(a), cy(a), z, c ? 1 : 3, P_PIPE); b_put(cx(b), cy(b), z, c ? 1 : 3, P_PIPE);
        }
        if (m == 2) { b_figures(&F); if (F.pillars >= 4) return; }
        b_undo(2);
    }
}
static bool hangar_build(void)
{
    static const int PAIR[6][2] = { { 9, 5 }, { 1, 15 }, { 9, 15 }, { 11, 5 }, { 1, 19 }, { 18, 6 } };          /* the machines of the port, or what came with a ship */
    hangar_plan(); const int p = hangar_rn(6), form = hangar_p.form, d = hangar_p.d; b_family(PAIR[p][0], PAIR[p][1]);
    hangar_field();
    switch (form) {
    case HANGAR_FRONT: hangar_shed(0, 0, 0, 0, false); hangar_shed(1, 14, 0, 0, true); break;
    case HANGAR_TURN: hangar_shed(0, 0, 0, 0, false); hangar_shed(1, 14, 23 - d, 2, false); break;
    default: hangar_shed(0, 0, hangar_p.hy, 3, false); hangar_shed(1, 23 - d, hangar_p.hy, 1, true);
    }
    if (form == HANGAR_FRONT && hangar_p.top) b_way(8, hangar_p.ty + 1, 8, hangar_p.ty + 1, GROUND, R_PLATE);          /* the tower is entered from the hangar beside it */
    if (hangar_p.bay) hangar_silo();
    hangar_tower(!hangar_p.bay);
    if (form == HANGAR_PAD) hangar_greatship();
    if (form == HANGAR_PIT) hangar_rocket();
    hangar_booths(); hangar_marks(); if (form == HANGAR_FRONT && want.size && hangar_pct(60)) hangar_parked(); hangar_dress();
    hangar_settle(); hangar_bed();
    for (int f = 0; f < hangar_p.nfl && !s_bad; f++) hangar_floor(f);
    if (s_bad) return b_ok();
    b_start(hangar_p.sx, hangar_p.sy, hangar_p.sx + 2, hangar_p.sy + 1, GROUND, 0);
    if (!hangar_ways() || !hangar_solutions()) return s_bad ? b_ok() : false;
    if (want.puzzles && !hangar_p.lane && !hangar_hidden()) return s_bad ? b_ok() : false;
    const int share = 15 + hangar_rn(30); int aim = 36, more = 0, lo, hi; b_range(&lo, &hi);
    for (int t = 0; t < 3; t++) {                                   /* what is really reached is less than what has been dug */
        hangar_fill(share, aim, more); if (t > 1) break;
        Figures F; b_figures(&F); if (F.narrow > 31 && F.cells >= lo + 5) break;
        aim = b_narrow() + 34 - F.narrow; more = b_cells() - F.cells; if (aim < 35) aim = 35;
    }
    for (int t = 0; t < 5; t++) { Figures F; b_figures(&F); if (F.narrow > 30 || F.cells < lo + 8 || !hangar_shelve()) break; }
    hangar_columns(); hangar_ribs(); hangar_rhythm(); hangar_lights(); hangar_settle();
    return b_ok();
}
