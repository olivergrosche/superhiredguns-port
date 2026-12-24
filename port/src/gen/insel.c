/* The island: a timber hut on an island in a wooded lake, a gatehouse with the exit in plain sight across the water, and below the lake what the people of the hut have dug and found there.
 *
 * THE MISSION   one arrives at the water and sees the hut, and beside it the locked gatehouse with EXIT on it. Everything stands in the lake: jetties and gangways lead from one piece of land to the
 *               next, posts carry them, the mast of a sunken boat sticks out of the water. The gate has one to three bolts, each with a solution of its own in another part:
 *               the lighthouse or the upper floor (guards at the top, the way is short but open), the cellar and the galleries under the island, the cave below the lake (the farthest).
 *               Where the gate stands high above the water a gangway leads to it from the upper floor, and pieces of it are missing: whoever solves something sees the piece slide in.
 *               The hoists in the well houses on the small islets bring everybody back up into the light, never the way one came. The strongest pack waits at the gate, the exit itself is quiet.
 *               At the bottom of the lake lies the boat with what it had on board. Without water the lake is a deep green hollow, one climbs down into it, and the boat lies there on its keel.
 * WHAT CHANGES  the shape of land and water (a jetty to the island; the team on the island itself; a crescent of land round a lagoon; many islets; a winding causeway), the size and the
 *               place of the island, the hut (low, two storeys with a balcony, on a mound), whether there is a lighthouse and where, the gatehouse (on the water or high above it), all
 *               bridges, the well houses, the boat; then how many levels lie below, and what each is: cellar, galleries, grotto, cistern, smugglers' chambers, cells; the kind, number and place of the bolts.
 * HOW           insel_plan() rolls and draws the lake on paper until it is a place (insel_land(), everything in insel_), insel_surface() builds it, then one level after the other below it, each tried
 *               until it hangs together with what is above (insel_below()), the bolts get their solutions where the way is longest (insel_solve()), at last side rooms and short cuts (insel_fill()). */

enum { insel_OUT, insel_LAND, insel_LAKE, insel_HOUSE };            /* a cell of the plan: woods, land, water, something built */
enum { insel_JETTY, insel_HOLM, insel_CRESCENT, insel_ISLETS, insel_CAUSEWAY };      /* shapes of land and water */
enum { insel_CELLAR, insel_GALLERY, insel_GROTTO, insel_CISTERN, insel_NODES, insel_WARD };      /* what a level below is */
enum { insel_ATGATE, insel_BRIDGE, insel_ATHUT };                   /* where a bolt is */
typedef struct { int x, y, w, h, t; } insel_Lot;                    /* a building of w x h with two rows of land before it, its front looks to the south, then turned t times */
typedef struct { int room, z, used; } insel_Goal;                   /* a room where a solution may lie */
static struct {
    int form, half, n, s, w, e;     /* the lake with its shores: half its width, its edges */
    int sx, sy;                     /* the first row of the four */
    int hx, hy, hw, hd, z, up, inner, deck; bool mir;     /* the hut: place, size, its ground floor, upper storey, stairs inside, a balcony */
    int shed, shx;                  /* a shed beside the hut, its column */
    int gx, gy, gf, gp, gz, side, row;  /* the gatehouse: place, row of its front, its floor; which side of the hut the high gangway leaves, in which row */
    int bed, q; bool bog;           /* the bottom of the lake; quarters of water; true: two levels deep, but only a little water left in it */
    int nc, c[3], kind[3]; bool pool; uint16_t full[3];     /* sizes of side rooms (bits 0-7), cuts (8), burrows (9), bays (10) there is no more room for on this level: rock only gets less */
    int nrack, rack[6], lost, nook, homes, aside;          /* levels below */
    int nbolt, what[3], where[3], lock[3], ngate; bool shut;       /* the bolts; the hut is locked */
    int nwell; insel_Lot well[2]; bool light; insel_Lot tower; int tall;
    int boat[4], pile[5]; int nboat;         /* the wreck: x, y, lies, long */
    int ngoal; insel_Goal goal[24]; int hut, upper, top, gate, lake;
    int beach[4][3], nbeach;
    uint8_t a[MW][MW], br[MW][MW], hold[MW][MW];         /* br: gangway on the water; hold: stays as it is, 2 = steps out of the lake */
} insel_;

