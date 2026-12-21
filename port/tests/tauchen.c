/* Do companions drown? The leader stands still at the bottom of deep water on every map, in the open and under ceilings, for 150 seconds; the others breathe and follow. Must end with 0 "ertrunken".
 * gcc -O2 -std=gnu11 -w -Isrc tests/tauchen.c src/{data,text,world,monster,orders,gear,block,items,sound}.c -l:libz.a -lm -o build-win/tauchen.exe; tauchen.exe <daten> [karte 0|1 = einen Fall verfolgen]
 * Not with MON_PEACE: there nobody is hurt, not even by drowning. */
#include "hg.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#define EDGE(c) (((c) & 0x42) == 0x40)
static World w;
static uint32_t at(int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= MW || y >= MW || z >= MH ? 0x40 : w.L.c[z * AREA + y * MW + x]; }
static bool wet(uint32_t c) { return !EDGE(c) && (c & C_WATER); }
int main(int ac, char **av)
{
    (void)ac; if (!data_init(av[1])) return 1; snd_init(NULL); const int *l; int n = data_maps(&l), secs = 150; const int H[4] = { 1, 4, 7, 5 }; memcpy(g_team, H, sizeof H); int tot[2][5] = { { 0 } };
    for (int m = 0; m < n; m++) for (int roof = 0; roof < 2; roof++) {
        if (!world_load(&w, l[m])) continue;
        int cand[200], nc = 0;                 /* tiefes Feld mit Boden, auf dem man steht; roof: kein Weg senkrecht an die Luft */
        for (int i = 0; i < CELLS && nc < 200; i++) { const uint32_t c = w.L.c[i]; if (!wet(c) || WATERT(c) < 3 || (c & C_BLOCK) || !((c & C_FLOOR) || (i >= AREA && (w.L.c[i - AREA] & C_BLOCK)))) continue;
            int z = i / AREA + 1, x = i % AREA % MW, y = i % AREA / MW; while (z < MH && wet(at(x, y, z)) && WATERT(at(x, y, z)) == 3) z++; const bool covered = (at(x, y, z) & C_BLOCK) || EDGE(at(x, y, z)) || (!wet(at(x, y, z)) && z == i / AREA + 1 && (at(x, y, z) & C_FLOOR)); if (covered == (roof == 1)) cand[nc++] = i; }
        for (int k = 0; k < 2 && k < nc; k++) {
            const int cell = cand[(k * 2 + 1) * nc / 4 < nc ? (k * 2 + 1) * nc / 4 : 0]; if (!world_load(&w, l[m])) break; w.nmon = 0; memset(w.mon, 0, sizeof w.mon); w.monmode = MON_ORIG; for (int i = 0; i < CELLS; i++) if ((w.L.c[i] & C_AUX) && AUXT(w.L.c[i]) < 2) w.L.c[i] &= ~C_AUX;
            Char *c = &w.ch[0]; c->x = cell % AREA % MW + .5f; c->y = cell % AREA / MW + .5f; c->z = cell / AREA; c->fallz = c->z; w.active = 0; w.ntrail = 0; for (int i = 1; i < 4; i++) { g_leads[i] = 0; order_set(&w, i, O_FOLLOW, 0, -1); }
            bool hum[4] = { true }; Input in[4]; float under[4] = { 0 }, worst[4] = { 0 }; int came = 0, dead = 0, start[4]; for (int i = 0; i < 4; i++) start[i] = w.ch[i].fitness;
            for (int s = 0; s < secs * 60; s++) { memset(in, 0, sizeof in); w.ch[0].aqua = 97; w.ch[0].aquat = 99; w.ch[0].fitness = 60000; world_step(&w, in, hum, 1 / 60.f); if (ac > 2 && l[m] == atoi(av[2]) && k == 0 && roof == atoi(av[3]) && s % 600 == 0) for (int i = 1; i < 4; i++) printf("   %3d s %-9s race %d %.1f %.1f %.2f unter %d Luft %.0f/%d Kraft %d Befehl %d\n", s / 60, w.ch[i].name, w.ch[i].race, w.ch[i].x, w.ch[i].y, w.ch[i].z, w.ch[i].underwater, w.ch[i].air, item_breath(&w.ch[i]), w.ch[i].fitness, w.ch[i].order); for (int i = 1; i < 4; i++) { under[i] = w.ch[i].underwater ? under[i] + 1 / 60.f : 0; worst[i] = fmaxf(worst[i], under[i]); } }
            float mx = 0; int lost = 0, over = 0; for (int i = 1; i < 4; i++) { came += hypotf(w.ch[i].x - c->x, w.ch[i].y - c->y) < 3 && fabsf(w.ch[i].z - c->z) < 2.5f; dead += w.ch[i].dead; mx = fmaxf(mx, worst[i]); over += worst[i] > item_breath(&w.ch[i]) + 1; lost += !w.ch[i].dead && w.ch[i].fitness < start[i] - 3000; }
            printf("Karte %2d Feld %2d,%2d,%2d %-18s da %d, ertrunken %d, verletzt %d, laengster Tauchgang %.0f s, zu lang %d, Luft %d %d %d\n", l[m], cell % AREA % MW, cell % AREA / MW, cell / AREA, roof ? "unter einer Decke" : "offenes Wasser", came, dead, lost, mx, over, item_breath(&w.ch[1]), item_breath(&w.ch[2]), item_breath(&w.ch[3])); fflush(stdout);
            tot[roof][0] += 3; tot[roof][1] += came; tot[roof][2] += dead; tot[roof][3] += lost;
        }
    }
    for (int r = 0; r < 2; r++) printf("== %s: %d Mitstreiter, %d beim Anfuehrer, %d ertrunken, %d verletzt\n", r ? "unter einer Decke" : "offenes Wasser", tot[r][0], tot[r][1], tot[r][2], tot[r][3]);
    return 0;
}
