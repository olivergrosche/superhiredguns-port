/* The brood: a hollow hill, and it is alive. Everything hangs on one thing, the maw: a shaft that runs through all levels. One arrives in the south and looks north; the maw lies at mx, my.
 *
 * THE MISSION   one sees the maw and beyond or in it the exit, with EXIT beside it, and cannot get there: on the heart, a rock that stands free in the maw, the bridge to it has not grown yet;
 *               or in the far wall, behind a gate. What opens it is with the queen, at the bottom of everything. The way down: from floor to floor, every floor grown in another way (chambers
 *               round the maw, honeycombs, veins, a great garden, a gallery), on every one the maw opens again, which is how one knows where one is. The last but one has a skin across the
 *               maw: one walks on it and sees the queen's hall below. The hall is closed by membranes as well (from "puzzles" on); the knots that open them are kept in chambers at the far
 *               ends of the floors above, guarded, with two ways to each. A quiet antechamber with supplies, then the queen. The way back is a gullet that opens only from within: a lift
 *               straight up, a door, and one stands before the exit and sees what has changed.
 * WHAT CHANGES  how one arrives (before the hill and its mouth, with four crowns, three jaws and four kinds of field; on the edge of an open crater; under a dome of flesh; above a sunken basin with the gate at its
 *               bottom), where the exit is, the place and size of the maw, two to four floors below with five plans in any order, the crown of the hill, where the antechamber and the gullet
 *               lie, pools or pits, and which floor keeps which knot.
 * HOW           brut_plan() rolls; arrival, maw, gullet and the queen's hall are drawn; the floors grow: round chambers and veins that seek their way through the rock (brut_blob, brut_vein);
 *               stairs; knots; then more chambers and veins until the size and the narrow ways are right; at last light tiles are laid along the way that leads on. */

enum { BRUT_HILL, BRUT_CRATER, BRUT_DOME, BRUT_KESSEL };                               /* how one arrives */
enum { BRUT_MOUND, BRUT_TWIN, BRUT_SPIRES, BRUT_BROKEN };                              /* crowns of the hill */
enum { BRUT_ARCH, BRUT_JAW, BRUT_THROAT };                                             /* its mouth */
enum { BRUT_BARE, BRUT_LANE, BRUT_NESTS, BRUT_NEEDLES };                               /* what has grown on the field before it */
enum { BRUT_CHAMBERS, BRUT_COMBS, BRUT_VEINS, BRUT_GARDEN, BRUT_RING, BRUT_PLANS };    /* plans of a floor */
enum { BRUT_ROCK, BRUT_TABOO, BRUT_FLOOR, BRUT_AIR, BRUT_BRINK };                      /* what brut_scan() sees: rock to dig in; rock to leave alone; somewhere to stand; anything else that is open; rock beside the maw */
typedef struct { int x, y; bool set; } BrutSpot;
static struct {
    int form, crown, mouth, yard, mx, my, r, ro, f, ys;       /* centre and radius of the maw, half the gallery round it; the last row of the hill, the first row of the four */
    bool heart, broken; int wide;   /* the exit stands in the maw; one sees the sky through the roof; half the width of the field */
    int high, strand;               /* how high the gallery is; threads of light in the maw: 0 none, 1 in its middle, 2 to both sides */
    int rx, ry, zk;                 /* the basin and its level, 0 = none */
    int nfl, z[6], h[6], plan[6], want[6]; int zg, zq, zu;         /* the floors, the last one is the queen's; zg: the floor with the skin; zu: the crown, 0 = none */
    int ze, side, vest;             /* the level of the exit; where the gullet lies, where the antechamber lies (directions) */
    int lx, ly;                     /* the gullet */
    int qx, qy, qrx, qry;           /* the queen's hall */
    int pond, pool, soak; bool pit; /* quarters of water before the hill, in the hall, on the floor with the skin; a pit instead */
    int nseal, seal[3], what[3], at[3]; bool outer, lane;  /* 0: the exit; 1, 2: the membranes, or 2 as a second gate at the exit (outer); at: the floor where each is opened, -1 = up in the crown, -2 = on the ground */
    BrutSpot in[7], out[7];         /* where one comes down to a level, where one goes on; [0] is the ground, [f + 1] is floor f */
} brut_p;
static uint8_t brut_g[MW][MW], brut_m[MW][MW], brut_src[MW][MW], brut_dst[MW][MW], brut_noise[MW][MW];
static int brut_way[AREA], brut_len;

static int brut_rn(int n) { return want.safe || n < 2 ? 0 : b_rn(n); }
static int brut_span(int a, int b) { return b <= a ? a : a + brut_rn(b - a + 1); }
static bool brut_pct(int p) { return !want.safe && b_pct(p); }
static int brut_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static bool brut_in(int x, int y) { return x > 0 && y > 0 && x < 22 && y < 22; }
static int brut_d2(int x, int y) { return (x - brut_p.mx) * (x - brut_p.mx) + (y - brut_p.my) * (y - brut_p.my); }
static bool brut_maw(int x, int y) { const int r = brut_p.r; return brut_d2(x, y) <= (r > 2 ? 10 : r > 1 ? 5 : 2); }
static bool brut_ring(int x, int y) { const int q = brut_p.ro - brut_p.r, d = brut_d2(x, y); return !brut_maw(x, y) && d <= (brut_p.r > 2 ? q > 1 ? 29 : 20 : q > 1 ? 20 : 13); }

/* ---------------------------------------------------------------- the plan */
static void brut_plan(void)
{
    memset(&brut_p, 0, sizeof brut_p);
    const int size = want.size, lev = want.levels, wet = want.water;
    static const int FORMS[9] = { BRUT_HILL, BRUT_HILL, BRUT_HILL, BRUT_HILL, BRUT_CRATER, BRUT_CRATER, BRUT_DOME, BRUT_KESSEL, BRUT_KESSEL };
    brut_p.form = FORMS[brut_rn(9)]; brut_p.crown = brut_rn(4); brut_p.mouth = brut_rn(3); brut_p.yard = brut_rn(4);
    brut_p.nseal = b_by(1, 2, 3, want.puzzles);
    const bool hill = brut_p.form == BRUT_HILL, kessel = brut_p.form == BRUT_KESSEL;
    brut_p.heart = !kessel && (want.safe || b_pct(55));
    const int g = !want.safe && size && b_pct(50);
    brut_p.r = kessel ? 1 : brut_p.heart ? 3 : 2; brut_p.ro = brut_p.r + 1 + g;
    brut_p.outer = brut_p.nseal > 2 && !brut_p.heart && brut_pct(50);
    /* the floors */
    brut_p.nfl = lev == 0 ? 2 + (size > 0) : lev == 1 ? 3 : 4;
    static const int Z[3][4] = { { 8, 5, 2, 2 }, { 8, 5, 2, 2 }, { 9, 7, 5, 2 } };
    for (int f = 0; f < brut_p.nfl; f++) { brut_p.z[f] = Z[lev][f]; brut_p.h[f] = lev == 2 && f < 2 ? 1 : 2; }
    brut_p.zq = brut_p.z[brut_p.nfl - 1]; brut_p.zg = brut_p.z[brut_p.nfl - 2];
    int used = 1 + brut_p.nfl; const int least = b_by(3, 5, 7, lev), most = b_by(4, 6, 9, lev);
    if (wet) { if (used < most) { brut_p.pool = wet == 1 ? 2 : 4; used++; } else brut_p.soak = wet; }
    for (int k = 0; k < 6; k++) {
        const int c = (k + brut_rn(3)) % 3; if (used >= most || (used >= least && brut_pct(45))) continue;
        if (c == 0 && !brut_p.zu) { brut_p.zu = 13; used++; }
        if (c == 1 && !wet && !brut_p.pit) { brut_p.pit = true; used++; }
        if (c == 2 && wet && hill && !brut_p.pond) { brut_p.pond = wet == 1 ? 2 : 4; used++; }
    }
    if (used < least && !brut_p.zu) { brut_p.zu = 13; used++; }
    if (used < least && !wet && !brut_p.pit) { brut_p.pit = true; used++; }
    /* where the maw lies */
    const int ro = brut_p.ro, gate = brut_p.heart ? 0 : 1 + brut_p.outer;
    brut_p.mx = want.safe ? 11 : 9 + b_rn(5);
    if (hill) {
        const int thick = 1 + brut_rn(2); const int lo = brut_p.heart ? ro + 2 : ro + 3 + gate;      /* far enough away to see the whole of it */
        brut_p.my = brut_span(lo, 20 - 6 - thick - ro < lo + 1 ? lo : lo + 1); brut_p.f = brut_p.my + ro + thick;
        brut_p.ys = brut_lim(brut_p.f + 6 + brut_rn(3), 1, 20); brut_p.wide = b_by(4 - (lev > 1), 7, 9, size);
    } else if (!kessel) { const int lo = brut_p.heart ? ro + 3 : ro + 3 + gate; brut_p.my = brut_span(lo > 7 ? lo : 7, 21 - 5 - ro); brut_p.ys = brut_lim(brut_p.my + ro + 1 + brut_rn(4), 1, 20); }
    else {
        brut_p.zk = brut_p.z[0]; brut_p.rx = b_by(5, 6, 6, size) - brut_rn(2); brut_p.ry = b_by(3, 4, 4, size) + (lev < 2 && !size) + brut_rn(size > 0 ? 2 : 1); brut_p.mx = brut_span(10, 12);
        brut_p.my = brut_span(brut_p.ry + 4 + 2 * brut_p.outer, 21 - brut_p.ry - 4); brut_p.ys = brut_p.my + brut_p.ry + 1;
    }
    brut_p.ze = kessel ? brut_p.zk : GROUND;
    brut_p.broken = hill && brut_p.crown == BRUT_BROKEN; brut_p.high = brut_p.zu ? 2 : hill ? 2 + (brut_p.mouth == BRUT_THROAT || brut_rn(2)) : 3; brut_p.strand = brut_p.heart ? 0 : kessel ? 1 : !hill || brut_rn(3) ? 2 : 0;
    /* the gullet to one side, the antechamber to another */
    const int far = kessel ? brut_p.rx + 4 : ro + 5; bool e = brut_rn(2); if (brut_p.mx + far > 21) e = false; if (brut_p.mx - far < 1) e = true; if (brut_p.mx + far > 21 && e) brut_p.mx = 21 - far;      /* nobody jumps from the edge of the maw into its shaft */
    brut_p.side = e ? 1 : 3; brut_p.lx = brut_p.mx + (e ? far : -far); brut_p.ly = brut_p.my + (kessel ? -2 : brut_rn(3) - 1);
    const int room[4] = { brut_p.my, 22 - brut_p.mx, 22 - brut_p.my, brut_p.mx }; int best = -1;
    for (int d = 0; d < 4; d++) if (d != brut_p.side) { const int v = room[d] * 2 + brut_rn(5); if (v > best) { best = v; brut_p.vest = d; } }
    const int v = brut_p.vest; brut_p.qrx = b_by(4, 6, 6, size) + (!size && !(v & 1)); brut_p.qry = b_by(4, 5, 5, size); if (brut_p.pit) { if (brut_p.qrx < 5) brut_p.qrx = 5; brut_p.qry = 5 + (size > 0); }
    brut_p.qx = brut_lim(brut_p.mx - DX[v], brut_p.qrx + 1 + (v == 3 ? 6 : 0), 21 - brut_p.qrx - (v == 1 ? 6 : 0)); brut_p.qy = brut_lim(brut_p.my - DY[v], brut_p.qry + 1 + (v == 0 ? 6 : 0), 21 - brut_p.qry - (v == 2 ? 6 : 0));
    /* the plans of the floors: none twice */
    int plan[BRUT_PLANS] = { BRUT_CHAMBERS, BRUT_COMBS, BRUT_VEINS, BRUT_GARDEN, BRUT_RING }; if (!want.safe) b_mix(plan, BRUT_PLANS);
    for (int f = 0; f < 6; f++) brut_p.plan[f] = plan[f % BRUT_PLANS];
    /* the locks */
    int kind[4] = { LK_FIELD, LK_KEY, LK_SWITCH, LK_WALL }; if (!want.safe) b_mix(kind, 4);
    if (kind[0] == LK_WALL) { kind[0] = kind[3]; kind[3] = LK_WALL; }                   /* one is to see that there is a gate */
    for (int s = 0; s < 3; s++) brut_p.what[s] = kind[s];
    if (brut_p.heart) { brut_p.what[0] = LK_FLOOR; for (int s = 1; s < 3; s++) brut_p.what[s] = kind[s - 1]; }
    if (brut_p.outer) for (int s = 0; s < 2; s++) if (brut_p.what[s] == LK_FIELD) { brut_p.what[s] = brut_p.what[2]; brut_p.what[2] = LK_FIELD; }
    if (brut_p.outer && brut_p.what[2] != LK_FIELD) brut_p.what[2] = LK_FIELD;      /* of two gates one sees the second through the first */
    if (brut_p.what[0] == LK_WALL) brut_p.what[0] = LK_KEY;
    int fl[6] = { 0 }, n = 0; for (int f = kessel ? 1 : 0; f < brut_p.nfl - 1; f++) fl[n++] = f;
    if (brut_p.zu) fl[n++] = -1;
    if (kessel || !n || (n < 2 && brut_p.nseal > 2)) fl[n++] = -2;
    if (kessel && size && n > 1) { const int t = fl[0]; fl[0] = -2; fl[n - 1] = t; }
    if (!want.safe && !(kessel && size)) b_mix(fl, n);
    brut_p.at[1] = fl[0]; brut_p.at[2] = fl[n > 1 ? 1 : 0];
}

