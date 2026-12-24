/* Tests of the map builder without a window:
 *   gentest <data> codes                  codes written and read again, typing errors noticed
 *   gentest <data> viele <n> [from] [list] n maps over all positions of the sliders: built, loaded, walked by the robot;
 *                                         list = file with "code checksum" per line, to compare machines
 *                                         tests/gensummen.txt = "viele 2000 0" on the Mac (arm64 and x86_64 alike): every other machine has to
 *                                         give the same file; a change of the builder needs a new one (and before a release a new version)
 *   gentest <data> datei <code> <x.map>   writes the map of a code as a file (tools/kartenplan.py shows it)
 *   gentest <data> zeig <code>            what is in the map of a code
 *   gentest <data> orte [0..14 | alle] [n] [csv [file]]   n maps of every place against the measures of docs/kartenorte.md; csv = raw values
 *   gentest <data> ort <0..14> [n]        the same in short: only what is wrong, with the codes and the values (tests/ort.sh)
 *   gentest <data> felder <map>           which cells can be reached (tools/kartenbogen.py)
 *   gentest <data> ortvon <code>          the place of a code and its sliders in words
 *   gentest <data> liste <0..14> <n> [from]   the codes of these maps
 *   gentest <data> folge <code> <n> [from]    codes with the same sliders and the seeds after this one (from = 0: beginning with this one)
 *   gentest <data> mass <map> ...         the same measures for single maps: a number (original), a file or a code; "orig" = all originals;
 *                                         VIEL=1 also says where something is wrong
 *   gentest <data> kaputt [x.map ...]     damages maps on purpose, one check after the other: every check has to notice */
#include "../src/hg.h"
#include "../src/gen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static World w;

