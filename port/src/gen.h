/* Map builder: a map in the format of the original from a short code of ten characters (seed and eight sliders),
 * in the spirit of the track builder of Lotus III. See docs/randomizer.md (code, menu, network) and docs/kartenorte.md (how a map comes about). */
#ifndef HG_GEN_H
#define HG_GEN_H
#include <stdint.h>
#include <stdbool.h>

enum { GEN_MAP = 99, GEN_SIZE = 157738, GEN_SLIDERS = 8, GEN_CODE = 12, GEN_SEEDS = 1 << 25 };
enum { GS_ENV, GS_SIZE, GS_LEVELS, GS_PLACE, GS_WATER, GS_MONSTERS, GS_PUZZLES, GS_GEAR };
typedef struct { uint8_t v[GEN_SLIDERS]; uint32_t seed; } GenSet;                 /* v[GS_ENV] 0..4, the others 0..2; seed below GEN_SEEDS */
typedef struct { int leaves, locks, keys, buttons, doors, stairs, raised, eggs, items, tries, start[3], exit[3], place, beats; uint32_t sum; } GenInfo;      /* leaves: rooms, locks: those between the arrival and the exit, every one of them needed (treasure rooms and sleeping eggs do not count), raised: lifts, buttons: also floor switches; place: 0..14; beats: parts of the mission */

extern const int GEN_STEPS[GEN_SLIDERS];                /* positions of every slider: 5, then 3 */
extern GenInfo g_geninfo;                               /* about the map built last */
extern const char *g_genwhy;                            /* tests: why the last attempt failed */
void gen_encode(const GenSet *s, char out[GEN_CODE]);   /* "XXXXX-XXXXX" */
bool gen_decode(const char *text, GenSet *s);           /* false: not a code (typing error, other version of the builder) */
bool gen_build(const GenSet *s);                        /* needs data_init(); afterwards level_load(L, GEN_MAP) takes this map */
void gen_forget(void);                                  /* GEN_MAP is no longer there */
uint32_t gen_sum(const uint8_t *map);                   /* checksum of a map buffer */
void gen_sample(int i, GenSet *s);                      /* the i-th map of the tests: every position of the sliders in turn, seeds spread wide */
extern GenSet g_genset;                                 /* the settings of the map built last */
extern const char GEN_ABC[];                            /* the 31 letters of a code */
bool gen_fine(const GenSet *s);                         /* every slider and the seed in their range (things from the network) */
enum { GP_NONE, GP_WALL, GP_FLOOR, GP_HIGH, GP_WATER, GP_HIGHWATER, GP_DOOR, GP_STAIR, GP_TREE, GP_START };
void gen_preview(uint8_t out[23 * 23]);                 /* the map built last from above, one of GP_... per field */
extern const char *const GEN_NAMES[GEN_SLIDERS], *const GEN_VALUES[GEN_SLIDERS][5];       /* German, through tr(); GS_PLACE: use gen_value() */
extern const char *const GEN_PLACES[5][3];              /* the places of every setting: a map is always one of them */
const char *gen_value(const GenSet *s, int slider);     /* the position of a slider in words, German, through tr(); for GS_PLACE the name of the place */
const char *gen_brief(const GenSet *s);                 /* the mission text of the place, German, through tr() */
#endif
