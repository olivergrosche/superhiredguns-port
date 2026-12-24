/* Bag, hand, guns, ammunition, healing. Numbers come from the item table of the original (286 bytes per item):
 * 0/16/32/48 four title lines, 64.. ten info lines of 19 bytes, 254 kind, 255 icon, 256 container, 258 max. damage, 260 weight in grams,
 * 262 flash colour, 264 flash shape, 265 rounds per pull, 266 screen flash, 274 spread or healing, 275.. fire in six directions,
 * 281..283 fitting ammunition, 284 magazine, 285 damage per round. */
#include "hg.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

enum { K_GUN = 0, K_MELEE = 1, K_MINE = 2, K_AMMO = 4, K_FOOD = 5, K_PSI = 12, K_FLAMER = 15, K_LAUNCHER = 16, K_IMMUNE = 18, K_REPAIR = 19, K_GRLAUNCHER = 20, K_GRENADE = 21, K_SENTRY = 23 };
static int w16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static int kind(int id) { const uint8_t *t = item(id); return t ? t[254] : -1; }
bool item_isgun(int id) { int k = kind(id); return id && (k == K_GUN || k == K_FLAMER || k == K_LAUNCHER || k == K_GRLAUNCHER); }

static int count(const Char *c) { int n = 0; while (n < BAG && c->bag[n].id) n++; return n; }
static void take(Char *c, int i)                                    /* remove a slot, the rest moves up */
{
    memmove(&c->bag[i], &c->bag[i + 1], (BAG - 1 - i) * sizeof(Slot));
    memset(&c->bag[BAG - 1], 0, sizeof(Slot));
    int n = count(c);
    if (c->bagpos >= n) c->bagpos = n ? n - 1 : 0;
}
static bool put(Char *c, Slot s)                                    /* into the middle slot, as the original does */
{
    if (c->bag[BAG - 1].id) return false;
    memmove(&c->bag[c->bagpos + 1], &c->bag[c->bagpos], (BAG - 1 - c->bagpos) * sizeof(Slot));
    c->bag[c->bagpos] = s;
    return true;
}
static void weigh(Char *c)
{
    uint32_t g = 0;
    for (int i = -1; i < BAG; i++) {
        Slot s = i < 0 ? c->hand : c->bag[i];
        const uint8_t *t = item(s.id);
        if (!t) continue;
        int k = t[254];
        g += (uint32_t)w16(t + 260) * ((k == K_AMMO || k == K_GRENADE || k == K_SENTRY) && s.ammo ? s.ammo : 1);
    }
    if (c->feathert > 0) g = 0;
    c->weight = g;
    c->heavy = g / 140 > (uint32_t)c->physique;
}
void items_weigh(Char *c) { weigh(c); }
void items_take1(Char *c, int i) { take(c, i); }
bool items_has(const Char *c, int id)
{
    if (!id) return false;
    if (c->hand.id == id) return true;
    for (int i = 0; i < BAG; i++) if (c->bag[i].id == id) return true;
    return false;
}
bool items_key(Char *c, int id)
{
    if (c->hand.id == id) { memset(&c->hand, 0, sizeof c->hand); weigh(c); return true; }
    for (int i = 0; i < BAG; i++) if (c->bag[i].id == id) { take(c, i); weigh(c); return true; }
    return false;
}

void items_start(World *w)                                          /* original stats and equipment of the four */
{
    for (int i = 0; i < 4; i++) {
        Char *c = &w->ch[i];
        const uint8_t *d = data_char(g_team[i], 0);
        memcpy(c->title, d + 132, 16); c->title[16] = 0;
        c->sex = d[177]; c->race = d[178]; c->cls = d[179];
        c->fitness = w16(d + 180); c->physique = w16(d + 182); c->agility = w16(d + 184); c->experience = w16(d + 186);
        c->hand = (Slot){ d[192], d[193], d[194], 0 };
        int n = 0;
        for (int k = 0; k < 9; k++) if (d[196 + k * 4]) c->bag[n++] = (Slot){ d[196 + k * 4], d[197 + k * 4], d[198 + k * 4], 0 };
        c->steptone = w16(d + 188); c->paintone = w16(d + 190);
        weigh(c);
    }
}

