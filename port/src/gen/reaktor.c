/* The reactor: a power station round a core of pipes that runs through all its floors. Built like tempel.c: first the plan (every choice of the dice, in one struct), then one
 * function for every part, at the end reaktor_build(), which reads like the mission. The axis of the whole place is x = 11, the way in is from the south, the core stands at 11, k.
 *
 * THE MISSION   one arrives before the station and sees the core or its chimneys and the sluice of the exit, closed; the hall of the core is quiet (one egg), beside it the control room, where
 *               nobody waits but supplies do; two ways lead down; on every floor one comes back to the core, which is how one knows where one is: glowing rings (containment) close its shaft
 *               between the floors; round it lie the wings: cells, cooling basins, pumps, turbines, stores with crates; what opens the sluice is done in wings far from each other, the
 *               last of them deepest down or in the heart of the core itself; every one changes something at the sluice; the guards of the hall wake up when somebody steps before it.
 * WHAT CHANGES  the station (a front in a walled yard, a block on an open platform, a pit under the sky with the core in its middle), the core (one bundle, two with a walk between
 *               them, a ring with a hollow heart), the forecourt, where the exit lies (beside the hall, behind the core, in the yard, on the roof, across a bridge), gallery, roof and
 *               terraces, the plans of up to three floors and their order, which wing has which machines and which of them holds what. */

enum { REAKTOR_FRONT, REAKTOR_ISLAND, REAKTOR_PIT };                                    /* forms of the station */
enum { REAKTOR_ONE, REAKTOR_TWIN, REAKTOR_RING };                                       /* forms of the core */
enum { REAKTOR_SIDE, REAKTOR_AXIS, REAKTOR_YARD, REAKTOR_ROOF, REAKTOR_BRIDGE };        /* where the sluice of the exit is */
enum { REAKTOR_PIPES, REAKTOR_GLASS, REAKTOR_PORCH, REAKTOR_RIBS };                     /* what is beside the way in */
enum { REAKTOR_TOWERS, REAKTOR_BASINS, REAKTOR_RACKS, REAKTOR_TANKS, REAKTOR_CARGO };   /* forecourts */
enum { REAKTOR_MRING, REAKTOR_MHALL, REAKTOR_MCROSS, REAKTOR_MHALLS, REAKTOR_MCELLS, REAKTOR_MPIT };        /* plans of a floor */
enum { REAKTOR_LAB, REAKTOR_POOL, REAKTOR_PUMPS, REAKTOR_TURBINE, REAKTOR_CRATES, REAKTOR_CELLS, REAKTOR_LOOP };       /* what a wing is */
enum { REAKTOR_SEAL, REAKTOR_STORE, REAKTOR_ARMS, REAKTOR_NEST, REAKTOR_PEACE };        /* what it is for */
typedef struct { int plan, z, zf, h, g; bool isle; } ReaktorFloor;                                 /* the level of its passages, the level on which the core stands, how high the room round the core is, how wide the gallery there;
                                                                                         * isle: the walk lies round the core, not along the walls */
typedef struct { int floor, x, y, w, h, turn, o, pair, kind; bool mirror, used; } ReaktorSlot;     /* room for a wing: w cells across, h deep; o: the column of the opening; pair: the one across, -1 = none */
static struct {
    int form, core, court, exit, face; bool side, pair;     /* face: what is beside the portal; side: the sluice lies in the east; pair: two portals instead of one */
    int a, b, bw;                   /* half the width and depth of the core; half the width of the block on the platform */
    int hw, hd, k, h0, h1;          /* half the width and depth of its hall or of the pit; its rows */
    int quiet;                      /* the side of the control room */
    int f, yw, y0, y1, r0, rw;      /* row of the front; half the width of the yard and its rows; the pit: first row and width of the rim */
    bool crest, notch;              /* the front rises over the portal; the far corners of the pit are filled up */
    bool gal, deck, well, terrace, bridge, bare, moat, leak; int pond;  /* a gallery in the hall; a walk on the roof; the core stands one level lower; a step in the pit; a bridge over it; no wall round the platform; quarters of water in the yard; moat: the core stands in a basin on the lowest floor */
    int nfl; ReaktorFloor fl[3];
    int slim;                       /* so many rows of the yard are a narrow gate through which one arrives */
    int most;                       /* so many levels at most */
    int nseal, nin, seal[4], what[4], gate[3];              /* the locks; nin of them in the sluice; gate[s]: the seal that closes the wing where s is broken, -1 = none */
    int nslot; ReaktorSlot slot[48];
    int back;                       /* the cell before the sluice, where the teleporters lead */
    int kinds[6], nkind;            /* the order in which kinds of wings are taken */
    bool lane, peace, heart;        /* a crate has been pushed for a seal; there is a place to rest; a seal is broken inside the core */
} reaktor_p;

static int reaktor_z(int f) { return f < 0 ? GROUND : reaktor_p.fl[f].z; }              /* floor -1 is the ground */

/* ---------------------------------------------------------------- the plan */
static void reaktor_rows(void)                                      /* where everything lies between north and south */
{
    static const int HW[2][3] = { { 4, 5, 4 }, { 5, 6, 5 } }, HD[2][3] = { { 3, 3, 4 }, { 4, 4, 5 } }, PW[2][3] = { { 4, 5, 5 }, { 6, 6, 6 } }, PD[2][3] = { { 4, 4, 5 }, { 5, 5, 6 } };
    const int big = want.size > 0, c = reaktor_p.core, two = reaktor_p.nin == 2;
    reaktor_p.a = c == REAKTOR_ONE ? 1 : c == REAKTOR_TWIN ? 3 : 2; reaktor_p.b = c == REAKTOR_RING ? 2 : 1;
    const int least = reaktor_p.b + 5;                              /* the passages round the core below need so many rows to the north */
    if (reaktor_p.form == REAKTOR_PIT) {
        reaktor_p.hw = PW[big][c]; reaktor_p.hd = PD[big][c]; reaktor_p.rw = 1;
        reaktor_p.r0 = reaktor_p.exit == REAKTOR_SIDE ? 2 : reaktor_p.exit == REAKTOR_BRIDGE ? 3 : 3 + 2 * two;
        reaktor_p.h0 = reaktor_p.r0 + reaktor_p.rw; reaktor_p.y1 = 21;
    } else {
        reaktor_p.hw = HW[big && reaktor_p.form == REAKTOR_FRONT][c]; reaktor_p.hd = HD[big][c];
        if (reaktor_p.form == REAKTOR_FRONT) reaktor_p.h0 = reaktor_p.exit == REAKTOR_AXIS ? 3 + 2 * two : 2 + (want.safe ? 0 : b_rn(2));
        else reaktor_p.h0 = 13 - 2 * reaktor_p.hd;
        reaktor_p.y1 = reaktor_p.form == REAKTOR_FRONT ? 20 : 21;
    }
    if (reaktor_p.h0 + reaktor_p.hd < least) reaktor_p.h0 = least - reaktor_p.hd;
    reaktor_p.k = reaktor_p.h0 + reaktor_p.hd; reaktor_p.h1 = reaktor_p.k + reaktor_p.hd;
    reaktor_p.f = reaktor_p.h1 + 1; if (reaktor_p.form == REAKTOR_FRONT && reaktor_p.f < 13 && !want.safe) reaktor_p.f += b_rn(2);
    reaktor_p.y0 = reaktor_p.f + 1; if (reaktor_p.form != REAKTOR_PIT && reaktor_p.y1 > reaktor_p.y0 + 6) reaktor_p.y1 = reaktor_p.y0 + 6;
    if (reaktor_p.form == REAKTOR_FRONT) { reaktor_p.yw = b_by(6, 8, 9, want.size); if (reaktor_p.yw < reaktor_p.hw + 2) reaktor_p.yw = reaktor_p.hw + 2; }
    if (reaktor_p.form == REAKTOR_ISLAND) { reaktor_p.bw = big ? 9 : reaktor_p.hw + 2; reaktor_p.yw = reaktor_p.bw + 1; reaktor_p.bare = big; }
}
static int reaktor_used(void)                                       /* how many levels the plan has up to now; the steps to the roof and the gallery share one, the basins and the step in the pit as well */
{
    return 1 + reaktor_p.nfl + reaktor_p.deck + (reaktor_p.gal || (reaktor_p.deck && reaktor_p.form == REAKTOR_FRONT)) + (reaktor_p.pond || reaktor_p.terrace) + reaktor_p.well + reaktor_p.moat;
}
static void reaktor_plan(void)
{
    memset(&reaktor_p, 0, sizeof reaktor_p);
    const int size = want.size, few = want.levels == 0, many = want.levels == 2, wet = want.water; const bool tight = !size && many, lean = many && size < 2;          /* lean: many levels, few cells */
    reaktor_p.nseal = b_by(1, 2, 3, want.puzzles); if (reaktor_p.nseal == 1 && size && b_pct(50)) reaktor_p.nseal = 2;
    reaktor_p.form = b_rn(3); reaktor_p.core = b_rn(3); reaktor_p.side = b_rn(2); reaktor_p.face = b_rn(4); reaktor_p.crest = b_pct(50); reaktor_p.notch = b_pct(50); reaktor_p.pair = b_pct(35); reaktor_p.quiet = b_rn(2);
    static const int EXITS[3][4] = { { REAKTOR_SIDE, REAKTOR_AXIS, REAKTOR_YARD, REAKTOR_ROOF }, { REAKTOR_SIDE, REAKTOR_YARD, REAKTOR_ROOF, REAKTOR_YARD }, { REAKTOR_AXIS, REAKTOR_SIDE, REAKTOR_BRIDGE, REAKTOR_AXIS } };
    reaktor_p.exit = EXITS[reaktor_p.form][b_rn(4)];
    if (want.safe) { reaktor_p.form = REAKTOR_FRONT; reaktor_p.core = REAKTOR_ONE; reaktor_p.exit = REAKTOR_SIDE; reaktor_p.nseal = 1; reaktor_p.pair = false; }
    if (few && reaktor_p.exit == REAKTOR_ROOF) reaktor_p.exit = REAKTOR_YARD;
    if (lean && reaktor_p.core == REAKTOR_TWIN) reaktor_p.core = b_rn(2) * REAKTOR_RING;
    if (tight && reaktor_p.form == REAKTOR_PIT) { reaktor_p.form = b_rn(2); reaktor_p.exit = EXITS[reaktor_p.form][b_rn(4)]; }
    if (tight && reaktor_p.form == REAKTOR_ISLAND) reaktor_p.core = REAKTOR_ONE;
    /* how many seals the sluice itself has; the others close wings */
    const bool front = reaktor_p.form == REAKTOR_FRONT, pit = reaktor_p.form == REAKTOR_PIT;
    const int room = (front && reaktor_p.exit != REAKTOR_ROOF && !(reaktor_p.exit == REAKTOR_AXIS && reaktor_p.core == REAKTOR_RING)) || (pit && reaktor_p.exit == REAKTOR_AXIS && reaktor_p.core != REAKTOR_RING) || reaktor_p.exit == REAKTOR_BRIDGE ? 2 : 1;
    reaktor_p.nin = reaktor_p.nseal < room ? reaktor_p.nseal : room; if (reaktor_p.nin == 2 && b_pct(35) && reaktor_p.exit != REAKTOR_BRIDGE) reaktor_p.nin = 1;
    if (reaktor_p.exit == REAKTOR_SIDE) reaktor_p.quiet = !reaktor_p.side;
    reaktor_rows();
    /* the levels: what there has to be, then more by dice until there are enough */
    const int least = b_by(3, 5, 7, want.levels), most = b_by(4, 6, size ? 9 : 8, want.levels); int more[6] = { 0, 1, 2, 3, 4, 5 }; bool sunk = false, sunk2 = false; reaktor_p.most = most;
    reaktor_p.nfl = pit ? (few ? 2 + (size == 2) : many || size == 2 ? 3 : 2 + b_rn(2)) : few ? size ? 1 + size : 1 + (reaktor_p.nseal > 2) : many || size == 2 ? 3 : 2;
    reaktor_p.leak = wet && few && size == 2;                     /* four levels at most, all of them needed for the size: no level is left for the water, so it stands on the lowest floor, up to the ankles or the knees */
    if (wet && few && !reaktor_p.leak && reaktor_p.nfl > 2) reaktor_p.nfl = 2;
    reaktor_p.deck = reaktor_p.exit == REAKTOR_ROOF; reaktor_p.moat = wet && !reaktor_p.leak;         /* water always has a level of its own: here, or in a sunk hall, which takes the place of the basin */
    if (!want.safe) b_mix(more, 6);
    if (lean) for (int k = 0; k < 5; k++) if (more[k] == 3) { more[k] = more[5]; more[5] = 3; }          /* a sunk hall takes most room */
    for (int k = 0; k < 6; k++) {
        const int used = reaktor_used() + sunk;
        if (used >= most || (used >= least && (lean || b_pct(50)))) continue;
        if (more[k] == 0 && !pit) reaktor_p.gal = true;
        if (more[k] == 1 && !pit && used + 2 <= most) reaktor_p.deck = true;
        if (more[k] == 2 && wet && (!pit || reaktor_p.hw + reaktor_p.rw > 5)) reaktor_p.pond = 2 + wet;
        if (more[k] == 3 && !(pit && few)) sunk = true;
        if (more[k] == 4 && pit && !reaktor_p.well) reaktor_p.terrace = true;
        if (more[k] == 5 && pit && size && !reaktor_p.terrace && reaktor_p.core != REAKTOR_TWIN) reaktor_p.well = true;
    }
    if (!reaktor_p.pond && size < 2 && !pit && reaktor_p.y1 > reaktor_p.y0 + 5 && (lean || b_pct(35))) reaktor_p.slim = reaktor_p.deck ? 2 : 3;
    if (reaktor_p.pond && reaktor_p.deck) {                         /* the basins need a longer yard */
        const int up = reaktor_p.y1 > 19 ? 2 : 0;
        if (up && (reaktor_p.h0 < 4 + (reaktor_p.exit == REAKTOR_AXIS ? 1 + 2 * (reaktor_p.nin == 2) : 0) || reaktor_p.k - 2 < reaktor_p.b + 5)) reaktor_p.pond = 0;
        else { reaktor_p.h0 -= up; reaktor_p.k -= up; reaktor_p.h1 -= up; reaktor_p.f -= up; reaktor_p.y0 -= up; reaktor_p.y1 += 2 - up; }
    }
    if (reaktor_used() + sunk < least) { if (!sunk) sunk = true; else sunk2 = true; }
    if (reaktor_used() + sunk + sunk2 < least) { if (!pit) reaktor_p.gal = true; else if (!reaktor_p.well) reaktor_p.terrace = true; }
    if (reaktor_p.deck) { reaktor_p.pair = reaktor_p.crest = false; if (reaktor_p.face == REAKTOR_RIBS) reaktor_p.face = REAKTOR_PIPES; }
    if (reaktor_p.terrace || !size || reaktor_p.exit == REAKTOR_BRIDGE) reaktor_p.notch = false;
    reaktor_p.bridge = pit && (reaktor_p.exit == REAKTOR_BRIDGE || b_pct(50));
    static const int DRYC[4] = { REAKTOR_TOWERS, REAKTOR_RACKS, REAKTOR_TANKS, REAKTOR_CARGO };
    reaktor_p.court = reaktor_p.pond ? REAKTOR_BASINS : DRYC[b_rn(4)];
    if (reaktor_p.court == REAKTOR_CARGO && reaktor_p.exit == REAKTOR_BRIDGE) reaktor_p.court = REAKTOR_TANKS;          /* three crates pushed into the pit replace the missing bridge: so there are none in the yard, and no store of them below */
    /* the floors: no plan twice, unless a second sunk hall is needed */
    const int thin = b_rn(3); int plan[5] = { REAKTOR_MRING, REAKTOR_MHALL, REAKTOR_MCROSS, REAKTOR_MHALLS, REAKTOR_MCELLS }, n = 0; if (!want.safe) b_mix(plan, 5);
    for (int i = 0; i < reaktor_p.nfl; i++) {
        ReaktorFloor *q = &reaktor_p.fl[i];
        if (pit && !i) { *q = (ReaktorFloor){ REAKTOR_MPIT, 8, 8 - reaktor_p.well, 3, 2, false }; continue; }
        while (n < 4 && ((tight && plan[n] == REAKTOR_MCELLS) || ((!size || (many && size == 1)) && plan[n] == REAKTOR_MHALLS))) n++;
        *q = (ReaktorFloor){ plan[n], 8 - 3 * i, 8 - 3 * i, 2, i == thin || !size ? 1 : 2, false }; n++;
    }
    /* a hall with four free pipes somewhere: the pit, the hall on the ground, or else a great hall */
    const bool tall = pit ? !reaktor_p.well && (size || !reaktor_p.terrace) : reaktor_p.core == REAKTOR_ONE ? !reaktor_p.gal || reaktor_p.hw > 4 : size && !reaktor_p.gal;
    if (!tall) {
        bool there = false; for (int i = 0; i < reaktor_p.nfl; i++) there |= reaktor_p.fl[i].plan == REAKTOR_MHALL;
        if (!there) reaktor_p.fl[pit + b_rn(reaktor_p.nfl - pit)].plan = REAKTOR_MHALL;
    }
    const int low = pit ? 1 : 0, last = reaktor_p.nfl - 1; int at_ = low + (last > low ? b_rn(last - low + 1) : 0);
    if (sunk && wet) { at_ = last; reaktor_p.moat = false; }
    if (sunk) {
        for (int i = low; i <= last; i++) if (reaktor_p.fl[i].plan == REAKTOR_MHALL && i != at_) reaktor_p.fl[i].plan = reaktor_p.fl[at_].plan;
        reaktor_p.fl[at_] = (ReaktorFloor){ REAKTOR_MHALL, 8 - 3 * at_, 7 - 3 * at_, 3, 2, b_pct(50) && (size || reaktor_p.core == REAKTOR_TWIN) };
    }
    if (sunk2) for (int i = low; i <= last; i++) if (reaktor_p.fl[i].zf == reaktor_p.fl[i].z) { reaktor_p.fl[i] = (ReaktorFloor){ REAKTOR_MHALLS, 8 - 3 * i, 8 - 3 * i, 2, 1, true }; break; }           /* isle: the two halls lie one level lower */
    if (reaktor_p.moat) reaktor_p.fl[last].g = 2;
    int kinds[6] = { REAKTOR_POOL, REAKTOR_PUMPS, REAKTOR_TURBINE, REAKTOR_CRATES, REAKTOR_CELLS, REAKTOR_LAB }; if (!want.safe) b_mix(kinds, 6);
    if (want.puzzles) { const int to = b_rn(2); for (int i = 0; i < 6; i++) if (kinds[i] == REAKTOR_CRATES) { kinds[i] = kinds[to]; kinds[to] = REAKTOR_CRATES; break; } }          /* puzzles are done with crates, so they lie about somewhere */
    for (int i = 0; i < 6; i++) if ((kinds[i] != REAKTOR_POOL || wet) && (kinds[i] != REAKTOR_CRATES || reaktor_p.exit != REAKTOR_BRIDGE)) reaktor_p.kinds[reaktor_p.nkind++] = kinds[i];
    /* the seals: those that are not in the sluice stand one behind the other */
    int kind[4] = { LK_FIELD, LK_WALL, LK_KEY, LK_SWITCH }; if (!want.safe) b_mix(kind, 4);
    for (int s = 0; s < 3; s++) { reaktor_p.what[s] = kind[s]; reaktor_p.gate[s] = -1; }
    for (int s = reaktor_p.nin; s < reaktor_p.nseal; s++) {         /* a force field only in the sluice */
        if (reaktor_p.what[s] == LK_FIELD) reaktor_p.what[s] = kind[3];
        reaktor_p.gate[s == reaktor_p.nin ? 0 : reaktor_p.nin == 2 ? 1 : s - 1] = s;
    }
    if (reaktor_p.exit == REAKTOR_ROOF && reaktor_p.what[0] != LK_WALL && reaktor_p.what[0] != LK_FIELD) for (int s = 1; s < 3; s++) if (reaktor_p.what[s] == LK_WALL) { reaktor_p.what[s] = reaktor_p.what[0]; reaktor_p.what[0] = LK_WALL; }
    if (reaktor_p.exit == REAKTOR_ROOF && reaktor_p.what[0] != LK_FIELD) reaktor_p.what[0] = LK_WALL;            /* a door needs rock below it, here is the hall */
    if (reaktor_p.exit == REAKTOR_BRIDGE) reaktor_p.what[0] = LK_FLOOR;
    else if (reaktor_p.nin == 2 && reaktor_p.what[0] != LK_FIELD) for (int s = 1; s < 3; s++) if (reaktor_p.what[s] == LK_FIELD || s == 2) { reaktor_p.what[s] = reaktor_p.what[0]; reaktor_p.what[0] = LK_FIELD; break; }       /* of two locks the outer one can be seen through */
}