static int codes(void)
{
    static const char ALPHA[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
    int bad = 0, typo = 0, swap = 0, n = 0;
    for (int i = 0; i < 20000; i++) {
        GenSet s, t; char c[GEN_CODE], d[GEN_CODE];
        gen_sample(i * 7919, &s);
        gen_encode(&s, c);
        if (!gen_decode(c, &t) || memcmp(&s, &t, sizeof s)) { if (bad++ < 5) printf("  %s kommt anders zurueck\n", c); continue; }
        for (int k = 0; c[k]; k++) if (c[k] >= 'A' && c[k] <= 'Z') d[k] = (char)(c[k] + 32); else d[k] = c[k];
        d[strlen(c)] = 0;
        if (!gen_decode(d, &t) || memcmp(&s, &t, sizeof s)) { if (bad++ < 5) printf("  %s klein geschrieben nicht gelesen\n", d); }
        for (int k = 0; k < 11; k++) {                                  /* every other character in every place */
            if (c[k] == '-') continue;
            for (int a = 0; a < 31; a++) {
                if (ALPHA[a] == c[k]) continue;
                memcpy(d, c, GEN_CODE); d[k] = ALPHA[a]; n++;
                if (gen_decode(d, &t)) { if (typo++ < 5) printf("  Tippfehler %s statt %s nicht bemerkt\n", d, c); }
            }
            int k2 = k + 1 < 11 && c[k + 1] == '-' ? k + 2 : k + 1;
            if (k2 < 11 && c[k] != c[k2]) { memcpy(d, c, GEN_CODE); d[k] = c[k2]; d[k2] = c[k]; if (gen_decode(d, &t)) { if (swap++ < 5) printf("  Dreher %s statt %s nicht bemerkt\n", d, c); } }
        }
    }
    printf("Codes: 20000 gelesen, %d falsch; %d Tippfehler, %d nicht bemerkt; Dreher nicht bemerkt %d\n", bad, n, typo, swap);
    return bad + typo + swap;
}

static void info(const char *code)
{
    const GenInfo *g = &g_geninfo;
    printf("%s: Raeume %d, erhoeht %d, Treppen %d, Tueren %d, Sperren %d (Schluessel %d, Knoepfe %d), Eier %d, Behaelter %d, Versuch %d, Start %d,%d,%d, Ausgang %d,%d,%d, Pruefsumme %08x\n",
           code, g->leaves, g->raised, g->stairs, g->doors, g->locks, g->keys, g->buttons, g->eggs, g->items, g->tries, g->start[0], g->start[1], g->start[2], g->exit[0], g->exit[1], g->exit[2], (unsigned)g->sum);
}

/* ---------------------------------------------------------------- measuring a map: only the finished buffer is read, never the inside of the builder.
 * What is measured and how much it should be: docs/kartenorte.md ("Maße", "Einsatzplan"), docs/originalkarten.md (values of the originals). */
static uint32_t c1[CELLS], c2[CELLS], c3[CELLS];
static int8_t kb[CELLS], ka[CELLS];                 /* kind of block, kind of object, -1 = none */
static uint8_t can[CELLS];                          /* what linked switches do here: 1 block goes, 2 block comes, 4 floor comes, 8 floor goes, 16 egg wakes, 32 door */
static int8_t lf[CELLS];                            /* lift whose shaft this is, -1 = none */
static uint8_t R[CELLS];                            /* can be stood on and be reached with every lock open */
static int D[CELLS];                                /* steps from the start */
static int8_t dr[CELLS];                            /* number of the door in the table, -1 = none, -2 = without an entry */
static struct { int on, x, y, lo, hi, nup, ndown, automove; } lift_[32];
static const uint8_t *mp;                           /* the buffer */
static bool s_solvent;                              /* there is an item that dissolves force fields */
static const int DX_[4] = { 0, 1, 0, -1 }, DY_[4] = { -1, 0, 1, 0 };
static uint32_t r32_(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void w32_(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static int X(int i) { return i % AREA % MW; } static int Y(int i) { return i % AREA / MW; } static int Z(int i) { return i / AREA; }
static int at(int x, int y, int z) { return in3(x, y, z) ? idx3(x, y, z) : -1; }
static int step_(int i, int d) { return at(X(i) + DX_[d], Y(i) + DY_[d], Z(i)); }
static bool rim(int i) { return i < 0 || (c1[i] & (C_OPAQUE | C_BLOCK)) == C_OPAQUE; }
static bool mass(int i) { return i < 0 || rim(i) || kb[i] == 0 || (kb[i] == 1 && !(c1[i] & C_MOVES)); }       /* wall, rim or a crate that stays */
static bool iskey_(int id) { return id == 29 || (id >= 67 && id <= 76); }
static bool plate(int i) { return (c1[i] & M_FLOOR) == (C_FLOOR | 1u << 9); }
static bool button(int i) { return kb[i] == 0 && (c1[i] & C_PANEL) && PANELT(c1[i]); }
static bool stairlo(int i) { return ka[i] >= 8 && ka[i] <= 11; }
static bool stairhi(int i) { return kb[i] >= 16 && kb[i] <= 19; }
static bool box_(int i) { return ka[i] >= 2 && ka[i] <= 6 && kb[i] < 0; }
static bool egg_(int i) { return ka[i] == 0 && kb[i] < 0; }
static bool wetlow(int i) { return c1[i] & C_WATER; }
static const uint8_t *mtype(int t) { return g_fast.p + 141960 + (t >= 0 && t < 80 ? t : 0) * 22; }

static void readmap(const uint8_t *m)
{
    const uint8_t *b = m + 542;
    mp = m;
    memset(can, 0, sizeof can); memset(lf, -1, sizeof lf); memset(dr, -1, sizeof dr);
    for (int i = 0; i < CELLS; i++) {
        c1[i] = r32_(m + 28478 + i * 4); c2[i] = r32_(m + 71718 + i * 4); c3[i] = r32_(m + 114958 + i * 4);
        kb[i] = c1[i] & C_BLOCK ? (int8_t)BLK(c1[i]) : -1; ka[i] = c1[i] & C_AUX ? (int8_t)AUXT(c1[i]) : -1;
        if (kb[i] == 20 || kb[i] == 21) dr[i] = -2;
    }
    s_solvent = false; for (int i = 0; i < CELLS; i++) s_solvent |= box_(i) && (c3[i] & 255) == 91;
    for (int k = 0; k < 32; k++) {
        const uint8_t *l = b + 9294 + k * 10, *d = b + 9616 + k * 12; int p = (l[0] << 8 | l[1]) / 4;
        lift_[k].on = p > 0 && p < CELLS;
        if (lift_[k].on) {
            int z = Z(p), lo = z + l[3] - l[2], hi = z + l[4] - l[2]; if (lo < 0) lo = 0; if (hi > MH - 1) hi = MH - 1;
            lift_[k].x = X(p); lift_[k].y = Y(p); lift_[k].lo = lo; lift_[k].hi = hi; lift_[k].nup = l[7]; lift_[k].ndown = l[8]; lift_[k].automove = l[9];
            for (int q = lo; q <= hi; q++) lf[idx3(X(p), Y(p), q)] = (int8_t)k;
        }
        p = (d[0] << 8 | d[1]) / 4;
        if (p && p < CELLS) dr[p] = (int8_t)k;
    }
    static bool linked[32]; memset(linked, 0, sizeof linked);
    for (int i = 0; i < CELLS; i++) { if (button(i)) linked[VARIANT(c1[i])] = true; if (i >= AREA && plate(i)) linked[VARIANT(c1[i - AREA])] = true; }
    for (int k = 0; k < 32; k++) {
        const uint8_t *s = b + 8398 + k * 28;
        if (s[0] != 255 || !linked[k]) continue;
        for (int o = 0; o < 2; o++) {
            int a = s[1 + o]; uint32_t v = r32_(s + 4 + o * 4);
            if (a >= 1 && a <= 7 && v >= 27936 && (v - 27936) / 4 < CELLS) can[(v - 27936) / 4] |= a == 1 ? 4 : a == 2 ? 8 : a == 3 ? 12 : a == 4 ? 2 : a == 5 ? 1 : a == 6 ? 3 : 16;
            if (a >= 14 && a <= 18 && v >= 9616 && v < 10000) { int p = (b[v] << 8 | b[v + 1]) / 4; if (p && p < CELLS) can[p] |= 32; }
        }
    }
}
static bool pass(int i)                             /* somebody can be in this cell, once every lock is open and every block pushed aside */
{
    if (i < 0) return false;
    if (lf[i] >= 0) return true;
    if (rim(i)) return false;
    int b = kb[i];
    return b < 0 || b == 2 || b == 3 || b == 6 || b == 20 || b == 21 || (b == 5 && s_solvent) || (b == 1 && (c1[i] & C_MOVES)) || (b != 1 && b < 7 && (can[i] & 1));
}
static bool carries_(int b) { return (b >= 0 && b <= 3) || b == 5 || b == 7 || b == 20 || b == 21; }
static bool held(int i)
{
    if (((c1[i] & C_FLOOR) && FLOORT(c1[i]) != 2) || lf[i] >= 0 || stairlo(i) || i < AREA || (can[i] & 4)) return true;
    int u = i - AREA;
    return carries_(kb[u]) || stairhi(u) || rim(u) || (can[u] & 2);
}
static int falls(int i)                             /* where one lands who steps into cell i, -1 = nowhere or dead */
{
    int air = 0; bool wet = false;
    for (int k = i; k >= 0; k -= AREA) {
        if (!pass(k)) return -1;
        if (kb[k] == B_TELEPORT || kb[k] == B_EXIT) return k;
        if (wetlow(k)) wet = true; else if (k < i) air++;
        if (held(k)) return air > 3 && !wet ? -1 : k;
    }
    return -1;
}
static int edges_(int i, int out[40], bool swim)    /* where one gets from here in one step */
{
    int n = 0;
    if (kb[i] == B_EXIT) return 0;
    if (kb[i] == B_TELEPORT) { int t = (int)(c3[i] & 0xFFFF) >> 2; if (t < CELLS && !(c1[t] & C_BLOCK)) { t = falls(t); if (t >= 0) out[n++] = t; } return n; }
    if (lf[i] >= 0) for (int q = lift_[lf[i]].lo; q <= lift_[lf[i]].hi; q++) if (q != Z(i)) out[n++] = i % AREA + q * AREA;
    for (int d = 0; d < 4; d++) {
        int j = step_(i, d); if (j < 0) continue;
        if (ka[i] == 8 + d && kb[j] == 16 + d) { if (Z(i) + 1 < MH && pass(j + AREA)) out[n++] = j + AREA; continue; }
        if (i >= AREA && kb[i - AREA] == 16 + ((d + 2) & 3) && ka[j - AREA] == 8 + ((d + 2) & 3) && pass(j - AREA)) { out[n++] = j - AREA; continue; }
        if (!pass(j)) { if (swim && wetlow(i) && WATERT(c1[i]) == 3 && i + AREA < CELLS && pass(i + AREA) && !(c1[i + AREA] & C_FLOOR) && pass(j + AREA) && held(j + AREA)) out[n++] = j + AREA; continue; }
        int f = falls(j); if (f >= 0) out[n++] = f;
        if (swim && wetlow(j) && f != j) out[n++] = j;
    }
    if (i >= AREA && ((can[i] & 8) || (can[i - AREA] & 1)) && pass(i - AREA)) { int f = falls(i - AREA); if (f >= 0) out[n++] = f; }       /* the floor goes away under the feet */
    if (swim && wetlow(i)) { if (i + AREA < CELLS && WATERT(c1[i]) == 3 && pass(i + AREA) && !(c1[i + AREA] & C_FLOOR)) out[n++] = i + AREA; if (i >= AREA && pass(i - AREA) && !(c1[i] & C_FLOOR)) out[n++] = i - AREA; }
    return n;
}
static void flood_(int *dist, int shut, const uint8_t *shutset)        /* steps from the four start cells; shut = cell that stays closed */
{
    static int q[CELLS]; int h = 0, t = 0, e[40];
    for (int i = 0; i < CELLS; i++) dist[i] = -1;
    for (int k = 0; k < 4; k++) { const uint8_t *s = mp + 542 + 128 + k * 3; int i = at(s[0], s[1], s[2]); if (i >= 0 && pass(i)) i = falls(i); if (i >= 0 && dist[i] < 0) { dist[i] = 0; q[t++] = i; } }
    while (h < t) { int i = q[h++], n = edges_(i, e, false); for (int k = 0; k < n; k++) if (dist[e[k]] < 0 && e[k] != shut && !(shutset && shutset[e[k]])) { dist[e[k]] = dist[i] + 1; q[t++] = e[k]; } }
}
static uint8_t s_trap[CELLS];
static int traps(bool swim)                         /* cells one can get to and never on to the exit, whatever is open */
{
    static int q[CELLS], from[CELLS * 12], first[CELLS + 1], cnt[CELLS]; static uint8_t ok[CELLS], in[CELLS]; int e[40], h = 0, t = 0;
    memset(cnt, 0, sizeof cnt); memset(ok, 0, sizeof ok); memset(in, 0, sizeof in);
    /* with swimming there are cells in the water that the walk never saw */
    static int sq[CELLS]; int sh = 0, st = 0; for (int i = 0; i < CELLS; i++) if (D[i] >= 0) { in[i] = 1; sq[st++] = i; }
    while (sh < st) { int i = sq[sh++], n = edges_(i, e, swim); for (int k = 0; k < n; k++) { cnt[e[k]]++; if (!in[e[k]]) { in[e[k]] = 1; sq[st++] = e[k]; } } }
    first[0] = 0; for (int i = 0; i < CELLS; i++) first[i + 1] = first[i] + cnt[i], cnt[i] = 0;
    if (first[CELLS] > CELLS * 12) return -1;
    for (int k0 = 0; k0 < st; k0++) { int i = sq[k0], n = edges_(i, e, swim); for (int k = 0; k < n; k++) from[first[e[k]] + cnt[e[k]]++] = i; }
    for (int i = 0; i < CELLS; i++) if (in[i] && kb[i] == B_EXIT) { ok[i] = 1; q[t++] = i; }
    while (h < t) { int i = q[h++]; for (int k = first[i]; k < first[i + 1]; k++) if (!ok[from[k]]) { ok[from[k]] = 1; q[t++] = from[k]; } }
    int n = 0; for (int i = 0; i < CELLS; i++) n += s_trap[i] = D[i] >= 0 && !ok[i];
    return n;
}
/* ---- the way of a monster, as in trystep() of monster.c, on the map as it is at the start */
static uint8_t mway[CELLS];
static int mflood(int from)
{
    static int q[CELLS]; int h = 0, t = 0;
    memset(mway, 0, sizeof mway); mway[from] = 1; q[t++] = from;
    while (h < t) {
        int i = q[h++];
        for (int d = 0; d < 4; d++) {
            int j = step_(i, d); if (j < 0) continue;
            if (ka[i] == 8 + d) { if (i + AREA >= CELLS || kb[i + AREA] >= 0) continue; j += AREA; if (j >= CELLS) continue; }
            else if (i >= AREA && kb[i - AREA] == 16 + ((d + 2) & 3) && !(c1[j] & C_FLOOR)) { if (ka[j - AREA] == 8 + ((d + 2) & 3)) j -= AREA; }
            if (mway[j] || rim(j) || (c3[j] >> 29 & 1)) continue;
            if (kb[j] >= 0) {                                       /* opens doors, unless a switch does */
                if (kb[j] != 20 && kb[j] != 21) continue;
                if (dr[j] >= 0 && mp[542 + 9616 + dr[j] * 12 + 11] == 255) continue;
            }
            if (!(c1[j] & C_FLOOR) && kb[j] < 0) { if (j < AREA) continue; int u = kb[j - AREA]; if (u < 0 || (u >= 4 && u <= 47 && !(u >= 16 && u <= 21))) continue; }       /* never off a ledge */
            mway[j] = 1; q[t++] = j;
        }
    }
    return t;
}
/* ---- what a level looks like */
typedef struct { int n, cor, area, holes, dead, paid, big, bigpil, sym; int nroom; } Lev;
static int s_room[CELLS];                           /* number of the room (part of an open 2x2), 0 = way one cell wide or nothing */
static int s_roomn[4000], s_nroom, s_pil[4000], s_pilok[4000];
static int s_runs[24];
static uint8_t s_thin[CELLS];                       /* a way one cell wide */
static int s_env = -1;                              /* setting of the map that is measured, -1 = unknown */
static int s_what[CELLS];                           /* something is here: a reason to go into a dead end */
static bool scenery(int i) { return i >= 0 && (kb[i] == B_SCENERY || kb[i] == B_PIPE); }
static void level_(int z, Lev *L)
{
    static uint8_t S[AREA], S2[AREA], W[AREA]; int e = 0, f = 0, v = 0, comps = 0; static int q[AREA]; static uint8_t done[AREA];
    memset(L, 0, sizeof *L); const int o = z * AREA;
    #define IN(A, x, y) ((x) >= 0 && (y) >= 0 && (x) < MW && (y) < MW && (A)[(y) * MW + (x)])
    for (int a = 0; a < AREA; a++) { S[a] = R[o + a]; L->n += S[a]; }
    for (int a = 0; a < AREA; a++) { S2[a] = S[a]; if (scenery(o + a)) for (int d = 0; d < 4; d++) if (IN(S, a % MW + DX_[d], a / MW + DY_[d])) S2[a] = 1; if (dr[o + a] != -1) S2[a] = 0; }
    memset(W, 0, sizeof W);
    for (int y = 0; y < MW - 1; y++) for (int x = 0; x < MW - 1; x++) if (IN(S2, x, y) && IN(S2, x + 1, y) && IN(S2, x, y + 1) && IN(S2, x + 1, y + 1)) W[y * MW + x] = W[y * MW + x + 1] = W[(y + 1) * MW + x] = W[(y + 1) * MW + x + 1] = 1;
    for (int a = 0; a < AREA; a++) { L->area += S2[a] || (S[a] && dr[o + a] != -1); L->cor += S2[a] && !W[a]; s_thin[o + a] = S[a] && S2[a] && !W[a]; s_room[o + a] = 0; }
    for (int a = 0; a < AREA; a++) if (W[a] && !s_room[o + a] && s_nroom < 3998) {       /* rooms */
        int h = 0, t = 0, id = ++s_nroom, n = 0; s_room[o + a] = id; q[t++] = a;
        while (h < t) { int p = q[h++]; n++; for (int d = 0; d < 4; d++) { int x = p % MW + DX_[d], y = p / MW + DY_[d]; if (IN(W, x, y) && !s_room[o + y * MW + x]) { s_room[o + y * MW + x] = id; q[t++] = y * MW + x; } } }
        s_roomn[id] = n; s_pil[id] = s_pilok[id] = 0; L->nroom++;
        if (n > L->big) L->big = n;
    }
    /* pillars: pieces of up to four cells with the same room all around, a tree or pipe counts as well */
    static int pil[AREA], pc[AREA]; int np = 0; memset(done, 0, sizeof done);
    for (int a = 0; a < AREA; a++) if (!done[a] && !S[a] && !rim(o + a)) {
        int h = 0, t = 0, id = 0; bool ok = true; done[a] = 1; q[t++] = a;
        while (h < t) { int p = q[h++]; for (int d = 0; d < 4; d++) { int x = p % MW + DX_[d], y = p / MW + DY_[d]; if (x < 0 || y < 0 || x >= MW || y >= MW) { ok = false; continue; } int j = y * MW + x; if (S[j]) { int r = s_room[o + j]; if (!r || (id && r != id)) ok = false; id = r; } else if (!done[j]) { if (rim(o + j)) ok = false; done[j] = 1; q[t++] = j; } } }
        if (ok && id && t <= 4) { bool air = true; for (int k = 0; k < t; k++) air &= kb[o + q[k]] < 0; if (!air) { pil[np] = q[0]; pc[np++] = id; s_pil[id]++; } }
    }
    for (int i = 0; i < np; i++) { bool ok = false; for (int j = 0; j < np && !ok; j++) if (i != j && pc[i] == pc[j]) { int dx = abs(pil[i] % MW - pil[j] % MW), dy = abs(pil[i] / MW - pil[j] / MW); ok = (dx == 0 && dy <= 7) || (dy == 0 && dx <= 7); } if (ok) s_pilok[pc[i]]++; }
    /* straight ways one cell wide */
    for (int dir = 0; dir < 2; dir++) for (int a = 0; a < MW; a++) for (int b = 0, run = 0; b <= MW; b++) {
        int x = dir ? a : b, y = dir ? b : a; bool c = b < MW && IN(S2, x, y) && !W[y * MW + x] && !IN(S, x + dir, y + !dir) && !IN(S, x - dir, y - !dir);
        if (c) run++; else { if (run >= 3) s_runs[run]++; run = 0; }
    }
    /* loops of the plan: holes in the walkable area */
    memset(done, 0, sizeof done);
    for (int a = 0; a < AREA; a++) if (S[a]) {
        int x = a % MW, y = a / MW; v++; e += IN(S, x + 1, y) + IN(S, x, y + 1); f += IN(S, x + 1, y) && IN(S, x, y + 1) && IN(S, x + 1, y + 1);
        if (!done[a]) { comps++; int h = 0, t = 0; done[a] = 1; q[t++] = a; while (h < t) { int p = q[h++]; for (int d = 0; d < 4; d++) { int X_ = p % MW + DX_[d], Y_ = p / MW + DY_[d]; if (IN(S, X_, Y_) && !done[Y_ * MW + X_]) { done[Y_ * MW + X_] = 1; q[t++] = Y_ * MW + X_; } } } }
    }
    L->holes = comps - (v - e + f);
    /* dead ends, and whether anything is there */
    for (int a = 0; a < AREA; a++) if (S[a]) {
        int n = 0, i = o + a, to = -1; bool skip = false, pay = s_what[i];
        for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j < 0) continue; if (R[j]) { n++; to = j; } else { if (scenery(j)) skip = true; if (!rim(j) && kb[j] < 0) skip = true; } if (s_what[j]) pay = true; }
        if (n != 1 || skip) continue;
        if (s_what[to] || (i + AREA < CELLS && R[i + AREA])) pay = true;
        L->dead++; L->paid += pay;
    }
    /* symmetry: share of the cells that fall on cells when mirrored or turned; the best axis */
    if (L->n >= 12) {
        int best = 0;
        for (int s = 10; s <= 34; s++) for (int m = 0; m < 2; m++) { int k = 0; for (int a = 0; a < AREA; a++) if (S[a]) { int x = m ? a % MW : s - a % MW, y = m ? s - a / MW : a / MW; k += IN(S, x, y); } if (k > best) best = k; }
        for (int s = 12; s <= 32; s++) for (int t = 12; t <= 32; t++) {
            int k = 0, r = 0; const bool turn = !((s + t) & 1);
            for (int a = 0; a < AREA; a++) if (S[a]) { int x = a % MW, y = a / MW; k += IN(S, s - x, t - y); if (turn) r += IN(S, (s + t) / 2 - y, (t - s) / 2 + x); }
            if (k > best) best = k; if (r > best) best = r;
        }
        L->sym = best * 100 / L->n;
    }
}
/* ---- a straight look from one cell to another */
static bool sees_(int a, int b)
{
    int x0 = X(a) * 100 + 50, y0 = Y(a) * 100 + 50, z0 = Z(a) * 100 + 76, dx = X(b) * 100 + 50 - x0, dy = Y(b) * 100 + 50 - y0, dz = Z(b) * 100 + 50 - z0, last = a;
    int n = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)); if (abs(dz) > n) n = abs(dz); n = n / 8 + 1;
    for (int k = 1; k <= n; k++) {
        int i = at((x0 + dx * k / n) / 100, (y0 + dy * k / n) / 100, (z0 + dz * k / n) / 100);
        if (i == b) return true;
        if (i < 0) return false;
        if (i == last) continue;
        if (Z(i) != Z(last)) { int up = Z(i) > Z(last) ? i : last; if (c1[up] & C_FLOOR && !plate(up)) return false; }
        if (rim(i) || kb[i] == 0 || kb[i] == 1 || kb[i] == 20 || kb[i] == 21 || stairhi(i)) return false;
        last = i;
    }
    return false;
}