/* ---------------------------------------------------------------- growing: what is rock, what is floor, and ways between them */
static void brut_scan(int z)
{
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) {
        const int i = ci(x, y, z); uint8_t c = BRUT_TABOO;
        if (!hard(i)) c = s_rm[i] && standsat(0, x, y, z) && kind(i) < 0 ? BRUT_FLOOR : BRUT_AIR;
        else if (brut_in(x, y) && diggable(0, x, y, z)) {
            c = BRUT_ROCK;
            for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (hard(j)) { if (j >= 0 && s_sg[j]) { c = BRUT_TABOO; break; } continue; } if ((s_fl[j] & (F_FIX | F_SHUT)) || (stands(j) && !s_rm[j]) || wetc(j) || kind(j) >= 0 || rimc(j)) { c = BRUT_TABOO; break; } if (!stands(j)) c = BRUT_BRINK; }
        }
        if (c == BRUT_ROCK && z == brut_p.zu) for (int k = 0; k < 4; k++) { const int j = ci(x + (k & 1 ? 1 : -1), y + (k & 2 ? 1 : -1), z); if (j >= 0 && !hard(j) && !s_rm[j]) c = BRUT_TABOO; }      /* nobody climbs out of the crown */
        brut_g[y][x] = c;
    }
}
static int brut_beside(int x, int y, int what) { int n = 0; for (int d = 0; d < 4; d++) n += brut_in(x + DX[d], y + DY[d]) && brut_g[y + DY[d]][x + DX[d]] == what; return n; }
static void brut_grain(void) { for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) brut_noise[y][x] = (uint8_t)b_rn(9); }
/* From the floor cells marked in brut_src through the rock to a floor cell marked in brut_dst, or (brink) to rock beside the maw that is marked there. Winding, because some rock is harder than other. Leaves
 * the way in brut_way, brut_len cells of it. */
static bool brut_strict = true;                                     /* a way keeps rock on both sides: it does not run along other rooms */
static bool brut_alien(int x, int y) { for (int d = 0; d < 4; d++) { const int X = x + DX[d], Y = y + DY[d]; if (brut_in(X, Y) && brut_g[Y][X] == BRUT_FLOOR && !brut_src[Y][X] && !brut_dst[Y][X]) return true; } return false; }
static bool brut_route(bool brink)
{
    static int dist[AREA], from[AREA], q[AREA * 40]; int h = 0, t = 0, best = -1, bd = 1 << 28;
    for (int a = 0; a < AREA; a++) { dist[a] = 1 << 28; from[a] = -1; }
    for (int a = 0; a < AREA; a++) if (brut_src[a / MW][a % MW] && brut_g[a / MW][a % MW] == BRUT_FLOOR) { dist[a] = 0; q[t++] = a; }
    while (h < t) {
        const int a = q[h++]; if (dist[a] >= bd) continue;
        for (int d = 0; d < 4; d++) {
            const int x = a % MW + DX[d], y = a / MW + DY[d]; if (!brut_in(x, y)) continue;
            const int j = y * MW + x, c = brut_g[y][x]; const bool goal = brut_dst[y][x] && c == (brink ? BRUT_BRINK : BRUT_FLOOR);
            if (goal ? !brink && !dist[a] : c != BRUT_ROCK || (brut_strict && brut_alien(x, y))) continue;
            int by = 0; for (int e = 0; e < 4 && !goal; e++) { const int X = x + 2 * DX[e], Y = y + 2 * DY[e]; by += brut_in(X, Y) && brut_g[Y][X] == BRUT_FLOOR; }
            const int v = dist[a] + (goal ? 1 : 3 + brut_noise[y][x] * 3 / 2 + 3 * by + 7 * (brut_beside(x, y, BRUT_FLOOR) > (dist[a] ? 0 : 1)));
            if (v >= dist[j]) continue;
            if (goal) { if (v < bd) { bd = v; best = j; dist[j] = v; from[j] = a; } continue; }
            if (t >= AREA * 40) break;
            dist[j] = v; from[j] = a; q[t++] = j;
        }
    }
    brut_len = 0; if (best < 0) return false;
    for (int a = brink ? best : from[best]; a >= 0 && dist[a] > 0 && brut_len < AREA; a = from[a]) brut_way[brut_len++] = a;
    return brut_len > 0;
}
static int brut_dig(int z, int task)                                /* the way becomes a passage */
{
    const int r = newroom(z, 1, false, true); for (int k = 0; k < brut_len; k++) roomcell(r, z * AREA + brut_way[k], 0);
    b_use(r, task); return r;
}
static int brut_roomat(int x, int y, int z) { const int i = ci(x, y, z); return i < 0 ? 0 : s_rm[i]; }
static void brut_mark(uint8_t m[MW][MW], int z, int room)           /* the floor cells of one room */
{
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) m[y][x] = brut_g[y][x] == BRUT_FLOOR && brut_roomat(x, y, z) == room;
}
static bool brut_vein(int z, int room, int notto, int most)         /* from this room to the nearest other one, but not to the room notto */
{
    brut_scan(z); brut_mark(brut_src, z, room); bool any = false;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { const int r = brut_roomat(x, y, z); brut_dst[y][x] = brut_g[y][x] == BRUT_FLOOR && r != room && (!notto || r != notto); any |= brut_dst[y][x]; }
    if (!any || !brut_route(false) || brut_len > most) return false;
    brut_dig(z, T_WAY); return true;
}
static int brut_first(int z, int room)                              /* the room on the other end of what was dug last */
{
    for (int k = 0; k < 2 && brut_len > 0; k++) { const int c = z * AREA + brut_way[k ? brut_len - 1 : 0]; for (int d = 0; d < 4; d++) { const int j = stepc(c, d), r = j < 0 || hard(j) ? 0 : s_rm[j]; if (r && r != room && r != s_rm[c]) return r; } }
    return 0;
}
static bool brut_two(int z, int room, int most)                     /* a way to the nearest room, and a second one, not too long, to another */
{
    if (!brut_vein(z, room, 0, AREA)) return false;
    brut_vein(z, room, brut_first(z, room), most); return true;
}
static bool brut_balcony(int z, int room)                           /* from this room to the edge of the maw */
{
    brut_scan(z); brut_mark(brut_src, z, room); int n = 0;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) { brut_dst[y][x] = brut_g[y][x] == BRUT_BRINK && (x == brut_p.mx || y == brut_p.my || ((x + y) & 1)); n += brut_dst[y][x]; }
    if (!n || !brut_route(true) || brut_len > 9) return false;
    const int r = brut_dig(z, T_WAY), a = brut_way[0]; brut_scan(z);
    for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (brut_in(x, y) && brut_g[y][x] == BRUT_BRINK) roomcell(r, ci(x, y, z), 0); }       /* broader at the edge */
    return true;
}
/* A round chamber, as large as the rock lets it be, or nothing if that is less than `least` cells; h levels high where nothing is above. sure: it is dug and its room returned; else only how large it would be */
static int brut_blob(int z, int X, int Y, int rx, int ry, int h, int least, bool sure)
{
    static int q[AREA]; int hd = 0, t = 0; const int R = 4 * rx * rx * ry * ry + 2 * rx * ry * (rx + ry); memset(brut_m, 0, sizeof brut_m);
    if (!brut_in(X, Y)) return 0;
    for (int y = Y - ry - 1; y <= Y + ry + 1; y++) for (int x = X - rx - 1; x <= X + rx + 1; x++) if (brut_in(x, y) && brut_g[y][x] == BRUT_ROCK && !brut_beside(x, y, BRUT_FLOOR)) {
        const int v = 4 * ((x - X) * (x - X) * ry * ry + (y - Y) * (y - Y) * rx * rx); brut_m[y][x] = v + (rx > 2 ? (brut_noise[y][x] - 4) * rx * ry * 2 : 0) <= R;
    }
    for (int pass = 0; pass < 3; pass++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (brut_m[y][x]) {      /* no spikes: every cell belongs to a square of four */
        #define BRUT_M(a, b) (brut_m[y + (b)][x + (a)] != 0)
        if (!((BRUT_M(1, 0) && ((BRUT_M(0, 1) && BRUT_M(1, 1)) || (BRUT_M(0, -1) && BRUT_M(1, -1)))) || (BRUT_M(-1, 0) && ((BRUT_M(0, 1) && BRUT_M(-1, 1)) || (BRUT_M(0, -1) && BRUT_M(-1, -1)))))) brut_m[y][x] = 0;
        #undef BRUT_M
    }
    if (!brut_m[Y][X]) return 0;
    brut_m[Y][X] = 2; q[t++] = Y * MW + X;
    while (hd < t) { const int a = q[hd++]; for (int d = 0; d < 4; d++) { const int x = a % MW + DX[d], y = a / MW + DY[d]; if (brut_m[y][x] == 1) { brut_m[y][x] = 2; q[t++] = y * MW + x; } } }
    if (t < least || !sure) return t < least ? 0 : t;
    bool high = h > 1; const int r = newroom(z, h, false, false);
    for (int k = 0; k < t && high; k++) { const int i = (z + 1) * AREA + q[k]; high = diggable(0, cx(i), cy(i), z + 1); for (int d = 0; d < 4 && high; d++) high = hard(stepc(i, d)) && !(s_fl[stepc(i, d)] & F_FIX); }
    for (int k = 0; k < t; k++) { roomcell(r, z * AREA + q[k], 0); if (high) roomcell(r, (z + 1) * AREA + q[k], 0); }
    s_room[r].h = high ? 2 : 1; brut_scan(z);
    return r;
}
static int brut_blobnear(int z, int x, int y, int rx, int ry, int h, int least)        /* there or somewhere close to it */
{
    int best = 0, bx = 0, by = 0;
    for (int b = -2; b < 3; b++) for (int a = -2; a < 3; a++) { const int v = 8 * brut_blob(z, x + a, y + b, rx, ry, h, least, false) - 3 * (a * a + b * b); if (v > best) { best = v; bx = x + a; by = y + b; } }
    return best > 0 ? brut_blob(z, bx, by, rx, ry, h, least, true) : 0;
}
static int brut_blobfar(int z, int rx, int ry, int h, int least, BrutSpot a, BrutSpot b)   /* where there is room, as far as can be from these two */
{
    int best = 0, bx = 0, by = 0;
    for (int k = 0; k < 40; k++) {
        const int x = 2 + b_rn(19), y = 2 + b_rn(19), n = brut_g[y][x] == BRUT_ROCK ? brut_blob(z, x, y, rx, ry, h, least, false) : 0; if (!n) continue;
        const int da = a.set ? abs(x - a.x) + abs(y - a.y) : 12, db = b.set ? abs(x - b.x) + abs(y - b.y) : 12, v = n + 3 * (da < db ? da : db) + 1;
        if (v > best) { best = v; bx = x; by = y; }
    }
    return best ? brut_blob(z, bx, by, rx, ry, h, least, true) : 0;
}
static int brut_count(int z) { int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += airy(i) && stands(i) && (s_rm[i] || (s_fl[i] & F_FIX)); return n; }
static bool brut_on(int i) { return i >= 0 && !hard(i) && stands(i) && !(s_fl[i] & F_SHUT) && (brut_g[cy(i)][cx(i)] == BRUT_FLOOR || (s_fl[i] & F_FIX)); }
static int brut_piece(int z, int a, uint8_t *seen)                  /* marks all that hangs together with cell a */
{
    static int q[AREA]; int h = 0, t = 0; seen[a] = 1; q[t++] = a;
    while (h < t) { const int c = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(c + z * AREA, d); if (brut_on(j) && !seen[j % AREA]) { seen[j % AREA] = 1; q[t++] = j % AREA; } } }
    return t;
}
static bool brut_unite(int z)                                       /* whatever does not hang together on this level gets a vein to the rest */
{
    static uint8_t seen[AREA];
    for (int guard = 0; guard < 14; guard++) {
        brut_scan(z); int all = 0, least = AREA + 1, from = -1; memset(seen, 0, sizeof seen);
        for (int a = 0; a < AREA; a++) if (brut_g[a / MW][a % MW] == BRUT_FLOOR && !seen[a] && brut_on(z * AREA + a)) { const int t = brut_piece(z, a, seen); all++; if (t < least) { least = t; from = a; } }
        if (all < 2) return true;
        memset(seen, 0, sizeof seen); brut_piece(z, from, seen);
        for (int a = 0; a < AREA; a++) { brut_src[a / MW][a % MW] = seen[a]; brut_dst[a / MW][a % MW] = brut_g[a / MW][a % MW] == BRUT_FLOOR && !seen[a]; }
        brut_strict = false; const bool found = brut_route(false); brut_strict = true;
        if (!found) { snprintf(s_why, sizeof s_why, "Ebene in zwei Teilen (%s%s %s %d) bei %d,%d,%d", brut_p.heart ? "Herz " : "", brut_p.form == BRUT_HILL ? "Huegel" : brut_p.form == BRUT_KESSEL ? "Kessel" : "Krater", z == GROUND ? "oben" : z == brut_p.zq ? "Koenigin" : z == brut_p.zg ? "Haut" : z == brut_p.zu ? "Krone" : "Ebene", least, from % MW, from / MW, z); FAIL(s_why); }
        brut_dig(z, T_WAY);
    }
    FAIL("Ebene in vielen Teilen");
}