static int insel_at(int x, int y) { return x < 1 || y < 1 || x > 21 || y > 21 ? insel_OUT : insel_.a[y][x]; }
static bool insel_dry(int x, int y) { return insel_at(x, y) == insel_LAND || (x > 0 && y > 0 && x < 22 && y < 22 && insel_.br[y][x]); }
static int insel_lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- the lake on paper */
static void insel_rect(int x0, int y0, int x1, int y1, int what, int hold)
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (x > 0 && y > 0 && x < 22 && y < 22) { if (insel_.a[y][x] != insel_HOUSE || what == insel_HOUSE) insel_.a[y][x] = (uint8_t)what; if (hold) insel_.hold[y][x] = 1; }
}
static void insel_blob(int mx, int my, int rx, int ry)
{
    for (int y = my - ry; y <= my + ry; y++) for (int x = mx - rx; x <= mx + rx; x++) {
        const int rough = b_rn(34), q = (rx ? (x - mx) * (x - mx) * 100 / (rx * rx) : 0) + (ry ? (y - my) * (y - my) * 100 / (ry * ry) : 0);
        if (q <= 84 + rough && x >= insel_.w && x <= insel_.e && y >= insel_.n && y <= insel_.s && insel_.a[y][x] != insel_HOUSE) insel_.a[y][x] = insel_LAND;
    }
}
static bool insel_ringed(int x, int y, int what)                    /* the cells of this kind around x, y hang together without it */
{
    static const int RX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, RY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 }; bool o[8]; int arcs = 0;
    for (int k = 0; k < 8; k++) o[k] = insel_at(x + RX[k], y + RY[k]) == what;
    for (int k = 0; k < 8; k += 2) arcs += o[k] && !(o[(k + 7) & 7] && o[(k + 6) & 7]);
    return arcs < 2;
}
static int insel_next(int x, int y, int what) { int n = 0; for (int d = 0; d < 4; d++) n += insel_at(x + DX[d], y + DY[d]) == what; return n; }
static void insel_weather(void)                                     /* no shore is drawn with a ruler: here a bay, there a spit */
{
    for (int pass = 0; pass < 2; pass++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const int a = insel_.a[y][x], p = b_rn(100); if (insel_.hold[y][x] || insel_.br[y][x]) continue;
        if (a == insel_LAND && insel_next(x, y, insel_LAKE) > 0 && insel_ringed(x, y, insel_LAND) && p < 22) insel_.a[y][x] = insel_LAKE;
        else if (a == insel_LAKE && insel_next(x, y, insel_LAND) > 0 && insel_ringed(x, y, insel_LAKE) && p < 14) insel_.a[y][x] = insel_LAND;
        else if (a == insel_LAKE && insel_next(x, y, insel_LAKE) < 2 && p < 80) insel_.a[y][x] = insel_next(x, y, insel_OUT) ? insel_OUT : insel_LAND;
    }
}
static int insel_flow(int what, int x0, int y0, uint8_t m[MW][MW], int mark)        /* marks the piece x0, y0 belongs to; what: LAND with the gangways, LAKE with what lies under them */
{
    static int q[AREA]; int h = 0, t = 0; m[y0][x0] = (uint8_t)mark; q[t++] = y0 * MW + x0;
    while (h < t) {
        const int c = q[h++];
        for (int d = 0; d < 4; d++) {
            const int x = c % MW + DX[d], y = c / MW + DY[d]; if (x < 1 || y < 1 || x > 21 || y > 21 || m[y][x]) continue;
            if (what == insel_LAND ? !insel_dry(x, y) : insel_.a[y][x] != what) continue;
            m[y][x] = (uint8_t)mark; q[t++] = y * MW + x;
        }
    }
    return t;
}
static bool insel_ways(void)                                        /* gangways from one piece of land to the next until all hang together; the shortest ones, with some freedom */
{
    static uint8_t m[MW][MW]; memset(m, 0, sizeof m);
    for (int y = 1, part = 0; y < 22; y++) for (int x = 1; x < 22; x++) if (!m[y][x] && insel_dry(x, y)) {      /* what the weather has left over is water again */
        const int size = insel_flow(insel_LAND, x, y, m, ++part); bool held = size > 7; for (int k = 0; k < AREA; k++) held |= m[k / MW][k % MW] == part && insel_.hold[k / MW][k % MW];
        if (!held) for (int k = 0; k < AREA; k++) if (m[k / MW][k % MW] == part) insel_.a[k / MW][k % MW] = insel_LAKE;
    }
    for (int guard = 0; guard < 14; guard++) {
        int parts = 0, n = 0, best = 99, bx = 0, by = 0, bd = 0, bl = 0; memset(m, 0, sizeof m);
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (!m[y][x] && insel_dry(x, y)) insel_flow(insel_LAND, x, y, m, ++parts);
        if (parts < 2) return true;
        for (int pass = 0; pass < 4 && (pass < 2 || !n); pass++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_at(x, y) == insel_LAND) for (int d = 1; d < 3; d++) {
            int k = 1; while (insel_at(x + k * DX[d], y + k * DY[d]) == insel_LAKE && !insel_.br[y + k * DY[d]][x + k * DX[d]]) k++;
            const int X = x + k * DX[d], Y = y + k * DY[d]; if (k < 2 || k > 9 || insel_at(X, Y) != insel_LAND || m[Y][X] == m[y][x]) continue;
            int beside = 0; for (int j = 1; j < k; j++) for (int s = -1; s < 2; s += 2) beside += insel_dry(x + j * DX[d] + s * DY[d], y + j * DY[d] + s * DX[d]);
            if (beside && pass < 2) continue;                       /* right beside other land only where there is no other way */
            if (!(pass & 1)) { if (k < best) best = k; } else if (k <= best + 2 && lot(&n)) { bx = x; by = y; bd = d; bl = k; }
        }
        if (!n) {                                                   /* nothing lies straight across: a gangway with bends */
            static int q[AREA], from[AREA]; int h = 0, t = 0, end = -1; for (int k = 0; k < AREA; k++) from[k] = -2;
            for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (m[y][x] == 1 && insel_at(x, y) == insel_LAND) { from[y * MW + x] = -1; q[t++] = y * MW + x; }
            while (h < t && end < 0) { const int c = q[h++]; for (int d = 0; d < 4 && end < 0; d++) { const int x = c % MW + DX[d], y = c / MW + DY[d], j = y * MW + x; if (x < 1 || y < 1 || x > 21 || y > 21 || from[j] != -2) continue; if (m[y][x] > 1 && insel_at(x, y) == insel_LAND) { end = c; insel_.hold[y][x] = 1; } else if (insel_at(x, y) == insel_LAKE && !insel_.br[y][x]) { from[j] = c; q[t++] = j; } } }
            if (end < 0) return false;
            for (int k = end; k >= 0; k = from[k]) { if (from[k] >= 0) insel_.br[k / MW][k % MW] = 1; insel_.hold[k / MW][k % MW] = 1; }
            continue;
        }
        for (int k = 0; k <= bl; k++) { const int x = bx + k * DX[bd], y = by + k * DY[bd]; if (k && k < bl) insel_.br[y][x] = 1; insel_.hold[y][x] = 1; }
    }
    return false;
}
static bool insel_line(int x0, int y0, int x1, int y1)              /* does one see from here to there? */
{
    const int n = 2 * (abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0));
    for (int k = 1; k < n; k++) {
        const int x = (2 * x0 * n + 2 * (x1 - x0) * k + n) / (2 * n), y = (2 * y0 * n + 2 * (y1 - y0) * k + n) / (2 * n);
        if ((x != x1 || y != y1) && (insel_at(x, y) == insel_HOUSE || insel_at(x, y) == insel_OUT)) return false;
    }
    return true;
}
/* room for a building w x h with land before it, somewhere in the water or at the edge of the woods, where a gangway can reach it */
static int insel_gap(int a0, int a1, int b0, int b1) { return a1 < b0 ? b0 - a1 - 1 : b1 < a0 ? a0 - b1 - 1 : 0; }
static bool insel_lot(int w, int h, int most, insel_Lot *o)
{
    int n = 0; const bool high = insel_.gz > GROUND && w > 3; const int g0 = insel_.side == 3 ? insel_.gx : insel_.hx, g1 = insel_.side == 3 ? insel_.hx + insel_.hw - 1 : insel_.gx + 4;       /* nobody jumps from the tower to the high gangway */
    for (int t = 0; t < 4; t++) {
        const int W = t & 1 ? h + 2 : w, H = t & 1 ? w : h + 2;
        for (int y = 1; y + H < 23; y++) for (int x = 1; x + W < 23; x++) {
            bool ok = true; int wet = 0;
            for (int b = -1; b <= H && ok; b++) for (int a = -1; a <= W && ok; a++) {
                const int X = x + a, Y = y + b, c = insel_at(X, Y); const bool in = a >= 0 && b >= 0 && a < W && b < H, front = t == 0 ? b >= h : t == 1 ? a < 2 : t == 2 ? b < 2 : a >= h;
                if (!in) { if (c == insel_HOUSE || (X > 0 && Y > 0 && X < 22 && Y < 22 && insel_.br[Y][X])) ok = false; continue; }
                ok = c != insel_HOUSE && !insel_.hold[Y][X] && !insel_.br[Y][X] && !(front && c == insel_OUT) && !(!front && Y > insel_.hy && Y <= insel_.sy && abs(X - insel_.sx) < 3 + (insel_.sy - Y) / (w > 3 ? 3 : 2)); wet += c == insel_LAKE;
                if (Y >= insel_.sy - 1 && abs(X - insel_.sx) < 4) ok = false;       /* not in the back of the four and not beside them */
            }
            if (!ok || wet * 2 < W * H || (high && insel_gap(x, x + W - 1, g0, g1) < 5 && insel_gap(y, y + H - 1, insel_.gy, insel_.row > insel_.gy + insel_.gf + insel_.gp ? insel_.row : insel_.gy + insel_.gf + insel_.gp) < 5)) continue;
            const int mx = x + (t == 1 ? 0 : t == 3 ? W - 1 : w / 2), my = y + (t == 0 ? H - 1 : t == 2 ? 0 : w / 2); int far = 99;
            for (int d = 0; d < 4; d++) for (int k = 1; k < most; k++) { const int X = mx + k * DX[d], Y = my + k * DY[d], c = insel_at(X, Y); if (X >= x && Y >= y && X < x + W && Y < y + H) break; if (c == insel_LAND) { if (k < far) far = k; break; } if (c != insel_LAKE) break; }
            if (far < 99 && lot(&n)) *o = (insel_Lot){ x, y, w, h, t };
        }
    }
    if (!n) return false;
    const int W = o->t & 1 ? h + 2 : w, H = o->t & 1 ? w : h + 2;
    insel_rect(o->x, o->y, o->x + W - 1, o->y + H - 1, insel_LAND, 1);
    if (o->t == 0) insel_rect(o->x, o->y, o->x + w - 1, o->y + h - 1, insel_HOUSE, 1);
    if (o->t == 1) insel_rect(o->x + 2, o->y, o->x + h + 1, o->y + w - 1, insel_HOUSE, 1);
    if (o->t == 2) insel_rect(o->x, o->y + 2, o->x + w - 1, o->y + h + 1, insel_HOUSE, 1);
    if (o->t == 3) insel_rect(o->x, o->y, o->x + h - 1, o->y + w - 1, insel_HOUSE, 1);
    return true;
}
/* the gatehouse, five cells wide, two rows of land or of high platform before it: beside the hut, looking to the south, where the four see it at once */
static bool insel_gatelot(void)
{
    const int f = insel_.gf, H = f + 1 + insel_.gp, W = 5; int n = 0;
    for (int y = 1; y + H < insel_.sy; y++) for (int x = 1; x + W < 23; x++) {
        const int mx = x + 2, my = y + f + 1; bool ok = (insel_.ngate > 1 ? abs(mx - insel_.sx) * 5 <= (insel_.sy - my + 1) * 2 : abs(mx - insel_.sx) <= insel_.sy - my + 1) && insel_.sy - my <= 13 && insel_.sy - my > 3 && insel_.sy - my + 1 >= 3 * (insel_.gz - GROUND) && insel_.sy - my - 1 + abs(mx - insel_.sx) > 7;
        for (int b = 0; b < H && ok; b++) for (int a = 0; a < W && ok; a++) {
            const int c = insel_at(x + a, y + b); ok = c != insel_HOUSE && !insel_.hold[y + b][x + a] && !(c == insel_OUT && b > f) && !(b > f && c == insel_LAND && insel_.gz > GROUND);
        }
        if (!ok || !insel_line(insel_.sx, insel_.sy, mx, my)) continue;
        int side = 0, row = 0;
        if (insel_.gz > GROUND) {                                   /* in line with a door in the side of the hut, three cells of air at least; not where the stairs are */
            const bool left = x + W <= insel_.hx - 3, right = x >= insel_.hx + insel_.hw + 3; if (!left && !right) continue;
            if (insel_.up && !insel_.inner && right == insel_.mir) continue;
            const int from = left ? x + W : insel_.hx + insel_.hw, to = left ? insel_.hx - 1 : x - 1; if (to - from + 1 > 8) continue;
            for (int r = insel_.hy + 2; r <= insel_.hy + insel_.hd - 2 && !row; r++) if (r == my || (r == my + 1 && insel_.gp > 1)) { bool air = true; for (int k = from; k <= to; k++) air &= insel_at(k, r) != insel_HOUSE && insel_at(k, r) != insel_OUT; if (air) row = r; }
            side = left ? 3 : 1; if (!row) continue;
        }
        if (lot(&n)) { insel_.gx = x; insel_.gy = y; insel_.side = side; insel_.row = row; }
    }
    if (!n) return false;
    insel_rect(insel_.gx, insel_.gy, insel_.gx + 4, insel_.gy + f, insel_HOUSE, 1);
    insel_rect(insel_.gx, insel_.gy + f + 1, insel_.gx + 4, insel_.gy + f + insel_.gp, insel_.gz > GROUND ? insel_HOUSE : insel_LAND, 1);
    if (insel_.gz == GROUND) for (int a = 0; a < 5; a += 4) insel_rect(insel_.gx + a, insel_.gy + f + 1, insel_.gx + a, insel_.gy + f + 1, insel_HOUSE, 1);
    if (insel_.gz > GROUND) {                                       /* under the high gangway lies water, not a meadow */
        const int from = insel_.side == 3 ? insel_.gx + 5 : insel_.hx + insel_.hw, to = insel_.side == 3 ? insel_.hx - 1 : insel_.gx - 1;
        for (int k = from; k <= to; k++) { if (!insel_.hold[insel_.row][k]) insel_.a[insel_.row][k] = insel_LAKE; insel_.hold[insel_.row][k] = 1; }
    }
    return true;
}
static void insel_hutlot(int mx, int y)                             /* the hut, the yard before it, the outside stairs beside it */
{
    insel_.hx = insel_lim(mx - insel_.hw / 2, insel_.w, insel_.e - insel_.hw + 1); insel_.hy = y;
    const int x0 = insel_.hx, x1 = x0 + insel_.hw - 1, y1 = y + insel_.hd - 1, steps = insel_.z > GROUND ? 5 : 0;
    insel_rect(x0, y, x1, y1, insel_HOUSE, 1);
    insel_rect(x0, y1 + 1, x1, y1 + 2 + steps, insel_LAND, 1);
    if (insel_.deck) for (int x = 0; x < insel_.hw; x += 2) if (x != insel_.hw / 2) insel_rect(x0 + x, y1 + 1, x0 + x, y1 + 1, insel_HOUSE, 1);
    if (steps) { const int m = x0 + insel_.hw / 2; insel_rect(x0, y1 + 1, x1, y1 + 2, insel_HOUSE, 1); insel_rect(m - 1, y1 + 3, m + 1, y1 + 6, insel_HOUSE, 1); insel_rect(m - 2, y1 + 3, m - 2, y1 + 3, insel_HOUSE, 1); insel_rect(m + 2, y1 + 3, m + 2, y1 + 3, insel_HOUSE, 1); }
    if (insel_.shed) {                                              /* a cell of water or grass between them would be a trap: wall to wall */
        const bool right = insel_.up && !insel_.inner ? !insel_.mir : insel_.aside > 0; insel_.shx = right ? x1 + 1 : x0 - 3;
        if (insel_.shx < insel_.w || insel_.shx + 2 > insel_.e || (insel_.gz > GROUND)) insel_.shed = 0;
        else { insel_rect(insel_.shx, y + 1, insel_.shx + 2, y + 4, insel_HOUSE, 1); insel_rect(insel_.shx, y + 5, insel_.shx + 2, y1 + 2, insel_LAND, 1); }
    }
    if (insel_.up && !insel_.inner) { const int x = insel_.mir ? x1 + 1 : x0 - 1; insel_rect(x, y, x, y1, insel_HOUSE, 1); insel_rect(x, y1 + 1, x, y1 + 2, insel_LAND, 1); }
}
static bool insel_land(void)
{
    const int h = insel_.half, size = want.size; insel_.n = insel_.w = 11 - h; insel_.s = insel_.e = 11 + h;
    memset(insel_.a, 0, sizeof insel_.a); memset(insel_.br, 0, sizeof insel_.br); memset(insel_.hold, 0, sizeof insel_.hold);
    insel_rect(insel_.w, insel_.n, insel_.e, insel_.s, insel_LAKE, 0);
    int cut[4]; for (int k = 0; k < 4; k++) cut[k] = 2 + b_rn(h - 2);  /* the woods round off the corners */
    for (int y = insel_.n; y <= insel_.s; y++) for (int x = insel_.w; x <= insel_.e; x++) {
        const bool l = x < 11, t = y < 11; const int r = b_rn(2), k = (l ? x - insel_.w : insel_.e - x) + (t ? y - insel_.n : insel_.s - y);
        if (k < cut[(l ? 0 : 1) + (t ? 0 : 2)] + r - 1) insel_.a[y][x] = insel_OUT;
    }
    const int jog = b_rn(5) - 2, off = b_rn(5) - 2, roll = b_rn(3), aside = b_rn(2) ? 1 : -1, bx = 11 + jog, s = insel_.s, need = insel_.hd + 2 + (insel_.z > GROUND ? 5 : 0), down = b_rn(size ? 3 : 2), y = insel_.n + down;
    insel_.sx = bx; insel_.aside = aside;
    switch (insel_.form) {
    case insel_JETTY: {
        const int fat = b_rn(2), broad = b_rn(h - 3); insel_.sy = s - 1; insel_hutlot(bx + off, y);
        insel_blob(insel_.hx + insel_.hw / 2, y + need / 2, insel_.hw / 2 + 2 + fat, need / 2 + 1);
        insel_blob(bx - 1 + roll, s, 4 + broad, 3); insel_rect(bx - 4, s - 2, bx + 4, s, insel_LAND, 1);
        int k = s - 3; while (k > insel_.n && insel_at(bx, k) == insel_LAKE) k--;
        if (insel_at(bx, k) != insel_LAND || s - 3 - k < 2) return false;
        for (int j = s - 3; j > k; j--) { insel_.br[j][bx] = 1; insel_.hold[j][bx] = 1; }
        insel_.hold[k][bx] = 1;
        if (size && roll) for (int j = s - 3; j > k; j--) if (insel_at(bx + 1, j) == insel_LAKE) { insel_.br[j][bx + 1] = 1; insel_.hold[j][bx + 1] = 1; }
        break; }
    case insel_HOLM: {
        const int back = b_rn(size + 2), fat = b_rn(2), tail = b_rn(2);
        insel_hutlot(bx + off, y); insel_.sy = insel_lim(y + need + 2 + back, y + need + 1, s - 2);
        const int mid = (y + insel_.sy + 1) / 2; insel_blob((bx + insel_.hx + insel_.hw / 2) / 2, mid, h - 4 + fat, insel_.sy + 2 - mid + tail);
        insel_rect(bx - 2, insel_.sy - 2, bx + 2, insel_.sy + 2 > s ? s : insel_.sy + 2, insel_LAND, 1); insel_rect(bx - 1, y + insel_.hd, bx + 1, insel_.sy, insel_LAND, 1);
        break; }
    case insel_CRESCENT: {
        const int wide = 2 + (size > 0 && roll), gap = insel_.n + 3 + b_rn(h - 3); insel_.sy = s - 1; insel_hutlot(bx + off, y + 1);
        insel_blob(insel_.hx + insel_.hw / 2, y + 1 + need / 2, insel_.hw / 2 + 1, need / 2 + 1);
        for (int Y = insel_.n; Y <= s; Y++) for (int x = insel_.w; x <= insel_.e; x++) {
            const int e = x - insel_.w < insel_.e - x ? x - insel_.w : insel_.e - x, d = e < s - Y ? e : s - Y; const bool other = (x < 11) == (aside < 0);
            if (d < wide && Y >= (other ? insel_.n + 2 : gap) && insel_.a[Y][x] == insel_LAKE) insel_.a[Y][x] = insel_LAND;
        }
        insel_rect(bx - 4, s - 2, bx + 4, s, insel_LAND, 1);
        break; }
    case insel_ISLETS: {
        const int up_ = b_rn(2), out = b_rn(h - 6), dy = b_rn(4), dx = b_rn(h - 6);
        insel_.sy = s - 1; insel_hutlot(bx + off, y); insel_blob(insel_.hx + insel_.hw / 2, y + need / 2, insel_.hw / 2 + 1, need / 2 + 1);
        insel_rect(bx - 1, s - 2, bx + 1, s, insel_LAND, 1); insel_blob(bx, s - 1, 3, 2);
        const int my = s - 5 - up_, mx = bx + aside * (4 + out); insel_rect(mx, my, mx + 1, my + 1, insel_LAND, 0); insel_blob(mx, my, 2, 2);
        if (size) insel_blob(bx - aside * (5 + dx), s - 3 - dy, 2, 2);
        break; }
    default: {                                                      /* a causeway as wide as a man, it winds, and the hut lies off its line */
        const int away0 = 1 + b_rn(3);
        insel_.sy = s - 1; insel_hutlot(bx + aside * (2 + roll), y); insel_blob(insel_.hx + insel_.hw / 2, y + need / 2, insel_.hw / 2 + 2, need / 2 + 1);
        insel_rect(bx - 4, s - 2, bx + 4, s, insel_LAND, 1); insel_blob(bx, s, 5, 2);
        int x = insel_lim(bx - aside * away0, insel_.w + 1, insel_.e - 1), Y = s - 3; const int to = insel_lim(insel_.hx + insel_.hw / 2, insel_.w, insel_.e);
        for (int k = bx; k != x; k += x > bx ? 1 : -1) insel_rect(k, s - 2, k, s - 2, insel_LAND, 1);
        for (int guard = 0; guard < 60 && Y > insel_.n && insel_at(x, Y) == insel_LAKE; guard++) {
            const int left = Y - (y + need), away = abs(to - x), turn = b_rn(3);
            insel_rect(x, Y, x, Y, insel_LAND, 1);
            if (away && (away >= left - 1 || !turn)) x += to > x ? 1 : -1; else Y--;
        }
        break; }
    }
    if (insel_.hy + need > insel_.sy - 1) return false;
    if (!insel_line(insel_.sx, insel_.sy, insel_.hx + insel_.hw / 2, insel_.hy + insel_.hd + (insel_.z > GROUND ? 5 : 0))) return false;
    if (!insel_gatelot()) return false;
    if (insel_.light && !insel_lot(5, 5, 8, &insel_.tower)) return false;
    for (int k = 0; k < insel_.nwell; k++) if (!insel_lot(3, 5, 8, &insel_.well[k])) return false;
    if (!insel_line(insel_.sx, insel_.sy, insel_.gx + 2, insel_.gy + insel_.gf + 1) || !insel_line(insel_.sx, insel_.sy, insel_.hx + insel_.hw / 2, insel_.hy + insel_.hd + (insel_.z > GROUND ? 5 : 0))) return false;
    for (int k = insel_.n; k < insel_.sy; k++) if (insel_at(insel_.sx, k) == insel_LAND) insel_.hold[k][insel_.sx] = 1;
    insel_weather();
    if (!insel_ways()) return false;
    int all = 0, wet = 0;                                           /* it is a lake one looks at, not a lawn */
    for (int y = insel_.hy + insel_.hd; y < insel_.sy; y++) for (int x = insel_.sx - 1 - (insel_.sy - y); x <= insel_.sx + 1 + insel_.sy - y; x++) { const int c = insel_at(x, y); all += c == insel_LAKE || c == insel_LAND; wet += c == insel_LAKE; }
    return wet * 100 >= all * (insel_.form == insel_HOLM ? 25 : 40);
}
static bool insel_whole(int X, int Y, int d, int deep)              /* the water round these steps still hangs together */
{
    static uint8_t m[MW][MW]; int all, n; memset(m, 0, sizeof m); const int x = X - (2 * deep + 1) * DX[d], y = Y - (2 * deep + 1) * DY[d]; all = insel_flow(insel_LAKE, x, y, m, 1);
    memset(m, 0, sizeof m); for (int l = 1; l <= 2 * deep; l++) m[Y - l * DY[d]][X - l * DX[d]] = 2;
    n = insel_flow(insel_LAKE, x, y, m, 1);
    return n + 2 * deep == all;
}
/* every piece of the lake needs steps out of it; puddles become land */
static bool insel_shores(void)
{
    static uint8_t m[MW][MW]; const int deep = GROUND - insel_.bed; int part = 0, most = 0; memset(m, 0, sizeof m); insel_.nbeach = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_.a[y][x] == insel_LAKE && !m[y][x]) {
        const int size = insel_flow(insel_LAKE, x, y, m, ++part), more = size > 60 && want.levels == 2 ? 2 : 1; bool puddle = size < 9; if (size > most) most = size;
        for (int b = 0; b < more && !puddle; b++) {
            int n = 0, far = -1, bx = 0, by = 0, bd = 0;
            for (int pass = 0; pass < 2; pass++) for (int Y = 1; Y < 22; Y++) for (int X = 1; X < 22; X++) if (insel_.a[Y][X] == insel_LAND && !(abs(X - insel_.sx) < 2 && Y >= insel_.sy)) for (int d = 0; d < 4; d++) {
                bool ok = true; for (int l = 1; l <= 2 * deep + 1 && ok; l++) { const int u = X - l * DX[d], v = Y - l * DY[d]; ok = insel_at(u, v) == insel_LAKE && m[v][u] == part && !insel_.br[v][u] && insel_.hold[v][u] != 2; }
                if (!ok || !insel_whole(X, Y, d, deep)) continue;
                int v = b ? abs(X - insel_.beach[insel_.nbeach - 1][0]) + abs(Y - insel_.beach[insel_.nbeach - 1][1]) : 0; if (v > 12) v = 12;
                if (!pass) { if (v > far) far = v; } else if (v == far && lot(&n)) { bx = X; by = Y; bd = d; }
            }
            if (!n) { if (b) break; if (size > 24) return false; puddle = true; break; }
            if (insel_.nbeach > 3) return false;
            insel_.beach[insel_.nbeach][0] = bx; insel_.beach[insel_.nbeach][1] = by; insel_.beach[insel_.nbeach++][2] = bd; insel_.hold[by][bx] = 1;
            for (int l = 1; l <= 2 * deep + 1; l++) insel_.hold[by - l * DY[bd]][bx - l * DX[bd]] = 2;
        }
        if (puddle) for (int Y = 1; Y < 22; Y++) for (int X = 1; X < 22; X++) if (m[Y][X] == part && insel_.a[Y][X] == insel_LAKE) { if (insel_.br[Y][X]) return false; insel_.a[Y][X] = insel_next(X, Y, insel_LAND) ? insel_LAND : insel_OUT; }
    }
    return most >= b_by(62, 100, 100, want.size);
}
static int insel_wide(void)                                         /* the largest piece of open water, without boat and steps */
{
    static uint8_t w[MW][MW], m[MW][MW]; static int q[AREA]; int most = 0; memset(w, 0, sizeof w); memset(m, 0, sizeof m); const int bw = insel_.boat[2] ? insel_.boat[3] : 3, bh = insel_.boat[2] ? 3 : insel_.boat[3];
    #define insel_FREE(x, y) (insel_at(x, y) == insel_LAKE && insel_.hold[y][x] != 2 && !(insel_.nboat && (x) >= insel_.boat[0] && (x) < insel_.boat[0] + bw && (y) >= insel_.boat[1] && (y) < insel_.boat[1] + bh))
    for (int y = 1; y < 21; y++) for (int x = 1; x < 21; x++) if (insel_FREE(x, y) && insel_FREE(x + 1, y) && insel_FREE(x, y + 1) && insel_FREE(x + 1, y + 1)) w[y][x] = w[y][x + 1] = w[y + 1][x] = w[y + 1][x + 1] = 1;
    #undef insel_FREE
    for (int s = 0; s < AREA; s++) if (w[s / MW][s % MW] && !m[s / MW][s % MW]) {
        int h = 0, t = 0; m[s / MW][s % MW] = 1; q[t++] = s;
        while (h < t) { const int c = q[h++]; for (int d = 0; d < 4; d++) { const int x = c % MW + DX[d], y = c / MW + DY[d]; if (w[y][x] && !m[y][x]) { m[y][x] = 1; q[t++] = y * MW + x; } } }
        if (t > most) most = t;
    }
    return most;
}
static bool insel_piles(void)                                       /* what is left of an older jetty: a row or two of posts that lead nowhere */
{
    int n = 0, two = b_rn(2);
    for (int pass = two; pass >= 0 && !n; pass--) for (int st = 3; st > 1 && !n; st--) for (int d = 1; d < 3; d++) for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {
        bool ok = true; const int e = 3 - d;
        for (int k = 0; k < (pass ? 3 : 4) && ok; k++) for (int s = 0; s <= pass && ok; s++) {
            const int X = x + st * k * DX[d] + st * s * DX[e], Y = y + st * k * DY[d] + st * s * DY[e];
            for (int b = -1; b < 2 && ok; b++) for (int a = -1; a < 2 && ok; a++) ok = insel_at(X + a, Y + b) == insel_LAKE && insel_.hold[Y + b][X + a] != 2 && !(insel_.br[Y + b][X + a] && !a && !b);
        }
        if (ok && lot(&n)) { insel_.pile[0] = x; insel_.pile[1] = y; insel_.pile[2] = d; insel_.pile[3] = pass; insel_.pile[4] = st; }
    }
    if (!n) return false;
    const int *p = insel_.pile; for (int k = 0; k < (p[3] ? 3 : 4); k++) for (int s = 0; s <= p[3]; s++) insel_.hold[p[1] + p[4] * k * DY[p[2]] + p[4] * s * DY[3 - p[2]]][p[0] + p[4] * k * DX[p[2]] + p[4] * s * DX[3 - p[2]]] = 3;
    return true;
}
static void insel_wreck(void)                                       /* where the boat lies: three cells wide, four to six long, free water all round it */
{
    int n = 0; insel_.nboat = 0;
    for (int len = 6; len > 3 && !n; len--) for (int d = 0; d < 2; d++) for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const int w = d ? len : 3, h = d ? 3 : len; bool ok = true;
        for (int b = -1; b <= h && ok; b++) for (int a = -1; a <= w && ok; a++) {
            const int X = x + a, Y = y + b; 
            ok = insel_at(X, Y) == insel_LAKE && insel_.hold[Y][X] < 2 && !insel_.br[Y][X];
        }
        if (ok && lot(&n)) { insel_.boat[0] = x; insel_.boat[1] = y; insel_.boat[2] = d; insel_.boat[3] = len; insel_.nboat = 1; }
    }
    if (insel_.nboat) for (int y = insel_.boat[1] - 1; y <= insel_.boat[1] + (insel_.boat[2] ? 3 : insel_.boat[3]); y++) for (int x = insel_.boat[0] - 1; x <= insel_.boat[0] + (insel_.boat[2] ? insel_.boat[3] : 3); x++) insel_.hold[y][x] = 4;       /* nothing else stands in its way */
}

