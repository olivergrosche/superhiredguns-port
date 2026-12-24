/* Plays a map to the end with the real rules: four people, real monsters, real supplies. The solver of loeser.c finds the way, the first of the four walks it
 * with the stick, fights whatever comes into sight, collects what lies near the way and heals; the other three follow and fight on their own (orders.c).
 *   durchspielen <data> <number | code | x.map> ...       a map of the original, of the builder or a file
 *   durchspielen <data> zufall <n> [from]                 the maps of gentest viele / loeser zufall
 *   durchspielen <data> ort <0..14, also 0,3,7 | alle> <n> [from]   n maps of each place, the sliders rolled; all places over several processes: loeser.sh spielen <n>
 * MODUS=orig|leicht|beide (default beide)   LAEUFE=<n> runs per map with other dice (default 3)   VIEL=1 tells the steps   LIM, PH, BIS, ST as in loeser
 * MUT=<seconds> it stays and fights as long as the team could kill all that is in sight within this time, otherwise it runs on (default 12)
 * It is no human: it neither retreats nor explores, so the numbers only mean something next to those of the original maps, LAEUFE=10:
 *                 as in the original                                                     easy
 *   map  1 (first of the campaign)      won 100 %, 0.0 dead, 0.1 lives lost, 2:15 minutes   won 100 %, 0.0 dead, 0.0 lives, 2:14
 *   map  3 (strong worms, no way round) won   0 %, 4.0 dead, 6.1 lives lost, 0:46           won  70 %, 2.9 dead, 7.9 lives, 2:22
 *   map 10 (late, many wizards)         won   0 %, 4.0 dead, 7.2 lives lost, 1:43           won  80 %, 2.8 dead, 6.9 lives, 4:10     BIS=1 ST=0 PH=0 LIM=40000
 *   ten maps (1 3 5 6 10 17 28 29 33 37), 3 runs each: won 33 %, 3.1 dead, 2:54             won  80 %, 1.7 dead, 5:34
 * So a map that is never won as in the original is no fault; one that is never won with easy monsters is harder than all but the hardest maps of the original.
 * ("lives": everything that was lost before healing, 1 = the full bar of one of the four.) */
#define main loeser_main
#include "loeser.c"
#undef main

typedef struct { bool done, stuck; int out, dead, kills, shots, step, steps, looted, heals, rescued; float time, damage; char why[260]; } Result;
static Result R_;
static Act s_acts[3000]; static int s_goal[3000], s_na, s_begin;
static float s_t0, s_ignore[MAXMON], s_brave = 12; static uint8_t s_vain[MAXMON]; static bool s_infight, s_over, s_apart; static uint8_t s_left[CELLS];
static int s_fit[4], s_ammo[4], s_hid[4]; static uint8_t s_exit[4]; static float s_limit = 60 * 45;
static int nmonsters(void) { int n = 0; for (int k = 0; k < w.nmon; k++) n += w.mon[k].on; return n; }