static bool container(uint32_t c) { return (c & C_AUX) && AUXT(c) >= 2 && AUXT(c) <= 7; }          /* 7 = a fallen character */
static bool nextof(World *w, int who, int cell)
{
    Char *c = &w->ch[who];
    Slot s = c->hand;
    if (s.id) memset(&c->hand, 0, sizeof s); else if (c->bag[0].id) { s = c->bag[0]; take(c, 0); } else return false;
    w->L.c3[cell] = (w->L.c3[cell] & ~0xFFFFFFu) | s.id | (uint32_t)s.dmg << 8 | (uint32_t)s.ammo << 16;
    return true;
}
void items_body(World *w, int who, int cell)
{
    w->L.c[cell] = (w->L.c[cell] & ~M_AUX) | C_AUX | 7u << 28; w->L.c2[cell] = (w->L.c2[cell] & ~0xFF000u) | (uint32_t)who << 12; w->L.c3[cell] &= ~0xFFFFFFu; w->dirty = true;
    nextof(w, who, cell);
}
int items_near(const World *w, const Char *c)
{
    int best = -1, x0 = (int)floorf(c->x), y0 = (int)floorf(c->y), z = (int)floorf(c->z + .3f);
    float bd = 1.15f;
    for (int y = y0 - 1; y <= y0 + 1; y++) for (int x = x0 - 1; x <= x0 + 1; x++) {
        if (!in3(x, y, z)) continue;
        uint32_t q = w->L.c[idx3(x, y, z)];
        if (!container(q) || !(w->L.c3[idx3(x, y, z)] & 255)) continue;
        float dx = x + .5f - c->x, dy = y + .5f - c->y, d = hypotf(dx, dy), ahead = d > .01f ? (dx * sinf(c->yaw) - dy * cosf(c->yaw)) / d : 1;
        if (d > .45f && ahead < .5f) continue;                      /* under the feet or in front of you */
        if (d > .75f) {                                             /* not through a wall */
            bool wall = false;
            for (float t = .1f; t < .95f; t += .1f) if (solidpt(w, c->x + dx * t, c->y + dy * t, c->z + .45f)) wall = true;
            if (wall) continue;
        }
        if (d < bd) { bd = d; best = idx3(x, y, z); }
    }
    return best;
}
bool items_cantake(const World *w, const Char *c, int cell)         /* otherwise the key is free for buttons, doors and blocks */
{
    if (c->heavy || (mine_at(w, cell) && cell != c->lastcell)) return false;
    return !c->bag[BAG - 1].id;                                 /* the same test as in put() */
}
static bool pickup(World *w, Char *c, int cell)
{
    uint32_t q = w->L.c3[cell];
    if (c->heavy) { c->tooheavy = 3; return false; }
    if (mine_at(w, cell) && cell != c->lastcell) return false;             /* it is armed */
    if (!container(w->L.c[cell])) return false;                            /* elsewhere these bits mean something else, for a teleporter its target */
    if (!put(c, (Slot){ q & 255, q >> 8 & 255, q >> 16 & 255, 1 })) { c->noroom = 3; return false; }
    w->L.c3[cell] &= ~0xFFFFFFu; w->dirty = true;
    if (AUXT(w->L.c[cell]) == 7) nextof(w, w->L.c2[cell] >> 12 & 3, cell); else w->L.c[cell] &= ~M_AUX;
    weigh(c);
    for (int i = 0; i < 14 && w->fx; i++) padd(w, 0, cell % AREA % MW + .3f + frnd() * .4f, cell % AREA / MW + .3f + frnd() * .4f, c->z + .05f + frnd() * .3f, 0, 0, .3f + frnd() * .5f, .3f + frnd() * .3f, .012f, i & 1 ? 1 : 17);
    return true;
}
static void drop(World *w, Char *c)                                 /* in the bag window the middle slot, otherwise what is in hand */
{
    int cell = idx3((int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z + .3f));
    Slot *s = c->win == WIN_STORE ? &c->bag[c->bagpos] : &c->hand;
    if (!item(s->id) || cell < 0 || cell >= CELLS) return;
    uint32_t q = w->L.c[cell];
    if (q & (C_AUX | C_BLOCK)) { c->noroom = 3; return; }
    if (!(q & C_FLOOR) && !(cell >= AREA && (w->L.c[cell - AREA] & C_BLOCK))) return;
    int box = item(s->id)[256];
    if (box < 2 || box > 6) box = 2;
    w->L.c[cell] = q | C_AUX | (uint32_t)box << 28;
    w->L.c3[cell] = (w->L.c3[cell] & ~0xFFFFFFu) | s->id | s->dmg << 8 | s->ammo << 16;
    w->dirty = true;
    if (c->win == WIN_STORE) take(c, c->bagpos); else memset(s, 0, sizeof *s);
    weigh(c);
}
static void equip(Char *c)                                          /* bag -> hand, what was in hand takes its place */
{
    Slot s = c->bag[c->bagpos], h = c->hand;
    if (!s.id) return;
    c->hand = s;
    if (h.id) { c->bag[c->bagpos] = h; c->swapdir = 2; } else { take(c, c->bagpos); c->swapdir = 1; }
    c->swapt = .24f; c->reload = 0; weigh(c);
}
static void unequip(Char *c) { if (c->hand.id && put(c, c->hand)) { memset(&c->hand, 0, sizeof c->hand); c->swapdir = -1; c->swapt = .24f; c->reload = 0; } }
/* Quick change without opening the bag: the guns go round in the order of the bag; the grenades come after the last one, that is before the round begins again with the gun of the lowest number.
 * So nobody has one in the hand by accident in the middle of a fight. */
