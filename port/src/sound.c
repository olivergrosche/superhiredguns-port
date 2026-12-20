/* Amiga sound: a model of the Paula chip (four DMA channels, sample and hold, hard left/right, analogue filters of the A500),
 * the song player (MED, format MMD0) and the effect routine, both following the 68000 code of the original program step by step.
 * port/tests/soundtest.c runs the original code in a 68000 emulator next to this file and compares every register write. */
#include "hg.h"
#include "sound.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define PAULA 3546895.0                         /* PAL: clock of the sound chip */
#define CIA 709379.0                            /* PAL: clock of the timer that drives the songs */
enum { OS = 4 };                                /* inner oversampling */

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int u16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static const int8_t ZERO[4];                    /* "chip memory address 0" of the original: silence */

/* ---------------------------------------------------------------- chip */
void paula_reset(Paula *p) { memset(p, 0, sizeof *p); p->n = 4; for (int i = 0; i < VOICES; i++) { p->ch[i].per = 428; p->ch[i].loc = ZERO; p->ch[i].len = 1; } }

static void fetch(PChan *c)                     /* next byte; at the end of the block the registers are taken over again */
{
    if (c->left <= 0) { c->ptr = c->loc; c->left = c->len * 2; if (c->left <= 0) { c->ptr = ZERO; c->left = 2; } }
    c->out = *c->ptr++; c->left--;
}
void paula_dma(Paula *p, int i, bool on)
{
    PChan *c = &p->ch[i];
    if (on && !c->dma) { c->left = 0; fetch(c); c->phase = c->per; }
    c->dma = on;                                /* switched off, the output keeps its last value */
}

static double lowpass(double f, double rate) { return 1 - exp(-2 * 3.14159265358979 * f / rate); }
static void led_coeff(Paula *p, double rate)    /* the switchable filter: 12 dB per octave, 3090 Hz, Q 0.66 */
{
    double w = 2 * 3.14159265358979 * 3090.5 / rate, a = sin(w) / (2 * .660225), c = cos(w), n = 1 + a;
    p->b0 = (1 - c) / 2 / n; p->b1 = (1 - c) / n; p->b2 = p->b0; p->a1 = -2 * c / n; p->a2 = (1 - a) / n;
}

enum { TAPS = 64 };
static float s_fir[TAPS];
static void mkfir(void)                         /* from four times the rate down to the output rate */
{
    double s = 0;
    for (int i = 0; i < TAPS; i++) {
        double x = i - (TAPS - 1) / 2., w = .42 - .5 * cos(2 * 3.14159265358979 * i / (TAPS - 1)) + .08 * cos(4 * 3.14159265358979 * i / (TAPS - 1)), c = .92 / OS;
        double v = (fabs(x) < 1e-9 ? c : sin(3.14159265358979 * x * c) / (3.14159265358979 * x)) * w;
        s_fir[i] = (float)v; s += v;
    }
    for (int i = 0; i < TAPS; i++) s_fir[i] /= (float)s;
}