static void note_(const char *f, const char *a) { if (s_verbose) { printf("      %3d:%02d ", (int)(w.time - s_t0) / 60, (int)(w.time - s_t0) % 60); printf(f, a); putchar('\n'); } }
#define SWAP_(T, A, B) do { T t_ = A; A = B; B = t_; } while (0)
static void swapin(int k)                                        /* number k leads from now on: the leader is always the first one */
{
    SWAP_(Char, w.ch[0], w.ch[k]); SWAP_(int, s_fit[0], s_fit[k]); SWAP_(int, s_ammo[0], s_ammo[k]); SWAP_(int, s_hid[0], s_hid[k]); SWAP_(uint8_t, s_exit[0], s_exit[k]);
    for (int i = 0; i < CELLS; i++) if ((w.L.c[i] & C_AUX) && AUXT(w.L.c[i]) == 7) { const int who = w.L.c2[i] >> 12 & 3; if (who == 0 || who == k) w.L.c2[i] = (w.L.c2[i] & ~0x3000u) | (uint32_t)(who ? 0 : k) << 12; }      /* a body gives what its owner has: he has another number now */
    for (int i = 0; i < 4; i++) { w.ch[i].trail = 0; w.ch[i].goal = -1; } w.ntrail = 0; order_reset(); w.ch[0].order = O_FOLLOW;
}
static void lead(int k)                                          /* the same with the keys: the first one is dead or has nothing left to shoot with */
{
    swapin(k);
    for (int b = 0; b < BAG; b++) if (iskey(w.ch[k].bag[b].id)) for (int f = 0; f < BAG; f++) if (!w.ch[0].bag[f].id) { w.ch[0].bag[f] = w.ch[k].bag[b]; memset(&w.ch[k].bag[b], 0, sizeof(Slot)); break; }
    note_("%s fuehrt weiter", w.ch[0].name);
}
static void handover(void)
{
    int k = 1; while (k < 4 && (w.ch[k].dead || w.ch[k].exited)) k++;
    if (k == 4) { s_over = true; return; }
    const float x = w.ch[0].x, y = w.ch[0].y, z = w.ch[0].z; const int at = idx3((int)x, (int)y, (int)(z + .3f)); lead(k);
    if (s_apart) return;
    flood(nodecell()); if (at < CELLS && s_dist[at] && held(X(at), Y(at), Z(at))) { w.ch[0].x = x; w.ch[0].y = y; w.ch[0].z = w.ch[0].fallz = z; w.ch[0].lastcell = -1; }      /* the game fetches those who cannot follow to the leader; here to the place where he fell */
}
static void tick(void)
{
    if (s_over) return;
    world_step(&w, in, hum, 1 / 60.f); in[0].use = in[0].reload = false;
    for (int k = 0; k < 4; k++) {
        Char *c = &w.ch[k];
        if (c->exited) { if (!s_exit[k]) { s_exit[k] = 1; R_.out++; note_("%s ist draussen", c->name); } continue; }
        if (c->fitness < s_fit[k]) R_.damage += (s_fit[k] - c->fitness) / 65535.f; 
        if (c->hand.id == s_hid[k] && c->hand.ammo < s_ammo[k]) R_.shots += s_ammo[k] - c->hand.ammo;
        if (c->dead && s_fit[k] >= 0) { R_.dead++; s_fit[k] = -1; note_("%s ist tot", c->name); } else if (!c->dead) s_fit[k] = c->fitness;
        s_hid[k] = c->hand.id; s_ammo[k] = c->hand.ammo;
    }
    if (w.time - s_t0 > s_limit) { s_over = true; snprintf(R_.why, sizeof R_.why, "Zeit um"); }
    if (w.ch[0].dead && !w.ch[0].exited) handover();
}
static float midof(const Monster *m) { const Sprite *q = &w.L.spr[S_MON + m->kind * 4]; return q->w ? (q->oz + q->ch * .5f) * FIGS : .42f; }
static bool sight(float x, float y, float z)                     /* ray_free() looks through closed doors (glass, bars) and through the steps of a stair, but no round goes through them */
{
    const Char *c = &w.ch[0]; const float ex = c->x, ey = c->y, ez = c->z + EYEH, l = hypotf(hypotf(x - ex, y - ey), z - ez);
    if (!ray_free(&w, ex, ey, ez, x, y, z)) return false;
    for (float t = 0; t < l; t += .04f) { const float q = t / l, px = ex + (x - ex) * q, py = ey + (y - ey) * q, pz = ez + (z - ez) * q; const uint32_t v = cellat(&w, (int)floorf(px), (int)floorf(py), (int)floorf(pz)); const int b = blk(v); if (((b >= 16 && b <= 21) || ((v & C_AUX) && !(v & C_BLOCK) && AUXT(v) >= 8 && AUXT(v) <= 11)) && solidpt(&w, px, py, pz)) return false; }
    return true;
}
static float seenat(const Monster *m)                            /* the height at which it can be seen and hit: its middle, else the head (it may stand half inside a flight of stairs), or -1 */
{
    const Sprite *q = &w.L.spr[S_MON + m->kind * 4]; const float mid = midof(m), top = q->w ? (q->oz + q->ch * .85f) * FIGS : .7f;
    if (sight(m->x, m->y, m->z + mid)) return mid;
    return top > mid && sight(m->x, m->y, m->z + top) ? top : -1;
}
static int enemy(float range)                                    /* the nearest one in sight that is worth a round */
{
    const Char *c = &w.ch[0]; int best = -1;
    for (int k = 0; k < w.nmon; k++) {
        const Monster *m = &w.mon[k]; if (!m->on || s_ignore[k] > w.time) continue;
        float d = hypotf(hypotf(m->x - c->x, m->y - c->y), (m->z - c->z) * 2);
        if (d < range && seenat(m) >= 0) { range = d; best = k; }
    }
    return best;
}
static bool canshoot(const Char *c) { return item_isgun(c->hand.id) && (c->hand.ammo || item_reserve(c)); }
static void healall(int below) { for (int k = 0; k < 4; k++) { Char *c = &w.ch[k]; for (int q = 0; q < 3 && !c->dead && !c->exited && (c->fitness < below || c->poison); q++) { if (!items_selfheal(&w, c)) break; R_.heals++; if (c->fitness > s_fit[k]) s_fit[k] = c->fitness; } } }
static bool safeback(float x, float y)                           /* a step back must neither lead over an edge nor onto something that does something */
{
    int h, ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(w.ch[0].z + .3f); if (blocked(&w, x, y, w.ch[0].z, &h) || platform() >= 0) return false;
    return ix == (int)w.ch[0].x && iy == (int)w.ch[0].y ? true : kindof(ix, iy, iz) == 0 && held(ix, iy, iz) && fabsf(world_floor(&w, x, y, w.ch[0].z + .34f) - w.ch[0].z) < .3f;
}
static float s_flee;
static void combat(void)
{
    const Input want = in[0]; Char *c = &w.ch[0]; const float x0 = c->x, y0 = c->y, z0 = c->z, yaw0 = c->yaw, pit0 = c->pitch; char who[17]; memcpy(who, c->name, 16); who[16] = 0;
    int foe = -1; float seen_ = w.time, react = 0, hp = 0, since = 0, nogun = 0, blocks = 0, t0 = w.time, healt = 0;
    s_infight = true;
    while (!s_over && w.time - t0 < (w.time < s_flee ? 3 : 60) && !w.ch[0].exited) {
        c = &w.ch[0]; int k = enemy(9); memset(in, 0, sizeof in);
        if (k < 0) { if (w.time - seen_ > .5f) break; tick(); continue; }
        seen_ = w.time; Monster *m = &w.mon[k];
        if (k != foe) { react = w.time + (foe < 0 ? .4f : .2f); foe = k; hp = m->hp; since = w.time; }
        if (m->hp < hp) { hp = m->hp; since = w.time; }
        if (w.time - since > 10) { s_ignore[k] = w.time + (15 << (s_vain[k] < 6 ? s_vain[k]++ : 6)); foe = -1; continue; }      /* cannot be hit from here */
        if (!canshoot(c) && !items_rearm(c)) {
            if ((nogun += 1 / 60.f) > .1f) {
                int o = 0, most = 0; for (int f = 1; f < 4 && !s_apart; f++) if (!w.ch[f].dead && !w.ch[f].exited && canshoot(&w.ch[f]) && w.ch[f].hand.ammo + item_reserve(&w.ch[f]) > most) most = w.ch[f].hand.ammo + item_reserve(&w.ch[f]), o = f;
                if (o) {
                    if (hypotf(w.ch[o].x - c->x, w.ch[o].y - c->y) + fabsf(w.ch[o].z - c->z) > 1.2f && platform() < 0) { SWAP_(float, w.ch[o].x, c->x); SWAP_(float, w.ch[o].y, c->y); SWAP_(float, w.ch[o].z, c->z); w.ch[o].fallz = w.ch[o].z; c->fallz = c->z; }      /* change places: only the one with a loaded gun is in front */
                    lead(o); nogun = 0;
                } else s_ignore[k] = w.time + 6;        /* nobody has anything to shoot with: on, and quickly */
                foe = -1; continue;
            }
        }
        const uint8_t *t = item(c->hand.id); if (!t) { tick(); continue; }
        float dx = m->x - c->x, dy = m->y - c->y, d = hypotf(dx, dy) + 1e-3f, turn_ = remainderf(atan2f(dx, -dy) - c->yaw, 6.2831853f), tilt = atan2f(m->z + fmaxf(seenat(m), .1f) - c->z - EYEH, d) - c->pitch;
        const float mt = 6 / 60.f; in[0].lookx = turn_ < -mt ? -mt : turn_ > mt ? mt : turn_; in[0].looky = tilt < -mt ? -mt : tilt > mt ? mt : tilt;
        bool clear = fabsf(turn_) < .06f + .1f / d && fabsf(tilt) < .05f + .06f / d && w.time > react; const bool burns = t[254] == 16 || t[254] == 20; int inline_ = 0;
        for (int f = 0; f < 4; f++) if (f && !w.ch[f].dead) {
            const Char *o = &w.ch[f]; float fx = o->x - c->x, fy = o->y - c->y, l = (fx * dx + fy * dy) / d;
            if (l > 0 && l < d && fabsf(fx * dy - fy * dx) / d < (w.time - since > 2.5f ? .2f : .3f) && fabsf(o->z - c->z) < .9f) { clear = false; if (l > .1f) inline_ = f; }
            if (burns && hypotf(o->x - m->x, o->y - m->y) < 2.5f) clear = false;
        }
        if ((burns && d < 2.6f) || (t[254] == 15 && d > 2.2f)) { clear = false; if (w.time - since > 1.5f) { Slot h = c->hand; if (!items_rearm(c)) c->hand = h; since = w.time; } }
        if (inline_ && w.time > react && (blocks += 1 / 60.f) > 1.5f && !s_apart && !w.ch[inline_].exited) {        /* somebody of us stands in the line of fire: go on with him, or change places */
            blocks = 0; Char *o = &w.ch[inline_]; if (canshoot(o)) lead(inline_); else if (platform() < 0) { SWAP_(float, o->x, c->x); SWAP_(float, o->y, c->y); SWAP_(float, o->z, c->z); o->fallz = o->z; c->fallz = c->z; }
            foe = -1; continue;
        }
        if (!inline_) blocks = 0;
        in[0].fire = clear && c->hand.ammo && (!c->trig || (int8_t)t[265] >= 3 || t[254] == 15);
        if (!c->hand.ammo && !c->reload) in[0].load = true;
        if (d < 1.7f) { float bx = c->x - dx / d * .35f, by = c->y - dy / d * .35f; if (safeback(bx, by)) in[0].my = -1; }
        if (c->fitness < 26000 && w.time > healt) { healt = w.time + 1; int b = c->fitness; if (items_selfheal(&w, c)) { R_.heals++; if (c->fitness > b) s_fit[0] = c->fitness; } }
        tick();
    }
    s_infight = false; memset(in, 0, sizeof in);
    if (s_over || w.ch[0].exited) return;
    healall(42000);
    c = &w.ch[0]; if (c->hand.id && item_isgun(c->hand.id) && c->hand.ammo * 2 < item(c->hand.id)[284] && item_reserve(c)) in[0].load = true;
    const bool same = !strncmp(who, c->name, 16);
    /* back to where the walk was interrupted; somebody else has to find the way anew anyway */
    for (int f = 0; same && f < 150 && hypotf(c->x - x0, c->y - y0) > .12f && fabsf(c->z - z0) < .5f && platform() < 0; f++) { float dx = x0 - c->x, dy = y0 - c->y; in[0].lookx = remainderf(atan2f(dx, -dy) - c->yaw, 6.2831853f); in[0].looky = -c->pitch; in[0].my = fminf(1, hypotf(dx, dy) * 3); tick(); if (s_over) return; memset(in, 0, sizeof in); }
    in[0] = want; if (same) { c->yaw = yaw0; c->pitch = pit0; } else in[0].use = false;
}
/* Seconds the team would need for everything that is in sight. The strong beasts of the original take minutes: nobody stands and shoots there, one runs. */
static float dps(const Char *c, int phys)
{
    const uint8_t *t = item(c->hand.id); if (c->dead || c->exited || !t || !canshoot(c)) return 0;
    const int dur = (int8_t)t[265], k = t[254]; if (k == 16 || k == 20) return 150; if (k == 15) return 60;
    const float loss = t[285] * 512 / (phys ? phys : 1) * 100.f, pause = dur >= 3 ? .08f : dur == 2 ? .14f : t[285] >= 100 ? .42f : .2f, mag = t[284] ? t[284] : 1;
    return loss * mag / (mag * pause + 1);
}
static float killtime(void)
{
    const Char *c = &w.ch[0]; float need = 0;
    for (int k = 0; k < w.nmon; k++) {
        const Monster *m = &w.mon[k]; if (!m->on || hypotf(hypotf(m->x - c->x, m->y - c->y), (m->z - c->z) * 2) > 8.5f || seenat(m) < 0) continue;
        float p = 1; for (int f = 0; f < 4; f++) p += dps(&w.ch[f], m->phys) * (f ? .4f : .7f);
        need += m->hp / p;
    }
    return need;
}
static int s_fights, s_flights;
static bool inway(void)                                          /* somebody stands where the way goes: he has to be shot */
{
    const Char *c = &w.ch[0]; float wx = sinf(c->yaw), wy = -cosf(c->yaw);
    for (int k = 0; k < w.nmon; k++) { const Monster *m = &w.mon[k]; float dx = m->x - c->x, dy = m->y - c->y, d = hypotf(dx, dy); if (m->on && d < 1.3f && fabsf(m->z - c->z) < .7f && (in[0].my <= 0 || (dx * wx + dy * wy) / (d + 1e-3f) > .6f)) return true; }
    return false;
}
static void live(int n)
{
    for (int k = 0; k < n && !s_over; k++) {
        if (!s_infight && !w.ch[0].exited && enemy(8.5f) >= 0) {
            if (w.time >= s_flee && killtime() > s_brave) { s_flee = w.time + 2.5f; s_flights++; }
            if (w.time >= s_flee || inway()) { s_fights++; combat(); }
        }
        if (in[0].my > .9f) in[0].run = true;
        tick();
    }
}