static void nextgun(Char *c, int dir)
{
    const int n = count(c); int to = -1, bomb = -1, first = item_isgun(c->hand.id) ? c->hand.id : 255;
    for (int k = 0; k < n; k++) {
        const int i = dir > 0 ? k : n - 1 - k, id = c->bag[i].id;
        if (item_isgun(id)) { if (to < 0) to = i; if (id < first) first = id; } else if (kind(id) == K_GRENADE && bomb < 0) bomb = i;
    }
    if (bomb >= 0 && kind(c->hand.id) != K_GRENADE && (to < 0 || (item_isgun(c->hand.id) && (dir > 0 ? c->bag[to].id : c->hand.id) == first))) to = bomb;
    if (to < 0) return;
    Slot s = c->bag[to], h = c->hand;
    take(c, to);
    if (h.id) {                                                     /* behind the last or before the first, so that every gun gets its turn */
        if (dir > 0) c->bag[count(c)] = h;
        else { memmove(&c->bag[1], &c->bag[0], (BAG - 1) * sizeof(Slot)); c->bag[0] = h; }
    }
    c->hand = s; c->reload = 0; c->cool = .15f; weigh(c);
}

int item_reserve(const Char *c)
{
    const uint8_t *t = item(c->hand.id);
    int n = 0;
    if (!t || !item_isgun(c->hand.id)) return 0;
    for (int i = 0; i < BAG; i++) for (int k = 281; k < 284; k++) if (t[k] && c->bag[i].id == t[k]) { n += c->bag[i].ammo; break; }
    return n;
}
/* what a gun throws out, from its ammunition in the original table: -1 nothing (lasers, stunners, flamers, rockets) */
static int casekind(int id)
{
    switch (id) {
    case 10: case 11: case 16: case 18: return 0;               /* pistols and the revolver */
    case 7: case 14: case 25: return 1;                         /* 9 mm long guns */
    case 4: case 12: case 13: return 2;                         /* .44 machine guns */
    case 15: case 17: case 20: return 3;                        /* 18 bore */
    case 26: return 4;                                          /* 40 mm grenades */
    }
    return -1;
}
static bool keepscases(int id) { return id == 16 || id == 17; }  /* the revolver and the double-barrelled gun are emptied by hand */
void items_reload(World *w, Char *c)
{
    const uint8_t *t = item(c->hand.id);
    if (!t || !item_isgun(c->hand.id) || c->reload > 0 || c->hand.ammo >= t[284]) return;
    if (!item_reserve(c)) { c->noammo = 3; return; }
    if (t[281] == 49) snd_sfx(SB_EXTRA, 25, vgun((int)(c - w->ch)), 63, 271, SP_NONE); else snd_sfx(SB_FAST, 4, vgun((int)(c - w->ch)), 63, 380, SP_NONE);
    if (keepscases(c->hand.id)) for (int i = c->hand.ammo; i < t[284] && i < 12; i++) eject(w, (int)(c - w->ch), casekind(c->hand.id), true);
    c->reloadmax = c->reload = .55f + fminf(.65f, w16(t + 260) / 12000.f);      /* heavy guns take longer */
}
static void loaded(Char *c)                                         /* end of the reloading time: clips in the order of the table, rest stays in the bag */
{
    const uint8_t *t = item(c->hand.id);
    if (!t) return;
    for (int k = 281; k < 284; k++) for (int i = 0; i < BAG && c->hand.ammo < t[284]; i++) {
        if (!t[k] || c->bag[i].id != t[k]) continue;
        int need = t[284] - c->hand.ammo, have = c->bag[i].ammo ? c->bag[i].ammo : t[284];
        if (have <= need) { c->hand.ammo += have; take(c, i); i--; } else { c->bag[i].ammo = have - need; c->hand.ammo += need; }
    }
    weigh(c);
}