/* ---- everything about one map */
enum { Q_CELLS, Q_EGGS, Q_BOXES, Q_LEVELS, Q_CONG, Q_COR, Q_RUNS, Q_BIG, Q_PILLARS, Q_LOOPS, Q_SYM, Q_DEAD, Q_GROUPS, Q_MIXED, Q_FAMILIES, Q_DOORS, Q_DOORBAD, Q_OPENROOM,
       Q_LIFTS, Q_LIFTBAD, Q_CRATES, Q_WATER, Q_HEAL, Q_FIELDS, Q_NEAR, Q_STARTBOX, Q_SEEN, Q_EXIT, Q_LOST, Q_FLOAT, Q_TRAPS, Q_POND, Q_WDEEP, Q_SIGNS, Q_SIGNBAD, Q_TRIES, Q_TIME, Q_CHECKS,
       I_LOOPSBIG = Q_CHECKS, I_DEADN, I_EGGSW, I_ROOMS, I_DIST, I_LIFE, I_SYMALL, I_WATERN, I_SINK, I_BARE, QN };
static const char *const QNAME[QN] = { "begehbare Felder", "Eier", "Behälter", "benutzte Ebenen", "Deckung zweier Ebenen %", "ein Feld breite Wege %", "gerade Wege 3-5 lang %", "größte Halle",
    "Säulen im Raster", "Rundwege", "Symmetrie Hauptebene %", "Sackgassen mit Inhalt %", "Eier in Gruppen ab 3 %", "Gruppen gemischter Art", "Monsterfamilien", "Türen je 100 Felder x10",
    "Türen nicht im Hals", "Kammern ohne Raumsperre", "Aufzüge", "Aufzüge ohne Rufknopf", "schiebbare Kisten", "Wasser offen/ungleich", "Heilfelder", "Kraftfeld als Hauptschloss", "nächstes Ei (Schritte)",
    "Behälter an der Ankunft", "Ziel zu sehen ab Schritt", "Ausgang erreichbar", "Unerreichbares", "Treppen/Dinge falsch", "Felder ohne Weiterweg", "Wasser zu sehen (Felder)", "Wasser (Felder x Viertel)", "Schilder", "Schilder am falschen Ort", "Versuche", "Bauzeit (0,1 ms)",
    "(Rundwege ohne Säulen)", "(Sackgassen)", "(davon Wassertiere)", "(Kammern mit Eiern)", "(Schritte zum Ausgang)", "(Leben aller Monster)", "(Symmetrie aller Ebenen %)", "(Wasserzellen)", "(ohne Schwimmen kein Weiterweg)", "(längster kahler Gang)" };
static const char *const QSHORT[QN] = { "Feld", "Eier", "Beh", "Eb", "Deck", "Gang", "ger", "Hall", "Säul", "Rund", "Sym", "Sack", "Grup", "gem", "Fam", "Tür%", "THal", "RSp", "Aufz", "ARuf", "Kist", "WasF", "Heil", "KrF",
    "nEi", "AnkB", "Sicht", "Ausg", "unerr", "falsch", "Falle", "Teich", "WTief", "Schi", "SFal", "Vers", "Zeit", "RoS", "SN", "WTier", "Kamm", "Weg", "Leben", "SymA", "Wass", "Sink", "kahl" };
typedef struct { int q[QN]; uint8_t flat[CELLS / 8 + 1]; int main; } Meas;
static bool s_tell;                                 /* say where */
#define TELL(...) do { if (s_tell) printf("    " __VA_ARGS__); } while (0)
#define AT(i) X(i), Y(i), Z(i)

/* water somebody sees: nothing wet above it, and one can stand in it or at its edge; how many quarters deep it is there, 0 = none */
static int surface(int i)
{
    if (!(c1[i] & C_WATER) || kb[i] == 0 || kb[i] == 1 || rim(i) || (i + AREA < CELLS && (c1[i + AREA] & C_WATER) && kb[i + AREA] != 0)) return 0;
    bool near = R[i] || (i + AREA < CELLS && R[i + AREA]); int q = 0;
    for (int d = 0; d < 4 && !near; d++) { int j = step_(i, d); near = j >= 0 && (R[j] || (j + AREA < CELLS && R[j + AREA])); }
    for (; near && i >= 0 && (c1[i] & C_WATER) && kb[i] != 0; i -= AREA) q += (int)WATERT(c1[i]) + 1;
    return q;
}
/* the longest way through cells one wide beside which there is nothing at all: no egg, container, sign, water, pillar, door */
static int bareway(void)
{
    static uint8_t bare[CELLS], in[CELLS]; static int q[CELLS], far[CELLS]; int most = 0, at0 = 0;
    for (int i = 0; i < CELLS; i++) { bare[i] = s_thin[i] && !s_what[i] && !(c1[i] & C_WATER) && ka[i] < 0; for (int d = 0; d < 4 && bare[i]; d++) { int j = step_(i, d); if (j >= 0 && (s_what[j] || scenery(j) || ka[j] >= 0 || (kb[j] < 0 && (c1[j] & C_WATER)))) bare[i] = 0; } }
    memset(in, 0, sizeof in);
    for (int s = 0; s < CELLS; s++) if (bare[s] && !in[s]) for (int pass = 0, from = s; pass < 2; pass++) {
        int h = 0, t = 0; for (int i = 0; i < CELLS && !pass; i++) far[i] = -1;
        if (pass) for (int i = 0; i < CELLS; i++) far[i] = -1;
        far[from] = 1; q[t++] = from; in[from] = 1;
        while (h < t) { int i = q[h++]; for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j >= 0 && bare[j] && far[j] < 0) { far[j] = far[i] + 1; in[j] = 1; q[t++] = j; } } }
        from = q[t - 1]; if (far[from] > most) { most = far[from]; at0 = from; }
    }
    if (most >= 8) TELL("kahler Gang, %d Felder, bis %d,%d,%d\n", most, AT(at0));
    return most;
}