/* ---------------------------------------------------------------- the arrival */
static int brut_steps(int d2, int peak, int first)                  /* a mound in steps: its flat top is `first` half cells wide, then one step down with every cell */
{
    int s_ = 0; while (s_ * s_ < d2 * 4) s_++;
    return s_ <= first ? peak : peak - (s_ - first + 1) / 2;
}
static int brut_top(int x, int y)                                   /* how high the flesh of the hill stands here */
{
    const int mx = brut_p.mx, my = brut_p.my, n = brut_noise[y][x], d2 = brut_d2(x, y), roof = GROUND + brut_p.high; int h, t;
    switch (brut_p.crown) {
    case BRUT_TWIN: h = brut_steps((x - mx + 4) * (x - mx + 4) + (y - my) * (y - my), 17, 3); t = brut_steps((x - mx - 4) * (x - mx - 4) + (y - my + 1) * (y - my + 1), 16, 3); if (t > h) h = t; if (abs(x - mx) < 2) h = 14; break;
    case BRUT_SPIRES: h = brut_steps(d2, 15, 7); break;
    case BRUT_BROKEN: h = brut_steps(d2, 15, 9) + (n > 6 && !brut_maw(x, y)); break;
    default: h = brut_steps(d2, 17, 5);
    }
    t = 10 + (brut_p.ys + 1 - y) / 2; if (h > t) h = t;             /* it rises away from the field, so that one sees all of it from there */
    if (y >= brut_p.f - 1 && h > roof) h = roof;
    int least = d2 <= 10 ? 14 : d2 <= (brut_p.ro + 2) * (brut_p.ro + 2) ? roof : 11 + (n > 5);
    if (brut_p.zu && (y < my || (y < my + 3 && abs(x - mx) > 3)) && d2 < 64 && least < 15) least = 15;
    return brut_lim(h, least, 18);
}
static int brut_away(int x, int y)                                  /* how many cells lie between this one and the open crater or basin */
{
    int s_ = 0; if (!brut_p.zk) { const int d2 = brut_d2(x, y); while ((s_ + 1) * (s_ + 1) <= d2) s_++; return s_ - brut_p.ro; }
    const int a = abs(x - brut_p.mx) - brut_p.rx, b = abs(y - brut_p.my) - brut_p.ry; return a > b ? a : b;
}
static void brut_thorns(int z0, int z1, int share)                  /* stumps on the steps above, against the sky */
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) for (int z = z0; z <= z1; z++) { const int i = ci(x, y, z); if (airy(i) && !s_rm[i] && hard(i - AREA) && ((x + y) & 1) && abs(x - brut_p.mx) > 1 && brut_noise[x][y] < share) b_put(x, y, z, 1, P_STATUE); }
}
static void brut_hall(void)                                         /* gallery round the maw and the air above it */
{
    const bool hill = brut_p.form == BRUT_HILL, sky = brut_p.form == BRUT_CRATER; const int high = brut_p.high;
    b_beat("Galerie", 1, 1);
    const int r = newroom(GROUND, sky ? 1 : high, sky, false);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        if (brut_maw(x, y)) { b_clear(x, y, x, y, GROUND, hill ? brut_p.broken ? 18 : 13 : sky ? 18 : 15); if (!sky && !brut_p.broken) for (int l = GROUND; l < (hill ? 14 : 16); l++) s_fl[ci(x, y, l)] = F_IN; }
        else if (brut_ring(x, y)) { if (sky) b_clear(x, y, x, y, GROUND, 18); for (int l = 0; l < (sky ? 1 : high); l++) roomcell(r, ci(x, y, GROUND + l), sky ? R_SKY : 0); }
    }
    b_use(r, T_HALL);
}
static void brut_hill(void)
{
    const int mx = brut_p.mx, my = brut_p.my, f = brut_p.f, z = GROUND;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) b_fill(x, y, x, y, z, y > f + 1 ? z + (brut_noise[y][x] > 6) : brut_top(x, y));
    /* the field before it: its edge is ragged, the foot of the hill reaches into it */
    b_beat("Ankunft", 0, 1); const int near = newroom(z, 1, true, false); b_use(near, T_NONE);
    b_beat("Galerie", 1, 1); int side[2]; for (int k = 0; k < 2; k++) { side[k] = newroom(z, 1, true, false); b_use(side[k], T_HALL); }
    int lobe = 1;
    for (int x = 1; x < 22; x++) {
        const int dx = abs(x - mx), n = brut_noise[3][x]; if (n > 5) lobe = 1 - lobe;
        if (dx > brut_p.wide) continue;
        const int from = f + 1 + (dx > 3 ? lobe : 0) + (dx > brut_p.wide - 2 ? 1 : 0), to = 21 - (dx > 4 ? brut_noise[5][x] % 2 : 0) - (dx > brut_p.wide - 2 ? 1 : 0);
        for (int y = from; y <= to; y++) { b_clear(x, y, x, y, z, 18); roomcell(dx < 4 ? near : side[x > mx], ci(x, y, z), R_SKY); }
        if (from > f + 1) b_fill(x, f + 1, x, from - 1, z, z + 1 + brut_noise[7][x] % 2);
    }
    brut_hall();
    /* the mouth */
    const int ring = my + brut_p.ro, half = brut_p.mouth == BRUT_JAW ? 2 : 1, tall = brut_p.mouth == BRUT_THROAT && brut_p.high > 2 ? 3 : 2;
    b_fill(mx - half - 1, f, mx + half + 1, f, z, z + tall);
    b_beat("Galerie", 1, 1); const int m = newroom(z, tall, false, false); b_use(m, T_NONE);
    for (int y = ring; y <= f; y++) for (int x = mx - half; x <= mx + half; x++) for (int l = 0; l < tall; l++) if (hard(ci(x, y, z + l))) roomcell(m, ci(x, y, z + l), 0);
    if (brut_p.mouth == BRUT_JAW) for (int k = -1; k < 2; k += 2) { b_fill(mx + k * 3, f + 1, mx + k * 3, f + 1, z, z + 1); b_fill(mx + k, f, mx + k, f, z + 1, z + 1); }     /* teeth from above and at the corners */
    if (brut_p.mouth == BRUT_ARCH) { b_put(mx - 2, f + 1, z, 1, P_STATUE); b_put(mx + 2, f + 1, z, 1, P_STATUE); }
    if (brut_p.mouth == BRUT_THROAT) for (int k = -1; k < 2; k += 2) b_fill(mx + 2 * k, f + 1, mx + 2 * k, f + 1, z, z + 3 + (k > 0));
    if (brut_p.crown == BRUT_SPIRES) for (int k = 0; k < 7; k++) {  /* chimneys */
        static const int SX[7] = { -3, 3, -5, 6, -7, 1, 4 }, SY[7] = { 0, 0, -3, -2, -1, -6, -5 }; const int x = mx + SX[k], y = f + SY[k], t = 15 + (k < 3 ? 0 : 1) + brut_noise[k + 9][5] % 3;
        if (!brut_in(x, y)) continue;
        for (int q = 0; q < (k < 3 ? 2 : 1); q++) if (brut_in(x + q, y - q) && !brut_maw(x + q, y - q) && !(s_fl[ci(x + q, y - q, z)] & F_SKY)) for (int l = z; l <= t - 2 * q; l++) if (!s_rm[ci(x + q, y - q, l)]) b_fill(x + q, y - q, x + q, y - q, l, l);
    }
    for (int y = f + 1; y <= brut_p.ys + 1; y++) for (int x = mx - 1; x <= mx + 1; x++) b_keep(x, y, z);
    for (int k = -1; k < 2; k += 2) switch (brut_p.yard) {
    case BRUT_LANE: for (int y = f + 2; y <= brut_p.ys - 1; y += 2) if (b_stand(mx + 3 * k, y, z)) b_put(mx + 3 * k, y, z, 1, P_STATUE); break;
    case BRUT_NESTS: {                                              /* small hills, each with a gland */
        const int x = mx + 4 * k, y = f + 3 + brut_noise[2][k + 1] % 2; if (!b_stand(x, y, z) || !b_stand(x + k, y, z) || !b_stand(x, y + 1, z) || !b_stand(x + k, y + 1, z)) break;
        b_fill(x, y, x, y + 1, z, z + 1 + brut_noise[4][k + 1] % 2); b_fill(x + k, y, x + k, y + 1, z, z + (k > 0)); b_clear(x, y + 1, x, y + 1, z, z); b_put(x, y + 1, z, 1, P_FIELD);
        break; }
    case BRUT_NEEDLES: for (int q = 0; q < 3; q++) { const int x = mx + k * (3 + (q * 2 + brut_noise[6][q]) % 5), y = f + 2 + q * 2; if (b_stand(x, y, z) && b_stand(x, y + 1, z) && b_stand(x, y - 1, z)) b_fill(x, y, x, y, z, z + 1 + brut_noise[q + 1][k + 8] % 4); } break;
    default: ;
    }
    b_start(mx - 1, brut_p.ys, mx + 1, brut_p.ys + 1, z, 0);
}
static int brut_edge(int x, int y)                                  /* the walls round a crater or basin go back in steps, like the rows of a theatre */
{
    const int e = brut_away(x, y), n = brut_noise[y][x], z = brut_p.zk ? 10 : 11;
    if (brut_p.zu && e > 1 && abs(x - brut_p.mx) > 2) return 15 + (n > 5);
    return brut_lim(z + (e < 1 ? 1 : e > 4 ? 4 : e) + (e > 1 && n > 5), 11, 16);
}
static void brut_shelf(void)                                        /* one stands on the edge of the maw itself, under the sky or under a dome */
{
    const int mx = brut_p.mx, z = GROUND; const bool sky = brut_p.form == BRUT_CRATER;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) b_fill(x, y, x, y, z, sky ? brut_edge(x, y) : 17);
    if (sky) brut_thorns(13, 15, 4);
    brut_hall();
    const int y0 = brut_p.my + brut_p.ro, y1 = brut_p.ys + 2, half = b_by(3, 4, 6, want.size), high = sky ? 1 : brut_p.zu ? 2 : 3;
    b_beat("Ankunft", 0, 1); const int r = newroom(z, high, sky, false); b_use(r, T_NONE);
    for (int y = y0; y <= y1 && y < 22; y++) for (int x = mx - half; x <= mx + half; x++) {
        const int dx = abs(x - mx); if (!brut_in(x, y) || s_rm[ci(x, y, z)] || brut_maw(x, y) || (dx == half && (y == y0 || y == y1 || brut_noise[y][x] > 5)) || (dx == half - 1 && y == y1 && brut_noise[y][x] > 3)) continue;
        if (sky) b_clear(x, y, x, y, z, 18);
        for (int l = 0; l < high; l++) roomcell(r, ci(x, y, z + l), sky ? R_SKY : 0);
    }
    for (int y = y0; y <= brut_p.ys + 1; y++) for (int x = mx - 1; x <= mx + 1; x++) b_keep(x, y, z);
    for (int k = -1; k < 2; k += 2) { const int x = mx + k * (3 + brut_rn(half - 2)), y = y0 + brut_rn(2); if (brut_rn(4) && b_stand(x, y, z)) b_put(x, y, z, 1, P_STATUE); }
    b_start(mx - 1, brut_p.ys, mx + 1, brut_p.ys + 1, z, 0);
}
static bool brut_bowl(int x, int y) { const int a = brut_p.rx, b = brut_p.ry, dx = x - brut_p.mx, dy = y - brut_p.my; return 4 * (dx * dx * b * b + dy * dy * a * a) + (brut_noise[y][x] - 4) * a * b <= 4 * a * a * b * b + 2 * a * b * (a + b) && abs(dx) <= a && abs(dy) <= b; }
static void brut_kessel(void)                                       /* a sunken basin under the sky, one looks down into it */
{
    const int mx = brut_p.mx, my = brut_p.my, z = GROUND, zk = brut_p.zk, dz = z - zk, y0 = my + brut_p.ry + 1;
    for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) b_fill(x, y, x, y, z, y > y0 ? 12 + (brut_noise[y][x] > 4) + (brut_p.zu ? 2 : 0) : brut_edge(x, y));
    brut_thorns(12, 14, 4);
    b_beat("Kessel", 2, 1); const int r = newroom(zk, dz, true, false); b_use(r, T_HALL);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (brut_bowl(x, y)) { b_clear(x, y, x, y, zk, 18); for (int l = 0; l < dz; l++) roomcell(r, ci(x, y, zk + l), R_SKY); }
    b_beat("Ankunft", 0, 1); const int s = newroom(z, 1, true, false); b_use(s, T_NONE); const int half = b_by(3, 4, 5, want.size);
    for (int y = y0; y <= y0 + 3 && y < 22; y++) for (int x = mx - half - 1; x <= mx + half + 1; x++) if (brut_in(x, y) && !(abs(x - mx) > half && (y != y0 + 1))) { b_clear(x, y, x, y, z, 18); roomcell(s, ci(x, y, z), R_SKY); }
    /* along the wall down: on one side a flight of steps, on larger maps on both */
    const int e = brut_rn(2);
    for (int k = 0; k < 2; k++) {
        const int x = mx + (k == e ? 3 : -3), y = my + brut_p.ry - 2 * dz + 1; if (k && !want.size) break;
        b_clear(x, y - 1, x, my + brut_p.ry, zk, 18); b_stairs(x, y, zk, 2, dz); if (!s_rm[ci(x, y - 1, zk)]) roomcell(r, ci(x, y - 1, zk), R_SKY);
        if (!k) { brut_p.in[1] = (BrutSpot){ x, y - 1, true }; brut_p.out[0] = (BrutSpot){ x, my + brut_p.ry + 1, true }; }
    }
    static uint8_t seen[AREA], one[AREA]; memset(seen, 0, sizeof seen); brut_scan(zk);      /* corners that the steps have cut off are rock again */
    for (int a = 0; a < AREA; a++) if (brut_g[a / MW][a % MW] == BRUT_FLOOR && !seen[a]) {
        const int t = brut_piece(zk, a, seen); if (t > 12) continue;
        memset(one, 0, sizeof one); brut_piece(zk, a, one); for (int k = 0; k < AREA; k++) if (one[k] && !(s_fl[zk * AREA + k] & F_FIX)) b_fill(k % MW, k / MW, k % MW, k / MW, zk, 12);
    }
    for (int y = y0; y <= brut_p.ys + 1; y++) for (int x = mx - 1; x <= mx + 1; x++) b_keep(x, y, z);
    b_start(mx - 1, brut_p.ys, mx + 1, brut_p.ys + 1, z, 0);
}