/* n frames, left and right, -1..1 for one channel at full volume = 0.5 */
void paula_render(Paula *p, float *o, int n, double rate, void (*tick)(void *), void *arg)
{
    const double R = rate * OS, STEP = PAULA / R, K = lowpass(p->a1200 ? 34000 : 4421, R), HP = lowpass(5.2, rate);
    if (!s_fir[TAPS / 2]) mkfir();
    if (p->lastrate != R) { p->lastrate = R; led_coeff(p, R); }
    for (int f = 0; f < n; f++) {
        for (int q = 0; q < OS; q++) {
            double v[2] = { 0, 0 };
            if (tick && (p->tickleft -= CIA / R) <= 0) { tick(arg); p->tickleft += p->tickper > 1 ? p->tickper : 14000; }
            for (int i = 0; i < p->n; i++) {
                PChan *c = &p->ch[i];
                if (c->wait <= 0 && (!c->vol || (!c->out && (!c->dma || (c->loc == ZERO && c->ptr >= ZERO && c->ptr <= ZERO + 4))))) continue;     /* silent */
                double left = STEP, sum = 0;
                if (c->wait > 0 && (c->wait -= 1) <= 0) {                           /* the DMA start of the original comes a moment after the stop */
                    paula_dma(p, i, true); c->loc = c->loc2; c->len = c->len2;
                }
                if (c->dma) while (left > 0) {
                    double t = c->phase < left ? c->phase : left;
                    sum += c->out * t; c->phase -= t; left -= t;
                    if (c->phase <= 1e-9) { fetch(c); c->phase += c->per < 113 ? 113 : c->per; }    /* faster than 113 the chip cannot fetch */
                } else sum = c->out * STEP;
                v[(i & 3) == 1 || (i & 3) == 2] += sum / STEP * (c->vol > 64 ? 64 : c->vol);
            }
            for (int s = 0; s < 2; s++) {
                PSide *d = &p->side[s];
                d->lp += (v[s] - d->lp) * K;
                double x = d->lp;
                if (p->led) { double y = p->b0 * x + p->b1 * d->x1 + p->b2 * d->x2 - p->a1 * d->y1 - p->a2 * d->y2; d->x2 = d->x1; d->x1 = x; d->y2 = d->y1; d->y1 = y; x = y; }
                else { d->x2 = d->x1 = d->y2 = d->y1 = x; }
                d->h[p->pos] = d->h[p->pos + TAPS] = (float)x;
            }
            p->pos = (p->pos + 1) % TAPS;
        }
        for (int s = 0; s < 2; s++) {
            PSide *d = &p->side[s];
            const float *h = d->h + p->pos;
            double x = 0;
            for (int i = 0; i < TAPS; i++) x += h[i] * s_fir[i];
            d->hp += (x - d->hp) * HP;
            o[f * 2 + s] += (float)((x - d->hp) / 16384.);
        }
    }
}

/* register writes of both players go through here, so that the test can listen */
void (*snd_trace)(int chan, int reg, const void *loc, int value);
static void reg(Paula *p, int i, int r, const int8_t *loc, int v)
{
    PChan *c = &p->ch[i];
    if (snd_trace) snd_trace(i, r, loc, v);
    if (r == R_LOC) { if (c->wait > 0) c->loc2 = loc; else c->loc = loc; }
    else if (r == R_LEN) { if (c->wait > 0) c->len2 = v; else c->len = v; }
    else if (r == R_PER) c->per = v;
    else if (r == R_VOL) c->vol = v & 127;
    else if (r == R_OFF) { paula_dma(p, i, false); c->wait = 0; }
    else if (r == R_ON) { c->loc2 = c->loc; c->len2 = c->len; c->wait = v; }        /* v = delay in inner samples; the following loop values are parked */
}

/* ---------------------------------------------------------------- songs: MMD0, program address $e358 and $e6d4 ff. */
static const int8_t VIB[32] = { 0,25,49,71,90,106,117,125,127,125,117,106,90,71,49,25,0,-25,-49,-71,-90,-106,-117,-125,-127,-125,-117,-106,-90,-71,-49,-25 };
static const uint16_t PER[72] = { 856,808,762,720,678,640,604,570,538,508,480,453,428,404,381,360,339,320,302,285,269,254,240,226,214,202,190,180,170,160,151,143,135,127,120,113,
    214,202,190,180,170,160,151,143,135,127,120,113,214,202,190,180,170,160,151,143,135,127,120,113,214,202,190,180,170,160,151,143,135,127,120,113 };
static const uint16_t SLOW[10] = { 2417,4833,7250,9666,12083,14500,16916,19332,21436,24163 };

static void settempo(Med *m, int t) { m->p->tickper = t <= 10 ? SLOW[t > 0 ? t - 1 : 0] : 470000 / t; }
static int period(int d) { return d >= 0 && d < 72 ? PER[d] : 113; }

static void playnote(Med *m, int i, int note, int vol, int inum)
{
    MTrk *t = &m->t[i];
    const uint8_t *ins = m->song + t->ins * 8, *smp = m->mod + u32(m->smpl + inum * 4);
    int8_t d = (int8_t)(note + (int8_t)m->song[0x2fe] + (int8_t)ins[7]);
    if (i < 4) reg(m->p, i, R_OFF, NULL, 0);
    t->fade = 0; t->decay = t->idecay; t->viboff = 0; m->on |= 1 << i;
    d -= 1;
    while (d < 0) d += 12;
    if (d > 0x3e) d -= 12;
    int rep = u16(ins), replen = u16(ins + 2), per = period(d);
    uint32_t len = u32(smp);
    const int8_t *data = (const int8_t *)smp + 6;
    reg(m->p, i, R_VOL, NULL, vol);
    reg(m->p, i, R_LOC, data, 0);
    if (replen <= 1) { t->loop = ZERO; t->looplen = 1; reg(m->p, i, R_LEN, NULL, len >> 1); }
    else { reg(m->p, i, R_LEN, NULL, rep ? rep : replen); t->loop = data + rep * 2; t->looplen = replen; }
    reg(m->p, i, R_PER, NULL, per);
    t->per = per;
}