static void bang(int who, const uint8_t *t)               /* big memory: own sample for the gun, otherwise one of the common ones */
{
    if (w16(t + 270)) snd_sfx(SB_EXTRA, w16(t + 270), vgun(who), 63, w16(t + 272), SP_NONE);
    else if (t[267]) snd_sfx(SB_FAST, t[267], vgun(who), 63, w16(t + 268), SP_NONE);
}
static void click(int who, const uint8_t *t) { if (t && t[281] == 49) snd_sfx(SB_EXTRA, 18, vgun(who), 63, 180, SP_NONE); else snd_sfx(SB_FAST, 3, vgun(who), 63, 360, SP_NONE); }
int item_breath(const Char *c) { return c->race == 1 ? 1 << 20 : c->physique * (c->fitness / 655) / 400; }      /* seconds; machines do not breathe */
static void flash(Char *c, const uint8_t *t)
{
    c->fireanim = t[264]; c->fireframe = (c->fireframe + 1) % 5; c->firecol = w16(t + 262); c->fireshow = .055f; c->recoil = 1;
    c->firex = t[274] ? (int)((frnd() * 2 - 1) * fminf(t[274], 24)) : 0;
}
static bool heal(World *w, Char *c, const uint8_t *t)
{
    bool mech = c->race == 1 || c->race == 4;
    if ((t[254] == K_FOOD && mech) || (t[254] == K_REPAIR && !mech)) { c->invalidt = 3; return false; }
    c->fitness = (int)fminf(65535, c->fitness + w16(t + 274)); c->poison = 0; g_mark[c - w->ch] = 0;
    c->flash = 1; c->flashcol[0] = .1f; c->flashcol[1] = .8f; c->flashcol[2] = .25f;
    for (int i = 0; i < 24 && w->fx; i++) padd(w, 0, c->x + (frnd() - .5f) * .6f, c->y + (frnd() - .5f) * .6f, c->z + frnd() * .5f, 0, 0, .4f + frnd() * .5f, .5f + frnd() * .5f, .012f, 8);
    return true;
}
bool items_socket(World *w, int who)                                /* $149b6: style 4 is the spaceport, its eggs are the places for the four rings */
{
    Char *c = &w->ch[who];
    int x0 = (int)floorf(c->x), y0 = (int)floorf(c->y), z = (int)floorf(c->z + .3f);
    if (hatches(&w->L)) return false;                                   /* where eggs hatch, they are no sockets */
    for (int y = y0 - 1; y <= y0 + 1; y++) for (int x = x0 - 1; x <= x0 + 1; x++) {
        if (!in3(x, y, z)) continue;
        int i = idx3(x, y, z), n = w->L.c2[i] >> 12 & 255;
        if ((w->L.c[i] & (0xF0000000u | C_AUX)) != C_AUX || n < 1 || n > 4 || hypotf(x + .5f - c->x, y + .5f - c->y) > 1.25f) continue;
        for (int k = -1; k < BAG; k++) {
            int id = k < 0 ? c->hand.id : c->bag[k].id;
            if (kind(id) != 22 || item(id)[274] != n) continue;
            if (k < 0) memset(&c->hand, 0, sizeof c->hand); else take(c, k);
            weigh(c); w->L.c[i] |= 1u << 28; w->dirty = true; w->rings++;
            snd_sfx(SB_EXTRA, 17, V_MISC, 63, 136, SP_NONE); snd_sfx(SB_CHIP, 4, V_DOOR, 63, 568, SP_NONE);
            light(w, x + .5f, y + .5f, z + .5f, 1, 2.4f, 4, 5, 1.2f);
            for (int q = 0; q < 80 && w->fx; q++) padd(w, 0, x + frnd(), y + frnd(), z + frnd() * .6f, 0, 0, .3f + frnd(), .4f + frnd() * .8f, .018f, q & 1 ? 17 : 1);
            if (w->rings == 4) talk(w, 25, who);
            return true;
        }
        return true;
    }
    return false;
}
bool items_take(World *w, Char *c, int cell) { return pickup(w, c, cell); }
bool items_selfheal(World *w, Char *c)                             /* eats or repairs what is in the bag, takes the antidote or uses a healing power */
{
    bool mech = c->race == 1 || c->race == 4;
    int who = (int)(c - w->ch);
    if (c->poison) {
        if (psi_bag(w, who, 107)) return true;
        for (int i = 0; i < BAG && !mech; i++) { const uint8_t *t = item(c->bag[i].id); if (t && t[254] == K_IMMUNE) { c->poison = 0; c->immunet = w16(t + 274) / 50.f; take(c, i); weigh(c); return true; } }
    }
    for (int i = 0; i < BAG; i++) {
        const uint8_t *t = item(c->bag[i].id);
        if (!t || t[254] != (mech ? K_REPAIR : K_FOOD) || !w16(t + 274)) continue;
        if (!heal(w, c, t)) return false;
        take(c, i); weigh(c);
        return true;
    }
    return psi_bag(w, who, 108);
}
bool items_rearm(Char *c)
{
    Slot h = c->hand;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < BAG; i++) {
        if (!item_isgun(c->bag[i].id)) continue;
        Slot s = c->bag[i];
        c->hand = s;
        if (!(pass ? item_reserve(c) > 0 : s.ammo > 0)) { c->hand = h; continue; }
        if (h.id) c->bag[i] = h; else take(c, i);
        c->swapt = .3f;
        return true;
    }
    return false;
}

