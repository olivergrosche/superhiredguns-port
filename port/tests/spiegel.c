/* pages of the host on the screen of a guest: nonsense from the network must neither crash nor leave the program in a strange state; spiegel.exe <daten> <runden>; built like seiten.c, with -fsanitize=undefined -fsanitize-undefined-trap-on-error */
#include "front.c"
static int s_drawn;
void gfx_panel(int slot, const Panel *p, float x, float y, float sf, int W, int H) { (void)slot; (void)p; (void)x; (void)y; (void)sf; (void)W; (void)H; s_drawn++; }
static World w;
static uint32_t s_r = 12345;
static uint32_t rnd(void) { s_r ^= s_r << 13; s_r ^= s_r >> 17; s_r ^= s_r << 5; return s_r; }
int main(int ac, char **av)
{
    const int n = ac > 2 ? atoi(av[2]) : 20000; int taken = 0; static uint8_t m[MIRROR]; static const int SHARED[] = { F_JOIN, F_TEAM, F_WORLD, F_ASK, F_BRIEF, F_WHO, F_DONE, F_FAILED, F_OUTRO };
    if (!data_init(av[1])) return 1;
    world_load(&w, 1); if (!front_init("test_")) { printf("%s\n", g_err); return 1; }
    for (int i = 0; i < n; i++) {
        memset(&g_game, 0, sizeof g_game); g_game.kind = 1 + (int)(rnd() % 3); g_game.place = 1 + (int)(rnd() % 21); g_game.dest = 1 + (int)(rnd() % 47); for (int k = 0; k < 4; k++) { g_game.team[k] = (int)(rnd() % 12); g_own[k] = (int)(rnd() % 5); }
        s_scr = SHARED[rnd() % 9]; s_from = F_BRIEF; s_t = (rnd() % 100) / 10.f; s_n = (int)(rnd() % 5); s_cur = (int)(rnd() % 12); s_roll = (float)s_cur; s_page = (int)(rnd() % 5); s_outpage = (int)(rnd() % 4); s_pages = (int)(rnd() % 5); g_players = 1 + (int)(rnd() % 4); s_cx = s_cy = 50; s_note = 0;
        const size_t k = front_state(m, (int)(rnd() % 5)); const int hits = i % 4 ? (int)(rnd() % 12) : 0;
        for (int h = 0; h < hits; h++) { const size_t at = rnd() % (rnd() & 1 ? k : 160 < k ? 160 : k); if (rnd() & 1) m[at] = (uint8_t)rnd(); else { const uint32_t v = rnd() & 1 ? rnd() : rnd() % 64; memcpy(m + (at & ~(size_t)3), &v, 4); } }
        if (!front_mirror(m, k)) { if (!hits) { printf("eine heile Seite wurde abgelehnt: %d\n", s_scr); return 1; } continue; }
        taken++; Nav v = { 0 }; front_draw(&w, 640 + (int)(rnd() % 3) * 500, 440 + (int)(rnd() % 3) * 300, rnd() & 1); front_tap((float)(rnd() % 1600), (float)(rnd() % 1000), &v); (void)front_turn(); (void)front_song(); (void)front_behind();
    }
    front_mirror(m, 3); printf("%d von %d Seiten angenommen und gezeichnet, %d Bilder, kein Absturz\n", taken, n, s_drawn); return 0;
}