static void startdma(Med *m)
{
    if (!m->on) return;
    for (int i = 0; i < 4; i++) if (m->on >> i & 1) reg(m->p, i, R_ON, NULL, 140);
    for (int i = 0; i < 4; i++) if ((m->on >> i & 1) && m->t[i].loop) { reg(m->p, i, R_LOC, m->t[i].loop, 0); reg(m->p, i, R_LEN, NULL, m->t[i].looplen); }
}

static void newrow(Med *m)
{
    const uint8_t *s = m->song, *b = m->mod + u32(m->blocks + m->block * 4);
    int nt = b[0], lines = b[1];
    const uint8_t *n = b + 2 + m->line * 3 * nt;
    m->ntrk = nt;
    for (int i = 0; i < nt && i < 16; i++, n += 3) {
        MTrk *t = &m->t[i];
        int note = n[0] & 63, hi = (n[0] & 0x80 ? 16 : 0) + (n[0] & 0x40 ? 32 : 0), q = n[2], cmd = n[1] & 15;
        t->qual = q;
        if ((n[1] & 0xF0) || hi) {
            int k = (n[1] >> 4) + hi - 1;
            t->inum = k; t->ihold = m->hold[k]; t->idecay = m->dec[k]; t->ins = k;
            t->vol = s[k * 8 + 6] * t->trkvol >> 8;
            t->strans = (int8_t)s[k * 8 + 7];
        }
        t->cmd = cmd;
        if (cmd == 15) {
            if (!q) m->next++;
            else if (q <= 0xF0) settempo(m, q);
            else if (q == 0xF2) { t->note = note; note = 0; }
            else if (q == 0xFE) { m->playing = false; for (int k = 0; k < 4; k++) reg(m->p, k, R_OFF, NULL, 0); return; }
            else if (q == 0xFD) { if (!note) continue; reg(m->p, i, R_PER, NULL, period(note - 1)); note = 0; }
            else if (q == 0xFF && i < 4) reg(m->p, i, R_OFF, NULL, 0);
        } else if (cmd == 12) t->vol = (s[0x2ff] & 0x10 ? q : (q >> 4) * 10 + (q & 15)) * t->trkvol >> 8;
        else if (cmd == 9) m->tempo2 = q;
        else if (cmd == 8) { t->idecay = q >> 4; t->ihold = q & 15; }
        else if (cmd == 11) { m->seq = q; m->next = -1; }
        else if (cmd == 3) {
            if (!note) { if (!q) continue; }
            else { int8_t d = (int8_t)(note - 1 + (int8_t)s[0x2fe] + t->strans); if (d < 0) continue; t->target = period(d); }
            t->pspeed = q; note = 0;
        }
        if (note) { t->note = note; t->off = t->ihold ? t->ihold : -1; playnote(m, i, note, t->vol, t->inum); }
    }
    int line = m->line + 1;
    if (line > lines || m->next) {
        line = 0;
        int d = m->seq + (m->next < 0 ? 0 : 1);
        if (d >= u16(s + 0x1fa)) { d = 0; m->loops++; }
        m->seq = d & 255; m->block = s[0x1fc + m->seq]; m->next = 0;
    }
    m->line = line;
    b = m->mod + u32(m->blocks + m->block * 4);                                     /* look ahead: held notes keep sounding */
    n = b + 2 + line * 3 * b[0];
    for (int i = 0; i < b[0] && i < 16; i++, n += 3) {
        MTrk *t = &m->t[i];
        if (t->off < 0) continue;
        if (!n[0] ? !(n[1] & 0xF0) : (n[0] & 63) && (n[1] & 15) != 3) continue;
        t->off = (int8_t)(t->off + m->tempo2);
    }
}