bool g_friendly, g_autoload;
bool item_eatable(int id) { int k = kind(id); return id && (k == K_FOOD || k == K_REPAIR || k == K_IMMUNE); }
static void glint(Char *c, const uint8_t *t) { if (t[266]) { c->flash = t[266] == 1 ? .3f : .6f; for (int k = 0; k < 3; k++) c->flashcol[k] = PAL[t[266] & 31][k] / 255.f; } }      /* the colour the original fills the view with */
static bool consume(World *w, int who, int i)                       /* straight from the bag; false = nothing of that kind */
{
    Char *c = &w->ch[who];
    const uint8_t *t = item(c->bag[i].id);
    const bool mech = c->race == 1 || c->race == 4;
    if (!t || !item_eatable(c->bag[i].id)) return false;
    if (t[254] == K_IMMUNE) {
        if (mech) { c->invalidt = 3; return true; }
        c->poison = 0; c->immunet = w16(t + 274) / 50.f; glint(c, t);
    } else {
        if (c->fitness >= 65535 && !c->poison && (t[254] == K_REPAIR) == mech) { say(w, mech ? "KEIN SCHADEN ZU REPARIEREN" : "SCHON GANZ GESUND"); return true; }       /* not wasted */
        if (!heal(w, c, t)) return true;
    }
    take(c, i); weigh(c);
    return true;
}
static void trigger(World *w, int who, bool pull, bool hold)
{
    Char *c = &w->ch[who];
    const uint8_t *t = item(c->hand.id);
    if (!t) { if (pull) { c->noammo = 2; click(who, NULL); } return; }
    int k = t[254], dur = (int8_t)t[265];
    if (!hold && c->burst <= 0) c->series = 0;                      /* trigger released: the next round starts a new sound */
    if (c->reload > 0 || c->cool > 0) return;
    if (!item_isgun(c->hand.id)) {
        if (!pull) return;
        if (k == K_FOOD || k == K_REPAIR) { if (heal(w, c, t)) { memset(&c->hand, 0, sizeof c->hand); weigh(c); } }
        else if (k == K_GRENADE) { launch(w, who, 0, 4.2f, 0); c->cool = .5f; if (c->hand.ammo > 1) c->hand.ammo--; else memset(&c->hand, 0, sizeof c->hand); weigh(c); }
        else if (k == K_IMMUNE) { if (c->race == 1 || c->race == 4) c->invalidt = 3; else { c->poison = 0; c->immunet = w16(t + 274) / 50.f; glint(c, t); memset(&c->hand, 0, sizeof c->hand); weigh(c); } }
        else if (k == K_PSI) {
            int id = c->hand.id;
            if (!c->hand.ammo) memset(&c->hand, 0, sizeof c->hand);
            else if (psi_cast(w, who, id)) { bang(who, t); glint(c, t); c->recoil = 1; if (c->hand.id == id && !--c->hand.ammo) memset(&c->hand, 0, sizeof c->hand); weigh(c); }
            c->cool = .5f;
        }
        else if (k == K_MINE) { c->hand.id = t[282]; c->cool = .4f; snd_sfx(SB_CHIP, 7, vgun(who), 40, 182, SP_NONE); }
        else if (k == 13) { drop(w, c); c->cool = .4f; }
        else if (k == K_SENTRY) { if (sentry_place(w, who)) { if (c->hand.ammo > 1) c->hand.ammo--; else memset(&c->hand, 0, sizeof c->hand); weigh(c); } c->cool = .5f; }
        return;
    }
    bool autom = k == K_FLAMER || dur >= 3;
    if (!(pull || (autom && hold) || c->burst > 0)) return;
    if (!c->hand.ammo) { c->burst = 0; if (pull) { click(who, t); if (!item_reserve(c)) c->noammo = 2; else if (g_autoload || !w->human[who]) items_reload(w, c); } c->series = 0; return; }
    if (pull) c->series = 0;
    c->hand.ammo--;
    if (k == K_FLAMER ? c->series % 21 == 0 : c->series % (autom ? dur : dur == 2 ? 2 : 1) == 0) bang(who, t);      /* one sound per burst, as long as the flash of the original lasts */
    c->series++;
    flash(c, t);
    float spread = t[274] / 120.f * (k == K_GUN && dur >= 5 ? .22f : .3f);
    if (k == K_FLAMER) { flame(w, who, t[275]); c->cool = .09f; c->fireanim = 0; return; }
    if (k == K_GRLAUNCHER) { eject(w, who, 4, false); launch(w, who, 1, 8.5f, 0); c->cool = .45f; return; }
    if (k == K_LAUNCHER) { launch(w, who, t[276] ? 3 : 2, t[276] ? 7 : 10, c->firecol); c->cool = .8f; c->shake = .5f; return; }
    if (pull && dur == 2) c->burst = 2;
    if (c->burst > 0) c->burst--;
    int pellets = c->hand.id == 17 ? 7 : 1;                         /* the double-barrelled gun scatters */
    if (casekind(c->hand.id) >= 0 && !keepscases(c->hand.id)) eject(w, who, casekind(c->hand.id), false);
    const bool real = t[264] == 1 && w16(t + 270) != 24 && t[267] != 8 && t[267] != 9;       /* rounds, not energy */
    for (int i = 0; i < pellets; i++) shoot(w, who, pellets > 1 ? .075f : spread, t[285] * 512.f / pellets, c->firecol, real ? (i == 0 ? 1 : 2) : 0);
    c->cool = autom ? .08f : c->burst > 0 ? .07f : t[285] >= 100 ? .42f : .2f;       /* 12.5 rounds per second like the original's flash */
}