/* ---------------------------------------------------------------- the maw, the exit and the gullet */
static void brut_gate(int s, int x, int y, int z, int d, int sign) { brut_p.seal[s] = b_lock(brut_p.what[s], x, y, z, d); b_beside(x, y, z, d, sign); }
static void brut_shaft(void)
{
    const int mx = brut_p.mx, my = brut_p.my, top = (brut_p.zk ? brut_p.zk : GROUND) - 1, skin = brut_p.zg - 1;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (brut_maw(x, y)) { if (top >= brut_p.zg) b_clear(x, y, x, y, brut_p.zg, top); b_clear(x, y, x, y, skin, skin); C1[ci(x, y, top + 1)] &= ~M_FLOOR; }
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (brut_maw(x, y)) b_put(x, y, skin, 1, P_FIELD);      /* the skin: one walks on it */
    if (brut_p.heart) {                                             /* the heart on its stalk */
        const int look = brut_rn(3), roof = brut_p.broken ? 16 : brut_p.form == BRUT_HILL ? 14 : 15;
        b_clear(mx, my, mx, my, skin, skin); b_fill(mx, my, mx, my, skin, 10); b_fill(mx - 1, my - 1, mx + 1, my, 10, 10); b_fill(mx, my + 1, mx, my + 1, 10, 10); b_fill(mx - 1, my - 1, mx + 1, my, GROUND, look == 1 ? 12 : 13);
        if (look != 1) b_fill(mx, my - 1, mx, my, 14, roof);
        for (int l = 8; l > skin; l -= 2) { b_clear(mx, my, mx, my, l, l); b_put(mx, my, l, 1, P_FIELD); }
        if (look == 0) { b_clear(mx, my, mx, my, 13, 13); b_put(mx, my, 13, 1, P_FIELD); }
        else if (look == 1) { b_put(mx, my, 13, 2, P_FIELD); b_put(mx - 1, my, 13, 1, P_STATUE); b_put(mx + 1, my, 13, 1, P_STATUE); }      /* open above, with thorns */
        else for (int k = -1; k < 2; k += 2) { b_clear(mx + k, my, mx + k, my, 12, 13); b_put(mx + k, my, 12, 2, P_FIELD); }
        b_exit(mx, my, GROUND, 2); b_floor(mx, my + 1, mx, my + 1, GROUND); b_shut(mx, my + 1, mx, my + 1, GROUND);
        brut_p.seal[0] = b_lock(LK_FLOOR, mx, my + 3, GROUND, 0);
    }
    if (brut_p.strand == 1) b_put(mx, my, skin + 1, top + 1 - skin, P_FIELD);
    if (brut_p.strand == 2) for (int k = -1; k < 2; k += 2) b_put(mx + 2 * k, my, skin + 1, (brut_p.form == BRUT_CRATER ? 12 : brut_p.form == BRUT_HILL ? brut_p.broken ? 15 : 13 : 15) - skin, P_FIELD);
}
static void brut_wallgate(void)                                     /* the exit in the far wall */
{
    if (brut_p.heart) return;
    const int x = brut_p.mx, z = brut_p.ze; int y = brut_p.my - (brut_p.zk ? brut_p.ry : brut_p.ro) - 1;
    for (int k = 0; k < 3 && !b_solid(x, y, z); k++) y--;
    while (y < brut_p.my && b_solid(x, y + 1, z)) y++;
    b_fill(x - 2, y - 2, x + 2, y, z, z + 2); for (int k = 1; k < 4; k++) for (int q = -1; q < 2; q++) if (b_stand(x + q, y + k, z)) b_keep(x + q, y + k, z);
    if (brut_p.outer) { brut_gate(2, x, y, z, 0, SG_EXIT); b_way(x, y - 1, x, y - 1, z, 0); b_shut(x, y - 1, x, y - 1, z); y -= 2; }
    brut_gate(0, x, y, z, 0, SG_EXIT);
    b_exit(x, y - 1, z, 2);
    const int g0 = 3 + brut_rn(2), more = brut_rn(2), g1 = g0 + 1 + more + brut_rn(2) * 9; if (brut_p.zk) for (int k = -1; k < 2; k += 2) for (int q = g0; q <= g1 && q < 7; q += g1 - g0) {      /* gills in the wall beside it */
        int Y = brut_p.my; while (Y > 2 && !b_solid(x + k * q, Y, z)) Y--;
        if (b_solid(x + k * q, Y, z) && b_solid(x + k * q, Y - 1, z) && b_solid(x + k * q, Y, z + 1) && b_open(x + k * q, Y + 1, z)) { b_clear(x + k * q, Y, x + k * q, Y, z, z + 1); b_put(x + k * q, Y, z, 2, P_FIELD); }
    }
}
static void brut_gullet(void)                                       /* the way back up: it opens only from within */
{
    const int a = brut_p.side, ly = brut_p.ly, lx = brut_p.lx, z = brut_p.ze, n = 1, tx = lx - n * DX[a], x = tx - DX[a];
    b_beat("Ankunft", 0, 1);
    b_use(b_way(tx, ly, lx - DX[a], ly, z, 0), T_NONE);
    for (int k = 1; k < 6 && b_solid(x - k * DX[a], ly, z); k++) b_use(b_way(x - k * DX[a], ly, x - k * DX[a], ly, z, 0), T_NONE);
    b_oneway(x, ly, z, (a + 2) & 3); b_beside(x, ly, z, a, SG_HOLD);
    b_lift(lx, ly, brut_p.zq, z, (a + 2) & 3, (a + 2) & 3);
}