/* ---------------------------------------------------------------- the core: after the rooms round it, because they would clear it away */
static void reaktor_core(void)
{
    const int k = reaktor_p.k, a = reaktor_p.a, b = reaktor_p.b, pit = reaktor_p.form == REAKTOR_PIT, last = reaktor_p.nfl - 1; int zf[4], h[4], n = 0;
    if (!pit) { zf[n] = GROUND; h[n++] = 2; }
    for (int i = 0; i <= last; i++) { zf[n] = reaktor_p.fl[i].zf; h[n++] = reaktor_p.fl[i].h; }
    const int zb = zf[n - 1], zt = pit ? 14 : 12, tall = zt - zb + 1;
    for (int y = k - b; y <= k + b; y++) for (int x = 11 - a; x <= 11 + a; x++) {
        const int dx = abs(x - 11), dy = abs(y - k); const bool gap = reaktor_p.core == REAKTOR_TWIN && dx < 2;
        if (gap) {                                                  /* what glows leaps from one bundle to the other above the heads of the people, in the hall and over the pit */
            if (!dy) { b_clear(x, y, x, y, 12, 12); b_put(x, y, 12, 1, P_FIELD); }
            continue;
        }
        b_clear(x, y, x, y, zb, zt);
        if (dy == 0 && (dx == 0 || reaktor_p.core == REAKTOR_TWIN)) b_put(x, y, zb, tall, P_FIELD);          /* what glows behind the pipes */
        else b_put(x, y, zb, tall, reaktor_p.core != REAKTOR_RING || dx == a || dy == b ? P_PIPE : P_FIELD);
    }
    /* the containment: a glowing ring closes the shaft round the core at every floor but the lowest */
    for (int i = 0; i + 1 < n; i++) for (int y = k - b - 1; y <= k + b + 1; y++) for (int x = 10 - a; x <= 12 + a; x++) {
        if (x != 10 - a && x != 12 + a && y != k - b - 1 && y != k + b + 1) continue;
        b_clear(x, y, x, y, zf[i + 1] + h[i + 1], zf[i]); b_put(x, y, zf[i] - 1, 1, P_FIELD); b_keep(x, y, zf[i]);
    }
    if (reaktor_p.core == REAKTOR_TWIN) for (int i = 0; i + 1 < n; i++) for (int x = 8; x <= 14; x++) for (int y = k - 1; y <= k + 1; y += 2) if (abs(x - 11) > 1)          /* one squeezes past two pipes, so nobody may drop between the floors there */
        { b_clear(x, y, x, y, zf[i + 1] + h[i + 1], zf[i] - 1); b_fill(x, y, x, y, zf[i + 1] + h[i + 1], zf[i] - 1); }
    if (!reaktor_p.moat) for (int x = 10 - a; x <= 12 + a; x++) { b_keep(x, k - b - 1, zb); b_keep(x, k + b + 1, zb); }
    if (!pit) {                                                     /* the chimneys above the roof, and what glows in the core shines out of them */
        const int from = reaktor_p.deck ? 16 : 15, top = 17 + (reaktor_p.core != REAKTOR_TWIN);
        for (int y = k - b; y <= k + b; y++) for (int x = 11 - a; x <= 11 + a; x++) {
            const int dx = abs(x - 11), dy = abs(y - k);
            if (reaktor_p.core == REAKTOR_TWIN ? dx < 2 || !dy : dx < a && dy < b) { if (reaktor_p.core == REAKTOR_TWIN ? dx > 1 : dx + dy == 0) b_put(x, y, from, 19 - from, P_FIELD); continue; }
            b_put(x, y, from, top - from + 1 - (reaktor_p.core == REAKTOR_ONE && dx && dy), P_PIPE);
        }
    }
}

static void reaktor_moat(void)                                      /* the core stands in a basin on the lowest floor; one walks round it and over two small bridges up to the pipes */
{
    const int f = reaktor_p.nfl - 1, z = reaktor_p.fl[f].z, a = reaktor_p.a, b = reaktor_p.b, k = reaktor_p.k, q = 2 + want.water;
    if (!reaktor_p.moat) return;
    b_beat("Abklingbecken", 0, 1);
    for (int side = 0; side < 2; side++) {
        b_site(0, 0, MW, MW, 0, side != 0);
        b_pool(10 - a, k - b - 1, 10, k - b - 1, z, q); b_pool(10 - a, k - b, 10 - a, k + b + 1, z, q);
        if (a > 1) { b_pool(11 - a, k + b + 1, 10, k + b + 1, z, q); b_poolsteps(11, k + b + 1, z, 1); } else b_poolsteps(10 - a, k + b + 2, z, 2);
        b_end();
    }
}

static void reaktor_label(int x, int y, int z, int d, int what)     /* one sign beside an opening, to the left */
{
    if (what != SG_NONE) b_sign(x + DX[(d + 3) & 3], y + DY[(d + 3) & 3], z, what);
}
static void reaktor_post(int x, int y, int z, int h)                /* a pipe from the floor to the ceiling, never on the ring round the core */
{
    const int m = reaktor_p.well && z > 6 ? 2 : 1;
    if (abs(x - 11) <= reaktor_p.a + m && abs(y - reaktor_p.k) <= reaktor_p.b + m) return;
    b_put(x, y, z, h, P_PIPE); for (int d = 0; d < 4; d++) if (b_open(x + DX[d], y + DY[d], z)) b_keep(x + DX[d], y + DY[d], z);           /* no stair may come up beside it */
}