void items_step(World *w, int who, const Input *in, bool human, float dt)
{
    Char *c = &w->ch[who];
    float *T[] = { &c->noammo, &c->noroom, &c->tooheavy, &c->lockt, &c->usedt, &c->blockedt, &c->invalidt, &c->fireshow, &c->swapt };
    for (int i = 0; i < (int)(sizeof T / sizeof *T); i++) *T[i] = fmaxf(0, *T[i] - dt);
    c->scrollpx *= expf(-dt * 22);
    if (c->reload > 0 && (c->reload -= dt) <= 0) { c->reload = 0; loaded(c); }
    if (c->underwater) {                                            /* $1a648, once a second: strength and health decide how long the air lasts */
        int was = (int)c->air, now = (int)(c->air += dt);
        if (c->aqua == 97) c->air = 0;
        else if (now > was && now > item_breath(c)) player_hurt(w, who, now * 200);
        if (c->dead) return;
    } else c->air = 0;
    if (!human) return;
    c->cool = fmaxf(0, c->cool - dt);
    if (in->win) { int was = c->win; c->win = in->win > 9 ? (c->win == in->win - 10 ? WIN_VIEW : in->win - 10) : in->win < 0 ? WIN_VIEW : in->win == 2 ? (c->win + 1) % 3 + 1 : c->win % 3 + 1;       /* 1 and 2: round through the three tabs, never shut */ c->info = false; if (c->win == WIN_MAP && was != WIN_MAP) snd_sfx(SB_EXTRA, 5, vbody(who), 63, 360, SP_NONE); }
    if (c->win == WIN_STORE) {
        int n = count(c);
        if (in->bagy < 0 && c->bagpos > 0) { c->bagpos--; c->scrollpx = -14; }
        if (in->bagy > 0 && c->bagpos + 1 < n + (c->hand.id && n && n < BAG)) { c->bagpos++; c->scrollpx = 14; }
        if (in->bagx > 0) { if (c->bag[c->bagpos].id) equip(c); else unequip(c); }                  /* the empty place at the end takes what is in the hand */
        if (in->bagx < 0) unequip(c);
        if (in->info) c->info = !c->info;
    } else if (in->gun) nextgun(c, in->gun);
    if (in->drop) drop(w, c);
    if (in->reload || in->load) items_reload(w, c);
    int cell = items_near(w, c);
    c->usewait = fmaxf(0, c->usewait - dt);
    if (in->use && cell >= 0) { if (pickup(w, c, cell)) c->usewait = .3f; }
    else if (cell >= 0 && !c->heavy && hypotf(cell % AREA % MW + .5f - c->x, cell % AREA / MW + .5f - c->y) < .42f) {
        int id = w->L.c3[cell] & 255;                               /* ammunition for a gun you carry is picked up by walking over it */
        bool fits = false;
        for (int i = -1; i < BAG && !fits; i++) { int g = i < 0 ? c->hand.id : c->bag[i].id; const uint8_t *t = item(g); if (item_isgun(g)) for (int k = 281; k < 284; k++) if (t[k] == id) fits = true; }
        if (fits && kind(id) != K_GRENADE && count(c) < BAG - 1) { int keep = c->bagpos; c->bagpos = count(c); pickup(w, c, cell); c->bagpos = keep; }
    }
    if (c->win != WIN_STORE) trigger(w, who, in->fire && !c->trig, in->fire);
    else if (in->fire && !c->trig && !consume(w, who, c->bagpos) && item_eatable(c->hand.id)) trigger(w, who, true, true);      /* open bag: the thing chosen in the list, or the food in the hand; nothing goes off by mistake */
    c->trig = in->fire;
}