/* ---------------------------------------------------------------- the queen */
static bool brut_byshaft(int x, int y, int z) { const int i = ci(x, y, z); bool by = s_lf[i] != 0 || (s_fl[i] & F_FIX); for (int d = 0; d < 4; d++) { const int j = stepc(i, d); by |= j >= 0 && s_lf[j]; } return by; }
static bool brut_queen(void)
{
    const int z = brut_p.zq, mx = brut_p.mx, my = brut_p.my, a = brut_p.side, v = brut_p.vest, qx = brut_p.qx, qy = brut_p.qy, rx = brut_p.qrx, ry = brut_p.qry, size = want.size;
    b_beat("Koenigin", 4, 1);
    const int r = newroom(z, 2, false, false), court = brut_p.pit ? r : newroom(z, 2, false, false); b_use(r, T_HALL); b_use(court, T_GUARD);      /* those round the throne are the strong ones */
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const int d = 4 * ((x - qx) * (x - qx) * ry * ry + (y - qy) * (y - qy) * rx * rx) + (brut_noise[y][x] - 4) * rx * ry;
        if (!((d <= 4 * rx * rx * ry * ry + 2 * rx * ry * (rx + ry) && abs(x - qx) <= rx && abs(y - qy) <= ry) || brut_d2(x, y) < 14) || brut_byshaft(x, y, z)) continue;
        for (int l = 0; l < 2; l++) roomcell(brut_d2(x, y) <= 10 && !brut_p.pit ? court : r, ci(x, y, z + l), 0);
    }
    /* the throne under the maw, light above it */
    b_fill(mx, my, mx, my, z, z); b_put(mx, my, z + 1, 1, P_FIELD);
    { int x = brut_p.lx - DX[a]; const int y = brut_p.ly; b_way(x, y, x, y, z, 0); while (x != mx && !s_rm[ci(x - DX[a], y, z)]) { x -= DX[a]; b_way(x, y, x, y, z, 0); } }
    /* the neck to the antechamber */
    int x = mx, y = my; while (s_rm[ci(x, y, z)] || (x == mx && y == my)) { x += DX[v]; y += DY[v]; if (!brut_in(x, y)) FAIL("Halle bis an den Rand"); }
    const int inner = brut_p.nseal - 1 - brut_p.outer, d = (v + 2) & 3; int gx = x, gy = y;
    if (inner > 1) { if (!brut_in(x + 4 * DX[v], y + 4 * DY[v])) FAIL("kein Platz fuer die Vorkammer"); b_way(x + DX[v], y + DY[v], x + DX[v], y + DY[v], z, 0); gx = x + 2 * DX[v]; gy = y + 2 * DY[v]; }
    for (int Y = 1; Y < 22; Y++) for (int X = 1; X < 22; X++) if (s_rm[ci(X, Y, z)]) b_shut(X, Y, X, Y, z);
    brut_scan(z);
    const int ax = gx + DX[v], ay = gy + DY[v]; b_beat("Vorkammer", 0, 3); const int room = newroom(z, 1, false, false); b_use(room, T_REST);
    for (int q = 0; q <= (size ? 2 : 1); q++) for (int s = -3; s <= 3; s++) {      /* it lies across the neck */
        const int X = ax + q * DX[v] + (v & 1 ? 0 : s), Y = ay + q * DY[v] + (v & 1 ? s : 0); if (!brut_in(X, Y) || abs(s) > (q == 0 ? 1 : 2 + (size > 0)) || !hard(ci(X, Y, z)) || brut_g[Y][X] == BRUT_TABOO) continue;
        roomcell(room, ci(X, Y, z), 0);
    }
    if (!brut_in(ax, ay) || !s_rm[ci(ax, ay, z)]) FAIL("keine Vorkammer");
    if (inner > 0) brut_gate(1, gx, gy, z, d, SG_LOCK); else { b_arch(gx, gy, z, d); b_beside(gx, gy, z, d, SG_WARN); }
    if (inner > 1) brut_gate(2, x, y, z, d, SG_LOCK);
    brut_p.out[brut_p.nfl] = (BrutSpot){ ax, ay, true };
    if (brut_p.pit) {
        b_beat("Koenigin", 4, 1); const int p = newroom(z - 1, 3, false, false); b_use(p, T_GUARD);
        b_clear(mx, my, mx, my, z, z); b_clear(mx, my, mx, my, z + 1, z + 1);
        for (int Y = my - 3; Y <= my + 3; Y++) for (int X = mx - 3; X <= mx + 3; X++) if (brut_in(X, Y) && brut_d2(X, Y) <= 10 && (s_rm[ci(X, Y, z)] == r || (X == mx && Y == my))) for (int l = 0; l < 3; l++) { const int i = ci(X, Y, z - 1 + l); roomcell(p, i, 0); if (l) C1[i] &= ~M_FLOOR; }
        b_fill(mx, my, mx, my, z - 1, z - 1); b_put(mx, my, z, 2, P_FIELD);
        const int e = v & 1 ? 0 : 1; int n = 0; for (int k = 0; k < 2; k++) { const int q = e + 2 * k; if (b_stand(mx + 4 * DX[q], my + 4 * DY[q], z)) { b_stairs(mx + 2 * DX[q], my + 2 * DY[q], z - 1, q, 1); n++; } }
        if (!n) FAIL("Grube ohne Treppe");
    }
    if (brut_p.pool) {                                              /* to both sides of the throne */
        const int deep = 1 + (size > 0 || want.water > 1) + (size == 2 && want.water > 1); int n = 0; const bool w = v & 1;
        for (int k = 0; k < 2; k++) {
            const int o = k ? 2 : -1 - deep, x0 = w ? mx - 2 : mx + o, x1 = w ? mx + 2 : x0 + deep - 1, y0 = w ? my + o : my - 2, y1 = w ? y0 + deep - 1 : my + 2;
            bool ok = true; for (int Y = y0; Y <= y1; Y++) for (int X = x0; X <= x1; X++) ok = ok && brut_in(X, Y) && (s_rm[ci(X, Y, z)] == r || s_rm[ci(X, Y, z)] == court) && b_stand(X, Y, z) && hard(ci(X, Y, z - 1));
            if (!ok) continue;
            b_beat("Koenigin", 4, 1); b_use(b_pool(x0, y0, x1, y1, z, brut_p.pool), T_POOL); n++;
            if (w) { const bool up = b_stand(x1 + 1, y0, z); b_poolsteps(up ? x1 + 1 : x0 - 1, y0, z, up ? 1 : 3); } else { const bool up = b_stand(x0, y1 + 1, z); b_poolsteps(x0, up ? y1 + 1 : y0 - 1, z, up ? 2 : 0); }
        }
        if (!n) FAIL("kein Platz fuer die Becken");
    }
    for (int l = z - 1; l <= z; l++) for (int Y = 1; Y < 22; Y++) for (int X = 1; X < 22; X++) { const int i = ci(X, Y, l); if (i >= 0 && s_rm[i] && s_rm[i] != room && !hard(i)) b_shut(X, Y, X, Y, l); }
    return true;
}

