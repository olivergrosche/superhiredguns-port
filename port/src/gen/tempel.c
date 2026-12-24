/* The stepped temple: a temple in a rocky basin, the exit in its shrine behind seals, the seals broken in the crypts below.
 * This file is the pattern for the other places: first the plan (every choice the dice make, in one struct), then one function for every part of the place, at the end
 * tempel_build(), which reads like the mission. Every part draws in coordinates of its own; the axis of the whole place is x = 11, the way in is from the south.
 *
 * THE MISSION   one arrives far enough away to see the whole temple, and through its open gate the seal of the shrine with EXIT on both sides; the hall of the temple is quiet
 *               (one egg); two ways lead down; round the hall of the dead lie chapels, an eye beside an opening says: here a seal is broken; those chapels lie far from each other, and
 *               most have a way back of their own; every seal broken changes the shrine; a sacristy to rest; guardians that wake up when somebody steps before the shrine; the exit.
 * WHAT CHANGES  the temple: a pyramid with a gate, a pyramid with the shrine on top, a temple with columns under a stepped roof, an open yard behind two towers, a pyramid in the middle of
 *               the yard with the ways down in small houses beside it, a front carved into the rock; each of them on a base or on the flat ground, wide or narrow, with other tops. The basin
 *               (straight, a gorge, wide, cut corners, winding, with bays in its rock), eleven forecourts, the arrival on the ground or on a terrace, how far the walk round the temple goes. The two ways down, the plans of up to three crypts one below
 *               the other (ring, cross, nave, catacombs, cave, tomb), which chapel holds which seal and what kind of seal it is. */

enum { TF_PYRAMID, TF_SUMMIT, TF_COLUMNS, TF_PYLON, TF_MIDDLE, TF_CLIFF, TF_N };                                        /* forms of the temple */
enum { TC_BASINS, TC_CROSS, TC_LAKE, TC_MOAT, TC_CANAL, TC_WET, TC_GROVE = TC_WET, TC_ARCADE, TC_TOMBS, TC_STANDS, TC_OBELISKS, TC_HOUSES, TC_N };      /* forecourts, the first five with water */
enum { TV_BOX, TV_GORGE, TV_WIDE, TV_CORNERS, TV_WINDING, TV_N };   /* shapes of the basin */
enum { TK_RING, TK_CROSS, TK_NAVE, TK_CATA, TK_CAVE, TK_TOMB };     /* plans of a crypt */
enum { TR_SEAL, TR_STORE, TR_ARMS, TR_NEST, TR_PEACE };             /* what a chapel is for */
typedef struct {
    int plan, z, zh, rows;          /* its level, the level of its hall, how many rows it has */
    int x, y, h, turn; bool mirror; /* its site on the map: MW cells across, h deep */
    int hx, hy, hz;                 /* the middle of its hall, in its own coordinates: a solution may stand there */
} TempelCrypt;
typedef struct { int crypt, x, y, w, h, turn; bool mirror; int o; } TempelSlot;        /* room for a chapel in the coordinates of its crypt: w cells across, h deep; o: the column of the opening */
static struct {
    int form, court, down[2], pond, crown, high, cheek;        /* pond: how deep the water of the forecourt is, in quarters; high: flights of the great stairs (summit) */
    bool upper, lake, flat, terrace;                    /* upper: a second terrace, an attic or a gallery; flat: it stands on the ground, without a base; terrace: one arrives on a terrace */
    int bx, e, c0, c1, zc, hl;      /* western column of the temple; row of the exit; rows and level of its hall, the western column of that */
    int front;                      /* the lowest row of the great stairs, or of the temple if it has none */
    int valley, left, right, r1, south, sy;     /* the basin; the columns and rows of the western half of the forecourt; first row of the start */
    int walk, bank;                 /* how far the walk round the temple goes: all round, along the sides, only before the front; where the lake of the forecourt leaves a wide bank */
    int skew, late;                 /* the small houses beside the pyramid in the middle: the one on side `late` stands so many rows farther south */
    int r0;                         /* the row where the ways down arrive */
    int ncrypt; TempelCrypt crypt[3];
    int nseal, in, seal[5], what[5];        /* the locks between the arrival and the exit: `in` of them before the exit, the others close a wing; [4] = the hidden chamber */
    int nslot; TempelSlot slot[40];
    int marks, rings, gifts, aisles;        /* signs that may still be hung up; passages round a block so far; containers that may still be put down by hand */
    int lean;                       /* many cells on few levels: nothing narrow as long as it can be avoided, it takes too much rock */
    bool tight;                     /* a small map with many levels: everything a size smaller */
    bool lane, peace;               /* a stone has been pushed for a seal; there is a place to rest */
} tp;

