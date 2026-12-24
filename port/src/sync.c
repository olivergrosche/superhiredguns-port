/* The world of the host on the machines of the guests. The parts of World that change while playing are laid side by side; a frame holds the words that differ from the last frame sent to this
 * guest (TCP delivers everything in order, so both sides know that one), packed. No field has to be named for that, and whatever is added to the world later travels along.
 * Particles and empty cases only differ by how they start: they are sent once and then fly on their own. Sounds are sent as the calls they are. */
#include "sync.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define FROM(a, b) { offsetof(World, a), offsetof(World, b) - offsetof(World, a) }
#define JUST(a) { offsetof(World, a), sizeof ((World *)0)->a }
static const struct { size_t at, n; } R[] = { JUST(L.c), JUST(L.c2), JUST(L.c3), JUST(L.blocks), JUST(L.trig), JUST(anim), FROM(ch, part), FROM(lt, lang), FROM(time, trail), FROM(timeleft, talk) };
enum { REGIONS = sizeof R / sizeof *R, CELLREGIONS = 6, EVENTS = 512 };      /* the first six belong to the map the graphics card holds */
typedef struct { uint8_t bank, num, ch, vol, spread, pad; int16_t per; } Snd;
typedef struct { bool on, relight; uint32_t *base; Snd snd[128]; int nsnd; Part part[EVENTS]; int npart; Shell shell[64]; int nshell; Decal dec[32]; int ndec; Keys keys; uint16_t held; } Guest;
static Guest s_g[GUESTS];
static uint32_t *s_base, *s_now; static bool s_new; Seen g_seen; int g_syncbytes, g_syncframes;
static size_t words(void) { static size_t n; if (!n) for (int i = 0; i < REGIONS; i++) n += (R[i].n + 3) / 4; return n; }
static void lay(const World *w, uint32_t *o) { for (int i = 0; i < REGIONS; i++) { const size_t k = (R[i].n + 3) / 4; o[k - 1] = 0; memcpy(o, (const char *)w + R[i].at, R[i].n); o += k; } }
static void truth(bool *b) { uint8_t v; memcpy(&v, b, 1); v = v != 0; memcpy(b, &v, 1); }              /* compilers rely on 0 and 1 */
static void tame(World *w)                      /* the host may be anybody: nothing that serves as an index or a size may be out of range. monmode and the like are kept in sync_show() */
{
    static const int FRAMES = 5; w->active &= 3; for (int i = 0; i < 4; i++) truth(&w->human[i]);
    for (int i = 0; i < MAXSLIDE; i++) if ((unsigned)w->slide[i].cell >= CELLS) w->slide[i].on = false;
    for (int i = 0; i < MAXMON; i++) w->mon[i].kind &= 1;
    for (int i = 0; i < 16; i++) { if ((unsigned)w->hit[i].pic >= S_COUNT) { w->hit[i].life = 0; w->hit[i].pic = 0; } w->gr[i].kind &= 3; }
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i]; c->name[15] = c->title[16] = 0;
        if ((unsigned)c->win > WIN_STATS) c->win = WIN_VIEW;
        if ((unsigned)c->bagpos >= BAG) c->bagpos = 0;
        if ((unsigned)c->order >= ORDERS) c->order = O_HOLD;
        if ((unsigned)c->fireframe >= FRAMES) c->fireframe = 0;
        if ((unsigned)c->npath > 96) c->npath = 0;
        if ((unsigned)c->ipath > 96) c->ipath = 0;
    }
    w->msg[sizeof w->msg - 1] = 0; w->nmon = w->nmon < 0 ? 0 : w->nmon > MAXMON ? MAXMON : w->nmon;
}
static void unlay(World *w, const uint32_t *d) { for (int i = 0; i < REGIONS; i++) { memcpy((char *)w + R[i].at, d, R[i].n); d += (R[i].n + 3) / 4; } }
uint32_t sync_layout(void)
{
    uint32_t h = 2166136261u; const size_t x[] = { sizeof(World), sizeof(Char), sizeof(Monster), sizeof(Part), sizeof(Shell), sizeof(Decal), sizeof(Keys), sizeof(Start), sizeof(Order), offsetof(Char, saidt), offsetof(Monster, ly), offsetof(World, gr) };
    for (size_t i = 0; i < sizeof x / sizeof *x; i++) h = (h ^ (uint32_t)x[i]) * 16777619u;
    for (int i = 0; i < REGIONS; i++) h = ((h ^ (uint32_t)R[i].at) * 16777619u ^ (uint32_t)R[i].n) * 16777619u;
    return h;
}
uint32_t sync_sum(const World *w)               /* only what does not glide */
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < CELLS; i++) h = (h ^ w->L.c[i] ^ w->L.c3[i] * 31) * 16777619u;
    for (int i = 0; i < w->nmon; i++) h = (h ^ (uint32_t)w->mon[i].cx ^ (uint32_t)w->mon[i].cy << 8 ^ (uint32_t)w->mon[i].hp << 12) * 16777619u;
    for (int i = 0; i < 4; i++) h = (h ^ (uint32_t)w->ch[i].fitness ^ (uint32_t)w->ch[i].hand.id << 16 ^ (uint32_t)w->ch[i].win << 24) * 16777619u;
    for (int i = 0; i < 4; i++) { h = (h ^ (uint32_t)w->ch[i].experience) * 16777619u; for (int k = 0; k < BAG; k++) h = (h ^ w->ch[i].bag[k].id ^ (uint32_t)w->ch[i].bag[k].ammo << 8 ^ (uint32_t)w->ch[i].bag[k].dmg << 16) * 16777619u; }
    return h;
}

