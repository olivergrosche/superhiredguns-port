/* paints every menu page into pictures, without a window: seiten.exe <daten> <breite> <hoehe> <ausgabe> <ordner der spielstaende> [0 = English]; built with world.c, data.c, text.c, monster.c, orders.c, gear.c, block.c, items.c, win.c, sound.c and -Isrc */
#include "front.c"
static const char *s_out; static int s_k;
void gfx_panel(int slot, const Panel *p, float x, float y, float sf, int W, int H)
{
    (void)slot; (void)x; (void)y; (void)W; (void)H; const int w2 = (int)(p->w * sf), h2 = (int)(p->h * sf);
    uint8_t *o = malloc((size_t)w2 * h2 * 4);
    for (int j = 0; j < h2; j++) for (int i = 0; i < w2; i++) { const uint8_t *q = p->rgba + ((size_t)(j / sf) * p->w + (int)(i / sf)) * 4; uint8_t *z = o + ((size_t)j * w2 + i) * 4; memcpy(z, q, 4); z[3] = 255; }
    char n[300]; snprintf(n, sizeof n, "%s_%02d.png", s_out, s_k); png_write(n, w2, h2, o, false); free(o);
}
static World w;
static void page(int k, int W, int H, bool pad) { s_k = k; front_draw(&w, W, H, pad); }
int main(int ac, char **av)
{
    const int W = atoi(av[2]), H = atoi(av[3]); s_out = av[4];
    if (!data_init(av[1])) return 1;
    g_lang = ac > 6 ? atoi(av[6]) : 1; world_load(&w, 1);
    if (!front_init(av[5])) { printf("%s\n", g_err); return 1; }
    printf("klein %dx%d x%d, mittel %dx%d, breit %dx%d, gross %dx%d\n", s_low.w, s_low.h, s_low.planes, s_mid.w, s_mid.h, s_wide.w, s_wide.h, s_big.w, s_big.h);
    for (int i = 0; i < OPT_COUNT; i++) g_opt[i] = 1; g_opt[OPT_KEYS] = 0; g_opt[OPT_VOLFX] = 100; g_opt[OPT_VOLMU] = 80;
    g_game.kind = G_CAMPAIGN; g_game.team[0] = 1; g_game.team[1] = 2; g_game.team[2] = 6; g_game.team[3] = 7; g_game.place = 13; g_game.seen[13] = true; g_game.missions = 3;
    for (int i = 0; i < 4; i++) { w.ch[i].fitness = 40000 + i * 8000; w.ch[i].kills = 3 * i; w.ch[i].experience = 120 * i; } w.ch[2].dead = true; w.ch[0].exited = w.ch[1].exited = true;
    front_open(F_TITLE); page(0, W, H, false);
    front_open(F_KIND); page(1, W, H, false);
    front_open(F_LIST); page(2, W, H, false);
    front_open(F_TEAM); page(3, W, H, false);
    g_players = 3; g_pads = 3; front_open(F_PLAYERS); page(4, W, H, false); front_open(F_JOIN); page(5, W, H, true);
    g_here[1] = g_here[2] = g_here[3] = true; g_own[0] = 1; g_own[1] = 2; g_own[2] = 3; s_scr = F_PAUSE; front_open(F_WHO); page(6, W, H, true);
    g_players = 1; s_scr = F_PAUSE; s_t = 5; page(7, W, H, false); front_open(F_OPTIONS); g_touch = true; page(8, W, H, false); g_touch = false;
    s_scr = F_PAUSE; s_from = F_PAUSE; for (int i = 0; i < 4; i++) { s_slot[i].on = true; s_slot[i].kind = 1; s_slot[i].place = 7; s_slot[i].missions = i; s_slot[i].inside = i & 1; } s_scr = F_SLOTS; s_saving = true; page(9, W, H, false);
    front_open(F_WORLD); s_t = 5; page(10, W, H, false); s_cur = 7; page(11, W, H, false);
    g_game.dest = 7; s_scr = F_ASK; page(12, W, H, false);
    g_game.dest = 7; place(7); s_scr = F_BRIEF; s_t = 5; page(13, W, H, false);
    s_scr = F_FAILED; s_late = true; page(14, W, H, false); s_scr = F_DONE; page(15, W, H, false);
    s_pages = 2; s_page4[0] = 1; s_page4[1] = 6; s_scr = F_OUTRO; s_outpage = 0; page(16, W, H, false); s_outpage = 1; page(17, W, H, false); s_outpage = 2; page(18, W, H, false);
    s_scr = F_KEYS; s_from = F_PAUSE; page(19, W, H, false); s_scr = F_TITLE; hint("Gespeichert"); page(20, W, H, false);
    g_netlocal = true; front_open(F_NET); page(21, W, H, false); net_open(); snprintf(s_ip, sizeof s_ip, "192.168.0.10"); s_sel = 1; s_t = .1f; page(22, W, H, false); net_close(); front_open(F_NETWAIT); page(23, W, H, false);
    for (int c = 0; c < 12; c++) { s_scr = F_TEAM; s_note = 0; s_n = 2; s_cur = c + 1; s_roll = c + 1; page(30 + c, W, H, c & 1); }
    return 0;
}