/* ---------------------------------------------------------------- the plan */
static void tempel_rows(void)                                       /* where the parts of the temple lie, from the exit in the north to the stairs in the south */
{
    const int in = tp.in, shrine = in == 2 ? 4 : 2, lazy = want.safe ? 0 : b_rn(2), deep = want.safe ? 0 : b_rn(2), wide = want.safe ? 0 : b_rn(3);      /* shrine: rows from the exit to the hall */
    tp.zc = tp.flat ? GROUND : GROUND + 1; tp.bx = 2; tp.hl = want.size && lazy ? 7 : 8;
    switch (tp.form) {
    case TF_PYRAMID:
        tp.bx = tp.upper ? 2 : 2 + wide; if (tp.bx > 2) tp.hl = 8;
        if (tp.bx > 3) tp.down[0] = tp.down[1] = 1;
        tp.e = tp.flat ? 2 + (lazy || in == 2) : 3; tp.c0 = tp.e + shrine; tp.c1 = tp.c0 + (in == 2 ? 2 : 3) + (in == 1 && deep); tp.front = tp.c1 + (tp.flat ? 1 : 4); break;
    case TF_COLUMNS:
        tp.hl = 8; tp.bx = tp.upper || !lazy ? 2 : 3; if (tp.bx > 2) tp.down[0] = tp.down[1] = 1;
        tp.e = 3; tp.c0 = tp.e + shrine; tp.c1 = tp.c0 + (in == 2 && !tp.upper ? 1 : 2) + (deep && !(in == 2 && tp.upper)); tp.front = tp.c1 + (tp.flat ? 3 : 5); break;
    case TF_CLIFF:
        tp.hl = 8 - (want.size && !tp.upper && lazy); tp.bx = 1;
        tp.e = 1 + in; tp.c0 = tp.e + shrine; tp.c1 = tp.c0 + (in == 2 ? 2 : 3 + deep); tp.front = tp.c1 + (tp.flat ? 2 : 4) + tp.upper; break;
    case TF_PYLON:
        tp.hl = 7 + (wide == 2); tp.bx = 2 + (tp.hl == 8 && deep); if (tp.bx > 2) tp.down[0] = tp.down[1] = 1;
        tp.e = 1 + in; tp.c0 = tp.e + shrine; tp.c1 = tp.c0 + (in == 2 ? 2 : 3) + lazy; tp.front = tp.c1 + (tp.flat ? 2 : 3); break;
    case TF_MIDDLE:                                                 /* e: from the south face of the pyramid, c1 = that face, c0 = the row of the two small houses */
        tp.bx = 6 + (wide == 1); tp.zc = GROUND; tp.c1 = 11 + (tp.pond ? lazy : want.safe ? 1 : b_rn(3)); tp.e = tp.c1 - 5; tp.c0 = 4 + deep + (tp.bx > 6); tp.skew = want.safe ? 0 : b_rn(3); tp.late = want.safe ? 0 : b_rn(2); tp.hl = 4; tp.front = tp.c1 + (tp.flat ? 0 : 4); tp.down[0] = tp.down[1] = 1; break;
    default: {                                                      /* the house on the top begins in row 2, the stairs lead up to its gate */
        const int last = 3 + (in == 2 ? 5 : 3) + (in == 1 && deep), f = last + (tp.high == 3 ? 5 : 3);      /* the row of its gate, the southern edge of the pyramid */
        tp.e = 3; tp.zc = GROUND; tp.bx = want.safe ? 4 : 3 + wide; tp.hl = 8 - (want.size && tp.bx < 5 && lazy); if (tp.bx > 4) tp.down[0] = tp.down[1] = 1;
        tp.front = (f < 11 ? 11 : f) + 2; tp.c1 = tp.front - 6; tp.c0 = tp.c1 - 3 < 4 ? 4 : tp.c1 - 3; if (tp.c1 - tp.c0 < 2) tp.c0 = tp.c1 - 2; }
    }
    if (tp.lean && tp.flat) { if (tp.bx < 3) tp.hl = 7; if (tp.form != TF_COLUMNS) { tp.c1++; tp.front++; } }
    if (tp.upper && (tp.form == TF_COLUMNS || tp.form == TF_CLIFF)) tp.down[0] = tp.down[1] = 1;        /* the stairs to the attic take the room of the winding ones */
}
static void tempel_yard(void)                                       /* the basin, the forecourt and the arrival */
{
    static const int LEFT[TV_N] = { 2, 5, 1, 2, 3 }; const int turn = want.safe ? 0 : b_rn(2); int k = TC_GROVE;
    static const int DRY[3] = { TV_BOX, TV_WIDE, TV_WINDING }; const int other = DRY[want.safe ? 0 : b_rn(3)];         /* for a temple in the middle of the yard with water before it */
    tp.valley = want.safe ? TV_BOX : b_rn(TV_N);
    if (tp.form != TF_MIDDLE && !tp.flat && tp.front < 15 && !want.safe) tp.terrace = b_pct(tp.form == TF_COLUMNS ? 100 : tp.form == TF_CLIFF ? 60 : 35);       /* from there one sees the roof of a high front */
    if (tp.valley == TV_CORNERS && tp.form == TF_MIDDLE && tp.pond) tp.valley = other;
    if (tp.valley == TV_GORGE && (tp.form == TF_MIDDLE || tp.pond > 4 || tp.terrace)) tp.valley = tp.form == TF_MIDDLE && tp.pond ? other : TV_CORNERS;
    tp.left = LEFT[tp.valley] + (tp.valley == TV_GORGE ? -turn : !want.size + 2 * tp.tight);
    tp.right = tp.terrace ? 6 : 8; if (!want.safe) { const int in_ = b_rn(want.size == 2 || tp.tight || tp.right == 6 ? 2 : 3); if (tp.valley != TV_GORGE) tp.left += in_; }
    if (tp.lean && tp.pond && tp.left > 2) { if (tp.valley != TV_WINDING) tp.valley = TV_WIDE; tp.left = 1 + turn; }
    if (tp.right == 6 && tp.left > 2 + 2 * tp.tight) tp.left = 2 + 2 * tp.tight;
    tp.r1 = tp.form == TF_MIDDLE ? tp.c1 + (tp.flat ? 2 : 5) : tp.front + 1; tp.south = tp.pond && tp.valley == TV_CORNERS ? 18 : 20;
    tp.sy = 20;
    const int width = tp.right - tp.left, rows = tp.south - tp.r1; bool ok = false;
    for (int t = 0; t < 30 && !ok; t++) {
        k = tp.pond ? b_rn(TC_WET) : TC_WET + b_rn(TC_N - TC_WET);
        switch (k) {
        case TC_BASINS: ok = width >= (tp.pond > 4 ? 6 : 4); break;
        case TC_CROSS: ok = rows >= 6 && tp.pond < 5 && width >= 4; break;
        case TC_LAKE: ok = width >= (tp.pond > 4 ? 5 : 3); break;
        case TC_MOAT: ok = tp.right == 8 && rows >= 5 && (tp.pond < 5 || tp.left < 5); break;
        case TC_CANAL: ok = (tp.pond < 5 || tp.left < 7) && tp.right == 8 && rows >= 4 + (tp.pond > 4); break;
        case TC_STANDS: ok = !tp.flat && width >= 4; break;
        case TC_HOUSES: ok = width >= 6 && rows >= 5; break;
        default: ok = true;
        }
        if (ok && tp.pond) {                                        /* the slider wants to see water: how many cells of it there would be */
            const int wet = 2 * (k == TC_BASINS ? (width - 1) * (rows - 1) : k == TC_CROSS ? (width - 1) * (rows - 3) : k == TC_LAKE ? width * rows - rows / 2 : k == TC_MOAT ? (9 - tp.left) * 3 : 2 * rows);
            ok = wet >= (want.water == 2 ? 34 : 14);
        }
    }
    if (!ok && tp.pond > 4) tp.pond = 4;                            /* no room for a flight of stairs down to its ground */
    tp.court = ok && !want.safe ? k : tp.pond ? TC_LAKE : TC_GROVE;
}
static void tempel_plan(void)
{
    memset(&tp, 0, sizeof tp);
    const int size = want.size, few = want.levels == 0, many = want.levels == 2, wet = want.water;
    /* the seals: two of them before the exit at most, the others close the wings where those are broken */
    tp.nseal = b_by(1, 2, 3, want.puzzles); if (tp.nseal == 1 && (size == 2 || want.monsters == 2 || (size && b_pct(50)))) tp.nseal = 2;
    if (tp.nseal == 3 && size && b_pct(60)) tp.nseal = 4;
    if (want.safe) tp.nseal = 1;
    tp.lean = few && size == 2 ? 3 : 0;
    tp.in = tp.nseal > 2 ? 2 : tp.nseal; tp.marks = 8; tp.aisles = want.safe ? 0 : b_rn(3); tp.gifts = b_by(3, 7, 12, want.gear);
    /* the temple. With few levels a large map needs a second crypt, and its water the level that a base would take */
    const bool must = few && wet && size; tp.walk = want.safe ? 0 : b_rn(3); tp.bank = want.safe ? 0 : b_rn(4); tp.high = many ? 2 + b_rn(2) : wet || size == 2 ? 2 : 2 + b_rn(2); tp.crown = want.safe ? 0 : b_rn(4); tp.cheek = want.safe ? 0 : b_rn(4);
    do tp.form = b_rn(TF_N); while ((few && tp.form == TF_SUMMIT) || (tp.form == TF_MIDDLE && ((few && size == 2) || (many && !wet && !size))) || (many && !wet && tp.form == TF_PYLON));         /* the high pyramid alone has four levels */
    tp.flat = tp.form != TF_SUMMIT && !many && (must || b_pct(25)) && (few || (size == 1 && wet));
    tp.down[0] = b_rn(2); tp.down[1] = b_rn(2);
    if (want.safe) { tp.form = TF_PYRAMID; tp.flat = must; tp.down[0] = tp.down[1] = 1; }
    /* the levels: what there has to be first, then more by dice until there are enough */
    const int least = b_by(3, 5, 7, want.levels), most = size ? b_by(4, 6, 10, want.levels) : b_by(4, 5, 7, want.levels); int used = tp.form == TF_SUMMIT ? 2 + tp.high : 3 - tp.flat, more[5] = { 0, 1, 2, 3, 4 };
    if (wet) { tp.pond = 2 * wet; used++; }
    TempelCrypt *c = tp.crypt; c[0].plan = want.safe ? TK_CROSS : b_rn(4);
    if (few && size == 2 && c[0].plan == TK_CATA) c[0].plan = TK_RING;
    if (few && (size == 1 || wet) && !must && c[0].plan > TK_CROSS) c[0].plan = b_rn(2) || want.safe ? TK_RING : TK_CROSS;          /* no level left for a hall deeper down */
    bool great = c[0].plan == TK_CROSS || c[0].plan == TK_RING || (c[0].plan == TK_NAVE && !size);      /* somewhere there has to be a great hall with columns: a cross, a large ring, or the tomb deeper down */
    bool deep = size == 2 || (size && few) || !great, third = false, sunk = false; if (deep && used == most) { deep = false; if (!great) c[0].plan = b_rn(2) ? TK_RING : TK_CROSS; }
    used += deep;
    if (size == 2 && few && used < most) { third = true; used++; }
    if (!want.safe) b_mix(more, 5);
    for (int k = 0; k < 10 && used < most; k++) {
        const bool also = k < 5 && b_pct(50);
        if (used >= least && !also) continue;
        switch (more[k % 5]) {
        case 0: if (!deep) { deep = true; used++; } break;
        case 1: if (!sunk && !few && (c[0].plan == TK_RING || c[0].plan == TK_NAVE || many || tp.flat)) { if (c[0].plan != TK_NAVE) c[0].plan = TK_RING; sunk = true; used++; } break;      /* the hall of the dead lies one level lower than the passages round it */
        case 2: if (!tp.upper && !tp.flat && tp.form != TF_SUMMIT && tp.form != TF_PYLON) { tp.upper = true; used++; } break;
        case 3: if ((many || (tp.flat && size)) && deep && !third && tp.pond < 5) { third = true; used++; } break;
        default: if (wet && deep && !tp.lake && tp.pond < 5 && !few && great && size < 2) { tp.lake = true; used++; }
        }
    }
    if (wet == 2 && !third && !tp.lake && !few && b_pct(60)) tp.pond = 8;   /* two levels deep; somebody can stand only on its ground */
    great = c[0].plan == TK_CROSS || c[0].plan == TK_RING || (c[0].plan == TK_NAVE && !size);
    if (tp.form == TF_MIDDLE) tp.terrace = tp.upper;
    tp.tight = !size && third; tempel_rows(); tempel_yard();
    if (!tp.down[0] && !tp.down[1] && !deep) tp.down[b_rn(2)] = 1;          /* one lift at least */
    tp.r0 = tp.c0 + tp.skew + (tp.form == TF_MIDDLE || !tp.down[0] || !tp.down[1] ? 3 : 1);
    /* the crypts below it */
    tp.ncrypt = 1 + deep + third;
    c[0].z = tp.pond > 4 ? 7 : 8; c[0].zh = c[0].z - sunk;
    c[1].plan = b_rn(6);
    if (tp.tight || (few && size == 2 && (c[1].plan == TK_CATA || c[1].plan == TK_CAVE))) c[1].plan = TK_TOMB;
    if (size == 2 && c[1].plan == TK_CAVE) c[1].plan = TK_RING;             /* what is not even must not be the largest level */
    if (c[1].plan == c[0].plan || (!great && c[1].plan != TK_CROSS)) c[1].plan = TK_TOMB;
    if (tp.lean) c[1].plan = TK_TOMB;
    if (tp.lean && c[0].plan == TK_CROSS) tp.lean = 1;
    if (tp.lake) c[1].plan = TK_CAVE;
    c[2].plan = c[0].plan == TK_CATA || c[1].plan == TK_CATA ? TK_NAVE : TK_CATA;
    c[1].z = c[1].zh = c[0].zh - 3; c[2].z = c[2].zh = c[1].z - 3;
    for (int k = 1; k < 3; k++) {                                   /* they lie turned against each other */
        TempelCrypt *q = &c[k]; q->rows = q->h = k == 2 ? b_by(11, 13, 20, size) : tp.tight ? 11 : b_by(11, 14, 21, size); q->turn = want.safe ? 0 : b_rn(4);
        const int at_ = 1 + (q->h < 20 ? b_rn(22 - q->h) : 0); q->x = q->turn & 1 ? at_ : 0; q->y = q->turn & 1 ? 0 : at_;
    }
}
static void tempel_enter(const TempelCrypt *c) { b_site(c->x, c->y, MW, c->h, c->turn, c->mirror); }        /* from here on in the coordinates of this crypt; back with b_end() */
static void tempel_mark(int x, int y, int z, int d, int sign) { if (tp.marks > 1) { b_beside(x, y, z, d, sign); tp.marks -= 2; } }        /* signs that are not needed to find the way: only a few, or none leads anywhere */