/* ---------------------------------------------------------------- all that is rolled */
static bool insel_plan(void)
{
    const int size = want.size, lev = want.levels, wet = want.water;
    static const int KINDS[4] = { LK_KEY, LK_FIELD, LK_SWITCH, LK_WALL };
    for (int t = 0; t < (want.size ? 90 : 180); t++) {
        memset(&insel_, 0, sizeof insel_);
        const int form = b_rn(5), one = b_rn(2), two = b_rn(2), three = b_rn(3), high = b_rn(100), light = b_rn(100), lock = b_rn(100), low = b_rn(2), mir = b_rn(2), tall = b_rn(2), roof = b_rn(100), shed = b_rn(100);
        insel_.form = want.safe || (t > 60 && (t & 1)) ? insel_JETTY : form; insel_.half = size == 2 ? 9 + tall : size ? 9 + (t > 60) : 8;
        insel_.bed = GROUND - 2; insel_.q = wet == 2 ? 8 : wet ? 2 + one : 0; insel_.bog = wet == 1;
        /* the hut */
        const int budget = b_by(4, 6, 10, lev); int used = 2; const bool flat = lev == 1 && roof < 35 && t < 55, upper = (lev && !flat) || (!size && two && !lev), mound = upper && size && three == 1 && t < 50;
        insel_.hw = size && three && t < 65 ? 9 : 7; insel_.hd = 6; insel_.mir = mir; insel_.z = GROUND;
        if (mound) { insel_.z = GROUND + 2; insel_.hd = 5; insel_.hw = 7; } else insel_.up = upper;
        insel_.inner = insel_.up && insel_.hw > 8; insel_.deck = insel_.up && !(insel_.inner && one);
        used += upper + mound;
        insel_.light = flat || (lev && !mound && light < (t > 55 ? 0 : lev == 2 ? 75 : 40)); insel_.shed = !mound && t < 35 && shed < 55 ? 1 : 0; insel_.tall = tall ? 6 : 4; used += insel_.light;
        /* what lies below */
        insel_.nc = lev == 0 ? (size ? 2 : upper ? 1 : 2) : lev == 1 ? (budget - used > 2 && size && two ? 3 : 2) : 3;
        insel_.c[0] = 6; insel_.c[1] = insel_.nc > 2 ? 3 : 2 + low; insel_.c[2] = 1;
        int k1[3] = { insel_CELLAR, insel_NODES, insel_WARD }, k2[4] = { insel_GALLERY, insel_GROTTO, insel_CISTERN, insel_NODES }; b_mix(k1, 3); b_mix(k2, 4);
        insel_.kind[0] = insel_.nc < 2 && one && k2[0] != insel_CISTERN ? k2[0] : k1[0];
        for (int k = 1, p = 0; k < insel_.nc; k++) { while (k2[p] == insel_.kind[0]) p++; insel_.kind[k] = k2[p++]; }
        if (lev == 2 && !size && insel_.kind[0] == insel_WARD) insel_.kind[0] = insel_CELLAR;       /* cells need more room than a small map has */
        if (want.safe) { insel_.kind[0] = insel_CELLAR; insel_.kind[1] = insel_GALLERY; insel_.kind[2] = insel_NODES; }
        const bool basin = insel_.kind[0] == insel_GROTTO || insel_.kind[0] == insel_CISTERN || (insel_.nc > 1 && (insel_.kind[1] == insel_GROTTO || insel_.kind[1] == insel_CISTERN)); used += insel_.nc;
        insel_.pool = wet && lev && used < budget; used += insel_.pool && basin;
        if (used - (insel_.pool && basin) < b_by(3, 5, 7, lev)) { if (mound) continue; insel_.light = true; }
        /* the bolts */
        int kd[4] = { 0, 1, 2, 3 }; b_mix(kd, 4); insel_.nbolt = want.safe ? 1 : b_by(1, 2, t < 60 ? 3 : 2, want.puzzles);
        const bool gang = upper && high < 60 && !want.safe && t < (want.puzzles == 2 ? 60 : 30);      /* where it does not fit the gate stands on the water */ insel_.gz = gang ? GROUND + 2 : GROUND;
        insel_.shut = insel_.nbolt > 1 && !mound && (insel_.inner || !insel_.up) && lock < (want.puzzles == 2 ? 70 : 40);
        int b = 0, field = 0;
        if (insel_.shut) { insel_.where[b] = insel_ATHUT; insel_.what[b] = lock & 1 ? LK_KEY : LK_SWITCH; b++; }
        if (gang) { insel_.where[b] = insel_BRIDGE; insel_.what[b++] = LK_FLOOR; }
        for (int k = 0; b < insel_.nbolt; k++) {
            int w = KINDS[kd[k & 3]]; if (w == LK_WALL && !insel_.ngate) w = LK_SWITCH;           /* the front of the gate is one that shows what lies behind it */
            if (w == LK_FIELD && field++) w = LK_KEY;
            insel_.where[b] = insel_ATGATE; insel_.what[b++] = w; insel_.ngate++;
        }
        if (insel_.ngate == 2) insel_.what[b - 2] = LK_FIELD, insel_.what[b - 1] = insel_.what[b - 1] == LK_FIELD ? LK_KEY : insel_.what[b - 1];       /* one sees through the first of two what the second is */
        insel_.gp = gang ? 1 : 2;
        insel_.gf = insel_.ngate + 1; if (insel_.ngate > 2) continue;
        insel_.nwell = 1 + (size && t < 30 && (insel_.shut || (two && !insel_.light) || size == 2));
        if (!insel_land()) continue;
        if (!insel_shores()) continue;
        if (want.levels < 2 && insel_.nbeach > 1 && t < 60) continue;        /* steps out of many ponds make a level of their own */
        if (!insel_piles() && t < 40) continue;
        insel_wreck();
        if (!insel_.nboat && t < 30) continue;
        if (t < 75 && insel_wide() < b_by(47, 83, 84, size)) continue;
        int land = 0, lake = 0; for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) { land += insel_dry(x, y); lake += insel_.a[y][x] == insel_LAKE; }
        if (lake < b_by(60, 90, 120, size) || (t < 30 && land > b_by(110, 150, 200, size))) continue;
        return true;
    }
    FAIL("kein See, der taugt");
}