/* ---------------------------------------------------------------- the station above the ground */
static void reaktor_dome(int x, int y0, int y1)                     /* what stands round the core on the roof: two steps; low where nobody walks on it, so that the chimneys are seen from the yard */
{
    const int z = reaktor_p.deck ? 14 : 13;
    b_sym(SYM_X);
    b_fill(x, y0, 11, y1, 13, z); b_fill(11 - reaktor_p.a - 1, reaktor_p.k - reaktor_p.b - 1, 11, reaktor_p.k + reaktor_p.b + 1, z + 1, z + 1);
    b_sym(SYM_NONE);
}
static void reaktor_hall(void)                                      /* the hall of the core on the ground */
{
    const int hw = reaktor_p.hw, h0 = reaktor_p.h0, h1 = reaktor_p.h1, k = reaktor_p.k, z = GROUND;
    b_beat("Reaktorhalle", 1, 1);
    const int r = b_room(11 - hw, h0, 11 + hw, h1, z, 2, R_PLATE);
    b_use(r, T_HALL); b_alone(r);
    b_sym(SYM_X);
    if (reaktor_p.gal) {                                            /* a gallery along the walls */
        b_floor(11 - hw, h0, 11, h0, z + 1); b_floor(11 - hw, h1, 11, h1, z + 1); b_floor(11 - hw, h0, 11 - hw, h1, z + 1);
        b_stairs(13 - hw, hw > reaktor_p.a + 3 ? k : h1 - 1, z, 3, 1);
        b_box(11, h0, z + 1, 0, 0);
    }
    const int px = reaktor_p.core == REAKTOR_RING ? 8 : 11 - hw + 1;
    reaktor_post(px, h0 + 1, z, 2); if (!reaktor_p.gal || hw > reaktor_p.a + 3) reaktor_post(px, h1 - 1, z, 2);
    b_sym(SYM_NONE);
}
static void reaktor_portal(int y, int thick)                        /* the way in through a wall whose outer face is row y */
{
    const int z = GROUND, hw = reaktor_p.hw, x = reaktor_p.pair ? 11 - hw + 1 : 11;
    b_sym(SYM_X);
    if (thick) b_way(x, y - 1, x, y - 1, z, R_PLATE);
    b_arch(x, y, z, 0); b_beside(x, y, z, 0, reaktor_p.pair ? SG_RAYS : reaktor_p.face == REAKTOR_GLASS ? SG_EYE : SG_FUSION);
    if (reaktor_p.pair) { for (int q = 9; q <= 11; q++) { b_clear(q, y - thick, q, y, z, z + 1); b_put(q, y - thick, z, 2, P_FIELD); } b_put(8, y + 1, z, 4, P_PIPE); }      /* one large window between two doors */
    else switch (reaktor_p.face) {
    case REAKTOR_GLASS:                                             /* the glow of the core falls into the yard */
        for (int q = 11 - hw + 1; q < 9; q++) { b_clear(q, y - thick, q, y, z, z + 1); b_put(q, y - thick, z, 2, P_FIELD); }
        break;
    case REAKTOR_PORCH: b_fill(9, y + 2, 9, y + 2, z, z); b_fill(9, y + 1, 9, y + 2, z + 1, z + 1); for (int q = 1; q < 3; q++) b_put(10, y + q, z + 1, 1, P_FIELD), b_put(11, y + q, z + 1, 1, P_FIELD); b_sign(9, y + 2, z, SG_WARN); break;       /* a roof of glass, the glow of the core goes through it */
    case REAKTOR_RIBS: for (int q = 9; q > 11 - hw - 1; q -= 2) b_fill(q, y + 1, q, y + 1, z, 12); b_sign(9, y + 1, z, SG_WARN); b_put(8, y + 1, z, 4, P_PIPE); break;
    default: b_put(9, y + 1, z, 4, P_PIPE); b_put(11 - hw, y + 1, z, 4, P_PIPE);
    }
    if (!reaktor_p.pair) for (int q = 10; q > (reaktor_p.face == REAKTOR_GLASS ? 8 : 11 - hw); q -= reaktor_p.face == REAKTOR_RIBS ? 2 : 1) { b_clear(q, y - thick, q, y, z + 1, z + 1); b_put(q, y - thick, z + 1, 1, P_FIELD); }          /* a band of windows above */
    if (reaktor_p.crest) { b_fill(9, y - 1, 11, y, 14, 15); b_put(9, y, 16, 2, P_PIPE); }
    b_sym(SYM_NONE);
}
static void reaktor_frame(int x, int y, int z, int d)               /* pipes in the wall to the left and right of a gate */
{
    const int e = (d + 1) & 3;
    for (int side = -2; side < 3; side += 4) {
        const int X = x + side * DX[e], Y = y + side * DY[e], h = b_solid(X, Y, z + 2) ? 3 : 2; bool ok = b_solid(X + DX[d], Y + DY[d], z) && b_solid(X + side / 2 * DX[e], Y + side / 2 * DY[e], z);
        for (int l = 0; l < h; l++) ok = ok && b_solid(X, Y, z + l);
        if (ok) { b_clear(X, Y, X, Y, z, z + h - 1); b_put(X, Y, z, h, P_PIPE); }
    }
}
static void reaktor_front(void)                                     /* a front in a walled yard */
{
    const int hw = reaktor_p.hw, h0 = reaktor_p.h0, h1 = reaktor_p.h1, k = reaktor_p.k, b = reaktor_p.b, f = reaktor_p.f, yw = reaktor_p.yw, y0 = reaktor_p.y0, y1 = reaktor_p.y1;
    b_fill(1, 1, 21, 21, GROUND, 13); if (!reaktor_p.deck && !reaktor_p.crest) { b_sym(SYM_X); b_clear(11 - hw - 1, h1 + 1, 11, f, 13, 13); b_sym(SYM_NONE); }
    b_beat("Ankunft", 0, 1);
    b_clear(11 - yw, y0, 11 + yw, y1, GROUND, 15);
    b_room(11 - yw, y0, 11 + yw, y1, GROUND, 1, R_SKY | R_PLATE);
    if (reaktor_p.slim) { b_sym(SYM_X); b_fill(11 - yw, y1 - reaktor_p.slim + 1, 8, y1, GROUND, 13); b_sym(SYM_NONE); }
    reaktor_hall();
    b_fill(11 - hw - 1, h0 - 1, 11 + hw + 1, reaktor_p.deck || reaktor_p.crest ? f : h1, 13, 13); reaktor_dome(11 - hw, h0, k + b + 2);
    if (reaktor_p.deck) {                                           /* broad steps to the left and right of the portal lead up to the roof */
        b_beat("Hof", 1, 2);
        const int d0 = k + b + 3;
        b_use(b_room(11 - hw, d0, 11 + hw, f, 13, 1, R_SKY | R_PLATE), T_HALL);
        b_sym(SYM_X); b_steps(11 - hw, f + 4, 11 - hw + 1, f + 4, GROUND, 0, 2); b_sym(SYM_NONE);
    }
    b_beat("Ankunft", 0, 1);
    reaktor_portal(f, f - h1 - 1);
}
static void reaktor_island(void)                                    /* a block on an open platform, with a walk all the way round it */
{
    const int hw = reaktor_p.hw, h0 = reaktor_p.h0, h1 = reaktor_p.h1, k = reaktor_p.k, b = reaktor_p.b, yw = reaktor_p.yw, bw = reaktor_p.bw, top = reaktor_p.deck ? 12 : 13;
    b_beat("Ankunft", 0, 1);
    if (!reaktor_p.bare) b_fill(1, 1, 21, 21, GROUND, 13);
    const int n0 = h0 - 2; if (reaktor_p.bare && n0 > 1) b_fill(1, 1, 21, n0 - 1, GROUND, 13);          /* the rock behind it */
    b_clear(11 - yw, n0, 11 + yw, reaktor_p.y1, GROUND, 15);
    b_room(11 - yw, n0, 11 + yw, reaktor_p.y1, GROUND, 1, R_SKY | R_PLATE);
    b_fill(11 - bw, h0 - 1, 11 + bw, h1 + 1, GROUND, top);
    if (reaktor_p.slim) { b_sym(SYM_X); b_fill(11 - yw, reaktor_p.y1 - reaktor_p.slim + 1, 8, reaktor_p.y1, GROUND, 13); b_sym(SYM_NONE); }
    reaktor_hall();
    b_sym(SYM_X); b_fill(11 - bw, h0 - 1, 11, h1 + 1, 13, top); b_sym(SYM_NONE);
    if (reaktor_p.deck) {
        b_beat("Hof", 1, 2);
        b_use(b_room(11 - bw, h0 - 1, 11 + bw, h1 + 1, 13, 1, R_SKY | R_PLATE), T_HALL);
        b_sym(SYM_X); b_stairs(12 - hw, h1 + 5, GROUND, 0, 2);
        if (bw > hw + 3) {                                          /* cooling machines, walks between them: two, one long one or three on each side */
            const int n = h1 - h0 + 1, roof = n >= 8 ? b_rn(3) : b_rn(2), xl = 12 - bw, xr = 10 - hw;
            for (int y = h0; y <= h1; y++) if (roof == 0 ? y != k : roof == 1 || (y != h0 + 2 && y != h1 - 2)) b_fill(xl, y, xr, y, 13, 13);
            if (roof == 0) b_sign(xr, k + 1, 13, SG_RAYS);
            if (roof == 1) for (int y = h0 + 1; y < h1; y += 2) b_put(xl + 1, y, 14, 1 + (y < k), P_PIPE);
            if (roof == 2) { b_put(xl + 1, h0, 14, 2, P_PIPE); b_put(xl + 1, h1, 14, 2, P_PIPE); b_put(xl + 1, k, 14, 1, P_FIELD); }
        }
        b_sym(SYM_NONE);
        reaktor_dome(11 - hw + 1, h0, reaktor_p.exit == REAKTOR_ROOF ? k + b + 2 : h1);
    } else reaktor_dome(11 - hw + 1, k - b - 2, k + b + 2);
    b_beat("Ankunft", 0, 1);
    reaktor_portal(h1 + 1, 0);
    b_arch(11, h0 - 1, GROUND, 0);                                  /* and out again at the back: nobody has to walk all the way round the block */
}
static void reaktor_pit(void)                                       /* a pit under the open sky, the core stands free in its middle, people come round it on the rim */
{
    const int pw = reaktor_p.hw, p0 = reaktor_p.h0, p1 = reaktor_p.h1, k = reaktor_p.k, a = reaktor_p.a, b = reaktor_p.b, x0 = 11 - pw, rw = reaktor_p.rw, r0 = reaktor_p.r0, z = GROUND;
    b_fill(1, 1, 21, 21, GROUND, 13);
    b_beat("Ankunft", 0, 1);
    const bool cut = reaktor_p.exit == REAKTOR_BRIDGE;              /* then no way leads round to the far side */
    const int n = cut ? p0 + 1 : r0;
    b_clear(x0 - rw, n, 22 - x0 + rw, 21, z, 15); b_clear(x0, r0, 22 - x0, 21, z, 15);
    b_room(x0 - rw, n, 22 - x0 + rw, 21, z, 1, R_SKY | R_PLATE);
    b_beat("Grube", 2, 1);
    const int r = b_room(x0, p0, 22 - x0, p1, 8, 3, R_SKY | R_PLATE);
    b_clear(x0, p0, 22 - x0, p1, z, 15);
    b_use(r, T_HALL);
    b_sym(SYM_X);
    if (reaktor_p.terrace) {                                        /* one step on the way down, along three sides */
        b_fill(x0, p0, x0, p1, 8, 9); b_fill(x0, p0, 11, p0, 8, 9);
        b_use(b_room(x0, p0, x0, p1, 10, 1, R_SKY | R_PLATE), T_HALL); b_room(x0 + 1, p0, 11, p0, 10, 1, R_SKY | R_PLATE | R_ADD);
        b_stairs(x0, p1 - 1, 10, 2, 1);
        b_stairs(x0 + 1, k + 5 < p1 ? k + 5 : p1 - 1, 8, 0, 2);
    } else { b_stairs(x0, p1 - 5, 8, 2, 3); if (reaktor_p.notch) { b_fill(x0, p0, x0 + 1, p0 + 1, 8, 10); b_floor(x0, p0, x0 + 1, p0 + 1, z); b_put(x0 + 1, p0 + 1, z, 3, P_PIPE); } }
    if (want.size || !reaktor_p.terrace) {                          /* pipes as high as the pit */
        const int e = x0 > 6 ? 9 : 8, in = pw > 5 ? 2 : 1;
        reaktor_post(e, p0 + in, 8, cut ? 2 : 5); reaktor_post(e, p1 - in, 8, 5);          /* no pillar to step on beside the missing bridge */
    }
    b_sym(SYM_NONE);
    if (reaktor_p.well) { b_use(b_room(9 - a, k - b - 2, 13 + a, k + b + 2, 7, 1, R_SKY | R_PLATE), T_HALL); b_clear(9 - a, k - b - 2, 13 + a, k + b + 2, 8, 8); b_stairs(11, k + b + 2, 7, 2, 1); b_stairs(11, k - b - 2, 7, 0, 1); }
}