static void measure(const uint8_t *m, Meas *M)
{
    static Lev lev[MH]; static int e2[CELLS], stk[CELLS]; static uint8_t mark[CELLS], shut[CELLS]; int *q = M->q;
    memset(M, 0, sizeof *M); readmap(m); flood_(D, -1, NULL);
    int exits = -1;
    for (int i = 0; i < CELLS; i++) { R[i] = D[i] >= 0; if (kb[i] == B_EXIT && (exits < 0 || (D[i] >= 0 && (D[exits] < 0 || D[i] < D[exits])))) exits = i; q[Q_CELLS] += R[i]; if (R[i]) M->flat[i >> 3] |= (uint8_t)(1 << (i & 7)); }
    /* contents */
    for (int i = 0; i < CELLS; i++) {
        s_what[i] = kb[i] == B_EXIT || kb[i] == B_TELEPORT || kb[i] == B_REPEL || lf[i] >= 0 || (kb[i] < 0 && ka[i] >= 0 && ka[i] <= 11) || dr[i] != -1 || (c1[i] & C_MOVES) || (kb[i] == 0 && (c1[i] & C_PANEL)) || stairhi(i) || (kb[i] < 0 && plate(i));
        if (i < CELLS - AREA && (c1[i + AREA] & C_WATER) && 0) s_what[i] = 1;
    }
    s_nroom = 0; memset(s_runs, 0, sizeof s_runs);
    int area = 0, cor = 0, dead = 0, paid = 0, symn = 0, symk = 0, bigroom = 0, mainz = 0;
    for (int z = 0; z < MH; z++) {
        level_(z, &lev[z]); Lev *l = &lev[z]; if (l->n < 6) continue;
        q[Q_LEVELS]++; area += l->area; cor += l->cor; dead += l->dead; paid += l->paid; q[Q_LOOPS] += l->holes;
        if (l->n >= 12) { symn += l->n; symk += l->sym * l->n; }
        if (l->n > lev[mainz].n) mainz = z;
    }
    for (int r = 1; r <= s_nroom; r++) { if (!bigroom || s_roomn[r] > s_roomn[bigroom]) bigroom = r; q[I_LOOPSBIG] -= s_pil[r]; }
    /* columns count in every hall that is large enough, not only in the largest */
    for (int r = 1; r <= s_nroom; r++) if (s_roomn[r] >= 45 || r == bigroom) if (s_pilok[r] > q[Q_PILLARS]) q[Q_PILLARS] = s_pilok[r];
    q[I_LOOPSBIG] += q[Q_LOOPS]; if (q[I_LOOPSBIG] < 0) q[I_LOOPSBIG] = 0;
    M->main = mainz; q[Q_BIG] = bigroom ? s_roomn[bigroom] : 0;
    q[Q_COR] = area ? cor * 100 / area : 0; q[I_DEADN] = dead; q[Q_DEAD] = dead ? paid * 100 / dead : 100; q[Q_SYM] = lev[mainz].sym; q[I_SYMALL] = symn ? symk / symn : 0;
    int run = 0, good = 0; for (int k = 3; k < 24; k++) { run += s_runs[k]; if (k <= 5) good += s_runs[k]; } q[Q_RUNS] = run ? good * 100 / run : 100;
    if (s_tell) { for (int z = 0; z < MH; z++) if (lev[z].n >= 6) TELL("Ebene %d: %d Felder, %d Rundwege, %d Sackgassen (%d mit Inhalt), groesster Raum %d, Symmetrie %d\n", z, lev[z].n, lev[z].holes, lev[z].dead, lev[z].paid, lev[z].big, lev[z].sym); }
    for (int a = 0; a < MH; a++) for (int b = a + 1; b < MH; b++) if (lev[a].n >= 40 && lev[b].n >= 40) {
        int k = 0, u = 0; for (int i = 0; i < AREA; i++) { k += R[a * AREA + i] && R[b * AREA + i]; u += R[a * AREA + i] || R[b * AREA + i]; }
        k = k * 100 / u; if (k > q[Q_CONG]) q[Q_CONG] = k; if (k > 60) TELL("Ebenen %d und %d zu %d %% deckungsgleich\n", a, b, k);
    }
    /* eggs: groups (at most two cells apart), kinds, families */
    int fam[24] = { 0 }; memset(mark, 0, sizeof mark); int ingroup = 0; q[Q_NEAR] = 99;
    for (int i = 0; i < CELLS; i++) if (egg_(i)) {
        int t = (int)(c2[i] >> 12 & 255), d = D[i]; const uint8_t *k = mtype(t);
        q[Q_EGGS]++; q[I_LIFE] += k[0] << 8 | k[1]; if (k[10]) q[I_EGGSW]++; else fam[t / 4 % 24] = 1;
        for (int s = 0; s < 4; s++) { int j = step_(i, s); if (j >= 0 && D[j] >= 0 && (d < 0 || D[j] + 1 < d)) d = D[j] + 1; }
        if (d < 0 && !(k[10])) { q[Q_LOST]++; TELL("Ei %d,%d,%d unerreichbar\n", AT(i)); }
        if (d >= 0 && d < q[Q_NEAR]) q[Q_NEAR] = d;
        if (!mark[i]) {
            int h = 0, n = 0; bool mix = false; mark[i] = 1; stk[n++] = i;
            while (h < n) { int c = stk[h++]; for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { int j = at(X(c) + x, Y(c) + y, Z(c)); if (j >= 0 && !mark[j] && egg_(j)) { mark[j] = 1; stk[n++] = j; mix |= ((c2[j] ^ c2[i]) >> 12 & 255) != 0; } } }
            if (n >= 3) { ingroup += n; q[Q_MIXED] += mix; if (mix) TELL("Gruppe um %d,%d,%d gemischt\n", AT(i)); }
        }
    }
    for (int k = 0; k < 24; k++) q[Q_FAMILIES] += fam[k];
    q[Q_GROUPS] = q[Q_EGGS] ? ingroup * 100 / q[Q_EGGS] : 100;
    /* containers, keys, doors, fields, crates, water, stairs */
    int doors = 0; memset(mark, 0, sizeof mark);
    for (int i = 0; i < CELLS; i++) {
        int x = X(i), y = Y(i), z = Z(i);
        if (box_(i)) { q[Q_BOXES]++; if (D[i] < 0) { q[Q_LOST]++; TELL("Behaelter %d,%d,%d unerreichbar\n", x, y, z); } else if (D[i] <= 6) q[Q_STARTBOX]++; }
        { const int w = surface(i); q[Q_POND] += w > 0; q[Q_WDEEP] += w; }
        if (kb[i] == 0 && (c1[i] & C_PANEL) && !PANELT(c1[i])) { const int v = (int)VARIANT(c1[i]); q[Q_SIGNS]++; if (v == 31 || (v == 14 && (s_env == 0 || s_env == 1))) { q[Q_SIGNBAD]++; TELL("Tafel %d bei %d,%d,%d\n", v, x, y, z); } }
        if (kb[i] == 2) q[Q_HEAL]++;
        if (c1[i] & C_MOVES) q[Q_CRATES]++;
        if (dr[i] != -1) {
            doors++;
            #define POST(X_, Y_) (mass(at(X_, Y_, z)) || scenery(at(X_, Y_, z)))
            bool ns = POST(x - 1, y) && POST(x + 1, y), ew = POST(x, y - 1) && POST(x, y + 1);
            if (!ns && !ew) { q[Q_DOORBAD]++; TELL("Tuer %d,%d,%d nicht im Hals\n", x, y, z); }
        }
        if (button(i)) { bool ok = false; for (int d = 0; d < 4; d++) { int j = step_(i, d); ok |= j >= 0 && D[j] >= 0; } if (!ok) { q[Q_LOST]++; TELL("Knopf %d,%d,%d unerreichbar\n", x, y, z); } }
        if ((c1[i] & C_WATER) && kb[i] != 0 && kb[i] != 1) {
            q[I_WATERN]++; bool bad = z && !(c1[i] & C_FLOOR) && kb[i - AREA] < 0 && !(c1[i - AREA] & C_WATER) && !rim(i - AREA);
            for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j < 0) { bad = true; continue; } if (kb[j] == 0 || kb[j] == 1 || rim(j)) continue; if (!(c1[j] & C_WATER) || WATERT(c1[i]) != WATERT(c1[j])) bad = true; }
            if (bad) { q[Q_WATER]++; TELL("Wasser %d,%d,%d offen, schwebend oder ungleich hoch\n", x, y, z); }
        }
        if (stairlo(i)) {
            /* the place above the upper half is the head: from there it has to go on, straight, sideways or up the next flight */
            int d = ka[i] - 8, j = step_(i, d), e[40], on = 0; const bool half = j >= 0 && kb[j] == 16 + d && z + 1 < MH;
            if (half) { int n = edges_(j + AREA, e, false); for (int k = 0; k < n; k++) on += e[k] != i; }
            bool bad = !half || !pass(j + AREA) || !on || kb[i + AREA] == 0 || kb[j + AREA] == 0 || (c1[i + AREA] & C_FLOOR);
            if (bad) { q[Q_FLOAT]++; TELL("Treppe %d,%d,%d ohne Fuss, Kopf oder Platz darueber\n", x, y, z); }
        } else if (kb[i] < 0 && ka[i] >= 0 && !held(i) && !(c1[i] & C_WATER)) { q[Q_FLOAT]++; TELL("Ding %d,%d,%d haengt in der Luft\n", x, y, z); }
        if (kb[i] == B_REPEL && !mark[i] && exits >= 0 && D[exits] >= 0) {     /* a field nobody gets around is a main lock */
            int h = 0, n = 0; memset(shut, 0, sizeof shut); mark[i] = 1; stk[n++] = i;
            while (h < n) { int c = stk[h++]; shut[c] = 1; int nb[6] = { step_(c, 0), step_(c, 1), step_(c, 2), step_(c, 3), c + AREA < CELLS ? c + AREA : -1, c >= AREA ? c - AREA : -1 }; for (int d = 0; d < 6; d++) if (nb[d] >= 0 && !mark[nb[d]] && kb[nb[d]] == B_REPEL) { mark[nb[d]] = 1; stk[n++] = nb[d]; } }
            flood_(e2, -1, shut); if (e2[exits] < 0) { q[Q_FIELDS]++; TELL("Kraftfeld %d,%d,%d liegt auf dem einzigen Weg\n", x, y, z); }
        }
    }
    q[Q_DOORS] = q[Q_CELLS] ? doors * 1000 / q[Q_CELLS] : 0;
    /* lifts: somebody has to be able to call them from both ends */
    for (int k = 0; k < 32; k++) if (lift_[k].on) {
        q[Q_LIFTS]++; bool up = lift_[k].automove, dn = up;
        for (int i = 0; i < CELLS; i++) {
            int n = button(i) ? VARIANT(c1[i]) : i >= AREA && kb[i] < 0 && plate(i) ? VARIANT(c1[i - AREA]) : -1; if (n < 0) continue;
            const uint8_t *s = mp + 542 + 8398 + n * 28; bool on = false;
            for (int o = 0; o < 2; o++) on |= s[0] == 255 && s[1 + o] >= 9 && s[1 + o] <= 12 && s[1 + o] != 11 && r32_(s + 4 + o * 4) == 9294u + (unsigned)k * 10;
            if (!on || abs(X(i) - lift_[k].x) > 4 || abs(Y(i) - lift_[k].y) > 4) continue;
            if (Z(i) == lift_[k].lo) dn = true; if (Z(i) == lift_[k].hi) up = true;
        }
        if (!up || !dn) { q[Q_LIFTBAD]++; TELL("Aufzug %d,%d (%d bis %d): %s nicht zu rufen\n", lift_[k].x, lift_[k].y, lift_[k].lo, lift_[k].hi, up ? "unten" : dn ? "oben" : "unten und oben"); }
    }
    /* chambers with eggs: what is inside must not run through the map before somebody has been there */
    for (int r = 1; r <= s_nroom; r++) if (r != bigroom && s_roomn[r] <= 80) {
        int egg = -1, n = 0; bool start = false;
        for (int i = 0; i < CELLS; i++) if (s_room[i] == r) { if (egg_(i) && (c2[i] >> 20) != 0xfff && (c2[i] >> 20) != 0xffd && !mtype((int)(c2[i] >> 12 & 255))[10]) { egg = i; n++; } start |= D[i] == 0; }
        if (n < 3 || start) continue;
        q[I_ROOMS]++; mflood(egg); int out = 0; for (int i = 0; i < CELLS; i++) out += mway[i] && s_room[i] != r;
        if (out > 12) { q[Q_OPENROOM]++; TELL("Kammer mit %d Eiern um %d,%d,%d: die Monster kommen auf %d Felder draussen\n", n, AT(egg), out); }
    }
    q[I_BARE] = bareway();
    /* the goal in sight early on: the exit or the last lock before it */
    q[Q_EXIT] = exits >= 0 && D[exits] >= 0; q[I_DIST] = q[Q_EXIT] ? D[exits] : 0; q[Q_SEEN] = 99;
    if (q[Q_EXIT]) {
        int goal[2] = { exits, -1 }, i = exits, e[40];
        while (D[i] > 0 && goal[1] < 0) { int p = -1; for (int j = 0; j < CELLS && p < 0; j++) if (D[j] == D[i] - 1) { int n = edges_(j, e, false); for (int k = 0; k < n; k++) if (e[k] == i) p = j; } if (p < 0) break; i = p; if (dr[i] != -1 || kb[i] == B_REPEL || (kb[i] == 0 && (can[i] & 1)) || (can[i] & 4)) goal[1] = i; }
        for (int j = 0; j < CELLS; j++) if (D[j] >= 0 && D[j] <= 15 && D[j] < q[Q_SEEN]) for (int g = 0; g < 2; g++) if (goal[g] >= 0 && sees_(j, goal[g])) q[Q_SEEN] = D[j];
        if (goal[1] >= 0) TELL("Tor zum Ausgang: %d,%d,%d\n", AT(goal[1]));
        /* nobody of the original can swim; this port can, so only a place that keeps a swimmer as well is a trap */
        q[I_SINK] = traps(false); q[Q_TRAPS] = traps(true);
        if (s_tell && q[Q_TRAPS]) { TELL("%d Felder, von denen es nicht mehr zum Ausgang geht:", q[Q_TRAPS]); for (int i = 0, n = 0; i < CELLS && n < 12; i++) if (s_trap[i]) { printf(" %d,%d,%d", AT(i)); n++; } putchar('\n'); }
    }
}

/* what a map with these settings should have; lo or hi = NOLIM: no limit on that side */
enum { NOLIM = -99999 };
static bool nature(int place) { return place == 1 || place == 4 || place == 5 || place == 9; }        /* insel, schlucht, bunker, brut */
static void limits(int k, const GenSet *s, int *lo, int *hi)
{
    static const int CELL_[3][2] = { { 350, 600 }, { 550, 900 }, { 800, 1300 } }, LEV_[3][2] = { { 3, 4 }, { 5, 6 }, { 7, 10 } };
    static const int EGG_[3][3][2] = { { { 12, 20 }, { 22, 35 }, { 38, 55 } }, { { 18, 28 }, { 34, 50 }, { 55, 75 } }, { { 25, 38 }, { 45, 65 }, { 72, 95 } } };
    static const int BOX_[3][3][2] = { { { 12, 18 }, { 20, 30 }, { 32, 45 } }, { { 16, 24 }, { 28, 40 }, { 44, 60 } }, { { 22, 32 }, { 38, 52 }, { 58, 80 } } };
    static const int POND_[2][3] = { { 8, 10, 12 }, { 16, 20, 24 } };                    /* flach, tief */
    const int z = s->v[GS_SIZE] % 3, place = s->v[GS_ENV] * 3 + s->v[GS_PLACE]; *lo = *hi = NOLIM;
    switch (k) {
    case Q_CELLS: *lo = CELL_[z][0]; *hi = CELL_[z][1]; break;
    case Q_EGGS: *lo = EGG_[z][s->v[GS_MONSTERS] % 3][0]; *hi = EGG_[z][s->v[GS_MONSTERS] % 3][1]; break;
    case Q_BOXES: *lo = BOX_[z][s->v[GS_GEAR] % 3][0]; *hi = BOX_[z][s->v[GS_GEAR] % 3][1]; break;
    case Q_LEVELS: *lo = LEV_[s->v[GS_LEVELS] % 3][0]; *hi = LEV_[s->v[GS_LEVELS] % 3][1]; break;
    case Q_CONG: *hi = 60; break;
    case Q_COR: *lo = 30; *hi = 45; break;
    case Q_RUNS: *lo = 50; break;
    case Q_BIG: *lo = z ? 80 : 45; break;
    case Q_PILLARS: *lo = 4; break;
    case Q_LOOPS: *lo = 6; break;
    case Q_SYM: if (!nature(place)) *lo = 80; break;
    case Q_DEAD: *lo = 80; break;
    case Q_GROUPS: *lo = 55; break;
    case Q_FAMILIES: *hi = 2; break;
    case Q_DOORS: *hi = 30; break;
    case Q_LIFTS: *lo = 1; *hi = 6; break;
    case Q_CRATES: if (s->v[GS_PUZZLES]) *lo = 1; break;
    case Q_FIELDS: *hi = 1; break;
    case Q_NEAR: *lo = 5; break;
    case Q_STARTBOX: *lo = 2; *hi = 4; break;
    case Q_SEEN: *hi = 15; break;
    case Q_EXIT: *lo = 1; break;
    case Q_POND: if (s->v[GS_WATER] % 3) *lo = POND_[s->v[GS_WATER] % 3 - 1][z]; else *hi = 0; break;
    case Q_WDEEP: if (s->v[GS_WATER] % 3 == 2) *lo = 2 * POND_[1][z]; break;
    case Q_SIGNS: *hi = 40; break;
    case Q_TRIES: *hi = 8; break;
    case Q_TIME: *hi = 500; break;
    case Q_MIXED: case Q_DOORBAD: case Q_OPENROOM: case Q_LIFTBAD: case Q_WATER: case Q_HEAL: case Q_LOST: case Q_FLOAT: case Q_TRAPS: case Q_SIGNBAD: *hi = 0; break;
    }
}
static int verdict(int k, const GenSet *s, int v) { int lo, hi; limits(k, s, &lo, &hi); return lo != NOLIM && v < lo ? -1 : hi != NOLIM && v > hi ? 1 : 0; }

