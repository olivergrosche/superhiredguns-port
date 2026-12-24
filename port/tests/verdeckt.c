/* A companion and a monster that both stand still, somewhere near an edge: does the companion fire at monsters it cannot hit, and does it fire at those it can hit?
 * gcc -O2 -std=gnu11 -w -Isrc tests/verdeckt.c src/{data,text,world,gen,monster,orders,gear,block,items,sound}.c -l:libz.a -lm -o build-win/verdeckt.exe; verdeckt.exe <daten> [v]    Must end with 0 "nur Wand". */
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static World w;
static bool stand(int i) { int h; const uint32_t c = w.L.c[i]; return i % AREA && (c & C_FLOOR) && !FLOORT(c) && !(c & (C_BLOCK | C_WATER | C_AUX)) && !blocked(&w, i % AREA % MW + .5f, i % AREA / MW + .5f, i / AREA + .02f, &h); }
/* what stops a round on the straight line: -1 nothing, else the kind of cell; the same small steps as the round itself */
static int stops(const Char *c, float x, float y, float z)
{
    const float ez = c->z + EYEH, dx = x - c->x, dy = y - c->y, dz = z - ez, d = sqrtf(dx * dx + dy * dy + dz * dz);
    for (float t = .02f; t < d - .16f; t += .02f) { const float X = c->x + dx * t / d, Y = c->y + dy * t / d, Z = ez + dz * t / d; const uint32_t k = cellat(&w, (int)floorf(X), (int)floorf(Y), (int)floorf(Z));
        if (border(k) || solidpt(&w, X, Y, Z)) return blk(k); if (blk(k) == B_SCENERY && hypotf(X - floorf(X) - .5f, Y - floorf(Y) - .5f) < .09f) return B_SCENERY; }
    return -1;
}
int main(int ac, char **av)
{
    if (!data_init(av[1])) return 1; snd_init(NULL); srand(5); const int *l; const int n = data_maps(&l); int runs = 0, hidden = 0, wall = 0, open = 0, silent = 0, kind[100] = { 0 };
    for (int m = 0; m < n; m++) {
        if (!world_load(&w, l[m])) continue;
        w.fx = 0; w.active = 0; w.monmode = MON_ORIG; 
        for (int i = 0; i < CELLS; i++) if ((w.L.c[i] & C_AUX) && AUXT(w.L.c[i]) < 2) w.L.c[i] &= ~C_AUX;
        for (int k = 0, tries = 0; k < 60 && tries < 200000; tries++) {
            const int a = (rand() << 15 ^ rand()) % CELLS, b = a + rand() % 9 - 4 + (rand() % 9 - 4) * MW; if (a < 0 || b < 0 || b >= CELLS || a == b || a / AREA != b / AREA || abs(a % MW - b % MW) > 4 || !stand(a) || !stand(b)) continue;
            Char *c = &w.ch[1]; int h; const float x = a % AREA % MW + .5f + (rand() % 57 - 28) * .01f, y = a % AREA / MW + .5f + (rand() % 57 - 28) * .01f; if (blocked(&w, x, y, a / AREA + .02f, &h)) continue;
            for (int i = 0; i < 4; i++) if (i != 1) { w.ch[i].x = w.ch[i].y = .5f; w.ch[i].z = 0; w.ch[i].dead = true; }
            memset(w.mon, 0, sizeof w.mon); w.nmon = 0; Monster *q = mon_add(&w, rand() & 1 ? 36 : 14, b); if (!q) continue; q->x = q->cx + .5f; q->y = q->cy + .5f; q->z = q->cz; q->hp = 60000;
            c->x = x; c->y = y; c->z = a / AREA; const Sprite *s = &w.L.spr[S_MON + q->kind * 4]; const float mid = s->w ? (s->oz + s->ch * .5f) * FIGS : .42f; const int why = stops(c, q->x, q->y, q->z + mid);
            c->dead = false; c->fitness = 60000; c->poison = 0; c->yaw = atan2f(q->x - x, y - q->y) + .8f; c->pitch = 0; c->holdfire = false; order_set(&w, 1, O_HOLD, 0, -1);
            const uint8_t id = c->hand.id; int shots = 0, hits = 0; w.time += 5; memset(w.hit, 0, sizeof w.hit);
            for (int t = 0; t < 240; t++) {
                c->x = x; c->y = y; c->z = a / AREA; c->vx = c->vy = c->vz = 0; c->hand.id = 12; c->hand.ammo = 20; c->reload = 0; const float hp = q->hp; companion(&w, 1, 1 / 60.f); w.time += 1 / 60.f;
                shots += c->hand.ammo < 20; hits += q->hp != hp; q->hp = 60000; q->on = true;
            }
            c->hand.id = id; k++; runs++; hidden += why >= 0; open += why < 0;
            if (shots > 4 && !hits) { wall++; kind[why < 0 ? 98 : why]++; if (ac > 2) printf("Karte %d: von %.2f,%.2f nach %d,%d Ebene %d: %d Schuss, 0 Treffer, davor %d\n", l[m], x, y, q->cx, q->cy, q->cz, shots, why); }
            if (why < 0 && !shots) { silent++; if (ac > 2) printf("Karte %d: von %.2f,%.2f nach %d,%d Ebene %d: frei, aber kein Schuss\n", l[m], x, y, q->cx, q->cy, q->cz); }
        }
    }
    printf("%d Faelle (%d verdeckt, %d frei): %d-mal nur Wand getroffen, %d-mal frei und nicht geschossen\n", runs, hidden, open, wall, silent);
    for (int i = 0; i < 100; i++) if (kind[i]) printf("  davor Art %d: %d\n", i, kind[i]);
    return 0;
}