/* ---------------------------------------------------------------- the sluice: exit and seals; whoever steps before it wakes the guards */
static void reaktor_gate(int s, int x, int y, int z, int d, int sign)
{
    reaktor_p.seal[s] = b_lock(reaktor_p.what[s], x, y, z, d); b_beside(x, y, z, d, sign);
}
static void reaktor_sluice(void)
{
    const int hw = reaktor_p.hw, k = reaktor_p.k, two = reaktor_p.nin == 2, pit = reaktor_p.form == REAKTOR_PIT; int x = 0, y = 0, z = GROUND, d = 3;
    b_site(0, 0, MW, MW, 0, reaktor_p.side);
    switch (reaktor_p.exit) {
    case REAKTOR_SIDE:
        x = pit ? 11 - hw - reaktor_p.rw - 1 : 11 - hw - 1; y = pit ? reaktor_p.h1 : reaktor_p.gal && hw <= reaktor_p.a + 3 ? k : reaktor_p.h1 - 2;          /* not behind the stairs to the gallery */
        break;
    case REAKTOR_AXIS: x = 11; y = (pit ? reaktor_p.r0 : reaktor_p.h0) - 1; d = 0; break;
    case REAKTOR_YARD:
        if (reaktor_p.form == REAKTOR_FRONT) { x = 11 - hw - 2; y = reaktor_p.f; d = 0; }
        else { x = 11 - reaktor_p.yw + 2; y = 18; b_fill(x - 2, y - 1, x, y + 1, GROUND, 13); }        /* a gatehouse of its own */
        break;
    case REAKTOR_ROOF: x = 11; y = k + reaktor_p.b + 2; z = 13; d = 0; b_way(11, y - 1, 11, y, z, R_PLATE); break;       /* the hall is below */
    default: x = 11; y = reaktor_p.r0 - 1; d = 0; break;
    }
    const int dx = DX[d], dy = DY[d], bridge = reaktor_p.exit == REAKTOR_BRIDGE; const bool locked = !bridge || two;
    if (two && !bridge) {
        b_exit(x + 3 * dx, y + 3 * dy, z, (d + 2) & 3);
        b_way(x + dx, y + dy, x + dx, y + dy, z, R_PLATE);
        reaktor_gate(1, x + 2 * dx, y + 2 * dy, z, d, SG_NONE);
        reaktor_gate(0, x, y, z, d, SG_EXIT);
    } else {
        b_exit(x + (locked ? dx : 0), y + (locked ? dy : 0), z, (d + 2) & 3);
        if (locked) reaktor_gate(bridge ? 1 : 0, x, y, z, d, SG_EXIT);
    }
    reaktor_frame(x, y, z, d);
    reaktor_p.back = bridge ? -1 : b_abs(x - 2 * dx, y - 2 * dy, z);
    b_end();
    if (bridge) reaktor_p.back = b_abs(11, reaktor_p.h1 + 2, GROUND);
    if (!pit && z == GROUND && reaktor_p.exit != REAKTOR_YARD) {    /* the guards of the hall: they stand in its far corners and sleep */
        const int q = reaktor_p.exit == REAKTOR_AXIS ? reaktor_p.h1 : reaktor_p.h0;
        b_sym(SYM_X); const int g = b_lock(LK_EGG, 11 - hw + 1, q, z, 0); b_sym(SYM_NONE);
        b_site(0, 0, MW, MW, 0, reaktor_p.side); b_plate(g, x - dx, y - dy, z); b_end();
    }
}
static void reaktor_brink(void)                                     /* what one sees between the arrival and the pit */
{
    const int y = reaktor_p.h1 + 1, x0 = 11 - reaktor_p.hw, z = GROUND;
    b_beat("Ankunft", 0, 1);
    b_sym(SYM_X);
    if (y <= 16 && (reaktor_p.face == REAKTOR_PORCH || reaktor_p.face == REAKTOR_RIBS)) {                  /* a gate that frames the core */
        b_fill(9, y + 1, 9, y + 1, z, z + 2); b_fill(9, y + 1, 11, y + 1, z + 2, z + 2); b_sign(9, y + 1, z, reaktor_p.face == REAKTOR_PORCH ? SG_FUSION : SG_RAYS);
        if (reaktor_p.crest) b_put(9, y + 1, z + 3, 2, P_PIPE);
    } else b_put(9, y, z, reaktor_p.crest ? 4 : 2, P_PIPE);
    if (reaktor_p.face == REAKTOR_GLASS || reaktor_p.face == REAKTOR_PORCH) for (int x = x0 + 1; x < 9; x++) b_put(x, y, z, 1, P_FIELD);          /* glass along the edge */
    b_sym(SYM_NONE);
}
static void reaktor_span(void)                                      /* the bridge over the pit and the platform round the core */
{
    const int k = reaktor_p.k, a = reaktor_p.a, b = reaktor_p.b, p0 = reaktor_p.h0, p1 = reaktor_p.h1, z = GROUND;
    if (!reaktor_p.bridge) return;
    b_sym(SYM_X);
    b_floor(10 - a, k - b - 1, 11, k - b - 1, z); b_floor(10 - a, k + b + 1, 11, k + b + 1, z); b_floor(10 - a, k - b, 10 - a, k + b, z);
    b_floor(reaktor_p.exit == REAKTOR_BRIDGE ? 10 : 11, k + b + 2, 11, p1, z);
    for (int y = k + b + 2; y <= p1; y++) for (int x = 10; x <= 11; x++) b_keep(x, y, z);
    b_sym(SYM_NONE);
    if (reaktor_p.exit == REAKTOR_BRIDGE) { b_floor(11, p0, 11, k - b - 2, z); reaktor_p.seal[0] = b_lock(LK_FLOOR, 11, k - b - 2, z, 0); b_beside(11, k - b - 2, z, 0, SG_NONE); }
    else b_floor(11, p0, 11, k - b - 2, z);
}
/* the forecourt */
static void reaktor_tower(int x, int y, bool door)                  /* a cooling tower on 5 x 5 cells with a small store in it */
{
    b_fill(x, y, x + 4, y + 4, GROUND, 12); b_clear(x, y, x, y, GROUND, 12); b_clear(x + 4, y, x + 4, y, GROUND, 12); b_clear(x, y + 4, x, y + 4, GROUND, 12); b_clear(x + 4, y + 4, x + 4, y + 4, GROUND, 12);
    b_fill(x + 1, y + 1, x + 3, y + 3, 13, 14); b_fill(x + 1, y, x + 3, y + 4, 15, 15); b_fill(x, y + 1, x + 4, y + 3, 15, 15);
    b_put(x + 2, y + 2, 16, 1, P_FIELD);
    if (door) { b_use(b_room(x + 1, y + 1, x + 3, y + 3, GROUND, 1, R_PLATE), T_STORE); b_arch(x + 4, y + 2, GROUND, 3);  }
}
static void reaktor_court(void)
{
    const int island = reaktor_p.form == REAKTOR_ISLAND, pit = reaktor_p.form == REAKTOR_PIT, x0 = 11 - (pit ? reaktor_p.hw + reaktor_p.rw : reaktor_p.yw), y0 = (pit ? reaktor_p.h1 + 2 : reaktor_p.y0) + (reaktor_p.deck ? 4 : 1), y1 = reaktor_p.y1 - reaktor_p.slim, deep = y1 - y0 + 1, w = 8 - x0 + 1; int c = reaktor_p.court;
    if (deep < 3) return;
    b_beat("Hof", 1, 2);
    const bool gate = reaktor_p.exit == REAKTOR_YARD && island;     /* the gatehouse stands on one side */
    for (int side = 0; side < 2; side++) {
        if (gate && side == (int)reaktor_p.side) continue;
        b_site(0, 0, MW, MW, 0, side != 0);
        for (int y = y0; y < y1 - 2; y++) b_keep(9, y, GROUND);
        if (c == REAKTOR_TOWERS && (w < 6 || deep < 5)) c = REAKTOR_TANKS;
        switch (c) {
        case REAKTOR_TOWERS: reaktor_tower(x0 + (w > 6), y1 - 4, true); break;
        case REAKTOR_BASINS: {
            const int top = deep > 5 ? y0 + 1 : y0, x1 = w > 6 ? 7 : 8 - (w > 5);
            b_use(b_pool(x0 + 1, top, x1, y1 - 1, GROUND, reaktor_p.pond), T_POOL); b_poolsteps(x1 + 1, y1 - 1, GROUND, 1);
            for (int x = x0 + 1; x <= x1; x += 2) b_put(x, top - 1, GROUND, 2, P_PIPE);
            break; }
        case REAKTOR_RACKS:                                         /* pipelines under a roof */
            for (int y = y0; y <= y1; y += 2) for (int x = x0 + 1; x <= 8; x += 3) b_put(x, y, GROUND, 1, P_PIPE);
            b_fill(x0 + 1, y0, 7, y1, GROUND + 1, GROUND + 1);
            b_box(x0, y1, GROUND, 0, 0);
            break;
        case REAKTOR_TANKS:                                         /* round tanks */
            for (int y = y0 + 1; y + 1 <= y1; y += 4) for (int x = x0 + 2; x + 1 <= 8; x += 4) { b_fill(x, y, x + 1, y + 1, GROUND, 12); if (y == y0 + 1 && x == x0 + 2) b_sign(x + 1, y + 1, GROUND, SG_WARN); b_put(x, y, 13, 2, P_PIPE); }
            break;
        default:                                                    /* freight: crates one can push */
            for (int y = y0; y <= y1; y += 3) for (int x = x0 + 1; x <= 7; x += 3) if (s_ncrate < 12 && b_open(x, y, GROUND)) { b_crate(x, y, GROUND); }
            break;
        }
        b_end();
    }
}
static void reaktor_control(void)                                   /* the control room beside the hall: windows of force field, supplies, never eggs */
{
    const int h0 = reaktor_p.h0, x = 10 - reaktor_p.hw, out = reaktor_p.form == REAKTOR_ISLAND ? 11 - reaktor_p.bw : 0, deep = x - out - 1 > 4 ? 4 : x - out - 1;
    if (reaktor_p.form == REAKTOR_PIT || deep < 2) return;
    b_beat("Leitstand", 0, 3);
    b_site(0, 0, MW, MW, 0, reaktor_p.quiet != 0);
    b_use(b_room(x - deep, h0, x - 1, h0 + 2, GROUND, 1, R_PLATE), T_REST);
    b_arch(x, h0 + 2, GROUND, 3); reaktor_label(x, h0 + 2, GROUND, 3, SG_EYE);
    b_clear(x, h0, x, h0, GROUND, GROUND); b_put(x, h0, GROUND, 1, P_FIELD);
    b_end(); reaktor_p.peace = true;
}