/* ---------------------------------------------------------------- the basin and its forecourt */
static void tempel_valley(void)
{
    b_beat("Ankunft", 0, 1);
    b_sym(SYM_X);
    b_room(1, 1, 21, 21, GROUND, 1, R_SKY);
    for (int y = tp.r1 - 1; y <= 21; y++) for (int x = 10; x <= 12; x++) b_keep(x, y, GROUND);        /* the way of the processions */
    int bend = tp.left;
    for (int y = 1; y <= 21; y++) {                                 /* the rock beside the temple and beside the court, higher the farther back */
        const int high = b_rn(2), top = 13 + high + (y < tp.front - 1), end = 22 - y; int edge = y < tp.front - 1 && tp.form != TF_MIDDLE ? tp.bx : tp.left;
        if (tp.form == TF_MIDDLE && y < tp.r1) edge = y < tp.c0 - 1 ? 5 : y < tp.c0 + 2 + tp.skew ? 2 : tp.left > 2 || tp.walk ? 2 + tp.walk : tp.left;
        if (tp.valley == TV_CORNERS && end < 4) edge = tp.left + 4 - end > 7 ? 7 : tp.left + 4 - end;
        if (tp.valley == TV_WINDING && y >= tp.r1) { if (b_pct(40)) bend += b_pct(50) ? 1 : -1; if (bend < tp.left - 2) bend = tp.left - 2; if (bend > tp.left) bend = tp.left; edge = bend; }
        if (tp.valley == TV_GORGE && y >= tp.r1 + 5 && (tp.left & 1)) edge = 2;       /* it opens again where one arrives */
        if (edge > 1) b_fill(1, y, edge - 1, y, GROUND, top);
    }
    if (tp.pond) { for (int y = tp.r1; y <= tp.south; y++) { b_keep(tp.left, y, GROUND); if (tp.court == TC_BASINS || tp.court == TC_CROSS) b_keep(tp.right, y, GROUND); } for (int x = tp.left; x < 10; x++) b_keep(x, tp.r1, GROUND); }      /* who climbs out of the water has to come away from there */
    if (tp.form == TF_MIDDLE) { b_fill(1, 1, 11, tp.c1 - (tp.bx > 6 ? 9 : 11), GROUND, 15); for (int y = tp.c0 - 1; y <= tp.r1; y++) b_keep(5, y, GROUND); }
    if (tp.valley != TV_GORGE) b_rim(P_STONE, 2, 14); else { b_fill(0, 0, 11, 0, GROUND, 14); b_fill(0, 1, 0, 22, GROUND, 14); b_fill(1, 22, 11, 22, GROUND, 14); }
    b_sym(SYM_NONE);
}
static void tempel_court(void)                                      /* the western half and its mirror image: columns left..right, rows r1..south */
{
    const int l = tp.left, r = tp.right, y0 = tp.r1, y1 = tp.south, mid = (y0 + y1) / 2, q = tp.pond;
    b_sym(SYM_X);
    if (tp.terrace) {                                               /* one arrives on a terrace, stairs lead down from it */
        b_fill(7, 19, 11, 22, GROUND, GROUND); b_room(7, 19, 11, 21, 12, 1, R_SKY | R_PLATE); b_steps(10, 17, 11, 17, GROUND, 2, 1); b_fill(9, 17, 9, 18, GROUND, GROUND);
        b_put(8, 21, 12, 1, P_STATUE); b_put(8, 20, 12, 1, P_STATUE);
    }
    else if (tp.court != TC_CANAL && tp.court != TC_LAKE) for (int y = tp.sy; y <= tp.sy + 1; y++) b_put(9, y, GROUND, 1, P_STATUE);      /* they stand beside the four who arrive: the view goes ahead */
    switch (tp.court) {
    case TC_BASINS:                                                 /* two long basins between columns */
        b_use(b_pool(l + 1, y0 + 1, r - 1, y1 - 1, GROUND, q), T_POOL); b_poolsteps(r, y1 - 1, GROUND, 1);
        for (int y = y0; y <= y1; y += 2) { b_put(l, y, GROUND, 1, P_STATUE); if (y != y1 - 1 && !tp.terrace) b_put(r, y, GROUND, 2, P_PIPE); }
        break;
    case TC_CROSS:                                                  /* four small ones, a path between them */
        b_use(b_pool(l + 1, y0 + 1, r - 1, mid - 1, GROUND, q), T_NONE); b_use(b_pool(l + 1, mid + 1, r - 1, y1 - 1, GROUND, q), T_NONE);
        b_poolsteps(r, mid - 1, GROUND, 1); b_poolsteps(r, mid + 1, GROUND, 1); b_put(l, mid, GROUND, 1, P_STATUE); b_put(l, y0, GROUND, 3, P_STONE); b_put(l, y1, GROUND, 3, P_STONE);
        break;
    case TC_LAKE:                                                   /* a lake with a causeway; statues on plinths stand in it */
        { const int west = l + 1 + (tp.bank == 1 && r - l >= 6 - want.water % 2 * 2), south = y1 - 2 * (tp.bank == 2 && y1 - y0 >= 7), north = y0 + 1 + (tp.bank == 3 && y1 - y0 >= 7 - want.water % 2 * 2);
        b_use(b_pool(west, north, r, south, GROUND, q), T_POOL); b_poolsteps(west - 1, north, GROUND, 3); }
        for (int y = y0 + 3 + (tp.bank == 3); y <= y1 - 2 * (tp.bank == 2 && y1 - y0 >= 7); y += 2) { b_fill(r, y, r, y, GROUND - (q + 3) / 4, GROUND - 1); b_put(r, y, GROUND, 1, P_STATUE); }
        for (int y = tp.sy; y <= tp.sy + 1 && !tp.terrace; y++) b_put(9, y, GROUND, 1, P_STATUE);
        break;
    case TC_MOAT:                                                   /* a moat before the temple, a bridge across; trees of stone on this side */
        b_use(b_pool(l + 1, y0 + 1, 9, y0 + 3, GROUND, q), T_POOL); b_poolsteps(l, y0 + 2, GROUND, 3);
        b_put(9, y0, GROUND, 1, P_STATUE); if (y0 + 4 < tp.sy) b_put(9, y0 + 4, GROUND, 1, P_STATUE);
        for (int y = y0 + 5; y <= 21; y += 2) for (int x = l + 1; x < 8; x += 3) b_put(x, y, GROUND, 1, P_STATUE);
        break;
    case TC_CANAL:                                                  /* a canal on both sides of the way, columns along its bank */
        b_use(b_pool(8, y0, 9, y1 - 1, GROUND, q), T_POOL); b_poolsteps(8, y1, GROUND, 2);
        for (int y = y0; y <= 21; y += 2) if (y & 2) b_put(7, y, GROUND, 3, P_PIPE); else b_put(7, y, GROUND, 1, P_STATUE);
        for (int y = tp.sy; y <= tp.sy + 1; y++) b_put(7, y, GROUND, 1, P_STATUE);
        break;
    case TC_GROVE: for (int x = l; x <= r; x++) b_keep(x, y1, GROUND); b_use(b_room(l + 1, y0, r, y1, GROUND, 1, R_SKY), T_GARDEN); break;
    case TC_ARCADE:                                                 /* covered walks to the left and right of the way */
        for (int y = y0; y <= y1; y += 2) { b_put(r, y, GROUND, 2, P_PIPE); b_put(r - 3, y, GROUND, 2, P_PIPE); }
        b_floor(r - 3, y0, r, y1, GROUND + 2);
        for (int y = y0; y <= y1; y += 2) if (l < r - 4) b_put(l, y, GROUND, 1, P_STATUE);
        break;
    case TC_STANDS:                                                 /* tribunes along the sides, statues look down from them */
        b_fill(1, y0, l + 1, y1, GROUND, GROUND); b_room(l, y0, l + 1, y1, 12, 1, R_SKY | R_PLATE); b_stairs(l + 3, mid, GROUND, 3, 1);
        for (int y = y0; y <= y1; y += 2) b_put(l, y, 12, 1, P_STATUE);
        break;
    case TC_OBELISKS:                                               /* tall stones in two rows, statues between them */
        for (int y = y0 + 1; y <= y1 - 3; y += 3) { b_put(r - (r > 6), y, GROUND, 4, P_STONE); if (l < r - 3) b_put(l + 1, y, GROUND, 2, P_STONE); b_put(r - 2 - (r > 6), y + 1, GROUND, 1, P_STATUE); }
        break;
    case TC_HOUSES: {                                               /* two small step pyramids with a chamber each */
        const int x = l + 3, y = mid;
        b_fill(x - 2, y - 2, x + 2, y + 2, GROUND, GROUND + 1); b_fill(x - 1, y - 1, x + 1, y + 1, GROUND + 2, GROUND + 2); b_fill(x, y, x, y, GROUND + 3, GROUND + 3);
        b_beat("Grabhaeuser", 1, 2); b_use(b_room(x - 1, y - 1, x + 1, y + 1, GROUND, 1, R_PLATE), T_STORE); b_arch(x + 2, y, GROUND, 1); b_beat("Ankunft", 0, 1);
        break; }
    default:                                                        /* tombstones in rows */
        for (int y = y0 + 1; y <= y1; y += 2) for (int x = l + 1; x <= r; x += 2) b_put(x, y, GROUND, 1, P_STONE);
        break;
    }
    b_sym(SYM_NONE);
    if (want.safe || tp.valley == TV_GORGE || tp.court == TC_STANDS) return;
    for (int side = 0; side < 2; side++) {                          /* bays in the rock beside the court, on each side another one */
        const int deep = 1 + b_rn(tp.tight ? 1 : 3), long_ = 1 + b_rn(3), at_ = b_rn(8), x0 = l - deep < 1 ? 1 : l - deep, y = y0 + at_ % (y1 - y0 - long_ > 1 ? y1 - y0 - long_ : 1); const bool any = b_pct(75);
        if (!any) continue;
        b_site(0, 0, MW, MW, 0, side != 0);
        if (x0 >= l) { if (!tp.pond || tp.court == TC_CANAL) { b_fill(l, y, l + 1, y + long_, GROUND, GROUND + 1 + at_ % 3); } b_end(); continue; }       /* no rock left to cut into: it juts out instead */
        b_room(x0, y, l - 1, y + long_, GROUND, 1, R_SKY | R_ADD); b_put(x0, y, GROUND, 1, P_STATUE);
        b_end();
    }
}