void med_tick(Med *m)
{
    if (!m->playing) return;
    m->on = 0;
    int c = m->count + 1;
    if (c >= m->tempo2) {
        m->count = 0;
        newrow(m);
        if (!m->playing) return;
        if (m->song[0x2ff] & 0x20) { startdma(m); return; }
        c = 0;
    } else m->count = c;
    for (int i = 0; i < m->ntrk && i < 4; i++) {
        MTrk *t = &m->t[i];
        int q = t->qual, d = 0;
        if (t->off >= 0 && --t->off < 0) { t->fade = t->decay; if (!t->fade) reg(m->p, i, R_OFF, NULL, 0); }
        if (t->fade) { t->vol -= t->fade; if (t->vol < 0) { t->vol = 0; t->fade = 0; } reg(m->p, i, R_VOL, NULL, t->vol); }
        switch (t->cmd) {
        case 0: if (!q) continue; { int k = c % 3 == 0 ? (q & 15) + t->note : c % 3 == 1 ? (q >> 4) + t->note : t->note; d = period(k - 1 + (int8_t)m->song[0x2fe] + t->strans); } break;
        case 1: d = t->per - q; if (d < 113) d = 113; t->per = d; break;
        case 2: t->per += q; d = t->per; break;
        case 3: if (t->target) { int p = t->per; if (p > t->target) { p -= t->pspeed; if (p <= t->target) { p = t->target; t->target = 0; } } else { p += t->pspeed; if (p >= t->target) { p = t->target; t->target = 0; } } t->per = p; d = p; } break;
        case 4: if (q) t->vibsize = q; d = t->per + (VIB[t->viboff >> 2 & 31] * (t->vibsize & 15) >> 5); t->viboff = (t->viboff + (t->vibsize >> 3 & 0x3E)) & 255; break;
        case 5: d = t->per; if (c < 3) d -= q; break;
        case 10: case 13: if (q & 0xF0) { t->vol += q >> 4; if (t->vol > 64) t->vol = 64; } else { t->vol -= q; if (t->vol < 0) t->vol = 0; } break;
        case 12: break;
        case 15:
            if (q == 0xF1 || q == 0xF2 ? c == 3 : q == 0xF3 && (c & 6)) playnote(m, i, t->note, t->vol, t->inum);
            else if (q == 0xF8) m->p->led = false;
            else if (q == 0xF9) m->p->led = true;
            continue;
        default: continue;
        }
        if (d) reg(m->p, i, R_PER, NULL, d);
        reg(m->p, i, R_VOL, NULL, t->vol);
    }
    startdma(m);
}

bool med_start(Med *m, Paula *p, const uint8_t *mod, size_t n)
{
    memset(m, 0, sizeof *m);
    if (n < 0x400 || memcmp(mod, "MMD0", 4)) return false;
    m->p = p; m->mod = mod; m->song = mod + u32(mod + 8); m->blocks = mod + u32(mod + 16); m->smpl = mod + u32(mod + 24);
    const uint8_t *s = m->song;
    for (int i = 0; i < 16; i++) { m->t[i].trkvol = s[0x302 + i] * s[0x312] >> 4; m->t[i].off = -1; }
    if (u32(mod + 32)) {                                                            /* hold and decay of the instruments */
        const uint8_t *e = mod + u32(mod + 32);
        if (u32(e + 4)) { const uint8_t *x = mod + u32(e + 4); int k = u16(e + 8), z = u16(e + 10); for (int i = 0; i < k && i < 63; i++) { m->hold[i] = x[i * z]; m->dec[i] = x[i * z + 1]; } }
    }
    m->tempo2 = s[0x301]; m->count = m->tempo2; m->block = s[0x1fc];
    p->led = s[0x2ff] & 1;
    settempo(m, u16(s + 0x2fc));
    p->tickleft = 1;
    m->playing = true;
    return true;
}