/* ---------------------------------------------------------------- the floors. Every one leaves room for wings: slots */
static void reaktor_slot(int f, int x, int y, int w, int h, int turn, bool mirror, int o)
{
    if (w < 3 || h < 2 || reaktor_p.nslot >= 48) return;
    reaktor_p.slot[reaktor_p.nslot] = (ReaktorSlot){ f, x, y, w, h, turn, o, -1, -1, mirror, false }; reaktor_p.nslot++;
}
static void reaktor_two(int f, int x, int y, int w, int h, int turn, int o)                 /* a slot and its image */
{
    const int n = reaktor_p.nslot, across = turn & 1 ? h + 1 : w;
    reaktor_slot(f, x, y, w, h, turn, false, o); reaktor_slot(f, MW - x - across, y, w, h, (4 - turn) & 3, true, o);
    if (reaktor_p.nslot == n + 2) { reaktor_p.slot[n].pair = n + 1; reaktor_p.slot[n + 1].pair = n; }
}
static void reaktor_west(int f, int x, int y, int w, int h) { reaktor_two(f, x - h, y, w, h, 3, w / 2); }     /* to the west and east; x: the column of the opening */
static void reaktor_gallery(int f)                                  /* the room round the core, one or two cells wide */
{
    const int z = reaktor_p.fl[f].z, a = reaktor_p.a, b = reaktor_p.b, k = reaktor_p.k;
    const int g = reaktor_p.fl[f].g, r = b_room(11 - a - g, k - b - g, 11 + a + g, k + b + g, z, 2, R_PLATE); b_use(r, g > 1 ? T_HALL : T_WAY);
}
static void reaktor_south(int f, int xl, int yb)                    /* what hangs on the passage in row yb, whose western end is xl */
{
    const int deep = 20 - yb, x0 = xl > 5 ? xl - 4 : 1, big = want.size ? 7 : 5;
    if (deep < 2) return;
    reaktor_two(f, x0, yb + 1, xl - x0 + 1, deep > 5 ? 5 : deep, 2, 0);
    reaktor_slot(f, xl + 2, yb + 1, 19 - 2 * xl, deep > big ? big : deep, 2, false, 9 - xl);
}
static void reaktor_ring(int f)                                     /* a passage round the gallery */
{
    const int z = reaktor_p.fl[f].z, k = reaktor_p.k, gx = reaktor_p.a + reaktor_p.fl[f].g, gy = reaktor_p.b + reaktor_p.fl[f].g, xl = 9 - gx, yt = k - gy - 2, yb = k + gy + 2, gates = want.safe ? 2 : b_rn(3);
    reaktor_gallery(f);
    b_beat("Umgang", 1, 1);
    b_sym(SYM_X);
    b_way(xl, yt, 11, yt, z, R_PLATE); b_way(xl, yt + 1, xl, yb - 1, z, R_PLATE); b_way(xl, yb, 11, yb, z, R_PLATE);
    if (gates != 1) { b_arch(11, k - gy - 1, z, 0); b_arch(11, k + gy + 1, z, 0); reaktor_label(11, k - gy - 1, z, 2, SG_RAYS); reaktor_label(11, k + gy + 1, z, 0, SG_RAYS); }
    if (gates != 0) { b_arch(10 - gx, k, z, 1); reaktor_label(10 - gx, k, z, 1, SG_RAYS); }
    b_sym(SYM_NONE);
    const int rows = yb - yt + 1, w = rows >= 13 ? 6 : 5;
    reaktor_west(f, xl - 1, yt, w, xl - 2); reaktor_west(f, xl - 1, yb - w + 1, w, xl - 2);
    if (yt > 3) reaktor_slot(f, 8, 1, 7, yt - 2, 0, false, 3);
    reaktor_south(f, xl, yb);
}
static void reaktor_great(int f)                                    /* a great hall round the core, perhaps one level lower than the gallery along its walls */
{
    const ReaktorFloor *q = &reaktor_p.fl[f]; const int z = q->z, zf = q->zf, k = reaktor_p.k, hx = reaktor_p.a + (reaktor_p.core == REAKTOR_TWIN || want.size < 2 ? 3 : 4), hy = reaktor_p.b + (want.size ? 4 : 3), x0 = 11 - hx, y0 = k - hy, y1 = k + hy; int yb = y1 + 3; const bool sunk = zf < z;          /* three: a lift finds room between the hall and the passage */
    const int px = reaktor_p.core == REAKTOR_TWIN ? 7 : 8, py = reaktor_p.core == REAKTOR_TWIN ? 3 : reaktor_p.core == REAKTOR_RING && !q->isle ? 4 : hy - 1;            /* four pipes that stand free, in rows of at most seven cells */
    b_beat("Grosse Halle", 3, 1);
    const int r = b_room(x0, y0, 22 - x0, y1, zf, q->h, R_PLATE); b_use(r, T_HALL);
    b_sym(SYM_X);
    if (sunk && q->isle) {                                          /* round the core and from there to the four walls */
        const int ax = 10 - reaktor_p.a, ay = reaktor_p.b + 1;
        b_floor(ax, k - ay, 11, k - ay, z); b_floor(ax, k + ay, 11, k + ay, z); b_floor(ax, k - ay, ax, k + ay, z);
        b_floor(11, y0, 11, k - ay, z); b_floor(11, k + ay, 11, y1, z); b_floor(x0, k, ax, k, z);
        b_stairs(9, k + ay + 1, zf, 1, 1);
    } else if (sunk) {
        b_floor(x0, y0, 11, y0, z); b_floor(x0, y1, 11, y1, z); b_floor(x0, y0, x0, y1, z);
        b_stairs(x0 + 2, want.size ? k - reaktor_p.b - 1 : k - 1, zf, 3, 1);
    }
    reaktor_post(px, k - py, zf, q->h); reaktor_post(px, k + py, zf, q->h);
    b_beat("Umgang", 1, 1);
    const int xl = x0 > 5 ? 5 : 4;
    if (yb > 19 || (!want.safe && b_pct(35))) yb = 0;               /* no passage: a wing of its own instead */
    if (yb) { const int at_ = sunk && q->isle ? 11 : 8; b_way(xl, yb, 11, yb, z, R_PLATE); b_way(at_, yb - 1, at_, yb - 1, z, R_PLATE); b_arch(at_, yb - 2, z, 0); }
    b_sym(SYM_NONE);
    if (want.water && sunk && f == reaktor_p.nfl - 1) b_flood(r, 2 * want.water);          /* water does not lie on a force field */
    const int w = hy > 4 ? 5 : 4;
    if (sunk && q->isle) reaktor_west(f, x0 - 1, k - 2, 5, x0 - 2);
    else { reaktor_west(f, x0 - 1, y0, w, x0 - 2); reaktor_west(f, x0 - 1, y1 - w + 1, w, x0 - 2); }
    if (y0 > 3) reaktor_slot(f, 7, 1, 9, y0 - 2 > 6 ? 6 : y0 - 2, 0, false, 4);
    if (y0 > 9) reaktor_p.slot[reaktor_p.nslot - 1].y = y0 - 1 - 6;
    if (yb) reaktor_south(f, xl, yb);
    else if (y1 < 19) reaktor_slot(f, 7, y1 + 1, 9, 20 - y1 > 6 ? 6 : 20 - y1, 2, false, 4);
}
static void reaktor_cross(int f)                                    /* wide passages lead from the gallery to all sides, wings between them */
{
    const int z = reaktor_p.fl[f].z, k = reaktor_p.k, gx = reaktor_p.a + reaktor_p.fl[f].g, gy = reaktor_p.b + reaktor_p.fl[f].g, small = !want.size || b_pct(50), x0 = small ? 4 : 2, s1 = k + gy + (small ? 4 : 6) > 20 ? 20 : k + gy + (small ? 4 : 6), n0 = k - gy - 4 < 2 ? 2 : k - gy - 4;
    reaktor_gallery(f);
    b_sym(SYM_X);
    if (small) {                                                    /* one cell wide, a niche on every side */
        b_way(10 - gx, k, x0, k, z, R_PLATE); b_way(11, k + gy + 1, 11, s1, z, R_PLATE); b_way(11, n0, 11, k - gy - 1, z, R_PLATE);
    } else {
        b_use(b_room(x0, k - 1, 10 - gx, k + 1, z, 2, R_PLATE), T_HALL);
        b_use(b_room(10, k + gy + 1, 11, s1, z, 2, R_PLATE), T_HALL);
        if (n0 < k - gy - 1) b_use(b_room(10, n0, 11, k - gy - 1, z, 2, R_PLATE), T_HALL);
        for (int x = x0 + 1; x < 10 - gx; x += 3) b_put(x, k + 1, z, 2, P_PIPE);
        for (int y = k + gy + 3; y < s1; y += 3) b_put(10, y, z, 2, P_PIPE);
    }
    b_sym(SYM_NONE);
    const int m = small ? 0 : 1, w = 9 - gx, up = k - 2 - m > 5 ? 5 : k - 2 - m, h = 5;
    reaktor_two(f, 1, k - 1 - m - up, w, up, 0, w / 2);
    reaktor_two(f, 1, k + 1 + m, w, h, 2, w / 2);
    const int y = k + 1 + m + h + 2;
    if (s1 - y >= 2) reaktor_two(f, 9 - 6 + small, y, s1 - y + 1 > 5 ? 5 : s1 - y + 1, 6, 3, 1);
    if (s1 < 18) reaktor_slot(f, 8, s1 + 1, 7, 20 - s1 > 6 ? 6 : 20 - s1, 2, false, 3);
}
static void reaktor_halls(int f)                                    /* the gallery between two large halls, passages before and behind it */
{
    const int z = reaktor_p.fl[f].z, k = reaktor_p.k, gx = reaktor_p.a + reaktor_p.fl[f].g, gy = reaktor_p.b + reaktor_p.fl[f].g, yt = k - gy - 2, yb = k + gy + 2, x = 10 - gx;
    reaktor_gallery(f);
    if (reaktor_p.fl[f].isle) {                                     /* one looks down into them from a walk along the inner wall */
        const int out = want.size ? 2 : 4; b_beat("Turbinenhallen", 3, 1);
        b_sym(SYM_X);
        b_use(b_room(out, k - gy, x - 1, k + gy, z - 1, 3, R_PLATE), T_HALL); b_floor(x - 1, k - gy, x - 1, k + gy, z);
        b_stairs(x - 3, k + gy, z - 1, 1, 1);
        b_fill(out + 1, k - gy + 1, x - 4, k + gy - 2, z - 1, z - 1); b_sign(out + 1, k + gy - 2, z - 1, SG_FUSION);
        b_arch(x, k, z, 1);
        b_sym(SYM_NONE);
    } else { reaktor_two(f, 1, yt, yb - yt + 1, x - 1, 3, gy + 2); reaktor_p.slot[reaktor_p.nslot - 1].kind = reaktor_p.slot[reaktor_p.nslot - 2].kind = 99; }      /* these two have to be there */
    b_beat("Umgang", 1, 1);
    b_sym(SYM_X);
    b_way(x, yt, 11, yt, z, R_PLATE); b_way(x, yb, 11, yb, z, R_PLATE);
    b_arch(11, k - gy - 1, z, 0); b_arch(11, k + gy + 1, z, 0); reaktor_label(11, k - gy - 1, z, 2, SG_RAYS); reaktor_label(11, k + gy + 1, z, 0, SG_RAYS);
    b_sym(SYM_NONE);
    if (yt > 3) reaktor_slot(f, 8, 1, 7, yt - 2 > 5 ? 5 : yt - 2, 0, false, 3);
    if (yt > 7) reaktor_p.slot[reaktor_p.nslot - 1].y = yt - 6;
    if (20 - yb >= 2) reaktor_slot(f, 7, yb + 1, 9, 20 - yb > 7 ? 7 : 20 - yb, 2, false, 4);
}
static void reaktor_block(int f)                                    /* a cell block: two long passages with cells, the gallery between them */
{
    const int z = reaktor_p.fl[f].z, k = reaktor_p.k, gx = reaktor_p.a + reaktor_p.fl[f].g, gy = reaktor_p.b + reaktor_p.fl[f].g, c = 4, yt = k - gy - 2, r1 = k + 9 > 20 ? 20 : k + 9; int n = 0, what[8] = { 0, 1, 0, 2, 1, 0, 2, 0 };
    reaktor_gallery(f);
    if (!want.safe) b_mix(what, 8);
    b_beat("Zellentrakt", 2, 2);
    b_sym(SYM_X);
    b_way(c, yt, c, r1, z, R_PLATE); b_way(c + 1, yt, 11, yt, z, R_PLATE); b_way(c + 1, r1, 11, r1, z, R_PLATE);
    if (c + 1 <= 10 - gx) { if (10 - gx > c + 1) b_way(c + 1, k, 9 - gx, k, z, R_PLATE); b_arch(10 - gx, k, z, 1); }
    b_sym(SYM_NONE);
    for (int side = 0; side < 2; side++) {
        b_site(0, 0, MW, MW, 0, side != 0); n = side * 3;
        for (int y = yt; y + 1 <= r1; y += 4, n++) {
            const int t = what[n & 7];
            b_use(b_room(1, y, 2, y + 1, z, 1, R_PLATE), t == 0 ? T_NEST : t == 1 ? T_STORE : T_NEST);
            b_arch(3, y, z, 3); b_sign(3, y + 1, z, SG_NO0 + 1 + (n & 3));
        }
        b_end();
    }
    if (r1 - (k + gy + 1) > 5) { const int h = r1 - 1 - (k + gy + 3);          /* two cells of rock behind it, else its button could be pressed from the gallery */
        reaktor_slot(f, 7, r1 - 1 - (h > 6 ? 6 : h), 9, h > 6 ? 6 : h, 0, false, 4); }
    if (20 - r1 >= 2) reaktor_slot(f, 7, r1 + 1, 9, 20 - r1, 2, false, 4);
    if (yt > 3) reaktor_slot(f, 8, 1, 7, yt - 2, 0, false, 3);
}
static void reaktor_walls(int f)                                    /* the gates in the walls of the pit */
{
    const int x = 10 - reaktor_p.hw, p0 = reaktor_p.h0, p1 = reaktor_p.h1, w = p1 - p0 >= 9 ? 5 : 4;
    const bool walk = p1 <= 16 && (reaktor_p.terrace || b_pct(40));
    if (walk) {                                                     /* a passage in the rock before it: under a pit with great halls no lift would find a place */
        const int at_ = reaktor_p.hw > 4 && !reaktor_p.terrace ? 8 : 11, xl = b_pct(50) ? 4 : 5;
        b_beat("Umgang", 1, 1); b_sym(SYM_X); b_way(xl, p1 + 2, 11, p1 + 2, 8, R_PLATE); b_arch(at_, p1 + 1, 8, 0); b_sym(SYM_NONE);
        reaktor_south(f, xl, p1 + 2);
    }
    if (reaktor_p.terrace) { if (!walk && 20 - p1 >= 2) reaktor_slot(f, 8, p1 + 1, 7, 20 - p1, 2, false, 3); return; }
    if (x > 2) { reaktor_west(f, x, p0, w, x - 1); if (reaktor_p.hd > 4) reaktor_two(f, 1, p1 - 4, 4, x - 1, 3, 0); }
    if (p0 > 3) reaktor_slot(f, 8, 1, 7, p0 - 2, 0, false, 3);
    if (!walk && 20 - p1 >= 2) reaktor_slot(f, 8, p1 + 1, 7, 20 - p1, 2, false, 3);
}
static void reaktor_ground(void)                                    /* rooms in the thick walls beside the hall, where the sluice and the control room leave space */
{
    if (reaktor_p.form == REAKTOR_PIT) return;
    const int x = 10 - reaktor_p.hw, out = reaktor_p.form == REAKTOR_ISLAND ? 11 - reaktor_p.bw : 0, deep = x - out - 1, rows = reaktor_p.h1 - reaktor_p.h0 + 1;
    for (int side = 0; side < 2; side++) {
        const bool sluice = reaktor_p.exit == REAKTOR_SIDE && side == (int)reaktor_p.side, east = side != 0; const int w = rows - 5 > 5 ? 5 : rows - 5;
        if (!sluice && side != reaktor_p.quiet) { const int v = rows / 2 > 5 ? 5 : rows / 2; reaktor_slot(-1, east ? MW - x - 1 : x - deep, reaktor_p.h0, v, deep, east ? 1 : 3, east, v / 2); reaktor_slot(-1, east ? MW - x - 1 : x - deep, reaktor_p.h1 - v + 1, v, deep, east ? 1 : 3, east, v / 2); }
        else reaktor_slot(-1, east ? MW - x - 1 : x - deep, sluice ? reaktor_p.h0 : reaktor_p.h1 - w + 1, w, deep, east ? 1 : 3, east, w / 2);
    }
}
static void reaktor_floor(int f)
{
    b_beat("Galerie", 2, 1);
    switch (reaktor_p.fl[f].plan) {
    case REAKTOR_MRING: reaktor_ring(f); break;
    case REAKTOR_MHALL: reaktor_great(f); break;
    case REAKTOR_MCROSS: reaktor_cross(f); break;
    case REAKTOR_MHALLS: reaktor_halls(f); break;
    case REAKTOR_MCELLS: reaktor_block(f); break;
    default: reaktor_walls(f);
    }
}
/* a place for stairs: open = they come up through the floor of a hall or a yard, else they end in a wall. b_findstairs() knows only the second kind and does not see passages that
 * lie two levels below the flight, which b_stairs() would fill up */