/* ---------------------------------------------------------------- the temples. Each of them leaves the hall (columns hl..22-hl, rows c0..c1) and the masonry beside it to the functions below */
static void tempel_gate(int f, int z) { b_room(10, f, 11, f, z, 2, R_PLATE); }          /* three wide: from the arrival one sees through it as far as the shrine */
static void tempel_top(int x, int y0, int y1, int z)                /* what stands on the roof: steps of one, of two, a tower, two peaks */
{
    switch (tp.crown) {
    case 1: b_fill(x + 1, y0, 11, y1, z, z + 1); b_fill(x + 4, y0 + 1, 11, y1 - 1, z + 2, z + 3); break;
    case 2: b_fill(x + 1, y0, 11, y1, z, z); b_fill(9, y0, 11, y1, z + 1, z + 3); b_fill(10, y0 + 1, 11, y1 - 1, z + 4, z + 4); break;
    case 3: b_fill(x + 1, y0, 11, y1, z, z); b_fill(x + 1, y0, 8, y1, z + 1, z + 1); b_fill(x + 2, y0 + 1, 7, y1 - 1, z + 2, z + 2); b_fill(x + 3 < 6 ? x + 3 : 6, y0 + 1, 6, y1 - 1, z + 3, z + 3); break;
    default: b_fill(x + 1, y0, 11, y1, z, z); b_fill(x + 3, y0 + 1, 11, y1 - 1, z + 1, z + 1); b_fill(x + 5, y0 + 2, 11, y1 - 2 < y0 + 2 ? y0 + 2 : y1 - 2, z + 2, z + 2);
    }
}
static void tempel_pyramid(void)
{
    const int e = tp.e, f = tp.c1 + 1, t = f + 1, z = tp.zc, x = tp.bx;                   /* front wall and terrace */
    b_sym(SYM_X);
    if (tp.flat) { b_fill(x, 1, 11, f, z, z + 1); tempel_top(x, e - 1, f - 1, z + 2); b_put(8, f + 1, z, 1, P_STATUE); return; }
    b_fill(x, e - 2, 11, t, GROUND, GROUND);
    b_fill(x + 1, e - 1, 11, f, z, tp.upper ? z : z + 1); if (tp.upper) b_fill(5, e, 11, f - 1, z + 1, z + 1);
    b_fill(8, f, 11, f, z + 1, z + 2);                              /* the gate stands higher than the terraces beside it */
    tempel_top(tp.upper ? 4 : x + 1, e, f - 1, z + 2);
    if (tp.walk == 2) b_fill(x, e - 2, 11, e - 2, z, z + 1);       /* its back leans against the rock */
    b_way(x, t, x, e - 1, z, R_SKY | R_PLATE); if (tp.walk != 2) { b_way(x, e - 2, 11, e - 2, z, R_SKY | R_PLATE); } else b_put(x, e - 1, z, 1, P_STATUE);
    b_room(x + 1, t, 11, t, z, 1, R_SKY | R_PLATE);
    if (tp.upper) {                                                 /* stairs to the left and right of the gate lead up to a second terrace that runs round the back */
        b_room(3, e - 1, 4, f, 13, 1, R_SKY); b_room(5, e - 1, 11, e - 1, 13, 1, R_SKY | R_ADD);
        b_stairs(4, f, 12, 0, 1); b_put(6, f, 13, 1, P_STATUE);
    }
}
static void tempel_attic(int f)                                     /* under the roof, its stairs begin in the porch; through a hole in its floor one looks down into the hall */
{
    b_stairs(5, f, 12, 0, 2);
    b_beat("Dachboden", 2, 3);
    const int c0 = tp.c0, c1 = tp.c1, a = b_room(7, c0, 11, c1, 14, 1, 0); b_room(6, f - 4, 6, c1, 14, 1, R_ADD | R_WALLS); b_room(5, f - 4, 5, f - 4, 14, 1, R_ADD | R_WALLS);
    b_clear(11, (c0 + c1) / 2, 11, (c0 + c1) / 2, 14, 14); b_use(a, T_STORE);
}
static void tempel_columns(void)                                    /* on a base with stairs or on the ground: a walk behind columns on three sides, lower at the sides, a stepped gable */
{
    const int e = tp.e, f = tp.c1 + 1, t = f + 2, back = e - 2, z = tp.zc, x0 = tp.bx;
    b_sym(SYM_X);
    if (!tp.flat) b_fill(x0, back, 11, t, GROUND, GROUND);
    b_fill(x0 + 2, e - 1, 11, f, z, z + 1);
    if (tp.walk) { b_fill(x0, back, 11, e - 1, z, z + 1); b_fill(x0, back, x0 + 1, tp.walk == 2 ? f : e, z, z + 1); }
    if (tp.walk < 2) b_way(x0 + 1, f, x0 + 1, tp.walk ? e + 1 : back, z, R_PLATE);         /* the walk behind the columns */
    if (!tp.walk) b_way(x0 + 2, back, 11, back, z, R_PLATE); else if (tp.walk == 1) b_box(x0 + 1, e + 1, z, 0, 0);
    b_room(x0 + 1, f + 1, x0 + 2, f + 1, z, 1, R_PLATE); b_room(x0 + 3, f + 1, 11, f + 1, z, 2, R_PLATE);
    for (int y = tp.walk == 2 ? f + 1 : tp.walk ? e + 1 : back; y < t; y++) b_put(x0, y, z, 1, (t - y) & 1 ? P_STONE : P_PIPE);
    for (int x = x0; x <= 9; x++) if (x == x0 || (9 - x) % 2 == 0) b_put(x, t, z, x < x0 + 3 ? 1 : 2, x == x0 || x == 7 ? P_STONE : P_PIPE);
    b_room(10, t, 11, t, z, 2, R_PLATE);
    b_fill(x0, back, x0 + 2, t, z + 1, z + 1); b_fill(x0 + 3, back, 11, t, z + 2, z + 2);       /* the roof, and what stands on it: a stepped gable, or steps to the back as well */
    if (tp.crown & 1) { b_fill(x0 + 5, back, 11, t, z + 3, z + 3); b_fill(9, back, 11, t, z + 4, z + 4); b_fill(11, back, 11, t, z + 5, z + 5); }
    else { b_fill(x0 + 4, back + 1, 11, t - 1, z + 3, z + 3); b_fill(8, back + 2, 11, t - 2, z + 4, z + 5); if (tp.crown) b_fill(10, back + 3, 11, t - 3, z + 6, z + 6); }
    if (tp.upper) tempel_attic(f);
}
static void tempel_cliff(void)                                      /* carved into a mountain that rises in steps to the middle: a porch between columns, ledges with statues above it */
{
    const int f = tp.c1 + 1, t = f + 1, p = t + tp.upper, z = tp.zc, w = tp.upper || tp.crown & 1 ? 4 : 6, turn = b_rn(2);
    b_sym(SYM_X);
    b_fill(1, 1, 11, t, GROUND, z + 1); b_fill(3, 1, 11, f, z + 2, z + 2); b_fill(4 + turn, 1, 11, f - 1, z + 3, z + 3); b_fill(6 + turn, 1, 11, f - 2, z + 4, z + 4); b_fill(8 + turn, 1, 11, f - 4, z + 5, z + 5);
    if (tp.upper) b_fill(1, p, 11, p, GROUND, z + 1);              /* two rows deep: behind the columns one comes to the stairs */
    b_room(tp.upper ? w : w + 1, t, 11, p, z, 2, R_PLATE); b_put(w + 1, p, z, 2, P_PIPE);        /* only one row deep it ends with a column: behind that one nobody would come */ if (w < 6) b_put(7, p, z, 2, P_PIPE); b_put(9, p, z, 2, P_PIPE);
    b_fill(w - 1, t, 11, p, z + 2, z + 2); if (tp.crown > 1) b_fill(w + 2, t, 11, p, z + 3, z + 3);        /* the lintel, a stepped gable over it */
    b_put(2, p, z + 2, 1, P_STATUE); if (w > 4) b_put(4, p, z + 2, 1, P_STATUE);
    if (tp.upper) { tempel_attic(f); for (int x = 7; x <= 9; x += 2) b_clear(x, f, x, p, 14, 14); }        /* windows over the forecourt */
}
static void tempel_pylon(void)                                      /* two stepped towers, between them the gate to an open yard with covered walks, at its end the shrine */
{
    const int e = tp.e, f = tp.c1 + 1, z = tp.zc, x = tp.bx, thick = tp.flat ? 1 : 0;
    b_sym(SYM_X);
    b_fill(x, 1, 11, f + thick, GROUND, GROUND);
    b_fill(x, 1, 9, f - 1, z, z + 1);
    b_fill(x, f - 1, 9, f + thick, z, z + 3); b_fill(x + 1, f - 1, 8, f + thick, z + 4, z + 4); b_fill(x + 2, f - 1, 7, f + thick, z + 5, z + 5); if (tp.crown & 1) b_fill(x + 3, f - 1, 6, f + thick, z + 6, z + 6);
    if (tp.crown > 1) b_fill(10, f, 11, f, z + 2, z + 2);           /* with a lintel or open to the sky */
    b_fill(6, 1, 11, tp.c0 - 1, z, z + 2); b_fill(7, 1, 11, tp.c0 - 2, z + 3, z + 3); b_fill(8, 1, 11, e + 1, z + 4, z + 4); b_fill(10, 1, 11, e, z + 5, z + 5);
}
static void tempel_middle(void)                                     /* a pyramid in the middle of the yard, its gate at the south; stairs beside the gate lead up to a walk round it */
{
    const int x = tp.bx, y1 = tp.c1, y0 = y1 - (x > 6 ? 8 : 10), z = GROUND;
    b_sym(SYM_X);
    if (tp.flat) {                                                  /* one step for every level, a portal before it */
        const int two = tp.crown & 1;                               /* or steps of two after the first */
        b_fill(x, y0, 11, y1, z, z);
        for (int k = 1; k < 5 - two; k++) b_fill(x + k, y0 + k, 11, y1 - k, z + 1 + (k - 1) * (1 + two), z + 1 + (k - 1) * (1 + two) + two);
        b_fill(9, y1, 11, y1, z + 1, z + 1); if (tp.crown > 1) b_put(x, y1, z + 1, 1, P_STATUE);
        b_put(8, y1 + 1, z, tp.crown > 1 ? 2 : 1, tp.crown > 1 ? P_PIPE : P_STATUE);
        return;
    }
    b_fill(x, y0, 11, y1, z, z + 1);
    if (tp.crown == 1) { b_fill(x + 1, y0 + 1, 11, y1 - 1, z + 2, z + 3); b_fill(x + 3, y0 + 3, 11, y1 - 3, z + 4, z + 5); }
    else if (tp.crown == 2) { b_fill(x + 1, y0 + 1, 11, y1 - 1, z + 2, z + 2); b_fill(x + 3, y0 + 3, 11, y1 - 3, z + 3, z + 6); }
    else { b_fill(x + 1, y0 + 1, 11, y1 - 1, z + 2, z + 2); b_fill(x + 2, y0 + 2, 11, y1 - 2, z + 3, z + 3); b_fill(x + 3, y0 + 3, 11, y1 - 3, z + 4, z + 4); b_fill(x + 4, y0 + 4, 11, y1 - 4, z + 5, z + 5); }
    if (tp.bank == 3) { b_fill(x, y0, 11, y0, z + 2, z + 2); b_way(x, y1, x, y0 + 1, z + 2, R_SKY); b_put(x, y0 + 1, z + 2, 1, P_STATUE); } else { b_way(x, y1, x, y0, z + 2, R_SKY); b_way(x + 1, y0, 11, y0, z + 2, R_SKY); } b_room(x + 1, y1, 11, y1, z + 2, 1, R_SKY);
    const int side = tp.left > 2 || tp.walk ? 2 + tp.walk : tp.left; for (int y = tp.c0 + 4 + tp.skew; y <= y1; y += 3) b_put(side, y, z, 1, P_STATUE);
    b_steps(x > 6 ? 8 : 7 + !want.levels, y1 + 4, 8, y1 + 4, z, 0, 2); b_put(9, y1 + 1, z, 1, P_STATUE);
}
static void tempel_summit(void)                                     /* two or three terraces, the shrine on the top; the hall lies inside on the ground, its gates to the left and right of the stairs */
{
    const int f = tp.front - 2, x = tp.bx + 1, top = GROUND + tp.high, y1 = f - 2 * tp.high + 2;       /* the southern edge of the top */
    b_sym(SYM_X);
    b_fill(x, 1, 11, f, GROUND, GROUND);
    for (int k = 1; k < tp.high; k++) {
        const int y = f - 2 * k;
        b_fill(x + k, k > 1 ? 2 : 1, 11, y, GROUND + k, GROUND + k); if (k != tp.walk) { b_way(x + k - 1, y, x + k - 1, k, GROUND + k, R_SKY); b_way(x + k, k, 11, k, GROUND + k, R_SKY); } else { b_way(x + k - 1, y, x + k - 1, y - 2, GROUND + k, R_SKY); b_put(x + k - 1, y - 2, GROUND + k, 1, P_STATUE); } b_room(x + k - 1, y + 1, 11, y + 2, GROUND + k, 1, R_SKY);
    }
    b_room(x + tp.high - 1, tp.high, 11, y1, top, 1, R_SKY);
    b_put(x + tp.high - 1, y1, top, tp.crown & 1 ? 2 : 1, tp.crown & 1 ? P_PIPE : P_STATUE);
}
static void tempel_house(void)
{
    b_beat("Tempelhalle", 1, 1);
    const int c0 = tp.c0, c1 = tp.c1, z = tp.zc, f = tp.front;
    switch (tp.form) {
    case TF_PYRAMID: tempel_pyramid(); break;
    case TF_COLUMNS: tempel_columns(); break;
    case TF_PYLON: tempel_pylon(); break;
    case TF_CLIFF: tempel_cliff(); break;
    case TF_MIDDLE: tempel_middle(); break;
    default: tempel_summit();
    }
    if (tp.form == TF_MIDDLE) {                                     /* only a chamber before the shrine */
        const int h = b_room(9, c1 - 3, 11, c1 - 1, z, 2 - tp.flat, R_PLATE); b_use(h, T_HALL); b_alone(h);
        if (tp.in == 1) b_room(10, c1, 11, c1, z, 2 - tp.flat, R_PLATE);
        b_sym(SYM_NONE);
        return;
    }
    const int high = tp.form == TF_SUMMIT && tp.high < 3 ? 1 : 2, h = b_room(tp.hl, c0, 11, c1, z, high, R_PLATE | (tp.form == TF_PYLON ? R_SKY : 0)), post = tp.form == TF_PYLON || b_pct(50) || !want.size ? P_PIPE : P_STONE;
    for (int y = c1 - 1; y > (tp.form == TF_PYLON ? c0 - 1 : c0); y -= 2) b_put(9, y, z, high, post);
    if (tp.form == TF_PYLON) b_floor(tp.hl, c0, 9, c1, z + 2);      /* covered walks */
    b_use(h, T_HALL); b_alone(h);
    if (tp.form == TF_SUMMIT) { b_way(8, f - 3, 8, c1 + 1, z, 0); b_arch(8, f - 2, z, 0); }
    else { tempel_gate(c1 + 1, z); if (tp.form == TF_PYLON && tp.flat) tempel_gate(c1 + 2, z); }
    if (!tp.flat) {                                                 /* the great stairs, statues beside them */
        const int n = tp.form == TF_SUMMIT ? tp.high : 1;
        b_steps(10, f, 11, f, GROUND, 0, n);
        for (int k = 0; k < n; k++) b_fill(9, f - 1 - 2 * k, 9, f - 2 * k, GROUND, GROUND + k);
        if (tp.cheek < 2) b_put(9, f - 1, 12, 1, P_STATUE); else if (tp.cheek == 2) b_put(9, f - 1, 12, 1, P_STONE); else if (tp.form == TF_PYRAMID) b_put(9, f - 1, 12, 2, P_PIPE); else for (int k = 0; k < n; k++) b_put(9, f - 2 - 2 * k, 12 + k, 2, P_PIPE);
    }
    b_sym(SYM_NONE);
    /* the sacristy: supplies, never eggs. Behind the shaft of a lift there is room for it */
    int side[2] = { 0, 1 }; if (!want.safe) b_mix(side, 2);
    for (int k = 0; k < 2 && !tp.peace && tp.form != TF_SUMMIT && !tp.flat && tp.hl - 4 > tp.bx && c1 - c0 >= 3; k++) if (tp.down[side[k]] && !tp.upper) {
        const int y = c0 + 2; const bool two = c1 - c0 >= 4;
        b_beat("Sakristei", 0, 3);
        b_site(0, 0, MW, MW, 0, side[k] != 0);
        b_use(b_room(tp.hl - 3, y, tp.hl - 2, y + two, z, 1, 0), T_REST);
        b_arch(tp.hl - 1, y, z, 3);
        b_end(); tp.peace = true;
    }
}