/* ---------------------------------------------------------------- effects: program address $1390, $1a8c6, $1a8e8, $1a926 */
static bool start(Paula *p, Blob f, size_t h, int ch, int vol, int per)             /* one IFF 8SVX sample from offset h on */
{
    size_t e = h + 4000 < f.n ? h + 4000 : f.n;
    while (h + 24 < e && memcmp(f.p + h, "VHDR", 4)) h++;
    if (h + 24 >= e) return false;
    uint32_t one = u32(f.p + h + 8) >> 1, rep = u32(f.p + h + 12) >> 1;              /* words played once, words repeated */
    size_t b = h + 8 + u32(f.p + h + 4);
    e = b + 4000 < f.n ? b + 4000 : f.n;
    while (b + 8 < e && memcmp(f.p + b, "BODY", 4)) b++;
    if (b + 8 >= e || b + 8 + (one + rep) * 2 > f.n) return false;
    const int8_t *d = (const int8_t *)f.p + b + 8;
    p->ch[ch].tagp = d; p->ch[ch].tagn = (int)one * 2;
    reg(p, ch, R_VOL, NULL, 0);
    reg(p, ch, R_OFF, NULL, 0);
    reg(p, ch, R_LOC, d, 0);
    reg(p, ch, R_LEN, NULL, one ? one : rep);
    reg(p, ch, R_VOL, NULL, vol);
    reg(p, ch, R_PER, NULL, per);
    reg(p, ch, R_ON, NULL, 80);
    if (rep) { reg(p, ch, R_LOC, d + one * 2, 0); reg(p, ch, R_LEN, NULL, rep); } else { reg(p, ch, R_LOC, ZERO, 0); reg(p, ch, R_LEN, NULL, 1); }
    return true;
}
bool snd_play(Paula *p, Blob bank, int num, int ch, int vol, int per)
{
    if (!bank.p || num < 1 || (size_t)num * 4 > bank.n) return false;
    return start(p, bank, u32(bank.p + (num - 1) * 4), ch, vol, per);
}

/* ---------------------------------------------------------------- what the game uses */
static Paula s_fx, s_mu;
static Med s_med;
static struct { Blob bank[3], atmos[8], water, song[SONGS]; bool ready; } s;
static void (*s_lock)(bool);
static float s_vfx = 1, s_vmu = 1, s_soft;
static int s_song = -1, s_atmos = -1;
static const struct { const char *file; int off; const char *name; } SONG[SONGS] = {
    { "Front/Front.dat", 70124, "TITELBILD" }, { "ChSelect/ChSelect.dat", 992, "SÖLDNER WÄHLEN" }, { "World/World.dat", 0, "WELTKARTE" },
    { "Static/Static01.mod", 0, "EINSATZBERICHT 1" }, { "Static/Static02.mod", 0, "EINSATZBERICHT 2" }, { "Static/Static03.mod", 0, "EINSATZBERICHT 3" },
    { "Static/Static04.mod", 0, "EINSATZBERICHT 4" }, { "Static/Static05.mod", 0, "EINSATZBERICHT 5" }, { "Front/Intro.dat", 592, "VORSPANN" },
    { "Front/Outro.dat", 284, "ABSPANN" }, { "Front/Death.dat", 276, "ENDE DES TRUPPS" } };

static void lock(bool on) { if (s_lock) s_lock(on); }
const char *snd_songname(int i) { return i >= 0 && i < SONGS ? SONG[i].name : "AUS"; }
Blob snd_songdata(int i) { return s.song[i]; }
Blob snd_bank(int b) { return s.bank[b]; }

bool snd_init(void (*lockfn)(bool))
{
    char n[64];
    s_lock = lockfn;
    s.bank[SB_CHIP] = g_chip; s.bank[SB_FAST] = g_fast;
    if (!data_file("Game/ExtraSfx.dat", &s.bank[SB_EXTRA]) || !data_file("Atmos/Water.sfx", &s.water)) return false;
    for (int i = 0; i < 8; i++) { snprintf(n, sizeof n, "Atmos/Atmos%02d.sfx", i); if (!data_file(n, &s.atmos[i])) return false; }
    for (int i = 0; i < SONGS; i++) {
        Blob b;
        if (!data_file(SONG[i].file, &b) || b.n < (size_t)SONG[i].off + 1024) return false;
        s.song[i].p = b.p + SONG[i].off; s.song[i].n = b.n - SONG[i].off;
    }
    paula_reset(&s_fx); paula_reset(&s_mu); s_fx.n = VOICES;
    s_fx.led = true;                                                                /* the game switches the filter on for missions ($1d524) */
    return s.ready = true;
}