static bool reaktor_climb(int x0, int y0, int x1, int y1, int zlow, int zhigh, bool open, int *lx, int *ly)
{
    const int n = 2 * (zhigh - zlow), top = open ? n - 2 : n; int got = 0, bx = 0, by = 0, bd = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        if (!standsat(0, x, y, zlow) && !diggable(0, x, y, zlow)) continue;
        for (int d = 0; d < 4; d++) {
            const int e = (d + 1) & 3, dx = DX[d], dy = DY[d]; bool ok = standsat(0, x + (n + 1) * dx, y + (n + 1) * dy, zhigh) && (!open || standsat(0, x + (n - 2) * dx, y + (n - 2) * dy, zhigh));
            for (int q = 1; q <= n && ok; q++) {
                const int X = x + q * dx, Y = y + q * dy, z = zlow + (q - 1) / 2;
                for (int l = zlow; l <= z && ok; l++) ok = rock(0, X, Y, l);
                ok = ok && (q > top ? standsat(0, X, Y, zhigh) && !(s_fl[b_abs(X, Y, zhigh)] & F_KEEP) : diggable(0, X, Y, z + 1));
                for (int side = -1; side < 2 && ok; side += 2) {    /* rock beside the flight, floor on both sides of the hole */
                    const int a = X + side * DX[e], b = Y + side * DY[e];
                    ok = rock(0, a, b, z) && (q > top ? standsat(0, a, b, zhigh) : rock(0, a, b, z + 1));
                }
            }
            if (ok && lot(&got)) { bx = x; by = y; bd = d; }
        }
    }
    if (!got) return false;
    *lx = bx; *ly = by; b_way(bx, by, bx, by, zlow, R_PLATE);
    b_stairs(bx + DX[bd], by + DY[bd], zlow, bd, zhigh - zlow);
    return true;
}
/* two ways from floor f up to what lies above it, a lift and stairs, as far from each other as they can be */
static bool reaktor_ways(int f)
{
    const int z = reaktor_p.fl[f].z, up = f ? reaktor_p.fl[f - 1].z : GROUND, most = want.levels == 2 ? 5 : 4; int x = 0, y = 0, n = 0;
    b_beat("Umgang", 1, 1);
    for (int way = 0; way < 2; way++) {
        const bool lift = way ? n && s_nlift < 2 : !s_nlift || b_pct(50); const int x0 = n && x < 11 ? 12 : 1, x1 = n && x >= 11 ? 10 : 21;
        bool ok = false; int a = x, b = y;
        for (int t = 0; t < 4 && !ok; t++) {                        /* on the other side, then anywhere; the other kind if there is no room for this one */
            const int l = t & 2 ? 1 : x0, h = t & 2 ? 21 : x1;
            const bool open = b_pct(50);
            ok = (lift != (t & 1)) ? s_nlift < most && b_findlift(l, 1, h, 21, z, up, &a, &b) : reaktor_climb(l, 1, h, 21, z, up, open, &a, &b) || reaktor_climb(l, 1, h, 21, z, up, !open, &a, &b);
        }
        if (ok && !b_join(a, b, z)) FAIL("kein Weg in der Tiefe");
        if (ok) { x = a; y = b; n = 1; }
        if (!n) FAIL(reaktor_p.form == 0 ? "kein Weg in die Tiefe, Front" : reaktor_p.form == 1 ? "kein Weg in die Tiefe, Insel" : "kein Weg in die Tiefe, Grube");
    }
    return true;
}