/* share of equal walkable cells of two maps in percent, the best of the eight ways to lay one on the other */
static int s_turn[8][AREA];
static void turns(void) { for (int o = 0; o < 8; o++) for (int a = 0; a < AREA; a++) { int x = a % MW, y = a / MW; if (o & 4) x = MW - 1 - x; for (int r = 0; r < (o & 3); r++) { int t = x; x = MW - 1 - y; y = t; } s_turn[o][a] = y * MW + x; } }
static int alike(const Meas *A, const Meas *B, int z0, int z1)
{
    int best = 0;
    for (int o = 0; o < 8; o++) {
        int k = 0, u = 0;
        for (int z = z0; z <= z1; z++) for (int a = 0; a < AREA; a++) { int i = z * AREA + a, j = z * AREA + s_turn[o][a]; bool p = A->flat[i >> 3] >> (i & 7) & 1, r = B->flat[j >> 3] >> (j & 7) & 1; k += p && r; u += p || r; }
        if (u && k * 100 / u > best) best = k * 100 / u;
    }
    return best;
}

/* ---------------------------------------------------------------- "orte": the maps of a place against the plan */
#include <time.h>
enum { MANY = 200 };
static int64_t nowus(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
/* how much of the machine was at work since the last call, in percent; -1 = cannot say. Beside other runs every time doubles, and that is not the fault of a map */
#ifdef _WIN32
__declspec(dllimport) int __stdcall GetSystemTimes(void *idle, void *kernel, void *user);
static int busy(void) { static uint64_t o[3]; uint64_t n[3]; if (!GetSystemTimes(&n[0], &n[1], &n[2])) return -1; const uint64_t i = n[0] - o[0], a = n[1] - o[1] + n[2] - o[2]; memcpy(o, n, sizeof o); return a ? (int)(100 - i * 100 / a) : -1; }
#else
static int busy(void) { return -1; }
#endif
static void place_sample(int place, int i, GenSet *s)                    /* the sliders rolled, the place fixed; the same maps on every machine */
{
    uint32_t h = (uint32_t)(place * 1000 + i) * 2654435761u + 12345u;
    for (int k = 0; k < GEN_SLIDERS; k++) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; s->v[k] = (uint8_t)((h >> 9) % 3); }
    s->v[GS_ENV] = (uint8_t)(place / 3); s->v[GS_PLACE] = (uint8_t)(place % 3); s->v[GS_SIZE] = (uint8_t)(i % 3); s->v[GS_LEVELS] = (uint8_t)((i / 3 + h) % 3);
    h ^= h << 13; h ^= h >> 17; h ^= h << 5; s->seed = (h >> 3) % GEN_SEEDS;
}
static int cmpi(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int cols(const char *s) { int n = 0; for (; *s; s++) n += (*s & 0xC0) != 0x80; return n; }
static void padto(const char *s, int w) { fputs(s, stdout); for (int n = cols(s); n < w; n++) putchar(' '); }
static const char *limtext(int k, const GenSet *s) { static char t[4][24]; static int n; char *b = t[n++ & 3]; int lo, hi; limits(k, s, &lo, &hi); if (lo != NOLIM && hi != NOLIM) snprintf(b, 24, lo == hi ? "%d" : "%d-%d", lo, hi); else if (lo != NOLIM) snprintf(b, 24, "ab %d", lo); else if (hi != NOLIM) snprintf(b, 24, hi ? "bis %d" : "0", hi); else snprintf(b, 24, "-"); return b; }
static void row(const char *name, int *v, int n, const char *want, int low, int high, const char *ex)
{
    qsort(v, (size_t)n, sizeof *v, cmpi); padto(name, 30);
    printf("%6d %6d %6d   ", v[0], v[n / 2], v[n - 1]); padto(want, 11);
    if (low || high) { printf("%3d ok  ", n - low - high); if (low) printf("%d ZU WENIG  ", low); if (high) printf("%d ZU VIEL  ", high); if (ex) printf("%s", ex); } else printf("%3d ok", n);
    putchar('\n');
}
typedef struct { int mean, most, a, b, over, mmean, mmost; bool twins; } Div;       /* twins: single pairs that are too much alike, no more than there have to be among so many */
static bool diverse(const Meas *ms, int got, Div *d)                     /* the maps of one place side by side, turned and mirrored in every way; false: too much alike */
{
    int pairs = 0, all = 0, mall = 0; memset(d, 0, sizeof *d);
    for (int i = 0; i < got; i++) for (int j = i + 1; j < got; j++) {
        int k = alike(&ms[i], &ms[j], 0, MH - 1); pairs++; all += k; d->over += k > 85; if (k > d->most) { d->most = k; d->a = i; d->b = j; }
        /* the main levels alone, wherever they lie */
        const Meas *A = &ms[i], *B = &ms[j]; static Meas C, E; memset(&C, 0, sizeof C); memset(&E, 0, sizeof E);
        for (int q = 0; q < AREA; q++) { int x = A->main * AREA + q, y = B->main * AREA + q; if (A->flat[x >> 3] >> (x & 7) & 1) C.flat[q >> 3] |= (uint8_t)(1 << (q & 7)); if (B->flat[y >> 3] >> (y & 7) & 1) E.flat[q >> 3] |= (uint8_t)(1 << (q & 7)); }
        k = alike(&C, &E, 0, 0); mall += k; if (k > d->mmost) d->mmost = k;
    }
    if (pairs) { d->mean = all / pairs; d->mmean = mall / pairs; }
    d->twins = d->over && got > 40 && d->over * 1000 <= pairs;
    return d->mean < 60 && (!d->over || d->twins);
}
static bool s_short;
static int shorttell(int place, int n, int got, const Meas *ms, const GenSet *st, char code[][GEN_CODE], int unbuilt)     /* one line per judgement; everything that is wrong with codes, the worst first */
{
    int wrong = 0, clean = 0, slow = 0, tries = 0, checks = 0; int64_t sum = 0; bool dirty[MANY] = { false }; char text[QN][420]; int tn = 0;
    for (int i = 0; i < got; i++) { sum += ms[i].q[Q_TIME]; if (ms[i].q[Q_TIME] > slow) slow = ms[i].q[Q_TIME]; if (ms[i].q[Q_TRIES] > tries) tries = ms[i].q[Q_TRIES]; }
    const int load = busy(); const bool full = load >= 40 && slow <= 1000, late = (slow > 500 && !full) || tries > 8; printf("BAU      %s  %d von %d Karten gebaut, im Mittel %.1f ms, hoechstens %.1f ms (Soll 50), hoechstens %d Versuche (Soll 8)\n", unbuilt || late ? "FEHLER" : slow > 500 ? "HINWEIS" : "ok    ", got, n, got ? sum / 10.0 / got : 0, slow / 10.0, tries);
    if (slow > 500 && full) printf("         gemessen bei %d %% Auslastung durch andere Programme: ueber 50 ms allein nachmessen (gentest <daten> ort <ort> <n>)\n", load);
    if (!got) return 1;
    for (int k = 0; k < QN; k++) {
        int lo, hi, low = 0, high = 0, ex[MANY], far[MANY], m = 0; bool some = false; if (k == Q_TIME || k == Q_TRIES) continue;
        for (int i = 0; i < got; i++) {
            limits(k, &st[i], &lo, &hi); some |= lo != NOLIM || hi != NOLIM; const int v = ms[i].q[k], r = verdict(k, &st[i], v); if (!r) continue;
            low += r < 0; high += r > 0; dirty[i] = true; const int d = r < 0 ? lo - v : v - hi; int j = m++; while (j > 0 && far[j - 1] < d) { ex[j] = ex[j - 1]; far[j] = far[j - 1]; j--; } ex[j] = i; far[j] = d;
        }
        checks += some; if (!m) continue;
        wrong++; char *t = text[tn++]; const size_t sz = sizeof text[0]; int q = snprintf(t, sz, "         %s: %d von %d", QNAME[k], low + high, got); if (low) q += snprintf(t + q, sz - q, ", %d zu wenig", low); if (high) q += snprintf(t + q, sz - q, ", %d zu viel", high);
        for (int j = 0; j < m && j < 4; j++) q += snprintf(t + q, sz - q, "%s %s %d statt %s", j ? "," : ":", code[ex[j]], ms[ex[j]].q[k], limtext(k, &st[ex[j]]));
        if (m > 4) snprintf(t + q, sz - q, " ...");
    }
    for (int i = 0; i < got; i++) clean += !dirty[i];
    printf("MASSE    %s  %d von %d Massen stimmen auf allen Karten, %d von %d Karten ohne Verstoss\n", wrong ? "FEHLER" : "ok    ", checks - wrong, checks, clean, got); for (int k = 0; k < tn; k++) puts(text[k]);
    Div d = { 0 }; const bool ok = diverse(ms, got, &d);
    printf("VIELFALT %s  gleiche Felder je Paar im Mittel %d %% (Soll unter 60), hoechstes Paar %d %% (Soll bis 85): %s %s", !ok ? "FEHLER" : d.twins ? "HINWEIS" : "ok    ", d.mean, d.most, code[d.a], code[d.b]); if (d.over > 1) printf(", %d Paare ueber 85", d.over); putchar('\n');
    int bare = 0, worst = 0, signs = 0; for (int i = 0; i < got; i++) { bare += ms[i].q[I_BARE]; if (ms[i].q[I_BARE] > ms[worst].q[I_BARE]) worst = i; signs += ms[i].q[Q_SIGNS]; }
    printf("ANSEHEN          laengster kahler Gang je Karte im Mittel %d Felder (Originale: 10), am laengsten %d: %s; %d Schilder je Karte (Originale: 20)\n", bare / got, ms[worst].q[I_BARE], code[worst], signs / got);
    (void)place; return unbuilt + late + wrong + !ok;
}
static int place_test(int place, int n, FILE *csv)
{
    static Meas ms[MANY]; static GenSet st[MANY]; static char code[MANY][GEN_CODE]; int bad = 0, got = 0; int64_t sum = 0;
    if (n > MANY) n = MANY;
    for (int i = 0; i < n; i++) {
        GenSet s; place_sample(place, i, &s); gen_encode(&s, code[got]);
        if (!i) busy();
        int64_t t = nowus(); bool ok = gen_build(&s); t = nowus() - t;
        for (int k = 0; k < 2 && ok && t > 25000; k++) { int64_t u = nowus(); gen_build(&s); u = nowus() - u; if (u < t) t = u; }      /* a busy machine is not the fault of the map: the best of three */
        if (!ok) { printf("  %s: nicht gebaut: %s\n", code[got], g_err); bad++; continue; }
        s_env = s.v[GS_ENV]; measure(g_genmap, &ms[got]); ms[got].q[Q_TRIES] = g_geninfo.tries; ms[got].q[Q_TIME] = (int)(t / 100); sum += t; st[got] = s;
        if (csv) { fprintf(csv, "%d,%s", place, code[got]); for (int k = 0; k < GEN_SLIDERS; k++) fprintf(csv, ",%d", s.v[k]); for (int k = 0; k < QN; k++) fprintf(csv, ",%d", ms[got].q[k]); fputc('\n', csv); }
        got++;
    }
    if (s_short) return shorttell(place, n, got, ms, st, code, bad);
    printf("\n== Ort %d: %s, %d Karten\n", place, GEN_PLACES[place / 3][place % 3], got);
    if (!got) return bad;
    padto("Maß", 30); puts("kleinst  Mitte größt    Soll");
    int v[MANY];
    for (int k = 0; k < QN; k++) {
        int low = 0, high = 0, ex = -1, lo, hi, lo2, hi2; bool same = true, any;
        limits(k, &st[0], &lo, &hi); for (int i = 1; i < got; i++) { limits(k, &st[i], &lo2, &hi2); same &= lo == lo2 && hi == hi2; }
        for (int i = 0; i < got; i++) { v[i] = ms[i].q[k]; int r = verdict(k, &st[i], v[i]); low += r < 0; high += r > 0; if (r && ex < 0) ex = i; }
        any = low + high > 0; bad += low + high;
        row(QNAME[k], v, got, same ? limtext(k, &st[0]) : "je Regler", low, high, ex >= 0 ? code[ex] : NULL);
        if (any && !same && k <= Q_LEVELS) for (int z = 0; z < 9; z++) {       /* only where something is wrong: position by position */
            static const char *const SZ[3] = { "klein", "mittel", "groß" }, *const C3[3][3] = { { "wenige", "normal", "Horden" }, { "knapp", "normal", "reichlich" }, { "wenige", "mittel", "viele" } };
            int m = 0; low = high = 0; ex = -1; const int sl = k == Q_EGGS ? GS_MONSTERS : k == Q_BOXES ? GS_GEAR : GS_LEVELS; char nm[60];
            if (k == Q_CELLS || k == Q_LEVELS) { if (z > 2) break; }
            for (int i = 0; i < got; i++) { if (k == Q_CELLS ? st[i].v[GS_SIZE] != z : k == Q_LEVELS ? st[i].v[GS_LEVELS] != z : st[i].v[GS_SIZE] != z / 3 || st[i].v[sl] != z % 3) continue; v[m++] = ms[i].q[k]; int r = verdict(k, &st[i], ms[i].q[k]); low += r < 0; high += r > 0; if (r || ex < 0) ex = i; }
            if (!m || !(low + high)) continue;
            if (k == Q_CELLS) snprintf(nm, sizeof nm, "    %s", SZ[z]); else if (k == Q_LEVELS) snprintf(nm, sizeof nm, "    %s", C3[2][z]); else snprintf(nm, sizeof nm, "    %s, %s", SZ[z / 3], C3[k == Q_BOXES][z % 3]);
            row(nm, v, m, limtext(k, &st[ex]), low, high, code[ex]);
        }
    }
    if (got > 1) {
        Div d; bad += !diverse(ms, got, &d);
        printf("Vielfalt: gleiche Felder je Paar im Mittel %d %% (Soll unter 60: %s), höchstes Paar %d %% (Soll bis 85: %s) %s %s; nur die Hauptebene: %d %%, höchstens %d %%\n",
               d.mean, d.mean >= 60 ? "ZU VIEL" : "ok", d.most, d.twins ? "HINWEIS, bei so vielen Paaren erlaubt" : d.over ? "ZU VIEL" : "ok", code[d.a], code[d.b], d.mmean, d.mmost);
    }
    printf("Bauzeit im Mittel %.1f ms; Verstöße an diesem Ort: %d\n", (double)sum / got / 1000, bad);
    return bad;
}
static uint8_t s_file[GEN_SIZE + 16];
static const uint8_t *mapfile(const char *name)                          /* a number: a map of the original; otherwise a file or a code */
{
    if (name[0] >= '0' && name[0] <= '9' && strlen(name) <= 2) { char p[32]; static Blob b; snprintf(p, sizeof p, "Maps/%02d.map", atoi(name)); if (!data_file(p, &b) || b.n < GEN_SIZE) return NULL; return b.p; }
    s_env = -1; GenSet s; if (gen_decode(name, &s)) { s_env = s.v[GS_ENV]; return gen_build(&s) ? g_genmap : NULL; }
    FILE *f = fopen(name, "rb"); if (!f) return NULL; size_t n = fread(s_file, 1, sizeof s_file, f); fclose(f); return n == GEN_SIZE ? s_file : NULL;
}

/* ---------------------------------------------------------------- "kaputt": every check has to notice a map that was damaged on purpose */
static uint8_t s_bad[GEN_SIZE];
static void put1(int i, uint32_t v) { w32_(s_bad + 28478 + i * 4, v); c1[i] = v; } static void put2(int i, uint32_t v) { w32_(s_bad + 71718 + i * 4, v); c2[i] = v; } static void put3(int i, uint32_t v) { w32_(s_bad + 114958 + i * 4, v); c3[i] = v; }
enum { WALL_ = C_BLOCK | C_OPAQUE };
static uint32_t EGG(void) { return C_AUX; }
static bool freecell(int i) { return R[i] && kb[i] < 0 && ka[i] < 0 && lf[i] < 0 && !(c1[i] & C_WATER) && !plate(i) && !(i >= AREA && stairhi(i - AREA)) && !(i >= AREA && stairlo(i - AREA)); }
static int pick(int from) { int b = -1; for (int i = 0; i < CELLS; i++) if (freecell(i) && D[i] >= from && (b < 0 || D[i] < D[b])) b = i; return b; }
static void tele(int i, int to) { put1(i, C_BLOCK | (uint32_t)B_TELEPORT << 11); put3(i, (uint32_t)to << 2); }
static bool solid(int i) { return i >= 0 && !rim(i) && kb[i] == 0; }
static int emptylevel(int skip) { for (int z = 1; z < MH - 1; z++) { bool u = false; for (int a = 0; a < AREA; a++) u |= R[z * AREA + a] || R[z * AREA + a + AREA]; if (!u && !skip--) return z; } return -1; }
static void carve(int z, int kind)                                       /* kind 0: a small room, 1: long ways side by side */
{
    for (int a = 0; a < AREA; a++) { int x = a % MW, y = a / MW; bool in = kind ? (x >= 2 && x <= 20 && y >= 2 && y <= 20 && ((y & 1) == 0 || x == 2)) : (x >= 2 && x <= 5 && y >= 2 && y <= 5); put1(z * AREA + a, in ? C_FLOOR : WALL_); }
}
static bool damage(int k, int want)                                      /* s_bad is a copy of the map that was measured last; false: not possible with this map */
{
    int n = 0, i, main = 0, best = 0, e = -1;
    for (int z = 0; z < MH; z++) { int c = 0; for (int a = 0; a < AREA; a++) c += R[z * AREA + a]; if (c > best) { best = c; main = z; } }
    for (i = 0; i < CELLS; i++) if (kb[i] == B_EXIT) e = i;
    switch (k) {
    case Q_CELLS: if (want < 0) { for (i = 0; i < CELLS; i++) if (R[i] && D[i] > 8) put1(i, WALL_); return true; }
        for (int z = 1; z < MH; z++) for (int a = 0; a < AREA; a++) { i = z * AREA + a; int x = a % MW, y = a / MW; if (x > 0 && y > 0 && x < 22 && y < 22 && (R[i] || solid(i) || rim(i)) && (i % AREA != e % AREA || i != e)) { bool used = false; for (int q = 0; q < AREA; q++) used |= R[z * AREA + q]; if (used && !R[i]) put1(i, C_FLOOR); } } return true;
    case Q_EGGS: for (i = 0; i < CELLS; i++) { if (want < 0 && egg_(i) && n++ >= 2) put1(i, C_FLOOR); if (want > 0 && freecell(i) && D[i] > 8 && n++ < 120) put1(i, c1[i] | EGG()); } return true;
    case Q_BOXES: for (i = 0; i < CELLS; i++) { if (want < 0 && box_(i) && n++ >= 2) put1(i, C_FLOOR); if (want > 0 && freecell(i) && D[i] > 8 && n++ < 100) put1(i, c1[i] | C_AUX | 5u << 28); } return true;
    case Q_LEVELS: if (want < 0) { int z0 = mp[542 + 130]; for (i = 0; i < CELLS; i++) if (i / AREA != z0) put1(i, WALL_); return true; }
        i = pick(9); while (n < 11) { int z = emptylevel(0); if (z < 0 || i < 0) return n > 5; carve(z, 0); tele(i, idx3(3, 3, z)); i = idx3(5, 5, z); for (int a = 0; a < AREA; a++) R[z * AREA + a] = 1; n++; } return true;
    case Q_CONG: { int z = main > 1 ? emptylevel(0) : -1; i = pick(9); if (z < 0) z = main < 18 ? main + 1 : main - 1; if (i < 0) return false; int to = -1; for (int a = 0; a < AREA; a++) { int j = z * AREA + a, f = main * AREA + a; bool o = R[f] && kb[f] < 0; put1(j, o ? C_FLOOR : WALL_); if (o && f != i) to = j; } tele(i, to); return to >= 0; }
    case Q_COR: if (want < 0) { static uint8_t w[CELLS]; memset(w, 0, sizeof w); for (i = 0; i < CELLS; i++) if (R[i] && !s_room[i]) for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { int j = at(X(i) + x, Y(i) + y, Z(i)); if (solid(j)) w[j] = 1; } for (i = 0; i < CELLS; i++) if (w[i]) put1(i, C_FLOOR); return true; }     /* fall through */
    case Q_BIG: for (i = 0; i < CELLS; i++) if (freecell(i) && D[i] > 1 && (X(i) & 1) && (Y(i) & 1)) put1(i, WALL_); return true;
    case Q_RUNS: i = pick(9); if (i < 0) return false; for (n = 0; n < 2; n++) { int z = emptylevel(0); if (z < 0) return n > 0; carve(z, 1); tele(i, idx3(3, 2, z)); i = idx3(20, 20, z); for (int a = 0; a < AREA; a++) R[z * AREA + a] = 1; } return true;
    case Q_PILLARS: for (int t = 0; t < 3; t++) for (i = 0; i < CELLS; i++) if ((solid(i) || scenery(i)) && !(c1[i] & C_PANEL)) { n = 0; for (int d = 0; d < 4; d++) { int j = step_(i, d); n += j >= 0 && (R[j] || kb[j] < 0) && !rim(j); } if (n >= 3) { put1(i, C_FLOOR); kb[i] = -1; R[i] = 1; } } return true;
    case Q_LOOPS: for (int z = 0; z < MH; z++) { static int q[AREA]; static uint8_t out[AREA]; int h = 0, t = 0; memset(out, 0, sizeof out);
            for (int a = 0; a < AREA; a++) if ((a % MW == 0 || a / MW == 0 || a % MW == 22 || a / MW == 22) && !R[z * AREA + a]) { out[a] = 1; q[t++] = a; }
            while (h < t) { int a = q[h++]; for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { int j = at(a % MW + x, a / MW + y, z); if (j >= 0 && !R[j] && !out[j % AREA]) { out[j % AREA] = 1; q[t++] = j % AREA; } } }
            for (int a = 0; a < AREA; a++) if (!out[a] && !R[z * AREA + a] && (z == 0 || kb[z * AREA + a - AREA] < 16)) put1(z * AREA + a, C_FLOOR); } return true;
    case Q_SYM: for (int a = 0; a < AREA; a++) if (a % MW < 11 && a / MW < 11 && freecell(main * AREA + a) && D[main * AREA + a]) put1(main * AREA + a, WALL_); return true;
    case Q_DEAD: for (i = 0; i < CELLS; i++) if (solid(i) && !(c1[i] & C_PANEL)) { int r = 0, o = 0; bool near = false; for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j < 0) { o++; continue; } r += R[j]; o += solid(j) || (rim(j)); near |= s_what[j]; } if (r == 1 && o == 3 && !near) { put1(i, C_FLOOR); kb[i] = -1; n++; } } return n > 4;
    case Q_GROUPS: for (i = 0; i < CELLS; i++) if (egg_(i)) { for (int y = -2; y < 3; y++) for (int x = -2; x < 3; x++) { int j = at(X(i) + x, Y(i) + y, Z(i)); if (j > i && egg_(j)) { put1(j, c1[j] & ~(C_AUX | 15u << 28)); ka[j] = -1; } } n++; } return n > 0;
    case Q_MIXED: for (i = 0; i < CELLS; i++) if (egg_(i) && (n++ & 1)) put2(i, c2[i] ^ 1u << 12); return n > 2;
    case Q_FAMILIES: for (i = 0; i < CELLS && n < 12; i++) if (egg_(i)) { int t = 4 * (n + 1); if (mtype(t)[10]) t += 4; put2(i, (c2[i] & ~(255u << 12)) | (uint32_t)t << 12); n++; } return n > 3;
    case Q_DOORS: for (i = 0; i < CELLS; i++) if (freecell(i) && !s_room[i] && D[i] > 1) put1(i, C_BLOCK | 20u << 11 | C_OPAQUE); return true;
    case Q_DOORBAD: for (i = 0; i < CELLS; i++) if (dr[i] != -1) { for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j >= 0) put1(j, C_FLOOR); } return true; } return false;
    case Q_OPENROOM: for (i = 0; i < CELLS; i++) put3(i, c3[i] & ~(1u << 29)); return true;
    case Q_LIFTS: for (i = 0; i < 32; i++) { uint8_t *l = s_bad + 542 + 9294 + i * 10; if (want < 0) memset(l, 0, 10); else if (i < 9) { int j = pick(9); if (j < 0) return false; R[j] = 0; l[0] = (uint8_t)(j * 4 >> 8); l[1] = (uint8_t)(j * 4); l[2] = 2; l[3] = 1; l[4] = 2; } } return true;
    case Q_LIFTBAD: for (i = 0; i < 32; i++) { uint8_t *s = s_bad + 542 + 8398 + i * 28; for (int o = 1; o < 3; o++) if (s[o] >= 9 && s[o] <= 12) s[o] = 0; s_bad[542 + 9294 + i * 10 + 9] = 0; } return true;
    case Q_CRATES: for (i = 0; i < CELLS; i++) if (c1[i] & C_MOVES) put1(i, c1[i] & ~C_MOVES); return true;
    case Q_WATER: for (i = 0; i < CELLS; i++) if ((c1[i] & C_WATER) && kb[i] < 0) for (int d = 0; d < 4; d++) { int j = step_(i, d); if (j >= 0 && (c1[j] & C_WATER) && kb[j] < 0) { put1(i, want > 1 ? c1[i] ^ 1u << 17 : (c1[i] & ~C_WATER) | C_FLOOR); return true; } } return false;
    case Q_POND: case Q_WDEEP: for (i = 0; i < CELLS; i++) if (want < 0 ? c1[i] & C_WATER : freecell(i) && s_room[i]) { put1(i, want < 0 ? c1[i] & ~(C_WATER | 3u << 17) : c1[i] | C_WATER); n++; } return n > 0;
    case Q_SIGNS: for (i = 0; i < CELLS; i++) if (solid(i) && !(c1[i] & C_PANEL)) { bool near = false; for (int d = 0; d < 4; d++) { int j = step_(i, d); near |= j >= 0 && R[j]; } if (near) put1(i, c1[i] | C_PANEL | 19u << 23); } return true;
    case Q_SIGNBAD: for (i = 0; i < CELLS; i++) if (solid(i) && (c1[i] & C_PANEL) && !PANELT(c1[i])) { put1(i, (c1[i] & ~(31u << 23)) | (unsigned)(want == 1 ? 31 : 14) << 23); return true; } return false;
    case Q_HEAL: i = pick(9); if (i < 0) return false; put1(i, C_BLOCK | 2u << 11); return true;
    case Q_FIELDS: { static int e2[CELLS]; int last = -9; if (e < 0 || D[e] < 0) return false; for (i = 0; i < CELLS && n < 2; i++) if (freecell(i) && D[i] > 1 && abs(D[i] - last) > 2) { flood_(e2, i, NULL); if (e2[e] < 0) { put1(i, C_BLOCK | (uint32_t)B_REPEL << 11); last = D[i]; n++; } } for (i = 0; i < CELLS; i++) if (box_(i) && !iskey_(c3[i] & 255)) { put3(i, (c3[i] & ~255u) | 91); return n == 2; } return false; }
    case Q_NEAR: i = pick(2); if (i < 0) return false; put1(i, c1[i] | C_AUX); return true;
    case Q_STARTBOX: for (i = 0; i < CELLS; i++) { if (want < 0 && box_(i) && D[i] >= 0 && D[i] <= 6) put1(i, C_FLOOR); if (want > 0 && freecell(i) && D[i] > 1 && D[i] <= 6) put1(i, c1[i] | C_AUX | 5u << 28); } return true;
    case Q_SEEN: { int far = -1; if (e < 0) return false; for (i = 0; i < CELLS; i++) if (kb[i] == B_EXIT) put1(i, WALL_); for (i = 0; i < CELLS; i++) if (freecell(i)) { bool v = false; for (int j = 0; j < CELLS && !v; j++) v = D[j] >= 0 && D[j] <= 15 && sees_(j, i); if (!v && (far < 0 || D[i] > D[far])) far = i; } if (far < 0) return false; put1(far, C_BLOCK | (uint32_t)B_EXIT << 11); return true; }
    case Q_EXIT: if (e < 0) return false; for (i = 0; i < CELLS; i++) if (kb[i] == B_EXIT) put1(i, WALL_); return true;
    case Q_LOST: for (i = AREA; i < CELLS; i++) if (solid(i) && solid(i - AREA) && i + AREA < CELLS && !R[i + AREA]) { bool ok = true; for (int d = 0; d < 4; d++) ok &= solid(step_(i, d)); if (ok) { put1(i, C_FLOOR | C_AUX | 5u << 28); return true; } } return false;
    case Q_FLOAT: for (i = 0; i < CELLS; i++) if (stairhi(i)) { put1(i, WALL_); return true; } return false;
    case Q_TRAPS: for (i = AREA * 2; i < CELLS; i++) if (freecell(i) && D[i] > 1 && solid(i - AREA) && solid(i - 2 * AREA)) { bool ok = true; for (int d = 0; d < 4; d++) ok &= solid(step_(i - AREA, d)); if (ok) { put1(i, 0); put1(i - AREA, C_FLOOR); return true; } } return false;
    }
    return false;
}
static int broken(int ac, char **av)
{
    static const struct { int k, want; const char *how; } T[] = {
        { Q_CELLS, -1, "alles ab dem 9. Schritt zugemauert" }, { Q_CELLS, 1, "alle Mauern benutzter Ebenen weg" }, { Q_EGGS, -1, "alle Eier bis auf zwei weg" }, { Q_EGGS, 1, "120 Eier dazu" },
        { Q_BOXES, -1, "alle Behälter bis auf zwei weg" }, { Q_BOXES, 1, "100 Behälter dazu" }, { Q_LEVELS, -1, "nur die Ebene des Starts bleibt" }, { Q_LEVELS, 1, "Kette kleiner Räume auf leeren Ebenen" },
        { Q_CONG, 1, "Hauptebene auf eine andere Ebene kopiert" }, { Q_COR, -1, "alle Gänge auf drei Felder verbreitert" }, { Q_COR, 1, "alle Räume mit Pfeilern zugestellt" }, { Q_RUNS, -1, "zwei Ebenen voller langer Gänge" },
        { Q_BIG, -1, "alle Räume mit Pfeilern zugestellt" }, { Q_PILLARS, -1, "alle Säulen weg" }, { Q_LOOPS, -1, "alles Umschlossene geöffnet" }, { Q_SYM, -1, "ein Viertel der Hauptebene zugemauert" },
        { Q_DEAD, -1, "leere Nischen in alle Mauern" }, { Q_GROUPS, -1, "aus jeder Gruppe bleibt ein Ei" }, { Q_MIXED, 1, "jedes zweite Ei mit anderer Art" }, { Q_FAMILIES, 1, "ein Dutzend Familien" }, { Q_DOORS, 1, "in jedem Gang eine Tür" },
        { Q_DOORBAD, 1, "Mauern neben einer Tür weg" }, { Q_OPENROOM, 1, "alle Raumsperren gelöscht" }, { Q_LIFTS, -1, "alle Aufzüge gelöscht" }, { Q_LIFTS, 1, "neun Aufzüge dazu" }, { Q_LIFTBAD, 1, "Rufknöpfe ohne Wirkung" },
        { Q_CRATES, -1, "alle Kisten fest" }, { Q_WATER, 1, "ein Wasserfeld trocken" }, { Q_WATER, 2, "ein Wasserfeld mit anderer Höhe" }, { Q_POND, -1, "alles Wasser weg" }, { Q_POND, 1, "Wasser in allen Räumen" }, { Q_WDEEP, -1, "alles Wasser weg" }, { Q_SIGNS, 1, "an jeder Wand ein Schild" }, { Q_SIGNBAD, 1, "ein Schild mit dem Namen des Rechners" }, { Q_SIGNBAD, 2, "ein Besteck" }, { Q_HEAL, 1, "ein Heilfeld" }, { Q_FIELDS, 1, "zwei Kraftfelder auf dem einzigen Weg" }, { Q_NEAR, -1, "ein Ei zwei Schritte vom Start" },
        { Q_STARTBOX, -1, "keine Behälter am Start" }, { Q_STARTBOX, 1, "alles am Start voller Behälter" }, { Q_SEEN, 1, "Ausgang in die fernste Ecke" }, { Q_EXIT, -1, "Ausgang zugemauert" }, { Q_LOST, 1, "Behälter in der Mauer" },
        { Q_FLOAT, 1, "obere Hälfte einer Treppe weg" }, { Q_TRAPS, 1, "Grube ohne Ausgang" }, { Q_TRIES, 1, "9 Versuche gemeldet" }, { Q_TIME, 1, "501 gemeldet" } };
    enum { POOL = 60 }; static uint8_t pool[POOL][GEN_SIZE]; static GenSet st[POOL]; static bool known[POOL]; int n = 0, bad = 0; static Meas A, B;
    for (int i = 0; i < ac && n < POOL; i++) { const uint8_t *m = mapfile(av[i]); if (!m) { printf("%s: nicht gelesen\n", av[i]); continue; } memcpy(pool[n++], m, GEN_SIZE); }
    for (int i = 0; i < 45 && n < POOL; i++) { GenSet s; place_sample(i % 15, i / 15 * 7 + i, &s); if (gen_build(&s)) { memcpy(pool[n], g_genmap, GEN_SIZE); st[n] = s; known[n++] = true; } }
    for (size_t t = 0; t < sizeof T / sizeof *T; t++) {
        const int k = T[t].k, want = T[t].want; int done = 0, before = 0, after = 0, p; GenSet s = { { 0 }, 0 };
        for (p = 0; p < n && done != 1; p++) {
            s_env = known[p] ? st[p].v[GS_ENV] : -1; measure(pool[p], &A); A.q[Q_TRIES] = 1; A.q[Q_TIME] = 100; bool fit = false;
            if (known[p]) { s = st[p]; fit = !verdict(k, &s, A.q[k]); }
            else for (int c = 0; c < 81 && !fit; c++) { s = (GenSet){ { 0 }, 0 }; s.v[GS_ENV] = 1; s.v[GS_PUZZLES] = 1; s.v[GS_SIZE] = (uint8_t)(c % 3); s.v[GS_LEVELS] = (uint8_t)(c / 3 % 3); s.v[GS_MONSTERS] = (uint8_t)(c / 9 % 3); s.v[GS_GEAR] = (uint8_t)(c / 27); fit = !verdict(k, &s, A.q[k]); }
            if (!fit || (k == Q_SIGNBAD && want == 2 && s_env != 0 && s_env != 1)) continue;
            memcpy(s_bad, pool[p], GEN_SIZE); before = A.q[k];
            if (k == Q_TRIES || k == Q_TIME) { after = k == Q_TRIES ? 9 : 501; done = 1; }
            else { if (!damage(k, want)) continue; measure(s_bad, &B); after = B.q[k]; done = verdict(k, &s, after) == (want < 0 ? -1 : 1) ? 1 : 2; }
        }
        char l[40]; snprintf(l, sizeof l, "%s", limtext(k, &s)); padto(QNAME[k], 28); padto(T[t].how, 44);
        if (!done) { puts("NICHT GEPRÜFT: keine passende Karte im Vorrat"); bad++; continue; }
        printf("Soll %-10s vorher %5d ok, danach %5d %s\n", l, before, after, done == 1 ? want < 0 ? "ZU WENIG (bemerkt)" : "ZU VIEL (bemerkt)" : "NICHT BEMERKT"); bad += done != 1;
    }
    /* is there a damage for every limit there is? */
    int gaps = 0; for (int k = 0; k < QN; k++) for (int side = -1; side < 2; side += 2) {
        bool there = false, tried = false; for (int c = 0; c < 15 * 81 && !there; c++) { GenSet s = { { (uint8_t)(c / 81 / 3), (uint8_t)(c % 3), (uint8_t)(c / 3 % 3), (uint8_t)(c / 81 % 3), (uint8_t)(c / 9 % 3), (uint8_t)(c / 9 % 3), 2, (uint8_t)(c / 27 % 3) }, 0 }; int lo, hi; limits(k, &s, &lo, &hi); there = (side < 0 ? lo : hi) != NOLIM; }
        for (size_t t = 0; t < sizeof T / sizeof *T; t++) tried |= T[t].k == k && (T[t].want < 0) == (side < 0);
        if (there && !tried) { gaps++; printf("%s: Grenze nach %s ohne Gegenprobe\n", QNAME[k], side < 0 ? "unten" : "oben"); }
    }
    printf("Grenzen ohne Gegenprobe: %d\n", gaps); bad += gaps;
    if (n > 1) {        /* the same map turned and mirrored has to count as the same map */
        measure(pool[0], &A); memset(&B, 0, sizeof B); for (int i = 0; i < CELLS; i++) if (A.flat[i >> 3] >> (i & 7) & 1) { int j = i / AREA * AREA + s_turn[6][i % AREA]; B.flat[j >> 3] |= (uint8_t)(1 << (j & 7)); }
        int same = alike(&A, &B, 0, MH - 1); measure(pool[1], &B); int other = alike(&A, &B, 0, MH - 1);
        padto("Vielfalt", 28); padto("dieselbe Karte gedreht und gespiegelt", 44); printf("Soll bis 85     andere Karte %d ok, gedrehte %d %s\n", other, same, same > 85 && other <= 85 ? "ZU VIEL (bemerkt)" : "NICHT BEMERKT"); bad += !(same > 85 && other <= 85);
        /* one place that always looks the same although no pair is over the limit: half of the cells of all maps are those of the first one */
        static Meas V[6]; Div d; for (int q = 0; q < 6; q++) { V[q] = A; for (int i = 0; i < CELLS; i++) if ((A.flat[i >> 3] >> (i & 7) & 1) && (i * 7 + i / AREA) % 13 / 2 == q) V[q].flat[i >> 3] &= (uint8_t)~(1 << (i & 7)); }
        bool ok = diverse(V, 6, &d); padto("Vielfalt im Mittel", 28); padto("sechs Karten mit je zwei Dreizehnteln weniger", 48); printf("Soll unter 60, im Mittel %d, höchstes Paar %d %s\n", d.mean, d.most, !ok && d.mean >= 60 && d.over == 0 ? "ZU VIEL (bemerkt)" : "NICHT BEMERKT"); bad += ok || d.mean < 60 || d.over > 0;
        /* the robot of "viele" */
        char b[160]; memcpy(s_bad, pool[0], GEN_SIZE); g_genmap = s_bad; measure(s_bad, &B);
        for (int i = 0; i < CELLS; i++) if (R[i] && kb[i] < 0) w32_(s_bad + 28478 + i * 4, (c1[i] & ~(uint32_t)M_BLOCK) | C_BLOCK | C_OPAQUE);
        bool loads = world_load(&w, GEN_MAP), walks = loads && world_walktest(&w, b, sizeof b); padto("Laufroboter (viele)", 28); padto("alles begehbare zugemauert", 48); printf("%s\n", !walks ? "FEHL (bemerkt)" : "NICHT BEMERKT"); bad += walks;
    }
    printf("%d von %d Prüfungen haben nicht angeschlagen\n", bad, (int)(sizeof T / sizeof *T) + (n > 1) * 3);
    return bad;
}

