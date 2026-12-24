/* shared between world.c and monster.c */
#ifndef HG_WORLD_H
#define HG_WORLD_H
#include "hg.h"
extern const int DX[4], DY[4];
static inline uint32_t cellat(const World *w, int x, int y, int z) { return in3(x, y, z) ? w->L.c[idx3(x, y, z)] : C_OPAQUE; }
static inline int blk(uint32_t c) { return c & C_BLOCK ? (int)BLK(c) : B_NONE; }
static inline bool carries(int b) { return b <= 3 || b == B_REPEL || b == B_PIPE || b == 20 || b == 21; }      /* blocks one can stand on, as in the original: doors, force fields and exits, too */
static inline bool border(uint32_t c) { return (c & (C_OPAQUE | C_BLOCK)) == C_OPAQUE; }       /* invisible edge of the map */
static inline void setc(World *w, int i, uint32_t v) { if (w->L.c[i] != v) { w->L.c[i] = v; w->dirty = true; } }
static inline int be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
Door *door_at(World *w, int cell);
void blood(World *w, float x, float y, float z, int n, int c0, int c1);
bool ray_free(const World *w, float x0, float y0, float z0, float x1, float y1, float z1);
bool shot_free(const World *w, float x0, float y0, float z0, float x1, float y1, float z1);
void hatch(World *w, int cell);
uint32_t cell_look(World *w, const Monster *self, int x, int y, int z);       /* a cell the way the original stores it, creatures included */
extern int g_strict;
void floor_switch(World *w, int cell, bool in);                 /* something heavy comes or goes */
bool blocked(World *w, float x, float y, float z, int *hit);
float waterz(const World *w, float x, float y, float z);
void walk(World *w, Char *c, float wx, float wy, bool jump, float dt);
void companion(World *w, int i, float dt);                  /* orders.c */
extern int g_nolift;
#endif