/* ---------------------------------------------------------------- the shrine: the exit and the seals before it */
static void tempel_shrine(void)
{
    static const int KINDS[3] = { LK_FIELD, LK_KEY, LK_SWITCH }, GATES[4] = { LK_WALL, LK_KEY, LK_SWITCH, LK_WALL };         /* before the exit never a bare wall: one has to see that it goes on here */
    int k[3] = { 0, 1, 2 }, z = tp.zc; const int e = tp.e, in = tp.in, g0 = b_rn(4), g1 = b_rn(4), outer = tp.form == TF_MIDDLE ? tp.c1 : e + 3;      /* outer: the row of the seal one sees first */
    if (!want.safe) b_mix(k, 3);
    tp.what[0] = KINDS[k[0]]; tp.what[1] = KINDS[k[1]]; tp.what[2] = GATES[g0]; tp.what[3] = GATES[g1];
    if (tp.form == TF_SUMMIT) {                                     /* a small house on the top platform, its gate looks down the stairs */
        const int gate = tp.front - 2 * tp.high - 1; z = GROUND + tp.high;
        const int back = gate - 2 > 4 ? gate - 2 : 4;
        b_fill(8, 2, 14, gate, z, z + 1);
        switch (tp.crown) {                                         /* its roof: steps, steps and a pillar, flat with horns at the corners, a tower */
        case 2: b_fill(8, gate, 9, gate, z + 2, z + 3); b_fill(13, gate, 14, gate, z + 2, z + 3); b_fill(8, 2, 9, 2, z + 2, z + 3); b_fill(13, 2, 14, 2, z + 2, z + 3); break;
        case 3: b_fill(9, 3, 13, gate, z + 2, z + 2); b_fill(10, 3, 12, gate - 1, z + 3, z + 5); break;
        default: b_fill(9, 3, 13, gate - 1, z + 2, z + 2); b_fill(10, 4, 12, back, z + 3, z + 3 + tp.crown);
        }
        b_use(b_room(9, in == 2 ? 7 : 5, 13, gate - 1, z, 1, R_PLATE), T_NONE);
        b_room(10, gate, 12, gate, z, 1, R_PLATE);
    }
    b_exit(11, e, z, 2);
    if (in == 2) {
        if (tp.form != TF_MIDDLE) b_way(11, e + 2, 11, e + 2, z, R_PLATE);
        tp.seal[1] = b_lock(tp.what[1], 11, outer, z, 0); b_beside(11, outer, z, 0, SG_EXIT);
    }
    tp.seal[0] = b_lock(tp.what[0], 11, e + 1, z, 0);
    if (in == 1) b_beside(11, e + 1, z, 0, SG_EXIT);
    if (tp.form != TF_SUMMIT) {                                     /* whoever steps before the shrine wakes its guardians */
        const bool mid = tp.form == TF_MIDDLE;
        b_sym(SYM_X); const int g = b_lock(LK_EGG, mid ? 9 : tp.hl, mid ? e + 2 : tp.c0, z, 0); b_sym(SYM_NONE);
        b_plate(g, 11, in == 2 || mid ? e + 2 : tp.c0, z);
    }
}

/* ---------------------------------------------------------------- two ways down, in the masonry left and right of the hall: a lift or winding stairs, one of each or two of a kind; or lifts in two small houses in the yard */
static bool tempel_descents(void)
{
    TempelCrypt *c = &tp.crypt[0]; const int zk = c->z, n = tp.zc - zk;
    for (int side = 0; side < 2; side++) {
        const int first = tp.c0 + (side == tp.late) * tp.skew;
        b_site(0, 0, MW, MW, 0, side != 0);
        int x = tp.hl - 1, y = first + 1;
        if (tp.form == TF_MIDDLE) {
            b_fill(x - 1, first - 1, x + 1, first + 1, GROUND, GROUND + 1); b_fill(x, first, x, first, GROUND + 2, GROUND + 2 + (tp.crown & 1)); b_room(x + 1, first, x + 1, first, GROUND, 1, 0); b_keep(x + 2, first, GROUND);
            b_way(x, y, 5, y, zk, R_PLATE); b_way(5, y + 1, 5, tp.r0, zk, R_PLATE); b_way(5, tp.r0, 11, tp.r0, zk, R_PLATE); b_lift(x, first, zk, GROUND, 2, 1); x = 5;
        } else if (tp.down[side]) { b_way(x, y, x, tp.r0, zk, R_PLATE); b_way(x, tp.r0, 11, tp.r0, zk, R_PLATE); b_lift(x, first, zk, tp.zc, 2, 1); }
        else {                                                      /* the turn of the shaft whose top opens to the hall and whose foot lies on the far side */
            static const int PX[8] = { 0, 1, 2, 2, 2, 1, 0, 0 }, PY[8] = { 0, 0, 0, 1, 2, 2, 2, 1 }; bool done = false;
            for (int k = 0; k < 8 && !done; k++) {
                b_site(x - 2, first, 3, 3, k & 3, k > 3);
                const int in = b_abs(0, 0, 0), out = b_abs(PX[n * 2 % 8], PY[n * 2 % 8], 0), wx = side ? MW - 1 - x : x;
                if (cx(out) == wx && cy(in) == first + 2) { int tx, ty; b_spiral(0, 0, zk, n, &tx, &ty); x = side ? MW - 1 - cx(in) : cx(in); y = first + 3; done = true; }
                b_end();
            }
            if (!done) FAIL("Wendeltreppe passt nicht");
            b_way(x, y, x, tp.r0, zk, R_PLATE); b_way(x, tp.r0, 11, tp.r0, zk, R_PLATE);
        }
        b_way(x, tp.r0, c->plan == TK_NAVE ? 6 : c->plan == TK_CATA ? 4 : 5, tp.r0, zk, R_PLATE);
        b_end();
    }
    c->rows = c->h = 22 - tp.r0; c->y = tp.r0;                      /* row 0 is where the ways down arrive */
    return true;
}