/* ---------------------------------------------------------------- the floors */
static bool brut_cellfree(int x, int y) { for (int k = 0; k < 4; k++) if (!brut_in(x + (k & 1), y + (k >> 1)) || brut_g[y + (k >> 1)][x + (k & 1)] != BRUT_ROCK || brut_beside(x + (k & 1), y + (k >> 1), BRUT_FLOOR)) return false; return true; }
static bool brut_touch(const int *a, const int *b) { const int dx = abs(a[0] - b[0]), dy = abs(a[1] - b[1]); return (dx == 3 && !dy) || (dy == 3 && dx == 1); }
static bool brut_break(int r, int z, const int *a, const int *b, int row)               /* the wall between two cells of the comb: one opening */
{
    const int dx = b[0] - a[0], dy = b[1] - a[1], x = dy ? (dx > 0 ? b[0] : a[0]) : a[0] + (dx > 0 ? 2 : -1), y = dy ? a[1] + (dy > 0 ? 2 : -1) : a[1] + row;
    if (!dy && (!hard(ci(x, a[1], z)) || !hard(ci(x, a[1] + 1, z)))) return false;
    if (!hard(ci(x, y, z)) || brut_g[y][x] == BRUT_TABOO) return false;
    roomcell(r, ci(x, y, z), 0); return true;
}
static bool brut_combs(int z, int target)                           /* honeycombs: cells of four, every row shifted by half, most of the walls between them broken through */
{
    int best = 0, bx = 0, by = 0, bq = 0; const int most = brut_lim(target / 6, 6, 20);
    #define BRUT_SIDE(q) ((x - brut_p.mx) * DX[q] + (y - brut_p.my) * DY[q] < 0)
    for (int q = 0; q < 4; q++) for (int o = 0; o < 9; o++) {       /* to which side of the maw, and where the lattice begins */
        int n = 0; for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) { const int x = 1 + o % 3 + 3 * i + (j & 1), y = 1 + o / 3 + 3 * j; n += x < 21 && y < 21 && !BRUT_SIDE(q) && brut_cellfree(x, y); }
        const int v = 4 * n + brut_noise[q][o]; if (v > best) { best = v; bx = o % 3; by = o / 3; bq = q; }
    }
    int cell[49][3], n = 0; b_beat("Brutkammern", 3, 2);
    for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) { const int x = 1 + bx + 3 * i + (j & 1), y = 1 + by + 3 * j; if (x < 21 && y < 21 && !BRUT_SIDE(bq) && brut_cellfree(x, y)) { cell[n][0] = x; cell[n][1] = y; cell[n++][2] = 0; } }
    #undef BRUT_SIDE
    if (n < 5) return false;
    /* from the first cell on, always one that touches: one piece, not more than wanted */
    int have = 1; const int num = b_rn(n), r = newroom(z, 1, false, false); cell[num][2] = 1; b_use(r, T_HALL);
    for (int k = 0; k < 4; k++) roomcell(r, ci(cell[num][0] + (k & 1), cell[num][1] + (k >> 1), z), 0);
    for (int guard = 0; guard < 500 && have < most; guard++) {
        const int a = b_rn(n), b = b_rn(n); if (!cell[a][2] || cell[b][2] || !brut_touch(cell[a], cell[b]) || !brut_break(r, z, cell[a], cell[b], guard & 1)) continue;
        cell[b][2] = 1; have++; for (int k = 0; k < 4; k++) roomcell(r, ci(cell[b][0] + (k & 1), cell[b][1] + (k >> 1), z), 0);
    }
    for (int a = 0; a < n; a++) for (int b = 0; b < a; b++) if (cell[a][2] && cell[b][2] && brut_touch(cell[a], cell[b]) && b_pct(45)) brut_break(r, z, cell[a], cell[b], a & 1);
    return brut_two(z, r, 16);
}
static void brut_sprout(int r, int share)                           /* stumps in a room, as they grow: here and there, never so that they close a way */
{
    const Room *q = &s_room[r]; const int z = q->z; int n = 0; for (int i = z * AREA; i < (z + 1) * AREA; i++) n += s_rm[i] == r; n /= share;
    for (int t = 0; t < 200 && n > 0; t++) {
        const int x = q->x0 + b_rn(q->x1 - q->x0 + 1), y = q->y0 + b_rn(q->y1 - q->y0 + 1); bool ok = s_rm[ci(x, y, z)] == r && !(s_fl[ci(x, y, z)] & F_KEEP);
        for (int b = -1; b < 2 && ok; b++) for (int a = -1; a < 2 && ok; a++) { const int i = ci(x + a, y + b, z); ok = i >= 0 && airy(i) && stands(i) && !wetc(i) && s_rm[i] && !(s_fl[i] & F_FIX); }
        if (ok) { b_put(x, y, z, 1, P_STATUE); n--; }
    }
}
static bool brut_floor(int f)
{
    static const int OX[8] = { 0, 5, 7, 5, 0, -5, -7, -5 }, OY[8] = { -7, -5, 0, 5, 7, 5, 0, -5 };
    const int z = brut_p.z[f], h = brut_p.h[f], mx = brut_p.mx, my = brut_p.my, target = brut_p.want[f], turn = b_rn(8); const bool skin = z == brut_p.zg;
    brut_grain(); brut_scan(z);
    if (skin) {                                                     /* a walk round the skin, on one side it is broken off */
        b_beat("Haut", 2, 1); const int r = newroom(z, 1, false, false), miss = b_rn(4); b_use(r, T_HALL);
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
            const int i = ci(x, y, z); if (brut_maw(x, y)) { if (airy(i)) { s_rm[i] = (uint8_t)r; s_fl[i] |= F_IN; } continue; }
            int k = 0; for (int d = 0; d < 4; d++) k += brut_maw(x + DX[d], y + DY[d]);
            if (k && hard(i) && brut_g[y][x] != BRUT_TABOO && !((x - mx) * DX[miss] + (y - my) * DY[miss] > 1 && brut_noise[y][x] < 6)) roomcell(r, i, 0);
        }
        Room *q = &s_room[r]; if (q->x0 > mx - brut_p.r) q->x0 = mx - brut_p.r; if (q->x1 < mx + brut_p.r) q->x1 = mx + brut_p.r; if (q->y0 > my - brut_p.r) q->y0 = my - brut_p.r; if (q->y1 < my + brut_p.r) q->y1 = my + brut_p.r;
        brut_scan(z);
    }
    int plan = brut_p.plan[f]; if (plan == BRUT_COMBS && !brut_combs(z, target)) plan = BRUT_CHAMBERS;
    switch (plan) {
    case BRUT_COMBS: break;
    case BRUT_CHAMBERS: {
        const int k = brut_lim(target / 32 + 1, target < 45 ? 2 : 3, 5), big = target / k > 24; int c[6] = { 0 }, m = 0;
        b_beat("Brutkammern", 3, 2);
        for (int q = 0; q < k; q++) { const int o = (turn + q * 8 / k) & 7, r = brut_blobnear(z, brut_lim(mx + OX[o], 3, 19), brut_lim(my + OY[o], 3, 19), 2 + (big && (q & 1)), 2 + big, h, 9); if (r) { b_use(r, q & 1 ? T_NEST : T_HALL); c[m++] = r; } }
        b_beat("Gaenge", 1, 1);
        for (int q = 0; q < m && m > 1; q++) {                      /* round and round the maw */
            brut_scan(z); brut_mark(brut_src, z, c[q]); brut_mark(brut_dst, z, c[(q + 1) % m]); if (!(m == 2 && q) && brut_route(false) && brut_len < 22) brut_dig(z, T_WAY);
        }
        break; }
    case BRUT_VEINS: {
        int c[12] = { 0 }, m = 0; const int k = brut_lim(target / 11, 4, 11); b_beat("Haut", 2, 1);
        for (int t = 0; t < 60 && m < k; t++) {
            const int x = 2 + b_rn(18), y = 2 + b_rn(18); bool near = false; for (int q = 0; q < m; q++) { const Room *p = &s_room[c[q]]; near |= abs(p->x0 - x) + abs(p->y0 - y) < 6; }
            const int r = near ? 0 : brut_blob(z, x, y, 1, 1 + (m & 1), 1, 4, true); if (r) { b_use(r, m % 3 == 2 ? T_STORE : T_NEST); c[m++] = r; }
        }
        for (int q = 0; q < m; q++) brut_two(z, c[q], 12);
        break; }
    case BRUT_GARDEN: {
        int best = 0, bx = 0, by = 0; const int rx = target > 110 ? 5 : 4, ry = target > 130 ? 5 : target > 70 ? 4 : 3; b_beat("Sporengarten", 2, 2);
        for (int t = 0; t < 40; t++) { const int x = 3 + b_rn(17), y = 3 + b_rn(17), v = brut_blob(z, x, y, rx, ry, h, 14, false); if (v > best) { best = v; bx = x; by = y; } }
        const int r = best ? brut_blob(z, bx, by, rx, ry, h, 14, true) : 0; if (r) { b_use(r, T_HALL); brut_two(z, r, 20); brut_sprout(r, 9); }
        break; }
    default:
        if (!skin) {
            b_beat("Haut", 2, 1); const int r = newroom(z, 1, false, false), gap = b_rn(4), far = brut_p.r > 2 ? 21 : brut_p.r > 1 ? 13 : 8; b_use(r, T_HALL);
            for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (!brut_maw(x, y) && brut_d2(x, y) <= far && hard(ci(x, y, z)) && brut_g[y][x] != BRUT_TABOO && (x - mx) * DX[gap] + (y - my) * DY[gap] <= brut_p.r) roomcell(r, ci(x, y, z), 0);
            brut_scan(z);
        }
        b_beat("Brutkammern", 3, 2);
        for (int q = 0; q < (target < 45 ? 2 : 3); q++) { const int o = (turn + q * 3) & 7, r = brut_blobnear(z, brut_lim(mx + OX[o], 3, 19), brut_lim(my + OY[o], 3, 19), 2, 2, h, 8); if (r) { b_use(r, q ? T_NEST : T_STORE); brut_two(z, r, 14); } }
    }
    b_beat("Gaenge", 1, 1);
    if (!skin && plan != BRUT_RING) {                               /* one place or two from which one looks into the maw */
        int c = 0; for (int k = 0; k < 12 && c < 1 + (want.size > 0); k++) { const int r = s_nroom - b_rn(brut_lim(s_nroom, 1, 9)); if (r > 0 && s_room[r].z == z && !s_room[r].way) c += brut_balcony(z, r); }
    }
    return brut_unite(z);
}
static bool brut_crown(void)                                        /* rooms in the top of the hill, with glowing windows to the maw */
{
    static const int OX[8] = { 0, 4, 6, 4, 0, -4, -6, -4 }, OY[8] = { -5, -4, 0, 4, 5, 4, 0, -4 };
    const int z = brut_p.zu, mx = brut_p.mx, my = brut_p.my, turn = b_rn(8), k = b_by(1 + (want.levels < 2), 3, 4, want.size); int c[4] = { 0 }, m = 0; if (!z) return true;
    b_beat("Krone", 2, 2); brut_grain(); brut_scan(z);
    for (int t = 0; t < 8 && m < k; t++) { const int o = (turn + t * 3) & 7, r = brut_blobnear(z, brut_lim(mx + OX[o], 3, 19), brut_lim(my + OY[o], 3, 18), 1 + (want.size > 0), 1 + (m & 1 || !want.size), 1, want.size ? 4 : 6); if (r) { b_use(r, m & 1 ? T_STORE : T_NEST); if (!m) { const Room *w = &s_room[r]; b_box((w->x0 + w->x1) / 2, (w->y0 + w->y1) / 2, z, 0, 0); } c[m++] = r; } }      /* nobody climbs up here for nothing */
    if (m < 1) FAIL("keine Krone");
    for (int q = 0; q < m; q++) brut_two(z, c[q], 14);
    for (int q = 0, w = 0; q < m && w < 2; q++) {                   /* a window at the end of a short way */
        brut_scan(z); brut_mark(brut_src, z, c[q]); for (int y = 0; y < MW; y++) for (int x = 0; x < MW; x++) brut_dst[y][x] = brut_g[y][x] == BRUT_BRINK && brut_beside(x, y, BRUT_FLOOR) == 0;
        if (!brut_route(true) || brut_len > 7 || brut_len < 2) continue;
        const int a = brut_way[0]; brut_dig(z, T_WAY); b_put(a % MW, a / MW, z, 1, P_FIELD); w++;
    }
    return brut_unite(z);
}
static int brut_walk(int z, BrutSpot a, int x, int y)               /* how many steps it is on this level; 99 = no way, or nothing is known */
{
    static int dist[AREA], q[AREA]; int h = 0, t = 0; if (!a.set) return 99;
    for (int k = 0; k < AREA; k++) dist[k] = -1;
    dist[a.y * MW + a.x] = 0; q[t++] = a.y * MW + a.x;
    while (h < t) { const int c = q[h++]; if (c == y * MW + x) return dist[c]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + c, d); if (j >= 0 && !hard(j) && stands(j) && dist[j % AREA] < 0) { dist[j % AREA] = dist[c] + 1; q[t++] = j % AREA; } } }
    return 99;
}
/* what may not be: the crown open to the maw (one could jump over to the heart), a hole in the floor beside the door of the gullet (one could jump through it) */
static bool brut_sealed(int z)
{
    if (z == brut_p.zu) for (int i = (z - 1) * AREA; i < (z + 1) * AREA; i++) if (airy(i) && (s_fl[i] & F_FIX || (s_rm[i] && cz(i) == z))) for (int d = 0; d < 8; d++) { static const int EX[8] = { 0, 1, 0, -1, 1, 1, -1, -1 }, EY[8] = { -1, 0, 1, 0, -1, 1, 1, -1 }; const int j = ci(cx(i) + EX[d], cy(i) + EY[d], cz(i)); if (j >= 0 && !hard(j) && kind(j) < 0 && !s_rm[j] && !(s_fl[j] & F_FIX)) return false; }
    if (z == brut_p.ze) for (int b = -3; b < 4; b++) for (int a = -3; a < 4; a++) { const int i = ci(brut_p.lx - 2 * DX[brut_p.side] + a, brut_p.ly + b, z); if (i >= 0 && airy(i) && !stands(i) && (s_fl[i] & F_FIX) && !s_lf[i]) return false; }
    return true;
}
/* two ways from one level to the next; the first as far as can be from where one came in. A foot that finds no way to the rest is taken back */
static bool brut_climb(int f, int zlow, int zhigh, BrutSpot from)
{
    BrutSpot first = { 0, 0, false }; const bool up = zlow == GROUND; b_beat("Gaenge", 1, 1);
    for (int way = 0; way < 2; way++) {
        const BrutSpot a = way ? first : from; int x0 = 1, y0 = 1, x1 = 21, y1 = 21; bool ok = false; int lx = 0, ly = 0, hx = 0, hy = 0;
        if (a.set) { if (abs(a.x - 11) >= abs(a.y - 11)) { if (a.x < 11) x0 = 12; else x1 = 10; } else if (a.y < 11) y0 = 12; else y1 = 10; }
        if (way && !want.size && b_cells() > 450) break;            /* small maps with many levels have no room for a second way everywhere */
        b_save(0);
        for (int t = 0; t < (way ? 5 : 14) && !ok; t++) {
            const bool all = t > 3; const int X0 = all ? 1 : x0, Y0 = all ? 1 : y0, X1 = all ? 21 : x1, Y1 = all ? 21 : y1; const unsigned how = t == 0 ? 0 : t % 3 == 1 ? CL_LOW : t % 3 == 2 ? CL_LOW | CL_HIGH : CL_HIGH;
            if (way ? s_nlift < 3 && t % 2 == 0 : t > 11 || (up && t > 3 && t % 2)) ok = b_findshaft(X0, Y0, X1, Y1, zlow, zhigh, how, &lx, &ly, &hx, &hy); else ok = b_findclimb(X0, Y0, X1, Y1, zlow, zhigh, how, &lx, &ly, &hx, &hy);
            if (ok && !(brut_sealed(zhigh) && brut_sealed(zlow) && brut_unite(zlow) && brut_unite(zhigh) && (up || (way ? t > 3 && want.size < 2 : t > 8) || brut_walk(zhigh, from, hx, hy) >= b_by(11, 14, 25, want.size)))) { ok = false; b_undo(0); }
        }
        if (!ok) { if (way) break; snprintf(s_why, sizeof s_why, "kein Weg von Ebene %d nach %d (%s)", zhigh, zlow, brut_p.form == BRUT_HILL ? "Huegel" : brut_p.form == BRUT_KESSEL ? "Kessel" : "Krater"); FAIL(s_why); }
        if (!way) { first = (BrutSpot){ up ? lx : hx, up ? ly : hy, true }; if (!up) { brut_p.out[f] = (BrutSpot){ hx, hy, true }; brut_p.in[f + 1] = (BrutSpot){ lx, ly, true }; } }
    }
    return true;
}

