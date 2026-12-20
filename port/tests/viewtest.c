/* Lets the original program draw its view of a map cell in a 68000 emulator (the drawing routine uses the processor only), for comparison with the port.
 * viewtest <daten> <out dir> <map,x,y,z,dir> ...     writes o_<n>.ppm, 142 x 84; pixels the original leaves alone (sky) are magenta */
#include "../src/hg.h"
#include "m68k.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { CODE = 0x10000, SCREEN = 0x70000, STOP = 0x7f000, STACK = 0x90000, A5 = 0x100000, CHIP = 0x200000, MAP = 0x300000, MEMSIZE = 0x400000, MISC = CHIP + 0x15cf0, STYLE = CHIP + 0x46a08, PLANE = 8480 };
static uint8_t mem[MEMSIZE];
unsigned m68k_read_memory_8(unsigned a) { a &= 0xffffff; return a < MEMSIZE ? mem[a] : 0; }
unsigned m68k_read_memory_16(unsigned a) { return m68k_read_memory_8(a) << 8 | m68k_read_memory_8(a + 1); }
unsigned m68k_read_memory_32(unsigned a) { return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2); }
void m68k_write_memory_8(unsigned a, unsigned v) { a &= 0xffffff; if (a < MEMSIZE) mem[a] = v; }
void m68k_write_memory_16(unsigned a, unsigned v) { m68k_write_memory_8(a, v >> 8); m68k_write_memory_8(a + 1, v & 255); }
void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xffff); }
static void w32(uint32_t a, uint32_t v) { m68k_write_memory_32(a, v); }
static void w16(uint32_t a, uint32_t v) { m68k_write_memory_16(a, v); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static bool call(uint32_t addr)
{
    unsigned sp = STACK - 4;
    w32(sp, STOP); w16(STOP, 0x60fe);
    m68k_set_reg(M68K_REG_SP, sp); m68k_set_reg(M68K_REG_PC, CODE + addr);
    for (int i = 0; i < 20000; i++) { m68k_execute(2000); if (m68k_get_reg(NULL, M68K_REG_PC) == STOP) return true; }
    printf("Original haengt bei %x\n", m68k_get_reg(NULL, M68K_REG_PC) - CODE);
    return false;
}
static bool put(const char *name, uint32_t at, size_t from, size_t max)
{
    Blob b;
    if (!data_file(name, &b) || b.n <= from) { printf("%s fehlt\n", name); return false; }
    memcpy(mem + at, b.p + from, b.n - from < max ? b.n - from : max);
    return true;
}
static bool draw(int x, int y, int z, int dir, int bg, uint8_t *out)
{
    static const int TAB[4][2] = { { 0x188dc, 0x186c4 }, { 0x189e8, 0x187d0 }, { 0x18af4, 0x1874a }, { 0x18c00, 0x18856 } };
    uint32_t cell = MAP + 28478 + (z * 529 + y * 23 + x) * 4, pl = A5;
    memset(mem + A5, 0, 0x2000);
    w32(pl + 0x16, cell); mem[pl + 5] = dir; w16(pl + 0x1c, 16); w16(pl + 0x1e, 8);
    memset(mem + SCREEN, bg, PLANE * 5);
    w32(CODE + 0xc04, SCREEN); w16(CODE + 0xc08, 40); w32(CODE + 0xc0a, PLANE); w32(CODE + 0x11de, SCREEN);
    w16(CODE + 0xc10, 16); w16(CODE + 0xc12, 8); w16(CODE + 0xc14, 16 + 142); w16(CODE + 0xc16, 8 + 84);
    uint32_t t2 = dir == 1 ? r32(mem + CODE + 0x64e4) : CODE + TAB[dir][0], t3 = dir == 1 ? r32(mem + CODE + 0x64ea) : CODE + TAB[dir][1];
    m68k_set_reg(M68K_REG_A5, A5); m68k_set_reg(M68K_REG_A0, pl); m68k_set_reg(M68K_REG_A1, cell); m68k_set_reg(M68K_REG_A2, t2); m68k_set_reg(M68K_REG_A3, t3);
    if (!call(0x8534)) return false;
    m68k_set_reg(M68K_REG_A5, A5); m68k_set_reg(M68K_REG_A0, pl); m68k_set_reg(M68K_REG_A3, pl); m68k_set_reg(M68K_REG_D5, 16); m68k_set_reg(M68K_REG_D7, 8);
    if (!call(0x85dc)) return false;
    for (int j = 0; j < 84; j++) for (int i = 0; i < 142; i++) {
        int X = 16 + i, o = (8 + j) * 40 + (X >> 3), v = 0;
        for (int p = 0; p < 5; p++) v |= (mem[SCREEN + p * PLANE + o] >> (7 - (X & 7)) & 1) << p;
        out[j * 142 + i] = v;
    }
    return true;
}
int main(int ac, char **av)
{
    Blob e;
    if (ac < 4 || !data_init(av[1]) || !data_file("Hired Guns", &e)) { puts(g_err); return 1; }
    uint32_t n = r32(e.p + 28) * 4, o = 32 + n + 4;
    memcpy(mem + CODE, e.p + 32, n);
    for (uint32_t k; (k = r32(e.p + o)) != 0;) { o += 8; while (k--) { uint32_t a = r32(e.p + o); o += 4; w32(CODE + a, r32(mem + CODE + a) + CODE); } }
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset(); m68k_set_reg(M68K_REG_SR, 0x2700);
    w32(CODE + 0x26a6, CHIP);
    memcpy(mem + MISC, g_misc.p, g_misc.n < 0x30000 ? g_misc.n : 0x30000);
    for (int k = 3; k < ac; k++) {
        static Level L;
        static uint8_t a[142 * 84], b[142 * 84];
        int m, x, y, z, d; char f[300];
        if (sscanf(av[k], "%d,%d,%d,%d,%d", &m, &x, &y, &z, &d) != 5) continue;
        if (!level_load(&L, m)) { puts(g_err); return 1; }
        snprintf(f, sizeof f, "Maps/%02d.map", m); if (!put(f, MAP, 0, 157738)) return 1;
        memcpy(mem + A5 + 0x51f2, mem + MAP + 542 + 10196, 32 * 480);
        snprintf(f, sizeof f, "Styles/Style%02d.gfx", L.style); if (!put(f, STYLE, 0, 0x60000)) return 1;
        for (int q = 0; q < 2; q++) if (L.mons[q] >= 1 && L.mons[q] <= 19) {      /* the loader puts the two kinds of monsters and their remains into the style */
            Blob g; snprintf(f, sizeof f, "MonstersGfx/Monster%02d.gfx", L.mons[q]);
            if (!data_figure(f, &g)) return 1;
            memcpy(mem + STYLE + 192 + q * 14224, g.p, 14224); memcpy(mem + STYLE + 28640 + q * 2486, g.p + 14224, g.n - 14224 < 2486 ? g.n - 14224 : 2486);
        }
        if (!draw(x, y, z, d, 0, a) || !draw(x, y, z, d, 255, b)) return 1;
        snprintf(f, sizeof f, "%s/o_%02d.ppm", av[2], k - 3);
        FILE *fp = fopen(f, "wb"); fprintf(fp, "P6 142 84 255\n");
        for (int i = 0; i < 142 * 84; i++) { static const uint8_t S[3] = { 60, 70, 130 }; fwrite(a[i] == b[i] ? PAL[a[i]] : S, 1, 3, fp); }
        fclose(fp);
    }
    return 0;
}