uint32_t sync_basesum(const World *w) { static World t; t = *w; if (s_base) unlay(&t, s_base); return sync_sum(&t); }

/* ---------------------------------------------------------------- host */
void sync_begin(int i) { Guest *g = &s_g[i]; uint32_t *b = g->base; if (!b) b = malloc(words() * 4); memset(g, 0, sizeof *g); g->base = b; if (b) { memset(b, 0, words() * 4); g->on = g->relight = true; } }
void sync_end(int i) { s_g[i].on = false; }
void sync_sound(int bank, int num, int ch, int vol, int per, int spread)
{
    for (int i = 0; i < GUESTS; i++) if (s_g[i].on && s_g[i].nsnd < 128) s_g[i].snd[s_g[i].nsnd++] = (Snd){ (uint8_t)bank, (uint8_t)num, (uint8_t)ch, (uint8_t)vol, (uint8_t)spread, 0, (int16_t)per };
}
void sync_collect(World *w)
{
    bool any = false;
    for (int i = 0; i < GUESTS; i++) { any |= s_g[i].on; s_g[i].relight |= w->relight; }
    for (int k = 0; k < w->npart; k++) if (w->part[k].born) { w->part[k].born = 0; for (int i = 0; i < GUESTS && any; i++) if (s_g[i].on && s_g[i].npart < EVENTS) s_g[i].part[s_g[i].npart++] = w->part[k]; }
    for (int k = 0; k < MAXSHELL; k++) if (w->shell[k].born) { w->shell[k].born = 0; for (int i = 0; i < GUESTS && any; i++) if (s_g[i].on && s_g[i].nshell < 64) s_g[i].shell[s_g[i].nshell++] = w->shell[k]; }
    for (int k = 0; k < MAXDECAL; k++) if (g_decal[k].born) { g_decal[k].born = 0; for (int i = 0; i < GUESTS && any; i++) if (s_g[i].on && s_g[i].ndec < 32) s_g[i].dec[s_g[i].ndec++] = g_decal[k]; }      /* bullet holes and soot go once, like particles */
}
static uint8_t *put(uint8_t *o, const void *d, size_t n) { if (n) memcpy(o, d, n); return o + n; }
static uint8_t *num(uint8_t *o, uint32_t v) { for (; v > 127; v >>= 7) *o++ = (uint8_t)(v | 128); *o++ = (uint8_t)v; return o; }
bool sync_send(const World *w, int i, const uint8_t who[4], int you, const int leads[4])
{
    Guest *g = &s_g[i]; const size_t n = words(); static uint8_t *raw, *zip; static size_t cap;
    if (!g->on || net_waiting(i) > 60000) return false;                  /* the line is slower than the game: the next frame holds the changes of both */
    if (!s_now) s_now = malloc(n * 4);
    cap = n * 6 + sizeof *g + 256;
    if (!raw) raw = malloc(cap);
    if (!zip) zip = malloc(compressBound((uLong)cap) + 4);
    if (!s_now || !raw || !zip) return false;
    lay(w, s_now);
    uint8_t *o = raw; const int8_t y = (int8_t)you, l[4] = { (int8_t)leads[0], (int8_t)leads[1], (int8_t)leads[2], (int8_t)leads[3] }, r = g->relight;
    o = put(o, who, 4); o = put(o, &y, 1); o = put(o, l, 4); o = put(o, &r, 1); o = put(o, g_mark, 16);
    for (size_t k = 0, from = 0; k < n;) {                               /* so many the same, so many different, their new values */
        while (k < n && s_now[k] == g->base[k]) k++;
        if (k == n) break;
        size_t e = k + 1; while (e < n && (s_now[e] != g->base[e] || (e + 1 < n && s_now[e + 1] != g->base[e + 1]))) e++;
        o = num(o, (uint32_t)(k - from)); o = num(o, (uint32_t)(e - k));
        for (; k < e; k++) { const uint32_t x = s_now[k] ^ g->base[k]; o = put(o, &x, 4); }
        from = k;
    }
    o = num(o, 0); o = num(o, 0);
    o = num(o, (uint32_t)g->nsnd); o = put(o, g->snd, (size_t)g->nsnd * sizeof(Snd));
    o = num(o, (uint32_t)g->npart); o = put(o, g->part, (size_t)g->npart * sizeof(Part));
    o = num(o, (uint32_t)g->nshell); o = put(o, g->shell, (size_t)g->nshell * sizeof(Shell));
    o = num(o, (uint32_t)g->ndec); o = put(o, g->dec, (size_t)g->ndec * sizeof(Decal));
    uLongf z = compressBound((uLong)cap); const uint32_t size = (uint32_t)(o - raw);
    memcpy(zip, &size, 4);
    if (compress2(zip + 4, &z, raw, size, 1) != Z_OK || !net_send(i, M_FRAME, zip, z + 4)) return false;
    uint32_t *t = g->base; g->base = s_now; s_now = t;
    g->nsnd = g->npart = g->nshell = g->ndec = 0; g->relight = false; g_syncbytes += (int)z + 9; g_syncframes++;
    return true;
}
void sync_keys(int i, const Keys *k)
{
    Keys *o = &s_g[i].keys; const uint16_t was = o->keys; const int8_t a = o->gun, b = o->win, c = o->bagy, d = o->bagx;
    *o = *k; s_g[i].held = k->keys; o->keys |= was & ~(K_JUMP | K_RUN);                         /* pressed is pressed, even if it was let go again before the next step */
    #define UNIT(v) ((v) < -1 || (v) > 1 ? 0 : (v))                      /* whatever comes from outside may be nonsense */
    o->gun = UNIT(o->gun); o->bagx = UNIT(o->bagx); o->bagy = UNIT(o->bagy); if (o->win < -1 || (o->win > 2 && (o->win < 10 || o->win > 10 + WIN_STATS))) o->win = 0;
    #undef UNIT
    if (!o->gun) o->gun = a;
    if (!o->win) o->win = b;
    if (!o->bagy) o->bagy = c;
    if (!o->bagx) o->bagx = d;
    if (!(o->mx >= -1 && o->mx <= 1)) o->mx = 0;
    if (!(o->my >= -1 && o->my <= 1)) o->my = 0;
    if (!(fabsf(o->yaw) < 100)) o->yaw = 0;
    if (!(fabsf(o->pitch) < 2)) o->pitch = 0;
    if (o->me < -1 || o->me > 3) o->me = -1;
}
void sync_input(int i, int fig, const Char *c, Input *in, bool *lamp)
{
    Keys *k = &s_g[i].keys; const uint16_t b = k->keys; const bool look = k->me == fig;     /* a view meant for another figure, or sent before the guest knew his own, turns nobody */
    *in = (Input){ .mx = k->mx, .my = k->my, .lookx = look ? remainderf(k->yaw - c->yaw, 6.2831853f) : 0, .looky = look ? k->pitch - c->pitch : 0, .fire = b & K_FIRE, .use = b & K_USE, .jump = b & K_JUMP, .run = b & K_RUN, .reload = b & K_RELOAD, .force = b & K_FORCE,
        .drop = b & K_DROP, .info = b & K_INFO, .load = b & K_LOAD, .gun = k->gun, .win = k->win, .bagy = k->bagy, .bagx = k->bagx };
    *lamp = b & K_LAMP;
    k->gun = k->win = k->bagy = k->bagx = 0; k->keys = s_g[i].held & (K_FIRE | K_JUMP | K_RUN);      /* what is held stays */
}