/* ---------------------------------------------------------------- above the ground */
static void insel_goal(int room, int z) { if (insel_.ngoal < 24 && room > 0) insel_.goal[insel_.ngoal++] = (insel_Goal){ room, z, 0 }; }
static void insel_task(int room, int task) { if (room > 0) b_use(room, task); }
static void insel_post(int x, int y, int z, int top)                /* a post in the water, from the bottom up to level `top` */
{
    const int foot = b_abs(x, y, z); if (foot < 0 || cuts(foot)) return;
    for (int l = z; l <= top; l++) { const int i = b_abs(x, y, l); if (i < 0 || (s_fl[i] & F_FIX) || (C1[i] & (C_BLOCK | C_AUX)) || (l > z && (C1[i] & C_FLOOR))) return; s_fl[i] &= (uint8_t)~F_KEEP; b_put(x, y, l, 1, P_PIPE); }
}
static bool insel_isit(int x, int y, int what, bool near) { return insel_at(x, y) == what && (what != insel_LAND || ((abs(x - insel_.sx) < 5 && y > insel_.sy - 5) == near)); }
static void insel_rows(int what, bool near, int z, int h, unsigned how, int *room)
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        if (!insel_isit(x, y, what, near)) continue;
        int e = x; while (insel_isit(e + 1, y, what, near)) e++;
        const int r = b_room(x, y, e, y, z, h, how | (*room ? R_ADD : 0)); if (!*room) *room = r;
        x = e;
    }
}
static void insel_water(void)
{
    const int bed = insel_.bed, deep = GROUND - bed; int r = 0;
    b_beat("See", insel_.q > 3 ? 1 : 2, 1);
    if (insel_.q && !insel_.bog) {
        for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_at(x, y) == insel_LAKE) { int e = x; while (insel_at(e + 1, y) == insel_LAKE) e++; if (!r) r = b_pool(x, y, e, y, GROUND, insel_.q); else b_pooladd(x, y, e, y); x = e; }
    } else {
        insel_rows(insel_LAKE, false, bed, deep, R_SKY | R_PLATE, &r);
        if (insel_.bog) b_flood(r, insel_.q);
    }
    insel_.lake = r; b_use(r, insel_.q > 3 ? T_POOL : T_HALL);
    for (int k = 0; k < insel_.nbeach; k++) { const int *b = insel_.beach[k]; b_stairs(b[0] - 2 * deep * DX[b[2]], b[1] - 2 * deep * DY[b[2]], bed, b[2], deep); }
}
static void insel_gangways(void)
{
    b_beat("Insel", 1, 1); int r = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_.br[y][x]) {        /* a beam in the water; one can swim below it */
        b_fill(x, y, x, y, GROUND - 1, GROUND - 1); s_fl[b_abs(x, y, GROUND)] &= (uint8_t)~F_KEEP;
        const int w = b_way(x, y, x, y, GROUND, R_SKY | (r ? R_ADD : 0)); if (!r) r = w;
    }
    insel_task(r, T_WAY);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_.br[y][x] && (x + y) % 2 == 0) for (int d = 0; d < 4; d++) {     /* posts on both sides, one sees them stand in the water */
        const int X = x + DX[d], Y = y + DY[d], e = (d + 1) & 3; if (insel_at(X, Y) != insel_LAKE || insel_.br[Y][X] || insel_.hold[Y][X] >= 2) continue;
        if (!insel_dry(x + DX[e], y + DY[e]) || !insel_dry(x - DX[e], y - DY[e])) continue;
        bool free = true; for (int q = 0; q < 4; q++) free &= insel_at(X + DX[q], Y + DY[q]) == insel_LAKE;
        if (free) insel_post(X, Y, insel_.bed, GROUND);
    }
}
static void insel_boat(void)                                        /* a hull with a gap in its side, the mast still stands */
{
    if (!insel_.nboat) {                                            /* no room for a boat: only what fell out of one */
        int n = 0, bx = 0, by = 0, d = 0; for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) for (int e = 1; e < 3; e++) if (insel_at(x, y) == insel_LAKE && insel_at(x + DX[e], y + DY[e]) == insel_LAKE && insel_.hold[y][x] < 2 && insel_.hold[y + DY[e]][x + DX[e]] < 2 && insel_next(x, y, insel_LAKE) > 2 && airy(b_abs(x, y, insel_.bed)) && airy(b_abs(x + DX[e], y + DY[e], insel_.bed)) && lot(&n)) { bx = x; by = y; d = e; }
        if (n) { b_box(bx, by, insel_.bed, 0, 0); b_box(bx + DX[d], by + DY[d], insel_.bed, 0, 0); }
        return;
    }
    const int len = insel_.boat[3], z = insel_.bed, gap = 1 + b_rn(len - 2); const bool m = b_rn(2); b_site(insel_.boat[0], insel_.boat[1], 3, len, insel_.boat[2], m);
    for (int y = 1; y < len; y++) for (int s = 0; s < 3; s += 2) if (y != gap || !s) b_fill(s, y, s, y, z, z);
    b_fill(1, 0, 1, 0, z, z); b_fill(1, len - 1, 1, len - 1, z, z);
    for (int y = 0; y < len && z < GROUND - 1; y++) for (int x = 0; x < 3; x++) if (b_solid(x, y, z)) s_rm[b_abs(x, y, z + 1)] = 0;       /* nobody walks on the gunwale */
    insel_post(1, 0, z + 1, GROUND + 1);
    b_box(1, 1, z, 0, 0); if (len > 4 && want.gear) b_box(1, len - 2, z, 0, 0);
    b_end();
}
static void insel_roof(int w, int d, int z, int style, int stack)   /* timber laid up to a ridge or to a flat top, a chimney */
{
    switch (style) {
    case 0: b_fill(1, 1, w - 2, d - 2, z, z); b_fill(2, 2, w - 3, d - 3, z + 1, z + 1); break;       /* hipped */
    case 1: for (int k = 0; 2 * k < w - 2; k++) b_fill(k + 1, 0, w - 2 - k, d - 1, z + k, z + k); break;        /* the gable looks to the lake */
    case 2: b_fill(0, 1, w - 1, d - 2, z, z); b_fill(0, 2, w - 1, d - 3, z + 1, z + 1); break;       /* the ridge runs along the front */
    case 3: b_fence(0, 0, w - 1, d - 1, z, 1, P_PIPE); b_fill(1, 1, 3, 2, z, z + 1); break;          /* flat, a hatch and a railing */
    default: b_fill(0, 0, w - 1, 1, z, z + 1); b_fill(0, 2, w - 1, 3, z, z);                         /* a slope from the back to the front */
    }
    const int x = stack ? w - 2 : 1; b_fill(x, 1, x, 1, z, z + 2 + (style == 1));
}
static void insel_thehut(void)
{
    const int w = insel_.hw, d = insel_.hd, z = insel_.z, m = w / 2, style = b_rn(5), stack = b_rn(2), up = insel_.up; int r;
    b_beat("Huette", insel_.shut ? 3 : 2, 1);
    if (z > GROUND) {                                               /* on a mound: wide steps, the terrace before the door */
        const int x0 = insel_.hx, y0 = insel_.hy; b_fill(x0, y0, x0 + w - 1, y0 + d + 1, GROUND, z - 1);
        r = b_room(x0, y0 + d, x0 + w - 1, y0 + d + 1, z, 1, R_SKY); b_use(r, T_WAY);
        b_steps(x0 + m - 1, y0 + d + 5, x0 + m + 1, y0 + d + 5, GROUND, 0, 2);
        b_put(x0 + m - 2, y0 + d + 2, GROUND, 3, P_PIPE); b_put(x0 + m + 2, y0 + d + 2, GROUND, 3, P_PIPE);
    }
    b_site(insel_.hx, insel_.hy, w, d, 0, insel_.mir);
    b_fill(0, 0, w - 1, d - 1, z, z + (up ? 3 : 1));
    insel_.hut = r = b_room(1, 1, w - 2, d - 2, z, 1, 0); b_use(r, insel_.shut ? T_GUARD : T_HALL);
    if (!up) b_fill(1, 1, 2, 1, z, z);                               /* the chimney corner: room for the shaft of a lift */
    if (w > 7) b_put(m, 3, z, 1, P_PIPE);
    if (up) {
        b_beat("Obergeschoss", 3, 1);
        insel_.upper = r = b_room(1, 1, w - 2, d - 2, z + 2, 1, 0); b_use(r, T_GUARD);
        if (insel_.inner) b_stairs(3, 1, z, 1, 2);
        else { b_stairs(-1, d - 1, z, 0, 2); b_floor(-1, 1, -1, 1, z + 2); b_arch(0, 1, z + 2, 1); b_put(-1, 0, z, 3, P_STONE); }
        if (insel_.deck) {                                          /* a balcony on posts along the front */
            b_fill(0, d, w - 1, d, z + 1, z + 1); r = b_room(0, d, w - 1, d, z + 2, 1, R_SKY); b_use(r, T_WAY);
            for (int x = 0; x < w; x += 2) if (x != m) b_put(x, d, z, 1, P_PIPE);
            b_arch(m, d - 1, z + 2, 2);
        }
    }
    for (int l = 0; l < 2; l++) for (int x = 1; x < w - 1; x++) if (abs(x - m) > 1 && ((x ^ m) & 1) == 0 && (l ? up : !insel_.shut)) { b_clear(x, d - 1, x, d - 1, z + 2 * l, z + 2 * l); b_put(x, d - 1, z + 2 * l, 1, P_PIPE); }     /* windows with bars */
    insel_roof(w, d, z + (up ? 4 : 2), style, stack);
    if (insel_.shut) { for (int k = 0; k < insel_.nbolt; k++) if (insel_.where[k] == insel_ATHUT) { insel_.lock[k] = b_lock(insel_.what[k], m, d - 1, z, 0); b_beside(m, d - 1, z, 0, SG_LOCK); } b_shut(1, 1, w - 2, d - 2, z); }
    else b_door(m, d - 1, z, 0);
    b_end();
}
static void insel_thelight(void)                                    /* a winding stair in a tower of five by five, a gallery round the light on its top */
{
    if (!insel_.light) return;
    const insel_Lot *l = &insel_.tower; const int n = insel_.tall, z = GROUND + n; int tx, ty;
    b_site(l->x, l->y, 5, 7, l->t, false); b_site(0, 0, 5, 5, 3, false);
    b_beat("Leuchtturm", 3, 1);
    b_fill(0, 0, 4, 4, GROUND, z - 1); b_spiral(1, 1, GROUND, n, &tx, &ty);
    insel_.top = b_room(0, 0, 4, 0, z, 1, R_SKY); b_room(0, 4, 4, 4, z, 1, R_SKY | R_ADD); b_room(0, 1, 0, 3, z, 1, R_SKY | R_ADD); b_room(4, 1, 4, 3, z, 1, R_SKY | R_ADD); b_use(insel_.top, T_GUARD);
    b_put(2, 2, z + 1, 1, P_FIELD);
    for (int l = GROUND + 1; l < z - 1; l++) for (int d = 0; d < 4; d++) { const int x = 2 + 2 * DX[d], y = 2 + 2 * DY[d]; if (((l + d) & 1) == 0 && b_open(2 + DX[d], 2 + DY[d], l) && b_solid(x, y, l)) { b_clear(x, y, x, y, l, l); b_put(x, y, l, 1, P_PIPE); } }
    b_door(0, 1, GROUND, 1);
    b_end(); b_end();
}
static void insel_theshed(void)                                     /* tools and stores, the roof slopes away from the hut */
{
    if (!insel_.shed) return;
    b_beat("Huette", 2, 1); b_site(insel_.shx, insel_.hy + 1, 3, 4, 0, insel_.shx < insel_.hx);
    b_fill(0, 0, 2, 3, GROUND, GROUND + 1); b_fill(0, 0, 0, 3, GROUND + 2, GROUND + 2); b_use(b_room(1, 1, 1, 2, GROUND, 1, 0), T_STORE); b_door(1, 3, GROUND, 0);
    b_end();
}
static void insel_wellhouses(void)                                  /* a hoist under a small roof: the shaft itself is dug when it is known where it leads to */
{
    b_beat("Insel", 1, 1);
    for (int k = 0; k < insel_.nwell; k++) {
        const insel_Lot *l = &insel_.well[k]; b_site(l->x, l->y, 3, 7, l->t, false);
        b_fill(0, 0, 2, 4, GROUND, GROUND + 1); b_fill(1, 0, 1, 3, GROUND + 2, GROUND + 2); b_use(b_room(1, 2, 1, 4, GROUND, 1, 0), T_NONE); b_shut(1, 2, 1, 4, GROUND);
        b_end();
    }
}
static void insel_gatehouse(void)
{
    const int f = insel_.gf, z = insel_.gz, tall = 2 + b_rn(2), style = b_rn(3); int r, y = f;
    if (z > GROUND) b_fill(insel_.gx, insel_.gy, insel_.gx + 4, insel_.gy + f + insel_.gp, GROUND, z - 1);
    b_beat("Tor", 4, 0);
    b_site(insel_.gx, insel_.gy, 5, f + 3, 0, false);
    b_fill(0, 0, 4, f, z, z + tall - 1);
    if (style == 0) { b_fill(0, f, 0, f, z + tall, z + tall + 1); b_fill(4, f, 4, f, z + tall, z + tall + 1); }
    else if (style == 1) b_fill(1, 0, 3, f, z + tall, z + tall); else { b_fill(0, 0, 4, 0, z + tall, z + tall + 1); b_fill(2, f, 2, f, z + tall, z + tall); }
    if (z > GROUND) { insel_.gate = r = b_room(0, f + 1, 4, f + insel_.gp, z, 1, R_SKY); b_use(r, T_NONE); }
    b_exit(2, 1, z, 2);
    y = 2; for (int k = insel_.nbolt - 1; k >= 0; k--) if (insel_.where[k] == insel_ATGATE) { insel_.lock[k] = b_lock(insel_.what[k], 2, y, z, 0); if (y == f) b_beside(2, y, z, 0, SG_EXIT); y++; }       /* from the exit outwards */
    if (z == GROUND) { insel_.gate = r = b_room(1, f + 1, 3, f + 1, z, 1, R_SKY); b_room(0, f + 2, 4, f + 2, z, 1, R_SKY | R_ADD); b_use(r, T_NONE); }
    for (int s = 1; s < 4; s++) b_keep(s, f + 1, z);
    for (int s = 0; s < 5; s += 4) {
        if (z == GROUND) b_put(s, f + 1, z, 1 + (style == 2), style == 1 ? P_STATUE : P_PIPE);
        if (z == GROUND || (s != 0) != (insel_.side == 3)) b_egg(z > GROUND ? s : s ? 3 : 1, f + insel_.gp, z, 4);
    }
    if (want.monsters) b_egg(2, f + 2 - (z > GROUND ? 1 : 0), z, 4);
    b_end();
    for (int b = insel_.gy; b <= insel_.gy + f; b++) b_shut(insel_.gx, b, insel_.gx + 4, b, z);
    if (z == GROUND) return;
    const int from = insel_.side == 3 ? insel_.gx + 5 : insel_.hx + insel_.hw, to = insel_.side == 3 ? insel_.hx - 1 : insel_.gx - 1, row = insel_.row, len = to - from + 1;
    
    b_arch(insel_.side == 3 ? insel_.hx : insel_.hx + insel_.hw - 1, row, z, insel_.side);
    const int g = from + (len > 4 ? 1 + b_rn(len - 3) : (len - 2) / 2);
    b_fill(from, row, to, row, z - 1, z - 1); r = b_way(from, row, to, row, z, R_SKY); insel_task(r, T_NONE);
    for (int k = 0; k < insel_.nbolt; k++) if (insel_.where[k] == insel_BRIDGE) { b_clear(g, row, g + 1, row, z - 1, z - 1); insel_.lock[k] = b_lock(LK_FLOOR, g, row, z, 1); }
    for (int k = from; k <= to; k++) if ((k < g || k > g + 1) && insel_at(k, row) == insel_LAKE && !insel_.br[row][k] && insel_.hold[row][k] != 2 && (k == g - 1 || k == g + 2)) insel_post(k, row, insel_.bed, z - 2);
}
static void insel_trees(void)                                       /* the woods round the lake, single trees and clumps on the land, never where they would close a way */
{
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_at(x, y) == insel_OUT) b_put(x, y, GROUND, 1, P_STATUE);
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) {
        const bool roll = b_pct(30); const int i = b_abs(x, y, GROUND);
        if (!roll || insel_at(x, y) != insel_LAND || insel_.hold[y][x] || !airy(i) || !stands(i) || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN)) || cuts(i) || (abs(x - insel_.sx) < 3 && y > insel_.hy)) continue;
        b_put(x, y, GROUND, 1, P_STATUE);
    }
    if (insel_.q > 3) return;
    for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {      /* reeds and drift wood in what is left of the lake */
        const bool roll = b_pct(9); const int i = b_abs(x, y, insel_.bed);
        if (!roll || insel_at(x, y) != insel_LAKE || insel_.hold[y][x] >= 2 || !airy(i) || insel_.br[y][x] || cuts(i) || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN))) continue;
        b_put(x, y, insel_.bed, 1, P_STATUE);
    }
}
static void insel_plank(int x, int y) { if (insel_at(x, y) == insel_LAND) { b_clear(x, y, x, y, GROUND, GROUND); b_keep(x, y, GROUND); } }
static void insel_surface(void)
{
    static const int PAIR[5][2] = { { 12, 3 }, { 18, 19 }, { 4, 7 }, { 10, 14 }, { 12, 15 } };
    const int pair = b_rn(5); const bool swim = b_pct(55); b_family(PAIR[pair][0], insel_.q > 3 && swim ? 17 : PAIR[pair][1]);
    int near = 0, far = 0;
    b_beat("Ankunft", 0, 1); insel_rows(insel_LAND, true, GROUND, 1, R_SKY | R_PLATE, &near); insel_task(near, T_REST);
    b_beat("Insel", 1, 1); insel_rows(insel_LAND, false, GROUND, 1, R_SKY | R_PLATE, &far); insel_task(far, T_HALL);
    insel_water(); insel_gangways(); insel_boat();
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (insel_.hold[y][x] == 3) insel_post(x, y, insel_.bed, GROUND);
    if (insel_.z == GROUND) {                                       /* planks from the water to the door */
        const int door = insel_.hx + insel_.hw / 2, y0 = insel_.hy + insel_.hd;
        for (int y = y0; y < insel_.sy; y++) insel_plank(insel_.sx, y);
        for (int x = insel_.sx < door ? insel_.sx : door; x <= insel_.sx || x <= door; x++) insel_plank(x, y0);
    }
    insel_thehut(); insel_theshed(); insel_gatehouse(); insel_thelight(); insel_wellhouses();
    b_start(insel_.sx, insel_.sy, insel_.sx + insel_.aside, insel_.sy + 1, GROUND, 0);
    insel_trees();
}

