/* A malicious host: what may he send without harming the machine of a guest? Built with boeserhost_netz.c by tests/boese.sh.
 *   boeserhost.exe <daten> <fall> [wert]        one value out of range: slide active win bagpos bagpos2 hand order kind pic fireframe shell ramp monmode karte follow
 *   boeserhost.exe <daten> wirr <wuerfel> [n]   n worlds full of nonsense, through everything a guest does with a picture
 * Must end with "ohne Absturz zu Ende"; before 0.15.1 every one of them crashed. */
#define SDL_MAIN_HANDLED
#define main game_main
#include "main.c"
#undef main
#include <windows.h>
size_t h_frame(const World *w, int you, const Part *p, int np, const Shell *s, int ns, uint8_t **out);
extern int h_mode; void h_queue(int type, const void *d, size_t n);
static int g_run; static void results(const World *w) { const int keep = front_screen(); front_open(F_DONE); front_draw(w, 1600, 900, false); front_open(keep); }
static int g_phase;
static LONG WINAPI boom(EXCEPTION_POINTERS *e)
{
    const ULONG_PTR *i = e->ExceptionRecord->ExceptionInformation;
    printf("ABSTURZ code %lx %s Adresse %p, Befehl %p (Basis %p), W=%p..%p, Phase %d Lauf %d\n", e->ExceptionRecord->ExceptionCode, i[0] == 1 ? "SCHREIBEN" : "LESEN", (void *)i[1], e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandle(NULL), (void *)&W, (void *)(&W + 1), g_phase, g_run);
    fflush(stdout); TerminateProcess(GetCurrentProcess(), 99); return 0;
}
static long long nix(void) { return 1; }
static void iv(GLuint a, GLenum b, GLint *o) { (void)a; (void)b; *o = 1; }
static GLenum fb(GLenum a) { (void)a; return GL_FRAMEBUFFER_COMPLETE; }
static void *gp(const char *n) { return strstr(n, "iv") && strstr(n, "Get") ? (void *)iv : strstr(n, "CheckFramebuffer") ? (void *)fb : (void *)nix; }
static void frame_(const World *e, int you, const Part *p, int np, const Shell *s, int ns) { uint8_t *z; size_t n = h_frame(e, you, p, np, s, ns, &z); h_queue(M_FRAME, z, n); free(z); }
/* what the main loop of a guest does with a picture, main.c 1835.. */
static void turn(void)
{
    const float dt = 1 / 60.f; Input in[4]; memset(in, 0, sizeof in); 
    if (guest() && !guest_listen()) printf("   Meldungsfenster: %s; guest=%d Seite=%d Karte=%d\n", g_err, guest(), front_screen(), W.L.num);
    g_phase = 1;
    if (guest()) guest_step(&in[W.active & 3], dt); else { bool hum[4] = { true }; g_phase = 5; world_step(&W, in, hum, dt); }
    g_phase = 2; draw(1600, 900, s_mode, 1, dt, false, 0, 60); g_phase = 3;
}
int main(int ac, char **av)
{
    setvbuf(stdout, NULL, _IONBF, 0); SetUnhandledExceptionFilter(boom); SetErrorMode(3);
    const char *t = av[2]; static World E; 
    if (!data_init(av[1]) || !gfx_init(gp)) { printf("init %s\n", g_err); return 1; }
    W.fx = 1; W.follow = true; if (!loadmap(1) || !front_init("")) { printf("%s\n", g_err); return 1; }
    for (int i = 0; i < 4; i++) s_pads[i].ch = -1;
    h_mode = NET_GUEST; front_open(F_NETWAIT);
    Start st = { .map = 1, .team = { 1, 2, 6, 7 } }; h_queue(M_START, &st, sizeof st);
    E = W; E.nmon = 0; for (int i = 0; i < 4; i++) E.ch[i].fitness = 60000;
    const Char *c0 = &E.ch[0]; const float fx = c0->x + sinf(c0->yaw) * .5f, fy = c0->y - cosf(c0->yaw) * .5f, fz = c0->z + EYEH;
    turn(); turn(); printf("%s: Einsatz laeuft, Karte %d Seite %d\n", t, W.L.num, front_screen());
    long long v = ac > 3 ? strtoll(av[3], 0, 0) : 0;
    Part P[4] = { 0 }; Shell S[4] = { 0 }; int np = 0, ns = 0, you = 0;
    if (!strcmp(t, "gut")) { S[0] = (Shell){ true, true, true, fx, fy, fz, 0, 0, 0, 0, 0, 2 }; ns = 1; P[0] = (Part){ fx, fy, fz, 0, 0, 0, 1, 1, .02f, 0, 0, { 1, 2, 3 }, 0, 1, 1 }; np = 1; }
    if (!strcmp(t, "shell")) { S[0] = (Shell){ true, false, true, fx, fy, fz, 0, 0, 0, 0, 0, (int)v }; ns = 1; }
    if (!strcmp(t, "slide")) { E.slide[0] = (Slide){ .on = true, .cell = (int)v }; E.L.c[5] ^= 1; }
    if (!strcmp(t, "active")) { you = -1; E.active = (int)v; }
    if (!strcmp(t, "win")) E.ch[1].win = (int)v;
    if (!strcmp(t, "bagpos")) { E.ch[1].win = WIN_STORE; E.ch[1].bagpos = (int)v; }
    if (!strcmp(t, "bagpos2")) { E.ch[2].win = WIN_STORE; E.ch[2].bagpos = (int)v; E.ch[2].swapt = .1f; }
    if (!strcmp(t, "hand")) { E.ch[1].win = WIN_STORE; E.ch[1].hand.id = (uint8_t)v; }
    if (!strcmp(t, "follow")) memset(&E.follow, (int)v, 1);
    if (!strcmp(t, "order")) E.ch[2].order = (int)v;
    if (!strcmp(t, "kind")) { E.nmon = 1; E.mon[0] = (Monster){ .on = true, .kind = (int)v, .x = fx, .y = fy, .z = 1 }; }
    if (!strcmp(t, "pic")) E.hit[0] = (Hit){ fx, fy, fz, 1, 0xfff, (int)v };
    if (!strcmp(t, "fireframe")) { E.ch[0].fireshow = 1; E.ch[0].fireanim = 1; E.ch[0].fireframe = (int)v; }
    if (!strcmp(t, "ramp")) { P[0] = (Part){ fx, fy, fz, 0, 0, 0, (float)v, 1, .02f, 0, 0, { 1, 2, 3 }, 0, 1, 1 }; np = 1; }
    if (!strcmp(t, "monmode")) { E.monmode = (int)v; }
    if (!strcmp(t, "karte")) {          /* valid mission, then one whose file does not exist */
        E.ch[1].win = ac > 4 ? atoi(av[4]) : WIN_STATS; if (v) E.door[0] = (Door){ .cell = (int)v, .on = true, .open = .2f, .st = 1, .moving = true };
    }
    if (!strcmp(t, "wirr")) {
        extern uint64_t h_r; extern void h_mess(World *, int); extern uint32_t h_rnd(uint32_t); extern void h_clear(void); h_r = v * 7919 + 1; const int runs = ac > 4 ? atoi(av[4]) : 1000; static World B; B = W; DWORD t0 = GetTickCount(); 
        for (int r = 0; r < runs; r++) {
            g_run = r; E = B; h_mess(&E, h_rnd(3));
            for (int i = 0; i < 4; i++) { if (h_rnd(3)) { E.ch[i].x = h_rnd(2300) / 100.f; E.ch[i].y = h_rnd(2300) / 100.f; E.ch[i].z = h_rnd(1900) / 100.f; } if (h_rnd(2)) E.ch[i].win = h_rnd(4); if (h_rnd(2)) E.ch[i].bagpos = h_rnd(30); if (h_rnd(3) == 0) E.ch[i].bag[h_rnd(30)].id = 80; if (h_rnd(2)) E.ch[i].dead = h_rnd(2); if (h_rnd(2)) E.ch[i].hand.id = h_rnd(115); }
            if (h_rnd(2)) E.nmon = h_rnd(94); if (h_rnd(2)) E.msgt = 1; if (h_rnd(2)) { memcpy(E.msg, "HALLO DORT DRUEBEN\xf7", 20); } if (h_rnd(3)) E.timeleft = h_rnd(1000);
            Part PP[300]; Shell SS[40]; const int a = h_rnd(300), b = h_rnd(40); for (int i = 0; i < a; i++) { for (size_t k = 0; k < sizeof *PP / 4; k++) ((uint32_t *)&PP[i])[k] = h_rnd(1 << 30) * 4 + h_rnd(4); if (h_rnd(4)) { PP[i] = (Part){ h_rnd(2300) / 100.f, h_rnd(2300) / 100.f, h_rnd(1900) / 100.f, h_rnd(9), 0, 0, h_rnd(100) / 100.f, h_rnd(100) / 100.f, .1f, .1f, 0, { 1, 2, 3 }, h_rnd(256), h_rnd(256), 1 }; } }
            for (int i = 0; i < b; i++) { for (size_t k = 0; k < sizeof *SS / 4; k++) ((uint32_t *)&SS[i])[k] = h_rnd(1 << 30) * 4 + h_rnd(4); if (h_rnd(2)) SS[i] = (Shell){ true, h_rnd(2), true, h_rnd(2300) / 100.f, h_rnd(2300) / 100.f, h_rnd(1900) / 100.f, h_rnd(9), h_rnd(9), h_rnd(9), 1, 1, h_rnd(5) }; }
            g_phase = 10; frame_(&E, (int)h_rnd(6) - 1, PP, a, SS, b); s_mode = h_rnd(3); if (!guest_listen()) puts("listen");
            h_clear(); Input in[4] = { 0 }; g_phase = 11; guest_step(&in[W.active], 1 / 60.f); g_phase = 12; bool stop = false; float info = 0; s_fingers = h_rnd(2); if (s_fingers) fingers(1600, 900, &in[0], &stop, &info, 1 / 60.f);
            g_phase = 13; s_by = 1; s_cmd.key = true; s_cmd.t = 1; cmd_step(1 / 60.f); s_cmd.on = h_rnd(2); g_phase = 14; draw(1600, 900, s_mode, 1, 1 / 60.f, false, 0, 60); g_phase = 15; results(&W);
            if (r % 1000 == 999) printf("   %d Bilder, %lu s\n", r + 1, (GetTickCount() - t0) / 1000);
        }
        printf("wirr: ohne Absturz zu Ende\n"); return 0;
    }
    frame_(&E, you, P, np, S, ns);
    for (int i = 0; i < 3; i++) turn();
    if (!strcmp(t, "monmode")) { const int set[OPT_COUNT] = { s_mode, 1, s_cross, s_crosscol, 1, g_lang, 1, 1, 0, 0, W.monmode, 0, 0, 0, 0 }; memcpy(g_opt, set, sizeof set); if (W.monmode == (int)v) { printf("monmode uebernommen\n"); return 1; }
        uint8_t m[MIRROR]; const int keep = front_screen(); front_open(F_PAUSE); front_open(F_OPTIONS); const size_t n = front_state(m, 2); front_open(keep); h_queue(M_FRONT, m, n); guest_listen(); if (s_mirrored) { printf("Optionen gespiegelt\n"); return 1; } front_draw(&W, 1600, 900, false); }
    if (!strcmp(t, "follow")) { h_queue(M_START, &st, sizeof st); turn(); turn(); h_mode = NET_OFF; world_load(&W, 1); front_open(F_NONE); turn(); turn(); }          /* the next mission, then one of one's own */
    if (!strcmp(t, "karte")) { st.map = 48; h_queue(M_START, &st, sizeof st); turn(); if (front_screen() == F_NONE && !guest()) { printf("Einsatz laeuft allein weiter\n"); return 1; } }
    printf("%s: ohne Absturz zu Ende\n", t); return 0;
}