int main(int ac, char **av)
{
    if (ac < 3 || !data_init(av[1])) { puts(ac < 3 ? "gentest <daten> codes|viele|datei|zeig|mach" : g_err); return 1; }
    w.follow = true; w.monmode = MON_PEACE;
    if (!strcmp(av[2], "codes")) return codes() != 0;
    if (!strcmp(av[2], "mach") && ac > 4) {                    /* gentest <daten> mach 2,1,1,1,0,1,1,1 <seed>: the code of these settings */
        GenSet s = { 0 }; int v[GEN_SLIDERS] = { 0 }; char c[GEN_CODE];
        if (sscanf(av[3], "%d,%d,%d,%d,%d,%d,%d,%d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) != GEN_SLIDERS) { puts("8 Werte, mit Komma getrennt"); return 1; }
        for (int k = 0; k < GEN_SLIDERS; k++) s.v[k] = (uint8_t)v[k];
        s.seed = (uint32_t)strtoul(av[4], NULL, 10) % GEN_SEEDS; gen_encode(&s, c); puts(c); return 0;
    }
    if ((!strcmp(av[2], "datei") && ac > 4) || (!strcmp(av[2], "zeig") && ac > 3)) {
        GenSet s;
        if (!gen_decode(av[3], &s)) { printf("%s: kein gueltiger Code\n", av[3]); return 1; }
        if (!gen_build(&s)) { printf("%s: %s\n", av[3], g_err); return 1; }
        info(av[3]);
        if (!strcmp(av[2], "datei")) { FILE *f = fopen(av[4], "wb"); if (!f || fwrite(g_genmap, 1, GEN_SIZE, f) != GEN_SIZE) { puts("nicht geschrieben"); return 1; } fclose(f); }
        return 0;
    }
    if (!strcmp(av[2], "viele") && ac > 3) {
        int n = atoi(av[3]), from = ac > 4 ? atoi(av[4]) : 0, bad = 0, tries = 0, most = 0;
        FILE *list = ac > 5 ? fopen(av[5], "wb") : NULL;
        long eggs = 0, items = 0, locks = 0, stairs = 0;
        for (int i = from; i < from + n; i++) {
            GenSet s; char code[GEN_CODE], b[160];
            gen_sample(i, &s); gen_encode(&s, code);
            if (!gen_build(&s)) { printf("%s (%d): nicht gebaut: %s\n", code, i, g_err); bad++; continue; }
            tries += g_geninfo.tries; if (g_geninfo.tries > most) most = g_geninfo.tries;
            eggs += g_geninfo.eggs; items += g_geninfo.items; locks += g_geninfo.locks; stairs += g_geninfo.stairs;
            if (list) fprintf(list, "%s %08x\n", code, (unsigned)g_geninfo.sum);
            if (!world_load(&w, GEN_MAP)) { printf("%s: laedt nicht: %s\n", code, g_err); bad++; continue; }
            bool ok = world_walktest(&w, b, sizeof b);
            if (!ok || getenv("VIEL")) printf("%s %s %s\n", code, ok ? "ok  " : "FEHL", b);
            bad += !ok;
        }
        if (list) fclose(list);
        printf("Karten: %d, Fehler %d, Versuche im Mittel %.2f (hoechstens %d), je Karte %.1f Eier, %.1f Behaelter, %.2f Sperren, %.2f Treppen\n",
               n, bad, n ? (double)tries / n : 0, most, n ? (double)eggs / n : 0, n ? (double)items / n : 0, n ? (double)locks / n : 0, n ? (double)stairs / n : 0);
        return bad != 0;
    }
    turns(); s_tell = getenv("VIEL") != NULL;
    if (!strcmp(av[2], "orte")) {
        int one = ac > 3 && strcmp(av[3], "alle") ? atoi(av[3]) : -1, n = ac > 4 ? atoi(av[4]) : 40, bad = 0; bool csv = ac > 5 && !strcmp(av[5], "csv");
        FILE *f = csv ? ac > 6 ? fopen(av[6], "wb") : stdout : NULL;
        if (one > 14 || n < 1) { puts("Ort 0 bis 14 oder alle, Anzahl ab 1"); return 1; }
        if (f) { fputs("ort,code,umgebung,groesse,ebenen,ort3,wasser,monster,raetsel,ausruestung", f); for (int k = 0; k < QN; k++) fprintf(f, ",%s", QSHORT[k]); fputc('\n', f); }
        for (int p = 0; p < 15; p++) if (one < 0 || p == one) bad += place_test(p, n, f);
        if (f && f != stdout) fclose(f);
        printf("\nVerstöße gesamt: %d\n", bad);
        return bad != 0;
    }
    if (!strcmp(av[2], "ort") && ac > 3) { s_short = true; const int p = atoi(av[3]); if (p < 0 || p > 14) return 1; return place_test(p, ac > 4 ? atoi(av[4]) : 40, NULL) != 0; }
    if (!strcmp(av[2], "ortvon") && ac > 3) {                  /* number of the place, its name | the sliders in words */
        GenSet s; if (!gen_decode(av[3], &s)) { printf("%s: kein gueltiger Code\n", av[3]); return 1; }
        printf("%d\t%s |", s.v[GS_ENV] * 3 + s.v[GS_PLACE], gen_value(&s, GS_PLACE)); for (int k = 0; k < GEN_SLIDERS; k++) if (k != GS_PLACE) printf(" %s: %s%s", GEN_NAMES[k], gen_value(&s, k), k < GEN_SLIDERS - 1 ? "," : ""); putchar('\n'); return 0;
    }
    if (!strcmp(av[2], "felder") && ac > 3) {                  /* 1 = can be reached once everything is open, for tools/kartenbogen.py */
        const uint8_t *m = mapfile(av[3]); static Meas M; if (!m) { printf("%s: nicht gelesen\n", av[3]); return 1; }
        measure(m, &M); for (int z = 0; z < MH; z++) { printf("%d ", z); for (int a = 0; a < AREA; a++) putchar(R[z * AREA + a] ? '1' : '0'); putchar('\n'); }
        return 0;
    }
    if (!strcmp(av[2], "liste") && ac > 4) { const int p = atoi(av[3]); for (int i = 0, a = ac > 5 ? atoi(av[5]) : 0; i < atoi(av[4]); i++) { GenSet s; char c[GEN_CODE]; place_sample(p, a + i, &s); gen_encode(&s, c); puts(c); } return 0; }
    if (!strcmp(av[2], "folge") && ac > 4) {
        GenSet s; char c[GEN_CODE]; if (!gen_decode(av[3], &s)) { printf("%s: kein gueltiger Code\n", av[3]); return 1; }
        const uint32_t first = s.seed + (uint32_t)(ac > 5 ? atoi(av[5]) : 0); for (int i = 0; i < atoi(av[4]); i++) { s.seed = (first + (uint32_t)i) % GEN_SEEDS; gen_encode(&s, c); puts(c); } return 0;
    }
    if (!strcmp(av[2], "mass") && ac > 3) {
        const int *l; int nl = data_maps(&l); static Meas M; char num[8]; const bool all = !strcmp(av[3], "orig");
        padto("Karte", 13); for (int k = 0; k < QN; k++) if (k != Q_TRIES && k != Q_TIME) { for (int c = cols(QSHORT[k]); c < 6; c++) putchar(' '); fputs(QSHORT[k], stdout); } putchar('\n');
        for (int i = all ? 0 : 3; i < (all ? nl : ac); i++) {
            const char *name = av[all ? 3 : i]; if (all) { snprintf(num, sizeof num, "%d", l[i]); name = num; }
            const uint8_t *m = mapfile(name); if (!m) { printf("%s: nicht gelesen\n", name); continue; }
            measure(m, &M); padto(strlen(name) > 12 ? name + strlen(name) - 12 : name, 13);
            for (int k = 0; k < QN; k++) if (k != Q_TRIES && k != Q_TIME) printf("%6d", M.q[k]); putchar('\n');
        }
        return 0;
    }
    if (!strcmp(av[2], "kaputt")) return broken(ac - 3, av + 3) != 0;
    puts("gentest <daten> codes | orte [ort | alle] [n] [csv [datei]] | ort <ort> [n] | liste <ort> <n> [ab] | folge <code> <n> [ab] | mass <karte> ... | kaputt | viele <n> [ab] [liste] | datei <code> <x.map> | zeig <code>");
    return 1;
}