/* ---------------------------------------------------------------- the crypts, each in its own coordinates: rows 0 .. rows - 1; in the first one the ways down arrive in row 0 */
static int s_tk;                                                    /* number of the crypt that is being drawn */
static void tempel_slot(int x, int y, int w, int h, int turn, bool mirror) { if (w > 2 && h > 1 && tp.nslot < 40) tp.slot[tp.nslot++] = (TempelSlot){ s_tk, x, y, w, h, turn, mirror, w / 2 }; }
static void tempel_sides(int y, int w, int x, int h)                /* a pair of chapels to the left and right; x: the column of their openings */
{
    tempel_slot(x - h, y, w, h, 3, false); tempel_slot(MW - 1 - x, y, w, h, 1, true);
}
static void tempel_ring(TempelCrypt *c)                             /* a passage round a great hall */
{
    const int z = c->z, zh = c->zh, D = c->rows, H = D >= 13 && (want.size || b_pct(40)) && !tp.tight ? 13 : tp.tight ? 9 : 11, mid = H / 2, gates = b_rn(3), high = zh < z ? 3 : 2; const bool stone = b_pct(50) && H == 13;
    b_sym(SYM_X);
    b_way(5, 0, 11, 0, z, R_PLATE); b_way(5, 1, 5, H - 1, z, R_PLATE); b_way(6, H - 1, 11, H - 1, z, R_PLATE);
    b_beat("Halle der Toten", 3, 1);
    b_sym(SYM_NONE);
    const bool only = tp.ncrypt == 1 || tp.lake || (tp.crypt[1].plan != TK_TOMB && tp.crypt[1].plan != TK_CROSS);                               /* then it has to be the great hall of the map */
    const bool round = !want.size && !only && b_pct(50);
    const int hall = b_room(7, 2, 15, H - 3, zh, high, R_PLATE | (round ? R_ROUND : 0));
    b_sym(SYM_X);
    for (int k = 0; k < 2; k++) {                                   /* gates to the north and south, to the east and west, or on all sides */
        if (gates == k) continue;
        if (!k) { b_arch(11, 1, z, 0); b_arch(11, H - 2, z, 0); if (zh < z) { b_stairs(11, 3, zh, 0, 1); b_stairs(11, H - 4, zh, 2, 1); } }
        else { b_arch(6, mid, z, 1); if (zh < z) b_stairs(8, mid, zh, 3, 1); }
    }
    b_keep(11, mid, zh); b_keep(10, mid, zh); b_keep(11, mid + 1, zh); 
    if (round && zh < z) { b_keep(10, 3, zh); b_keep(10, H - 4, zh); b_keep(8, mid - 1, zh); b_keep(8, mid + 1, zh); }       /* nobody gets caught between the stairs, a pillar and the wall */
    if (stone) b_pillars(9, 4, 13, H - 5, zh, high, 4, P_STONE); else b_pillars(8, 3, 14, H - 4, zh, high, b_pct(50) ? 3 : 2, P_PIPE);         /* stone needs two cells to the wall, or it cuts the hall into passages */
    b_use(hall, T_HALL); b_sym(SYM_NONE);
    if (want.water && zh < z) b_flood(hall, want.water == 1 ? 1 : 2);
    c->hx = 11; c->hy = mid; c->hz = zh;
    tempel_sides(0, 5, 4, 3); tempel_sides(H - 5, 5, 4, 3);
    const int rest = D - H - 1;
    if (rest >= 3) { tempel_slot(8, H, 7, rest, 2, false); if (want.size) { tempel_slot(1, H, 5, rest, 2, false); tempel_slot(17, H, 5, rest, 2, true); } }
}
static void tempel_cross(TempelCrypt *c)                            /* two wide aisles that cross under a vault, chapels in the four corners */
{
    const int z = c->z, D = !want.size && c->rows > 13 ? 13 : c->rows, m = (D + 1) / 2 - (D >= 15 ? b_rn(2) : 0); const bool twin = b_pct(50);
    b_beat("Kreuzgang", 3, 1);
    b_sym(SYM_X);
    b_way(5, 0, 8, 0, z, R_PLATE);
    const int a = b_room(9, 0, 11, D - 1, z, 2, R_PLATE), b = want.size ? b_room(3, m - 1, 8, m + 1, z, 2, R_PLATE) : b_way(3, m, 8, m, z, R_PLATE);
    for (int y = m - 3; y >= 2; y -= 2) b_put(10, y, z, 2, P_PIPE);
    for (int y = m + 3; y <= D - 2; y += 2) b_put(10, y, z, 2, P_PIPE);
    b_niche(3, m, z, 3, SG_WHIRL);
    b_use(a, T_HALL); if (want.size) b_use(b, T_HALL);
    b_sym(SYM_NONE);
    c->hx = 11; c->hy = D - 1; c->hz = z;
    for (int k = 0; k <= (int)twin; k++) {                          /* one large chapel in every corner or two small ones */
        const int w = twin ? 3 : 7, x = 1 + 4 * k;
        tempel_slot(x, 2, w, m - 4, 0, false); tempel_slot(MW - x - w, 2, w, m - 4, 0, true);
        tempel_slot(x, m + 2, w, D - m - 3, 2, true); tempel_slot(MW - x - w, m + 2, w, D - m - 3, 2, false);
    }
}
static void tempel_nave(TempelCrypt *c)                             /* a long nave with two rows of columns between two narrow passages, chapels behind them */
{
    const int z = c->z, D = c->rows > 16 ? 16 : c->rows, zh = c->zh, high = zh < z ? 3 : 2, w = D >= 13 && want.size ? 3 : D >= 12 ? 5 : 4, n = w == 3 ? 3 : 2, step = (D - 1 - w) / (n - 1), stone = want.size && b_pct(50);
    b_sym(SYM_X);
    b_way(6, 0, 11, 0, z, R_PLATE); b_way(6, 1, 6, D - 1, z, R_PLATE); b_way(7, D - 1, 11, D - 1, z, R_PLATE);
    b_beat("Langschiff", 3, 1);
    b_sym(SYM_NONE);
    const int nave = b_room(8, 2, 14, D - 3, zh, high, R_PLATE);
    b_sym(SYM_X);
    b_arch(11, 1, z, 0); b_arch(11, D - 2, z, 0);
    if (zh < z) { b_stairs(11, 3, zh, 0, 1); b_stairs(11, D - 4, zh, 2, 1); }
    for (int y = 3; y <= D - 4; y += 2 + stone) b_put(9, y, zh, high, stone ? P_STONE : P_PIPE);
    b_use(nave, T_HALL); b_sym(SYM_NONE);
    if (want.water && zh < z) b_flood(nave, want.water == 1 ? 1 : 2);
    c->hx = 11; c->hy = D / 2; c->hz = zh;
    for (int k = 0; k < n; k++) tempel_sides(1 + k * step, w, 5, 4);        /* row 0 stays free for the ways down */
    if (c->rows - D >= 3) tempel_slot(8, D, 7, c->rows - D - 1, 2, false);
}
static void tempel_catacombs(TempelCrypt *c)                        /* three by three crossings; from every passage one sees the middle, where something stands; chapels between the passages */
{
    const int D = c->rows, dy = D >= 15 ? 7 : D >= 13 ? 6 : 5, z = c->z, x0 = 4;
    b_beat("Katakomben", 3, 1);
    b_sym(SYM_X);
    for (int k = 0; k < 3; k++) { b_way(x0, k * dy, 11, k * dy, z, R_PLATE); if (k < 2) { b_way(x0, k * dy + 1, x0, k * dy + dy - 1, z, R_PLATE); b_way(11, k * dy + 1, 11, k * dy + dy - 1, z, R_PLATE); } }
    const int m = dy, r = b_room(10, m - 1, 11, m + 1, z, 2, R_PLATE);
    b_put(10, m - 1, z, 2, P_PIPE); b_put(10, m + 1, z, 2, P_PIPE);
    b_use(r, T_GUARD);
    for (int k = 0; k < 3; k++) b_niche(x0, k * dy, z, 3, k == 1 ? SG_WHIRL : SG_NONE);
    b_sym(SYM_NONE);
    c->hx = 11; c->hy = dy; c->hz = z;
    tempel_slot(6, 1, 4, dy - 3, 2, true); tempel_slot(13, 1, 4, dy - 3, 2, false);
    tempel_slot(6, dy + 2, 4, dy - 3, 0, false); tempel_slot(13, dy + 2, 4, dy - 3, 0, true);
    if (D > 2 * dy + 4) tempel_slot(8, 2 * dy + 1, 7, D - 2 * dy - 2, 2, false);
}
static bool tempel_cave(TempelCrypt *c)                             /* older than the temple: a natural cave, perhaps with a lake */
{
    const int z = c->z, D = c->rows > 13 ? 13 : c->rows, m = (D - 1) / 2;
    b_beat("Alte Hoehle", 4, 1);
    b_use(b_cave(4, 0, 18, D - 1, z, 2, 42), T_NEST);
    if (tp.lake) { b_blot(11, m, 3, 2, z, BL_LAKE); if (!b_shore(11, m, z)) FAIL("See ohne Ufer"); }
    c->hx = 11; c->hy = m; c->hz = z;
    return true;
}
static void tempel_tomb(TempelCrypt *c)                             /* the founders: a hall full of graves, a bier in its middle, a passage on both sides */
{
    const int z = c->z, D = c->rows, m = (D - 1) / 2, wide = want.size == 1 || (want.size && b_pct(50)), x = wide ? 7 : 8, stone = b_pct(50) && wide;
    b_beat("Gruft der Gruender", 4, 1);
    b_sym(SYM_X);
    const int end = want.size == 2, r = b_room(x, 1 - end, 11, D - 2 + end, z, 2, R_PLATE);
    b_way(x - 2, 1 - end, x - 2, D - 2 + end, z, R_PLATE);
    b_arch(x - 1, 3, z, 3); b_arch(x - 1, D - 4, z, 3);
    b_put(11, m, z, 1, P_STONE); b_sign(11, m, z, SG_WHIRL); b_keep(11, m + 1, z); b_keep(11, m - 1, z);
    if (want.size) b_pillars(9, 3, 13, D - 4, z, 2, 3 + stone, stone ? P_STONE : P_PIPE); else for (int y = 2; y <= D - 3; y += 2) b_put(9, y, z, 2, P_PIPE);
    b_use(r, T_GRAVES); b_sym(SYM_NONE);
    c->hx = 11; c->hy = m + 1; c->hz = z;
    for (int y = 0; y + 5 <= D; y += D - 5 >= 12 ? (D - 5) / 2 : D - 5) tempel_sides(y, 5, x - 3, x - 4);
}
static bool tempel_crypt(int k)
{
    TempelCrypt *c = &tp.crypt[k]; bool ok = true;
    s_tk = k; tempel_enter(c);
    if (!k) b_beat("Umgang", 1, 1); else b_beat("Tiefe", 3, 1);
    switch (c->plan) {
    case TK_RING: tempel_ring(c); break;
    case TK_CROSS: tempel_cross(c); break;
    case TK_NAVE: tempel_nave(c); break;
    case TK_CATA: tempel_catacombs(c); break;
    case TK_CAVE: ok = tempel_cave(c); break;
    default: tempel_tomb(c);
    }
    b_end();
    return ok;
}
/* two ways from crypt k up into the one above it, a lift and stairs, as far from each other as they can be */
static bool tempel_ways(int k)
{
    const int z = tp.crypt[k].z, up = tp.crypt[k - 1].z; int x = 0, y = 0, n = 0;
    b_beat("Tiefe", 3, 1);
    for (int way = 0; way < 2; way++) {
        const bool lift = way ? n : !s_nlift || b_pct(50); const int x0 = n && x < 11 ? 12 : 1, x1 = n && x >= 11 ? 10 : 21;
        bool ok = false; int a = x, b = y;
        for (int t = 0; t < 4 && !ok; t++) {                        /* on the other side, then anywhere; the other kind if there is no room for this one */
            const int l = t & 2 ? 1 : x0, h = t & 2 ? 21 : x1;
            ok = (lift != (t & 1)) ? s_nlift < 5 && b_findlift(l, 1, h, 21, z, up, &a, &b) : b_findstairs(l, 1, h, 21, z, up, &a, &b);
        }
        if (ok && !b_join(a, b, z)) FAIL("kein Weg in der Tiefe");
        if (ok) { x = a; y = b; n = 1; }
        if (!n) FAIL("kein Weg in die Tiefe");
    }
    return true;
}

