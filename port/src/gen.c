/* Map builder: a map in the format of the original from a short code (seed and eight sliders), like the track builder of Lotus III.
 * Integer arithmetic only and a random generator of its own (never the dice of the game), so that every machine builds the same map
 * from the same code. Everything that draws, moves, saves or goes over the network takes the map as if it came from Maps/NN.map.
 *
 * How a map comes about (docs/kartenorte.md): every map is one of 15 places, each with a building plan of its own in gen/<place>.c; the seed decides
 * what becomes of the plan. The places draw with the building kit gen/bau.c (its use: gen/bau.h), which afterwards puts in monsters and supplies by the
 * sliders and checks the whole map with the rules of movement of the game: solvable on dry feet, every seal needed, no traps. A map that fails is
 * built again with other dice from the same code (always the same ones), at last in the plainest form of the place.
 * The kit and the places are part of this file (#include), so nothing changes in the build scripts. -DGEN_NUR=tempel compiles one place only. */
#include "gen.h"
#include "hg.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

const int GEN_STEPS[GEN_SLIDERS] = { 5, 3, 3, 3, 3, 3, 3, 3 };
GenInfo g_geninfo;
GenSet g_genset;
const char *g_genwhy;                    /* why the last attempt failed, for the tests */
static uint8_t s_map[GEN_SIZE];

