/* for boeserhost.c: frames and worlds of a malicious host, and a network that only hands on what the test has put in */
#include "sync.c"
/* builds a frame the way a malicious host could: everything relative to an all-zero base */
uint32_t h_rnd(uint32_t n);
size_t h_frame(const World *w, int you, const Part *p, int np, const Shell *s, int ns, uint8_t **out)
{
    const size_t n = words(); uint32_t *d = malloc(n * 4); uint8_t *raw = malloc(n * 6 + 200000), *o = raw; lay(w, d);
    for (size_t k = 0; k < n; k++) d[k] ^= s_base[k];
    const uint8_t who[4] = { 1, 2, 0, 0 }; const int8_t y = (int8_t)you, l[4] = { 0, 0, 0, 0 }, r = 0; const float m[4] = { 0 };
    o = put(o, who, 4); o = put(o, &y, 1); o = put(o, l, 4); o = put(o, &r, 1); o = put(o, m, 16);
    o = num(o, 0); o = num(o, (uint32_t)n); o = put(o, d, n * 4); o = num(o, 0); o = num(o, 0);
    o = num(o, 0); o = num(o, (uint32_t)np); o = put(o, p, np * sizeof *p); o = num(o, (uint32_t)ns); o = put(o, s, ns * sizeof *s);
    const uint32_t nd = h_rnd(33); o = num(o, nd);                          /* bullet holes and soot (at most 32, more ends the connection): nonsense, or nearly right */
    for (uint32_t i = 0; i < nd; i++) { Decal q; for (size_t k = 0; k < sizeof q / 4; k++) ((uint32_t *)&q)[k] = h_rnd(1 << 30) * 4 + h_rnd(4);
        if (h_rnd(2)) q = (Decal){ h_rnd(2400) / 100.f, h_rnd(2400) / 100.f, h_rnd(2100) / 100.f, (float)h_rnd(3) - 1, (float)h_rnd(3) - 1, (float)h_rnd(3) - 1, h_rnd(140) / 100.f, h_rnd(110) / 100.f, (int)h_rnd(5) - 1, (int)h_rnd(3) };
        o = put(o, &q, sizeof q); }
    uLongf z = compressBound((uLong)(o - raw)); uint8_t *zip = malloc(z + 4); const uint32_t size = (uint32_t)(o - raw); memcpy(zip, &size, 4);
    if (compress2(zip + 4, &z, raw, size, 6) != Z_OK) abort();
    free(d); free(raw); *out = zip; return z + 4;
}

#define RND(n) (h_r = h_r * 6364136223846793005ull + 1442695040888963407ull, (uint32_t)(h_r >> 33) % (uint32_t)(n))
uint64_t h_r = 1;
/* nonsense into the mirrored parts of a world; how = 0 a few words, 1 many, 2 nearly all */
void h_mess(World *w, int how)
{
    static const uint32_t X[] = { 0, 1, 0xffffffffu, 0x7fffffff, 0x80000000u, 0x7f800000, 0xff800000u, 0x7fc00000, 0x7149f2ca, 0xf149f2cau, 0x41200000, 0x3f000000, 0xfefefefeu, 0x01010101, 0x02020202, 0xf7f7f7f7u };
    for (int i = 0; i < REGIONS; i++) { uint32_t *p = (uint32_t *)((char *)w + R[i].at); const size_t n = R[i].n / 4;
        for (size_t k = 0; k < n; k++) { if (how == 0 ? RND(200) : how == 1 ? RND(6) : RND(10) == 0) continue;
            const int c = RND(5); p[k] = c == 0 ? (RND(65536) << 16 | RND(65536)) : c == 1 ? X[RND(16)] : c == 2 ? RND(130) : c == 3 ? ((union { float f; uint32_t u; }){ .f = RND(2300) / 100.f }).u : (RND(256) << 24 | RND(256) << 16 | RND(256) << 8 | RND(256)); } }
}
uint32_t h_rnd(uint32_t n) { return RND(n); }

#include <windows.h>
int g_netport; bool g_netlocal; uint32_t g_netlayout; int h_mode; 
static struct { int type; uint8_t *d; size_t n; } q[64]; static int qn, qr;
void h_queue(int type, const void *d, size_t n) { q[qn].type = type; q[qn].d = malloc(n + 1); memcpy(q[qn].d, d, n); q[qn++].n = n; }
int net_mode(void) { return h_mode; } bool net_up(void) { return h_mode == NET_GUEST; } bool net_open(void) { return false; } bool net_join(const char *a) { (void)a; return false; }
void net_close(void) { h_mode = NET_OFF; }
bool net_meets(void) { return false; } bool net_world(bool on) { (void)on; return false; } bool net_worldly(void) { return false; } bool net_worldfail(void) { return false; } const char *net_code(void) { return ""; }
bool net_joincode(const char *c) { (void)c; return false; } bool net_coming(void) { return false; } void net_search(void) {} int net_barred(void) { return 0; } int net_games(const NetGame **l) { *l = NULL; return 0; }
const char *net_note(void) { return ""; } const char *net_address(void) { return ""; } int net_guests(void) { return 0; } bool net_send(int p, int t, const void *d, size_t n) { (void)p; (void)t; (void)d; (void)n; return true; } size_t net_waiting(int p) { (void)p; return 0; }
bool net_next(int *p, int *t, const uint8_t **d, size_t *n) { if (h_mode == NET_OFF || qr == qn) return false; *p = 0; *t = q[qr].type; *d = q[qr].d; *n = q[qr++].n; return true; }
double net_clock(void) { return GetTickCount64() * .001; } void net_sleep(int ms) { (void)ms; }

void h_clear(void) { while (qr && qr == qn) { for (int i = 0; i < qn; i++) free(q[i].d); qn = qr = 0; } }
int net_full_; void net_full(bool yes) { net_full_ = yes; } void net_bye(void) {}
