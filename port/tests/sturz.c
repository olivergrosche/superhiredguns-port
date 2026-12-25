/* What does a fall cost? All twelve characters walk over an edge that is one to eight blocks high, with every setting of "Schaden bei Stürzen", on dry ground and into water.
 * gcc -O2 -std=gnu11 -w -Isrc tests/sturz.c src/{data,text,world,gen,monster,orders,gear,block,items,sound}.c -l:libz.a -lm -o build-win/sturz.exe; sturz.exe <daten>    Must end with 0 errors. */
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static World w; static int bad;
enum { DRY = -1 };
/* loss in per cent of full health, 100 = dead */
static float fall(int who, int blocks, int water, int mode, int mon, int shield)
{
    g_team[0] = who; for (int i = 1; i < 4; i++) g_team[i] = (who + i) % 12;
    if (!world_load(&w, 1)) return -1;
    w.nmon = 0; memset(w.mon, 0, sizeof w.mon); w.monmode = mon; g_softfall = mode;
    for (int z = 0; z < MH; z++) for (int y = 5; y < 16; y++) for (int x = 5; x < 16; x++) {        /* a room full of air with a ledge in the west */
        uint32_t c = z == 1 || (z == 1 + blocks && x < 10) ? C_FLOOR : 0;
        if (water != DRY && z == 1 && x >= 10) c |= C_WATER | (uint32_t)water << 17;
        w.L.c[z * AREA + y * MW + x] = c; w.L.c2[z * AREA + y * MW + x] = w.L.c3[z * AREA + y * MW + x] = 0;
    }
    Char *c = &w.ch[0]; c->x = 8.5f; c->y = 10.5f; c->z = c->fallz = 1 + blocks; c->ground = true; c->vx = c->vy = c->vz = 0; c->fitness = 65535; c->dead = false; c->shield = shield; c->lastcell = -1;
    for (int s = 0; s < 60 * 6 && !c->dead; s++) walk(&w, c, c->x < 12 ? 2.5f : 0, 0, false, 1 / 60.f);
    if (!c->dead && c->z > 1.5f) { printf("FEHLER: Figur %d kommt nicht unten an (%.2f)\n", who, c->z); bad++; }
    return c->dead ? 100 : (65535 - c->fitness) / 655.35f;
}
static void want(const char *what, float got, float lo, float hi) { if (got < lo || got > hi) { bad++; printf("FEHLER: %s: %.1f %%, erwartet %.0f bis %.0f\n", what, got, lo, hi); } }
int main(int ac, char **av)
{
    (void)ac; if (!data_init(av[1])) return 1; snd_init(NULL); char t[120];
    static const float M[9] = { 0, 0, 10, 25, 50, 100, 100, 100, 100 };                              /* modern */
    for (int mode = 0; mode < 3; mode++) {
        printf("Einstellung %d, trocken, Verlust in %% bei 1..8 Bloecken\n", mode);
        for (int k = 0; k < 12; k++) {
            printf("  Figur %2d:", k);
            for (int b = 1; b <= 8; b++) {
                const float p = fall(k, b, DRY, mode, MON_ORIG, 0); printf(" %5.1f", p); snprintf(t, sizeof t, "Einstellung %d, Figur %d, %d Bloecke", mode, k, b);
                if (mode == 0) want(t, p, b == 1 ? 9.7f : b == 2 ? 19 : b == 3 ? 39 : b == 4 ? 78 : 100, 100);     /* the original: never less than its formula without any luggage */
                if (mode == 1) want(t, p, M[b] - .5f, M[b] + .5f);
                if (mode == 2) want(t, p, 0, 0);
            }
            puts("");
        }
    }
    for (int b = 1; b <= 8; b++) {
        snprintf(t, sizeof t, "modern, flaches Wasser, %d Bloecke", b); want(t, fall(0, b, 0, 1, MON_ORIG, 0), b < 5 ? M[b] / 4 - .5f : b == 5 ? 24.5f : b == 6 ? 49.5f : 100, b < 5 ? M[b] / 4 + .5f : b == 5 ? 25.5f : b == 6 ? 50.5f : 100);
        for (int d = 1; d < 4; d++) { snprintf(t, sizeof t, "modern, tiefes Wasser %d, %d Bloecke", d, b); want(t, fall(0, b, d, 1, MON_ORIG, 0), 0, 0); }
        snprintf(t, sizeof t, "modern, Monster leicht, %d Bloecke", b); want(t, fall(0, b, DRY, 1, MON_EASY, 0), b < 5 ? M[b] / 4 - .5f : b == 5 ? 24.5f : b == 6 ? 49.5f : 100, b < 5 ? M[b] / 4 + .5f : b == 5 ? 25.5f : b == 6 ? 50.5f : 100);
        snprintf(t, sizeof t, "modern, Schutzschild, %d Bloecke", b); want(t, fall(0, b, DRY, 1, MON_ORIG, 87), b < 5 ? M[b] / 8 - .5f : 12, b < 5 ? M[b] / 8 + .5f : 100);
        snprintf(t, sizeof t, "modern, friedlich, %d Bloecke", b); want(t, fall(0, b, DRY, 1, MON_PEACE, 0), 0, 0);
        snprintf(t, sizeof t, "modern, CIM genau wie Clavius, %d Bloecke", b); want(t, fall(2, b, DRY, 1, MON_ORIG, 0) - fall(0, b, DRY, 1, MON_ORIG, 0) + 1, .8f, 1.2f);
    }
    printf("== %d Fehler\n", bad); return bad != 0;
}