/* ---------------------------------------------------------------- the wings. All of them: the free rectangle is 0..w-1, 0..h-1, the opening lies at o, h */
static void reaktor_solve(int s, int x, int y, int z)               /* at the wall in the north: the key on the ground or a button before one's nose */
{
    if (reaktor_p.what[s] == LK_KEY) b_key(reaktor_p.seal[s], x, y, z); else b_press(reaktor_p.seal[s], x, y, z, 0);
    b_sign(x - 1, y - 1, z, SG_OPEN);
}
static int reaktor_task(int role) { return role == REAKTOR_SEAL ? T_GUARD : role == REAKTOR_STORE || role == REAKTOR_ARMS ? T_STORE : role == REAKTOR_PEACE ? T_REST : T_NEST; }
static int reaktor_sign(int kind) { return kind == REAKTOR_POOL ? SG_WATER : kind == REAKTOR_CELLS ? SG_HOLD : kind == REAKTOR_TURBINE ? SG_LASER : SG_NONE; }       /* only what one would want to know before one goes in */
static bool reaktor_fits(int kind, int w, int h, int z)             /* is there room for such a wing? */
{
    if (kind == REAKTOR_POOL) {
        if (!want.water || w < 5 || h < 4 || z < 2) return false;
        int there = 0; for (int i = (z - 1) * AREA; i < z * AREA; i++) there += airy(i) && stands(i);
        if (there < 6 && b_levels() >= reaktor_p.most) return false;
        for (int l = 1; l < 3; l++) for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) if (!b_solid(x, y, z - l)) return false;
        return true;
    }
    return kind == REAKTOR_LAB || (kind == REAKTOR_LOOP && w >= 5 && h >= 3) || (kind == REAKTOR_PUMPS && w >= 5 && h >= 3) || (kind == REAKTOR_TURBINE && w >= 5 && h >= 4) || (kind == REAKTOR_CRATES && w >= 4 && h >= 3 && s_ncrate < 20) || (kind == REAKTOR_CELLS && w >= 7 && w < 10 && h >= 5);
}
static void reaktor_wing(int kind, int w, int h, int o, int z, int role, int s)
{
    const int m = w / 2, high = b_high(0, 0, w - 1, h - 1, z, 2), task = reaktor_task(role); int r;
    if (kind == REAKTOR_LOOP) {                                     /* a narrow passage round a block of machines, niches in the outer walls */
        r = b_way(0, h - 1, w - 1, h - 1, z, R_PLATE); b_way(0, h - 2, 0, 0, z, R_PLATE | R_ADD); b_way(w - 1, h - 2, w - 1, 0, z, R_PLATE | R_ADD); b_way(1, 0, w - 2, 0, z, R_PLATE | R_ADD);
        const int look = b_rn(3);
        if (look == 1 && w >= 7) b_way(m, h - 2, m, 1, z, R_PLATE | R_ADD);
        else if (look && w <= 6) { b_clear(1, 1, w - 2, h - 2, z, z); b_put(1, 1, z, 1, P_FIELD); for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) if (x + y > 2) b_put(x, y, z, 1, P_FIELD); }          /* a tank that glows */
        for (int y = 1; y < h - 1; y += 2) { b_niche(0, y, z, 3, SG_NONE); b_niche(w - 1, y, z, 1, SG_NONE); }
        b_use(r, T_CELLS);
        if (role == REAKTOR_SEAL) reaktor_solve(s, m, 0, z);
        return;
    }
    if (kind == REAKTOR_CELLS) {                                    /* cells to the left and right of a passage */
        r = b_way(o, h - 1, o, 0, z, R_PLATE);
        for (int side = 0; side < 2; side++) for (int y = 0, n = 0; y + 1 < h; y += 3, n++) {
            const int x = side ? o + 2 : o - 3, t = (n + side + (role == REAKTOR_STORE)) & 1;
            b_use(b_room(side ? x : 0, y, side ? w - 1 : x + 1, y + 1, z, 1, R_PLATE), role == REAKTOR_SEAL ? T_NEST : role == REAKTOR_PEACE ? T_REST : t ? T_STORE : T_NEST);
            b_arch(side ? o + 1 : o - 1, y, z, side ? 1 : 3); b_sign(side ? o + 1 : o - 1, y + 1, z, SG_NO0 + 1 + n + 2 * side);
        }
        if (role == REAKTOR_SEAL) reaktor_solve(s, o, 0, z);
        return;
    }
    r = b_room(0, 0, w - 1, h - 1, z, high, R_PLATE);
    b_use(r, task);
    b_keep(o, h - 1, z); if (h > 2) b_keep(o, h - 2, z);
    switch (kind) {
    case REAKTOR_POOL: {
        const int x1 = w > 9 ? w - 3 : w - 2, x0 = w > 9 ? 2 : 1, p = b_pool(x0, 1, x1, h - 3 > 1 ? h - 2 - (h > 4) : 2, z, 2 + want.water);
        b_poolsteps(x1 + 1, 1, z, 1); b_use(p, T_POOL);
        if (w > 9) { b_put(0, 0, z, high, P_PIPE); b_put(w - 1, 0, z, high, P_PIPE); }
        break; }
    case REAKTOR_PUMPS:                                             /* thick pipes from the floor to the ceiling in two rows */
        for (int x = 1; x < w - 1; x += 2) if (abs(x - o) > 0 || w < 5) { b_put(x, 1, z, high, P_PIPE); if (h > 4) b_put(x, h - 2, z, high, P_PIPE); }
        break;
    case REAKTOR_TURBINE: {                                         /* a machine as long as the room, one walks round it */
        const int x0 = w > 8 ? 3 : 2, y1 = h > 5 ? h - 3 : h - 2;
        b_fill(x0, 1 + (h > 5), w - 1 - x0, y1, z, z); 
        if (high > 1) for (int x = x0; x <= w - 1 - x0; x += 2) b_put(x, y1, z + 1, 1, P_PIPE);
        break; }
    case REAKTOR_CRATES:
        for (int y = 1; y < h - 1; y += 2) for (int x = 1; x < w - 1; x += 2) if (abs(x - o) > (w > 5) && s_ncrate < 20 && b_open(x, y, z)) b_crate(x, y, z);           /* in rows with aisles, every one of them can be pushed */
        break;
    default:
        if (w >= 5 && h >= 3) { b_put(1, 1, z, high, P_PIPE); b_put(w - 2, 1, z, high, P_PIPE); }
        if (w >= 7 && h >= 5) { b_put(1, 3, z, high, P_PIPE); b_put(w - 2, 3, z, high, P_PIPE); }
    }
    if (role == REAKTOR_SEAL) reaktor_solve(s, m, 0, z);
}
static void reaktor_lane(int w, int h, int z, int s)                /* a crate that has to be pushed onto a switch at the end of its lane */
{
    const int r = b_room(0, 2, w - 1, h - 1, z, 1, R_PLATE);
    b_way(0, 1, 0, 0, z, R_PLATE);
    b_crates(s, 0, 0, z, 1, w - 2 > 5 ? 5 : w - 2);
    b_sign(0, -1, z, SG_PUSH);
    b_use(r, T_NEST);
    reaktor_p.lane = true;
}
static void reaktor_begin(const ReaktorSlot *q) { b_site(q->x, q->y, q->w, q->h + 1, q->turn, q->mirror); }
static bool reaktor_free(const ReaktorSlot *q, bool sealed)         /* is it still rock, with a border round it, and somebody can stand before it? A stair or a lift may have come in between */
{
    const int z = reaktor_z(q->floor); bool ok = true;
    reaktor_begin(q);
    for (int y = -1; y < q->h && ok; y++) for (int x = -1; x <= q->w && ok; x++) ok = rock(0, x, y, z) && (x < 0 || y < 0 || x == q->w || diggable(0, x, y, z));
    ok = ok && diggable(0, q->o, q->h, z) && standsat(0, q->o, q->h + 1, z);
    for (int x = 0; x < q->w && ok && sealed; x++) ok = x == q->o || rock(0, x, q->h, z);        /* behind a seal there is one way in, not a passage that ends at the wing as well */
    b_end();
    return ok;
}
static int reaktor_narrow(void)                                     /* b_narrow(), but a crate does not turn its room into passages, and a door is no passage */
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
static bool reaktor_pools(void) { for (int k = 0; k < reaktor_p.nslot; k++) if (reaktor_p.slot[k].used && reaktor_p.slot[k].kind == REAKTOR_POOL) return true; return false; }
static int reaktor_choose(const ReaktorSlot *q, int z)              /* what this wing becomes: the same as the one across, else the kind that has waited longest */
{
    if (q->pair >= 0 && reaktor_p.slot[q->pair].used && reaktor_fits(reaktor_p.slot[q->pair].kind, q->w, q->h, z)) return reaktor_p.slot[q->pair].kind;
    const int thin = reaktor_narrow();
    if (thin < 41 && q->w * q->h <= 42 && reaktor_fits(REAKTOR_LOOP, q->w, q->h, z) && b_pct(thin < 30 ? 80 : 45)) return REAKTOR_LOOP;
    if ((want.water == 2 || (want.water && !reaktor_p.pond && !reaktor_pools())) && reaktor_fits(REAKTOR_POOL, q->w, q->h, z) && b_pct(reaktor_pools() ? 35 : 100)) return REAKTOR_POOL;         /* deep water: cooling basins on every floor that has room for them */
    for (int k = 0; k < reaktor_p.nkind; k++) if (reaktor_fits(reaktor_p.kinds[k], q->w, q->h, z)) {
        const int c = reaktor_p.kinds[k]; for (int j = k; j + 1 < reaktor_p.nkind; j++) reaktor_p.kinds[j] = reaktor_p.kinds[j + 1];
        reaktor_p.kinds[reaktor_p.nkind - 1] = c; return c;
    }
    return REAKTOR_LAB;
}
static void reaktor_open(const ReaktorSlot *q, int z, int sign, int gate)       /* the way into a wing: a frame, a door, or a seal */
{
    if (gate >= 0) { reaktor_p.seal[gate] = b_lock(reaktor_p.what[gate], q->o, q->h, z, 0); reaktor_label(q->o, q->h, z, 0, SG_LOCK); return; }
    if (b_cells() > 40 * (s_ndoor + 2) && s_ndoor < 12 && b_pct(50)) b_door(q->o, q->h, z, 0); else b_arch(q->o, q->h, z, 0);
    reaktor_label(q->o, q->h, z, 0, sign);
}
static bool reaktor_take(int floor, bool sealed, int *out)          /* a free wing of this floor, large ones first; if there is none, one is dug wherever the rock has room */
{
    int best = -1, score = -1;
    for (int k = 0; k < reaktor_p.nslot; k++) { const ReaktorSlot *q = &reaktor_p.slot[k]; if (q->used || q->floor != floor || q->w < 4 || q->h < 3 || !reaktor_free(q, sealed)) continue; const int v = b_rn(40) + (want.size ? q->w * q->h / 2 : 60 - q->w * q->h) - (q->kind == 99 ? 40 : 0); if (v > score) { score = v; best = k; } }
    if (best >= 0) { *out = best; return true; }
    static const int W[4] = { 5, 4, 3, 3 }, H[4] = { 4, 3, 3, 2 }; Spot s; const int z = reaktor_z(floor);
    for (int k = 0; k < 4 && reaktor_p.nslot < 48; k++) if (b_spot(1, 1, 21, 21, z, W[k], H[k], &s)) {
        const int o = b_spotsite(&s); b_end();
        reaktor_slot(floor, s.x0 - (s.d == 1), s.y0 - (s.d == 2), W[k], H[k], s.d, false, o); *out = reaktor_p.nslot - 1; return true;
    }
    return false;
}
static bool reaktor_sealwing(int s, int floor)                      /* a wing where seal s is broken */
{
    static const char *const NAME[3] = { "Fluegel des ersten Siegels", "Fluegel des zweiten Siegels", "Fluegel des dritten Siegels" };
    int i; if (!reaktor_take(floor, reaktor_p.gate[s] >= 0, &i)) FAIL("zu wenige Fluegel");
    ReaktorSlot *q = &reaktor_p.slot[i]; const int z = reaktor_z(floor), gate = reaktor_p.gate[s]; const bool key = reaktor_p.what[s] == LK_KEY || reaktor_p.what[s] == LK_FLOOR;
    int tele = -1; b_beat(NAME[s], s ? 3 : 4, 1);
    q->used = true; reaktor_begin(q);
    if (want.puzzles && !reaktor_p.lane && !key && q->w >= 4 && q->h >= 3 && q->w <= 9) {
        q->kind = REAKTOR_LAB; reaktor_open(q, z, SG_PUSH, gate); reaktor_lane(q->w, q->h, z, reaktor_p.seal[s]);
    } else {
        q->kind = reaktor_choose(q, z); reaktor_open(q, z, reaktor_sign(q->kind), gate); reaktor_wing(q->kind, q->w, q->h, q->o, z, REAKTOR_SEAL, s);
    }
    if (gate < 0) {                                                 /* a way back of its own */
        const int up = floor > 0 ? reaktor_p.fl[floor - 1].z : GROUND; int a, b; const bool open = b_pct(50); bool ok;
        ok = (s_nlift < 5 && b_findlift(-1, -1, q->w, q->h - 1, z, up, NULL, NULL)) || (want.levels && (reaktor_climb(0, 0, q->w - 1, q->h - 1, z, up, open, &a, &b) || reaktor_climb(0, 0, q->w - 1, q->h - 1, z, up, !open, &a, &b)));         /* several flights side by side would count as a level */
        if (!ok && (want.size || want.puzzles) && b_pct(60)) {                                     /* its upper end dug into the rock and joined to what lies next to it */
            int hx, hy; const bool dice = b_pct(50), lift = s_nlift < 5 && (dice || !want.levels);
            if (lift ? b_findshaft(0, 0, q->w - 1, q->h - 1, z, up, CL_HIGH, NULL, NULL, &hx, &hy) : want.levels && b_findclimb(0, 0, q->w - 1, q->h - 1, z, up, CL_HIGH, NULL, NULL, &hx, &hy)) { if (!b_join(hx, hy, up)) FAIL("kein Rueckweg"); ok = true; }
        }
        if (!ok && (want.size || want.puzzles) && s_ntele < 2 && reaktor_p.back >= AREA && airy(reaktor_p.back) && stands(reaktor_p.back)) {              /* or the emergency way out: a teleporter in the wall, it brings one back before the sluice */
            int n = 0, bx = 0, by = 0, bd = 0;
            for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) for (int d = 0; d < 4; d++) {
                const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3, i_ = b_abs(x, y, z);
                if (!standsat(0, x, y, z) || (C1[i_] & C_AUX) || !diggable(0, X, Y, z) || !hard(ci(X, Y, z - 1)) || !hard(ci(X, Y, z + 1)) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z)) continue;
                if (lot(&n)) { bx = X; by = Y; bd = d; }
            }
            if (n) { reaktor_label(bx, by, z, bd, SG_WHIRL); b_keep(bx - DX[bd], by - DY[bd], z); tele = b_abs(bx, by, z); }
        }
    }
    if (gate >= 0) b_shut(0, 0, q->w - 1, q->h, z);
    b_end();
    if (tele >= 0) b_teleport(cx(tele), cy(tele), z, cx(reaktor_p.back), cy(reaktor_p.back), cz(reaktor_p.back));
    return true;
}
static bool reaktor_wings(void)
{
    int role[8] = { REAKTOR_STORE, REAKTOR_NEST, REAKTOR_ARMS, REAKTOR_NEST, REAKTOR_PEACE, REAKTOR_NEST, REAKTOR_STORE, REAKTOR_NEST }, floor[3]; const int last = reaktor_p.nfl - 1;
    /* the first seal deepest down, the others above it; the one that has to be broken first lies highest */
    for (int s = 0; s < 3; s++) floor[s] = s >= reaktor_p.nseal ? 0 : last - s < 0 ? s % (last + 1) : last - s;
    if (reaktor_p.nin == 2 && b_pct(50)) { const int t = floor[0]; floor[0] = floor[1]; floor[1] = t; }
    /* inside the core: a pillar with the button in the hollow heart of the ring */
    const int heart = reaktor_p.core == REAKTOR_RING && !want.safe && reaktor_p.fl[last].zf == reaktor_p.fl[last].z && b_pct(70) ? (floor[0] == last ? 0 : 1) : -1;
    if (heart >= 0 && heart < reaktor_p.nseal && reaktor_p.gate[heart] < 0 && reaktor_p.what[heart] != LK_KEY && floor[heart] == last) reaktor_p.heart = true;
    for (int s = 0; s < reaktor_p.nseal; s++) {                     /* a wing that is closed by a seal is drawn first, so that its lock is there */
        if (reaktor_p.heart && s == heart) continue;
        if (!reaktor_sealwing(s, floor[s])) return false;
    }
    if (reaktor_p.heart) {
        const int k = reaktor_p.k, z = reaktor_p.fl[last].z;
        b_beat("Herz des Reaktors", 4, 1);
        b_clear(11, k + 2, 11, k + 2, z, z); b_clear(10, k - 1, 12, k + 1, z, z);
        b_use(b_room(10, k - 1, 12, k + 1, z, 1, R_PLATE), T_NONE); b_room(11, k + 2, 11, k + 2, z, 1, R_PLATE | R_ADD);
        b_fill(11, k, 11, k, z, z); b_button(reaktor_p.seal[heart], 11, k, z);
    }
    /* the other wings: supplies, weapons, nests, a place to rest */
    if (!want.safe) b_mix(role, 8);
    if (!reaktor_p.peace) for (int k = 1; k < 8; k++) if (role[k] == REAKTOR_PEACE) { role[k] = role[0]; role[0] = REAKTOR_PEACE; }
    int lo, hi, n = 0; b_range(&lo, &hi); const int goal = lo + (hi - lo) * (want.size == 2 ? 45 : 25) / 100;
    for (;; n++) {                                                  /* those that have to be there, then the ones across from what is there already, then by dice */
        int best = -1, score = -1;
        for (int i = 0; i < reaktor_p.nslot; i++) { const ReaktorSlot *q = &reaktor_p.slot[i]; if (q->used || !reaktor_free(q, false)) continue; const int v = b_rn(30) + (q->kind == 99 ? 200 : 0) + (q->pair >= 0 && reaktor_p.slot[q->pair].used ? 100 : 0); if (v > score) { score = v; best = i; } }
        if (best < 0) break;
        ReaktorSlot *q = &reaktor_p.slot[best]; const int c = role[n & 7], z = reaktor_z(q->floor);
        if (score < 200 && b_cells() + q->w * q->h > (score >= 100 ? goal + 50 : goal)) break;
        b_beat(c == REAKTOR_NEST ? "Maschinen" : "Lager", c == REAKTOR_NEST ? 3 : 1, c == REAKTOR_NEST ? 1 : 2);
        q->used = true; reaktor_begin(q);
        q->kind = reaktor_choose(q, z);
        reaktor_open(q, z, reaktor_sign(q->kind), -1);
        reaktor_wing(q->kind, q->w, q->h, q->o, z, c, 0);
        b_end();
    }
    return true;
}
/* ---------------------------------------------------------------- what is still missing, in the coordinates of the whole map */
static bool reaktor_hidden(void)                                    /* a store of weapons nobody is told about; a crate on a switch or a button far away opens it */
{
    const bool lane = !reaktor_p.lane; const int z = reaktor_p.fl[reaktor_p.form == REAKTOR_PIT && reaktor_p.nfl > 1].z; Spot s;
    if (!b_spot(1, 1, 21, 21, z, 1, lane ? 4 : 1, &s)) FAIL("kein Platz fuer den verborgenen Schalter");
    const int dx = DX[s.d], dy = DY[s.d], n = lane ? 4 : 1;
    b_way(s.x, s.y, s.x + n * dx, s.y + n * dy, z, R_PLATE);
    for (int k = 0; k <= n; k++) b_keep(s.x + k * dx, s.y + k * dy, z);
    Spot c;
    if (!b_spot(1, 1, 21, 21, z, 3, 2, &c)) { if (lane) FAIL("kein Platz fuer ein Kistenraetsel"); return true; }
    const int o = b_spotsite(&c);
    reaktor_p.seal[3] = b_lock(LK_WALL, o, 2, z, 0); b_extra(reaktor_p.seal[3]);
    b_beat("Lager", 1, 2);
    reaktor_wing(REAKTOR_LAB, 3, 2, o, z, REAKTOR_ARMS, 0);
    b_shut(0, 0, 2, 2, z);
    b_end();
    if (lane) { b_crates(reaktor_p.seal[3], s.x, s.y, z, s.d, 3); b_beside(s.x, s.y, z, s.d, SG_PUSH); reaktor_p.lane = true; }
    else b_button(reaktor_p.seal[3], s.x + 2 * dx, s.y + 2 * dy, z);
    return true;
}
static int reaktor_size(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] && airy(i) && stands(i); return n; }
static int reaktor_even(int z, int more)                            /* how much of a level has its image across the axis, in percent, once so many cells are added on one side only; 100 for all but the largest, they may be as crooked as they like */
{
    const int all = reaktor_size(z) + more; int twin = 0, most = 0;
    for (int f = -1; f < reaktor_p.nfl; f++) if (reaktor_z(f) != z) { const int n = reaktor_size(reaktor_z(f)); if (n > most) most = n; }
    if (all * 100 < most * 95) return 100;
    for (int a = 0; a < AREA; a++) { const int i = z * AREA + a, j = i - 2 * (a % MW) + 22; twin += s_rm[i] && airy(i) && stands(i) && s_rm[j] && airy(j) && stands(j); }
    return twin * 100 / all;
}
static void reaktor_basins(void)                                    /* the wings had no room for as much water as was asked for: cooling basins of their own, the deepest first */
{
    static const int W[4] = { 7, 6, 5, 5 }, H[4] = { 5, 5, 5, 4 };
    if (!want.water || reaktor_p.leak) return;
    for (int f = reaktor_p.nfl - 1; f >= 0; f--) for (int k = 0; k < 4; k++) {
        const int z = reaktor_z(f); int wet = 0; Spot s;
        for (int i = AREA; i < CELLS; i++) wet += surface(i) > 0;
        if (wet >= pondmin()) return;
        if (!reaktor_fits(REAKTOR_POOL, W[k], H[k], z) || !b_spot(1, 1, 21, 21, z, W[k], H[k], &s)) continue;
        const int o = b_spotsite(&s);
        b_beat("Abklingbecken", 1, 1);
        b_arch(o, H[k], z, 0); reaktor_label(o, H[k], z, 0, reaktor_sign(REAKTOR_POOL));
        reaktor_wing(REAKTOR_POOL, W[k], H[k], o, z, REAKTOR_STORE, 0);
        b_end();
    }
}
static bool reaktor_fill(void)                                      /* side rooms in pairs, the largest first, until the map has its size; passages where there are too few of them */
{
    static const int W[8] = { 7, 6, 5, 5, 4, 3, 3, 3 }, H[8] = { 5, 4, 5, 3, 3, 4, 3, 2 };
    const int nz = reaktor_p.nfl + 1, aim = 43; bool full[2][4][8] = { 0 };          /* full: this size found no room on this floor, in pairs and alone */
    int lo, hi, no = 0; b_range(&lo, &hi);
    const int goal = lo + (hi - lo) * (15 + b_rn(35)) / 100;
    for (int k = 0; k < 80 && no < 2 * nz && (b_cells() < goal || (reaktor_narrow() < aim && b_cells() < hi - 60)); k++) {
        const int c = k % nz, z = reaktor_z(c - 1), thin = reaktor_narrow() < aim + 1, single = no >= nz; bool ok = false; Spot s;
        if (!single) b_sym(SYM_X);
        for (int f = thin ? 0 : b_rn(4); f < 8 - thin && !ok; f++) {
            if (full[single][c][f] || (single && reaktor_even(z, W[f] * H[f] - (thin ? (W[f] - 2) * (H[f] - 2) : 0)) < 86)) continue;
            if (!b_spot(1, 1, 21, 21, z, W[f], H[f], &s)) { full[single][c][f] = true; continue; }
            const int role = k & 1 ? REAKTOR_NEST : b_pct(50) ? REAKTOR_STORE : REAKTOR_PEACE, o = b_spotsite(&s);
            const int kind = thin ? REAKTOR_LOOP : reaktor_fits(REAKTOR_PUMPS, W[f], H[f], z) && b_pct(50) ? REAKTOR_PUMPS : REAKTOR_LAB;
            b_beat(role == REAKTOR_NEST ? "Maschinen" : "Lager", role == REAKTOR_NEST ? 3 : 1, role == REAKTOR_NEST ? 1 : 2);
            b_arch(o, H[f], z, 0); reaktor_label(o, H[f], z, 0, thin ? SG_NONE : reaktor_sign(kind));
            reaktor_wing(kind, W[f], H[f], o, z, role, 0);
            b_end(); ok = true; memset(full[0][c], 0, sizeof full[0][c]); memset(full[1][c], 0, sizeof full[1][c]);
        }
        b_sym(SYM_NONE);
        no = ok ? 0 : no + 1;
    }
    return true;
}
static void reaktor_ducts(void)                                     /* too many halls: service ducts, with something at their end */
{
    Figures f; int n = 0;
    b_figures(&f);
    if (s_vis[GROUND * AREA] >= 0) { f.narrow = (f.narrow * f.cells - 8800) / (f.cells - 88); f.cells -= 88; }          /* the edge of the map, which is closed only at the end */
    if (f.narrow > 30 && reaktor_narrow() > 34) return;
    b_beat("Lager", 1, 2);
    for (int k = 0; k < 24 && (n < 5 || (n < 9 && reaktor_narrow() < 37)); k++) {
        const int z = reaktor_z(k % reaktor_p.nfl); const bool two = k < 2 * reaktor_p.nfl; Spot s;         /* in pairs first, that keeps the floors even */
        if (!two && reaktor_even(z, 5) < 82) continue;
        if (two) b_sym(SYM_X);
        for (int h = 5; h > 2; h--) if (b_spot(1, 1, 21, 21, z, 1, h, &s)) { const int o = b_spotsite(&s); b_way(o, h, 0, 0, z, R_PLATE); b_end(); n += 1 + two; break; }
        b_sym(SYM_NONE);
    }
}
static int reaktor_alike(void)                                      /* how much the two levels that resemble each other most have in common, in percent */
{
    int worst = 0; static uint8_t on[MH][AREA]; int n[MH];
    for (int z = 0; z < MH; z++) { n[z] = 0; for (int a = 0; a < AREA; a++) { const int i = z * AREA + a; n[z] += on[z][a] = z && (s_rm[i] || (s_fl[i] & F_FIX)) && airy(i) && stands(i); } }
    for (int p = 1; p < MH; p++) for (int q = p + 1; q < MH; q++) if (n[p] >= 40 && n[q] >= 40) {
        int both = 0; for (int a = 0; a < AREA; a++) both += on[p][a] && on[q][a];
        const int v = both * 100 / (n[p] + n[q] - both); if (v > worst) worst = v;
    }
    return worst;
}
static bool reaktor_good(void)                                      /* what the kit would not see or judge otherwise than the test */
{
    int even = 100; const int alike = reaktor_alike(), thin = reaktor_narrow();
    for (int f = -1; f < reaktor_p.nfl; f++) { const int e = reaktor_even(reaktor_z(f), 0); if (e < even) even = e; }
    const int off = (alike > 57 ? alike - 57 : 0) + (thin < 35 ? 3 * (35 - thin) : 0) + (even < 83 ? 3 * (83 - even) : 0);
    if (!off || !s_gate) return true;
    s_misfit = 5 + off; FAIL(alike > 57 ? "zwei Ebenen gleichen sich" : thin < 35 ? "zu wenige schmale Wege" : "Hauptebene schief");
}
/* no passage without a rhythm: wherever one would walk more than a few cells between bare walls, something glows behind the wall, a pipe runs down it, a gate spans the lane */
static bool reaktor_seen(int i)                                     /* is there something at this cell or beside it? */
{
    for (int dy = -1; dy < 2; dy++) for (int dx = -1; dx < 2; dx++) {
        const int j = ci(cx(i) + dx, cy(i) + dy, cz(i)); if (j < 0) continue;
        if (thing_(j) >= 0 || kind(j) > 0) return true;
        if (dx * dy == 0 && (hard(j) ? s_sg[j] || (C1[j] & C_PANEL) : wetc(j) || (j >= AREA && wetc(j - AREA)))) return true;
    }
    return false;
}
static void reaktor_rhythm(void)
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
                if (!T[a] || reaktor_seen(z * AREA + a)) { D[a] = 0; q[t++] = a; }
            }
            while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + a, d) - z * AREA; if (j >= 0 && F[j] && D[j] == 99) { D[j] = (uint8_t)(D[a] + 1); q[t++] = j; } } }
            for (int a = 0; a < AREA; a++) if (F[a] && T[a] && !no[a] && D[a] > 2 && (best < 0 || abs(D[a] - 4) < abs(D[best] - 4))) best = a;
            if (best < 0) break;
            const int x = best % MW, y = best / MW, i = z * AREA + best; no[best] = 1;
            if (z == GROUND && abs(x - 11) < 2 && y >= reaktor_p.y1 - 2) continue;
            if ((s_fl[i] & F_SKY) && look == 2 && !(s_fl[i] & (F_KEEP | F_FIX | F_SHUT))) for (int d = 0; d < 2 && !done; d++) {
                const int e = d + 1, l = stepc(i, e), r = stepc(i, (e + 2) & 3), v = stepc(i, d), w = stepc(i, d + 2);
                if (l >= 0 && r >= 0 && v >= 0 && w >= 0 && hard(l) && hard(r) && airy(v) && airy(w) && !(C1[l] & C_PANEL) && !(C1[r] & C_PANEL)) { b_arch(x, y, z, d); done = true; }
            }
            for (int n = 0; n < 4 && !done && reaktor_even(z, 1) > 81; n++) {
                const int d = (d0 + n) & 3, X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3;
                if (X < 1 || Y < 1 || X > MW - 2 || Y > MW - 2 || !diggable(0, X, Y, z) || !hard(ci(X, Y, z - 1)) || !hard(ci(X, Y, z + 1)) || !rock(0, X + DX[d], Y + DY[d], z) || !rock(0, X + DX[e], Y + DY[e], z) || !rock(0, X - DX[e], Y - DY[e], z)) continue;
                b_clear(X, Y, X, Y, z, z); b_put(X, Y, z, 1, look ? P_FIELD : P_PIPE); done = true;
            }
            if (!done && !(s_fl[i] & (F_KEEP | F_FIX | F_TAKEN))) C1[i] |= C_AUX | (uint32_t)(look & 1 ? 14 : 15) << 28;         /* somebody has not got any further */
        }
    }
}
static bool reaktor_build(void)
{
    static const int PAIR[5][2] = { { 9, 15 }, { 1, 5 }, { 12, 15 }, { 11, 5 }, { 1, 15 } };           /* machines, or what broke out of the cells and what hunts it */
    reaktor_plan();
    const int p = b_rn(5); b_family(PAIR[p][0], PAIR[p][1]);
    b_shut(0, 0, 22, 0, GROUND); b_shut(0, 22, 22, 22, GROUND); b_shut(0, 0, 0, 22, GROUND); b_shut(22, 0, 22, 22, GROUND);           /* the edge of the map is no place to come out at */
    if (reaktor_p.form == REAKTOR_FRONT) reaktor_front(); else if (reaktor_p.form == REAKTOR_ISLAND) reaktor_island(); else reaktor_pit();
    for (int y = reaktor_p.y1 - 2; y <= reaktor_p.y1; y++) for (int x = 10; x < 13; x++) b_keep(x, y, GROUND);
    for (int f = 0; f < reaktor_p.nfl; f++) reaktor_floor(f);
    reaktor_core(); reaktor_moat();
    reaktor_span();
    reaktor_sluice();
    if (reaktor_p.form == REAKTOR_PIT) reaktor_brink();
    reaktor_court();
    reaktor_control(); reaktor_ground();
    for (int f = reaktor_p.form == REAKTOR_PIT; f < reaktor_p.nfl; f++) if (!reaktor_ways(f)) return false;
    if (!reaktor_wings()) return false;
    if (want.puzzles && !reaktor_hidden()) return false;
    if (!s_nlift) for (int f = reaktor_p.nfl - 1; f >= 0 && !s_nlift; f--) if (f || reaktor_p.form != REAKTOR_PIT) b_findlift(1, 1, 21, 21, reaktor_p.fl[f].z, f ? reaktor_p.fl[f - 1].z : GROUND, NULL, NULL);
    if (!s_nlift && s_gate) FAIL("kein Aufzug");
    reaktor_basins();
    if (!reaktor_fill()) return false;
    if (kind(ci(reaktor_p.core == REAKTOR_TWIN ? 9 : 11, reaktor_p.k, 12)) != B_REPEL) FAIL("der Kern leuchtet nicht");
    if (reaktor_narrow() < 35) reaktor_ducts();
    if (!reaktor_good()) return false;
    b_start(10, reaktor_p.y1 - 2, 12, reaktor_p.y1, GROUND, 0);
    reaktor_ducts(); b_niches(7, SG_NONE); reaktor_rhythm();
    if (reaktor_p.leak) b_wet(want.water);
    return b_ok();
}