/* ---------------------------------------------------------------- the levels below; each draws itself in a rectangle w x h, w is never less than h */
static int insel_high(int x0, int y0, int x1, int y1, int z) { return z < 2 ? 1 : b_high(x0, y0, x1, y1, z, 2); }       /* the lowest level is low, else its roof would be missing in the floor above */
static int insel_box(int x0, int y0, int x1, int y1, int z, int task)
{
    const int r = b_room(x0, y0, x1, y1, z, insel_high(x0, y0, x1, y1, z), 0); b_use(r, task);
    return r;
}
static int insel_role(void) { static const int R[6] = { T_STORE, T_NEST, T_GRAVES, T_HALL, T_NEST, T_GRAVES }; return R[b_rn(6)]; }
static void insel_cellar(int w, int h, int z)                       /* a hall on posts, a passage with chambers on its other side, a store passage above the hall */
{
    const int hw = w > 18 ? 9 : 7, c = w - hw - 2, lh = 4, n = (h + 1) / 4, hb = h > 12 ? h - 1 - (h > 14) : h, y1 = h > 12 ? hb - 2 : h - 1, hi = insel_high(c + 2, lh, w - 1, y1, z), step = 2 + b_rn(2); int r;
    b_beat("Keller", 2, 1);
    r = b_room(c + 2, lh, w - 1, y1, z, hi, 0); b_use(r, T_HALL); b_pillars(c + 3, lh + 1, w - 2, y1 - 1, z, hi, step, P_PIPE); insel_goal(r, z);
    insel_task(b_way(c, 0, c, h - 1, z, 0), T_WAY);
    for (int k = 0; k < n; k++) {
        const int y0 = k * 4, y1 = k == n - 1 ? h - 1 : y0 + 2, less = c - 4 > 0 ? b_rn(2) + c - 5 : 0, task = insel_role(), a = y0 + b_rn(y1 - y0 + 1);
        r = insel_box(less, y0, c - 2, y1, z, task); if (k != n / 2) insel_goal(r, z);
        if ((k & 1) && s_ndoor < 9) b_door(c - 1, a, z, 1); else b_arch(c - 1, a, z, 1);
    }
    const int up = b_rn(2), dn = b_rn(2), a = lh + up, e = y1 - dn; b_arch(c + 1, a, z, 1); b_arch(c + 1, e, z, 1);
    insel_task(b_way(c + 1, 1, w - 1, 1, z, 0), T_CELLS);
    for (int x = c + 3 + b_rn(2); x < w - 1; x += 3) { const int u = b_rn(2); b_way(x, u ? 0 : 2, x, u ? 0 : 2, z, R_ADD); }
    b_way(w - 1, 2, w - 1, 2, z, R_ADD); b_arch(w - 1, 3, z, 2);
    if (hb < h) { insel_task(b_way(c + 1, hb, w - 2, hb, z, 0), T_CELLS); b_arch(w - 2, hb - 1, z, 2); for (int x = c + 2 + b_rn(2); x < w - 3 && hb < h - 1; x += 3) b_way(x, h - 1, x, h - 1, z, R_ADD); }
}
static void insel_drift(int x, int y0, int y1, int z, int s)        /* a drift that steps aside half way */
{
    const int m = (y0 + y1) / 2; insel_task(b_way(x, y0, x, m, z, 0), T_WAY); b_way(x, m, x + s, m, z, R_ADD); b_way(x + s, m, x + s, y1, z, R_ADD);
}
static void insel_gallery(int w, int h, int z)                      /* the main road two wide, drifts to both sides, their ends joined in pairs or widened to a chamber */
{
    const int m = h / 2 - b_rn(2), hi = insel_high(0, m, w - 1, m + 1, z), n = w > 18 ? 5 : w > 14 ? 4 : 3, step = (w - 3) / (n - 1), o = b_rn(2);
    b_beat("Stollen", 2, 1); int r = b_room(0, m, w - 1, m + 1, z, hi, 0); b_use(r, T_HALL);
    for (int s = 0; s < 2; s++) {
        int end[6], edge = s ? h - 1 : 0;
        for (int k = 0; k < n; k++) { const int x = 1 + k * step, aside = b_rn(3) - 1, X = insel_lim(x + aside, 1, w - 2); end[k] = X; insel_drift(x, s ? m + 2 : m - 1, s ? h - 2 : 1, z, X - x); }
        for (int k = 0; k < n; k++) {
            if (((k + s + o) & 1) && k + 1 < n) { insel_task(b_way(end[k], edge, end[k + 1], edge, z, 0), T_WAY); k++; continue; }
            r = insel_box(end[k] - 1, s ? h - 3 : 0, end[k] + 1, s ? h - 1 : 2, z, k & 1 ? T_STORE : T_NEST); insel_goal(r, z);
        }
    }
}
static bool insel_onepiece(int z, int x, int y)                     /* everybody who stands on this level gets everywhere on it with dry feet */
{
    static uint8_t m[AREA]; static int q[AREA]; int h = 0, t = 0, all = 0; const int s = b_abs(x, y, z); memset(m, 0, sizeof m); m[s % AREA] = 1; q[t++] = s;
    #define insel_FOOT(j) (airy(j) && stands(j) && !stairlo(j))
    while (h < t) { const int i = q[h++]; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && !m[j % AREA] && insel_FOOT(j)) { m[j % AREA] = 1; q[t++] = j; } } }
    for (int i = z * AREA; i < (z + 1) * AREA; i++) all += insel_FOOT(i);
    #undef insel_FOOT
    return t == all;
}
static void insel_grotto(int w, int h, int z)                       /* one great cave with water in it, tunnels like the arms of a star, a den at the end of each */
{
    const int in = w > 16 ? 4 : 3, hi = insel_high(in, in - 1, w - 1 - in, h - in, z); int r;
    b_beat("Grotte", 3, 1); r = b_cave(in, in - 1, w - 1 - in, h - in, z, hi, 47); b_use(r, T_HALL);
    for (int k = 0; k < 4; k++) {
        const int dw = 3 + b_rn(2), x0 = k & 1 ? w - dw : 0, y0 = k & 2 ? h - 3 : 0, task = insel_role(); r = insel_box(x0, y0, x0 + dw - 1, y0 + 2, z, task); insel_goal(r, z);
        b_tunnel(k & 1 ? w - 2 : 1, k & 2 ? h - 2 : 1, w / 2, h / 2, z, 35);
    }
    const int s = b_rn(2); b_tunnel(1, s ? h - 2 : 1, w - 2, s ? h - 2 : 1, z, 25);
    bool lake = false;
    for (int t = 0; t < 4 && insel_.pool && z > 2 && !lake; t++) {
        b_save(3); const int l = b_lake(w / 2, h / 2, w / 4 + 1 - t, h / 4 + 1 - t / 2, z, want.water == 2 ? 3 : 2);
        if (l) { b_use(l, T_POOL); lake = b_shore(w / 2, h / 2, z) && insel_onepiece(z, 1, 1); }
        if (!lake) b_undo(3);
    }
    for (int y = h / 2 - 3; !lake && y <= h / 2 + 3; y += 2) for (int x = w / 2 - 3; x <= w / 2 + 3; x += 2) if (b_stand(x, y, z) && !cuts(b_abs(x, y, z))) b_put(x, y, z, hi, P_PIPE);
}
static void insel_cistern(int w, int h, int z)                      /* a basin under a roof on columns, planks across it, chambers along one side */
{
    const int x0 = 4, y1 = h - 5; const int all = w; w = w > 14 ? 14 : w; const int hi = insel_high(x0, 0, w - 1, y1, z), mx = (x0 + w - 1) / 2; int r;
    b_beat("Zisterne", 2, 1); r = b_room(x0, 0, w - 1, y1, z, hi, 0); b_use(r, T_HALL); insel_goal(r, z);
    if (insel_.pool && z > 2) {
        const int less = b_rn(2), q = want.water == 2 ? 4 : 2 + less; b_use(b_pool(x0 + 2, 2, w - 3, y1 - 2, z, q), T_POOL);
        b_poolsteps(w - 2, y1 / 2 == y1 - 2 ? y1 / 2 - 1 : y1 / 2, z, 1);
        for (int y = 3; y < y1 - 2; y += 2) for (int x = x0 + 3; x < w - 5; x += 2) if (abs(x - mx) > 1 && y != y1 / 2) insel_post(x, y, z - 1, z + hi - 1);
        b_floor(mx, 2, mx, y1 - 2, z);
    } else b_pillars(x0 + 2, 2, w - 3, y1 - 2, z, hi, 2 + b_rn(2), P_PIPE);
    for (int k = 0, n = (h - 4) / 4; k < n; k++) {
        const int y0 = k * 4, y2 = k == n - 1 ? y1 : y0 + 2, a = b_rn(y2 - y0 + 1), b = b_rn(3); r = insel_box(0, y0, 2, y2, z, k & 1 ? T_STORE : T_NEST); insel_goal(r, z);
        b_arch(3, y0 + a, z, 1); if (k) b_arch(b, y0 - 1, z, 2);
    }
    if (all > w + 1) { insel_task(b_way(all - 1, 1, all - 1, h - 3, z, 0), T_WAY); b_way(w, 1, all - 2, 1, z, R_ADD); b_way(w - 1, h - 3, all - 2, h - 3, z, R_ADD); if (all > w + 2) b_way(all - 2, h / 2, all - 2, h / 2, z, R_ADD); }
    insel_task(b_way(1, h - 3, w - 2, h - 3, z, 0), T_CELLS); for (int x = 3 + b_rn(2); x < w - 3; x += 3 + b_rn(2)) b_way(x, h - 2, x, h - 1, z, R_ADD);
    b_arch(1, h - 4, z, 2); b_arch(w - 2, h - 4, z, 2);
}
static void insel_nodes(int w, int h, int z)                        /* what smugglers need: chambers of every shape, joined by crooked passages to a ring */
{
    static const int RING[6] = { 0, 1, 2, 5, 4, 3 }, SNAKE[9] = { 0, 1, 2, 5, 4, 3, 6, 7, 8 }; const bool nine = w > 18; const int n = nine ? 9 : 6, rows = nine ? 3 : 2; int px[9], py[9], r;
    for (int k = 0; k < n; k++) {
        const int gx = k % 3, gy = k / 3, a = b_rn(3) - 1, b = b_rn(3) - 1; px[k] = insel_lim((2 * gx + 1) * w / 6 + a, 2, w - 3); py[k] = insel_lim((2 * gy + 1) * h / (2 * rows) + b, 2, h - 3);
    }
    b_beat("Verstecke", 2, 2);
    for (int k = 0; k < n; k++) {
        const int rx = 1 + b_rn(2), ry = 1 + (rx < 2 ? b_rn(2) : b_rn(4) == 0), form = b_rn(3), task = insel_role(), x0 = insel_lim(px[k] - rx, 0, w - 3), y0 = insel_lim(py[k] - ry, 0, h - 3), x1 = insel_lim(px[k] + rx, 2, w - 1), y1 = insel_lim(py[k] + ry, 2, h - 1), hi = insel_high(x0, y0, x1, y1, z);
        const bool large = x1 - x0 > 3 && y1 - y0 > 3; r = b_room(x0, y0, x1, y1, z, hi, (form == 1 && large ? R_ROUND : 0)); b_use(r, task); insel_goal(r, z);
        if (form == 2 && large) b_pillars(x0 + 1, y0 + 1, x1 - 1, y1 - 1, z, hi, 2, P_PIPE);
    }
    for (int k = 0; k < n; k++) { const int a = nine ? SNAKE[k] : RING[k], b = nine ? SNAKE[(k + 1) % 9] : RING[(k + 1) % 6]; b_tunnel(px[a], py[a], px[b], py[b], z, 30); }
   
}
static void insel_ward(int w, int h, int z)                         /* a guard room, the passage round it, cells along both its long sides */
{
    const int hi = insel_high(2, 5, w - 3, h - 6, z); int r;
    b_beat("Kerker", 2, 1);
    insel_task(b_way(0, 3, w - 1, 3, z, 0), T_WAY); b_way(w - 1, 3, w - 1, h - 4, z, R_ADD); b_way(w - 1, h - 4, 0, h - 4, z, R_ADD); b_way(0, h - 4, 0, 3, z, R_ADD);
    r = b_room(2, 5, w - 3, h - 6, z, hi, 0); b_use(r, T_HALL); insel_goal(r, z);
    if (h > 15) b_pillars(4, h / 2 - 1, w - 5, h / 2 + 1, z, hi, 2 + b_rn(2), P_PIPE); else b_pillars(4, h / 2, w - 5, h / 2, z, hi, 3, P_PIPE);
    const int a = 3 + b_rn(3), b = 3 + b_rn(3), side = b_rn(2); b_arch(a, 4, z, 2); b_arch(w - 1 - b, h - 5, z, 2); if (h > 12) b_arch(side ? 1 : w - 2, h / 2, z, 1);
    for (int s = 0; s < 2; s++) for (int x = b_rn(2), k = 0; x + 1 < w; k++) {
        const int cw = 2 + (b_rn(3) == 0 && x + 2 < w), open = b_rn(cw), deep = k % 3 == 2 ? 1 : 2, task = b_rn(4) ? T_CELLS : T_STORE;
        r = insel_box(x, s ? h - 2 : 2 - deep, x + cw - 1, s ? h - 3 + deep : 1, z, task); if (k & 1) insel_goal(r, z);
        if ((k + s) % 3 == 0 && s_ndoor < 9) b_door(x + open, s ? h - 3 : 2, z, 2); else b_arch(x + open, s ? h - 3 : 2, z, 2);
        x += cw + 1;
    }
}
static void insel_level(int k)
{
    const int z = insel_.c[k], size = want.size, more = b_rn(3), deeper = b_rn(3); int w = b_by(13, 15, 17, size) + more, h = b_by(12, 13, 15, size) + deeper;
    if (want.levels && !size) { w -= want.levels + 3 * (insel_.nc > 2); h -= want.levels + (insel_.nc > 2 && h > 12); }
    if (want.levels == 2 && size == 1) { w -= 2; h -= 2; }
    if (want.levels == 0) { w += size ? 3 : 2; h += 3; } else if (size == 2) { w++; h++; }
    switch (insel_.kind[k]) {                                       /* a hall grows only so far, the rest of the level is for passages */
    case insel_WARD: if (w > 17) w = 17; if (h > 15) h = 15; break;
    case insel_CELLAR: if (h > 16) h = 16; break;
    case insel_CISTERN: if (h > 14) h = 14; break;
    default: break;
    }
    if (w > 21) w = 21;
    if (h > 21) h = 21;
    if (insel_.kind[k] == insel_WARD && h < 14) h = 14;
    if (w < h) w = h;
    const int turn = b_rn(4), W = turn & 1 ? h : w, H = turn & 1 ? w : h, ox = b_rn(22 - W), oy = b_rn(22 - H); const bool m = b_rn(2);
    b_site(1 + ox, 1 + oy, w, h, turn, m);
    switch (insel_.kind[k]) {
    case insel_CELLAR: insel_cellar(w, h, z); break;
    case insel_GALLERY: insel_gallery(w, h, z); break;
    case insel_GROTTO: insel_grotto(w, h, z); break;
    case insel_CISTERN: insel_cistern(w, h, z); break;
    case insel_WARD: insel_ward(w, h, z); break;
    default: insel_nodes(w, h, z);
    }
    b_end();
}