/* ---------------------------------------------------------------- guest */
static Part s_part[2048]; static Shell s_shell[256]; static int s_npart, s_nshell;
static float s_yaw, s_pitch; static int s_me = -1; static bool s_light, s_cells, s_lamp;
typedef struct { float at[3], to[3]; bool on; } Glide;
static Glide s_gl[4 + MAXMON + MAXBALL + 16]; static float s_turn[4];
void sync_reset(void) { if (!s_base) s_base = malloc(words() * 4); if (s_base) memset(s_base, 0, words() * 4); s_new = false; s_npart = s_nshell = 0; s_me = -1; memset(s_gl, 0, sizeof s_gl); memset(&g_seen, 0, sizeof g_seen); }
static bool get(const uint8_t **p, const uint8_t *e, void *o, size_t n) { if ((size_t)(e - *p) < n) return false; memcpy(o, *p, n); *p += n; return true; }
static bool gnum(const uint8_t **p, const uint8_t *e, uint32_t *v) { *v = 0; for (int s = 0; s < 35; s += 7) { if (*p >= e) return false; const uint8_t b = *(*p)++; *v |= (uint32_t)(b & 127) << s; if (b < 128) return true; } return false; }
bool sync_take(const uint8_t *d, size_t n)
{
    static uint8_t *raw; const size_t cap = words() * 6 + sizeof(Guest) + 256; uint32_t size, same, diff, k; int8_t y, l[4], r; size_t at = 0;
    size_t cells = 0; for (int i = 0; i < CELLREGIONS; i++) cells += (R[i].n + 3) / 4;
    if (!raw) raw = malloc(cap);
    if (!raw || !s_base || n < 5) return false;
    memcpy(&size, d, 4); uLongf got = (uLongf)cap;
    if (size > cap || uncompress(raw, &got, d + 4, (uLong)n - 4) != Z_OK || got != size) return false;
    const uint8_t *p = raw, *e = raw + got;
    if (!get(&p, e, g_seen.who, 4) || !get(&p, e, &y, 1) || !get(&p, e, l, 4) || !get(&p, e, &r, 1) || !get(&p, e, g_mark, 16)) return false;
    g_seen.you = y >= 0 && y < 4 ? y : -1;
    for (int i = 0; i < 4; i++) { g_seen.leads[i] = l[i] >= 0 && l[i] < 4 ? l[i] : -1; if (g_seen.who[i] > 4) g_seen.who[i] = 0; }
    s_light |= r != 0;
    for (;;) {
        if (!gnum(&p, e, &same) || !gnum(&p, e, &diff)) return false;
        if (!diff) break;
        if (same > words() - at || diff > words() - at - same) return false;
        at += same; if (at < cells) s_cells = true;
        for (; diff; diff--, at++) { uint32_t x; if (!get(&p, e, &x, 4)) return false; s_base[at] ^= x; }
    }
    if (!gnum(&p, e, &k) || k > 128) return false;
    for (; k; k--) { Snd s; if (!get(&p, e, &s, sizeof s)) return false; if (s.bank < 3 && s.num < 32 && s.ch < VOICES && s.vol < 64 && s.per > 60) snd_sfx(s.bank, s.num, s.ch, s.vol, s.per, s.spread & 3); }
    if (!gnum(&p, e, &k) || k > EVENTS) return false;
    for (; k; k--) { Part q; if (!get(&p, e, &q, sizeof q)) return false; if (q.life > 0 && q.life <= q.max && q.max < 10 && fabsf(q.size) < 1 && fabsf(q.grow) < 2 && q.ramp < 8 && q.type < 4 && s_npart < 2048) s_part[s_npart++] = q; }
    if (!gnum(&p, e, &k) || k > 64) return false;
    for (; k; k--) { Shell q; if (!get(&p, e, &q, sizeof q)) return false; if (q.kind >= 0 && q.kind <= 4 && s_nshell < 256) s_shell[s_nshell++] = q; }
    if (!gnum(&p, e, &k) || k > 32) return false;
    for (; k; k--) {                                                     /* only what can be: inside the map, a normal along one axis, sizes the game makes */
        Decal q; if (!get(&p, e, &q, sizeof q)) return false;
        const float a = fabsf(q.nx) + fabsf(q.ny) + fabsf(q.nz);
        if (q.x >= 0 && q.x <= MW && q.y >= 0 && q.y <= MW && q.z >= 0 && q.z <= MH && a == 1 && (q.nx == 0 || fabsf(q.nx) == 1) && (q.ny == 0 || fabsf(q.ny) == 1) && (q.nz == 0 || fabsf(q.nz) == 1)
            && q.size >= .04f && q.size <= 1.2f && q.seed >= 0 && q.seed < 1 && q.kind >= 0 && q.kind <= 2) { q.born = 0; decal_add(&q); }
    }
    s_new = g_seen.on = true; g_syncbytes += (int)n + 5; g_syncframes++;
    return true;
}
static void glide(Glide *g, float *x, bool on, bool fresh, float f)      /* x = place of the thing in the world */
{
    if (fresh) memcpy(g->to, x, 12);
    if (!on) { g->on = false; return; }
    if (!g->on || hypotf(hypotf(g->to[0] - g->at[0], g->to[1] - g->at[1]), g->to[2] - g->at[2]) > 1.2f) { memcpy(g->at, g->to, 12); g->on = true; }
    for (int k = 0; k < 3; k++) x[k] = g->at[k] += (g->to[k] - g->at[k]) * f;
}
float sync_yaw(int i) { return s_turn[i & 3]; }
void sync_show(World *w, float dt)
{
    const bool fresh = s_new; const float f = 1 - expf(-dt * 28); Glide *g = s_gl;
    if (!g_seen.on) return;
    if (fresh) {
        const int own = w->monmode; const bool fol = w->follow; unlay(w, s_base); w->monmode = own; w->follow = fol; tame(w); s_new = false;        /* these two belong to one's own games */
        if (s_cells) w->dirty = true;
        if (s_light) w->relight = true;
        s_cells = s_light = false;
        for (int i = 0; i < 4; i++) s_turn[i] = w->ch[i].yaw;
    }
    for (int i = 0; i < 4; i++) glide(g++, &w->ch[i].x, true, fresh, f);
    for (int i = 0; i < MAXMON; i++) glide(g++, &w->mon[i].x, w->mon[i].on, fresh, f);
    for (int i = 0; i < MAXBALL; i++) glide(g++, &w->ball[i].px, w->ball[i].on, fresh, 1);
    for (int i = 0; i < 16; i++) glide(g++, &w->gr[i].x, w->gr[i].on, fresh, f * .5f + .5f);
    for (int i = 0; i < s_npart; i++) if (w->fx && w->npart < MAXPART) w->part[w->npart++] = s_part[i];
    for (int i = 0; i < s_nshell; i++) if (w->fx) w->shell[w->nshell++ % MAXSHELL] = s_shell[i];
    s_npart = s_nshell = 0;
    const int me = g_seen.you;
    if (me >= 0) {                                                       /* one's own view never waits for the host */
        w->active = me;
        if (me != s_me || w->ch[me].dead) { s_me = me; s_yaw = s_turn[me]; s_pitch = w->ch[me].pitch; s_lamp = w->ch[me].lamp; }
        if (fresh) s_lamp = w->ch[me].lamp;
        w->ch[me].yaw = s_yaw; w->ch[me].pitch = s_pitch;
    }
    world_visuals(w, dt);
}
Keys sync_press(World *w, const Input *in)
{
    Keys k = { .me = -1 };
    if (s_me < 0) return k;
    Char *c = &w->ch[s_me];
    if (!c->dead) { s_yaw = remainderf(s_yaw + in->lookx, 6.2831853f); s_pitch = fmaxf(-1.35f, fminf(1.35f, s_pitch + in->looky)); c->yaw = s_yaw; c->pitch = s_pitch; }
    k.mx = in->mx; k.my = in->my; k.yaw = s_yaw; k.pitch = s_pitch; k.me = (int8_t)s_me; k.gun = (int8_t)in->gun; k.win = (int8_t)in->win; k.bagy = (int8_t)in->bagy; k.bagx = (int8_t)in->bagx;
    k.keys = (uint16_t)((in->fire ? K_FIRE : 0) | (in->jump ? K_JUMP : 0) | (in->run ? K_RUN : 0) | (in->use ? K_USE : 0) | (in->reload ? K_RELOAD : 0) | (in->force ? K_FORCE : 0) | (in->drop ? K_DROP : 0) | (in->info ? K_INFO : 0) | (in->load ? K_LOAD : 0));
    if (c->lamp != s_lamp) { s_lamp = c->lamp; k.keys |= K_LAMP; }
    const float m = hypotf(k.mx, k.my); if (m > 1) { k.mx /= m; k.my /= m; }
    return k;
}
