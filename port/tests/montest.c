/* The original monster code in a 68000 emulator next to monster.c: same map, same monsters, same random number, four players standing around.
 * montest <daten> [map]      compares cell, direction, plan, health, flying fire, wounds and poison of the players after every move */
#include "../src/world.h"
#include "m68k.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { CODE = 0x10000, STOP = 0x7f000, STACK = 0x90000, A5 = 0x100000, CHIP = 0x200000, MEMSIZE = 0x400000, CELL = A5 + 0x973e, MON = A5 + 0x42e8, BALLS = A5 + 0x2ab8 };
static uint8_t mem[MEMSIZE], hpos;
extern uint16_t g_monrnd;
unsigned m68k_read_memory_8(unsigned a) { a &= 0xffffff; if ((a & 0xfffffe) == 0xdff006) return hpos++; return a < MEMSIZE ? mem[a] : 0; }
unsigned m68k_read_memory_16(unsigned a) { return m68k_read_memory_8(a) << 8 | m68k_read_memory_8(a + 1); }
unsigned m68k_read_memory_32(unsigned a) { return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2); }
void m68k_write_memory_8(unsigned a, unsigned v) { a &= 0xffffff; if (a < MEMSIZE) mem[a] = v; }
void m68k_write_memory_16(unsigned a, unsigned v) { m68k_write_memory_8(a, v >> 8); m68k_write_memory_8(a + 1, v & 255); }
void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xffff); }
#define W8 m68k_write_memory_8
#define W16 m68k_write_memory_16
#define W32 m68k_write_memory_32
#define R8 m68k_read_memory_8
#define R16 m68k_read_memory_16
#define R32 m68k_read_memory_32
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static bool call(uint32_t addr)
{
    unsigned sp = STACK - 4;
    W32(sp, STOP); W16(STOP, 0x60fe);
    m68k_set_reg(M68K_REG_SP, sp); m68k_set_reg(M68K_REG_PC, CODE + addr); m68k_set_reg(M68K_REG_A5, A5); m68k_set_reg(M68K_REG_A6, 0xdff000);
    for (int i = 0; i < 20000; i++) { m68k_execute(2000); if (m68k_get_reg(NULL, M68K_REG_PC) == STOP) return true; }
    printf("Original haengt bei %x in %x\n", m68k_get_reg(NULL, M68K_REG_PC) - CODE, addr);
    return false;
}
static World w;
static long s_moves, s_bites, s_shots;
static int diff(int map, int tick, const char *phase)
{
    int bad = 0, n = 0;
    for (int i = 0; i < MAXMON && !bad; i++) {
        uint32_t o = MON + i * 22;
        Monster *m = &w.mon[i];
        bool on = R32(o) != 0;
        if (on != (i < w.nmon && m->on)) { printf("Karte %d Zug %d %s: Monster %d lebt %d statt %d\n", map, tick, phase, i, m->on, on); return 1; }
        if (!on) continue;
        n++;
        int v[9] = { R8(o + 11), R8(o + 12), R8(o + 13), R8(o + 10), (int8_t)R8(o + 14), R8(o + 20), R16(o + 8), R8(o + 21), (R32(o + 4) - CELL) / 4 }, q[9] = { m->cx, m->cy, m->cz, m->dir, m->timer, m->index, (int)m->hp, m->stun, idx3(m->cx, m->cy, m->cz) };
        static const char *N[9] = { "x", "y", "Ebene", "Richtung", "Takt", "Plan", "Leben", "taumelt", "Feld" };
        for (int k = 0; k < 9; k++) if (v[k] != q[k]) { printf("Karte %d Zug %d %s: Monster %d (Art %d, bei %d,%d,%d) %s Original %d, wir %d\n", map, tick, phase, i, m->type, v[0], v[1], v[2], N[k], v[k], q[k]); bad = 1; break; }
    }
    for (int i = 0; i < MAXBALL && !bad; i++) {
        uint32_t o = BALLS + i * 16;
        Ball *b = &w.ball[i];
        if ((R16(o) != 0) != b->on) { printf("Karte %d Zug %d %s: Feuerball %d %d statt %d\n", map, tick, phase, i, b->on, R16(o) != 0); printf("   bei %d,%d,%d dir %d dens %d mode %d; Original %d dir %d dens %d\n", b->x, b->y, b->z, b->dir, b->dens, b->mode, R16(o) / 4, R8(o + 2), (int8_t)R8(o + 6)); return 1; }
        if (!b->on) continue;
        int v[4] = { R16(o) / 4, R8(o + 2), R8(o + 4), (int8_t)R8(o + 6) }, q[4] = { idx3(b->x, b->y, b->z), b->dir, b->count, b->dens };
        for (int k = 0; k < 4; k++) if (v[k] != q[k]) { printf("Karte %d Zug %d %s: Feuerball %d Wert %d Original %d, wir %d\n", map, tick, phase, i, k, v[k], q[k]); { int u = q[0] < v[0] ? q[0] : v[0], o2 = q[0] < v[0] ? v[0] : q[0]; printf("   dir %d, Felder %d: %x (wir %x, offen %d), %d: %x (wir %x, offen %d)\n", v[1], u, R32(CELL + u * 4), w.L.c[u], w.anim[u][0], o2, R32(CELL + o2 * 4), w.L.c[o2], w.anim[o2][0]); } bad = 1; break; }
    }
    for (int i = 0; i < 4 && !bad; i++) {
        int f = R16(A5 + 0x20d2 + i * 0x92 + 0x30), p = R16(A5 + i * 0x5e6 + 0x34);
        if (f != w.ch[i].fitness || p != w.ch[i].poison) { printf("Karte %d Zug %d %s: Spieler %d Leben Original %d, wir %d; Gift %d / %d\n", map, tick, phase, i, f, w.ch[i].fitness, p, w.ch[i].poison); bad = 1; }
        if (f != 65535) s_bites++;
        W16(A5 + 0x20d2 + i * 0x92 + 0x30, 65535); w.ch[i].fitness = 65535; W16(A5 + i * 0x5e6 + 0x64, 0); W16(A5 + i * 0x5e6 + 0x42, 0); W16(A5 + i * 0x5e6 + 0x4a, 0);
    }
    if (!bad && R16(A5 + 0x188c) != g_monrnd) { printf("Karte %d Zug %d %s: Zufallszahl %x statt %x\n", map, tick, phase, g_monrnd, R16(A5 + 0x188c)); bad = 1; }
    s_moves += n;
    return bad;
}
static int run(int map, int seed)
{
    char f[64]; Blob b;
    if (!world_load(&w, map)) return 1;
    w.fx = 0; w.monmode = MON_ORIG;
    memset(mem + A5, 0, 0x60000);
    snprintf(f, sizeof f, "Maps/%02d.map", map); if (!data_file(f, &b)) return 1;
    memcpy(mem + A5 + 0x2800, b.p, b.n); free(b.p);
    memcpy(mem + A5 + 0x379ee, g_fast.p, g_fast.n < 0x40000 ? g_fast.n : 0x40000);
    memset(mem + MON, 0, MAXMON * 22); memset(mem + BALLS, 0, 512);
    g_monrnd = 1 + seed * 7919; W16(A5 + 0x188c, g_monrnd);
    /* explosive things lying about are another story: take them away in both worlds */
    for (int i = 0; i < CELLS; i++) { uint32_t c = w.L.c[i]; const uint8_t *t = (c & C_AUX) && AUXT(c) >= 2 && AUXT(c) <= 6 ? item(w.L.c3[i] & 255) : NULL; if (t && t[254] == 13) { w.L.c3[i] &= ~255u; W32(CELL + 0x151d0 + i * 4, w.L.c3[i]); } }
    /* players: next to eggs */
    int eggs[600], ne = 0, np = 0;
    for (int i = 0; i < CELLS && ne < 600; i++) if ((w.L.c[i] & M_AUX) == C_AUX && !(w.L.c[i] & C_BLOCK)) eggs[ne++] = i;
    if (!ne || w.L.style == 4) return 0;
    srand(seed * 1000 + map);
    for (int tries = 0; np < 4 && tries < 20000; tries++) {
        int e = eggs[rand() % ne], x = e % AREA % MW + rand() % 9 - 4, y = e % AREA / MW + rand() % 9 - 4, z = e / AREA;
        if (!in3(x, y, z)) continue;
        uint32_t c = w.L.c[idx3(x, y, z)];
        if ((c & (C_BLOCK | C_OPAQUE | C_AUX)) || !((c & C_FLOOR) || blk(cellat(&w, x, y, z - 1)) <= 1)) continue;
        bool used = false; for (int k = 0; k < np; k++) if ((int)w.ch[k].x == x && (int)w.ch[k].y == y) used = true;
        if (used) continue;
        Char *p = &w.ch[np]; uint32_t o = A5 + np * 0x5e6, d = A5 + 0x20d2 + np * 0x92, at = CELL + idx3(x, y, z) * 4;
        p->x = x + .5f; p->y = y + .5f; p->z = z; p->physique = 900 + np * 311; p->fitness = 65535; p->poison = 0; p->sex = np & 1; p->dead = false;
        W8(o, x); W8(o + 1, y); W8(o + 4, z); W32(o + 0x16, at); W16(o + 0x24, np); W16(o + 0x26, np & 1); W8(o + 0x6e, 255);
        W16(d + 0x30, 65535); W16(d + 0x32, p->physique); W8(d + 0x2d, p->sex); W8(d + 0x2e, 0);
        W32(at, (R32(at) & 0xfe7e07ffu) | 2 | (uint32_t)(32 + np * 4) << 11 | (uint32_t)np << 23);
        np++;
    }
    if (np < 4) return 0;
    for (int i = 0; i < ne && w.nmon < 90; i++) {                           /* everything hatches at once */
        int e = eggs[i], x = e % AREA % MW, y = e % AREA / MW, z = e / AREA, type = w.L.c2[e] >> 12 & 255;
        uint32_t at = CELL + e * 4;
        if (R32(at) & 2) continue;
        m68k_set_reg(M68K_REG_D2, type << 12); m68k_set_reg(M68K_REG_D4, z); m68k_set_reg(M68K_REG_D5, x); m68k_set_reg(M68K_REG_D6, y); m68k_set_reg(M68K_REG_A0, at);
        if (!call(0xd6c6)) return 1;
        W32(at, R32(at) | 0x10000000);
        w.L.c[e] |= 1u << 28; mon_add(&w, type, e);
    }
    if (diff(map, -1, "Schluepfen")) return 1;
    for (int t = 0; t < 400; t++) {
        W16(CODE + 0x2d88, 11); if (!call(0xd798)) return 1;
        sentry_tick(&w); mon_tick(&w);
        if (diff(map, t, "denken")) return 1;
        W16(CODE + 0x2d82, 11); if (!call(0x1bb84)) return 1;
        ball_tick(&w);
        if (diff(map, t, "Feuer")) return 1;
        if (!(t % 2)) { if (!call(0xe142)) return 1; mon_fall(&w); if (diff(map, t, "fallen")) return 1; }
        if (t % 5 == 4) {                                                   /* a shot hits one of them */
            int k = rand() % w.nmon; uint32_t o = MON + k * 22, a = (1 + rand() % 12) * 5120;
            if (!R32(o)) continue;
            m68k_set_reg(M68K_REG_A0, o); m68k_set_reg(M68K_REG_A2, R32(o)); m68k_set_reg(M68K_REG_D0, a);
            if (!call(0xe02a)) return 1;
            mon_wound(&w, &w.mon[k], a, -1); s_shots++;
            if (diff(map, t, "Treffer")) return 1;
        }
    }
    /* what is left on the ground */
    for (int i = 0; i < CELLS; i++) if ((R32(CELL + i * 4) & 0xf0000020) != (w.L.c[i] & 0xf0000020)) { printf("Karte %d: Feld %d Objekt %x statt %x\n", map, i, w.L.c[i], R32(CELL + i * 4)); return 1; }
    return 0;
}
/* ---------------------------------------------------------------- mines, sentries, powers, wear and falls */
enum { SENT = A5 + 0x1bce, ITEM = A5 + 0x50d7a };
static long s_push[4], s_psi[29], s_mines, s_sents, s_shotn, s_wear, s_falls, s_bangs;
static uint32_t PL(int i) { return A5 + i * 0x5e6; }
static uint32_t PD(int i) { return A5 + 0x20d2 + i * 0x92; }
static void mark(int i, bool on)                                            /* a player as a block on the map of the original */
{
    uint32_t at = R32(PL(i) + 0x16), v = R32(at) & 0xf07e07fdu;
    W32(at, on ? v | 2 | (uint32_t)(32 + i * 4) << 11 | (uint32_t)i << 23 : v);
}
static void seat(int i, int x, int y, int z, int dir)
{
    Char *c = &w.ch[i]; uint32_t o = PL(i);
    if (R32(o + 0x16)) mark(i, false);
    W8(o, x); W8(o + 1, y); W8(o + 4, z); W8(o + 5, dir); W32(o + 0x16, CELL + idx3(x, y, z) * 4); mark(i, true);
    c->x = x + .5f; c->y = y + .5f; c->z = z; c->yaw = dir * 1.5707963f; c->pitch = 0; c->lastcell = idx3(x, y, z);
}
static void stuff(int i)                                                    /* fills bag and hand with anything */
{
    Char *c = &w.ch[i]; uint32_t o = PL(i);
    for (int k = -1; k < BAG; k++) {
        Slot s = { 0 };
        if (rand() % 3) { s.id = 1 + rand() % 114; s.ammo = 1 + rand() % 60; const uint8_t *t = item(s.id); int m = t[258]; s.dmg = m ? rand() % m : 0; }
        if (k < 0) c->hand = s; else c->bag[k] = s;
        uint32_t a = k < 0 ? o + 0x50a : o + 0x512 + k * 4;
        W8(a, s.id); W8(a + 1, s.dmg); W8(a + 2, s.ammo); W8(a + 3, 0);
    }
    c->bagpos = rand() % BAG; W16(o + 0x506, c->bagpos);
}
static bool s_twice; static long s_ticks;
static bool twice(void)                                                     /* two in one cell, e.g. hatched under somebody: there the map of the original no longer fits its own lists */
{
    for (int i = 0; i < w.nmon; i++) if (w.mon[i].on) { Monster *m = &w.mon[i]; if (mon_in(&w, m->cx, m->cy, m->cz) != m || player_in(&w, m->cx, m->cy, m->cz) >= 0 || sentry_in(&w, m->cx, m->cy, m->cz) || (w.L.c[idx3(m->cx, m->cy, m->cz)] & M_AUX) == C_AUX) return true; }
    for (int i = 0; i < MAXSENTRY; i++) if (w.sentry[i].on && (w.L.c[idx3(w.sentry[i].x, w.sentry[i].y, w.sentry[i].z)] & M_AUX) == C_AUX) return true;
    for (int i = 0; i < 4; i++) { Char *c = &w.ch[i]; if (player_in(&w, (int)c->x, (int)c->y, (int)(c->z + .3f)) != i || sentry_in(&w, (int)c->x, (int)c->y, (int)(c->z + .3f))) return true; }
    return false;
}
static int s_old[4][BAG + 1];
static int diff2(int map, int tick, const char *phase)
{
    if (s_twice || (s_twice = twice())) return 0;
    if (getenv("DBG")) { int x, y, z; if (sscanf(getenv("DBG"), "%d,%d,%d", &x, &y, &z) == 3) { Monster *m = mon_in(&w, x, y, z); Sentry *s = sentry_in(&w, x, y, z); for (int i = 0; i < MAXMON; i++) if (R32(MON + i * 22) && R32(MON + i * 22 + 4) == CELL + idx3(x, y, z) * 4) printf("    Original: Monster %d Leben %d\n", i, R16(MON + i * 22 + 8)); for (int i = 0; i < MAXBALL; i++) if (w.ball[i].on && abs(w.ball[i].x - x) + abs(w.ball[i].y - y) + abs(w.ball[i].z - z) < 2) printf("    Ball %d bei %d,%d,%d dir %d stark %d\n", i, w.ball[i].x, w.ball[i].y, w.ball[i].z, w.ball[i].dir, w.ball[i].dens); printf("  %d %-12s Feld %x wir %x  Monster %d Leben %d Geschuetz %d Leben %d\n", tick, phase, R32(CELL + idx3(x, y, z) * 4), cell_look(&w, NULL, x, y, z), m ? (int)(m - w.mon) : -1, m ? (int)m->hp : 0, s ? (int)(s - w.sentry) : -1, s ? s->hp : 0); } }
    for (int i = 0; i < MAXSENTRY; i++) {
        uint32_t o = SENT + i * 24; Sentry *s = &w.sentry[i];
        bool on = R32(o + 2) != 0;
        if (on != s->on) { printf("Karte %d Zug %d %s: Geschuetz %d steht %d statt %d\n", map, tick, phase, i, s->on, on); return 1; }
        if (!on) continue;
        int v[5] = { R32(o + 2) / 4, R8(o + 6), R16(o + 12), R16(o + 14), R16(o + 18) }, q[5] = { idx3(s->x, s->y, s->z), s->dir, s->arm, s->hp, s->turn };
        for (int k = 0; k < 5; k++) if (v[k] != q[k]) { printf("Karte %d Zug %d %s: Geschuetz %d Wert %d Original %d, wir %d\n", map, tick, phase, i, k, v[k], q[k]); printf("   bei %d,%d,%d Feld %x, hier Monster %d Spieler %d, Nachbarn", s->x, s->y, s->z, R32(CELL + idx3(s->x, s->y, s->z) * 4), mon_in(&w, s->x, s->y, s->z) != NULL, player_in(&w, s->x, s->y, s->z)); for (int j = 0; j < MAXBALL; j++) if (w.ball[j].on && abs(w.ball[j].x - s->x) + abs(w.ball[j].y - s->y) < 2 && w.ball[j].z == s->z) printf(" %d:%d,%d,%d d%d s%d", j, w.ball[j].x, w.ball[j].y, w.ball[j].z, w.ball[j].dir, w.ball[j].dens); printf("\n"); return 1; }
    }
    for (int i = 0; i < 4; i++) {
        Char *c = &w.ch[i]; uint32_t o = PL(i);
        for (int k = -1; k < BAG; k++) {
            Slot *s = k < 0 ? &c->hand : &c->bag[k]; uint32_t a = k < 0 ? o + 0x50a : o + 0x512 + k * 4;
            if (R8(a) != s->id || (s->id && (R8(a + 1) != s->dmg || R8(a + 2) != s->ammo))) { printf("Karte %d Zug %d %s: Spieler %d Ding %d Original %d/%d/%d, wir %d/%d/%d\n", map, tick, phase, i, k, R8(a), R8(a + 1), R8(a + 2), s->id, s->dmg, s->ammo); printf("   war Ding %d, bei %d,%d,%d dir %d, Schild %d / %d, Leben %d / %d, Feld %x\n", s_old[i][k + 1], (int)c->x, (int)c->y, (int)c->z, R8(o + 5), R16(o + 0x4f0), c->shield, R16(PD(i) + 0x30), c->fitness, R32(R32(o + 0x16))); return 1; }
            s_old[i][k + 1] = s->id;
        }
        int v[7] = { R16(PD(i) + 0x32), R16(PD(i) + 0x36), R16(o + 0x4f0), R16(o + 0x4f8), R16(o + 0x4f4) != 0, (R32(o + 0x16) - CELL) / 4, R16(o + 0x4e8) }, q[7] = { c->physique, c->experience, c->shield, c->aqua, c->feathert > 0, idx3((int)c->x, (int)c->y, (int)(c->z + .3f)), c->strong };
        for (int k = 0; k < 7; k++) if (v[k] != q[k]) { printf("Karte %d Zug %d %s: Spieler %d Wert %d Original %d, wir %d\n", map, tick, phase, i, k, v[k], q[k]); return 1; }
    }
    for (int i = 1; i < CELLS; i++) {                                        /* cell 0 gets what is meant for sentries that are gone */
        int x = i % AREA % MW, y = i % AREA / MW, z = i / AREA;
        uint32_t a = R32(CELL + i * 4), b = w.L.c[i], m = 0x001FFF6F;
        if (player_in(&w, x, y, z) >= 0 || mon_in(&w, x, y, z) || sentry_in(&w, x, y, z)) { m &= ~M_BLOCK; if (!(a & 2)) { printf("Karte %d Zug %d %s: Feld %d,%d,%d im Original leer\n", map, tick, phase, x, y, z); printf("   %x, Spieler %d Monster %d Geschuetz %d (%d)\n", a, player_in(&w, x, y, z), mon_in(&w, x, y, z) ? (int)(mon_in(&w, x, y, z) - w.mon) : -1, sentry_in(&w, x, y, z) ? (int)(sentry_in(&w, x, y, z) - w.sentry) : -1, sentry_in(&w, x, y, z) ? sentry_in(&w, x, y, z)->hp : 0); return 1; } }
        if (a & b & 32) m |= 0xF0000000u;
        if ((a ^ b) & m) { printf("Karte %d Zug %d %s: Feld %d,%d,%d Original %x, wir %x\n", map, tick, phase, x, y, z, a, b); return 1; }
        uint32_t a2 = R32(CELL + 0xa8e8 + i * 4), b2 = w.L.c2[i], a3 = R32(CELL + 0x151d0 + i * 4), b3 = w.L.c3[i];
        if ((a2 ^ b2) & 0xFC0) { printf("Karte %d Zug %d %s: Feld %d,%d,%d Lage 2 Original %x, wir %x\n", map, tick, phase, x, y, z, a2, b2); return 1; }
        if ((b & 32) && AUXT(b) >= 2 && AUXT(b) <= 6 && ((a3 ^ b3) & 0xFFFFFF)) { printf("Karte %d Zug %d %s: Feld %d,%d,%d Lage 3 Original %x, wir %x\n", map, tick, phase, x, y, z, a3, b3); return 1; }
    }
    return diff(map, tick, phase);
}
static bool freecell(int *x, int *y, int *z, bool ground)
{
    for (int n = 0; n < 4000; n++) {
        int i = rand() % CELLS; *x = i % AREA % MW; *y = i % AREA / MW; *z = i / AREA;
        uint32_t c = cell_look(&w, NULL, *x, *y, *z);
        if (*x < 1 || *y < 1 || *x > 21 || *y > 21 || *z < 1 || *z > 17 || (c & (2 | 0x40)) || (c & M_AUX) == C_AUX) continue;
        if (ground && !((c & 1) || (w.L.c[i - AREA] & 0x42) == 0x42)) continue;
        return true;
    }
    return false;
}
static int gear(int map, int seed)
{
    char f[64]; Blob b;
    if (!world_load(&w, map) || w.L.style == 4) return 0;
    w.fx = 0; w.monmode = MON_ORIG; g_strict = 1; g_lang = 0; s_twice = false;
    memset(mem + A5, 0, 0x60000);
    snprintf(f, sizeof f, "Maps/%02d.map", map); if (!data_file(f, &b)) return 1;
    memcpy(mem + A5 + 0x2800, b.p, b.n); free(b.p);
    memcpy(mem + A5 + 0x379ee, g_fast.p, g_fast.n < 0x40000 ? g_fast.n : 0x40000);
    memset(mem + MON, 0, MAXMON * 22); memset(mem + BALLS, 0, 512); memset(mem + SENT, 0, 16 * 24);
    W32(CODE + 0x11da, CHIP); W32(CODE + 0x26ae, 0);
    srand(seed * 977 + map);
    g_monrnd = 1 + rand(); W16(A5 + 0x188c, g_monrnd);
    for (int i = 0; i < 4; i++) {
        int x, y, z; Char *c = &w.ch[i];
        if (!freecell(&x, &y, &z, true)) return 0;
        c->physique = 1000 + i * 311; c->agility = 400 + i * 100; c->fitness = 65535; c->poison = 0; c->sex = i & 1; c->race = i == 3 ? 1 : 0; c->dead = false; c->experience = 0;
        W16(PL(i) + 0x24, i); W16(PL(i) + 0x26, i & 1); W8(PL(i) + 0x6e, 255); W16(PL(i) + 0x10, 6 + i);
        W16(PD(i) + 0x30, 65535); W16(PD(i) + 0x32, c->physique); W16(PD(i) + 0x34, c->agility); W8(PD(i) + 0x2d, c->sex); W8(PD(i) + 0x2e, c->race); W16(PD(i) + 0x36, 0);
        seat(i, x, y, z, rand() % 4); stuff(i);
    }
    int n = 0;
    for (int i = 0; i < CELLS && w.nmon < 60; i++) {                          /* eggs hatch */
        int x = i % AREA % MW, y = i % AREA / MW, z = i / AREA; uint32_t at = CELL + i * 4;
        if ((w.L.c[i] & M_AUX) != C_AUX || (R32(at) & 2) || rand() % 3) continue;
        int type = w.L.c2[i] >> 12 & 255;
        m68k_set_reg(M68K_REG_D2, type << 12); m68k_set_reg(M68K_REG_D4, z); m68k_set_reg(M68K_REG_D5, x); m68k_set_reg(M68K_REG_D6, y); m68k_set_reg(M68K_REG_A0, at);
        if (!call(0xd6c6)) return 1;
        W32(at, R32(at) | 0x10000000); w.L.c[i] |= 1u << 28; mon_add(&w, type, i);
    }
    for (int k = 0; k < 40; k++) {                                           /* armed mines, many next to monsters */
        int x, y, z; if (!freecell(&x, &y, &z, true)) break;
        if (k & 1 && w.nmon) { Monster *m = &w.mon[rand() % w.nmon]; x = m->cx + rand() % 3 - 1; y = m->cy + rand() % 3 - 1; z = m->cz; if (x < 1 || y < 1 || x > 21 || y > 21) continue; }
        int i = idx3(x, y, z), id = 112 + rand() % 2;
        if (w.L.c[i] & (C_AUX | C_BLOCK | C_OPAQUE)) continue;
        w.L.c[i] |= C_AUX | 5u << 28; w.L.c3[i] = (w.L.c3[i] & 0xFF000000u) | id; W32(CELL + i * 4, R32(CELL + i * 4) | C_AUX | 5u << 28); W32(CELL + 0x151d0 + i * 4, w.L.c3[i]);
    }
    for (int k = 0; k < 14; k++) {                                           /* sentries, many in front of monsters */
        int x, y, z, d = rand() % 4; if (!freecell(&x, &y, &z, true)) break;
        if (k & 1 && w.nmon) { Monster *m = &w.mon[rand() % w.nmon]; int r = 1 + rand() % 4; x = m->cx - DX[d] * r; y = m->cy - DY[d] * r; z = m->cz; if (x < 1 || y < 1 || x > 21 || y > 21) continue; }
        uint32_t c = cell_look(&w, NULL, x, y, z); int id = rand() & 1 ? 30 : 33, at = idx3(x, y, z);
        if ((c & 0x42) || (c & M_AUX) == C_AUX) continue;
        m68k_set_reg(M68K_REG_A0, PL(0)); m68k_set_reg(M68K_REG_A1, ITEM + (id - 1) * 286); m68k_set_reg(M68K_REG_A2, CELL + at * 4); m68k_set_reg(M68K_REG_D0, d); m68k_set_reg(M68K_REG_D1, id); m68k_set_reg(M68K_REG_D2, 0);
        if (!call(0x1c30a)) return 1;
        Sentry *s = sentry_add(&w, id, at, d, 0); s_sents++;
        if (s && rand() % 4) { s->arm = 10; W16(SENT + (s - w.sentry) * 24 + 12, 10); }
    }
    if (diff2(map, -1, "Aufstellen")) return 1;
    if (getenv("DBG")) for (int i = 0; i < MAXSENTRY; i++) if (w.sentry[i].on) printf("Geschuetz %d bei %d,%d,%d dir %d Feld %x unten %x Monster hier %d\n", i, w.sentry[i].x, w.sentry[i].y, w.sentry[i].z, w.sentry[i].dir, R32(CELL + idx3(w.sentry[i].x, w.sentry[i].y, w.sentry[i].z) * 4), R32(CELL + idx3(w.sentry[i].x, w.sentry[i].y, w.sentry[i].z - 1) * 4), mon_in(&w, w.sentry[i].x, w.sentry[i].y, w.sentry[i].z) != NULL);
    for (int t = 0; t < 240; t++) {
        if (s_twice) return 0;
        s_ticks++;
        W16(CODE + 0x2d88, 11); if (!call(0xd798)) return 1;
        for (int i = 0, k = 0; i < MAXBALL; i++) k += w.ball[i].on, n = k;
        sentry_tick(&w); mon_tick(&w);
        if (diff2(map, t, "denken")) return 1;
        W16(CODE + 0x2d82, 11); if (!call(0x1bb84)) return 1;
        ball_tick(&w);
        if (diff2(map, t, "Feuer")) return 1;
        for (int i = 0; i < MAXBALL; i++) if (w.ball[i].on && (w.ball[i].x < 1 || w.ball[i].y < 1 || w.ball[i].x > 21 || w.ball[i].y > 21)) { uint32_t at = CELL + idx3(w.ball[i].x, w.ball[i].y, w.ball[i].z) * 4; w.ball[i].on = false; W16(BALLS + i * 16, 0); W32(at, R32(at) & 0xff9fffef); }      /* beyond the edge the original goes on in the next row */
        if (!(t % 2)) { W32(A5 + 0x26ae, 0); if (!call(0x1ce86)) return 1; block_fall(&w); if (diff2(map, t, "Block faellt")) return 1; if (!call(0xe142)) return 1; mon_fall(&w); if (!call(0x1c430)) return 1; sentry_fall(&w); if (diff2(map, t, "fallen")) return 1; }
        int i = rand() % 4; Char *c = &w.ch[i]; uint32_t o = PL(i);
        if (t % 5 == 4) {                                                   /* a grenade goes off near somebody */
            int x, y, z, q = rand() % 4; bool ok = true;
            if (rand() & 1 && w.nmon) { Monster *m = &w.mon[rand() % w.nmon]; x = m->cx; y = m->cy; z = m->cz; ok = m->on; } else { x = (int)w.ch[q].x; y = (int)w.ch[q].y; z = (int)w.ch[q].z; }
            x += rand() % 3 - 1; y += rand() % 3 - 1; z += rand() % 3 - 1;
            if (ok && x > 1 && y > 1 && x < 21 && y < 21 && z > 1 && z < 18 && !(R32(CELL + idx3(x, y, z) * 4) & 0x42)) {
                uint32_t g = A5 + 0x190e, at = idx3(x, y, z) * 4; const uint8_t *e = item(27);
                memset(mem + g, 0, 32 * 0x16); W32(g, at); W8(g + 0x14, i);
                static const uint8_t TO[6] = { 0xe, 0xf, 0x10, 0x11, 0x12, 0x13 };
                for (int k = 0; k < 6; k++) W8(g + TO[k], e[274 + k]);
                if (!call(0x1c6f8)) return 1;
                blast(&w, x, y, z, i); s_bangs++;
                for (int k = 0; k < 4; k++) if ((R16(PD(k) + 0x8e) != 0) != w.ch[k].dead || (!w.ch[k].dead && (int)R16(PD(k) + 0x30) != w.ch[k].fitness)) { printf("Karte %d Zug %d Granate bei %d,%d,%d: Spieler %d Leben Original %d, wir %d\n", map, t, x, y, z, k, R16(PD(k) + 0x30), w.ch[k].fitness); return 1; }
                for (int k = 0; k < 4; k++) if (w.ch[k].dead || w.ch[k].fitness < 20000) { w.ch[k].dead = false; w.ch[k].fitness = 65535; W16(PD(k) + 0x30, 65535); W16(PD(k) + 0x8e, 0); W16(PL(k) + 0x62, 0); }
                if (diff2(map, t, "Granate")) return 1;
            }
        } else
        if (t % 3 == 2 && rand() % 4) {                                     /* somebody pushes or pulls a block */
            int k = rand() % MAXBLOCK, d = rand() % 4, cell = w.L.blocks[k].cell, from;
            if (cell) {
                int x = cell % AREA % MW - DX[d], y = cell % AREA / MW - DY[d], z = cell / AREA; from = in3(x, y, z) ? idx3(x, y, z) : 0;
                if (x > 1 && y > 1 && x < 21 && y < 21 && z > 1 && z < 18 && !(cell_look(&w, NULL, x, y, z) & 0x42) && (w.L.c[from] & M_AUX) != C_AUX && !mine_at(&w, from)) {
                    bool pull = rand() & 1; int off = DX[d] + DY[d] * MW;
                    seat(i, x, y, z, d);
                    m68k_set_reg(M68K_REG_A0, o); m68k_set_reg(M68K_REG_A2, CELL + from * 4); m68k_set_reg(M68K_REG_D0, (uint32_t)((pull ? -off : off) * 4));
                    uint32_t was = R32(o + 0x16);
                    static uint32_t armed[CELLS]; for (int q = 0; q < CELLS; q++) armed[q] = mine_at(&w, q);
                    if (!call(pull ? 0x1685e : 0x14bfe)) return 1;
                    int now = (R32(o + 0x16) - CELL) / 4;
                    if (now != from && armed[now]) return 0;                /* the fire does not see the player yet */
                    if (R32(o + 0x16) == was) mark(i, true);
                    else { W32(was, R32(was)); W8(o, now % AREA % MW); W8(o + 1, now % AREA / MW); W8(o + 4, now / AREA); mark(i, true); }
                    if (pull) { block_pull(&w, i); if (now != from) floor_switch(&w, now, true); } else { block_push(&w, i); if (now != from) { c->x += DX[d]; c->y += DY[d]; floor_switch(&w, from, false); floor_switch(&w, now, true); } }
                    c->lastcell = now; c->blockedt = 0; s_push[pull * 2 + (now != from)]++;
                    if (now != from) { w.L.c3[now] &= ~(1u << 29); uint32_t e = mine_blow(&w, now); if (e) player_hurt(&w, i, e); }
                    snprintf(f, sizeof f, pull ? "ziehen" : "schieben");
                    if (diff2(map, t, f)) return 1;
                }
            }
        } else if (t % 3 == 0) {                                                   /* somebody uses a power */
            int id = 82 + rand() % 29, x, y, z;
            if (id >= 101 && id <= 103) id = 98;
            if (rand() % 3 == 0) { if (freecell(&x, &y, &z, false)) seat(i, x, y, z, rand() % 4); } else seat(i, (int)c->x, (int)c->y, (int)c->z, rand() % 4);
            if ((id == 98 || id == 99) && rand() % 2) for (int q = 0; q < 400; q++) if (freecell(&x, &y, &z, false) && (w.L.c[idx3(x, y, z)] & 4)) { seat(i, x, y, z, rand() % 4); break; }
            if (id == 91) { int q = gear_front(c); if (q >= 0 && !(cell_look(&w, NULL, q % AREA % MW, q % AREA / MW, q / AREA) & 0x42)) { w.L.c[q] = (w.L.c[q] & ~M_BLOCK) | 0x2802; W32(CELL + q * 4, (R32(CELL + q * 4) & ~M_BLOCK) | 0x2802); } }
            if ((id == 95 || id == 96 || id == 110) && (c->x < 4 || c->y < 4 || c->x > 19 || c->y > 19 || c->z < 3 || c->z > 16)) id = 104;       /* not across the edge of the map */
            if (id == 110) while (1) { uint16_t v = (uint16_t)(g_monrnd * 77); v = v << 5 | v >> 11; int q = v % 28; if (q < 19 || q > 21) break; (void)mon_roll(47, 7); W16(A5 + 0x188c, g_monrnd); }
            c->hand = (Slot){ id, 0, 9, 0 }; W8(o + 0x50a, id); W8(o + 0x50b, 0); W8(o + 0x50c, 9);
            m68k_set_reg(M68K_REG_A0, o); m68k_set_reg(M68K_REG_A2, R32(o + 0x16));
            uint32_t was = R32(o + 0x16);
            static uint32_t armed[CELLS]; for (int k = 0; k < CELLS; k++) armed[k] = mine_at(&w, k);
            if (!call(0x15260)) return 1;
            if (R32(o + 0x16) != was && armed[(R32(o + 0x16) - CELL) / 4]) return 0;                /* landed on a mine: there the fire does not see it yet */
            if (R32(o + 0x16) != was && id == 105 && ball_in(&w, (R32(o + 0x16) - CELL) / 4 % AREA % MW, (R32(o + 0x16) - CELL) / 4 % AREA / MW, (R32(o + 0x16) - CELL) / 4 / AREA)) return 0;   /* two balls in a cell: the first to leave takes the mark of both with it */
            if (getenv("DBG")) printf("   Spieler %d Kraft %d von %d nach %d\n", i, id, (was - CELL) / 4, (R32(o + 0x16) - CELL) / 4);
            if (R32(o + 0x16) != was) { uint32_t now = R32(o + 0x16); int q = (now - CELL) / 4; W32(was, R32(was) & 0xf07e07fdu); W8(o, q % AREA % MW); W8(o + 1, q % AREA / MW); W8(o + 4, q / AREA); mark(i, true); }
            if (R32(o + 0x16) == was) mark(i, true);                        /* a teleport that fails takes the player off the map */
            if (psi_cast(&w, i, id)) c->hand.ammo--;
            if (R32(o + 0x16) != was) { w.L.c3[(R32(o + 0x16) - CELL) / 4] &= ~(1u << 29); uint32_t d = mine_blow(&w, (R32(o + 0x16) - CELL) / 4); if (d) player_hurt(&w, i, d); }
            s_psi[id - 82]++;
            snprintf(f, sizeof f, "Kraft %d", id);
            if (diff2(map, t, f)) return 1;
        } else if (t % 3 == 1) {                                            /* somebody steps on a mine, or the things get wet */
            int at = -1; for (int k = 0, s = rand() % CELLS; k < CELLS && at < 0; k++) { int q = (s + k) % CELLS; if (mine_at(&w, q) && !(cell_look(&w, NULL, q % AREA % MW, q % AREA / MW, q / AREA) & 2)) at = q; }
            if (at >= 0 && t % 2) {
                seat(i, at % AREA % MW, at % AREA / MW, at / AREA, rand() % 4);
                m68k_set_reg(M68K_REG_A0, o); if (!call(0x1cac6)) return 1;
                w.L.c3[at] &= ~(1u << 29);
                uint32_t d = mine_blow(&w, at); if (d) player_hurt(&w, i, d);
                s_mines++;
                if (diff2(map, t, "Mine")) return 1;
            } else {
                stuff(i); m68k_set_reg(M68K_REG_A0, o); m68k_set_reg(M68K_REG_D1, 15); if (!call(0x1467a)) return 1;
                gear_soak(&w, c); s_wear++;
                if (diff2(map, t, "Naesse")) return 1;
                if (c->aqua != 100 && (int)R32(o + 0x54) != (int)c->weight) { printf("Karte %d Zug %d: Gewicht Original %d, wir %d\n", map, t, R32(o + 0x54), c->weight); return 1; }
            }
        } else {                                                            /* somebody falls */
            int x, y, z, l = 0; bool ok = false;
            for (int q = 0; q < 300 && !ok; q++) if (freecell(&x, &y, &z, false)) {
                for (l = 0; l < 4 && z - l > 0 && !(cellat(&w, x, y, z - l) & 1) && !(cell_look(&w, NULL, x, y, z - l - 1) & 0x42); l++) ;
                uint32_t low = cell_look(&w, NULL, x, y, z - l), under = cellat(&w, x, y, z - l - 1);
                ok = l > 0 && l < 4 && (low & M_AUX) != C_AUX && ((low & 1) || (under & 0x42) == 0x42) && !(cell_look(&w, NULL, x, y, z - l - 1) & 2 & -(BLK(cell_look(&w, NULL, x, y, z - l - 1)) >= 4));
                for (int k = 0; k <= l; k++) if (mine_at(&w, idx3(x, y, z - k)) || (z - k > 1 && ((cellat(&w, x, y, z - k - 2) & 0x1f802) == 0x2002 || (cellat(&w, x, y, z - k - 1) & 0x1f802) == 0x3002)) || (cellat(&w, x, y, z - k) & M_FLOOR) == (C_FLOOR | 1u << 9) || (k < l && (cellat(&w, x, y, z - k) & 0x60004) >= 0x40004)) ok = false;
            }
            if (ok) {
                stuff(i); seat(i, x, y, z, rand() % 4); w.ch[i].fallz = z; items_weigh(c); m68k_set_reg(M68K_REG_A0, o); if (!call(0x1470e)) return 1;
                W32(o + 0x5c, 0); W16(o + 0x4e4, 0);
                for (int k = 0; k < l + 3; k++) { m68k_set_reg(M68K_REG_A0, o); m68k_set_reg(M68K_REG_A1, PD(i)); m68k_set_reg(M68K_REG_D1, 0xfffff7bc); if (!call(0x1cc76)) return 1; if (R32(o + 0x16) != CELL + idx3(x, y, z) * 4) { W32(CELL + idx3(x, y, z) * 4, R32(CELL + idx3(x, y, z) * 4) & ~(uint32_t)0); } }
                for (int k = 1; k <= l; k++) w.L.c3[idx3(x, y, z - k)] &= ~(1u << 29);
                c->z = z - l; c->lastcell = idx3(x, y, z - l);
                gear_fall(&w, i, l, cellat(&w, x, y, z - l)); mark(i, true);
                s_falls++;
                snprintf(f, sizeof f, "Sturz %d", l);
                if (diff2(map, t, f)) return 1;
            }
        }
        s_shotn += n;
        if (t % 40 == 39) for (int k = 0; k < 4; k++) {                      /* everything runs out */
            uint32_t q = PL(k);
            W16(q + 0x4e6, 0); W16(q + 0x4ea, 0); W16(q + 0x4ee, 0); W16(q + 0x4f2, 0); W16(q + 0x4f6, 0);
            m68k_set_reg(M68K_REG_A0, q); m68k_set_reg(M68K_REG_A1, PD(k)); if (!call(0x1b14c)) return 1;
            Char *e = &w.ch[k]; e->strongt = e->shieldt = e->aquat = e->soakt = 0; if (e->feathert > 0) e->feathert = .001f; gear_step(&w, k, .01f);
            if (diff2(map, t, "Ende")) return 1;
        }
    }
    return 0;
}
int main(int ac, char **av)
{
    Blob e;
    if (ac < 2 || !data_init(av[1]) || !data_file("Hired Guns", &e)) { puts(g_err); return 1; }
    uint32_t n = r32(e.p + 28) * 4, o = 32 + n + 4;
    memcpy(mem + CODE, e.p + 32, n);
    for (uint32_t k; (k = r32(e.p + o)) != 0;) { o += 8; while (k--) { uint32_t a = r32(e.p + o); o += 4; W32(CODE + a, r32(mem + CODE + a) + CODE); } }
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset(); m68k_set_reg(M68K_REG_SR, 0x2700);
    W32(CODE + 0x26a6, CHIP);
    const int *l; int maps = data_maps(&l), bad = 0, runs = 0;
    for (int i = 0; i < maps; i++) for (int s = 0; s < (ac > 3 ? 0 : 3); s++) { if (ac > 2 && atoi(av[2]) && atoi(av[2]) != l[i]) continue; runs++; bad += run(l[i], s); if (bad > 12) goto out; }
out:;
    int gr = 0, gb = 0;
    for (int i = 0; i < maps; i++) for (int s = 0; s < (ac > 3 ? atoi(av[3]) : 6); s++) { if (ac > 2 && atoi(av[2]) && atoi(av[2]) != l[i]) continue; gr++; gb += gear(l[i], s); if (gb > 8) break; }
    printf("Monster: %d Laeufe, %d verschieden; %ld Monsterzustaende, %ld Verletzungen von Spielern, %ld Treffer verglichen\n", runs, bad, s_moves, s_bites, s_shots);
    printf("Ausruestung: %d Laeufe, %d verschieden; %ld Zuege, %ld Geschuetze, %ld Minentritte, %ld Mal nass, %ld Stuerze, %ld Granaten, Feuerbaelle %ld, Kraefte", gr, gb, s_ticks, s_sents, s_mines, s_wear, s_falls, s_bangs, s_shotn);
    for (int i = 0; i < 29; i++) printf(" %ld", s_psi[i]); printf("\nBloecke: geschoben %ld (versperrt %ld), gezogen %ld (versperrt %ld)\n", s_push[1], s_push[0], s_push[3], s_push[2]);
    return bad + gb;
}