/* ---------------------------------------------------------------- ways up and down */
static void insel_walked(uint32_t mask, int mode) { static uint32_t c[CELLS]; memcpy(c, C1, sizeof c); if (ground()) reach(mask, mode); memcpy(C1, c, sizeof c); }
static bool insel_link(int x0, int y0, int x1, int y1, int lo, int hi, int lift)        /* lift: 1 a lift, 0 stairs; whichever end is in the rock is joined to what is nearest */
{
    static const unsigned HOW[3] = { 0, CL_LOW, CL_LOW | CL_HIGH }; const bool air = hi >= insel_.bed;
    if (lift && s_nlift > 5) return false;
    for (int t = 0; t < 6; t++) {
        const unsigned how = HOW[t / 2] & (air ? (unsigned)CL_LOW : ~0u); int lx = 0, ly = 0, hx = 0, hy = 0; b_save(2);
        const bool ok = lift ? b_findshaft(x0, y0, x1, y1, lo, hi, how, &lx, &ly, &hx, &hy) : b_findclimb(x0, y0, x1, y1, lo, hi, how | (air ? CL_OPEN : 0), &lx, &ly, &hx, &hy);
        if (!ok) { t |= 1; continue; }
        if ((!(how & CL_LOW) || b_join(lx, ly, lo)) && (!(how & CL_HIGH) || b_join(hx, hy, hi)) && !s_bad) return true;
        b_undo(2);
    }
    return false;
}
static bool insel_shaft(int k, int z)                               /* the hoist in well house k leads down to level z */
{
    const insel_Lot *l = &insel_.well[k]; b_site(l->x, l->y, 3, 7, l->t, false); for (int y = 2; y < 5; y++) s_fl[b_abs(1, y, GROUND)] &= (uint8_t)~F_SHUT;       /* nothing else comes up in there */
    bool ok = insel_link(1, 1, 1, 1, z, GROUND, 1);
    for (int t = 0, d = b_rn(4); t < 4 && !ok && s_nlift < 6; t++) {
        b_save(2); const int u = 1 + DX[(d + t) & 3], v = 1 + DY[(d + t) & 3]; if (!b_solid(1, 1, z - 1)) break;
        for (int l = z; l < GROUND; l++) for (int e = 0; e < 5; e++) { const int i = b_abs(1 + (e < 4 ? DX[e] : 0), 1 + (e < 4 ? DY[e] : 0), l); ok |= i < 0 || (s_fl[i] & (F_FIX | F_TAKEN | F_KEEP)) || thing_(i) >= 0; }
        if (ok) { ok = false; break; }                              /* there is something in the way */
        b_lift(1, 1, z, GROUND, (d + t) & 3, 2); ok = !s_bad && b_join(u, v, z) && !s_bad; if (!ok) b_undo(2);
    }
    if (!s_bad) b_shut(1, 2, 1, 4, GROUND);
    b_end();
    return ok;
}
static bool insel_hutshaft(int z)
{
    if (insel_.shut || insel_.up || insel_.z > GROUND) return false;
    b_site(insel_.hx, insel_.hy, insel_.hw, insel_.hd, 0, insel_.mir); const bool ok = insel_link(1, 1, 1, 1, z, GROUND, 1); b_end();
    return ok;
}
static bool insel_down(int z)                                       /* stairs from the open ground, or from the bottom of the empty lake */
{
    const bool first = b_rn(2); if (!insel_.q && first && insel_link(1, 1, 21, 21, z, insel_.bed, 0)) return true;
    return insel_link(1, 1, 21, 21, z, GROUND, 0) || (!insel_.q && insel_link(1, 1, 21, 21, z, insel_.bed, 0));
}
static void insel_tidy(int z)                                       /* what was drawn beside the rest is joined to it, or it was only a corner and becomes rock again */
{
    static uint8_t m[AREA]; static int q[AREA];
    for (int guard = 0; guard < 5; guard++) {
        int s = -1, h = 0, t = 0; insel_walked(s_nlock ? (1u << s_nlock) - 1 : 0, DRY);
        for (int i = z * AREA; i < (z + 1) * AREA && s < 0; i++) if (s_rm[i] && s_vis[i] < 0 && airy(i) && stands(i) && !wetc(i) && !s_room[s_rm[i]].wet) s = i;
        if (s < 0) return;
        memset(m, 0, sizeof m); m[s % AREA] = 1; q[t++] = s; bool fix = false;
        while (h < t) { const int i = q[h++]; fix |= (s_fl[i] & F_FIX) != 0; for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (j >= 0 && airy(j) && !m[j % AREA]) { m[j % AREA] = 1; q[t++] = j; } } }
        if (t < 9 && !fix) for (int k = 0; k < t; k++) wall_(q[k]); else if (!b_join(cx(s), cy(s), z)) return;
    }
}
static bool insel_below(void)
{
    unsigned used = 0; const bool two = b_rn(2);
    for (int k = 0; k < insel_.nc; k++) {
        const int z = insel_.c[k], goals = insel_.ngoal; bool ok = false; const unsigned was = used;
        for (int t = 0; t < 7 && !ok; t++) {
            b_save(1); insel_.ngoal = goals; used = was; insel_level(k); int n = 0; const bool half = b_rn(2);
            if (!s_bad) {
                if (k == 0) {
                    n += insel_hutshaft(z);
                    if (want.levels == 2 || (want.levels && n < 1) || !insel_.nwell) n += insel_down(z);
                    for (int q = 0; q < insel_.nwell; q++) if (n < (insel_.nc > 1 ? 1 : 2) && !(used >> q & 1) && insel_shaft(q, z)) { used |= 1u << q; n++; }
                    if (n < 1) n += insel_down(z);
                } else {
                    const int up = insel_.c[k - 1], la = want.levels == 2 ? b_rn(3) == 0 : 1, lb = want.levels == 0 ? 1 : b_rn(2);
                    for (int q = 0; q < insel_.nwell; q++) if (!(used >> q & 1) && (k == insel_.nc - 1 || (two && !n)) && insel_shaft(q, z)) { used |= 1u << q; n++; }
                    n += insel_link(half ? 1 : 11, 1, half ? 11 : 21, 21, z, up, la);
                    if (n < 2) n += insel_link(half ? 11 : 1, 1, half ? 21 : 11, 21, z, up, lb);
                    if (n < 2) n += insel_link(1, 1, 21, 21, z, up, !lb);
                }
                ok = n >= (k == insel_.nc - 1 ? 2 : 1) - (t > 4); if (ok) { insel_tidy(z); ok = b_sound(); }
            }
            if (!ok) b_undo(1);
        }
        if (!ok) FAIL("eine Ebene haengt nicht zusammen");
    }
    for (int q = 0; q < insel_.nwell; q++) if (!(used >> q & 1)) for (int k = insel_.nc - 1; k >= 0; k--) if (insel_shaft(q, insel_.c[k])) { used |= 1u << q; break; }
    uint32_t doors = 0;
    for (int q = 0; q < insel_.nwell; q++) {                        /* the hoist is the way home: its door opens for whoever comes up, and for good, unless there is no other way down */
        const insel_Lot *l = &insel_.well[q]; int door = -1, foot = 0; b_save(1); b_site(l->x, l->y, 3, 7, l->t, false); if (used >> q & 1) { door = b_lock(LK_SWITCH, 1, 4, GROUND, 2); b_extra(door); b_plate(door, 1, 3, GROUND); foot = b_abs(1, 3, GROUND); } else { insel_box(1, 1, 1, 1, GROUND, T_STORE); b_door(1, 4, GROUND, 0); } b_end();
        bool ok = !s_bad && b_sound(); if (ok && door >= 0) { insel_walked(((1u << s_nlock) - 1) & ~(doors | 1u << door), DRY); for (int l = 0; l < s_nlock && ok; l++) if (doors >> l & 1) ok = s_vis[s_lock[l].sol] >= 0; ok = ok && s_vis[foot] >= 0; if (ok) doors |= 1u << door; }
        if (!ok) b_undo(1);
    }
    return true;
}