/* ---------------------------------------------------------------- the code: nine characters to the base 31 and a check character */
const char GEN_ABC[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";     /* no 0/O, 1/I/L */
#define ALPHA GEN_ABC
#define M44 ((1ull << 44) - 1)
static const uint64_t KMIX[3] = { 0x5DEECE66Dull, 0x4F6CDD1Dull | 1ull << 43, 0xB97F4A7C15ull };      /* odd, so they can be undone */
static uint64_t inverse(uint64_t k) { uint64_t x = k; for (int i = 0; i < 6; i++) x *= 2 - k * x; return x & M44; }
static uint64_t mix(uint64_t x, bool back)                      /* a mixing that can be undone, so that neighbouring settings look unlike: three rounds of shift and multiply */
{
    x ^= x >> 22;                                               /* undoes itself on 44 bits */
    for (int r = 0; r < 3; r++) { uint64_t k = KMIX[back ? 2 - r : r]; x = (x * (back ? inverse(k) : k)) & M44; x ^= x >> 22; }
    return x;
}
void gen_encode(const GenSet *s, char out[GEN_CODE])
{
    uint64_t x = (uint64_t)(s->v[GS_ENV] % 5) << 2;                 /* bits 0-1: version of the builder, 0 */
    for (int i = 1; i < GEN_SLIDERS; i++) x |= (uint64_t)(s->v[i] % 3) << (5 + (i - 1) * 2);
    x |= (uint64_t)(s->seed % GEN_SEEDS) << 19;
    x = mix(x, false);
    int d[10], sum = 0, k = 0;
    for (int i = 8; i >= 0; i--) { d[i] = (int)(x % 31); x /= 31; }
    for (int i = 0; i < 9; i++) sum += (i + 1) * d[i];
    d[9] = sum % 31;
    for (int i = 0; i < 10; i++) { if (i == 5) out[k++] = '-'; out[k++] = ALPHA[d[i]]; }
    out[k] = 0;
}
bool gen_decode(const char *t, GenSet *s)
{
    int d[10], n = 0, sum = 0;
    if (!t) return false;
    for (; *t; t++) {
        char c = *t;
        if (c == ' ' || c == '-') continue;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        const char *p = strchr(ALPHA, c);
        if (!p || n == 10) return false;
        d[n++] = (int)(p - ALPHA);
    }
    if (n != 10) return false;
    for (int i = 0; i < 9; i++) sum += (i + 1) * d[i];
    if (sum % 31 != d[9]) return false;
    uint64_t x = 0;
    for (int i = 0; i < 9; i++) x = x * 31 + (uint64_t)d[i];
    if (x > M44) return false;
    x = mix(x, true);
    if (x & 3) return false;                                        /* another version of the builder */
    GenSet r;
    r.v[GS_ENV] = (uint8_t)(x >> 2 & 7);
    if (r.v[GS_ENV] > 4) return false;
    for (int i = 1; i < GEN_SLIDERS; i++) { r.v[i] = (uint8_t)(x >> (5 + (i - 1) * 2) & 3); if (r.v[i] > 2) return false; }
    r.seed = (uint32_t)(x >> 19) % GEN_SEEDS;
    *s = r;
    return true;
}
uint32_t gen_sum(const uint8_t *m) { uint32_t h = 2166136261u; for (int i = 0; i < GEN_SIZE; i++) h = (h ^ m[i]) * 16777619u; return h; }
void gen_forget(void) { g_genmap = NULL; }
void gen_sample(int i, GenSet *s)
{
    int k = (int)((unsigned)i * 7919u % 10935u);                       /* 5 * 3^7 positions; the first 10935 maps have every one once */
    s->v[GS_ENV] = (uint8_t)(k % 5); k /= 5;
    for (int j = 1; j < GEN_SLIDERS; j++) { s->v[j] = (uint8_t)(k % 3); k /= 3; }
    uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    s->seed = h % GEN_SEEDS;
}
const char *const GEN_NAMES[GEN_SLIDERS] = { "Umgebung", "Größe", "Ebenen", "Ort", "Wasser", "Monster", "Rätsel", "Ausrüstung" };
const char *const GEN_VALUES[GEN_SLIDERS][5] = {
    { "Wald", "Felsruinen", "Station", "Alien-Bau", "Raumhafen" }, { "klein", "mittel", "groß" }, { "wenige", "mittel", "viele" },
    { "", "", "" }, { "trocken", "flach", "tief" }, { "wenige", "normal", "Horden" },
    { "keine", "einige", "viele" }, { "knapp", "normal", "reichlich" } };
const char *const GEN_PLACES[5][3] = {
    { "Rangerposten", "Insel mit Hütte", "Wasserburg" }, { "Stufentempel", "Schlucht", "Felsbunker" }, { "Reaktor", "Festung", "Tiefbau" },
    { "Brutstätte", "Skelettschiff", "Knochengruft" }, { "Hafenhof", "Hangar", "Frachtlager" } };
static const char *const BRIEFS[5][3] = {                                              /* has to be true for every map of the place */
    { "Der Rangerposten im Wald meldet sich nicht mehr. Das Tor nach draußen ist zu. Sucht oben und unter der Erde, bis ihr es aufbekommt.",
      "Eine Hütte auf einer Insel. Der Weg zum Ausgang ist versperrt. Um ihn freizubekommen, müsst ihr in die Stollen darunter.",
      "Eine Holzburg mit tiefem Graben, und die Zugbrücke ist hochgezogen. Der Schalter dafür ist in den Stollen unter der Wiese." },
    { "Ein Tempel im Talkessel. Der Ausgang liegt in seinem Schrein und ist versiegelt. Die Siegel brecht ihr unten in den Krypten.",
      "Die Brücke über die Schlucht ist eingestürzt. Der Ausgang liegt auf der anderen Seite und wird bewacht.",
      "Ein Bunker hinter einer Felsspalte. Das Ausgangstor ist gleich neben dem Eingang, aber zu. Um es zu öffnen, müsst ihr tief in den Berg." },
    { "Der Reaktor läuft, aber niemand meldet sich. Der Weg zum Ausgang ist versperrt. Um ihn freizubekommen, müsst ihr nach unten.",
      "Ein Turm in einem ummauerten Hof, die Tore sind zu. Sucht unter dem Hof, auf den Mauern und im Turm, wie ihr sie aufbekommt.",
      "Unter dem Glasboden liegt der Tiefbau. Das Tor zum Ausgang ist versperrt. Um es zu öffnen, müsst ihr dort hinunter." },
    { "Der Bau lebt. Ihr seht den Ausgang, aber er ist versperrt. Was ihr zum Öffnen braucht, bewacht die Königin ganz unten im Schlund.",
      "Ein Skelettschiff im Fels, das Tor hinaus ist zu. Was ihr zum Öffnen braucht, liegt in seinem Herzen. Nehmt ihr es, bricht der Rumpf auf.",
      "Eine Totenstadt rund um ein Mausoleum. Darin ist der Ausgang, aber er ist verschlossen. Sucht unten in den Grüften, wie ihr ihn aufbekommt." },
    { "Der Hafenhof ist verlassen, der Weg zum Startfeld versperrt. Sucht am Hof und in den Decks darunter, wie ihr ihn freibekommt.",
      "Ein Raumhafen ohne Besatzung, der Ausgang ist zu. Sucht in den Hangars, im Turm und unter dem Feld, wie ihr ihn aufbekommt.",
      "Ein Frachtlager voller Kisten. Ihr seht den Ausgang, aber der Weg dorthin ist versperrt. Was ihr braucht, findet ihr irgendwo im Lager." } };
const char *gen_value(const GenSet *s, int i)
{
    if (i < 0 || i >= GEN_SLIDERS) return "";
    const int v = s->v[i] % GEN_STEPS[i];
    return i == GS_PLACE ? GEN_PLACES[s->v[GS_ENV] % 5][v] : GEN_VALUES[i][v];
}
const char *gen_brief(const GenSet *s) { return BRIEFS[s->v[GS_ENV] % 5][s->v[GS_PLACE] % 3]; }

/* ---------------------------------------------------------------- random numbers: splitmix64 */
typedef struct { uint64_t s; } Rng;
static uint32_t rnd(Rng *r)
{
    uint64_t z = (r->s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (uint32_t)((z ^ (z >> 31)) >> 32);
}
static int rn(Rng *r, int n) { return n > 1 ? (int)(((uint64_t)rnd(r) * (uint32_t)n) >> 32) : 0; }      /* 0 .. n-1 */

/* ---------------------------------------------------------------- what every setting brings along: walls, sky, signs and the pictures of the monsters */
static const int DONOR[5] = { 1, 12, 7, 9, 21 }, MDONOR[5] = { 1, 12, 7, 9, 7 };      /* forest, ruins of rock, station, alien building, spaceport */
static const uint8_t *s_donor[5], *s_mdonor[5];
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static const uint8_t *donor(int map)
{
    static uint8_t *cache[64];
    if (map < 1 || map >= 64) return NULL;
    if (!cache[map]) {
        char nm[32]; Blob b; snprintf(nm, sizeof nm, "Maps/%02d.map", map);
        if (!data_file(nm, &b)) return NULL;
        if (b.n != GEN_SIZE) { free(b.p); return NULL; }
        cache[map] = b.p;
    }
    return cache[map];
}

/* ---------------------------------------------------------------- the building kit and the places */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"          /* not every place needs every tool */
#include "gen/bau.c"
#define PLACES(P) P(ranger) P(insel) P(burg) P(tempel) P(schlucht) P(bunker) P(reaktor) P(festung) P(tiefbau) P(brut) P(schiff) P(gruft) P(hafen) P(hangar) P(fracht)
#ifdef GEN_NUR
#define STR_(x) #x
#define STR(x) STR_(x)
#define JOIN_(a, b) a##b
#define JOIN(a, b) JOIN_(a, b)
#include STR(gen/GEN_NUR.c)
static bool (*const PLACE[15])(void) = {                    /* only one place: it stands in for all */
#define ONE(p) JOIN(GEN_NUR, _build),
    PLACES(ONE)
};
#else
#include "gen/tempel.c"
#if __has_include("gen/ranger.c")
#include "gen/ranger.c"
#else
#define ranger_build tempel_build                           /* a place nobody has built yet is a temple in its own setting */
#endif
#if __has_include("gen/insel.c")
#include "gen/insel.c"
#else
#define insel_build tempel_build
#endif
#if __has_include("gen/burg.c")
#include "gen/burg.c"
#else
#define burg_build tempel_build
#endif
#if __has_include("gen/schlucht.c")
#include "gen/schlucht.c"
#else
#define schlucht_build tempel_build
#endif
#if __has_include("gen/bunker.c")
#include "gen/bunker.c"
#else
#define bunker_build tempel_build
#endif
#if __has_include("gen/reaktor.c")
#include "gen/reaktor.c"
#else
#define reaktor_build tempel_build
#endif
#if __has_include("gen/festung.c")
#include "gen/festung.c"
#else
#define festung_build tempel_build
#endif
#if __has_include("gen/tiefbau.c")
#include "gen/tiefbau.c"
#else
#define tiefbau_build tempel_build
#endif
#if __has_include("gen/brut.c")
#include "gen/brut.c"
#else
#define brut_build tempel_build
#endif
#if __has_include("gen/schiff.c")
#include "gen/schiff.c"
#else
#define schiff_build tempel_build
#endif
#if __has_include("gen/gruft.c")
#include "gen/gruft.c"
#else
#define gruft_build tempel_build
#endif
#if __has_include("gen/hafen.c")
#include "gen/hafen.c"
#else
#define hafen_build tempel_build
#endif
#if __has_include("gen/hangar.c")
#include "gen/hangar.c"
#else
#define hangar_build tempel_build
#endif
#if __has_include("gen/fracht.c")
#include "gen/fracht.c"
#else
#define fracht_build tempel_build
#endif
static bool (*const PLACE[15])(void) = {
#define ONE(p) p##_build,
    PLACES(ONE)
};
#endif
#pragma GCC diagnostic pop

/* ---------------------------------------------------------------- building one map */
enum { TRIES = 8, GATED = 6, PLAIN = 4 };                   /* attempts with other dice, the first ones have to keep to the figures of the plan as well; then the plain form of the place, where only the furnishing is still rolled */
static bool attempt_(int env, uint64_t key, int attempt)
{
    s_rng = (Rng){ key * 0x9E3779B97F4A7C15ull + (uint64_t)attempt * 0xD1B54A32D192ED03ull };
    memcpy(s_map, s_donor[env], GEN_SIZE);
    memset(s_map + 3512, 0, 300);                                       /* nobody remarks on places */
    memset(s_map + 10544, 0, 192);                                      /* no blocks to push */
    s_map[685] = 0;                                                     /* no time limit */
    s_map[530] = s_mdonor[env][530]; s_map[531] = s_mdonor[env][531];   /* the spaceport gets monsters of the station */
    memset(&g_geninfo, 0, sizeof g_geninfo);
    want.safe = attempt >= TRIES;
    s_turn = b_rn(4); s_mirror = b_rn(2) != 0;
    b_reset();
    const bool ok = PLACE[env * 3 + want.place]() && b_finish();
    if (!ok && getenv("GENWHY")) fprintf(stderr, "  Versuch %d: %s\n", attempt + 1, g_genwhy ? g_genwhy : "?");
    return ok;
}
bool gen_build(const GenSet *s0)
{
    GenSet s = *s0;
    s.v[GS_ENV] %= 5; for (int i = 1; i < GEN_SLIDERS; i++) s.v[i] %= 3; s.seed %= GEN_SEEDS;
    const int env = s.v[GS_ENV];
    if (!s_donor[env]) { s_donor[env] = donor(DONOR[env]); s_mdonor[env] = donor(MDONOR[env]); }
    if (!s_donor[env] || !s_mdonor[env] || !g_fast.p) { snprintf(g_err, sizeof g_err, "%s", tr("Zum Bauen fehlt eine Karte des Originalspiels")); return false; }
    g_genmap = NULL;
    want = (Want){ .env = env, .size = s.v[GS_SIZE], .levels = s.v[GS_LEVELS], .place = s.v[GS_PLACE], .water = s.v[GS_WATER], .monsters = s.v[GS_MONSTERS], .puzzles = s.v[GS_PUZZLES], .gear = s.v[GS_GEAR] };
    uint64_t key = (uint64_t)s.seed;
    for (int i = 0; i < GEN_SLIDERS; i++) key = key * 7 + s.v[i];
    const char *dump = getenv("GENDUMP");                               /* for authors: the first failed attempt as a map, not turned (tools/kartenplan.py) */
    int tries = 0, best = -1, off = 0; bool ok = false;
    s_gate = true;
    for (int a = 0; a < TRIES + PLAIN && !ok; a++) {
        if (a == GATED) {                                               /* none of them kept to all the figures: the one that came nearest */
            s_gate = false;
            if (best >= 0) { tries++; if ((ok = attempt_(env, key, best))) break; }
        }
        tries++; ok = attempt_(env, key, a);
        if (!ok && dump) { s_turn = 0; s_mirror = false; b_emit(); FILE *f = fopen(dump, "wb"); if (f) { fwrite(s_map, 1, GEN_SIZE, f); fclose(f); } return false; }
        if (!ok && s_misfit && (best < 0 || s_misfit < off)) { best = a; off = s_misfit; }
    }
    if (!ok) { snprintf(g_err, sizeof g_err, "%s", tr("Karte ließ sich nicht bauen")); return false; }
    b_emit();
    g_geninfo.tries = tries; g_geninfo.place = env * 3 + want.place;
    g_geninfo.sum = gen_sum(s_map);
    g_genmap = s_map; g_genset = s;
    return true;
}

bool gen_fine(const GenSet *s)
{
    for (int i = 0; i < GEN_SLIDERS; i++) if (s->v[i] >= GEN_STEPS[i]) return false;
    return s->seed < GEN_SEEDS;
}

/* ---------------------------------------------------------------- the map from above, for the page of the builder */
static uint32_t cellv(const uint8_t *m, int i) { return be32(m + 28478 + (size_t)i * 4); }
static int topof(const uint8_t *m, int x, int y)                /* the highest thing one sees from above in this column */
{
    if (x < 0 || y < 0 || x > 22 || y > 22) return 0;
    int z = MH - 1;
    for (; z > GROUND; z--) { const uint32_t c = cellv(m, idx3(x, y, z)); if ((c & (C_BLOCK | C_FLOOR | C_WATER)) && !((c & (C_BLOCK | C_OPAQUE)) == C_OPAQUE)) break; }
    return z;
}
void gen_preview(uint8_t out[23 * 23])                          /* the place from above, roofs and terraces and all: no keys, eggs or exit, finding them is the game */
{
    const uint8_t *m = g_genmap;
    memset(out, GP_NONE, 23 * 23);
    if (!m) return;
    for (int y = 0; y < 23; y++) for (int x = 0; x < 23; x++) {
        const int z = topof(m, x, y), i = idx3(x, y, z); const uint32_t c = cellv(m, i), u = cellv(m, i - AREA);
        const int b = c & C_BLOCK ? (int)BLK(c) : -1, a = c & C_AUX ? (int)AUXT(c) : -1;
        int k = GP_NONE;
        if ((c & (C_BLOCK | C_OPAQUE)) == C_OPAQUE) k = GP_NONE;
        else if (b == B_WALL) {                                         /* the top of a wall or of a terrace: its edge dark, the rest light, so that steps and buildings show */
            bool edge = false;
            for (int d = 0; d < 4; d++) edge |= topof(m, x + DX[d], y + DY[d]) < z;
            k = edge ? GP_WALL : GP_HIGH;
        } else if (b == B_DOOR || b == B_DOOR + 1) k = GP_DOOR;
        else if ((b >= 16 && b <= 19) || (a >= 8 && a <= 11)) k = GP_STAIR;
        else if (b == B_SCENERY || b == B_PIPE) k = GP_TREE;
        else if (c & C_WATER) k = z > GROUND ? GP_HIGHWATER : GP_WATER;
        else if (z > GROUND || (c & C_FLOOR) || b == B_EXIT) k = z > GROUND ? GP_HIGH : GP_FLOOR;
        else if (u & C_WATER) k = GP_WATER;
        else if (u & C_BLOCK) k = GP_FLOOR;
        out[y * 23 + x] = (uint8_t)k;
    }
    for (int i = 0; i < 4; i++) { const uint8_t *q = m + 542 + 128 + i * 3; if (q[0] < 23 && q[1] < 23) out[q[1] * 23 + q[0]] = GP_START; }
}