/* ---------------------------------------------------------------- the knots */
static void brut_solve(int s, int x, int y, int z, int d) { if (brut_p.what[s] == LK_KEY) b_key(brut_p.seal[s], x, y, z); else b_press(brut_p.seal[s], x, y, z, d); }
static bool brut_track(int z, Spot *s)                              /* room for a lane for a crate */
{
    for (int t = 0; t < 6; t++) {
        if (!b_spot(1, 1, 21, 21, z, 1, 5, s)) return false;
        bool ok = true; for (int k = 0; k < 7; k++) { const int x = s->x + k * DX[s->d], y = s->y + k * DY[s->d]; ok = ok && b_solid(x, y, z - 1) && !(s_fl[b_abs(x, y, z)] & F_FIX); }
        if (ok) return true;
    }
    return false;
}
static void brut_lane(int z, Spot *s)                               /* behind a door, for no stone goes through a door: carried off it would be a step up somewhere else */
{
    const int dx = DX[s->d], dy = DY[s->d], x = s->x, y = s->y; b_use(b_way(x + dx, y + dy, x + 5 * dx, y + 5 * dy, z, 0), T_NONE);
    b_door(x, y, z, s->d); b_beside(x, y, z, s->d, SG_PUSH); s->x += dx; s->y += dy; for (int k = 0; k < 5; k++) b_keep(s->x + k * dx, s->y + k * dy, z);
}
static void brut_lay(int l, int z, const Spot *s) { b_crates(l, s->x, s->y, z, s->d, 3); brut_p.lane = true; }
static bool brut_knot(int s)                                        /* a chamber at the far end of its floor, two ways to it */
{
    const int f = brut_p.at[s], z = f == -1 ? brut_p.zu : f == -2 ? GROUND : brut_p.z[f]; const BrutSpot none = { 0, 0, false }, a = f >= 0 ? brut_p.in[f + 1] : f == -2 ? brut_p.in[0] : none, b = f >= 0 ? brut_p.out[f + 1] : none; Spot sp;
    if (f >= 0 && want.puzzles > 1 && !brut_p.lane && brut_p.what[s] != LK_KEY && brut_track(z, &sp)) { b_beat("Nervenknoten", 4, 1); brut_lane(z, &sp); brut_lay(brut_p.seal[s], z, &sp); return true; }
    brut_grain(); brut_scan(z); b_beat("Nervenknoten", 4, 1);
    int r = brut_blobfar(z, 2, 2, f >= 0 ? brut_p.h[f] : 1, 8, a, b); if (!r) r = brut_blobfar(z, 1, 2, 1, 5, a, b); if (!r) r = brut_blobfar(z, 1, 1, 1, 4, a, b);
    if (r && !brut_two(z, r, 16)) FAIL("Knoten ohne Weg");
    if (!r) {                                                       /* no rock left: the chamber that is farthest away */
        int best = -1; for (int k = 1; k <= s_nroom; k++) { const Room *q = &s_room[k]; if (q->z != z || q->way || q->sky || q->x1 - q->x0 > 7 || q->x1 < q->x0) continue; const int v = a.set ? abs(q->x0 - a.x) + abs(q->y0 - a.y) : k; if (v > best) { best = v; r = k; } }
        if (!r) FAIL("kein Platz fuer einen Knoten");
        s_room[r].beat = s_now;
    }
    b_use(r, T_GUARD); brut_scan(z);
    int best = -99, bx = 0, by = 0, bd = 0;                         /* where a wall is, and no opening beside it */
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (brut_g[y][x] == BRUT_FLOOR && s_rm[ci(x, y, z)] == r && !(s_fl[ci(x, y, z)] & F_KEEP) && !(C1[ci(x, y, z)] & C_AUX)) {
        int open = 0, d0 = -1; for (int d = 0; d < 4; d++) { const int j = stepc(ci(x, y, z), d); if (!hard(j) && s_rm[j] != r) open++; if (hard(j) && brut_beside(x + DX[d], y + DY[d], BRUT_FLOOR) == 1 && brut_g[y + DY[d]][x + DX[d]] != BRUT_TABOO) d0 = d; }
        if (d0 < 0 && brut_p.what[s] != LK_KEY) continue;
        const int v = 20 - 8 * open + brut_noise[y][x] % 4 + (brut_beside(x, y, BRUT_FLOOR) < 4) * 3; if (v > best) { best = v; bx = x; by = y; bd = d0 < 0 ? 0 : d0; }
    }
    if (best < 0) FAIL("Knoten ohne Wand");
    brut_solve(s, bx, by, z, bd);
    return true;
}
static void brut_throne(void)                                       /* what the queen sits on */
{
    const int z = brut_p.zq - brut_p.pit, mx = brut_p.mx, my = brut_p.my, v = brut_p.vest, e = (v + 1) & 3;
    if (brut_p.what[0] == LK_KEY) b_key(brut_p.seal[0], mx - DX[v], my - DY[v], z); else b_button(brut_p.seal[0], mx, my, z);
    b_egg(mx + DX[e], my + DY[e], z, 4); if (want.monsters) b_egg(mx - DX[e], my - DY[e], z, 4);
}
static bool brut_hidden(void)                                       /* a stone on a nerve, and somewhere the flesh opens */
{
    const int n = brut_p.nfl > 1 ? brut_p.nfl - 1 : 1, first = brut_rn(n);
    for (int t = 0; t < 12; t++) {
        const int z = brut_p.z[(t + first) % n]; Spot s, c;
        if (!brut_track(z, &s)) continue;
        b_save(1); b_beat("Versteck", 0, 3); brut_lane(z, &s);
        if (!b_spot(1, 1, 21, 21, z, 3, 2, &c) && !b_spot(1, 1, 21, 21, z, 2, 2, &c)) { b_undo(1); continue; }
        if (z == brut_p.zk && abs(c.x - brut_p.mx) + abs(c.y - brut_p.ys) < 9) { b_undo(1); continue; }      /* not right below those who arrive */
        const int o = b_spotsite(&c), l = b_lock(LK_WALL, o, 2, z, 0); b_extra(l); b_use(b_room(0, 0, c.w - 1, 1, z, 1, 0), T_STORE); b_shut(0, 0, c.w - 1, 2, z); b_end();
        brut_lay(l, z, &s);
        return true;
    }
    FAIL("kein Platz fuer ein Kistenraetsel");
}

/* ---------------------------------------------------------------- more of it, until size and narrow ways are right */
static bool brut_shortcut(int z, int far)                                    /* a vein between two places that are near each other through the rock and far on foot */
{
    static int dist[AREA], q[AREA]; brut_grain(); brut_scan(z); int n = 0, a0 = -1, h = 0, t = 0;
    for (int a = 0; a < AREA; a++) if (brut_g[a / MW][a % MW] == BRUT_FLOOR && s_rm[z * AREA + a] && brut_beside(a % MW, a / MW, BRUT_ROCK) && b_rn(++n) == 0) a0 = a;
    if (a0 < 0) return false;
    for (int a = 0; a < AREA; a++) dist[a] = -1;
    dist[a0] = 0; q[t++] = a0; while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + a, d); if (j >= 0 && dist[j % AREA] < 0 && !hard(j) && stands(j)) { dist[j % AREA] = dist[a] + 1; q[t++] = j % AREA; } } }
    for (int a = 0; a < AREA; a++) { brut_src[a / MW][a % MW] = dist[a] >= 0 && dist[a] < 3; brut_dst[a / MW][a % MW] = dist[a] > far && !(s_fl[z * AREA + a] & F_KEEP); }
    if (!brut_route(false) || brut_len < (far > 9 ? 3 : 5) || brut_len > 17) return false;
    b_beat("Gaenge", 1, 1); brut_dig(z, T_WAY); return true;
}
static bool brut_cocoons(int z, int most)                           /* hollows beside the veins, one cell each */
{
    brut_scan(z); int n = 0;
    for (int t = 0; t < 60 && n < most; t++) {
        const int x = 2 + b_rn(19), y = 2 + b_rn(19), d = b_rn(4), i = ci(x, y, z); if (brut_g[y][x] != BRUT_FLOOR || !s_rm[i] || !s_room[s_rm[i]].way || (s_fl[i] & F_KEEP)) continue;
        const int X = x + DX[d], Y = y + DY[d]; if (!brut_in(X, Y) || brut_g[Y][X] != BRUT_ROCK || brut_beside(X, Y, BRUT_FLOOR) != 1 || brut_beside(x, y, BRUT_FLOOR) > 2) continue;
        roomcell(s_rm[i], ci(X, Y, z), 0); n++; brut_scan(z);
    }
    return n > 0;
}
static bool brut_more(int z, int h, int k, int f)
{
    static const int RX[6] = { 3, 2, 3, 2, 1, 1 }, RY[6] = { 2, 3, 2, 2, 2, 1 }, LEAST[6] = { 14, 14, 12, 9, 6, 4 }; const BrutSpot none = { 0, 0, false }; brut_grain(); brut_scan(z);
    for (; f < 6; f++) {
        const int role = k % 3; b_beat(role == 0 ? "Naehrkammer" : "Brutkammern", role == 0 ? 0 : 3, role == 0 ? 3 : 1);
        const int r = brut_blobfar(z, RX[f], RY[f], h, LEAST[f], none, none); if (!r) continue;
        b_use(r, role == 0 ? T_STORE : role == 1 ? T_NEST : T_HALL); b_beat("Gaenge", 1, 1); return brut_two(z, r, 14);
    }
    return false;
}
static void brut_grow(int goal)
{
    int lost[7] = { 0 }, combs = b_by(2, 4, 7, want.gear) + want.size; const int n = brut_p.nfl; int lo, hi; b_range(&lo, &hi);
    for (int k = 0; k < 110; k++) {
        const int cells = b_cells(), thin = b_narrow(); if ((cells >= goal && thin > 32 && thin < 43) || cells > hi - (thin < 43 ? 70 : 25)) break;
        int best = -1, bv = -99999; for (int f = 0; f < n; f++) if (lost[f] < 6) { const int z = f == n - 1 ? GROUND : brut_p.z[f], v = (f == n - 1 ? brut_p.zk ? b_by(70, 90, 130, want.size) : b_by(110, 140, 210, want.size) : brut_p.want[f] * 5 / 4) - brut_count(z) - 30 * lost[f]; if (v > bv) { bv = v; best = f; } }
        if (best < 0) break;
        const int z = best == n - 1 ? GROUND : brut_p.z[best]; bool ok = false; b_save(0);
        if (thin < 34) { if (combs > 0 && k % 3 == 2) { ok = brut_cocoons(z, 2); combs -= 2; } for (int t = 0; t < 4 && !ok; t++) ok = brut_shortcut(z, t < 2 ? 11 : 6); if (!ok && cells < goal) { b_undo(0); ok = brut_more(z, 1, k, 3); } }
        else ok = (cells < goal || thin > 42) && brut_more(z, best < n - 1 ? brut_p.h[best] : 1, k, b_rn(2) * 2);
        if (!ok) { b_undo(0); lost[best]++; } else if (lost[best]) lost[best]--;
    }
}