/* bank, number, voice V_..., volume 0..63, period, spread of the pitch */
int snd_cut[96][96];                             /* for the tests: [old][new] = how often a one-shot lost more than a fifth of its length */
static void cutlog(PChan *c, int id)
{
    if (c->tag && c->dma && c->ptr >= c->tagp && c->ptr < c->tagp + c->tagn * 4 / 5) snd_cut[c->tag][id]++;
    c->tag = id;
}
int snd_count[3][32];                           /* how often each sample was started, for the tests */
void (*g_sndtap)(int, int, int, int, int, int);
void snd_sfx(int bank, int num, int ch, int vol, int per, int spread)
{
    if (g_sndtap) g_sndtap(bank, num, ch, vol, per, spread);
    snd_count[bank][num & 31]++;
    if (!s.ready) return;
    if (spread == SP_NORMAL) per += (int)(frnd() * 128) - 64; else if (spread == SP_WIDE) per += (int)(frnd() * 256) * 2 - 256;
    if (spread && bank == SB_EXTRA && per < 90) per = 90;
    lock(true); cutlog(&s_fx.ch[ch], bank * 32 + num); snd_play(&s_fx, s.bank[bank], num, ch, vol, per); lock(false);
}
void snd_stop(int ch) { lock(true); reg(&s_fx, ch, R_VOL, NULL, 0); lock(false); }

void snd_ambience(int atmos, int water)         /* one endless loop on channel 3: water if somebody stands in it, otherwise the sound of the place */
{
    static const int P[8] = { 360, 1100, 360, 180, 325, 369, 856, 713 }, V[8] = { 63, 20, 63, 63, 63, 63, 30, 40 };
    int k = water >= 0 ? 100 + water : atmos & 7;
    if (!s.ready || k == s_atmos) return;
    s_atmos = k;
    atmos &= 7;
    lock(true);
    if (water >= 0) start(&s_fx, s.water, 0, 3, 63, 284 + water * 32); else start(&s_fx, s.atmos[atmos], 0, 3, V[atmos], P[atmos]);
    lock(false);
}
int snd_atmos(void) { return s_atmos; }
void snd_quiet(void) { lock(true); for (int i = 0; i < VOICES; i++) { reg(&s_fx, i, R_VOL, NULL, 0); reg(&s_fx, i, R_OFF, NULL, 0); } s_atmos = -1; lock(false); }

void snd_song(int i)                            /* -1 = off */
{
    if (!s.ready || i == s_song) return;
    lock(true);
    s_song = i; s_med.playing = false;
    for (int k = 0; k < 4; k++) { reg(&s_mu, k, R_VOL, NULL, 0); reg(&s_mu, k, R_OFF, NULL, 0); }
    if (i >= 0) med_start(&s_med, &s_mu, s.song[i].p, s.song[i].n);
    lock(false);
}
int snd_songnow(void) { return s_song; }
void snd_options(float vfx, float vmusic, bool a1200, float soften) { lock(true); s_vfx = vfx; s_vmu = vmusic; s_fx.a1200 = s_mu.a1200 = a1200; s_soft = soften; lock(false); }

static void songtick(void *a) { med_tick(a); }
void snd_render(int16_t *o, int n, int rate)    /* called by the audio thread, interleaved stereo */
{
    static float a[8192], b[8192];
    while (n > 0) {
        int k = n > 2048 ? 2048 : n;
        memset(a, 0, sizeof(float) * 2 * k); memset(b, 0, sizeof(float) * 2 * k);
        if (s.ready) { paula_render(&s_fx, a, k, rate, NULL, NULL); if (s_med.playing) paula_render(&s_mu, b, k, rate, songtick, &s_med); }
        for (int i = 0; i < k; i++) {
            float l = a[i * 2] * s_vfx + b[i * 2] * s_vmu, r = a[i * 2 + 1] * s_vfx + b[i * 2 + 1] * s_vmu, m = (l + r) * .5f;
            l += (m - l) * s_soft; r += (m - r) * s_soft;
            /* in a fight far more sounds run at once than the four of the Amiga: turn the whole mix down smoothly instead of cutting off its peaks */
            static float env, gain = 1;
            float top = fmaxf(fabsf(l), fabsf(r)) * .8f;
            env = top > env ? env + (top - env) * .25f : env + (top - env) * .00006f;
            float want = env > .72f ? .72f / env : 1;
            gain += (want - gain) * (want < gain ? .05f : .0004f);
            for (int q = 0; q < 2; q++) { float x = (q ? r : l) * .8f * gain; if (fabsf(x) > .85f) x = copysignf(.85f + .14f * tanhf((fabsf(x) - .85f) / .14f), x); o[i * 2 + q] = (int16_t)(x * 32767); }
        }
        o += k * 2; n -= k;
    }
}
