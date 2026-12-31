/* paints every menu page into pictures, without a window: seiten.exe <daten> <breite> <hoehe> <ausgabe> <ordner der spielstaende> [0 = English] [1 = all places of the map builder too, 60-94]; built with world.c, data.c, text.c, monster.c, orders.c, gear.c, block.c, items.c, win.c, sound.c, gen.c, net.c, wan.c, sync.c and -Isrc (wan.c wants hg_https() of the system: on the Mac and Linux a stub that returns 0 will do) */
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
static int s_bad;
static void built(int k, int W, int H, bool pad)                /* a page of the map builder: no text on another one, none over the rim or into the map */
{
    page(k, W, H, pad);
    for (int i = 0; i < s_nplace; i++) {
        const int x = s_place[i].x, y = s_place[i].y, r = x + s_place[i].w, b = y + s_place[i].h - 2, n = (int)strcspn(s_place[i].t, "\n");
        if (x < 2 || y < 0 || r > s_w - 2 || y + s_place[i].h > s_h + 2) { printf("Bild %d: am Rand: %.*s\n", k, n, s_place[i].t); s_bad++; }
        for (int j = 0; j < i; j++) if (x < s_place[j].x + s_place[j].w + 3 && s_place[j].x < r + 3 && y < s_place[j].y + s_place[j].h - 2 && s_place[j].y < b) { printf("Bild %d: uebereinander: %.*s / %.*s\n", k, n, s_place[i].t, (int)strcspn(s_place[j].t, "\n"), s_place[j].t); s_bad++; }
        if (s_scr == F_BUILD && s_gsok && x < s_viewat[0] + s_viewat[2] + 4 && r > s_viewat[0] - 4 && y < s_viewat[1] + s_viewat[2] + 4 && b > s_viewat[1] - 4) { printf("Bild %d: in der Karte: %.*s\n", k, n, s_place[i].t); s_bad++; }
        if (s_scr == F_SLOTS && x == s_w / 2 - 150 && r > s_w / 2 + 94) { printf("Bild %d: unter den Gesichtern: %.*s\n", k, n, s_place[i].t); s_bad++; }
    }
    if (s_scr == F_BUILD && (s_viewat[1] + s_viewat[2] > s_h - FOOT || s_viewat[2] < 23 * 7)) { printf("Bild %d: Karte %d gross bei %d\n", k, s_viewat[2], s_viewat[1]); s_bad++; }
}
static void slotted(int i, int p) { s_slot[i] = (Slotinfo){ .on = true, .kind = G_BUILD, .place = GEN_MAP, .inside = i & 1, .team = { 1, 2, 6, 7 } }; gen_encode(&(GenSet){ { (uint8_t)(p / 3), 1, 1, (uint8_t)(p % 3), 1, 1, 1, 1 }, (uint32_t)p }, s_slot[i].code); }
static void oneline(void)                                      /* menu texts that stand in one line and are not made smaller: do they fit the smallest window? The lines at the foot (with wide gaps) choose their letters themselves */
{
    bool on = false; const int was = g_lang;
    for (int i = 0; i < text_count(); i++) {
        if (!strcmp(text_pair(i, false), "Im Netzwerk mitspielen")) on = true;
        if (!strcmp(text_pair(i, false), "anordnen ...")) on = false;
        for (int l = 0; l < 2 && on; l++) { const char *t = text_pair(i, !l); g_lang = l; if (!strstr(t, "     ") && !strstr(t, "T.B.S.") && width(&s_low, t) > 640 - 16) { printf("zu breit fuer eine Zeile (%d): %s\n", width(&s_low, t), t); s_bad++; } }
    }
    g_lang = was;
}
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
    g_lang = ac > 6 ? atoi(av[6]) : 1; g_game.kind = G_BUILD;                                 /* the map builder */
    front_open(F_KIND); s_sel = 3; page(50, W, H, false);
    s_gsin = true; s_gs = (GenSet){ { 1, 1, 1, 0, 1, 1, 1, 1 }, 4711 };                       /* never the settings of the player */
    front_open(F_BUILD); s_sel = 1; built(51, W, H, false); s_sel = GB_PLAY; built(52, W, H, true); g_touch = true; built(53, W, H, false); g_touch = false;
    front_open(F_GENCODE); snprintf(s_gin, sizeof s_gin, "47C6Z"); s_sel = 12; s_t = .2f; built(54, W, H, true);
    for (s_nkept = 0; s_nkept < 18; s_nkept++) { const GenSet was = s_gs; s_gs.seed = (uint32_t)(4711 + s_nkept); setplace(s_nkept % PLACES); gen_encode(&s_gs, s_kept[s_nkept].code); keepname(s_kept[s_nkept].name, sizeof s_kept[0].name); s_gs = was; }
    s_scr = F_GENLIST; s_sel = 9; built(55, W, H, false);
    gen_build(&s_gs); g_game.dest = GEN_MAP; s_scr = F_BRIEF; s_t = 5; built(56, W, H, false);
    for (int i = 0; i < 6; i++) slotted(i, i * 7 % 15);
    s_scr = F_SLOTS; s_from = F_TITLE; s_saving = false; s_sel = 1; built(57, W, H, false); s_go = s_slot[1]; s_goslot = 6; s_scr = F_TITLE; s_sel = 0; page(58, W, H, false);
    for (int p = 0; p < PLACES && ac > 7; p++) { setplace(p); for (int i = 1; i < GEN_SLIDERS; i++) if (i != GS_PLACE) s_gs.v[i] = (uint8_t)((p + i) % 3); front_open(F_BUILD); s_sel = p % GB_ROWS; built(60 + p, W, H, p & 1); g_game.dest = GEN_MAP; s_scr = F_BRIEF; s_t = 5; built(80 + p, W, H, p & 1); }          /* every place */
    oneline(); printf("Kartenbaukasten und einzeilige Texte: %d Fehler\n", s_bad); return s_bad > 0;
}