/* ---- supplies ---- */
static int kindid(int id) { const uint8_t *t = item(id); return t ? t[254] : -1; }
static int carried(const Char *c, int kd) { int n = 0; for (int b = 0; b < BAG; b++) n += c->bag[b].id && (kd == 0 ? item_isgun(c->bag[b].id) : kindid(c->bag[b].id) == kd); return n; }
static int fits(const Char *c, int id) { int n = 0; for (int b = -1; b < BAG; b++) { int g = b < 0 ? c->hand.id : c->bag[b].id; const uint8_t *t = item(g); if (g && item_isgun(g)) for (int k = 281; k < 284; k++) n |= t[k] == id; } return n; }
static bool share(int cell)                                      /* to the one who can use it best */
{
    const int id = w.L.c3[cell] & 255, kd = kindid(id); int best = -1, bv = 1 << 30;
    for (int k = 0; k < 4; k++) {
        const Char *c = &w.ch[k]; if (c->dead || c->exited || !items_cantake(&w, c, cell)) continue;
        const bool mech = c->race == 1 || c->race == 4; int v;
        if (kd == 5 || kd == 19) { if (mech != (kd == 19)) continue; v = carried(c, kd) * 4 + c->fitness / 8192; }
        else if (kd == 18) { if (mech) continue; v = carried(c, 18); }
        else if (item_isgun(id)) v = carried(c, 0) * 4 + item_reserve(c) / 16;
        else if (kd == 4 || kd == 21) { if (!fits(c, id)) continue; int n = 0; for (int b = 0; b < BAG; b++) if (c->bag[b].id == id) n += c->bag[b].ammo; v = n + 1; }
        else continue;
        if (v < bv) { bv = v; best = k; }
    }
    return best >= 0 && items_take(&w, &w.ch[best], cell);
}
static void collect(int far)
{
    for (int n = 0; n < 40 && !s_over && !w.ch[0].exited; n++) {
        int at = nodecell(); if (platform() >= 0 || oddpos(at)) return;
        flood(at); int best = -1;
        for (int k = 0; k < s_n; k++) { int i = s_list[k]; uint32_t v = w.L.c[i]; if (s_dist[i] == 0 && !s_left[i] && s_step[i] <= far && (v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 7 && (w.L.c3[i] & 255) && !iskey(w.L.c3[i] & 255) && (best < 0 || s_step[i] < s_step[best])) best = i; }
        if (best < 0) return;
        if (!walkto(best, 25)) { s_left[best] = 1; return; }
        if (w.time < s_flee) return;
        if (share(best)) R_.looted++; else s_left[best] = 1;
        still(12);
    }
}
static void fetchkeys(void)                                      /* the solver takes along every key within reach: go there and pick it up */
{
    int vain = 0;
    for (int n = 0; n < 12 && !s_over && !w.ch[0].exited; n++) {
        int at = nodecell(), best = -1, to = -1; if (platform() >= 0) return;
        if (oddpos(at)) { if (vain++ > 2) return; still(30); continue; }
        flood(at);
        for (int k = 0; k < s_n; k++) { int i = s_list[k]; if (s_dist[i]) continue; for (int d = -1; d < 4; d++) { int x = X(i) + (d < 0 ? 0 : DX[d]), y = Y(i) + (d < 0 ? 0 : DY[d]); if (!in3(x, y, Z(i))) continue; int c = idx3(x, y, Z(i)); uint32_t v = w.L.c[c];
            if ((v & C_AUX) && AUXT(v) >= 2 && AUXT(v) <= 6 && iskey(w.L.c3[c] & 255) && (d < 0 || blk(v) > 1) && (best < 0 || s_step[i] < s_step[to])) best = c, to = i; } }
        if (best < 0) return;
        if (walkto(to, 60)) grab(best); else if (vain++ > 2) return; else still(60);        /* somebody was in the way: once more */
        still(12);
    }
}
/* ---- the way ---- */
static int s_mines;
static void clearmines(void)                                     /* somebody shoots them from afar; the bot does not know how to */
{
    s_mines = 0; for (int i = 0; i < CELLS; i++) if (mine_at(&w, i)) { w.L.c3[i] &= ~0xFFFFFFu; w.L.c[i] &= ~M_AUX; s_mines++; }
}
static void need(int id)                                         /* one of the others carries it: hand it over */
{
    Char *c = &w.ch[0]; for (int b = 0; b < BAG; b++) if (c->bag[b].id == id) return;
    for (int k = 1; k < 4; k++) for (int b = 0; b < BAG; b++) if (w.ch[k].bag[b].id == id) for (int f = 0; f < BAG; f++) if (!c->bag[f].id) { c->bag[f] = w.ch[k].bag[b]; memset(&w.ch[k].bag[b], 0, sizeof(Slot)); return; }
}
static void sendaway(int d)                                      /* somebody in the same place or behind stops a block from being pulled: the others go some steps away */
{
    const int at = nodecell(); int far = -1; flood(at);
    for (int k = 0; k < s_n; k++) { const int i = s_list[k], dx = X(i) - X(at), dy = Y(i) - Y(at); if (!s_dist[i] && s_step[i] >= 3 && s_step[i] <= 9 && kindof(X(i), Y(i), Z(i)) == 0 && (d & 1 ? dy : dx) != 0 && (far < 0 || s_step[i] > s_step[far])) far = i; }
    for (int m = 1; m < 4 && far >= 0; m++) if (!w.ch[m].dead && w.ch[m].order == O_FOLLOW) order_give(&w, 0, m, O_GOTO, far, -1);
}
static bool toplace(int cell, float limit) { for (int k = 0; k < 7 && !s_over; k++) { if (walkto(cell, limit)) return true; if (k > 1 && !strncmp(s_why, "kein Weg", 8)) break; still(50 + k * 60); } return false; }
static int s_last;                                                /* where the step before ended */
static bool rescue(void)                                         /* fallen somewhere from where nothing leads back: a player would go on with somebody else or load the last state */
{
    if (strncmp(s_why, "kein Weg", 8) || s_apart || R_.rescued >= 3 || s_over || w.ch[0].exited) return false;
    R_.rescued++; note_("%s", s_why); note_("%s wird zurueckgesetzt", w.ch[0].name); put(s_last); w.ch[0].fallz = w.ch[0].z; w.ch[0].vx = w.ch[0].vy = w.ch[0].vz = 0; w.ch[0].lastcell = -1; still(10); return true;
}
static bool dostep(const Act a, int goal)
{
    Char *c = &w.ch[0]; bool ok = true; const int d = a.d & 3; s_alt = -1;
    switch (a.kind) {
    case PRESS: case KEYDOOR: case FIELD: case BRIDGE: case SOCKET:
        if (nodecell() != a.b && platform() < 0) ok = toplace(a.b, 90);
        if (!ok) break;
        if (platform() >= 0) for (int f = 0; f < 60 * 40 && platform() >= 0 && fabsf(w.lift[platform()].z - Z(a.a)) > .08f && !s_over; f++) still(1);
        if (a.kind == FIELD || a.kind == BRIDGE) { for (int k = 0; k < 12; k++) { memset(in, 0, sizeof in); turn(d * 1.5707963f); stepf(); } need(a.kind == FIELD ? 91 : 92); ok = psi_bag(&w, 0, a.kind == FIELD ? 91 : 92); still(5); if (!ok) snprintf(s_why, sizeof s_why, "Kraft wirkt nicht"); }
        else if (a.kind == PRESS && !(blk(w.L.c[a.a]) == 0 && (w.L.c[a.a] & C_PANEL))) ok = true;
        else for (int again = 0, left = -1; again < 4 || (again < 24 && left >= 0); again++) {
            const uint32_t was = w.L.c[a.a]; Door *o = door_at(&w, a.a); const int r0 = w.rings; if (a.kind == KEYDOOR && (!o || !o->locked)) { ok = true; break; }
            left = items_near(&w, c); if (left >= 0 && !iskey(w.L.c3[left] & 255)) { if (!share(left)) c->yaw = d * 1.5707963f; }      /* what lies in front is taken first, also what a dead friend had with him */
            if (again && again < 4 && a.kind == KEYDOOR) { fetchkeys(); if (platform() < 0 && !toplace(a.b, 60)) continue; }       /* the key is still lying somewhere */
            press_(d, false); still(45); if (a.kind == PRESS && platform() < 0) settle();
            ok = a.kind == PRESS ? w.L.c[a.a] != was : a.kind == KEYDOOR ? !door_at(&w, a.a)->locked : w.rings > r0; if (ok || s_over) break;
            snprintf(s_why, sizeof s_why, "Druecken wirkt nicht (bei %.2f %.2f %.2f)", c->x, c->y, c->z); still(left >= 0 ? 4 : 40); if (platform() < 0) toplace(a.b, 30);
        }
        break;
    case STEP: case GO: case PICK:
        for (int again = 0; again < 7; again++) {
            s_alt = goal; int sh = shaft(a.a);
            ok = sh >= 0 && !(w.lift[sh].automove == 0 && !w.lift[sh].dir && fabsf(w.lift[sh].z - Z(a.a)) < .1f) ? enterlift(a.a, a.b) : walkto(a.a, 90);
            s_alt = -1; if (ok || s_over || (again > 1 && !strncmp(s_why, "kein Weg", 8))) break; still(60 + again * 60);
        }
        if (ok && a.kind == PICK) grab(a.a); if (ok && !c->exited) still(4); break;
    case RIDE: { int q = platform(); if (q < 0) { still(30); q = platform(); } if (q < 0) { ok = nodecell() / AREA == a.b; if (!ok) snprintf(s_why, sizeof s_why, "steht auf keinem Aufzug (%.2f %.2f %.2f)", c->x, c->y, c->z); break; } int f = 0; for (; f < 60 * 70 && fabsf(w.lift[q].z - a.b) > .04f && !s_over; f++) still(1); ok = f < 60 * 70; if (!ok) snprintf(s_why, sizeof s_why, "Aufzug kommt nicht zur Ebene %d", a.b); break; }
    case BOARD: if (nodecell() != a.b) ok = toplace(a.b, 90); if (ok) ok = enterlift(a.a, a.b); break;
    case TEAMLIFT: { if (nodecell() != a.b && platform() < 0) ok = shaft(a.b) >= 0 && w.lift[shaft(a.b)].automove ? enterlift(a.b, a.b) : toplace(a.b, 90); if (!ok) break;
        if (a.d == 9) { floor_switch(&w, a.a, true); floor_switch(&w, a.a, false); }
        else { Char was = *c; put(a.a - DX[d] - DY[d] * MW); c->yaw = d * 1.5707963f; c->pitch = 0; c->lastcell = nodecell(); memset(in, 0, sizeof in); in[0].use = true; tick(); float fit = c->fitness; *c = was; c->fitness = (int)fit; }      /* one of the others does it */
        still(2); break; }
    case PUSH: case PULL: {
        const int rep = a.d >> 4; if (nodecell() != a.b) ok = toplace(a.b, 90); if (!ok) break;
        int k0 = -1; for (int e = 0; e < 32; e++) if (w.L.blocks[e].cell == a.a) k0 = e;
        if (k0 < 0) { ok = false; snprintf(s_why, sizeof s_why, "Kiste nicht da"); break; }
        const int own_ = nodecell(); uint32_t lies = w.L.c[own_];
        if (a.kind == PULL && (lies & C_AUX) && AUXT(lies) > 1 && AUXT(lies) < 8) note_("%s", "etwas liegt, wo die Kiste hin soll");
        if (!s_apart) { sendaway(d); still(60); if (nodecell() != a.b) ok = toplace(a.b, 30); }
        for (int r = 0; r < rep && ok && !s_over; r++) {
            if (a.kind == PUSH && r) { ok = toplace(w.L.blocks[k0].cell - DX[d] - DY[d] * MW, 15); if (!ok) break; }
            const int was = w.L.blocks[k0].cell; ok = false;
            for (int again = 0; again < 6 && !ok && !s_over; again++) {        /* somebody may stand behind it */
                for (int k = 0; k < 40; k++) { memset(in, 0, sizeof in); turn(d * 1.5707963f); in[0].my = k > 10 ? .5f : 0; stepf(); }
                press_(d, a.kind == PULL); still(24); ok = w.L.blocks[k0].cell != was; if (!ok) { if (!s_apart) sendaway(d); still(60); }
            }
            if (!ok) { const int o = nodecell(), b = o - DX[d] - DY[d] * MW; snprintf(s_why, sizeof s_why, "Kiste %d,%d,%d bewegt sich nicht (hier %08x, dahinter %08x, steht %.2f %.2f %.2f)", X(was), Y(was), Z(was), w.L.c[o], w.L.c[b], c->x, c->y, c->z); }
        }
        if (!s_apart) for (int m = 1; m < 4; m++) if (!w.ch[m].dead && w.ch[m].order != O_FOLLOW) order_set(&w, m, O_FOLLOW, 0, -1);
        still(25); break; }
    case LEAVE: { ok = toplace(a.b, 90); if (!ok) break; int f = 0; for (int m = 1; m < 4; m++) if (!w.ch[m].dead && !w.ch[m].exited && w.ch[m].order != O_HOLD) f = m; if (!f) { ok = false; snprintf(s_why, sizeof s_why, "niemand mehr fuer den Bodenschalter"); break; }
        Char *o = &w.ch[f]; o->x = X(a.a) + .5f; o->y = Y(a.a) + .5f; o->z = o->fallz = Z(a.a); o->lastcell = -1; o->vx = o->vy = o->vz = 0; o->ground = true; order_set(&w, f, O_HOLD, 0, -1); o->post = a.a; still(20); break; }
    case SWAP: {
        int best = -1; float bd = 1e9f; for (int m = 1; m < 4; m++) if (!w.ch[m].dead) { float q = hypotf(hypotf(w.ch[m].x - X(goal) - .5f, w.ch[m].y - Y(goal) - .5f), (w.ch[m].z - Z(goal)) * 3); if (q < bd) bd = q, best = m; }
        if (best < 0 || bd > 6) { ok = false; snprintf(s_why, sizeof s_why, "niemand da, der bei %d,%d,%d weitermacht", X(goal), Y(goal), Z(goal)); break; }
        order_set(&w, best, O_FOLLOW, 0, -1); swapin(best); order_set(&w, best, O_HOLD, 0, -1); still(5); break; }
    case CALL: for (int m = 1; m < 4; m++) if (!w.ch[m].dead && w.ch[m].order == O_HOLD) order_set(&w, m, O_FOLLOW, 0, -1); still(60); break;
    default: break;
    }
    return ok && !s_over;
}
static bool needed(const Act a)                                  /* a step that did not work: is what it should have opened still shut? */
{
    if (a.kind == KEYDOOR) { const Door *o = door_at(&w, a.a); return o && o->locked; }
    if (a.kind != PRESS) return a.kind == PUSH || a.kind == PULL || a.kind == FIELD || a.kind == BRIDGE || a.kind == SOCKET;
    const uint32_t v = w.L.c[a.a]; if (blk(v) || !(v & C_PANEL)) return false;
    const Lock l = { 1, VARIANT(v), a.a }; int tg[8]; const int n = targets(&l, tg);
    for (int k = 0; k < n; k++) { const Door *o = door_at(&w, tg[k]); if (o ? o->open < .5f && o->st != 1 : blk(w.L.c[tg[k]]) != B_NONE || !held(X(tg[k]), Y(tg[k]), Z(tg[k]))) return true; }
    return false;
}
static bool playmap(int mode, int dice)
{
    memset(&R_, 0, sizeof R_); memset(s_ignore, 0, sizeof s_ignore); memset(s_vain, 0, sizeof s_vain); memset(s_left, 0, sizeof s_left); memset(s_exit, 0, sizeof s_exit); s_over = s_infight = false; s_flee = 0; s_fights = s_flights = 0; *s_why = 0; s_plan = true; s_cur = NULL;
    w.monmode = mode; w.follow = true; w.active = 0; w.fx = 0; if (!world_load(&w, GEN_MAP)) return false;
    w.goal = 1; w.fx = 0; w.L.ntrig = 0; w.monmode = mode; memset(in, 0, sizeof in);
    for (int k = 0; k < dice * 101; k++) frnd(); for (int k = 0; k < dice * 7; k++) mon_roll(1, 0);
    if (s_goalrings) for (int k = 0; k < 4; k++) { static const int RG[4] = { 29, 67, 68, 69 }; for (int f = 0; f < BAG; f++) if (!w.ch[0].bag[f].id) { w.ch[0].bag[f] = (Slot){ RG[k], 0, 1, 0 }; break; } }
    for (int k = 0; k < 4; k++) s_fit[k] = w.ch[k].fitness, s_ammo[k] = w.ch[k].hand.ammo, s_hid[k] = w.ch[k].hand.id, w.ch[k].order = O_FOLLOW;
    { int k = 0; while (k < 4 && (w.L.start[k][0] != X(s_begin) || w.L.start[k][1] != Y(s_begin))) k++; if (k > 0 && k < 4) swapin(k); if (s_verbose) printf("      Start %d,%d,%d = Figur %d (%d,%d,%d  %d,%d,%d  %d,%d,%d  %d,%d,%d)\n", X(s_begin), Y(s_begin), Z(s_begin), k + 1, w.L.start[0][0], w.L.start[0][1], w.L.start[0][2], w.L.start[1][0], w.L.start[1][1], w.L.start[1][2], w.L.start[2][0], w.L.start[2][1], w.L.start[2][2], w.L.start[3][0], w.L.start[3][1], w.L.start[3][2]); }
    s_apart = false; for (int j = 0; j < s_na; j++) if (s_acts[j].kind == SWAP) s_apart = true;       /* the way needs people in different places: they wait there */
    if (s_apart) for (int k = 1; k < 4; k++) order_set(&w, k, O_HOLD, 0, -1);
    clearmines();
    s_live = live; s_t0 = w.time; R_.steps = s_na; bool ok = true; int last = 0;
    still(30); collect(12); fetchkeys();
    for (int j = 0; j < s_na && ok && !s_over; j++) {
        R_.step = j + 1; if (s_verbose) { printf("     %3d %3d:%02d ", j + 1, (int)(w.time - s_t0) / 60, (int)(w.time - s_t0) % 60); show(&s_acts[j]); putchar('\n'); }
        s_last = j ? s_goal[j - 1] : s_begin; ok = dostep(s_acts[j], s_goal[j]); if (!ok && rescue()) ok = dostep(s_acts[j], s_goal[j]); last = j; if (ok && !w.ch[0].exited) { fetchkeys(); if (w.time >= s_flee) collect(14); }
        /* a step that no longer works although a later one does (a door the monsters have opened, a floor switch somebody else stands on) */
        if (!ok && !s_over) { char why[200]; snprintf(why, sizeof why, "%s", s_why);
            for (int q = j + 1; q < s_na && q < j + 4 && !ok && !needed(s_acts[q - 1]); q++) if (s_acts[q].kind == GO || s_acts[q].kind == STEP) { ok = dostep(s_acts[q], s_goal[q]); if (ok) j = q; }
            if (!ok) snprintf(s_why, sizeof s_why, "%s", why); }
    }
    /* the leader is out: the others follow one after the other */
    const int ex = s_na ? s_acts[s_na - 1].a : -1;
    for (int k = 1; k < 4 && w.ch[0].exited && !s_over; k++) {
        int f = 1; while (f < 4 && (w.ch[f].dead || w.ch[f].exited)) f++; if (f == 4) break;
        swapin(f);
        if (!walkto(ex, 60) && !w.ch[0].exited) break;
    }
    s_live = NULL; R_.time = w.time - s_t0; R_.done = R_.out > 0;
    for (int k = 0; k < 4; k++) R_.kills += w.ch[k].kills;
    if (!R_.done && !*R_.why) {
        bool all = true; for (int k = 0; k < 4; k++) all &= w.ch[k].dead && !w.ch[k].exited;
        if (all) {
            const Char *c = &w.ch[0]; int n = -1; float nd_ = 1e9f; for (int k = 0; k < w.nmon; k++) if (w.mon[k].on) { float q = hypotf(hypotf(w.mon[k].x - c->x, w.mon[k].y - c->y), (w.mon[k].z - c->z) * 2); if (q < nd_) nd_ = q, n = k; }
            snprintf(R_.why, sizeof R_.why, "alle tot bei %d,%d,%d in Schritt %d, noch %d Monster", (int)c->x, (int)c->y, (int)(c->z + .3f), last + 1, nmonsters());
            if (n >= 0) { size_t q = strlen(R_.why); snprintf(R_.why + q, sizeof R_.why - q, ", das naechste Art %d, Leben %d", w.mon[n].type, w.mon[n].phys); }
        }
        else {                                                   /* is it the map, or does a monster stand in the way of people without ammunition? */
            const Char *c = &w.ch[0]; float nd_ = 2.6f; int n = -1, load = 0; for (int k = 0; k < w.nmon; k++) if (w.mon[k].on) { float q = hypotf(hypotf(w.mon[k].x - c->x, w.mon[k].y - c->y), (w.mon[k].z - c->z) * 2); if (q < nd_) nd_ = q, n = k; }
            for (int k = 0; k < 4; k++) if (!w.ch[k].dead) load += w.ch[k].hand.ammo + item_reserve(&w.ch[k]);
            snprintf(R_.why, sizeof R_.why, "Schritt %d: %.170s", last + 1, s_why); size_t q = strlen(R_.why);
            if (n >= 0) snprintf(R_.why + q, sizeof R_.why - q, ", davor Monster Art %d, noch %d Schuss", w.mon[n].type, load); else { R_.stuck = true; snprintf(R_.why + q, sizeof R_.why - q, ", kein Monster in der Naehe: HAENGT"); }
        }
    }
    return R_.done;
}
typedef struct { int runs, done, out, dead, shots, kills, saved, stuck; float time, damage; } Sum;
static Sum S_[2], P_[2], M_[2];                                  /* all maps, one place, one map; as in the original and easy */
static void sum(Sum *s) { s->runs++; s->done += R_.done; s->out += R_.out; s->dead += R_.dead; s->shots += R_.shots; s->kills += R_.kills; s->saved += R_.rescued > 0; s->stuck += R_.stuck; s->time += R_.time; s->damage += R_.damage; }
static void line(const Sum *s, const char *lab, int maps)
{
    for (int e = 0; e < 2; e++) if (s[e].runs) { const int n = s[e].runs; printf("%s %-6s %3d Karten, %3d Laeufe: geschafft %3d (%3d %%), draussen %.1f, Tote %.1f, Schaden %4.1f Leben, %4d Schuss, %4.1f erlegt, %2d:%02d Spielzeit, haengt %d%s\n", lab, e ? "leicht" : "orig", maps, n, s[e].done, s[e].done * 100 / n, (double)s[e].out / n, (double)s[e].dead / n, s[e].damage / n, s[e].shots / n, (double)s[e].kills / n, (int)(s[e].time / n) / 60, (int)(s[e].time / n) % 60, s[e].stuck, s[e].saved ? ", zurueckgesetzt" : ""); }
}
static bool prepare(const char *lab)                             /* solves the loaded map and keeps the way */
{
    s_plan = false; s_live = NULL; int v = s_verbose; s_verbose = 0; int r = solvefile(lab); s_verbose = v; if (r < 0) return false;
    static int st[3000]; int n = 0; for (int k = r; k >= 0 && nd[k].parent >= 0 && n < 3000; k = nd[k].parent) st[n++] = k;
    s_cur = NULL; unpack(&nd[0]); s_begin = nodecell(); s_na = 0; for (int j = n - 1; j >= 0; j--) { s_cur = NULL; unpack(&nd[st[j]]); s_goal[s_na] = nodecell(); s_acts[s_na++] = nd[st[j]].act; }
    return true;
}
static void onemap(const char *lab)
{
    const char *md = getenv("MODUS") ? getenv("MODUS") : "beide"; const int runs = getenv("LAEUFE") ? atoi(getenv("LAEUFE")) : 3;
    if (!prepare(lab)) return;
    memset(M_, 0, sizeof M_);
    for (int easy = 0; easy < 2; easy++) {
        if (!strcmp(md, easy ? "orig" : "leicht")) continue;
        for (int k = 0; k < runs; k++) {
            playmap(easy ? MON_EASY : MON_ORIG, k);
            sum(&S_[easy]); sum(&P_[easy]); sum(&M_[easy]);
            printf("  %s %-6s %d: %s, %d von 4 draussen, %2d:%02d, Tote %d, Schaden %.1f Leben, %4d Schuss, %3d erlegt, %2d aufgehoben, %d geheilt%s%s%s\n", lab, easy ? "leicht" : "orig", k + 1, R_.done ? "GESCHAFFT" : "nicht    ", R_.out, (int)R_.time / 60, (int)R_.time % 60, R_.dead, R_.damage, R_.shots, R_.kills, R_.looted, R_.heals, R_.rescued ? ", ZURUECKGESETZT" : "", R_.done ? "" : ": ", R_.done ? "" : R_.why);
            fflush(stdout);
        }
    }
    printf("Karte %s: orig %d von %d, leicht %d von %d, haengt %d\n", lab, M_[0].done, M_[0].runs, M_[1].done, M_[1].runs, M_[0].stuck + M_[1].stuck);
}
int main(int ac, char **av)
{
    if (ac < 3 || !data_init(av[1])) { puts(ac < 3 ? "durchspielen <daten> <karte> ... | zufall <n> [ab] | ort <0..14 | alle> <n> [ab]" : g_err); return 1; }
    s_hn = 1 << 21; s_hash = calloc(s_hn, sizeof *s_hash); s_verbose = !!getenv("VIEL"); if (getenv("MUT")) s_brave = (float)atof(getenv("MUT")); char lab[24], code[GEN_CODE]; GenSet g; int maps = 0, unsolved = 0;
    const bool rnd = !strcmp(av[2], "zufall"), place = !strcmp(av[2], "ort");
    #define ONE(NAME) do { if (loadmap(NAME, lab)) { maps++; const int r_ = S_[0].runs + S_[1].runs; onemap(lab); unsolved += r_ == S_[0].runs + S_[1].runs; } else unsolved++; } while (0)
    if (rnd) for (int i = 0, a = ac > 4 ? atoi(av[4]) : 0; i < atoi(ac > 3 ? av[3] : "10"); i++) { gen_sample(a + i, &g); gen_encode(&g, code); ONE(code); }
    else if (place) {
        const char *list = ac > 3 ? av[3] : "alle"; const int n = ac > 4 ? atoi(av[4]) : 3, a = ac > 5 ? atoi(av[5]) : 0;
        for (int p = 0; p < 15; p++) {
            bool on = !strcmp(list, "alle"); for (const char *q = list; !on && q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : NULL) on = atoi(q) == p && *q >= '0' && *q <= '9';
            if (!on) continue;
            memset(P_, 0, sizeof P_); char title[60]; const int before = maps;
            for (int i = 0; i < n; i++) { gen_sample((a + i) * 15 + p, &g); g.v[GS_ENV] = (uint8_t)(p / 3); g.v[GS_PLACE] = (uint8_t)(p % 3); gen_encode(&g, code); ONE(code); }
            snprintf(title, sizeof title, "Ort %2d %-14s", p, GEN_PLACES[p / 3][p % 3]); line(P_, title, maps - before); fflush(stdout);
        }
    } else for (int i = 2; i < ac; i++) ONE(av[i]);
    line(S_, "zusammen", maps);
    if (unsolved) printf("ohne Loesung oder nicht gebaut: %d Karten\n", unsolved);
    return unsolved;
}