/* ---------------------------------------------------------------- the solutions */
static bool insel_wallat(int i, int d)                              /* a wall before the nose where a button or a sign can hang and nobody comes from behind */
{
    const int w = stepc(i, d); if (w < 0 || !hard(w) || (s_fl[w] & F_FIX) || s_sg[w] || (C1[w] & C_PANEL)) return false;
    for (int e = 0; e < 4; e++) if (e != ((d + 2) & 3) && !hard(stepc(w, e))) return false;
    return true;
}
static bool insel_solve(int b, bool beacon)                                      /* the solution of bolt b: the farthest wall of all rooms that are free for it, rather on a level that has none yet */
{
    const uint32_t all = s_nlock ? (1u << s_nlock) - 1 : 0; int best = -1, bi = 0, bd = 0, bg = -1;
    insel_walked(all & ~(1u << insel_.lock[b]), DRY);
    for (int g = 0; g < insel_.ngoal; g++) if (!insel_.goal[g].used) {
        const insel_Goal *o = &insel_.goal[g]; int taken = 0; for (int k = 0; k < insel_.ngoal; k++) taken += insel_.goal[k].used && insel_.goal[k].z == o->z;
        const bool home = insel_.shut && insel_.where[b] != insel_ATHUT && (o->room == insel_.hut || o->room == insel_.upper);       /* the hut was not locked for nothing */
        for (int i = o->z * AREA; i < (o->z + 1) * AREA; i++) if (s_rm[i] == o->room && s_vis[i] > 0 && airy(i) && thing_(i) < 0 && !wetc(i) && !(s_fl[i] & (F_FIX | F_TAKEN | F_KEEP))) for (int d = 0; d < 4; d++) {
            const bool thick = insel_wallat(i, d);
            if (!thick) { const int w = stepc(i, d), u = stepc(i, d ^ 2); if (!home && o->room != insel_.upper && o->room != insel_.top) continue; if (!hard(w) || (C1[w] & C_PANEL) || !airy(u) || !stands(u) || thing_(u) >= 0 || (s_fl[u] & F_FIX) || cuts(i)) continue; }
            int apart = 0; for (int k = 0; k < b; k++) { const int m = s_lock[insel_.lock[k]].sol; if (m >= 0) apart += abs(cx(m) - cx(i)) + abs(cy(m) - cy(i)); }       /* not on the way to another one */
            const int aim = insel_.nc - 1 - b, v = apart * 4 / (b ? b : 1) + s_vis[i] * 2 - taken * 150 + b_rn(9) + (aim >= 0 && o->z == insel_.c[aim] ? 200 : 0) + (home ? 400 : 0) + (beacon && o->room == insel_.top ? 300 : 0);
            if (v > best) { best = v; bi = i; bd = d; bg = g; }
        }
    }
    if (bg < 0) FAIL("kein Platz fuer eine Loesung");
    if (insel_.shut && insel_.where[b] != insel_ATHUT) insel_.homes += insel_.goal[bg].room == insel_.hut || insel_.goal[bg].room == insel_.upper;
    const int x = cx(bi), y = cy(bi), z = cz(bi), X = x + DX[bd], Y = y + DY[bd]; insel_.goal[bg].used = 1; b_use(insel_.goal[bg].room, T_GUARD);
    if (insel_.what[b] == LK_KEY) { b_key(insel_.lock[b], x, y, z); if (insel_wallat(bi, bd)) b_sign(X, Y, z, SG_LOCK); }
    else if (b_press(insel_.lock[b], x, y, z, bd)) b_beside(X, Y, z, bd, SG_EYE);
    return !s_bad;
}
static void insel_lane(const Spot *s, int n, int lock)               /* behind a door a crate on a lane n long, at its end the plate that works this lock */
{
    const int z = s->z; b_spotsite(s); b_way(0, 0, 0, n - 1, z, 0); b_door(0, n, z, 0); for (int y = 0; y < n; y++) b_keep(0, y, z);
    b_hollow(0, 0, 0, n - 3, z, z);
    if (lock >= 0) { b_crates(lock, 0, n - 1, z, 0, n - 2); b_beside(0, n - 1, z, 0, SG_PUSH); }
    b_end();
}
static bool insel_push(int b)                                       /* a bolt of the gate that wants a crate on a plate: the farthest of a few places for it */
{
    Spot s, far = { 0 }; int best = -1; if (insel_.what[b] == LK_KEY || insel_.where[b] != insel_ATGATE) return false;
    insel_walked((s_nlock ? (1u << s_nlock) - 1 : 0) & ~(1u << insel_.lock[b]), DRY);
    for (int t = 0; t < 6; t++) { const int z = insel_.c[t % insel_.nc]; if (!b_spot(1, 1, 21, 21, z, 1, 5, &s)) continue; const int v = s_vis[b_abs(s.x - DX[s.d], s.y - DY[s.d], z)]; if (v > best) { best = v; far = s; } }
    if (best < 20) return false;
    b_save(1); b_beat("Versteck", 0, 3); insel_lane(&far, 5, insel_.lock[b]);
    if (!s_bad && b_sound()) return true;
    b_undo(1);
    return false;
}
static bool insel_store(void)                                       /* a crate pushed onto a plate opens a store in another wall */
{
    int turn[3] = { 0, 1, 2 }; b_mix(turn, insel_.nc);
    for (int t = 0; t < 9; t++) {
        const int z = insel_.c[turn[t % insel_.nc]], n = t < insel_.nc ? 5 : 4, w = t < 2 * insel_.nc ? 3 : 2; Spot s, c; b_save(1);
        if (!b_spot(1, 1, 21, 21, z, 1, n, &s)) continue;
        b_beat("Versteck", 0, 3); insel_lane(&s, n, -1);
        if (!b_spot(1, 1, 21, 21, z, w, 2, &c)) { b_undo(1); continue; }
        const int p = b_spotsite(&c), l = b_lock(LK_WALL, p, 2, z, 0); b_extra(l); insel_box(0, 0, w - 1, 1, z, T_STORE); b_sign(1, -1, z, SG_EYE); b_shut(0, 0, w - 1, 1, z); b_end();
        b_spotsite(&s); b_crates(l, 0, n - 1, z, 0, n - 2); b_beside(0, n - 1, z, 0, SG_PUSH); b_end();
        if (!s_bad && b_sound()) return true;
        b_undo(1);
    }
    return false;
}