/* ---------------------------------------------------------------- the chapels. All of them: the free rectangle is 0..w-1, 0..h-1, the opening lies at o, h */
static void tempel_open(const TempelSlot *s, int z, int sign, int gate)     /* the way into a chapel: a frame, a door, or a seal; an eye beside it where a seal is broken behind it */
{
    if (gate > 0) { tp.seal[gate] = b_lock(tp.what[gate], s->o, s->h, z, 0); b_beside(s->o, s->h, z, 0, SG_LOCK); return; }
    if (b_cells() > 40 * (s_ndoor + 2) && s_ndoor < 12 && b_pct(60)) b_door(s->o, s->h, z, 0); else b_arch(s->o, s->h, z, 0);
    if (sign == SG_EYE) b_beside(s->o, s->h, z, 0, sign); else if (sign) tempel_mark(s->o, s->h, z, 0, sign);
}
static void tempel_solve(int seal, int x, int y, int z)             /* at the wall in the north: the key on the ground or a button before one's nose */
{
    if (tp.what[seal] == LK_KEY) b_key(tp.seal[seal], x, y, z); else b_press(tp.seal[seal], x, y, z, 0);
}
static void tempel_gift(int x, int y, int z, bool niche) { if (tp.gifts > 0) { b_box(x, y, z, 0, 0); tp.gifts--; } else if (niche) b_put(x, y, z, 1, P_STATUE); }        /* a niche is never empty: a find or a figure */
static void tempel_chapel(const TempelSlot *s, int z, int role, int seal)   /* columns and in the north a button, a store or a nest */
{
    const int w = s->w, h = s->h, m = w / 2, high = b_high(0, 0, w - 1, h - 1, z, 2);
    const int r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE), what = role == TR_PEACE ? P_STATUE : P_PIPE;
    if (w >= 5 && h >= 3) { b_put(1, 1, z, high, what); b_put(w - 2, 1, z, high, what); }
    if ((w < 5 || h < 3) && w > 2 && h > 1 && role != TR_SEAL) { b_put(0, 0, z, high, what); b_put(w - 1, 0, z, high, what); }       /* no room is quite empty */
    if (w >= 7 && h >= 5) { b_put(1, 3, z, high, what); b_put(w - 2, 3, z, high, what); }
    b_use(r, role == TR_SEAL ? T_GUARD : role == TR_STORE || role == TR_ARMS ? T_STORE : role == TR_PEACE ? T_REST : T_NEST);
    if (role == TR_SEAL) tempel_solve(seal, m, 0, z);
}
static void tempel_block(const TempelSlot *s, int z, int seal)      /* a narrow passage round a grave: who comes in sees into it, more lies in the corners behind */
{
    const int w = s->w, h = s->h, m = w / 2;
    const int r = b_way(0, h - 1, w - 1, h - 1, z, R_PLATE); b_way(0, h - 2, 0, 0, z, R_PLATE | R_ADD); b_way(w - 1, h - 2, w - 1, 0, z, R_PLATE | R_ADD); b_way(1, 0, w - 2, 0, z, R_PLATE | R_ADD);
    b_use(r, T_CELLS);
    if (h >= 4) { b_way(m, h - 2, m, h - 2, z, R_PLATE); tempel_gift(m, h - 2, z, true); }
    if (seal < 0) { tempel_gift(0, 0, z, false); if (h < 4 || w > 4) tempel_gift(w - 1, 0, z, false); } else tempel_solve(seal, m, 0, z);
    tp.rings++;
}
static void tempel_niches(const TempelSlot *s, int z)               /* a narrow aisle; three kinds of it by turns */
{
    const int kind = tp.aisles++ % 3, w = s->w;
    if (kind == 1 && s->h > 2) {                                    /* it ends in a cross passage: a find on one side, a figure on the other */
        const int o = s->o, r = b_way(o, s->h - 1, o, 0, z, R_PLATE); b_way(0, 0, o, 0, z, R_PLATE | R_ADD); b_way(o, 0, w - 1, 0, z, R_PLATE | R_ADD);
        b_use(r, T_CELLS); tempel_gift(0, 0, z, false); tempel_gift(w - 1, 0, z, true);
        if (s->h > 4) { b_way(0, s->h - 2, 0, s->h - 2, z, R_PLATE | R_ADD); b_way(0, s->h - 2, o, s->h - 2, z, R_PLATE | R_ADD); tempel_gift(0, s->h - 2, z, true); }
        return;
    }
    if (kind == 2 && s->h > 3) {                                    /* graves on the left and right in turn */
        const int o = s->o, r = b_way(o, s->h - 1, o, 0, z, R_PLATE); b_use(r, T_CELLS); tempel_gift(o, 0, z, false);
        for (int y = 1, side = s->h & 1 ? 1 : -1; y < s->h; y += 2, side = -side) { const int x = side < 0 ? o - 1 : o + 1; b_way(x, y, x, y, z, R_PLATE | R_ADD); tempel_gift(x, y, z, true); }
        return;
    }
    const int h = s->h, m = s->o, r = b_way(m, h - 1, m, (h - 1 - (h > 3)) & 1, z, R_PLATE);
    for (int y = h - 1 - (h > 3); y >= 0; y -= 2) { b_way(m - 1, y, m - 1, y, z, R_PLATE | R_ADD); if (want.gear || y < 2) b_way(m + 1, y, m + 1, y, z, R_PLATE | R_ADD); }
    b_use(r, T_CELLS); bool full = false;
    for (int y = (h - 1 - (h > 3)) & 1; y < h; y += 2) for (int side = 0; side < 2; side++) {     /* finds and stone figures by turns, a find at the far end */
        if (!b_open(m - 1 + 2 * side, y, z)) continue;
        if (!full) tempel_gift(m - 1 + 2 * side, y, z, true); else b_put(m - 1 + 2 * side, y, z, 1, P_STATUE);
        full = !full;
    }
}
static void tempel_thin(const TempelSlot *s, int z)                 /* what is narrow: the one or the other */
{
    if (s->w >= 4 && s->h >= 3 && tp.rings < 2 + 2 * (b_narrow() < 33)) tempel_block(s, z, -1); else if (s->o > 0 && s->o < s->w - 1) tempel_niches(s, z); else tempel_chapel(s, z, TR_NEST, 0);
}
static void tempel_lane(const TempelSlot *s, int z, int seal)       /* a stone that has to be pushed onto a plate at the end of its lane */
{
    const int w = s->w, h = s->h, r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE);
    b_way(0, 1, 0, 0, z, R_PLATE);
    b_crates(seal, 0, 0, z, 1, w - 2);
    b_sign(0, -1, z, SG_PUSH);
    b_use(r, T_NEST);
    tp.lane = true;
}
static void tempel_cistern(const TempelSlot *s, int z, int seal)    /* a basin with a walk round it; something lies on its ground */
{
    const int w = s->w, h = s->h, m = w / 2, r = b_room(0, 0, w - 1, h - 1, z, 1, R_PLATE), p = b_pool(1, 1, w - 2, h - 2, z, 4);
    b_poolsteps(w - 1, 1, z, 1);
    b_use(r, T_GUARD); b_use(p, T_POOL);
    tempel_solve(seal, m, 0, z);
}
static void tempel_begin(const TempelSlot *q) { tempel_enter(&tp.crypt[q->crypt]); b_site(q->x, q->y, q->w, q->h + 1, q->turn, q->mirror); }
static void tempel_leave(void) { b_end(); b_end(); }
static bool tempel_vault(TempelSlot *v)                             /* the grave under the shrine */
{
    const int side = tp.form == TF_MIDDLE ? 8 : tp.hl + 1, free = tp.r0 - 2, h = free > 6 ? 6 : free;
    *v = (TempelSlot){ 0, side, -h - 1, MW - 2 * side, h, 0, false, (MW - 2 * side) / 2 };
    return h >= 3;
}
static void tempel_sealwing(const TempelSlot *q, int s, int gate)   /* a chapel where seal s is broken; gate: the seal that closes it, 0 = none */
{
    static const char *const NAME[4] = { "Fluegel des ersten Siegels", "Fluegel des zweiten Siegels", "Fluegel der Waechter", "Fluegel der Waechter" };
    const TempelCrypt *c = &tp.crypt[q->crypt]; const int z = c->z; const bool key = tp.what[s] == LK_KEY;
    b_beat(NAME[s], s ? 3 : 4, 1);
    tempel_begin(q);
    tempel_open(q, z, SG_EYE, gate);
    if (want.puzzles && !tp.lane && !key && q->w >= 4 && q->h >= 3) tempel_lane(q, z, tp.seal[s]);
    else if (q->w >= 5 && q->h >= 5 && want.water && c->zh < z && b_pct(60)) tempel_cistern(q, z, s);
    else if (q->w >= 5 && q->h >= 3 && b_narrow() < 40 && b_pct(b_narrow() < 34 ? 80 : 40)) tempel_block(q, z, s);
    else if (q->w >= 3 && q->h >= 3 && b_narrow() < 35 && b_pct(70)) {       /* an aisle between stone figures leads up to it */
        const int m = q->o; b_use(b_way(m, q->h - 1, m, 0, z, R_PLATE), T_GUARD);
        for (int y = 1; y < q->h; y += 2) { b_way(m - 1, y, m - 1, y, z, R_PLATE | R_ADD); b_way(m + 1, y, m + 1, y, z, R_PLATE | R_ADD); b_put(m - 1, y, z, 1, P_STATUE); b_put(m + 1, y, z, 1, P_STATUE); }
        tempel_solve(s, m, 0, z);
    }
    else { tempel_chapel(q, z, TR_SEAL, s); if (!gate && !q->crypt && s_nlift < 4 && tp.form != TF_CLIFF) b_findlift(-1, -1, q->w, q->h - 1, z, GROUND, NULL, NULL); }         /* straight up into the forecourt, if that lies above */
    if (gate) b_shut(-1, -1, q->w, q->h, z);                      /* its walls as well: nobody may press the button from the other side */
    tempel_leave();
}
/* the first free chapel of this crypt; if there is none, one is dug wherever the rock has room */
static int tempel_partner(int k)                                    /* the chapel across the hall, -1 = none: they are entered one after the other */
{
    for (int d = -1; d < 2; d += 2) if (k + d >= 0 && k + d < tp.nslot && tp.slot[k + d].crypt == tp.slot[k].crypt && tp.slot[k + d].y == tp.slot[k].y && tp.slot[k + d].x != tp.slot[k].x) return k + d;
    return -1;
}
static bool tempel_take(int crypt, int *order, int *used, TempelSlot *q)
{
    for (int k = *used; k < tp.nslot; k++) if (tp.slot[order[k]].crypt == crypt) { const int t = order[k]; order[k] = order[*used]; order[*used] = t; *q = tp.slot[t]; (*used)++; return true; }
    static const int W[4] = { 5, 4, 3, 3 }, H[4] = { 4, 3, 3, 2 }; bool ok = false; Spot s;
    const TempelCrypt *c = &tp.crypt[crypt];
    tempel_enter(c);
    for (int k = 0; k < 4 && !ok; k++) if ((ok = b_spot(1, 0, 21, c->h - 1, c->z, W[k], H[k], &s))) { *q = (TempelSlot){ crypt, s.x0 - (s.d == 1), s.y0 - (s.d == 2), W[k], H[k], s.d, false, b_spotsite(&s) }; b_end(); }
    b_end();
    return ok;
}
enum { IN_CHAPEL, IN_DEEP, IN_VAULT, IN_HALL };                     /* where a seal is broken */
static bool tempel_wings(void)
{
    const int size = want.size; int order[40], role[8] = { TR_STORE, TR_NEST, TR_ARMS, TR_NEST, TR_PEACE, TR_NEST, TR_STORE, TR_NEST }, place[4] = { 0, 0, 0, 0 }, turn[4] = { 0, 1, 2, 3 }, gate[4] = { 0, 0, 0, 0 }, used = 0;
    TempelSlot vault, q; const bool room = tempel_vault(&vault);
    for (int i = 0; i < tp.nslot; i++) order[i] = i;
    if (!want.safe) b_mix(order, tp.nslot);
    /* far from each other: one deep below, one under the shrine, one in a chapel, one in the middle of the hall */
    if (tp.ncrypt > 1 && (tp.nseal < 3 || size == 2 || want.monsters == 2 || b_pct(75))) place[0] = IN_DEEP; else if (room && b_pct(60)) place[0] = IN_VAULT;
    if (tp.nseal > 1 && b_pct(50)) { const int t = place[0]; place[0] = place[1]; place[1] = t; }
    if (tp.nseal > 2 && b_pct(50) && (size || tp.crypt[0].plan != TK_RING)) place[2] = IN_HALL;       /* in a small hall it would stand in the way */
    /* the third and the fourth seal close a wing instead of the shrine: whoever wants to the first one or the second one has to break it before. Those wings are drawn first */
    if (tp.nseal > 2) { const int a = place[0] != IN_DEEP ? 0 : 1; gate[a] = 2; if (tp.nseal > 3) gate[1 - a] = 3; turn[0] = a; turn[1] = 1 - a; }
    bool grave = false;
    for (int k = 0; k < tp.nseal; k++) {
        const int s = turn[k]; const TempelCrypt *c = &tp.crypt[0];
        if (place[s] == IN_VAULT) { tempel_sealwing(&vault, s, gate[s]); grave = true; }
        else if (place[s] != IN_HALL) { if (!tempel_take(place[s] == IN_DEEP ? tp.ncrypt - 1 : 0, order, &used, &q)) FAIL("zu wenige Kapellen"); tempel_sealwing(&q, s, gate[s]); }
        else {                                                      /* the key on a bier, or a button in a pillar */
            tempel_enter(c);
            if (tp.what[s] == LK_KEY) b_key(tp.seal[s], c->hx, c->hy, c->hz);
            else if (c->plan == TK_CROSS) b_button(tp.seal[s], c->hx, c->hy + 1, c->hz);
            else { b_fill(c->hx, c->hy, c->hx, c->hy, c->hz, c->hz); b_button(tp.seal[s], c->hx, c->hy, c->hz); }
            b_end();
        }
    }
    if (!grave && room && size) { b_beat("Kapellen", 2, 2); tempel_begin(&vault); tempel_open(&vault, tp.crypt[0].z, SG_MONSTER, 0); tempel_chapel(&vault, tp.crypt[0].z, TR_NEST, 0); tempel_leave(); }
    /* the other chapels: supplies, weapons, nests, a place to rest */
    b_beat("Kapellen", 2, 2);
    if (!want.safe) b_mix(role, 8);
    if (!tp.peace) for (int k = 1; k < 8; k++) if (role[k] == TR_PEACE) { role[k] = role[0]; role[0] = TR_PEACE; }
    int lo, hi; b_range(&lo, &hi);
    for (int k = 0; used < tp.nslot && (k < 2 - tp.tight || b_cells() < (size == 2 ? hi : lo + (hi - lo) / 4)); used++, k++) {
        for (int a = used, found = 0; a < tp.nslot && !found; a++) for (int b = 0; b < used; b++) if (tempel_partner(order[a]) == order[b]) { const int t = order[a]; order[a] = order[used]; order[used] = t; found = 1; break; }      /* across from one that is there already */
        const TempelSlot *s = &tp.slot[order[used]]; const int c = role[k & 7], z = tp.crypt[s->crypt].z;
        tempel_begin(s);
        tempel_open(s, z, c == TR_NEST && s->w >= 5 ? SG_MONSTER : SG_NONE, 0);
        if (c != TR_PEACE && s->w >= 3 && s->h >= 3 && b_pct(b_narrow() < 35 - tp.lean ? 90 : b_narrow() < 38 - tp.lean ? 60 : b_narrow() < 42 - 2 * tp.lean ? 15 : 0)) tempel_thin(s, z); else tempel_chapel(s, z, c, 0);
        tempel_leave();
    }
    return true;
}
/* ---------------------------------------------------------------- what is still missing, in the coordinates of the whole map */
static bool tempel_hidden(void)                                     /* a hidden chamber; a stone on a plate or a button far away opens it */
{
    const bool lane = !tp.lane; const int z = tp.crypt[0].z; Spot s;
    if (!b_spot(1, 1, 21, 21, z, 1, lane ? 4 : 1, &s)) FAIL("kein Platz fuer den verborgenen Schalter");
    const int dx = DX[s.d], dy = DY[s.d], n = lane ? 4 : 1;
    b_way(s.x, s.y, s.x + n * dx, s.y + n * dy, z, R_PLATE);
    for (int k = 0; k <= n; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    Spot c;
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) { if (lane) FAIL("kein Platz fuer ein Kistenraetsel"); return true; }
    const int o = b_spotsite(&c); const TempelSlot q = { 0, 0, 0, 3, 2, 0, false, o };
    tp.seal[4] = b_lock(LK_WALL, o, 2, z, 0); b_extra(tp.seal[4]); tempel_chapel(&q, z, TR_ARMS, 0);
    b_end();
    if (lane) { b_crates(tp.seal[4], s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); tp.lane = true; }
    else b_button(tp.seal[4], s.x + 2 * dx, s.y + 2 * dy, z);
    return true;
}
static bool tempel_annex(void)                                      /* rooms nobody needs, at the forecourt and beside the hall: in the base, in the rock, in the walls. Every temple has them somewhere else */
{
    static const int W[12] = { 7, 3, 5, 4, 5, 3, 6, 4, 3, 5, 3, 2 }, H[12] = { 3, 6, 4, 5, 3, 4, 2, 4, 3, 2, 2, 3 };
    int n = 1 + want.size + b_rn(3) + (tp.form == TF_MIDDLE || tp.form == TF_CLIFF) + (tp.form == TF_MIDDLE || tp.upper) + tp.lean, lo, hi; b_range(&lo, &hi);
    const int sure = tp.form == TF_MIDDLE || tp.form == TF_CLIFF || tp.form == TF_SUMMIT || tp.form == TF_COLUMNS ? 2 - !want.size : 1;      /* those look most alike without them */
    if (tp.tight) n = 1;
    b_beat("Tempelhalle", 1, 1);
    for (int k = 0; k < n; k++) {
        const int z = !tp.flat && tp.form != TF_MIDDLE && tp.form != TF_SUMMIT && (tp.form != TF_CLIFF || tp.upper) && b_pct(35) ? tp.zc : GROUND, first = tp.lean ? b_rn(4) : tp.tight ? 7 + b_rn(4) : b_rn(8), thin = !tp.lean && (b_pct(50) || b_narrow() < 33); const bool twin = b_pct(want.size ? 35 : 65); Spot s; bool ok = false;
        if (b_cells() > lo + (hi - lo) / (want.size ? 2 : 3) && k >= sure) break;
        b_sym(twin ? SYM_X : SYM_NONE);
        for (int f = first; f < 12 && !ok; f++) {
            if (!b_spot(1, 1, 21, 20, z, W[f], H[f], &s)) continue;
            const TempelSlot q = { 0, 0, 0, W[f], H[f], 0, false, b_spotsite(&s) };
            b_arch(q.o, q.h, z, 0);
            if (thin && W[f] > 2) tempel_thin(&q, z); else tempel_chapel(&q, z, k & 1 ? TR_NEST : TR_STORE, 0);
            b_end(); ok = true;
        }
        b_sym(SYM_NONE);
    }
    return true;
}
static bool tempel_fill(void)                                       /* side chambers in pairs, the largest first, until the map has its size; passages where there are too few of them */
{
    static const int W[10] = { 7, 6, 5, 5, 4, 3, 3, 3, 2, 2 }, H[10] = { 5, 4, 5, 3, 3, 4, 3, 2, 3, 2 }, TW[10] = { 3, 3, 5, 4, 3, 4, 3, 1, 1, 1 }, TH[10] = { 6, 5, 4, 4, 4, 3, 3, 4, 3, 2 };
    const int nz = tp.ncrypt + (b_pct(50) || want.size == 2);       /* also in the base of the temple and in the rock beside the forecourt */
    int lo, hi, no = 0; unsigned gone[2][4][2] = { 0 }; b_range(&lo, &hi);        /* gone: shapes that found no place any more */
    const int goal = lo + (hi - lo) * (15 + b_rn(35)) / 100;
    b_beat("Kapellen", 2, 2);
    for (int k = 0; k < 120 && no < 4 * nz && (b_cells() < goal || (b_narrow() < (tp.ncrypt > 1 ? 36 : 39) && b_cells() < hi - 60) || (b_narrow() > 43 && b_cells() < hi - 45)); k++) {
        const int c = k % nz, z = c < tp.ncrypt ? tp.crypt[c].z : GROUND, thin = b_narrow() < (no < nz ? b_cells() > lo + 10 ? 37 : 37 - tp.lean : 42) + 3 * (tp.ncrypt < 2), first = tp.lean ? 0 : b_rn(thin ? 2 : 4); bool ok = false; Spot s;
        if (no < nz) b_sym(c < tp.ncrypt && tp.crypt[c].turn & 1 ? SYM_Y : SYM_X);     /* first in pairs, then single ones */
        for (int f = first; f < 10 && !ok; f++) {
            const int w = thin ? TW[f] : W[f], h = thin ? TH[f] : H[f];
            unsigned *g = &gone[no < nz][c][thin]; if (*g >> f & 1) continue;
            if (!b_spot(1, 1, 21, 21, z, w, h, &s)) { *g |= 1u << f; continue; }
            const int role = k & 1 ? TR_NEST : b_pct(50) ? TR_STORE : TR_PEACE; const TempelSlot q = { 0, 0, 0, w, h, 0, false, b_spotsite(&s) };
            b_arch(q.o, q.h, z, 0);
            if (w == 1) { b_use(b_way(0, h - 1, 0, 0, z, R_PLATE), T_CELLS); tempel_gift(0, 0, z, true); }        /* a grave for one */
            else if (thin) tempel_thin(&q, z); else tempel_chapel(&q, z, role, 0);
            b_end(); ok = true;
        }
        b_sym(SYM_NONE);
        no = ok ? 0 : no + 1;
    }
    return true;
}
static bool tempel_build(void)
{
    static const int PAIR[4][2] = { { 4, 6 }, { 4, 3 }, { 4, 7 }, { 18, 6 } };         /* skeletons or bats, and what else guards graves */
    tempel_plan();
    if (want.env == 1) { const int p = b_rn(4); b_family(PAIR[p][0], PAIR[p][1]); }
    tempel_valley();
    tempel_house();
    tempel_shrine();
    if (!tempel_descents()) return false;
    tempel_court();
    for (int k = 0; k < tp.ncrypt; k++) if (!tempel_crypt(k)) return false;
    if (!want.safe && !tempel_annex()) return false;
    if (!tempel_wings()) return false;
    for (int k = 1; k < tp.ncrypt; k++) if (!tempel_ways(k)) return false;
    if (want.puzzles && !tempel_hidden()) return false;
    if (!tempel_fill()) return false;
    b_niches(7, SG_NONE);                                           /* no passage without a rhythm */
    b_start(10, tp.sy, 12, tp.sy + 1, tp.terrace ? GROUND + 1 : GROUND, 0);
    return b_ok();
}