/* ---------------------------------------------------------------- light tiles along the way that leads on */
static void brut_trail(int z, BrutSpot a, BrutSpot b)
{
    static int from[AREA], q[AREA]; int h = 0, t = 0; if (!a.set || !b.set) return;
    for (int k = 0; k < AREA; k++) from[k] = -2;
    const int s = a.y * MW + a.x, e = b.y * MW + b.x; from[s] = -1; q[t++] = s;
    while (h < t && from[e] == -2) {
        const int c = q[h++];
        for (int d = 0; d < 4; d++) {
            const int j = stepc(z * AREA + c, d); if (j < 0 || hard(j) || from[j % AREA] != -2 || !stands(j) || wetc(j) || (kind(j) >= 0 && kind(j) < B_DOOR && !s_lk[j]) || ((s_fl[j] & F_FIX) && kind(j) < 0 && thing_(j) != 12 && thing_(j) != 13)) continue;
            from[j % AREA] = c; q[t++] = j % AREA;
        }
    }
    if (from[e] == -2) return;
    for (int c = e; c >= 0; c = from[c]) { const int i = z * AREA + c; if (!(s_fl[i] & F_FIX) && hard(i - AREA) && !(C1[i - AREA] & C_PANEL)) C1[i] = (C1[i] & ~M_FLOOR) | C_FLOOR; }
}
static void brut_stumps(void)                                       /* four of them in a square in a hall: incubators */
{
    static int size[CELLS]; Figures F; b_figures(&F); if (F.pillars >= 4) return;
    halls(); int n = 0, bx = 0, by = 0, bw = 0, bh = 0, bz = 0, most = 0;
    memset(size, 0, sizeof size); for (int i = 0; i < CELLS; i++) size[s_hall[i]]++;
    int big = 0; for (int i = 1; i < CELLS; i++) if (size[i] > big) big = size[i];
    for (int z = 1; z < 14; z++) for (int y = 2; y < 20; y++) for (int x = 2; x < 20; x++) {
        const int id = s_hall[ci(x, y, z)]; if (!id || (size[id] < 46 && size[id] < big)) continue;
        #define BRUT_FREE(X, Y) (brut_in(X, Y) && airy(ci(X, Y, z)) && stands(ci(X, Y, z)) && !wetc(ci(X, Y, z)))
        #define BRUT_POST(X, Y) (s_hall[ci(X, Y, z)] == id && !(s_fl[ci(X, Y, z)] & (F_KEEP | F_FIX | F_TAKEN)) && BRUT_FREE(X, Y) && BRUT_FREE((X) + 1, Y) && BRUT_FREE((X) - 1, Y) && BRUT_FREE(X, (Y) + 1) && BRUT_FREE(X, (Y) - 1)  && (z != brut_p.ze || abs((X) - brut_p.mx) > 2))
        if (!BRUT_POST(x, y)) continue;
        for (int h = 2; h < 8 && y + h < 21; h++) if (BRUT_POST(x, y + h)) for (int w = 2; w < 8 && x + w < 21; w++) if (BRUT_POST(x + w, y) && BRUT_POST(x + w, y + h)) {
            const int v = (w > 4 ? 4 : w) + (h > 4 ? 4 : h) + (w == h) + (z == brut_p.zq); if (v > most) { most = v; n = 0; }
            if (v == most && b_rn(++n) == 0) { bx = x; by = y; bw = w; bh = h; bz = z; }
        }
    }
    if (most) { for (int k = 0; k < 4; k++) b_put(bx + (k & 1) * bw, by + (k >> 1) * bh, bz, 1, P_STATUE); return; }
    int home = 0;                                                   /* no room for a square: two pairs in the same hall */
    b_save(2);
    for (int pair = 0, tries = 0; pair < 2; pair++) {
        n = 0;
        for (int z = 1; z < 14; z++) for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {
            const int id = s_hall[ci(x, y, z)]; if (!id || (size[id] < 46 && size[id] < big) || (pair && id != home) || !BRUT_POST(x, y)) continue;
            for (int k = 0; k < 2; k++) for (int w = 2; w < 8; w++) { const int X = x + (k ? 0 : w), Y = y + (k ? w : 0); if (brut_in(X, Y) && BRUT_POST(X, Y) && b_rn(++n) == 0) { bx = x; by = y; bw = X; bh = Y; bz = z; } }
        }
        if (!n) { if (!pair || ++tries > 7) return; b_undo(2); pair = -1; continue; }
        home = s_hall[ci(bx, by, bz)]; b_put(bx, by, bz, 1, P_STATUE); b_put(bw, bh, bz, 1, P_STATUE);
    }
    #undef BRUT_POST
    #undef BRUT_FREE
}
static void brut_cocoons_along(int z, int *lights)                  /* no vein is bare for long: every few steps something has grown into its wall, a stump in a hollow or a gland */
{
    static int dist[AREA], q[AREA]; static uint8_t dull[AREA]; memset(dull, 0, sizeof dull); halls();
    for (int guard = 0; guard < 40; guard++) {
        int h = 0, t = 0, far = 0, at_ = -1; brut_scan(z);
        for (int a = 0; a < AREA; a++) {
            const int i = z * AREA + a; dist[a] = -2; if (hard(i) || !stands(i)) continue;
            bool bare = !s_hall[i] && kind(i) < 0 && thing_(i) < 0 && !wetc(i) && !(s_fl[i] & F_FIX);
            for (int d = 0; d < 4 && bare; d++) { const int j = stepc(i, d); bare = j < 0 || (hard(j) ? !s_sg[j] && !(C1[j] & C_PANEL) : kind(j) < 0 && thing_(j) < 0 && !wetc(j)); }
            dist[a] = bare ? -1 : 0; if (!bare) q[t++] = a;
        }
        while (h < t) { const int a = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(z * AREA + a, d); if (j >= 0 && dist[j % AREA] == -1) { dist[j % AREA] = dist[a] + 1; q[t++] = j % AREA; if (dist[a] + 1 > far && !dull[j % AREA]) { far = dist[a] + 1; at_ = j % AREA; } } } }
        if (at_ < 0 || far < 4) return;
        int n = 0, best = -1; const int x = at_ % MW, y = at_ / MW;
        for (int d = 0; d < 4; d++) { const int X = x + DX[d], Y = y + DY[d]; if (brut_in(X, Y) && brut_g[Y][X] == BRUT_ROCK && brut_beside(X, Y, BRUT_FLOOR) == 1 && b_rn(++n) == 0) best = ci(X, Y, z); }
        if (best < 0 || b_pct(20)) {                                /* bones of those who came before */
            const int i = z * AREA + at_; if ((s_fl[i] & (F_KEEP | F_TAKEN | F_FIX)) || !s_rm[i]) { dull[at_] = 1; continue; }
            C1[i] |= C_AUX | (uint32_t)(14 + ((x + y) & 1)) << 28; s_fl[i] |= F_TAKEN; continue;
        }
        const bool light = *lights > 0 && b_pct(35); *lights -= light;
        if (light) { dig(best); b_put(cx(best), cy(best), z, 1, P_FIELD); s_fl[best] |= F_FIX; }
        else { roomcell(s_rm[z * AREA + at_] ? s_rm[z * AREA + at_] : newroom(z, 1, false, true), best, 0); b_put(cx(best), cy(best), z, 1, P_STATUE); s_fl[best] |= F_TAKEN; }
    }
}
static void brut_glow(void)                                         /* glands: a spot of light in the wall of a chamber, always where a knot is */
{
    int n = 0; static uint8_t knot[MAXROOM + 1]; memset(knot, 0, sizeof knot);
    for (int l = 0; l < s_nlock; l++) if (s_lock[l].sol >= 0) for (int d = 0; d < 5; d++) { const int j = d < 4 ? stepc(s_lock[l].sol, d) : s_lock[l].sol; if (j >= 0 && !hard(j)) knot[s_rm[j]] = 1; }
    for (int pass = 0; pass < 2; pass++) for (int r = 1; r <= s_nroom && n < 12; r++) {
        const Room *q = &s_room[r]; if (q->way || q->sky || q->wet || q->x1 - q->x0 < 2 || q->y1 - q->y0 < 2 || q->z == brut_p.zq || (knot[r] != 0) != !pass) continue;
        brut_scan(q->z); int m = 0, at_ = 0;
        for (int y = q->y0 - 1; y <= q->y1 + 1; y++) for (int x = q->x0 - 1; x <= q->x1 + 1; x++) if (brut_in(x, y) && brut_g[y][x] == BRUT_ROCK && brut_beside(x, y, BRUT_FLOOR) == 1 && hard(ci(x, y, q->z + 1))) {
            bool ok = false; for (int d = 0; d < 4; d++) { const int j = stepc(ci(x, y, q->z), d); ok |= !hard(j) && s_rm[j] == r; }
            for (int l = 0; l < s_nlock && ok; l++) ok = s_lock[l].sol < 0 || towards(ci(x, y, q->z), s_lock[l].sol) > 2;
            if (ok && b_rn(++m) == 0) at_ = ci(x, y, q->z);
        }
        if (!m) continue;
        dig(at_); b_put(cx(at_), cy(at_), cz(at_), 1, P_FIELD); s_fl[at_] |= F_FIX; n++;
    }
}
static void brut_pond(void)                                         /* water before the hill */
{
    if (!brut_p.pond) return;
    const int z = GROUND, y0 = brut_p.f + 3, y1 = brut_p.f + 7 < 20 ? brut_p.f + 7 : 20, e = brut_p.mx < 11 || (brut_p.mx == 11 && brut_rn(2)) ? 1 : -1; b_beat("Galerie", 1, 1);
    for (int k = 0; k < 2; k++) {
        const int s = k ? -e : e, xa = brut_p.mx + 3 * s, n = brut_lim(s > 0 ? 20 - xa : xa - 2, 0, 4); if (n < 2 || y1 - y0 < 2) continue;
        const int x0 = s > 0 ? xa : xa - n + 1, x1 = x0 + n - 1; bool ok = true; for (int y = y0; y < y1; y++) for (int x = x0; x <= x1; x++) ok = ok && b_open(x, y, z) && b_solid(x, y, z - 1) && b_solid(x, y, z - 2) && !(s_fl[ci(x, y, z)] & F_KEEP);
        if (!ok) continue;
        b_use(b_pool(x0, y0, x1, y1 - 1, z, brut_p.pond), T_POOL);
        if (y1 - y0 > 2 && b_stand(x0, y1, z)) b_poolsteps(x0, y1, z, 2); else if (n > 2) b_poolsteps(s > 0 ? x0 - 1 : x1 + 1, y0, z, s > 0 ? 3 : 1); else if (b_stand(x0, y0 - 1, z)) b_poolsteps(x0, y0 - 1, z, 0);
        if (!want.size) break;
    }
}

static bool brut_build(void)
{
    static const int PAIR[6][2] = { { 1, 19 }, { 11, 3 }, { 4, 6 }, { 1, 3 }, { 18, 7 }, { 11, 14 } };
    brut_grain(); brut_plan(); const int n = brut_p.nfl, pair = brut_rn(6), first = brut_p.zk ? 1 : 0; b_family(PAIR[pair][0], PAIR[pair][1]);
    if (brut_p.form == BRUT_HILL) brut_hill(); else if (brut_p.form == BRUT_KESSEL) brut_kessel(); else brut_shelf();
    brut_pond();
    brut_shaft(); brut_wallgate();
    brut_gullet();
    if (!brut_queen()) return false;
    int lo, hi; b_range(&lo, &hi); const int goal = lo + (hi - lo) * (want.size == 2 ? 5 + b_rn(want.levels ? 16 : 6) : want.levels ? 12 + b_rn(22) : 7 + b_rn(12)) / 100, rest = goal - b_cells() - (brut_p.zu ? b_by(20, 32, 50, want.size) : 0), floors = n - 1 - first;
    for (int f = 0; f < n - 1; f++) brut_p.want[f] = brut_lim(rest * (want.size ? 3 : 4) / 5 / (floors > 0 ? floors : 1), 36, 200);
    if (first) brut_p.want[0] = brut_count(brut_p.zk) + 20;
    for (int f = first; f < n - 1; f++) if (!brut_floor(f)) return false;
    if (!brut_crown()) return false;
    brut_p.in[0] = (BrutSpot){ brut_p.mx, brut_p.ys, true };
    for (int f = first; f < n; f++) if (!brut_climb(f, brut_p.z[f], f ? brut_p.z[f - 1] : GROUND, brut_p.in[f])) return false;
    if (brut_p.zu && !brut_climb(0, GROUND, brut_p.zu, (BrutSpot){ 0, 0, false })) return false;
    brut_throne();
    for (int s = 1; s < brut_p.nseal; s++) if (!brut_knot(s)) return false;
    if (want.puzzles && !brut_p.lane && !brut_hidden()) return false;
    brut_grow(goal);
    if (brut_p.soak) b_wet(brut_p.soak);
    for (int f = 0; f <= n; f++) brut_trail(f ? brut_p.z[f - 1] : GROUND, brut_p.in[f], brut_p.out[f]);
    b_niches(6, SG_NONE);
    brut_stumps(); brut_glow();
    int lights = b_by(6, 9, 12, want.size); for (int z = 1; z < 15; z++) if (brut_count(z) > 9) brut_cocoons_along(z, &lights);
    return b_ok();
}
