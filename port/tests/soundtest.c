/* Runs the sound code of the original program in a 68000 emulator (Musashi) next to sound.c and compares every write to the sound chip.
 * soundtest <daten> songs | sfx */
#include "../src/hg.h"
#include "../src/sound.h"
#include "m68k.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { CODE = 0x10000, MODBASE = 0x100000, STACK = 0x80000, STOP = 0x7f000, A5 = 0x40000, SILENCE = 0x3ff000, MEMSIZE = 0x400000 };
static uint8_t mem[MEMSIZE];
static uint8_t hpos = 0x40;
typedef struct { int chan, reg; uint32_t v; } Ev;
static Ev ea[4096], eb[4096];
static int na, nb;
static uint32_t lochi[4];
static const uint8_t *modp; static uint32_t modat;
static int ciaa = 2, timer;

static void add(int c, int r, uint32_t v) { if (na < 4096) ea[na++] = (Ev){ c, r, v }; }
static void custom(uint32_t a, uint32_t v)                 /* word write to $dffxxx */
{
    a &= 0xfff;
    if (a == 0x96) { for (int i = 0; i < 4; i++) if (v >> i & 1) add(i, v & 0x8000 ? R_ON : R_OFF, 0); return; }
    if (a < 0xa0 || a > 0xda) return;
    int c = (a - 0xa0) >> 4, r = a & 15;
    if (r == 0) lochi[c] = v << 16; else if (r == 2) add(c, R_LOC, lochi[c] | v); else if (r == 4) add(c, R_LEN, v); else if (r == 6) add(c, R_PER, v); else if (r == 8) add(c, R_VOL, v & 127);
}
unsigned m68k_read_memory_8(unsigned a) { a &= 0xffffff; if (a == 0xdff007) return hpos++; if (a == 0xdff006) return hpos++; if (a == 0xbfe001) return ciaa; return a < MEMSIZE ? mem[a] : 0; }
unsigned m68k_read_memory_16(unsigned a) { return m68k_read_memory_8(a) << 8 | m68k_read_memory_8(a + 1); }
unsigned m68k_read_memory_32(unsigned a) { return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2); }
void m68k_write_memory_8(unsigned a, unsigned v)
{
    a &= 0xffffff;
    if (a < MEMSIZE) mem[a] = v;
    else if (a == 0xbfe001) ciaa = v;
    else if (a == 0xbfd600) timer = (timer & 0xff00) | v;
    else if (a == 0xbfd700) timer = (timer & 0xff) | v << 8;
    else if ((a & 0xfff000) == 0xdff000) custom(a & ~1u, v);                    /* byte writes reach the whole word */
}
void m68k_write_memory_16(unsigned a, unsigned v) { a &= 0xffffff; if ((a & 0xfff000) == 0xdff000) { custom(a, v); return; } m68k_write_memory_8(a, v >> 8); m68k_write_memory_8(a + 1, v & 255); }
void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xffff); }
static void w32(uint32_t a, uint32_t v) { mem[a] = v >> 24; mem[a + 1] = v >> 16; mem[a + 2] = v >> 8; mem[a + 3] = v; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static bool call(uint32_t addr)                            /* jsr into the original */
{
    unsigned sp = STACK - 4;
    w32(sp, STOP); mem[STOP] = 0x60; mem[STOP + 1] = 0xfe;       /* bra to itself */
    m68k_set_reg(M68K_REG_SP, sp); m68k_set_reg(M68K_REG_PC, CODE + addr);
    for (int i = 0; i < 4000; i++) { m68k_execute(500); if (m68k_get_reg(NULL, M68K_REG_PC) == STOP) return true; }
    printf("Original haengt bei %x\n", m68k_get_reg(NULL, M68K_REG_PC) - CODE);
    return false;
}
static bool load_program(void)
{
    Blob e;
    if (!data_file("Hired Guns", &e)) return false;
    uint32_t n = r32(e.p + 28) * 4, o = 32 + n;
    memcpy(mem + CODE, e.p + 32, n);
    if (r32(e.p + o) != 0x3ec) return false;
    o += 4;
    for (uint32_t k; (k = r32(e.p + o)) != 0;) { o += 8; while (k--) { uint32_t a = r32(e.p + o); o += 4; w32(CODE + a, r32(mem + CODE + a) + CODE); } }
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset(); m68k_set_reg(M68K_REG_SR, 0x2700);
    w32(CODE + 0x26a6, SILENCE);                                 /* base of chip memory: silence sits there */
    return true;
}
static void relocate(const uint8_t *src, size_t n)               /* what the loader does: offsets of the module become addresses */
{
    uint8_t *m = mem + MODBASE;
    memcpy(m, src, n);
    #define REL(a) do { uint32_t q = r32(a); if (q) w32((uint32_t)((a) - mem), q + MODBASE); } while (0)
    uint32_t blocks = r32(m + 16), smpl = r32(m + 24), ex = r32(m + 32), song = r32(m + 8);
    int nb_ = m[song + 0x1f8] << 8 | m[song + 0x1f9], ns = m[song + 0x313];
    REL(m + 8); REL(m + 16); REL(m + 24); REL(m + 32);
    for (int i = 0; i < nb_; i++) REL(m + blocks + i * 4);
    for (int i = 0; i < ns; i++) REL(m + smpl + i * 4);
    if (ex) REL(m + ex + 4);
}
static void trace(int c, int r, const void *loc, int v)
{
    uint32_t x = v;
    if (r == R_LOC) x = (const uint8_t *)loc >= modp && (const uint8_t *)loc < modp + 0x200000 ? (uint32_t)((const uint8_t *)loc - modp) + modat : SILENCE;
    if (r == R_ON || r == R_OFF) x = 0;
    if (nb < 4096) eb[nb++] = (Ev){ c, r, x };
}
static const char *RN[] = { "Adresse", "Laenge", "Tonhoehe", "Lautst.", "DMA aus", "DMA an" };
/* state of the chip after the writes of one step must be the same, and so must the order per channel */
static int compare(const char *what, int step)
{
    for (int c = 0; c < 4; c++) {
        int i = 0, j = 0;
        for (;;) {
            while (i < na && ea[i].chan != c) i++;
            while (j < nb && eb[j].chan != c) j++;
            if (i >= na && j >= nb) break;
            if (i >= na || j >= nb || ea[i].reg != eb[j].reg || ea[i].v != eb[j].v) {
                printf("%s Schritt %d Kanal %d: Original %s %x, wir %s %x\n", what, step, c, i < na ? RN[ea[i].reg] : "-", i < na ? ea[i].v : 0, j < nb ? RN[eb[j].reg] : "-", j < nb ? eb[j].v : 0);
                return 1;
            }
            i++; j++;
        }
    }
    return 0;
}
static int songs(void)
{
    int bad = 0;
    long all = 0;
    for (int k = 0; k < SONGS; k++) {
        static Med m; static Paula p;
        Blob b = snd_songdata(k);
        size_t n = b.n < 0x200000 ? b.n : 0x200000;
        paula_reset(&p); relocate(b.p, n);
        modp = b.p; modat = MODBASE; ciaa = 0; timer = 0;
        w32(CODE + 0xee54, 0xbfdf00); w32(CODE + 0xee58, 0xbfd600); w32(CODE + 0xee5c, 0xbfd700); mem[CODE + 0xee4e] = 1;    /* what the player's init leaves behind */
        for (int i = 0; i < 4; i++) { uint32_t t = r32(mem + CODE + 0xe68e + i * 4); memset(mem + t, 0, 0x14); memset(mem + t + 0x18, 0, 0x32); w32(t + 0x14, 0xdff0a0 + i * 16); mem[t + 7] = 0xff; }
        mem[CODE + 0xe6d3] = 0;
        na = nb = 0; snd_trace = NULL;
        m68k_set_reg(M68K_REG_A0, MODBASE);
        if (!call(0xed1a) || !med_start(&m, &p, b.p, b.n)) { bad++; continue; }
        snd_trace = trace;
        int ticks = 0, err = 0, writes = 0;
        if (timer != p.tickper) { printf("%s: Tempo %d statt %d\n", snd_songname(k), p.tickper, timer); err++; }
        while (m.loops < 2 && ticks < 200000 && !err) {
            na = nb = 0;
            m68k_set_reg(M68K_REG_A6, MODBASE);
            if (!call(0xe6d4)) { err++; break; }
            med_tick(&m);
            err += compare(snd_songname(k), ticks);
            if (timer != p.tickper) { printf("Tempo weicht ab\n"); err++; }
            if (((ciaa >> 1 & 1) == 0) != p.led) { printf("Filter weicht ab\n"); err++; }
            writes += na; ticks++;
        }
        snd_trace = NULL; all += writes;
        printf("%-18s %6d Schritte, %7d Registerwerte, %5.1f s bis zur Wiederholung, %s\n", snd_songname(k), ticks, writes, ticks * p.tickper / 709379. / 2, err ? "FEHLER" : "gleich");
        bad += err != 0;
    }
    printf("Musik: %d von %d Stuecken gleich, %ld Registerwerte verglichen\n", SONGS - bad, SONGS, all);
    return bad;
}
static int effects(void)                         /* every sample of the three banks through the original routines */
{
    int bad = 0, n = 0;
    for (int b = 0; b < 3; b++) {
        Blob k = snd_bank(b);
        int cnt = r32(k.p) / 4;
        size_t z = k.n < 0x200000 ? k.n : 0x200000;
        memcpy(mem + MODBASE, k.p, z);
        modp = k.p; modat = MODBASE;
        w32(CODE + 0x26ae, b == SB_EXTRA ? MODBASE : 0);
        for (int i = 1; i <= cnt; i++) for (int ch = 0; ch < 4; ch++) {
            static Paula p;
            int per = 150 + i * 37 + ch * 11, vol = 63 - ch * 7;
            paula_reset(&p); na = nb = 0;
            m68k_set_reg(M68K_REG_A5, A5); m68k_set_reg(M68K_REG_A6, 0xdff000);
            m68k_set_reg(M68K_REG_D0, i); m68k_set_reg(M68K_REG_D1, ch); m68k_set_reg(M68K_REG_D2, vol); m68k_set_reg(M68K_REG_D3, per);
            hpos = 0x40;                          /* the random pitch comes from the position of the beam: 64 - 64 = none */
            m68k_set_reg(M68K_REG_A0, MODBASE);
            if (b == SB_FAST) { m68k_set_reg(M68K_REG_A1, MODBASE + r32(k.p + (i - 1) * 4)); }
            if (!call(b == SB_CHIP ? 0x1390 : b == SB_FAST ? 0x13be : 0x1a8c6)) { bad++; continue; }
            snd_trace = trace; bool ok = snd_play(&p, k, i, ch, vol, per); snd_trace = NULL;
            n++;
            if (!ok || compare(b == SB_CHIP ? "chip" : b == SB_FAST ? "fast" : "extra", i)) bad++;
        }
    }
    printf("Effekte: %d Aufrufe verglichen, %d verschieden\n", n, bad);
    return bad;
}
/* writes every song and every effect as raw 16 bit stereo, for a second opinion by tests/klang.py */
static void render(const char *dir)
{
    char n[300];
    static int16_t o[2 * 48000];
    for (int k = 0; k < SONGS; k++) { snprintf(n, sizeof n, "%s/song%02d.raw", dir, k); FILE *f = fopen(n, "wb"); snd_song(k); for (int i = 0; i < 20; i++) { snd_render(o, 48000, 48000); fwrite(o, 4, 48000, f); } fclose(f); }
    snd_song(-1); snd_render(o, 48000, 48000);
    static const int T[6][4] = { { SB_CHIP, 8, 330, 0 }, { SB_CHIP, 5, 428, 2 }, { SB_FAST, 7, 550, 0 }, { SB_EXTRA, 19, 300, 1 }, { SB_EXTRA, 9, 412, 2 }, { SB_CHIP, 3, 683, 1 } };
    for (int k = 0; k < 6; k++) { snd_quiet(); snd_render(o, 48000, 48000); snprintf(n, sizeof n, "%s/fx%d.raw", dir, k); FILE *f = fopen(n, "wb"); snd_sfx(T[k][0], T[k][1], T[k][3], 63, T[k][2], SP_NONE); for (int i = 0; i < 3; i++) { snd_render(o, 48000, 48000); fwrite(o, 4, 48000, f); } fclose(f); }
}
int main(int ac, char **av)
{
    if (ac < 2 || !data_init(av[1]) || !snd_init(NULL) || !load_program()) { printf("Daten: %s\n", g_err); return 1; }
    if (ac > 3 && !strcmp(av[2], "raw")) { render(av[3]); return 0; }
    return songs() + effects();
}