/* ---------------------------------------------------------------- side rooms and short cuts until the map has its size */
static bool insel_bore(int x, int y, int z, int d) { const int e = (d + 1) & 3; return diggable(0, x, y, z) && b_solid(x + DX[e], y + DY[e], z) && b_solid(x - DX[e], y - DY[e], z); }
static uint16_t *insel_fullat(int z);
static bool insel_cut(int z)                                        /* a passage with one bend between two places that are far from each other on foot */
{
    if (*insel_fullat(z) >> 8 & 1) return false;
    int n = 0, bx = 0, by = 0, bd = 0, bk = 0, be = 0, bm = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (standsat(0, x, y, z) && s_vis[b_abs(x, y, z)] >= 0 && !(s_fl[b_abs(x, y, z)] & F_KEEP)) for (int d = 0; d < 4; d++) for (int k = 1; k < 9; k++) {
        const int v = s_vis[b_abs(x, y, z)], X = x + k * DX[d], Y = y + k * DY[d]; if (!insel_bore(X, Y, z, d)) break;
        for (int e = 0; e < 4; e++) {
            if (e == ((d + 2) & 3) || (e != d && k < 2)) continue;
            int m = 1; while (m < 9 && insel_bore(X + m * DX[e], Y + m * DY[e], z, e)) m++;
            const int U = X + m * DX[e], V = Y + m * DY[e], i = b_abs(U, V, z);
            if (e != d && !b_solid(X + DX[d], Y + DY[d], z)) continue;       /* the bend must not open what lies ahead */
            if ((e == d && m > 1) || m > 8 || k + m < 4 || i < 0 || hard(i) || !standsat(0, U, V, z) || s_vis[i] < 0 || abs(s_vis[i] - v) < 7 || (s_fl[i] & F_KEEP)) continue;
            if (lot(&n)) { bx = x; by = y; bd = d; bk = k; be = e; bm = m; }
        }
    }
    if (!n) { *insel_fullat(z) |= 1u << 8; return false; }
    const int X = bx + bk * DX[bd], Y = by + bk * DY[bd]; insel_task(b_way(bx + DX[bd], by + DY[bd], X, Y, z, 0), T_WAY); if (bm > 1) b_way(X, Y, X + (bm - 1) * DX[be], Y + (bm - 1) * DY[be], z, R_ADD);
    return true;
}
/* A passage that winds through the rock until it comes out somewhere else on this level, or at least ends after a good while with something in it */
static bool insel_burrow(int z, bool ends)
{
    if (*insel_fullat(z) >> 9 & 1) return false;
    static int from[96]; int n = 0;
    for (int y = 1; y < 22; y++) for (int x = 1; x < 22; x++) if (n < 96 && b_open(x, y, z) && standsat(0, x, y, z) && s_vis[b_abs(x, y, z)] >= 0 && !(s_fl[b_abs(x, y, z)] & F_KEEP)) for (int d = 0; d < 4; d++) if (n < 96 && insel_bore(x + DX[d], y + DY[d], z, d) && insel_bore(x + 2 * DX[d], y + 2 * DY[d], z, d) && b_rn(3)) from[n++] = (y * MW + x) * 4 + d;
    if (!n) return false;
    int bl = 0; static int path[2][32]; bool ring = false;
    for (int t = 0; t < (ends ? 26 : 50) && !ring; t++) {
        const int s = from[b_rn(n)], len = 7 + b_rn(8); int x = s / 4 % MW, y = s / 4 / MW, d = s & 3, l = 0, since = 0, *p = path[1]; const int v = s_vis[b_abs(x, y, z)]; bool out = false;
        while (l < len) {
            const int e = since > 1 && b_rn(100) < 38 ? (d + (b_rn(2) ? 1 : 3)) & 3 : d; int g = -1;
            for (int k = 0; k < 4 && g < 0 && !out; k++) {
                const int q = k == 0 ? e : k == 1 ? d : (d + (k == 2 ? 1 : 3)) & 3, X = x + DX[q], Y = y + DY[q], i = b_abs(X, Y, z); if (k > 1 && since < 2) break;
                if (i >= 0 && l > 3 && standsat(0, X, Y, z) && s_vis[i] >= 0 && abs(s_vis[i] - v) > 6 && !(s_fl[i] & F_KEEP)) { out = true; break; }
                if (!diggable(0, X, Y, z)) continue;
                bool free = true; for (int o = 0; o < 4 && free; o++) { const int U = X + DX[o], V = Y + DY[o]; if (U == x && V == y) continue; free = b_solid(U, V, z); for (int j = 0; j < l && free; j++) free = p[j] != V * MW + U; if (!free && l > 2 && standsat(0, U, V, z) && s_vis[b_abs(U, V, z)] >= 0 && abs(s_vis[b_abs(U, V, z)] - v) > 6 && !(s_fl[b_abs(U, V, z)] & F_KEEP)) free = true; }
                if (free) g = q;
            }
            if (out || g < 0) break;
            since = g == d ? since + 1 : 1; d = g; x += DX[d]; y += DY[d]; p[l++] = y * MW + x;
        }
        if (out ? l > 3 : ends && l > bl && l > 4) { memcpy(path[0], p, sizeof path[0]); bl = l; ring = out; }
    }
    if (!bl) { if (ends && ++insel_.lost > 2 + 5 * want.size) *insel_fullat(z) |= 1u << 9; return false; }
    int r = 0; for (int k = 0; k < bl; k++) { const int w = b_way(path[0][k] % MW, path[0][k] / MW, path[0][k] % MW, path[0][k] / MW, z, r ? R_ADD : 0); if (!r) { r = w; insel_task(r, T_WAY); } }
    insel_.nook += !ring;
    return true;
}
static uint16_t *insel_fullat(int z) { for (int k = 0; k < insel_.nc; k++) if (insel_.c[k] == z) return &insel_.full[k]; return &insel_.full[0]; }
static bool insel_nook(int z, bool thin)
{
    uint16_t *full = insel_fullat(z);
    if (thin && insel_.nook >= b_by(4, 5, 8, want.size) + 2 * want.gear) return false;
    static const int W[8] = { 6, 5, 4, 5, 4, 3, 3, 3 }, H[8] = { 5, 4, 4, 3, 3, 4, 3, 2 }; Spot s;
    for (int f = b_rn(4); f < 8; f++) {
        if (*full >> f & 1) continue;
        if (!b_spot(1, 1, 21, 21, z, W[f], H[f], &s)) { *full |= 1u << f; continue; }
        const int w = W[f], h = H[f], o = b_spotsite(&s), role = b_rn(3);
        insel_.nook += thin && w > 3;
        if (thin && w > 3) {                                        /* a passage with a cell to the left and to the right */
            const int a = b_rn(h - 1), b = b_rn(h - 1); insel_task(b_way(o, h - 1, o, 0, z, 0), T_CELLS);
            if (o > 1) { b_way(o, a, 0, a, z, R_ADD); b_way(0, a, 0, a + 1, z, R_ADD); }
            if (o < w - 2) { b_way(o, b, w - 1, b, z, R_ADD); b_way(w - 1, b, w - 1, b + 1, z, R_ADD); }
        } else insel_box(0, 0, w - 1, h - 1, z, role == 0 ? T_STORE : role == 1 ? T_NEST : T_GRAVES);
        b_arch(o, h, z, 0); b_end();
        return true;
    }
    return false;
}
static bool insel_postspot(int x, int y, int z)
{
    const int i = b_abs(x, y, z); if (i < 0 || !airy(i) || !stands(i) || thing_(i) >= 0 || (s_fl[i] & (F_KEEP | F_FIX | F_TAKEN | F_SHUT))) return false;
    for (int d = 0; d < 4; d++) { const int j = stepc(i, d); if (!airy(j) || !stands(j) || s_hall[j] != s_hall[i] || wetc(j) != wetc(i) || stairlo(j) || s_lf[j]) return false; }
    return s_hall[i] && !cuts(i);
}
static int insel_ragged(int z, int most)                            /* no wall below is ruled with a ruler: hollows of two cells here and there. Returns how many cells that makes */
{
    int cells = 0;
    for (int t = 0; t < most; t++) {
        int n = 0, bi = 0, be = 0, br = 0;
        for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) for (int d = 0; d < 4; d++) {
            const int e = d & 1 ? 2 : 1, X = x + DX[e], Y = y + DY[e], i = b_abs(x, y, z), j = b_abs(X, Y, z), u = stepc(i, d), v = stepc(j, d);
            if (!hard(i) || !hard(j) || !s_rm[u] || s_rm[v] != s_rm[u] || !airy(u) || !airy(v) || ((s_fl[u] | s_fl[v]) & (F_KEEP | F_FIX | F_SHUT)) || !diggable(0, x, y, z) || !diggable(0, X, Y, z)) continue;
            bool ok = hard(stepc(i, d ^ 2)) && hard(stepc(j, d ^ 2)) && hard(stepc(i, e ^ 2)) && hard(stepc(j, e)) && hard(i - AREA) && hard(j - AREA);
            if (ok && lot(&n)) { bi = i; be = e; br = s_rm[u]; }
        }
        if (!n) break;
        roomcell(br, bi, 0); roomcell(br, stepc(bi, be), 0); cells += 2;
    }
    return cells;
}
static bool insel_bay(int z)                                        /* a hollow of two or three cells in the wall of a room */
{
    static const int W[4] = { 3, 2, 2, 1 }, H[4] = { 1, 2, 1, 2 }; Spot s;
    if (*insel_fullat(z) >> 10 & 1) return false;
    for (int f = b_rn(2); f < 4; f++) if (b_spot(1, 1, 21, 21, z, W[f], H[f], &s)) { const int o = b_spotsite(&s); insel_box(0, 0, W[f] - 1, H[f] - 1, z, T_STORE); b_arch(o, H[f], z, 0); b_end(); return true; }
    *insel_fullat(z) |= 1u << 10;
    return false;
}
static void insel_rowof(void)                                       /* posts in pairs in one of the halls, if there are none yet */
{
    static int size[CELLS]; int n = 0, id = 0; halls(); memset(size, 0, sizeof size); for (int i = AREA; i < CELLS; i++) size[s_hall[i]]++;
    for (int pass = 0; pass < 2; pass++) {
        int bx = 0, by = 0, bz = 0, bd = 0, bs = 0; n = 0;
        for (int k = -1; k < insel_.nc; k++) for (int s = 2; s < 5; s++) for (int d = 1; d < 3; d++) for (int y = 2; y < 21; y++) for (int x = 2; x < 21; x++) {
            const int z = k < 0 ? insel_.bed : insel_.c[k], X = x + s * DX[d], Y = y + s * DY[d], h = s_hall[b_abs(x, y, z)]; if (X > 20 || Y > 20 || !h || size[h] < b_by(47, 56, 56, want.size) || (pass && h != id)) continue;
            if (insel_postspot(x, y, z) && insel_postspot(X, Y, z) && lot(&n)) { bx = x; by = y; bz = z; bd = d; bs = s; }
        }
        if (!n) return;
        id = s_hall[b_abs(bx, by, bz)];
        for (int q = 0; q < 2; q++) { const int x = bx + q * bs * DX[bd], y = by + q * bs * DY[bd]; if (bz == insel_.bed) insel_post(x, y, bz, GROUND); else b_put(x, y, bz, 2, P_PIPE); }
    }
}
static bool insel_racks(void)                                       /* the largest chamber that has none yet becomes a store with racks: rows of timber with lanes between them */
{
    int best = 0, n = 0;
    for (int pass = 0; pass < 2; pass++) for (int r = 1; r <= s_nroom; r++) {
        const Room *q = &s_room[r]; const int w = q->x1 - q->x0 + 1, h = q->y1 - q->y0 + 1; bool ok = !q->way && !q->wet && q->z < insel_.bed && w > 3 && h > 3 && w + h > 8 && q->task != T_CELLS && q->task != T_POOL && strcmp(s_beat[q->beat].name, "Grotte");
        for (int k = 0; k < insel_.nrack && ok; k++) ok = insel_.rack[k] != r;
        if (!ok) continue;
        if (!pass) { if (w * h > best) best = w * h; } else if (w * h * 10 >= best * 8 && lot(&n)) insel_.rack[insel_.nrack] = r;
    }
    if (!n) return false;
    const Room q = s_room[insel_.rack[insel_.nrack++]]; const bool lies = q.x1 - q.x0 >= q.y1 - q.y0; const int a0 = lies ? q.x0 : q.y0, a1 = lies ? q.x1 : q.y1, c0 = lies ? q.y0 : q.x0, c1 = lies ? q.y1 : q.x1;
    for (int c = c0 + 1, k = b_rn(2); c < c1; c += 2, k++) {
        const int gap = a1 - a0 > 7 ? (a0 + a1) / 2 + (k & 1 ? 1 : -1) : k & 1 ? a0 + 1 : a1 - 1;
        for (int a = a0 + 1; a < a1; a++) { const int x = lies ? a : c, y = lies ? c : a, i = b_abs(x, y, q.z); if (i >= 0 && a != gap && s_rm[i] && airy(i) && thing_(i) < 0 && !cuts(i)) b_put(x, y, q.z, q.h, P_STONE); }
    }
    if (q.task != T_REST && q.task != T_GUARD) b_use(insel_.rack[insel_.nrack - 1], T_HALL);
    return true;
}
static void insel_fill(void)
{
    int lo, hi, lost = 0; Figures f; b_range(&lo, &hi); const int goal = lo + (hi - lo) * (12 + b_rn(25)) / 100;
    b_beat("Ruheraum", 0, 3);
    { Spot q; for (int k = 0; k < insel_.nc; k++) if (b_spot(1, 1, 21, 21, insel_.c[k], 3, 3, &q)) { const int o = b_spotsite(&q); insel_box(0, 0, 2, 2, insel_.c[k], T_REST); b_door(o, 3, insel_.c[k], 0); b_end(); break; } }
    b_beat("Nebenkammern", 2, 2);
    b_figures(&f); const int dc = f.cells - b_cells(), dn = f.narrow - b_narrow(); insel_walked(s_nlock ? (1u << s_nlock) - 1 : 0, WADE);
    for (int round = 0; round < 3; round++) {
        lost = 0;
        for (int k = 0; k < 60 && lost < 2 * insel_.nc; k++) {
            const int z = insel_.c[k % insel_.nc], cells = b_cells() + dc, narrow = b_narrow() + dn; const bool thin = narrow < 37;
            if ((cells > goal && narrow > 34 && narrow < 44) || cells > hi - 20) break;
            const bool cut = thin ? k / insel_.nc % 3 > 0 : k / insel_.nc % 4 == 3; bool ok = cut ? insel_cut(z) : insel_nook(z, thin);
            if (!ok) ok = cut ? insel_nook(z, thin) : insel_cut(z);
            if (!ok && thin) ok = insel_burrow(z, insel_.nook < b_by(4, 5, 8, want.size) + 2 * want.gear);
            if (!ok && cells < goal) ok = insel_nook(z, false) || insel_burrow(z, true) || insel_bay(z);
            if (ok && k % 4 == 3) insel_walked(s_nlock ? (1u << s_nlock) - 1 : 0, WADE);
            lost = ok ? 0 : lost + 1;
        }
        if (round == 2 || b_narrow() + dn > 33) break;
        int made = 0; for (int k = 0; k < 3 && made < 2 && insel_.nrack < 6; k++) { b_save(1); if (!insel_racks()) break; if (s_bad || !b_sound()) b_undo(1); else made++; }       /* more lanes, and room for more passages */
        if (!made) break;
    }
    for (int k = 0, more = lo + 18 - b_cells() - dc; k < insel_.nc && more > 0; k++) more -= insel_ragged(insel_.c[k], (more + 1) / 2 / (insel_.nc - k) + 1);
    b_figures(&f);
    if (f.pillars < 4) insel_rowof();
}
static bool insel_noted(int i)                                       /* something is here that one remembers */
{
    if (i < 0) return true;
    const int b = kind(i), a = thing_(i);
    return s_lf[i] || (C1[i] & C_MOVES) || (b >= 0 && b != B_WALL) || (b < 0 && (a >= 0 || (C1[i] & C_WATER))) || (b == B_WALL && ((C1[i] & C_PANEL) || s_sg[i]));
}
static void insel_planks(void)                                      /* below the ground the bare floor is timber; plates, which look like grass here, only over hollows */
{
    for (int i = AREA; i < insel_.bed * AREA; i++) if (airy(i) && (C1[i] & C_FLOOR) && !FLOORT(C1[i]) && !s_lf[i] && !(s_fl[i] & F_FIX) && !wetc(i) && hard(i - AREA)) C1[i] &= ~M_FLOOR;
}
static void insel_rhythm(void)                                      /* no passage is bare for long: a prop in a niche, old bones */
{
    static int q[CELLS]; static int8_t gap[CELLS]; int h = 0, t = 0; halls(); memset(gap, -1, sizeof gap);
    #define insel_THIN(i) (cz(i) < insel_.bed && !s_hall[i] && airy(i) && stands(i) && s_rm[i])
    for (int i = AREA; i < insel_.bed * AREA; i++) if (insel_THIN(i)) { bool n = insel_noted(i); for (int d = 0; d < 4 && !n; d++) { const int j = stepc(i, d); n = insel_noted(j) || (j >= 0 && s_hall[j]); } if (n) { gap[i] = 0; q[t++] = i; } }
    for (int pass = 0; pass < 2; pass++) {
        while (h < t) {
            const int i = q[h++];
            for (int d = 0; d < 4; d++) {
                const int j = stepc(i, d); if (j < 0 || gap[j] >= 0 || !insel_THIN(j)) continue;
                gap[j] = (int8_t)(gap[i] + 1); q[t++] = j;
                if (gap[j] < 3 || (s_fl[j] & (F_KEEP | F_FIX | F_TAKEN | F_SHUT))) continue;
                const int roll = b_rn(3), first = b_rn(4); bool done = false;
                for (int e = 0; e < 4 && roll && !done; e++) {
                    const int o = (first + e) & 3, x = cx(j) + DX[o], y = cy(j) + DY[o], z = cz(j), n = stepc(j, o);
                    if (!hard(n) || !insel_bore(x, y, z, o) || !diggable(0, x, y, z) || !hard(stepc(n, o)) || !hard(n - AREA)) continue;
                    roomcell(s_rm[j], n, 0); b_put(x, y, z, 1, P_PIPE); done = true;
                }
                if (!done && !deadend(j)) { C1[j] |= C_AUX | (uint32_t)(14 + (roll & 1)) << 28; s_fl[j] |= F_TAKEN; done = true; }
                if (done) gap[j] = 0;
            }
        }
        for (int i = AREA; i < insel_.bed * AREA && !pass; i++) if (gap[i] < 0 && insel_THIN(i)) { gap[i] = 0; q[t++] = i; }
    }
    #undef insel_THIN
}
static bool insel_build(void)
{
    if (!insel_plan()) return false;
    insel_surface(); if (s_bad) return b_ok();
    if (!b_sound()) return false;
    if (insel_.top) insel_goal(insel_.top, GROUND + insel_.tall);
    if (insel_.upper) insel_goal(insel_.upper, insel_.z + 2); else insel_goal(insel_.hut, insel_.z);
    if (!insel_below()) return false;
    const bool beacon = insel_.light && insel_.nbolt > 1 && b_pct(65);
    int push = want.puzzles == 2 && b_pct(65) ? 1 : 0;
    for (int k = 0; k < insel_.nbolt; k++) if (push && (!insel_.shut || k < insel_.nbolt - 1) && insel_push(k)) push = 0; else if (!insel_solve(k, beacon && k == insel_.nbolt - 1)) return s_bad ? b_ok() : false;
    if (insel_.shut && !insel_.homes && insel_.gz == GROUND) FAIL("die Huette ist umsonst verschlossen");
    if (want.puzzles && !insel_store()) FAIL("kein Platz fuer ein Kistenraetsel");
    insel_fill(); if (!b_sound()) return false;
    insel_planks(); insel_rhythm(); b_niches(7, SG_EYE);
    return b_ok();
}
