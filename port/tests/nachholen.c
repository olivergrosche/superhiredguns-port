/* The team is cut off (a block in the way, a door that has shut) and is fetched after the leader: does everybody get a place of his own, and are they really with the leader then?
 * gcc -O2 -std=gnu11 -w -Isrc tests/nachholen.c src/{data,text,world,monster,orders,gear,block,items,sound}.c -l:libz.a -lm -o build-win/nachholen.exe; nachholen.exe <daten>    Must end with 0 "aufeinander". */
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static World w; static int cells[CELLS]; static bool can[CELLS];
int main(int ac, char **av)
{
    (void)ac; if (!data_init(av[1])) return 1; snd_init(NULL); const int *l; int n = data_maps(&l), runs = 0, there = 0, same = 0, always = 0, wall = 0;
    for (int m = 0; m < n; m++) for (int k = 0; k < 6; k++) {
        if (!world_load(&w, l[m])) break;
        w.nmon = 0; memset(w.mon, 0, sizeof w.mon); w.monmode = MON_PEACE; for (int i = 0; i < CELLS; i++) if ((w.L.c[i] & C_AUX) && AUXT(w.L.c[i]) < 2) w.L.c[i] &= ~C_AUX;
        const int r = order_reach(&w, 1, cells, CELLS, 900); memset(can, 0, sizeof can); for (int i = 0; i < r; i++) can[cells[i]] = true;
        int at = -1, seen = 0; for (int i = AREA; i < CELLS; i++) { const int j = (i * 7919 + k * 4001 + m * 131) % CELLS; int h; if (j < AREA || can[j] || !(w.L.c[j] & C_FLOOR) || (w.L.c[j] & (C_BLOCK | C_WATER | C_AUX)) || FLOORT(w.L.c[j])) continue; if (blocked(&w, j % AREA % MW + .5f, j % AREA / MW + .5f, j / AREA, &h)) continue; if (seen++ < 1) at = j; }
        if (at < 0) continue;
        Char *c = &w.ch[0]; c->x = at % AREA % MW + .5f; c->y = at % AREA / MW + .5f; c->z = c->fallz = at / AREA; w.active = 0; w.ntrail = 0; for (int i = 1; i < 4; i++) { g_leads[i] = 0; order_set(&w, i, O_FOLLOW, 0, -1); }
        bool hum[4] = { true }; float worst = 0, t = 0; Input in[4]; runs++;
        for (int s = 0; s < 14 * 60; s++) {
            memset(in, 0, sizeof in); in[0].my = s < 240 ? .5f : 0; in[0].lookx = s < 240 && s % 40 < 8 ? .12f : 0; world_step(&w, in, hum, 1 / 60.f);
            bool on = false; for (int a = 1; a < 4; a++) for (int b = 1; b < a; b++) on |= hypotf(w.ch[a].x - w.ch[b].x, w.ch[a].y - w.ch[b].y) < .12f && fabsf(w.ch[a].z - w.ch[b].z) < .3f;
            t = on ? t + 1 / 60.f : 0; worst = fmaxf(worst, t);
        }
        for (int i = 1; i < 4; i++) { int h; there += hypotf(w.ch[i].x - c->x, w.ch[i].y - c->y) < 6 && fabsf(w.ch[i].z - c->z) < 1.5f; wall += blocked(&w, w.ch[i].x, w.ch[i].y, w.ch[i].z, &h); }
        same += worst > .5f; always += t > .5f;
        if (worst > .5f && same < 8) printf("Karte %d Feld %d,%d,%d: %.1f s aufeinander\n", l[m], at % AREA % MW, at % AREA / MW, at / AREA, worst);
    }
    printf("%d Faelle: %d von %d nachgekommen, %d-mal laenger als 0,5 s aufeinander (%d-mal bis zum Schluss), %d in der Wand\n", runs, there, runs * 3, same, always, wall); return 0;
}