bool items_test(char *out, size_t n, World *w)                      /* every gun: fire the magazine, reload, compare with the table; then pick up and drop */
{
    int guns = 0, bad = 0, flashes = 0;
    Char *c = &w->ch[0];
    Input in;
    for (int id = 1; id <= ITEMS; id++) {
        const uint8_t *t = item(id);
        if (!item_isgun(id)) continue;
        guns++;
        memset(c->bag, 0, sizeof c->bag); c->bagpos = 0; c->reload = c->cool = 0; c->burst = 0; c->trig = false;
        c->hand = (Slot){ id, 0, t[284], 0 };
        c->bag[0] = (Slot){ t[281], 0, 250, 0 }; c->bag[1] = (Slot){ t[281], 0, 250, 0 };
        int total = t[284] + 500, shots = 0;
        memset(&in, 0, sizeof in);
        for (int f = 0; f < 60 * 120 && c->hand.ammo; f++) { in.fire = f & 1; int a = c->hand.ammo; items_step(w, 0, &in, true, 1 / 60.f); shots += a - c->hand.ammo; if (c->fireshow > 0 && c->fireanim == t[264] && c->firecol == w16(t + 262)) flashes |= 1 << t[264]; w->npart = 0; for (int g = 0; g < 16; g++) w->gr[g].on = false; }
        bool ok = shots == t[284];
        in.fire = false; in.reload = true; items_step(w, 0, &in, true, 1 / 60.f); in.reload = false;
        for (int f = 0; f < 120; f++) items_step(w, 0, &in, true, 1 / 60.f);
        ok &= c->hand.ammo == t[284] && c->hand.ammo + item_reserve(c) == total - shots;
        if (!ok) { bad++; printf("  Waffe %d: %d von %d Schuss, danach %d + %d\n", id, shots, t[284], c->hand.ammo, item_reserve(c)); }
    }
    items_start(w);
    memset(c->bag, 0, sizeof c->bag); c->bagpos = 0; weigh(c);
    int cell = -1;
    for (int i = 0; i < CELLS && cell < 0; i++) if (container(w->L.c[i]) && (w->L.c3[i] & 255) && !(w->L.c[i] & C_BLOCK)) cell = i;
    bool pick = false, dr = false;
    if (cell >= 0) {
        int id = w->L.c3[cell] & 255;
        c->x = cell % AREA % MW + .5f; c->y = cell % AREA / MW + .5f; c->z = cell / AREA;
        memset(&in, 0, sizeof in); in.use = true; items_step(w, 0, &in, true, 1 / 60.f);
        pick = c->bag[0].id == id && !container(w->L.c[cell]);
        in.use = false; in.drop = true; c->win = WIN_STORE; items_step(w, 0, &in, true, 1 / 60.f); c->win = WIN_VIEW;
        dr = !c->bag[0].id && container(w->L.c[cell]) && (int)(w->L.c3[cell] & 255) == id;
    }
    snprintf(out, n, "%d Schusswaffen, %d falsch, Feuerformen %s%s%s, aufheben %s, ablegen %s", guns, bad, flashes & 2 ? "1" : "-", flashes & 4 ? "2" : "-", flashes & 8 ? "3" : "-", pick ? "ok" : "FEHL", dr ? "ok" : "FEHL");
    return !bad && pick && dr;
}
