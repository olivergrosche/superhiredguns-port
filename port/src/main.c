/* Hired Guns raycaster test program: window, controls, the three screen modes, hidden test runs. */
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#else
#include <unistd.h>
#define _setmode(f, m) ((void)(f))
#define _fileno fileno
#define _fdopen fdopen
#define _dup dup
#define _dup2 dup2
#endif
#include "hg.h"
#include "world.h"
#include "front.h"
#include "touch.h"
#include "import.h"
#include "sync.h"
#include "gen.h"
#include <SDL.h>
#include <SDL_opengl.h>
#ifdef _WIN32
#include <SDL_hidapi.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static World W;
static RectF s_cur[4];
static int s_hoststate;                             /* guest: what the host is doing, ST_... */
static bool s_curok;
static bool s_pad;                                  /* show controller buttons in the hints */

/* players: number one uses the keyboard and the first controller and leads the team, every further controller takes over another character */
typedef struct { SDL_GameController *c; int ch, num; uint32_t was; bool combo, wait, back, still, lt; struct { int dir; float t; } rep; int navheld; float navrep; } Pad;
static Pad s_pads[4];
/* Players from other machines (net.h) sit in the same seats as controllers: everything about who steers whom works for them unchanged. Their "controller" is one of these places */
static char s_far[4];
static FarNav s_farnav[GUESTS]; static bool s_mirrored;                         /* guest: the page on the screen is the one of the host */
static int s_farpad[GUESTS] = { -1, -1, -1 }; static bool s_begun[GUESTS];      /* host: seat of a guest; has the mission been sent to him? */
static bool isfar(int i) { return (char *)s_pads[i].c >= s_far && (char *)s_pads[i].c < s_far + 4; }
static bool guest(void) { return net_mode() == NET_GUEST; }
static bool s_padgone;
static int s_p1 = -1, s_mode, s_modewas = -1;       /* controller of player one; screen mode */
static bool s_hum[4];
static const uint32_t PCOL[5] = { 0, 0xD7A030FF, 0x49B8D0FF, 0x78B83CFF, 0xC860A8FF };

static int s_volfx = 100, s_volmu = 80, s_juke = -1; /* sound settings */
static bool s_a1200, s_softpan;
static SDL_AudioDeviceID s_dev;
static SDL_Joystick *plug(void); static void unplug(SDL_Joystick *j);
static Monster *s_prey;                            /* self test: the one that was put there */
static bool grab, s_press;                          /* the mouse belongs to the mission; its button is still down from the click that brought it there */
static void capture(bool on, bool real) { grab = on; s_press = on; if (real) SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE); }      /* real: not in hidden tests, they leave the mouse of the user alone */
static bool s_fingers;                              /* player one plays with the fingers: buttons on the screen */
static bool s_space;                                /* space bar held with the bag open */
static void alock(bool on) { if (s_dev) { if (on) SDL_LockAudioDevice(s_dev); else SDL_UnlockAudioDevice(s_dev); } }
static int s_calls;
static void audio(void *u, Uint8 *b, int n) { (void)u; s_calls++; snd_render((int16_t *)b, n / 4, 48000); }
static void soundset(void) { snd_options(s_volfx * s_volfx / 1e4f, s_volmu * s_volmu / 1e4f, s_a1200, s_softpan ? .55f : 0); }
static void note(const char *f, const char *a, int v) { char t[90]; snprintf(t, sizeof t, tr(f), tr(a), v); say(&W, t); W.msgt = 2.5f; }

static FILE *wavopen(const char *name) { FILE *f = fopen(name, "wb"); char h[44] = { 0 }; if (f) fwrite(h, 1, 44, f); return f; }
static void wavput(FILE *f, int n) { static int16_t b[2 * 800]; snd_render(b, n, 48000); fwrite(b, 4, n, f); }
static void wavclose(FILE *f)
{
    uint32_t n = (uint32_t)ftell(f) - 44, h[11] = { 0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 0x00020001, 48000, 48000 * 4, 0x00100004, 0x61746164, n };
    fseek(f, 0, SEEK_SET); fwrite(h, 4, 11, f); fclose(f);
}

static int player_of(int ch)                        /* 1..4, 0 = belongs to the team */
{
    if (guest()) return g_seen.who[ch & 3];
    if (ch == W.active) return 1;
    for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && s_pads[i].ch == ch) return s_pads[i].num;
    return 0;
}
static int slot_of(int p)                           /* whom player p steers right now, -1 = nobody */
{
    if (guest()) { for (int i = 0; i < 4; i++) if (g_seen.who[i] == p) return i; return -1; }
    if (p == 1) return W.active;
    for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && s_pads[i].ch >= 0 && s_pads[i].num == p) return s_pads[i].ch;
    return -1;
}
/* characters belong to players (g_own, chosen before the mission); those of nobody, or of somebody who is not here, are free for everyone */
static bool may(int p, int c) { int o = g_own[c]; return !o || o == p || slot_of(o) < 0; }
static int freechar(int p, int from, int dir) { for (int k = 1; k < 4; k++) { int c = (from + dir * k + 8) & 3; if (!player_of(c) && !W.ch[c].dead && may(p, c)) return c; } return -1; }
static void leads(void)                             /* companions follow the player they belong to */
{
    for (int i = 0; i < 4; i++) { int l = g_own[i] > 1 ? slot_of(g_own[i]) : -1; g_leads[i] = l >= 0 && l != i ? l : -1; }
}
static void toteam(int ch)                          /* falls in behind the leader again, from the nearest point of the trail */
{
    Char *c = &W.ch[ch];
    float best = 1e9f;
    c->trail = 0; c->cool = 0; c->win = WIN_VIEW; order_set(&W, ch, O_FOLLOW, 0, -1);
    for (int i = 0; i < W.ntrail; i++) { float *t = W.trail[i], d = hypotf(hypotf(t[0] - c->x, t[1] - c->y), (t[2] - c->z) * 3); if (d <= best) { best = d; c->trail = i; } }
}
static int s_nettest, s_same, s_differ;             /* 1 host, 2 guest; frames that were the same as the world of the host */
static bool mine(int p) { return guest() ? p && p == g_seen.who[W.active] : p == 1; }               /* the player in front of this screen */
static int mates(void) { int n = 0; for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && !isfar(i) && s_pads[i].ch >= 0) n++; return n; }      /* further players in front of it */
static int others(void) { int n = 0; if (guest()) { for (int i = 0; i < 4; i++) n += g_seen.who[i] && i != W.active; return n; } for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && s_pads[i].ch >= 0) n++; return n; }
static void joined(int was)                         /* two or more players: four equal views, back to the old mode when alone again */
{
    int n = mates();
    if (n && !was) { s_modewas = s_mode; s_mode = 0; } else if (!n && was && s_modewas >= 0) { s_mode = s_modewas; s_modewas = -1; }
}
static bool join(int i)
{
    int c = -1, was = mates(), num = 0;
    s_pads[i].ch = -1; s_pads[i].wait = true;
    for (int q = 2; q <= 4 && !num; q++) if (slot_of(q) < 0) for (int k = 0; k < 4; k++) if (g_own[k] == q && !player_of(k) && !W.ch[k].dead) { num = q; c = k; break; }        /* takes the seat of somebody who has left */
    for (int q = 2; q <= 4 && !num; q++) { bool taken = false; for (int k = 0; k < 4; k++) taken |= k != i && k != s_p1 && s_pads[k].c && s_pads[k].ch >= 0 && s_pads[k].num == q; if (!taken) num = q; }
    if (c < 0 && num) c = freechar(num, W.active, 1);
    for (int k = 1; k < 4 && c < 0; k++) { int q = (W.active + k) & 3; if (!player_of(q) && !W.ch[q].dead) c = q; }        /* or a companion of somebody else */
    if (c < 0 || !num) { say(&W, "ALLE VIER FIGUREN SIND BESETZT"); return false; }
    if (g_own[c]) g_own[c] = num;
    s_pads[i].ch = c; s_pads[i].num = num; s_pads[i].wait = s_pads[i].back = s_pads[i].combo = false; W.ch[c].cool = 0;
    joined(was);
    note(num == 2 ? "SPIELER 2: %s" : num == 3 ? "SPIELER 3: %s" : "SPIELER 4: %s", W.ch[c].name, 0);
    return true;
}
static void leave(int i, bool unplugged)
{
    int c = s_pads[i].ch, was = mates();
    if (i == s_p1) { s_p1 = -1; s_padgone = true; say(&W, s_fingers ? "CONTROLLER 1 GETRENNT" : "CONTROLLER 1 GETRENNT - WEITER MIT DER TASTATUR"); if (!unplugged) return; }
    else if (c >= 0) { s_pads[i].ch = -1; toteam(c); note("%s GEHÖRT WIEDER ZUM TEAM", W.ch[c].name, 0); }
    s_pads[i].wait = true;
    if (unplugged) { if (!isfar(i)) SDL_GameControllerClose(s_pads[i].c); memset(&s_pads[i], 0, sizeof s_pads[i]); s_pads[i].ch = -1; }
    joined(was);
}
static void lead(int n)                             /* player one changes the character; the new leader starts its own trail, the team lines up behind it */
{
    if (n < 0 || n == W.active || player_of(n) || W.ch[n].dead || !may(1, n)) return;
    int was = W.active;
    W.ch[was].win = WIN_VIEW; W.active = n; W.ntrail = 0;
    order_changed(&W, was, n);
    if (!W.ch[was].dead && W.ch[n].saidt <= 0) { talk(&W, 21 + n, n); W.ch[n].saidt = 40; }
}

static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int unit(int w, int h) { return imax(1, imin(h / 2 / 103, w / 2 / 160)); }                /* size of an original pixel for this resolution, always whole */
static void layout(int mode, int active, int w, int h, RectF r[4])
{
    float g = h / 180.f < 3 ? 3 : floorf(h / 180.f);
    if (mode == 0) {
        for (int i = 0; i < 4; i++) { float cw = floorf((w - g) / 2), ch = floorf((h - g) / 2); r[i] = (RectF){ (i & 1) * (cw + g), (i >> 1) * (ch + g), cw, ch }; }
        return;
    }
    int k = 0;
    if (mode == 1) {
        float sw = floorf(w * .255f), sh = floorf((h - 2 * g) / 3);
        for (int i = 0; i < 4; i++) if (i == active) r[i] = (RectF){ 0, 0, w - sw - g, h }; else { r[i] = (RectF){ w - sw, k * (sh + g), sw, sh }; k++; }
        return;
    }
    /* full screen: portrait and tabs at the upper left, the three others in a row beside them, the rest stays free; mode 3: the others have gone up and away */
    float m = g, bar = 156 * imax(1, unit(w, h) - 1), sw = floorf(fminf((w - bar - 4 * m) / 3, h * .23f * 160 / 103)), sh = floorf(sw * 103 / 160);
    for (int i = 0; i < 4; i++) if (i == active) r[i] = (RectF){ 0, 0, w, h }; else { r[i] = (RectF){ w - (3 - k) * (sw + m), mode == 3 ? -sh - 2 * m : m, sw, sh }; k++; }
}

static void frame(RectF r, float t, uint32_t c) { gfx_rect(r.x, r.y, r.w, t, c); gfx_rect(r.x, r.y + r.h - t, r.w, t, c); gfx_rect(r.x, r.y, t, r.h, c); gfx_rect(r.x + r.w - t, r.y, t, r.h, c); }

static const char *MODE[4] = { "VIER ANSICHTEN", "EINE GROSS, DREI KLEIN", "VOLLBILD", "VOLLBILD, NUR EINE" };
static void nextview(void) { s_mode = (s_mode + 1) % (mates() ? 3 : 4); }
static const char *HELP[] = { "SUPERHIREDGUNS - STEUERUNG", "", "\tCONTROLLER\tTASTATUR UND MAUS",
    "LAUFEN, RENNEN\tLINKER STICK\tW A S D, UMSCHALT", "UMSEHEN\tRECHTER STICK\tMAUS", "SCHIESSEN, BENUTZEN\tRT\tLINKE MAUSTASTE", "GRANATE: IN DIE HAND, DANN\tRT\tLINKE MAUSTASTE",
    "NACHLADEN\tLT, X\tRECHTE MAUSTASTE, R", "WAFFE WECHSELN\tKREUZ LINKS, RECHTS\tMAUSRAD", "NEHMEN, SCHALTEN, SCHIEBEN\tA\tE", "BLOCK ZIEHEN\tDAVOR X\tDAVOR R", "AUFTAUCHEN\tA HALTEN\tLEERTASTE",
    "INVENTAR, KARTE, WERTE\tY, BACK\tI, M, C", "  REITER WECHSELN\tKREUZ LINKS, RECHTS\tPFEILE, Q", "  FENSTER ZU\tB\tESC", "  INVENTAR: WÄHLEN\tKREUZ HOCH, RUNTER\tPFEILE, MAUSRAD", "  IN DIE HAND NEHMEN\tA\tE, LINKE MAUSTASTE", "  SOFORT ESSEN, HEILEN\tRT\tLEERTASTE", "  ABLEGEN, INFO\tX, R3\tG, B",
    "  KARTE: SCHIEBEN, ZOOM\tLINKER STICK, LT, RT\tMAUS ZIEHEN, RAD", "  EBENE, ZUR FIGUR\tKREUZ HOCH, RUNTER, A\tPFEILE, RECHTE TASTE",
    "FIGUR WECHSELN\tLB, RB\t1 2 3 4", "TEAM FOLGT, WARTET\tB\tF", "BEFEHLSRAD FÜR DAS TEAM\tB HALTEN, LINKER STICK\tF HALTEN, MAUS", "TEAM: HIN, ANGRIFF, HOLEN\tKREUZ HOCH\tV, MITTLERE MAUSTASTE", "TEAM BEI MIR SAMMELN\tKREUZ RUNTER\tN", "HELMLAMPE\tR3\tL", "BILDSCHIRMANSICHT\tLINKEN STICK DRÜCKEN\tTAB", "", "NUR IM TEST", "ANDERE KARTE\tBACK + LB, RB\tBILD AUF, BILD AB", "TÜR TROTZDEM ÖFFNEN\tBACK + A\tT", "MONSTER UMSCHALTEN\tBACK + R3\tF10", 
    "EFFEKTE, PIXEL, SPRACHE\tSTART, OPTIONEN\tF2, F3, F4", "", "KLANG", "MUSIK WECHSELN, AUS\tBACK + HOCH, RUNTER\tF5", "LAUTSTÄRKE\tBACK + LINKS, RECHTS\tF8 EFFEKTE, F9 MUSIK", "KLANGBILD, STEREO\tSTART, OPTIONEN\tF6 A500 / A1200, F7",
    "", "KOOP: CONTROLLER ANSTECKEN, ER ÜBERNIMMT EINE FREIE FIGUR", "EIGENE FIGUR, AUSSTEIGEN\tBACK + B", "PAUSE, SPEICHERN, MENÜ\tSTART\tESC", "HILFE, VOLLBILD\tSTART, STEUERUNG\tF1, F11" };

static const int HELPCOL[3] = { 8, 132, 252 }; enum { HELPW = 376 };
static const char *HELPF[] = { "SUPERHIREDGUNS - TOUCH-STEUERUNG", "", "\tFINGER", "LAUFEN, RENNEN\tLINKS AUFLEGEN UND SCHIEBEN, WEITER = RENNEN", "UMSEHEN\tRECHTS WISCHEN", "SCHIESSEN, BENUTZEN\tRECHTS KURZ TIPPEN", "DAUERFEUER\tFINGER RECHTS LIEGEN LASSEN, WISCHEN = ZIELEN",
    "AUFNEHMEN, SCHALTER, TÜR\tAKTION", "AUFTAUCHEN\tAKTION HALTEN", "BLOCK SCHIEBEN, ZIEHEN\tDAVOR: SCHIEBEN, ZIEHEN", "NACHLADEN, NÄCHSTE WAFFE\tLADEN, WAFFE", "FIGUR WECHSELN\tIHRE KLEINE ANSICHT ANTIPPEN", "", "TEAM FOLGT, WARTET\tTEAM",
    "BEFEHLSRAD\tTEAM HALTEN, IN DIE RICHTUNG ZIEHEN", "TEAM ZUM FADENKREUZ\tDORTHIN", "TEAM ZU MIR\tSAMMELN", "", "INVENTAR\tLISTE MIT DEM FINGER SCHIEBEN", "KARTE\tEIN FINGER SCHIEBT, ZWEI ZOOMEN", "", "EIN CONTROLLER KANN JEDERZEIT DAZUKOMMEN" };
/* Whole steps of the mouse wheel. A trackpad, or a wheel without notches, sends many small steps whose whole part is 0: those are added up
 * (the SDL 3 layer of the Mac and Linux builds does the same itself). Before, a step of 0 counted as one downwards. */
static int wheelsteps(const SDL_Event *e)
{
#if defined(SDL_MAJOR_VERSION) && SDL_MAJOR_VERSION == 2 && SDL_MINOR_VERSION >= 18
    static float sum; const float y = e->wheel.preciseY != 0 ? e->wheel.preciseY : (float)e->wheel.y;
    if (sum * y < 0) sum = 0;
    sum += y; const int n = (int)sum; sum -= n; return n;
#else
    return e->wheel.y;
#endif
}
/* every player has an order wheel; s_by is the one whose turn it is */
typedef struct { bool on, key, pad, ready, seen; float t, x, y, ax, ay; int to, aim, cell, foe; } Cmd;     /* ready: the left stick has let go of walking and may choose */
static Cmd s_cmds[5] = { { .to = -1, .aim = -1 }, { .to = -1, .aim = -1 }, { .to = -1, .aim = -1 }, { .to = -1, .aim = -1 }, { .to = -1, .aim = -1 } };
static int s_by = 1;
#define s_cmd s_cmds[s_by]
static bool give(int by, int who, int what, int cell, int foe)           /* an order; a guest sends it to the host */
{
    if (!guest()) return order_give(&W, by, who, what, cell, foe);
    const Order o = { (int8_t)who, (int8_t)what, cell, foe }; return net_send(0, M_ORDER, &o, sizeof o);
}
static int boss(void) { if (guest()) return W.active; int c = slot_of(s_by); return c < 0 ? W.active : c; }
static bool commandable(int i) { int b = boss(); return i != b && !W.ch[i].dead && !s_hum[i] && !player_of(i) && (g_leads[i] >= 0 ? g_leads[i] : W.active) == b; }
static void togglefollow(void)                      /* short press: everybody follows, or everybody stays */
{
    bool all = true, any = false;
    for (int i = 0; i < 4; i++) if (commandable(i)) { any = true; all &= W.ch[i].order == O_FOLLOW; }
    if (any) give(boss(), -1, all ? O_HOLD : O_FOLLOW, 0, -1);
}
#ifdef _WIN32
/* Xbox controllers on Bluetooth that Windows does not offer to games as one (the small "Nano" with the new Xbox driver): SDL sees a bare joystick without triggers. Their reports all look
 * the same, so they are read directly and handed on as an ordinary controller. */
typedef struct { SDL_hid_device *h; SDL_Joystick *j; int id; } Bridge;
static Bridge s_bridge[4];
static void bridge_feed(SDL_Joystick *j, const uint8_t *d, int n)
{
    static const uint8_t LOW[6][2] = { { 0x01, SDL_CONTROLLER_BUTTON_A }, { 0x02, SDL_CONTROLLER_BUTTON_B }, { 0x08, SDL_CONTROLLER_BUTTON_X }, { 0x10, SDL_CONTROLLER_BUTTON_Y }, { 0x40, SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { 0x80, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER } },
        HIGH[5][2] = { { 0x04, SDL_CONTROLLER_BUTTON_BACK }, { 0x08, SDL_CONTROLLER_BUTTON_START }, { 0x10, SDL_CONTROLLER_BUTTON_GUIDE }, { 0x20, SDL_CONTROLLER_BUTTON_LEFTSTICK }, { 0x40, SDL_CONTROLLER_BUTTON_RIGHTSTICK } };
    #define LE(o) (d[o] | d[(o) + 1] << 8)
    if (n < 16 || d[0] != 1) return;
    for (int k = 0; k < 4; k++) SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_LEFTX + k, (Sint16)(LE(1 + k * 2) - 0x8000));
    for (int k = 0; k < 2; k++) { int v = (LE(9 + k * 2) & 1023) * 64 - 32768; SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERLEFT + k, (Sint16)(v > 32700 ? 32767 : v)); }
    const int hat = d[13];                          /* 0 = centre, 1 = up, then clockwise */
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_DPAD_UP, hat == 8 || hat == 1 || hat == 2); SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, hat >= 2 && hat <= 4);
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_DPAD_DOWN, hat >= 4 && hat <= 6); SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_DPAD_LEFT, hat >= 6 && hat <= 8);
    for (int k = 0; k < 6; k++) SDL_JoystickSetVirtualButton(j, LOW[k][1], (d[14] & LOW[k][0]) != 0);
    for (int k = 0; k < 5; k++) SDL_JoystickSetVirtualButton(j, HIGH[k][1], (d[15] & HIGH[k][0]) != 0);
    #undef LE
}
static bool bridge_open(int product)
{
    bool ok = false;
    SDL_hid_device_info *l = SDL_hid_enumerate(0x045e, (unsigned short)product);
    for (SDL_hid_device_info *q = l; q && !ok; q = q->next) {
        if (q->usage_page != 1 || q->usage != 5) continue;
        for (int i = 0; i < 4 && !ok; i++) if (!s_bridge[i].h) {
            SDL_hid_device *h = SDL_hid_open_path(q->path, 0);
            if (!h) break;
            SDL_hid_set_nonblocking(h, 1);
            SDL_Joystick *j = plug();
            if (!j) { SDL_hid_close(h); break; }
            s_bridge[i] = (Bridge){ h, j, SDL_JoystickInstanceID(j) }; ok = true;
        }
    }
    SDL_hid_free_enumeration(l);
    return ok;
}
static void bridge_step(void)
{
    uint8_t d[64];
    for (int i = 0; i < 4; i++) if (s_bridge[i].h) {
        int n;
        while ((n = SDL_hid_read(s_bridge[i].h, d, sizeof d)) > 0) bridge_feed(s_bridge[i].j, d, n);
        if (n < 0) { SDL_hid_close(s_bridge[i].h); unplug(s_bridge[i].j); s_bridge[i] = (Bridge){ 0 }; }             /* switched off */
    }
}
#endif
/* the order wheel: held open with B or F, direction with the right stick or the mouse, letting go gives the order */
static int s_arrow; static float s_arrowt;      /* arrow key up or down held in the bag */
static int again(int *held, float *t, int dir, float dt)           /* a direction held down: one step at once, then more and more of them */
{
    if (dir != *held) { *held = dir; *t = 0; return dir; }
    if (!dir) return 0;
    float a = *t, b = *t += dt;
    #define STEPS(x) (int)((x) < .32f ? 0 : (x) < 1.1f ? 1 + ((x) - .32f) * 10 : 8.8f + ((x) - 1.1f) * 28)
    return STEPS(b) > STEPS(a) ? dir : 0;
    #undef STEPS
}
static void cmd_next(int dir) { for (int k = 0; k < 5; k++) { s_cmd.to += dir; if (s_cmd.to > 3) s_cmd.to = -1; if (s_cmd.to < -1) s_cmd.to = 3; if (s_cmd.to < 0 || commandable(s_cmd.to)) return; } s_cmd.to = -1; }
static int cmd_sel(void) { return hypotf(s_cmd.x, s_cmd.y) < .45f ? -1 : (int)floorf(atan2f(s_cmd.x, -s_cmd.y) / .78539816f + 8.5f) & 7; }
static bool cmd_hold(void) { if (s_cmd.to >= 0) return W.ch[s_cmd.to].holdfire; for (int i = 0; i < 4; i++) if (commandable(i) && W.ch[i].holdfire) return true; return false; }
static void cmd_point(void)                         /* quick key: there, that one, fetch that */
{
    int cell, foe, what;
    if (s_cmd.to >= 0 && !commandable(s_cmd.to)) s_cmd.to = -1;
    if ((what = order_aim(&W, boss(), &cell, &foe)) >= 0) give(boss(), s_cmd.to, what, cell, foe);
}
static void cmd_release(void);
static void cmd_rally(void) { s_cmd.to = -1; give(boss(), -1, O_GATHER, 0, -1); }           /* quick key: everybody to me */
static void cmd_step1(float dt)
{
    if (s_by == 1 && s_padgone) { s_padgone = false; s_cmd.pad = false; }
    if (!guest() && slot_of(s_by) < 0) s_cmd.pad = false;
    if (!s_cmd.key && !s_cmd.pad) { s_cmd.on = false; return; }
    if ((s_cmd.t += dt) > .22f && !s_cmd.on) { s_cmd.on = true; s_cmd.x = s_cmd.y = 0; s_cmd.ready = s_cmd.seen = false; if (s_cmd.to >= 0 && !commandable(s_cmd.to)) s_cmd.to = -1; }
    if (s_cmd.on) { s_cmd.aim = order_aim(&W, boss(), &s_cmd.cell, &s_cmd.foe); if (s_cmd.aim == O_GOTO || s_cmd.aim == O_PICK) order_mark(&W, s_cmd.cell, dt); }
}
/* what the fingers of player one do, as the input of the figure */
static int fingers(int dw, int dh, Input *q, bool *pause, float *info, float dt)
{
    static float wait, burst; static bool team;
    static int steps;
    Char *c = &W.ch[W.active];
    RectF oth[4]; memset(oth, 0, sizeof oth);
    for (int i = 0; i < 4; i++) if (i != W.active && !player_of(i) && !W.ch[i].dead) oth[i] = s_cur[i];
    Touch T;
    touch_layout(dw, dh, c->win, block_front(&W, c) >= 0 && c->pullt <= 0, item_eatable(c->bag[c->bagpos].id), oth);
    touch_own(s_mode == 0 ? &s_cur[W.active] : NULL);
    touch_frame(&T, dt);
    #define TB(n) ((T.hit >> TB_##n & 1) != 0)
    q->mx += T.mx; q->my += T.my; q->run |= T.run; q->lookx += T.yaw; q->looky += T.pitch;
    if (T.tap) wait = .9f;                          /* the slowest gun takes .8 */
    if (wait > 0 && c->win == WIN_VIEW) {           /* the gun may still be busy with the last round */
        wait -= dt;
        if (c->cool <= 0 && c->reload <= 0) { const uint8_t *t = item(c->hand.id); const int dur = t && item_isgun(c->hand.id) ? (int8_t)t[265] : 1; wait = 0; burst = dur >= 3 ? fminf(.35f, dur * .08f) : .0001f; }
    }
    if (T.fire) { burst = 0; q->fire = true; }
    else if (burst > 0) { burst -= dt; q->fire = true; }
    if (TB(PAUSE)) *pause = true;
    if (TB(BAG)) q->win = 10 + WIN_STORE;
    if (TB(MAP)) q->win = 10 + WIN_MAP;
    if (TB(TAB)) q->win = 1;
    if (TB(CLOSE)) q->win = -1;
    if (TB(USE)) q->use = true;
    if (T.held >> TB_USE & 1) q->jump = true;
    if (TB(PULL)) q->reload = true;
    if (TB(LOAD)) q->load = true;
    if (TB(GUN)) q->gun = 1;
    if (TB(LAMP)) c->lamp = !c->lamp;
    if (TB(VIEW)) { nextview(); *info = 3; }
    if (TB(GO)) { s_cmd.to = -1; cmd_point(); }
    if (TB(RALLY)) cmd_rally();
    if (TB(TEAM) && !s_cmd.key) { team = s_cmd.key = true; s_cmd.t = 0; }
    if (team && s_cmd.on && (T.held >> TB_TEAM & 1)) { s_cmd.x = T.wx; s_cmd.y = T.wy; }
    if (team && !(T.held >> TB_TEAM & 1)) { if (s_cmd.key) cmd_release(); team = false; }
    if (TB(TAKE)) q->bagx = 1;
    if (TB(EAT)) q->fire = true;
    if (TB(DROP)) q->drop = true;
    if (TB(INFO)) q->info = true;
    if (c->win != WIN_STORE) steps = 0; else { steps += T.scroll; if (steps) { q->bagy = steps > 0 ? 1 : -1; steps -= q->bagy; } }
    if (c->win == WIN_MAP) win_mapmove(&W, W.active, -T.panx, -T.pany, T.zoom, TB(UP) - TB(DOWN), TB(HOME));
    #undef TB
    return c->win == WIN_VIEW ? T.pick : -1;
}
static void cmd_step(float dt) { for (s_by = 4; s_by > 1; s_by--) cmd_step1(dt); cmd_step1(dt); }
static void cmd_release(void)
{
    static const int WHAT[8] = { O_GOTO, O_ATTACK, O_FIRE, O_HEAL, O_HOLD, O_GATHER, O_FOLLOW, O_LOOT };
    int k = cmd_sel();
    if (!s_cmd.on) togglefollow();
    else if (k == 0) { if (s_cmd.aim >= 0) give(boss(), s_cmd.to, s_cmd.aim, s_cmd.cell, s_cmd.foe); }
    else if (k > 0) give(boss(), s_cmd.to, WHAT[k], k == 2 ? !cmd_hold() : 0, -1);
    s_cmd.on = s_cmd.key = s_cmd.pad = false; s_cmd.t = 0;
}

static void label(int slot, const char *t, int col, float cx, float y, int s, int w, int h)
{
    Panel p;
    int tw = win_width(t) + 12;
    const char *l[1] = { t };
    while (s > 1 && tw * s > w) s--;
    win_lines(l, 1, NULL, tw, col, false, &p);
    gfx_panel(slot, &p, floorf(cx - p.w * s / 2.f), floorf(y), s, w, h);
}

/* point, small or larger cross, in three colours; the dark rim keeps it visible in front of anything */
static int s_cross = 1, s_crosscol;
static void crosshair(float cx, float cy, float u, float gap)
{
    static const uint32_t COL[3] = { 0xFFFFFFF0u, 0x3CFF4CFFu, 0xFF3828FFu };
    const uint32_t c = COL[s_crosscol]; const float e = fmaxf(1, floorf(u / 2));
    for (int pass = 0; pass < 2; pass++) {
        const float o = pass ? 0 : e; const uint32_t k = pass ? c : 0x000000A0u;
        if (s_cross == 0) { const float a = fmaxf(3, u * 1.5f); gfx_rect(floorf(cx - a / 2) - o, floorf(cy - a / 2) - o, a + 2 * o, a + 2 * o, k); continue; }
        const float thick = s_cross == 2 ? fmaxf(2, floorf(u * 1.5f)) : fmaxf(1, u), len = (s_cross == 2 ? 6 : 3) * u, g = gap + (s_cross == 2 ? u : 0), t = floorf(thick / 2);
        gfx_rect(cx + g - o, cy - t - o, len + 2 * o, thick + 2 * o, k); gfx_rect(cx - t + thick - t - g - len - o, cy - t - o, len + 2 * o, thick + 2 * o, k);
        gfx_rect(cx - t - o, cy + g - o, thick + 2 * o, len + 2 * o, k); gfx_rect(cx - t - o, cy - t + thick - t - g - len - o, thick + 2 * o, len + 2 * o, k);
    }
}
/* what somebody says: in as many lines as it needs, so that the letters stay large enough; y = lower edge */
static void speech(int slot, const char *t, int col, float cx, float y, int s, int room, int w, int h)
{
    char b[4][168]; const char *l[4]; int n, most = 0;
    for (;; s--) {
        const int wide = room / s - 12;
        const char *p = t;
        for (n = 0, most = 0; n < 4 && *p; n++) {
            int at = 0, good = 0;
            while (*p == ' ') p++;
            while (p[at] && at < 160) {                             /* word by word */
                int e = at + 1; while (p[e] && p[e] != ' ' && e < 160) e++;
                memcpy(b[n], p, e); b[n][e] = 0;
                if (win_width(b[n]) > wide && good) break;
                good = at = e;
            }
            memcpy(b[n], p, good); b[n][good] = 0; l[n] = b[n]; p += good; most = imax(most, win_width(b[n]));
        }
        while (*p == ' ') p++;
        if ((!*p && most <= wide) || s <= 1) break;
    }
    Panel p;
    win_lines(l, n, NULL, most + 12, col, false, &p);
    gfx_panel(slot, &p, floorf(cx - p.w * s / 2.f), floorf(y - p.h * s), s, w, h);
}
static void tag(int slot, const char *t, float cx, float y, int s, int w, int h)        /* letters without a box */
{
    Panel p; const char *l[1] = { t };
    win_lines(l, 1, NULL, win_width(t) + 2, 1, false, &p);
    for (int i = 0; i < p.w * p.h; i++) if (p.rgba[i * 4 + 3] != 255) p.rgba[i * 4 + 3] = 0;
    gfx_panel(slot, &p, floorf(cx - p.w * s / 2.f), floorf(y - 2 * s), s, w, h);
}
static void draw(int w, int h, int mode, int pixel, float dt, bool help, float info, float fps)
{
    RectF tg[4];
    ViewReq v[4];
    int ord[4] = { 0, 1, 2, 3 }, sc[4], cw[4], ch[4];
    float px[4], py[4];
    if (mode == 3 && mates()) mode = 2;             /* somebody else in front of this screen needs a view too */
    layout(mode, W.active, w, h, tg);
    float k = s_curok ? 1 - expf(-dt * 13) : 1;
    s_curok = true;
    for (int i = 0; i < 4; i++) {
        float *a = &s_cur[i].x, *b = &tg[i].x;
        for (int q = 0; q < 4; q++) { a[q] += (b[q] - a[q]) * k; if (fabsf(a[q] - b[q]) < 1) a[q] = b[q]; }
    }
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) if (s_cur[ord[j]].w * s_cur[ord[j]].h > s_cur[ord[i]].w * s_cur[ord[i]].h) { int t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
    int S = unit(w, h), seen = 4; while (seen > 1 && s_cur[ord[seen - 1]].y + s_cur[ord[seen - 1]].h <= 0) seen--;          /* views that have left the screen are not drawn */
    for (int i = 0; i < 4; i++) {
        int c = ord[i];
        RectF r = s_cur[c];
        bool fullv = mode >= 2 && c == W.active, big = r.h > h * .6f, map = W.ch[c].win == WIN_MAP;
        float rw = r.w;
        int s = imax(1, imin(S, imin((int)(r.w + .5f) / 160, (int)(r.h + .5f) / 103)));
        v[i] = (ViewReq){ c, r, 1 };
        float top = 0;
        if (fullv && W.ch[c].win != WIN_VIEW) { for (int q = 0; q < 4; q++) if (q != c) top = fmaxf(top, tg[q].y + tg[q].h); s = map ? imax(1, S - 1) : imax(1, imin((int)(r.w * .62f) / 160, (int)(r.h - top) / 112)); v[i].dim = .38f; if (map) rw *= .92f; }        /* open window below the three views */
        else if (W.ch[c].win != WIN_VIEW) { if (big && !map) s = imax(1, imin((int)(r.w * (mode >= 2 ? .58f : .95f)) / 160, (int)(r.h * .8f) / 103)); v[i].dim = .38f; }
        else if (fullv) s = imax(1, S - 1);
        cw[i] = (int)(rw + .5f) / s; ch[i] = (int)(r.h - top + .5f) / s; sc[i] = s;
        px[i] = floorf(r.x + (r.w - cw[i] * s) / 2); py[i] = floorf(r.y + top + (r.h - top - ch[i] * s) / 2);
        if (W.ch[c].win == WIN_VIEW && !fullv) v[i].r = (RectF){ px[i] + 2 * s, py[i] + 14 * s, (cw[i] - 11) * s, (ch[i] - 19) * s };
    }
    if (g_near > 0) { v[0] = (ViewReq){ W.active, { 0, 0, w, h }, 1 }; gfx_frame(&W, v, 1, w, h, pixel); return; }          /* picture test: the bare view */
    gfx_frame(&W, v, seen, w, h, pixel);

    for (int i = 0; i < seen; i++) {
        Panel p;
        int c = ord[i];
        int pl = player_of(c);
        bool act = pl > 0;
        win_compose(&W, c, cw[i], ch[i], mode >= 2 && c == W.active, act, mine(pl) && s_fingers ? "AKTION:  AUFNEHMEN" : !mine(pl) || s_pad ? "A  AUFNEHMEN" : "E  AUFNEHMEN", &p);
        gfx_panel(i, &p, px[i], py[i], sc[i], w, h);
        if (W.ch[c].win == WIN_MAP && !W.ch[c].dead && cw[i] > 90 && ch[i] > 60) {            /* the map fills its window, in finer pixels */
            const int iw = (cw[i] - MAPX - MAPR) * sc[i], ih = (ch[i] - MAPY - MAPB) * sc[i], pls[4] = { player_of(0), player_of(1), player_of(2), player_of(3) };
            int u = sc[i] > 2 ? 2 : 1;
            while (iw / u > PANELW || ih / u > PANELH) u++;
            win_map(&W, c, iw / u, ih / u, u, dt, pls, mine(pl) && s_fingers ? "EIN FINGER: SCHIEBEN   ZWEI FINGER: ZOOM" : !mine(pl) || s_pad ? "LINKER STICK: SCHIEBEN   LT, RT: ZOOM   KREUZ: EBENE   A: ZUR FIGUR" : "MAUS ZIEHEN: SCHIEBEN   RAD: ZOOM   PFEILE: EBENE   RECHTE TASTE: ZUR FIGUR", &p);
            gfx_panel(9 + i, &p, px[i] + MAPX * sc[i], py[i] + MAPY * sc[i], u, w, h);
        }
        if (act && (mode < 2 || c != W.active)) frame(s_cur[c], imax(2, S / 2), PCOL[pl]); else if (mode >= 2 && !act) frame(s_cur[c], imax(1, S / 3), 0x201C18FF);
        if (act && W.ch[c].win == WIN_VIEW) {
            RectF m = v[i].r;
            float u = imax(1, sc[i] / 2), cx = floorf(m.x + m.w / 2), cy = floorf(m.y + m.h / 2), rc = floorf(W.ch[c].recoil * 4 + 3) * u;
            crosshair(cx, cy, u, rc);
        }
        gfx_ui_flush(w, h);
    }
    RectF m = s_cur[W.active];
    for (s_by = 4; s_by; s_by--) if (s_cmd.on) {
        Panel p;
        const RectF m = s_cur[boss()];
        int z = imax(1, imin(S, imin((int)(m.w * .9f) / 200, (int)(m.h * .7f) / 108)));
        win_wheel(cmd_sel(), s_cmd.to < 0 ? "TEAM" : W.ch[s_cmd.to].name, s_cmd.aim == O_ATTACK ? "DAS DA ANGREIFEN" : s_cmd.aim == O_PICK ? "DAS DA HOLEN" : "DORTHIN", cmd_hold(), s_pad, &p);
        gfx_panel(7, &p, floorf(m.x + (m.w - p.w * z) / 2), floorf(m.y + (m.h - p.h * z) * .56f), z, w, h);
    }
    s_by = 1;
    if (others()) for (int c = 0; c < 4; c++) {     /* with several players: who is who, always in sight */
        const int pl = player_of(c);
        if (!pl || W.ch[c].win != WIN_VIEW || s_cur[c].y + s_cur[c].h <= 0) continue;
        char t[4]; snprintf(t, sizeof t, "P%d", pl);
        const RectF q = s_cur[c]; const int z = imax(1, imin(S, (int)(q.w / 160)));
        const float bx = q.x + 4 * z, by = q.y + 32 * z;
        gfx_rect(bx - z, by - z, 20 * z, 12 * z, 0x000000FF); gfx_rect(bx, by, 18 * z, 10 * z, PCOL[pl]); gfx_ui_flush(w, h);
        tag(13, t, bx + 9 * z, by + 2 * z, z, w, h);
    }
    if (W.goal && W.timeleft > 0) { char t[24]; snprintf(t, sizeof t, tr("ZEIT %d:%02d"), (int)W.timeleft / 60, (int)W.timeleft % 60); label(8, t, W.timeleft < 60 && fmodf(W.time, 1) < .5f ? 9 : 13, w / 2.f, 2 * S, imax(1, S - 1), w, h); }
    if (guest() && s_hoststate == ST_PAUSE && front_screen() == F_NONE) label(15, "DER GASTGEBER MACHT PAUSE", 13, w / 2.f, h * .4f, S, w, h);
    if (W.msgt > 0) speech(4, W.msg, 13, m.x + m.w / 2, m.y + m.h * .88f, imax(1, S - 1), (int)(m.w * .9f), w, h);
    if (info > 0 && !W.goal) {                      /* only on the testing ground */
        char t[160];
        snprintf(t, sizeof t, tr("KARTE %02d   %s   EFFEKTE %s   PIXEL %d   %.0f BILDER/S   %s HILFE"), W.L.num, tr(MODE[mode]), tr(W.fx ? "AN" : "AUS"), pixel, fps, s_pad ? "START:" : s_fingers ? "PAUSE:" : "F1");
        label(5, t, 2, w / 2.f, h - 12 * imax(1, S / 2), imax(1, S / 2), w, h);
    }
    if (s_fingers && !help && front_screen() == F_NONE) { gfx_ui_flush(w, h); touch_draw(); gfx_ui_flush(w, h); }
    if (help) {
        Panel p;
        int n = s_fingers ? sizeof HELPF / sizeof *HELPF : sizeof HELP / sizeof *HELP, s = imax(1, imin(w / 382, h / (n * 8 + 12)));
        win_lines(s_fingers ? HELPF : HELP, n, HELPCOL, HELPW, 1, true, &p);
        gfx_panel(6, &p, floorf((w - p.w * s) / 2.f), floorf((h - p.h * s) / 2.f), s, w, h);
    }
    gfx_ui_flush(w, h);
}

static bool loadmap(int num)
{
    if (!world_load(&W, num)) return false;
    for (int i = 0; i < GUESTS; i++) { s_begun[i] = false; sync_end(i); }
    gfx_level(&W);
    return true;
}
static void remarks(float dt)                       /* what they say by themselves: wounds, somebody in the way */
{
    static float quiet;
    quiet -= dt;
    talk_next(&W);
    for (int i = 0; i < 4; i++) {
        Char *c = &W.ch[i]; int l = c->fitness / 6000;
        c->saidt -= dt;
        if (!c->dead && l < c->hlevel && l < 4 && !c->underwater && c->saidt <= 0) { talk(&W, 5 + i * 4 + l, i); c->saidt = 6; }
        c->hlevel = l;
        if (i != W.active && !c->dead && quiet <= 0 && hypotf(W.ch[W.active].vx, W.ch[W.active].vy) > 1.5f && hypotf(c->x - W.ch[W.active].x, c->y - W.ch[W.active].y) < .3f && fabsf(c->z - W.ch[W.active].z) < .5f) { talk(&W, W.active, W.active); quiet = 30; }
    }
}
/* start, restart or go on with a mission of the game */
static void seat(bool loaded)                       /* every player gets a character of his or her own */
{
    const int was = mates();
    int free_ = 2;
    if (g_own[W.active] > 1 || W.ch[W.active].dead) for (int c = 0; c < 4; c++) if (!W.ch[c].dead && g_own[c] <= 1) { W.active = c; W.ntrail = 0; break; }
    for (int i = 0; i < 4; i++) {
        Pad *P = &s_pads[i];
        const int had = P->ch;
        P->ch = -1; P->still = P->combo = P->back = false;
        if (!P->c || i == s_p1) continue;
        P->wait = true;
        if (loaded && P->num < 2) { while (free_ <= 4) { bool taken = false; for (int k = 0; k < 4; k++) taken |= k != i && s_pads[k].c && k != s_p1 && s_pads[k].num == free_; if (!taken) break; free_++; } if (free_ <= g_players) P->num = free_++; }
        if (P->num < 2) continue;
        bool free = had >= 0 && had != W.active && !W.ch[had].dead && (!g_own[had] || g_own[had] == P->num);          /* everybody keeps the figure of the last map, also those who only joined during it */
        for (int k = 0; k < i; k++) free &= !(s_pads[k].c && k != s_p1 && s_pads[k].ch == had);
        if (free) P->ch = had;
        for (int c = 0; c < 4 && P->ch < 0; c++) if (c != W.active && g_own[c] == P->num && !W.ch[c].dead) P->ch = c;
        if (P->ch >= 0) { P->wait = false; W.ch[P->ch].cool = 0; }
    }
    leads(); order_reset();
    for (int c = 0; c < 4; c++) W.ch[c].trail = 0;
    if (mates() && !was) joined(0); else if (!mates()) joined(1);
}
static bool play(bool fresh)
{
    int act = 0;
    if (g_game.kind != G_TEST && fresh) { const bool alone = !others(); if (!loadmap(g_game.dest)) return false; if (alone) W.active = 0; front_begin(&W); gfx_level(&W); }
    else if (!fresh) { if (!loadmap(front_savedmap(&act)) || !front_load(&W, -1)) return false; gfx_level(&W); }
    for (int i = 0; i < 4; i++) W.ch[i].hlevel = W.ch[i].fitness / 6000;
    seat(!fresh);
    return true;
}
static float stick(int v) { float f = v / 32767.f, a = fabsf(f); if (a < .16f) return 0; a = (a - .16f) / .84f; return f < 0 ? -a : a; }

static const char *const MONMODE[3] = { "WIE IM ORIGINAL", "LEICHT, EIN VIERTEL SCHADEN", "FRIEDLICH" };
static void monmode(void) { W.monmode = (W.monmode + 1) % 3; note("MONSTER: %s", MONMODE[W.monmode], 0); }
static void deaths(float dt)                        /* whoever falls goes on with a character that is still free */
{
    int alive = 0;
    for (int i = 0; i < 4; i++) alive += !W.ch[i].dead;
    if (W.goal && ((!alive && W.nexit) || (W.goal == 2 && W.nexit))) { if ((W.overt += dt) > 2.2f) { W.overt = 0; front_end(&W, true); } return; }       /* everybody out, or the first one in a race */
    if (W.goal && alive && W.timeleft > 0 && (W.timeleft -= dt) <= 0) { W.timeleft = -1; front_end(&W, false); return; }
    if (!alive) {
        if (W.goal) { if ((W.overt += dt) > 4) { W.overt = 0; front_end(&W, false); } return; }
        if ((W.overt += dt) > 7) loadmap(W.L.num);
        return;
    }
    if (W.ch[W.active].exited) {                    /* player one is out: the others come after on their own; whoever cannot is taken over */
        static float wait;
        int stuck = -1, go = 0;
        for (int i = 0; i < 4; i++) {
            Char *c = &W.ch[i];
            if (c->dead || s_hum[i] || g_leads[i] >= 0) continue;
            if (c->leaving == 0) { int ex = -1; for (int k = 0; k < CELLS; k++) if (blk(W.L.c[k]) == B_EXIT && (ex < 0 || abs(k - W.ch[W.active].lastcell) < abs(ex - W.ch[W.active].lastcell))) ex = k; c->leaving = 1; if (ex >= 0) order_set(&W, i, O_GOTO, ex, -1); }
            if (c->order == O_GOTO || c->order == O_ATTACK) go++; else if (stuck < 0) stuck = i;
        }
        if (W.ch[W.active].deadt < .1f) { wait = 0; if (go) say(&W, "DIE ANDEREN KOMMEN NACH"); }
        if (!go && stuck >= 0 && (wait += dt) > 1) { lead(stuck); wait = 0; }
    }
    else if (W.ch[W.active].dead && W.ch[W.active].deadt > 1.6f) lead(freechar(1, W.active, 1));
    for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && s_pads[i].ch >= 0 && W.ch[s_pads[i].ch].dead && W.ch[s_pads[i].ch].deadt > 1.6f) {
        int n = freechar(s_pads[i].num, s_pads[i].ch, 1);
        if (n >= 0) { s_pads[i].ch = n; W.ch[n].cool = 0; }
    }
}

/* ---------------------------------------------------------------- playing over the network */
static void change(int i, int v)                    /* a further player takes another free figure: v = -1 or 1, or 10 + figure */
{
    Pad *P = &s_pads[i]; const int o = P->ch;
    int n = v >= 10 ? v - 10 : freechar(P->num, o, v < 0 ? -1 : 1);
    if (n < 0 || n > 3 || n == o || player_of(n) || W.ch[n].dead || !may(P->num, n)) return;
    W.ch[o].win = WIN_VIEW; P->ch = n; W.ch[n].cool = 0;
    if (g_own[o] == P->num && !W.ch[o].dead) { leads(); order_changed(&W, o, n); } else toteam(o);
}
static void host_listen(bool playing)               /* what has arrived from the guests; gives seats and starts the mission for new ones */
{
    int g, type; const uint8_t *d; size_t n; static double said;
    if (net_mode() != NET_HOST) { for (int k = 0; k < GUESTS; k++) if (s_farpad[k] >= 0) { leave(s_farpad[k], true); s_farpad[k] = -1; s_begun[k] = false; sync_end(k); } return; }
    const double t0 = net_clock(); while (net_clock() - t0 < .008 && net_next(&g, &type, &d, &n)) {                  /* the rest with the next picture, so nobody can hold the game up */
        int i = s_farpad[g];
        if (type == M_JOINED) {
            for (i = 0; i < 4 && s_pads[i].c; i++) {}
            s_farpad[g] = i < 4 ? i : -1; s_begun[g] = false;
            if (i < 4) { memset(&s_pads[i], 0, sizeof s_pads[i]); s_pads[i].c = (SDL_GameController *)&s_far[i]; s_pads[i].ch = -1; s_pads[i].wait = true; if (playing) say(&W, "EIN MITSPIELER IST DAZUGEKOMMEN"); else front_hint("Verbunden"); }
        } else if (type == M_LEFT) { if (i >= 0) leave(i, true); s_farpad[g] = -1; s_begun[g] = false; sync_end(g); }
        else if (type == M_NAV && n == sizeof(FarNav)) { FarNav v; memcpy(&v, d, n); if (v.dx) s_farnav[g].dx = (int8_t)(v.dx > 5 ? 5 : v.dx < -5 ? -5 : v.dx); s_farnav[g].ok |= v.ok != 0; s_farnav[g].back |= v.back != 0; if (v.pick >= 1 && v.pick <= 4) s_farnav[g].pick = v.pick; }
        else if (i < 0 || !playing || s_pads[i].ch < 0) continue;
        else if (type == M_INPUT && n == sizeof(Keys)) { Keys k; memcpy(&k, d, n); sync_keys(g, &k); }
        else if (type == M_SWITCH && n == 1) change(i, (int8_t)d[0]);
        else if (type == M_ORDER && n == sizeof(Order)) {
            Order o; memcpy(&o, d, n);
            if (o.to >= -1 && o.to < 4 && o.what >= 0 && o.what <= O_LOOT && o.what != ORDERS && o.cell >= 0 && o.cell < CELLS && o.foe >= -1 && o.foe < MAXMON) order_give(&W, s_pads[i].ch, o.to, o.what, o.cell, o.foe);
        }
    }
    for (g = 0; g < GUESTS && playing; g++) if (s_farpad[g] >= 0) {
        const int i = s_farpad[g]; bool room = false;
        for (int c = 0; c < 4; c++) room |= !W.ch[c].dead && !player_of(c);
        if (s_pads[i].ch < 0 && room) join(i);
        if (!s_begun[g]) {
            Start t = { .map = W.L.num, .goal = W.goal, .kind = g_game.kind, .limit = W.L.limit }; memcpy(t.team, g_team, sizeof t.team);
            if (W.L.num == GEN_MAP) { gen_encode(&g_genset, t.code); t.sum = g_geninfo.sum; }
            if (net_send(g, M_START, &t, sizeof t)) { sync_begin(g); s_begun[g] = true; }
        }
    }
    for (g = 0; g < GUESTS && !playing; g++) if (s_farpad[g] >= 0 && s_pads[s_farpad[g]].num < 2) { const int q = front_seat(); if (q > 1) { s_pads[s_farpad[g]].num = q; s_pads[s_farpad[g]].wait = true; } }       /* signing on: the next free place, as for a controller */
    int here = 1, left = 0; for (g = 0; g < 4; g++) { here += g != s_p1 && s_pads[g].c && (isfar(g) || (playing ? s_pads[g].ch >= 0 : s_pads[g].num >= 2)); left += !s_pads[g].c; }         /* a controller that only lies there is no player */
    net_full(!left || here >= front_expected());                                         /* everybody has come: the code is closed until somebody leaves */
    for (g = 1; g < 5; g++) g_away[g] = false;
    for (g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0 && s_pads[s_farpad[g]].num >= 2) g_away[s_pads[s_farpad[g]].num] = true;
    static double shown;
    if (!playing && front_shared() && net_clock() - shown > .03) { uint8_t m[MIRROR]; shown = net_clock(); for (g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0 && net_waiting(g) < 20000) net_send(g, M_FRONT, m, front_state(m, s_pads[s_farpad[g]].num >= 2 ? s_pads[s_farpad[g]].num : 0)); }
    if (net_clock() - said > .2 && (playing || !front_shared())) { const uint8_t st = playing ? ST_PLAY : front_behind() ? ST_PAUSE : ST_ELSE; said = net_clock(); for (g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0) net_send(g, M_STATE, &st, 1); }
}
static void host_inputs(Input in[4], bool hum[4])
{
    for (int g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0 && s_pads[s_farpad[g]].ch >= 0) { const int c = s_pads[s_farpad[g]].ch; bool lamp; sync_input(g, c, &W.ch[c], &in[c], &lamp); hum[c] = true; if (lamp) W.ch[c].lamp = !W.ch[c].lamp; }
}
static void host_tell(bool last_)                   /* last_: the mission is over, the results need its final state */
{
    static double last; uint8_t who[4];
    if (net_mode() != NET_HOST) return;
    sync_collect(&W);
    if (net_clock() - last < .0145 && !last_) return;         /* sixty times a second at most */
    last = net_clock();
    for (int c = 0; c < 4; c++) who[c] = (uint8_t)player_of(c);
    for (int g = 0; g < GUESTS; g++) if (s_begun[g] && sync_send(&W, g, who, s_pads[s_farpad[g]].ch, g_leads) && s_nettest) { const uint32_t h = sync_sum(&W); net_send(g, M_SUM, &h, 4); }
}
static void guest_over(void) { s_mirrored = false; g_me = 1; g_players = 1; memset(g_own, 0, sizeof g_own); memset(g_away, 0, sizeof g_away); memset(&g_game, 0, sizeof g_game); g_game.kind = G_TEST; memcpy(g_game.team, g_team, sizeof g_game.team); }          /* nothing of the game of the host stays, so it can never be saved here */
static bool guest_listen(void)                      /* false = the mission could not be loaded */
{
    int g, type; const uint8_t *d; size_t n; bool ok = true; static bool begun;                  /* begun: this connection has started a mission */
    const double t0 = net_clock(); while (guest() && net_clock() - t0 < .01 && net_next(&g, &type, &d, &n)) {
        if (type == M_JOINED) { begun = false; sync_reset(); s_hoststate = ST_ELSE; guest_over(); front_open(F_NETWAIT); }
        else if (type == M_LEFT) { snd_quiet(); guest_over(); if (front_screen() != F_CODE) front_open(F_NET); }
        else if (type == M_FRONT) {
            s_hoststate = ST_ELSE; if (front_screen() != F_NONE && front_screen() != F_NETWAIT && !s_mirrored) continue;       /* a menu of one's own is open */
            if (front_screen() == F_NONE) { sync_show(&W, 0); snd_quiet(); }
            s_mirrored = front_mirror(d, n); if (!s_mirrored) { guest_over(); front_open(F_NETWAIT); }
        }
        else if (type == M_STATE && n == 1) { s_hoststate = d[0]; if (d[0] == ST_ELSE ? front_screen() == F_NONE || s_mirrored : s_mirrored) { const bool back = d[0] != ST_ELSE && g_seen.on; guest_over(); snd_quiet(); front_open(back ? F_NONE : F_NETWAIT); } }
        else if (type == M_FRAME) { if (!begun) continue; if (!sync_take(d, n)) { net_close(); snd_quiet(); guest_over(); front_open(F_NET); front_hint("Verbindung verloren"); } }
        else if (type == M_SUM && n == 4 && s_nettest) { uint32_t h; memcpy(&h, d, 4); if (h == sync_basesum(&W)) s_same++; else s_differ++; }
        else if (type == M_START && n == sizeof(Start)) {
            Start t; memcpy(&t, d, n); bool fits = false; const int *l; for (int i = data_maps(&l); i--;) fits |= l[i] == t.map;       /* only missions there are */
            if (t.map == GEN_MAP) {                     /* a built map: from its code, and it has to come out the same */
                GenSet gs; t.code[GEN_CODE - 1] = 0;
                fits = gen_decode(t.code, &gs) && gen_build(&gs);
                if (fits && g_geninfo.sum != t.sum) { net_close(); guest_over(); front_open(F_NET); front_hint("Die gebaute Karte ist nicht dieselbe wie bei Spieler 1"); return false; }
            }
            for (int i = 0; i < 4; i++) fits &= t.team[i] >= 0 && t.team[i] < 12;
            if (!fits) continue;
            const int scr = front_screen(); const bool own_ = scr != F_NONE && scr != F_NETWAIT && !s_mirrored;           /* a menu of one's own stays open */
            memcpy(g_team, t.team, sizeof g_team); guest_over();
            sync_reset(); ok = loadmap(t.map); W.npart = 0; s_hoststate = ST_PLAY; if (!own_) front_open(F_NONE); snd_quiet();
            if (!ok) { net_close(); guest_over(); front_open(F_NET); return false; }        /* never go on alone in the world of the host */
            begun = true;
        }
    }
    if (guest() && !net_up() && front_screen() == F_NONE) front_open(F_NET);
    return ok;
}
static void guest_step(const Input *in, float dt)   /* in place of world_step() */
{
    static Keys k = { .me = -1 }; static double last; const Keys q = sync_press(&W, in); const uint16_t was = k.keys; const Keys o = k;
    k = q; k.keys |= was; if (!k.gun) k.gun = o.gun; if (!k.win) k.win = o.win; if (!k.bagy) k.bagy = o.bagy; if (!k.bagx) k.bagx = o.bagx;
    if (net_clock() - last >= .0145 && g_seen.you >= 0) { last = net_clock(); net_send(0, M_INPUT, &k, sizeof k); memset(&k, 0, sizeof k); k.me = -1; }
    sync_show(&W, dt);
    memcpy(g_leads, g_seen.leads, sizeof g_seen.leads);
    const int first = slot_of(1);
    for (int i = 0; i < 4; i++) { s_hum[i] = g_seen.who[i] != 0; if (g_leads[i] < 0 && i != first) g_leads[i] = first; }          /* nobody special: follows the host, not the one at this screen */
}

/* ---------------------------------------------------------------- self test with a virtual controller */
typedef struct { SDL_Joystick *j, *more[3]; int id[3], f, fail, len, keys, stage, t; float x, y, yaw, px[4], py[4]; int was[10], ammo; bool coop, orders, gear, game, taps, wins, duo, fing, wild, net; } Auto;
static void axis(Auto *a, int n, int v) { SDL_JoystickSetVirtualAxis(a->j, n, v); }
static void check(Auto *a, const char *n, bool ok) { printf("%-26s %s\n", n, ok ? "ok" : "OHNE WIRKUNG"); a->fail += !ok; }
static void hold(Auto *a, int b, bool on) { SDL_JoystickSetVirtualButton(a->j, b, on); }
static SDL_Joystick *plug(void)
{
    int id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    SDL_Joystick *j = id >= 0 ? SDL_JoystickOpen(id) : NULL;
    if (j) { SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768); SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); }
    return j;
}
static void unplug(SDL_Joystick *j) { SDL_JoystickID id = SDL_JoystickInstanceID(j); SDL_JoystickClose(j); for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_JoystickGetDeviceInstanceID(i) == id) { SDL_JoystickDetachVirtual(i); return; } }
static int charof(int num) { for (int c = 0; c < 4; c++) if (player_of(c) == num) return c; return -1; }
static float turned(Auto *a, int c, float was) { (void)a; return fabsf(remainderf(W.ch[c].yaw - was, 6.2831853f)); }
/* players two to four plug in while the game is running, move on their own, player one changes characters, somebody leaves and comes back */
static bool cooptest(Auto *a)
{
    static int c2, c3, c4; static float y2, y3; static int mode0;
    int t = a->f++;
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    if (t == 5) { mode0 = s_mode = 2; check(a, "Spieler 1 allein", s_p1 >= 0 && others() == 0); }
    if (t == 10) a->more[0] = plug();
    if (t == 20) { c2 = charof(2); check(a, "Controller 2 steigt ein", c2 >= 0 && c2 != W.active && s_hum[c2]); check(a, "vier gleiche Ansichten", s_mode == 0); check(a, "kein Fenster springt auf", !W.ch[c2].win && !W.ch[W.active].win); y2 = W.ch[c2].yaw; SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_RIGHTX, 30000); a->yaw = W.ch[W.active].yaw; }
    if (t == 50) { check(a, "Spieler 2 dreht nur sich", turned(a, c2, y2) > .5f && turned(a, W.active, a->yaw) < .01f); SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_RIGHTX, 0); }
    if (t == 52) { a->more[1] = plug(); }
    if (t == 60) { c3 = charof(3); check(a, "Controller 3 steigt ein", c3 >= 0 && c3 != c2 && c3 != W.active); a->was[0] = W.active; hold(a, B(RIGHTSHOULDER), true); }
    if (t == 64) hold(a, B(RIGHTSHOULDER), false);
    if (t == 70) { check(a, "RB von 1 nimmt die freie Figur", W.active != a->was[0] && W.active != c2 && W.active != c3); check(a, "2 und 3 behalten ihre", charof(2) == c2 && charof(3) == c3); a->more[2] = plug(); }
    if (t == 80) { c4 = charof(4); check(a, "Controller 4 steigt ein", c4 >= 0); a->was[0] = W.active; hold(a, B(RIGHTSHOULDER), true); }
    if (t == 84) hold(a, B(RIGHTSHOULDER), false);
    if (t == 90) { check(a, "zu viert kein Wechsel", W.active == a->was[0] && charof(2) == c2 && charof(3) == c3 && charof(4) == c4); a->was[1] = W.ch[c3].hand.ammo; SDL_JoystickSetVirtualAxis(a->more[1], SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32000); SDL_JoystickSetVirtualButton(a->more[0], B(Y), 1); }
    if (t == 96) SDL_JoystickSetVirtualButton(a->more[0], B(Y), 0);
    if (t == 100) { check(a, "Spieler 3 schiesst", W.ch[c3].hand.ammo < a->was[1]); check(a, "Spieler 2 im Inventar", W.ch[c2].win == WIN_STORE && W.ch[c3].win == WIN_VIEW && W.ch[W.active].win == WIN_VIEW); SDL_JoystickSetVirtualAxis(a->more[1], SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); unplug(a->more[0]); }
    if (t == 110) { check(a, "2 abgesteckt: wieder im Team", !s_hum[c2] && charof(2) < 0 && charof(3) == c3 && charof(4) == c4); y3 = W.ch[c3].yaw; SDL_JoystickSetVirtualAxis(a->more[1], SDL_CONTROLLER_AXIS_RIGHTX, -30000); }
    if (t == 130) { check(a, "Spieler 3 steuert weiter", turned(a, c3, y3) > .3f); SDL_JoystickSetVirtualAxis(a->more[1], SDL_CONTROLLER_AXIS_RIGHTX, 0); a->more[0] = plug(); }
    if (t == 140) { check(a, "2 wieder angesteckt", charof(2) == c2); SDL_JoystickSetVirtualButton(a->more[2], B(BACK), 1); }
    if (t == 143) SDL_JoystickSetVirtualButton(a->more[2], B(B), 1);
    if (t == 147) { SDL_JoystickSetVirtualButton(a->more[2], B(B), 0); SDL_JoystickSetVirtualButton(a->more[2], B(BACK), 0); }
    if (t == 152) { check(a, "BACK+B: Spieler 4 steigt aus", charof(4) < 0 && !s_hum[c4]); SDL_JoystickSetVirtualButton(a->more[2], B(A), 1); }
    if (t == 156) SDL_JoystickSetVirtualButton(a->more[2], B(A), 0);
    if (t == 162) { check(a, "Taste: steigt wieder ein", charof(4) == c4); unplug(a->j); }
    if (t == 172) { check(a, "1 abgesteckt: 2 bis 4 bleiben", s_p1 < 0 && charof(2) >= 0 && charof(3) >= 0 && charof(4) >= 0 && charof(1) >= 0); a->j = plug(); }
    if (t == 182) { check(a, "1 wieder angesteckt", s_p1 >= 0); SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_PAGEDOWN; SDL_PushEvent(&k); }
    if (t == 190) { check(a, "Kartenwechsel: alle bleiben", charof(1) >= 0 && charof(2) >= 0 && charof(3) >= 0 && charof(4) >= 0); for (int i = 0; i < 3; i++) unplug(a->more[i]); }
    if (t == 200) check(a, "allein: alter Bildschirmmodus", others() == 0 && s_mode == mode0);
    if (t == 210) hold(a, B(BACK), true);
    if (t == 213) hold(a, B(B), true);
    if (t == 217) { hold(a, B(B), false); hold(a, B(BACK), false); }
    if (t == 222) { c2 = charof(2); check(a, "BACK+B: Tastatur und Controller getrennt", s_p1 < 0 && others() == 1 && c2 >= 0 && c2 != W.active); check(a, "dabei kein Fenster offen", !W.ch[c2].win && !W.ch[W.active].win); hold(a, B(BACK), true); }
    if (t == 225) hold(a, B(B), true);
    if (t == 229) { hold(a, B(B), false); hold(a, B(BACK), false); }
    if (t == 233) hold(a, B(START), true);
    if (t == 237) { hold(a, B(START), false); check(a, "START: wieder bei Spieler 1", s_p1 >= 0 && others() == 0); }
    #define KILL(c) do { W.monmode = MON_ORIG; hurt(&W, &W.ch[c], 1e6f); W.monmode = MON_PEACE; } while (0)
    if (t == 245) a->more[0] = plug();
    if (t == 255) { c2 = charof(2); a->was[0] = W.active; check(a, "wieder zu zweit", c2 >= 0); KILL(W.active); }
    if (t == 375) { check(a, "Spieler 1 faellt: rueckt nach", W.active != a->was[0] && !W.ch[W.active].dead && W.ch[a->was[0]].dead && charof(2) == c2); KILL(c2); }
    if (t == 495) { check(a, "Spieler 2 faellt: rueckt nach", charof(2) >= 0 && charof(2) != c2 && !W.ch[charof(2)].dead && s_hum[charof(2)]); int b = -1; for (int i = 0; i < CELLS && b < 0; i++) if ((W.L.c[i] & M_AUX) == (C_AUX | 7u << 28)) b = i; check(a, "Koerper mit Ausruestung", b >= 0 && (W.L.c3[b] & 255)); for (int i = 0; i < 4; i++) KILL(i); }
    if (t == 520) check(a, "alle gefallen", W.overt > 0);
    if (t == 960) { int n = 0; for (int i = 0; i < 4; i++) n += !W.ch[i].dead; check(a, "Karte beginnt von vorn", n == 4 && W.overt == 0); check(a, "Spieler bleiben", s_p1 >= 0 && charof(2) >= 0); }
    return t < 965;
    #undef KILL
    #undef B
}
static bool s_show;
/* sentry, lightning, fire, wall and mine for looking at */
static bool gearshow(Auto *a)
{
    #define RT SDL_CONTROLLER_AXIS_TRIGGERRIGHT
    #define PULL(T) do { if (t == (T)) axis(a, RT, 32000); if (t == (T) + 4) axis(a, RT, -32768); } while (0)
    #define GIVE(I, N) c->hand = (Slot){ I, 0, N, 0 }
    #define FOE(K, X, Y) mon_add(&W, K, idx3((int)c->x + (X), (int)c->y + (Y), (int)(c->z + .3f)))
    #define TURN(T, A) do { if (t > (T) && t < (T) + 70) c->yaw += remainderf((A) - c->yaw, 6.2831853f) * .09f; } while (0)
    int t = a->f++, me = W.active; Char *c = &W.ch[me]; static int mine;
    if (!t) { c->yaw = 0; c->pitch = -.06f; for (int i = 0; i < 4; i++) { W.ch[i].holdfire = true; if (i != me) order_set(&W, i, O_HOLD, 0, -1); } GIVE(30, 2); }
    c->fitness = 65535;
    PULL(60); if (t == 70) W.sentry[0].arm = 60;
    if (t > 70 && t < 130) { c->x += .016f; c->pitch += (-.1f - c->pitch) * .05f; } TURN(70, -.35f);
    if (t == 90) { W.monmode = MON_ORIG; FOE(8, -1, -6); } if (t == 150) FOE(8, 0, -7);
    if (t == 400) { for (int i = 0; i < W.nmon; i++) W.mon[i].on = false; GIVE(102, 9); c->yaw = remainderf(c->yaw, 6.2831853f); } TURN(400, .5f);
    if (t == 440) { FOE(8, 3, -4); FOE(8, 2, -5); }
    if (t > 470 && t < 620) { float b = 99; Monster *n = NULL; for (int i = 0; i < W.nmon; i++) { Monster *m = &W.mon[i]; float d = hypotf(m->x - c->x, m->y - c->y); if (m->on && d < b && m->x > c->x - .5f) { b = d; n = m; } } if (n) { c->yaw += remainderf(atan2f(n->x - c->x, c->y - n->y) - c->yaw, 6.2831853f) * .2f; c->pitch += (atan2f(n->z + .4f - c->z - EYEH, b) - c->pitch) * .2f; } }
    PULL(485); PULL(525); PULL(565); PULL(605);
    if (t == 640) { for (int i = 0; i < W.nmon; i++) W.mon[i].on = false; GIVE(83, 5); } if (t > 630 && t < 700) c->pitch += (-.05f - c->pitch) * .1f; TURN(630, .9f);
    if (t == 690) { FOE(36, 4, -3); FOE(36, 5, -3); } PULL(720); PULL(755);
    if (t == 900) { for (int i = 0; i < MAXBALL; i++) W.ball[i].on = false; for (int i = 0; i < W.nmon; i++) W.mon[i].on = false; GIVE(90, 9); } TURN(890, 0);
    if (t == 960) FOE(8, 0, -5);
    PULL(985);
    if (t > 1000 && t < 1060) c->y += .03f;
    if (t == 1080) GIVE(87, 2);
    PULL(1085);
    if (t == 1100) GIVE(89, 2);
    PULL(1110);
    if (t == 1130) GIVE(94, 2);
    PULL(1135);
    if (t == 1190) { for (int i = 0; i < W.nmon; i++) W.mon[i].on = false; GIVE(35, 1); W.sentry[0].on = false; for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == 5) setc(&W, i, W.L.c[i] & ~M_BLOCK); } TURN(1180, 3.14159f);
    PULL(1230); PULL(1265);
    if (t == 1275) mine = idx3((int)c->x, (int)c->y, (int)(c->z + .3f));
    if (t > 1280 && t < 1350) c->y -= .045f;
    if (t == 1360) { Monster *m = mon_add(&W, 8, mine + 2 * MW); (void)m; }
    return t < 1520;
}
/* mines, sentries and powers with the controller, map 3 */
static bool geartest(Auto *a)
{
    static int mine, psi, t0, hp0, fit0; static float x0; static Monster *m; static char nm[60];
    int t = a->f++, me = W.active; Char *c = &W.ch[me];
    if (!t) { c->yaw = 0; c->pitch = 0; }
    if (t == 5) { GIVE(34, 1); }
    PULL(10); if (t == 18) check(a, "Mine schaerfen", c->hand.id == 112);
    PULL(40); if (t == 48) { mine = idx3((int)c->x, (int)c->y, (int)(c->z + .3f)); check(a, "Mine ablegen", mine_at(&W, mine) == 112 && !c->hand.id); }
    if (t == 50) axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000);
    if (t == 150) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    if (getenv("DBG") && t >= 40 && t <= 420 && t % 20 == 0) { printf("%d Mine %d,%d (%d)", t, mine % AREA % MW, mine % AREA / MW, mine_at(&W, mine)); for (int i = 0; i < 4; i++) printf("  %.2f,%.2f o%d t%d g%d l%.1f", W.ch[i].x, W.ch[i].y, W.ch[i].order, W.ch[i].trail, W.ch[i].goal, W.ch[i].lost); printf(" spur %d\n", W.ntrail); }
    if (t == 420) { bool all = true; for (int i = 0; i < 4; i++) all &= hypotf(W.ch[i].x - c->x, W.ch[i].y - c->y) < 5.5f && W.ch[i].fitness == 65535; check(a, "Team folgt um die Mine herum", mine_at(&W, mine) && all); }
    if (t == 425) { W.monmode = MON_ORIG; m = mon_add(&W, 36, mine - 1); hp0 = 65535; m->cx = mine % AREA % MW; m->cy = mine % AREA / MW; m->cx--; W.ch[0].fitness = W.ch[1].fitness = W.ch[2].fitness = W.ch[3].fitness = 65535; uint32_t d; m->cx++; d = mine_blow(&W, mine); mon_wound(&W, m, d, -1); }
    if (t == 427) check(a, "Mine trifft ein Monster", !m->on && !mine_at(&W, mine));
    if (t == 500) { W.monmode = MON_PEACE; for (int i = 0; i < MAXBALL; i++) W.ball[i].on = false; c->yaw = 1.5707963f; for (int i = 0; i < 4; i++) if (i != me) order_set(&W, i, O_HOLD, 0, -1); GIVE(30, 2); }
    PULL(505); if (t == 512) check(a, "Geschuetz aufstellen", W.sentry[0].on && c->hand.ammo == 1 && W.sentry[0].dir == 1);
    if (t == 1140) check(a, "nach 10 Sekunden scharf", W.sentry[0].on && !W.sentry[0].arm);
    if (t == 1142) { Sentry *q = &W.sentry[0]; for (int i = 0; i < 4; i++) W.ch[i].holdfire = true; m = mon_add(&W, 36, idx3(q->x + 3, q->y, q->z)); m->stun = 127; hp0 = (int)m->hp; W.monmode = MON_ORIG; }
    if (t == 1260) { check(a, "Geschuetz trifft das Monster", !m->on || m->hp < hp0 - 5000); m->on = false; W.monmode = MON_PEACE; for (int i = 0; i < MAXBALL; i++) W.ball[i].on = false; W.sentry[0].on = false; psi = 82; t0 = t + 5; c->yaw = 0; }
    if (psi && psi <= 110 && t >= t0) {                         /* every power once */
        int k = t - t0, f = gear_front(c);
        if (k == 0) {
            GIVE(psi, 3); c->fitness = 30000; c->poison = 500; c->poisont = 99; W.monmode = psi >= 101 && psi <= 103 ? MON_ORIG : MON_PEACE; c->cool = 0;
            if (psi == 91) setc(&W, f, (W.L.c[f] & ~M_BLOCK) | C_BLOCK | 5u << 11);
            if (psi == 92) { W.L.c[f] &= ~M_FLOOR; W.L.c[f - AREA] &= ~(M_BLOCK | C_OPAQUE); W.dirty = true; }
            if (psi == 98) { for (int i = 1; i < 4; i++) W.L.c[f - i * MW + MW] |= C_WATER | 1u << 17; W.dirty = true; }
            if (psi == 99) W.L.c[idx3((int)c->x, (int)c->y, (int)(c->z + .3f))] |= C_WATER | C_FLOOR;
            if (psi == 109) { c->bagpos = 0; c->bag[0] = (Slot){ 31, 0, 0, 0 }; }
            if (psi >= 101 && psi <= 103) { m = mon_add(&W, 36, f - 2 * MW); m->phys = 3000; m->stun = 127; hp0 = (int)m->hp; }
            if (psi == 95) { m = mon_add(&W, 36, f + 1); m->phys = 3000; hp0 = (int)m->hp; W.monmode = MON_ORIG; m->stun = 127; }
            x0 = c->x + c->y * 100 + c->z * 10000; fit0 = c->physique;
        }
        if (k == 1) axis(a, RT, 32000);
        if (k == 3) {
            const uint8_t *q = item(psi); int n = 0; for (int i = 0; i < MAXBALL; i++) n += W.ball[i].on;
            int own = idx3((int)c->x, (int)c->y, (int)(c->z + .3f)), b = f >= 0 ? (int)((W.L.c[f] & M_BLOCK) >> 11) : 0; bool ok = false;
            snprintf(nm, sizeof nm, "Kraft %d %.14s", psi, (const char *)q + 18); for (char *z = nm; *z; z++) if (*z < 32 || *z == '~') *z = ' ';
            switch (psi) {
            case 82: case 83: ok = n == 1; break; case 84: case 85: ok = n == 4; break;
            case 86: case 87: ok = c->shield == psi; break; case 88: case 89: ok = c->physique > fit0 && c->strong; break;
            case 90: ok = b == 5; break; case 91: ok = !(W.L.c[f] & C_BLOCK); break; case 92: ok = (W.L.c[f] & M_FLOOR) == (C_FLOOR | 2u << 9); break;
            case 93: case 94: ok = c->feathert > 0 && !c->weight; break; case 95: ok = m->hp == hp0 - 20000 / 3000 * 100; break; case 96: ok = true; break;
            case 97: case 100: ok = c->aqua == psi; break; case 98: ok = !(W.L.c[f] & C_WATER); break;
            case 99: ok = (W.L.c[own] & C_AUX) && (W.L.c3[own] & 255) == 56; break;
            case 101: case 102: case 103: ok = m->hp == hp0 - (psi == 101 ? 10000 : psi == 102 ? 30000 : 60000) / 3000 * 100; break;
            case 104: ok = W.L.c2[(int)(c->z + .3f) * AREA + 5] >> (6 + me) & 1; break; case 105: ok = fabsf(c->x + c->y * 100 + c->z * 10000 - x0) > .5f; break;
            case 106: case 107: ok = !c->poison; break; case 108: ok = c->fitness == 65535 && !c->poison; break; case 109: ok = c->bag[0].id >= 54 && c->bag[0].id <= 64; break;
            case 110: ok = true; break;
            }
            check(a, nm, ok && (c->hand.ammo == 2 || psi == 110));
        }
        if (k == 5) axis(a, RT, -32768);
        if (k == 44) {                                          /* tidy up */
            for (int i = 0; i < MAXBALL; i++) W.ball[i].on = false;
            for (int i = 0; i < W.nmon; i++) W.mon[i].on = false;
            c->shield = c->aqua = 0; c->feathert = 0; c->strongt = 0;
            if (f >= 0 && blk(W.L.c[f]) == 5) setc(&W, f, W.L.c[f] & ~M_BLOCK);
            if (f >= 0) W.L.c[f] |= C_FLOOR;
            if (psi == 105) { const Char *o = &W.ch[me == 1 ? 2 : 1]; c->x = o->x; c->y = o->y; c->z = o->z; c->yaw = 0; }
            psi++; t0 = t + 5;
        }
    }
    if (psi == 111) { psi = 112; t0 = t; W.monmode = MON_ORIG; c->fitness = 65535; c->hand = (Slot){ 0 }; c->feathert = 0; x0 = c->z; c->z += 2.2f; c->ground = false; c->fallz = c->z; }
    if (psi == 112 && t == t0 + 90) { check(a, "Sturz aus zwei Ebenen schmerzt", c->fitness < 62000 && c->fitness > 20000); psi = 113; t0 = t; g_softfall = 1; c->fitness = 65535; c->z += 1.1f; c->ground = false; c->fallz = c->z; }
    if (psi == 113 && t == t0 + 90) { check(a, "moderner Sturz: ein Block ist frei", c->fitness == 65535 && c->ground); psi = 114; t0 = t; c->z += 2.2f; c->ground = false; c->fallz = c->z; }
    if (psi == 114 && t == t0 + 90) { check(a, "moderner Sturz: zwei Bloecke kosten ein Zehntel, in flachem Wasser ein Viertel davon", 65535 - c->fitness == (W.L.c[idx3((int)c->x, (int)c->y, (int)(c->z + .3f))] & C_WATER ? 1600 : 6500)); g_softfall = 0; return false; }
    return t < 5000;
}
/* the same for looking at, with time to read the wheel */
static bool ordershow(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    int t = a->f++, me = W.active; Char *c = &W.ch[me];
    #define LX SDL_CONTROLLER_AXIS_LEFTX
    #define LY SDL_CONTROLLER_AXIS_LEFTY
    #define RX SDL_CONTROLLER_AXIS_RIGHTX
    #define RY SDL_CONTROLLER_AXIS_RIGHTY
    #define SLOW(T, X, Y) do { if (t == (T)) hold(a, B(B), true); if (t == (T) + 40) { axis(a, RX, X); axis(a, RY, Y); } if (t == (T) + 85) hold(a, B(B), false); if (t == (T) + 87) { axis(a, RX, 0); axis(a, RY, 0); } } while (0)
    static float yaw; if (!t) yaw = c->yaw;
    SLOW(50, 0, 32000);                                             /* HALTEN */
    if (t == 150) axis(a, LY, -32000);
    if (t == 250) axis(a, LY, 0);
    if (t > 250 && t < 330) c->yaw += remainderf(yaw + 3.14159f - c->yaw, 6.2831853f) * .07f;
    if (t > 340 && t < 400) { c->yaw += .009f; c->pitch += (-.3f - c->pitch) * .08f; }
    if (t == 420) hold(a, B(B), true);                              /* CIM: DORTHIN */
    if (t == 455) hold(a, B(RIGHTSHOULDER), true);
    if (t == 459) hold(a, B(RIGHTSHOULDER), false);
    if (t == 480) axis(a, RY, -32000);
    if (t == 520) hold(a, B(B), false);
    if (t == 522) { axis(a, RY, 0); }
    if (t > 530 && t < 600) c->pitch += (-.1f - c->pitch) * .05f;
    if (t == 760) s_cmd.to = -1;
    SLOW(770, -23000, 23000);                                       /* SAMMELN */
    if (t == 1050) { W.monmode = MON_ORIG; int x = (int)W.ch[me].x, y = (int)W.ch[me].y, z = (int)W.ch[me].z; float f = c->yaw; for (int k = 0; k < 3; k++) { int X = x + (int)roundf(sinf(f) * 6 + cosf(f) * (k - 1) * 2), Y = y + (int)roundf(-cosf(f) * 6 + sinf(f) * (k - 1) * 2); if (in3(X, Y, z) && !(W.L.c[idx3(X, Y, z)] & C_BLOCK)) mon_add(&W, k == 1 ? 9 : 8, idx3(X, Y, z)); } }
    SLOW(1060, 23000, -23000);                                      /* ANGREIFEN */
    if (t > 1160) c->fitness = 65535;
    return t < 1500;
    #undef B
}
/* orders by controller on map 3 (open ground): wheel, quick key, single companions */
static bool ordertest(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    static float x1, y1; static int one; static int cell;
    int t = a->f++, me = W.active;
    #define OTHERS(E) ({ bool ok_ = true; for (int i = 0; i < 4; i++) if (i != W.active) { const Char *c = &W.ch[i]; ok_ &= (E); } ok_; })
    #define WHEEL(T, X, Y) do { if (t == (T)) hold(a, B(B), true); if (t == (T) + 16) { check(a, "Rad offen", s_cmd.on); axis(a, SDL_CONTROLLER_AXIS_LEFTX, X); axis(a, SDL_CONTROLLER_AXIS_LEFTY, Y); } if (t == (T) + 22) hold(a, B(B), false); if (t == (T) + 24) { axis(a, SDL_CONTROLLER_AXIS_LEFTX, 0); axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0); } } while (0)
    if (t == 5) { check(a, "am Anfang folgen alle", OTHERS(c->order == O_FOLLOW)); x1 = W.ch[me].yaw; }
    WHEEL(10, 0, 32000);
    if (t == 38) { check(a, "Rad unten: HALTEN", OTHERS(c->order == O_HOLD)); check(a, "Blick bleibt beim Waehlen", fabsf(W.ch[me].yaw - x1) < .01f); one = me == 1 ? 2 : 1; x1 = W.ch[one].x; y1 = W.ch[one].y; axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 170) { axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0); check(a, "Spieler geht, Team bleibt", hypotf(W.ch[one].x - x1, W.ch[one].y - y1) < .8f && hypotf(W.ch[me].x - x1, W.ch[me].y - y1) > 2); }
    WHEEL(180, -32000, 0);
    if (t == 206) check(a, "Rad links: FOLGEN", OTHERS(c->order == O_FOLLOW));
    if (t == 560) check(a, "Team ist wieder da", OTHERS(hypotf(c->x - W.ch[me].x, c->y - W.ch[me].y) < 3.2f));
    if (t == 562) hold(a, B(B), true);
    if (t == 578) hold(a, B(RIGHTSHOULDER), true);
    if (t == 581) { hold(a, B(RIGHTSHOULDER), false); check(a, "LB/RB waehlt den Empfaenger", s_cmd.to >= 0 && W.active == me); one = s_cmd.to; W.ch[me].pitch = -.42f; }
    if (t == 584) { axis(a, SDL_CONTROLLER_AXIS_RIGHTY, -32000); int foe; check(a, "Fadenkreuz zeigt auf den Boden", order_aim(&W, W.active, &cell, &foe) == O_GOTO); }
    if (t == 588) hold(a, B(B), false);
    if (t == 590) { axis(a, SDL_CONTROLLER_AXIS_RIGHTY, 0); bool only = true; for (int i = 0; i < 4; i++) if (i != me && i != one) only &= W.ch[i].order == O_FOLLOW; check(a, "Rad oben: nur einer geht los", W.ch[one].order == O_GOTO && only); }
    if (t == 900) check(a, "steht am Ziel und haelt", W.ch[one].order == O_HOLD && hypotf(W.ch[one].x - cell % AREA % MW - .5f, W.ch[one].y - cell % AREA / MW - .5f) < .8f);
    if (t == 905) { s_cmd.to = -1; W.ch[me].yaw += 1.2f; hold(a, B(DPAD_UP), true); }
    if (t == 909) { hold(a, B(DPAD_UP), false); check(a, "Kreuz hoch: alle dorthin", OTHERS(c->order == O_GOTO || c->order == O_HOLD) && W.ch[one].order == O_GOTO); s_cmd.to = one; }
    if (t == 911) hold(a, B(DPAD_DOWN), true);
    if (t == 914) { hold(a, B(DPAD_DOWN), false); check(a, "Kreuz runter: alle zu mir", OTHERS(c->order == O_GATHER || c->order == O_FOLLOW) && W.ch[one].order == O_GATHER); }
    WHEEL(915, -23000, 23000);
    if (t == 941) check(a, "Rad: SAMMELN", OTHERS(c->order == O_GATHER || c->order == O_FOLLOW));
    WHEEL(1300, 32000, 0);
    if (t == 1326) check(a, "Rad rechts: FEUER AUS", OTHERS(c->holdfire));
    if (t == 1330) { W.monmode = MON_ORIG; s_prey = mon_add(&W, 36, idx3((int)W.ch[me].x + 3, (int)W.ch[me].y, (int)W.ch[me].z)); for (int i = 0; i < 4; i++) a->was[i] = W.ch[i].hand.ammo; }
    if (t == 1350) check(a, "ohne Befehl kein Schuss", OTHERS(c->hand.ammo == a->was[i]));
    WHEEL(1352, 23000, -23000);
    if (t == 1380) check(a, "Rad: ANGREIFEN", OTHERS(c->order == O_ATTACK));
    WHEEL(1384, 32000, 0);
    if (t == 1600) { check(a, "Feuer wieder frei, Monster erledigt", !W.ch[one].holdfire && s_prey && !s_prey->on); W.monmode = MON_PEACE; }
    if (t == 1605) hold(a, B(B), true);
    if (t == 1609) hold(a, B(B), false);
    if (t == 1612) { a->was[5] = W.ch[one].order; hold(a, B(B), true); }
    if (t == 1616) hold(a, B(B), false);
    if (t == 1620) check(a, "kurz B: folgen und warten", a->was[5] != W.ch[one].order && (W.ch[one].order == O_HOLD || W.ch[one].order == O_FOLLOW));
    /* heal: needs something to eat in the bag; the cyborg gets a repair kit */
    static uint32_t fit[4]; static int box[3]; 
    if (t == 1630) {
        s_cmd.to = -1;
        for (int i = 0; i < 4; i++) if (i != me) {
            Char *c = &W.ch[i]; int id = c->race == 1 || c->race == 4 ? 66 : 54;        /* droid repair kit, baguette */
            c->bag[0] = (Slot){ (uint8_t)id, 0, 1, 1 }; c->fitness = 30000; fit[i] = (uint32_t)c->fitness;
        }
    }
    WHEEL(1632, 23000, 23000);
    if (t == 1662) check(a, "Rad: HEILEN", OTHERS((uint32_t)c->fitness > fit[i]));
    /* loot: three boxes on the floor */
    if (t == 1670) {
        order_give(&W, W.active, -1, O_FOLLOW, 0, -1);
        int x = (int)W.ch[me].x, y = (int)W.ch[me].y, z = (int)(W.ch[me].z + .3f), n = 0;
        for (int d = 2; d < 7 && n < 3; d++) for (int q = 0; q < 4 && n < 3; q++) { int X = x + DX[q] * d, Y = y + DY[q] * d; if (!in3(X, Y, z)) continue; int k = idx3(X, Y, z); if (W.L.c[k] & (C_BLOCK | C_AUX | C_WATER) || !(W.L.c[k] & C_FLOOR || W.L.c[k - AREA] & C_BLOCK)) continue; W.L.c[k] |= C_AUX | 2u << 28; W.L.c3[k] = (W.L.c3[k] & ~0xFFFFFFu) | 25; W.dirty = true; box[n++] = k; }
        check(a, "drei Kisten liegen da", n == 3);
    }
    WHEEL(1675, -23000, -23000);
    if (t == 1702) check(a, "Rad: EINSAMMELN", OTHERS(c->order == O_PICK));
    if (t == 2200) { bool all = true; for (int q = 0; q < 3; q++) all &= !(W.L.c3[box[q]] & 255); check(a, "alle drei geholt", all); check(a, "danach folgen sie wieder", OTHERS(c->order == O_FOLLOW)); }
    /* keyboard: F short, V */
    if (t == 2205 || t == 2208) { SDL_Event k; memset(&k, 0, sizeof k); k.type = t == 2205 ? SDL_KEYDOWN : SDL_KEYUP; k.key.keysym.sym = SDLK_f; SDL_PushEvent(&k); }
    if (t == 2212) { check(a, "Taste F: alle halten", OTHERS(c->order == O_HOLD)); W.ch[me].pitch = -.42f; }
    if (t == 2214) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_v; SDL_PushEvent(&k); }
    if (t == 2217) check(a, "Taste V: dorthin", W.ch[one].order == O_GOTO || W.ch[one].order == O_PICK);
    return t < 2225;
    #undef B
}
/* the whole game with the controller: menus, team, world map, mission, exit, saving, loading, defeat and the end */
static bool press(Auto *a, int b) { SDL_JoystickSetVirtualButton(a->j, b, 1); return true; }
static void unseal(int cell)                        /* built maps lock their exit: open what stands right in front of it */
{
    int x = cell % AREA % MW, y = cell % AREA / MW, z = cell / AREA, n = 0;
    for (int d = 0; d < 4; d++) { int k = in3(x + DX[d], y + DY[d], z) ? idx3(x + DX[d], y + DY[d], z) : -1; if (k < 0) continue;
        if ((W.L.c[k] & C_BLOCK) && !(W.L.c[k] & C_OPAQUE)) { W.L.c[k] = (W.L.c[k] & ~(C_BLOCK | 0x1f800u)) | C_FLOOR; n++; } }
    if (n) printf("Siegel vor dem Ausgang geoeffnet: %d\n", n);
}
static void nextto(Char *c, int cell)                /* in front of a cell, looking at it */
{
    int x = cell % AREA % MW, y = cell % AREA / MW, z = cell / AREA;
    for (int d = 0; d < 4; d++) {
        int X = x + DX[d], Y = y + DY[d], k = in3(X, Y, z) ? idx3(X, Y, z) : -1;
        if (k < 0 || (W.L.c[k] & (C_BLOCK | C_OPAQUE)) || !((W.L.c[k] & C_FLOOR) || (z && (W.L.c[k - AREA] & C_BLOCK) && (BLK(W.L.c[k - AREA]) <= 1 || (BLK(W.L.c[k - AREA]) >= 16 && BLK(W.L.c[k - AREA]) <= 19))))) continue;
        c->x = X + .5f; c->y = Y + .5f; c->z = z; c->ground = true; c->fallz = z; c->lastcell = k; c->yaw = ((d + 2) & 3) * 1.5707963f; c->pitch = 0; c->vx = c->vy = 0;
        return;
    }
}
static bool gametest(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    #define TAP(T, K) do { if (t == (T)) press(a, B(K)); if (t == (T) + 3) SDL_JoystickSetVirtualButton(a->j, B(K), 0); } while (0)
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    static int ex, st, hp; static float x0; static Slot hand;
    int t = a->f++; Char *c = &W.ch[W.active];
    AT(5, "Titelbild", front_screen() == F_TITLE);
    TAP(10, A); AT(16, "Spielart", front_screen() == F_KIND);
    TAP(20, DPAD_DOWN); TAP(28, DPAD_DOWN); TAP(36, A); AT(42, "Trainingsliste", front_screen() == F_LIST);
    TAP(46, B); TAP(52, A); AT(58, "Operation -> Mitspieler", front_screen() == F_PLAYERS && g_game.kind == G_CAMPAIGN); TAP(60, A); AT(66, "ein Spieler -> Teamwahl", front_screen() == F_TEAM && g_players == 1);
    TAP(72, A); TAP(80, DPAD_RIGHT); TAP(110, A); TAP(118, B); TAP(126, Y); TAP(134, A);
    AT(140, "Weltkarte ab Landezone", front_screen() == F_WORLD && g_game.place == 13 && g_team[0] == 1 && g_team[3] == 7);
    TAP(170, DPAD_UP); TAP(180, A); AT(186, "Einsatzbericht Karte 7", front_screen() == F_BRIEF && front_map() == 7);
    TAP(230, A); AT(236, "Einsatz laeuft", front_screen() == F_NONE && W.L.num == 7 && W.goal == 1);
    AT(260, "jemand sagt etwas", W.msgt > 0 && strchr(W.msg, ':'));
    if (t == 262) { W.monmode = MON_PEACE; hand = c->hand; c->bag[0] = (Slot){ 62, 0, 1, 0 }; hp = c->fitness = 40000; x0 = c->x; }
    TAP(270, START); AT(276, "START haelt an", front_screen() == F_PAUSE);
    if (t == 277) st = (int)(W.time * 1000);
    AT(300, "Zeit steht", (int)(W.time * 1000) == st);
    TAP(302, DPAD_DOWN); TAP(310, DPAD_DOWN); TAP(318, A); AT(324, "Speicherplaetze", front_screen() == F_SLOTS);
    TAP(330, A); TAP(340, B); AT(346, "zurueck zur Pause", front_screen() == F_PAUSE); TAP(350, B); AT(356, "geht weiter", front_screen() == F_NONE);
    if (t == 360) { c->x += 1; c->fitness = 10000; c->bag[0] = (Slot){ 0 }; c->hand = (Slot){ 0 }; W.time += 50; }
    TAP(370, START); TAP(378, DPAD_DOWN); TAP(386, DPAD_DOWN); TAP(394, DPAD_DOWN); TAP(402, A); TAP(410, DPAD_DOWN); TAP(420, A);
    AT(440, "mitten im Einsatz geladen", front_screen() == F_NONE && W.L.num == 7 && fabsf(c->x - x0) < .4f && c->fitness >= hp && c->fitness < hp + 9000 && c->hand.id == hand.id && c->bag[0].id == 62 && W.goal == 1);
    if (t == 450) { for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == B_EXIT) ex = i; nextto(c, ex); for (int i = 0; i < 4; i++) if (i != W.active) { W.ch[i].x = c->x; W.ch[i].y = c->y; W.ch[i].z = c->z; W.ch[i].ground = true; W.ch[i].fallz = c->z; } W.ntrail = 0; axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    AT(520, "Anfuehrer ist draussen", c->exited && W.nexit >= 1);
    if (t == 521) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    AT(1000, "die anderen kommen nach", W.nexit == 4 && front_screen() == F_DONE);
    TAP(1060, A); AT(1066, "zurueck auf der Weltkarte", front_screen() == F_WORLD && g_game.place == 7 && g_game.seen[7] && g_game.missions == 1);
    AT(1068, "Ausruestung bleibt", g_game.carry && g_game.m[0].hand.id == hand.id && g_game.m[0].bag[0].id == 62);
    TAP(1080, A); AT(1086, "Frage beim zweiten Besuch", front_screen() == F_ASK); TAP(1090, B);
    TAP(1100, B); AT(1106, "speichern von der Karte aus", front_screen() == F_SLOTS); TAP(1110, DPAD_DOWN); TAP(1120, A); TAP(1130, B); AT(1136, "wieder Weltkarte", front_screen() == F_WORLD);
    if (t == 1140) { g_game.place = 15; g_game.seen[15] = true; for (int i = 0; i < 4; i++) g_game.m[0].bag[i] = (Slot){ i == 0 ? 29 : 66 + i, 0, 1, 0 }; front_open(F_WORLD); }
    TAP(1150, DPAD_RIGHT); TAP(1160, A); AT(1166, "Raumhafen", front_screen() == F_BRIEF && front_map() == 21); TAP(1200, A);
    if (t == 1210) W.monmode = MON_PEACE;
    for (int k = 0; k < 4; k++) {
        if (t == 1220 + k * 30) for (int i = 0; i < CELLS; i++) if ((W.L.c[i] & M_AUX) == C_AUX && (int)(W.L.c2[i] >> 12 & 255) == k + 1) nextto(c, i);
        TAP(1225 + k * 30, A);
    }
    AT(1345, "vier Ringe eingesetzt", W.rings == 4);
    if (t == 1350) { for (int i = 0; i < 4; i++) { nextto(&W.ch[i], 0); } for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == B_EXIT) ex = i; for (int i = 0; i < 4; i++) { nextto(&W.ch[i], ex); } W.ntrail = 0; axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 1420) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    AT(1900, "Schlussbild", front_screen() == F_OUTRO);
    for (int k = 0; k < 5; k++) TAP(1940 + k * 40, A);
    AT(2180, "wieder am Anfang", front_screen() == F_TITLE);
    TAP(2480, DPAD_DOWN); TAP(2490, DPAD_DOWN); TAP(2500, A); TAP(2510, DPAD_DOWN); TAP(2520, DPAD_DOWN); TAP(2530, A); AT(2536, "Feldzug geladen", front_screen() == F_WORLD && g_game.place == 7 && g_game.missions == 1);
    TAP(2550, DPAD_DOWN); TAP(2560, A); TAP(2600, A); AT(2610, "Karte 1", W.L.num == 1 && front_screen() == F_NONE && W.ch[0].bag[0].id == 62);
    if (t == 2620) { W.monmode = MON_ORIG; for (int i = 0; i < 4; i++) player_hurt(&W, i, 1 << 28); }
    AT(3000, "alle gefallen", front_screen() == F_FAILED); TAP(3070, A); AT(3080, "noch einmal von vorn", front_screen() == F_NONE && W.L.num == 1 && !W.ch[0].dead && W.ch[0].bag[0].id == 62);
    if (t == 3090) { W.monmode = MON_ORIG; player_hurt(&W, 1, 1 << 28); for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == B_EXIT) ex = i; for (int i = 0; i < 4; i++) if (i != 1) nextto(&W.ch[i], ex); W.ntrail = 0; W.monmode = MON_PEACE; axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 3150) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    if (t == 3400) W.monmode = MON_ORIG;
    AT(3600, "drei entkommen, einer gefallen", front_screen() == F_DONE && W.nexit == 3 && g_game.missions == 2);
    AT(3602, "wer faellt, fehlt", !g_game.m[0].dead && g_game.m[1].hand.id == 0);
    TAP(3660, A); TAP(3680, B); for (int k = 0; k < 6; k++) TAP(3690 + k * 8, DPAD_DOWN); TAP(3740, A); AT(3746, "ueber die Seite ins Hauptmenue", front_screen() == F_TITLE);
    TAP(3748, DPAD_DOWN); TAP(3754, A); TAP(3760, DPAD_DOWN); TAP(3767, A); TAP(3774, DPAD_RIGHT); TAP(3781, A); TAP(3787, A); AT(3793, "Kurz-Action: Team", front_screen() == F_TEAM && front_map() == 28);
    { static int c0; if (t == 3793) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEWHEEL; e.wheel.y = -1; c0 = front_cursor(); SDL_PushEvent(&e); }
      if (t == 3794) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEWHEEL; e.wheel.y = 1; check(a, "Mausrad blaettert die Figuren weiter", front_cursor() == (c0 + 1) % 12); SDL_PushEvent(&e); }
      AT(3795, "und zurueck", front_cursor() == c0); }
    TAP(3796, Y); TAP(3803, A); TAP(3840, A); AT(3850, "Wettlauf", W.L.num == 28 && W.goal == 2);
    if (t == 3860) { W.monmode = MON_PEACE; for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == B_EXIT) ex = i; nextto(&W.ch[W.active], ex); axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    AT(4060, "der Erste gewinnt", front_screen() == F_DONE && W.nexit == 1);
    if (t == 4061) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    TAP(4110, A); AT(4116, "zurueck zur Liste", front_screen() == F_LIST); TAP(4120, DPAD_DOWN); TAP(4128, A); TAP(4134, A); TAP(4140, Y); TAP(4147, A); TAP(4190, A);
    AT(4200, "Zeit laeuft", W.L.num == 29 && W.timeleft > 600 && W.timeleft < 660);
    if (t == 4202) W.timeleft = .5f;
    AT(4260, "Zeit abgelaufen", front_screen() == F_FAILED);
    if (t == 4330) hp = others();
    TAP(4340, A); if (t == 4350) { W.monmode = MON_PEACE; a->more[0] = plug(); }
    AT(4370, "zweiter Spieler steigt ein", others() == 1);
    if (t == 4372) for (int i = 0; i < 4; i++) if (i != s_p1 && s_pads[i].c && s_pads[i].ch >= 0) { st = s_pads[i].ch; for (int k = 0; k < CELLS; k++) if (blk(W.L.c[k]) == B_EXIT) ex = k; W.goal = 1; nextto(&W.ch[st], ex); SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 4460) SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTY, 0);
    AT(4600, "Spieler 2 draussen, spielt weiter", W.ch[st].exited && others() == 1 && charof(2) >= 0 && charof(2) != st && front_screen() == F_NONE);
    return t < 4610;
    #undef TAP
    #undef AT
    #undef B
}
/* the map builder with the controller: sliders, dice, a code typed in, keeping, the list, a mission on the built map with saving and loading, the exit; then the dice again: never the place just shown, never the one just played */
static bool s_buildtest;
static void typekey(int sym) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = sym; SDL_PushEvent(&k); }
static bool noted(const char *what)                     /* is this line in the file with the kept maps? */
{
    char t[160]; bool ok = false; FILE *f = fopen("test_spielstaende/karten.txt", "r");
    while (f && fgets(t, sizeof t, f)) { t[strcspn(t, "\r\n")] = 0; ok |= !strcmp(t, what); }
    if (f) fclose(f);
    return ok;
}
static int bits(unsigned v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static bool told(const GenSet *g) { char t[300]; snprintf(t, sizeof t, "%s %s", gen_value(g, GS_PLACE), gen_brief(g)); return front_shows(t); }          /* the name of the place and right under it what is to be done there */
static bool buildtest(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    #define TAP(T, K) do { if (t == (T)) press(a, B(K)); if (t == (T) + 3) SDL_JoystickSetVirtualButton(a->j, B(K), 0); } while (0)
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    static const char CODE[] = "JWN8M-89YUA", WRONG[] = "JWN8M-89YUB";             /* the hatchery */
    #define PLACE(G) ((G).v[GS_ENV] * 3 + (G).v[GS_PLACE])
    static char c0[GEN_CODE], other[GEN_CODE]; static GenSet g0; static uint32_t sum; static int ex; static float x0;
    int t = a->f++; Char *c = &W.ch[W.active]; GenSet g = { { 0 }, 0 }; const bool on = gen_decode(front_gencode(), &g);
    AT(5, "Titelbild", front_screen() == F_TITLE);
    TAP(10, A); TAP(18, DPAD_DOWN); TAP(26, DPAD_DOWN); TAP(34, DPAD_DOWN); TAP(42, A);
    AT(48, "Kartenbaukasten", front_screen() == F_BUILD && on);
    AT(48, "die Seite nennt Ort und Einsatz", told(&g));
    if (t == 48) { snprintf(c0, sizeof c0, "%s", front_gencode()); g0 = g; }
    TAP(50, DPAD_RIGHT); AT(56, "Regler Umgebung", g.v[GS_ENV] == (g0.v[GS_ENV] + 1) % 5 && g.seed == g0.seed && strcmp(front_gencode(), c0) && told(&g) && !front_shows(gen_value(&g0, GS_PLACE)));
    TAP(58, DPAD_LEFT); AT(64, "und zurueck", !strcmp(front_gencode(), c0));
    TAP(66, Y); AT(72, "Y wuerfelt die Karte", g.seed != g0.seed && !memcmp(g.v, g0.v, sizeof g.v));
    for (int k = 0; k < 8; k++) TAP(74 + k * 8, DPAD_DOWN);
    AT(138, "Regler bleiben beim Blaettern", !memcmp(g.v, g0.v, sizeof g.v));
    TAP(140, A); AT(146, "Code eingeben", front_screen() == F_GENCODE);
    TAP(148, DPAD_RIGHT); TAP(156, A); TAP(164, X);                                  /* one letter from the pad, erased again */
    for (int i = 0; WRONG[i]; i++) if (t == 170 + i) typekey(WRONG[i] >= 'A' && WRONG[i] <= 'Z' ? WRONG[i] + 32 : WRONG[i] == '-' ? SDLK_MINUS : WRONG[i]);
    AT(186, "Tippfehler faellt auf", front_screen() == F_GENCODE);
    for (int i = 0; CODE[i]; i++) if (t == 190 + i) typekey(CODE[i] >= 'A' && CODE[i] <= 'Z' ? CODE[i] + 32 : CODE[i] == '-' ? SDLK_MINUS : CODE[i]);
    AT(206, "Code uebernommen", front_screen() == F_BUILD && !strcmp(front_gencode(), CODE) && front_shows("Brutstätte"));
    if (t == 206) sum = g_geninfo.sum;
    TAP(208, DPAD_UP); TAP(216, DPAD_UP); TAP(224, A); TAP(232, A);
    AT(238, "gemerkt, nur einmal", front_kept(0) && !strcmp(front_kept(0), CODE) && !front_kept(1));
    AT(239, "unter dem Namen des Ortes", front_keptname(0) && !strcmp(front_keptname(0), "Brutstätte 1"));
    TAP(240, DPAD_UP); TAP(248, A); AT(254, "alles gewuerfelt", strcmp(front_gencode(), CODE));
    if (t == 254) snprintf(other, sizeof other, "%s", front_gencode());
    TAP(256, DPAD_DOWN); TAP(264, A); AT(270, "zweite gemerkt", front_kept(1) && !strcmp(front_kept(1), other));
    TAP(272, DPAD_DOWN); TAP(280, A); AT(286, "Liste", front_screen() == F_GENLIST);
    TAP(288, A); AT(294, "aus der Liste uebernommen", front_screen() == F_BUILD && !strcmp(front_gencode(), CODE) && g_geninfo.sum == sum);
    TAP(296, DPAD_UP); TAP(304, A); TAP(312, DPAD_DOWN); TAP(320, X);
    AT(326, "einmal X loescht nicht", front_kept(1) != NULL);
    TAP(328, X); AT(334, "zweimal X loescht", front_kept(0) && !strcmp(front_kept(0), CODE) && !front_kept(1));
    TAP(336, B); AT(342, "zurueck zum Baukasten", front_screen() == F_BUILD);
    TAP(344, DPAD_DOWN); TAP(352, A); AT(358, "Spielen -> Mitspieler", front_screen() == F_PLAYERS && g_game.kind == G_BUILD);
    TAP(360, A); AT(366, "Teamwahl", front_screen() == F_TEAM);
    TAP(368, Y); TAP(375, A); AT(400, "Bericht der gebauten Karte", front_screen() == F_BRIEF && front_map() == GEN_MAP);
    AT(401, "er nennt Ort, Einsatz und Code", PLACE(g_genset) == 9 && told(&g_genset) && front_shows("Findet den Ausgang. Alle müssen hinaus.") && front_shows(CODE));
    TAP(410, A); AT(420, "Einsatz auf der gebauten Karte", front_screen() == F_NONE && W.L.num == GEN_MAP && W.goal == 1 && W.timeleft <= 0 && g_geninfo.sum == sum);
    AT(421, "der Ort steht kurz im Bild", !strcmp(W.msg, "BRUTSTÄTTE") && W.msgt > 2 && W.msgt < 4);
    if (t == 422) { W.monmode = MON_PEACE; x0 = c->x; }
    TAP(430, START); TAP(438, DPAD_DOWN); TAP(446, DPAD_DOWN); TAP(454, A); AT(460, "Speicherplaetze", front_screen() == F_SLOTS);
    TAP(466, A); TAP(476, B); TAP(484, B); AT(490, "geht weiter", front_screen() == F_NONE);
    if (t == 492) { c->x += 1; GenSet o; gen_decode(CODE, &o); o.seed ^= 1; gen_build(&o); }                       /* another map in between: loading has to build its own again */
    TAP(500, START); TAP(508, DPAD_DOWN); TAP(516, DPAD_DOWN); TAP(524, DPAD_DOWN); TAP(532, A); TAP(540, DPAD_DOWN); TAP(550, A);
    AT(570, "gebaute Karte geladen", front_screen() == F_NONE && W.L.num == GEN_MAP && fabsf(c->x - x0) < .4f && g_geninfo.sum == sum && !strcmp(front_gencode(), CODE));
    if (t == 580) { W.monmode = MON_PEACE; for (int i = 0; i < CELLS; i++) if (blk(W.L.c[i]) == B_EXIT) ex = i; unseal(ex); for (int i = 0; i < 4; i++) nextto(&W.ch[i], ex); W.ntrail = 0; axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    AT(650, "Anfuehrer ist draussen", c->exited);
    if (t == 651) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    AT(1200, "alle draussen", front_screen() == F_DONE && W.nexit == 4);
    TAP(1210, A); AT(1220, "zurueck zum Baukasten", front_screen() == F_BUILD && !strcmp(front_gencode(), CODE));
    AT(1221, "gemerkt, was gespielt wurde", noted("gespielt JWN8M-89YUA"));
    /* names: always one more than the highest number there is, also after deleting */
    TAP(1224, Y); TAP(1232, DPAD_UP); TAP(1240, DPAD_UP); TAP(1248, A); AT(1254, "derselbe Ort noch einmal: 2", front_keptname(1) && !strcmp(front_keptname(1), "Brutstätte 2") && strcmp(front_kept(1), CODE));
    TAP(1256, DPAD_DOWN); TAP(1264, A); TAP(1272, X); TAP(1280, X); TAP(1288, B); TAP(1296, Y); TAP(1304, DPAD_UP); TAP(1312, A);
    AT(1318, "die 1 geloescht: die naechste ist 3", front_screen() == F_BUILD && front_keptname(1) && !strcmp(front_keptname(0), "Brutstätte 2") && !strcmp(front_keptname(1), "Brutstätte 3") && !front_kept(2));
    /* the dice: another map of the same place */
    static int same, wrong, played, blank; static unsigned places; static GenSet was;
    if (t == 1319) { was = g; same = wrong = 0; }
    for (int k = 0; k < 20; k++) { TAP(1320 + k * 6, Y); if (t == 1325 + k * 6) { same += g.seed == was.seed; wrong += memcmp(g.v, was.v, sizeof g.v) != 0; was = g; } }
    AT(1440, "20-mal gewuerfelt: immer eine andere Karte", !same); AT(1441, "und immer derselbe Ort", !wrong && PLACE(g) == 9);
    /* everything: another place each time, and never the one of the last mission, which was the hatchery */
    TAP(1442, DPAD_UP); if (t == 1449) { was = g; same = played = blank = 0; places = 0; }
    for (int k = 0; k < 90; k++) { TAP(1450 + k * 6, A); if (t == 1455 + k * 6) { same += PLACE(g) == PLACE(was); played += PLACE(g) == 9; blank += !told(&g); places |= 1u << PLACE(g); was = g; } }
    AT(1990, "90-mal alles: nie zweimal derselbe Ort", !same); AT(1991, "nie der zuletzt gespielte", !played); AT(1992, "Name und Einsatz stimmen jedes Mal", !blank); AT(1993, "fast alle anderen kommen vor", bits(places) >= 12);
    /* the slider with the place is the second one */
    for (int k = 0; k < 5; k++) TAP(2000 + k * 8, DPAD_DOWN); if (t == 2039) was = g;
    TAP(2040, DPAD_RIGHT); AT(2046, "zweiter Regler: der Ort", g.v[GS_PLACE] == (was.v[GS_PLACE] + 1) % 3 && g.v[GS_ENV] == was.v[GS_ENV] && g.v[GS_SIZE] == was.v[GS_SIZE] && g.v[GS_LEVELS] == was.v[GS_LEVELS] && g.seed == was.seed && told(&g));
    TAP(2048, DPAD_RIGHT); TAP(2056, DPAD_RIGHT); AT(2062, "drei Orte im Kreis", !memcmp(&g, &was, sizeof g.v) && g.seed == was.seed);
    TAP(2064, B); AT(2072, "zurueck zur Spielart", front_screen() == F_KIND);
    return t < 2074;
    #undef PLACE
    #undef TAP
    #undef AT
    #undef B
}
/* the menus with the finger, and what a finger does in a mission */
static void finger(int id, int what, float x, float y); static void thumb(int id, int what, int b, Auto *a);
static bool taptest(Auto *a, int pixel_)
{
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    #define TIP(T, K, V) do { if (t == (T)) { float x = 0, y = 0; if (!front_spot(K, V, &x, &y)) { printf("Stelle %d/%d fehlt\n", K, V); a->fail++; } SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.which = SDL_TOUCH_MOUSEID; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)x; e.button.y = (int)y; SDL_PushEvent(&e); } } while (0)
    static int o_;
    int t = a->f++;
    AT(5, "Titelbild", front_screen() == F_TITLE);
    TIP(8, 0, 1); AT(12, "Tipp: Spiel laden", front_screen() == F_SLOTS); if (t == 14) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); }
    AT(18, "Zurueck-Geste", front_screen() == F_TITLE);
    TIP(20, 0, 0); AT(24, "Tipp: neues Spiel", front_screen() == F_KIND);
    TIP(26, 0, 2); AT(30, "Tipp: Training", front_screen() == F_LIST); if (t == 32) front_open(F_KIND);
    TIP(34, 0, 0); AT(38, "Tipp: Operation", front_screen() == F_PLAYERS); TIP(40, 0, 0); AT(44, "Tipp: ein Spieler", front_screen() == F_TEAM);
    TIP(80, 3, 0); TIP(90, 1, 1); TIP(130, 3, 0); TIP(140, 2, 0); TIP(150, 3, 0); TIP(160, 1, 4); TIP(230, 3, 0); TIP(240, 1, -1); TIP(256, 1, -1); TIP(272, 1, -1); TIP(310, 3, 0); TIP(330, 3, 0);
    AT(336, "Team zusammengetippt", front_screen() == F_WORLD && g_team[0] == 1 && g_team[1] == 2 && g_team[2] == 6 && g_team[3] == 3);
    TIP(400, 4, 7); AT(404, "erster Tipp waehlt nur", front_screen() == F_WORLD); TIP(480, 4, 7); AT(484, "zweiter Tipp geht hin", front_screen() == F_BRIEF && front_map() == 7);
    TIP(520, 4, 7); AT(530, "Einsatz laeuft", front_screen() == F_NONE && W.L.num == 7);
    TIP(560, 4, 7); AT(566, "mit Controller stoert kein Finger", front_screen() == F_NONE);
    if (t == 570) { unplug(a->j); a->j = NULL; }
    AT(580, "ohne Controller geht es weiter oder haelt an", s_p1 < 0); if (t == 582 && front_screen() == F_PAUSE) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); }
    #define RAW(T, X, Y) if (t == (T)) finger(9, 0, X, Y); if (t == (T) + 3) finger(9, 2, X, Y)
    #define PAUSE_(T) if (t == (T)) thumb(9, 0, TB_PAUSE, a); if (t == (T) + 3) thumb(9, 2, TB_PAUSE, a)
    RAW(590, .5f, .8f); AT(598, "ohne Controller: ein Finger spielt", s_fingers && front_screen() == F_NONE); PAUSE_(600); AT(608, "Taste PAUSE", front_screen() == F_PAUSE);
    TIP(620, 0, 1); AT(626, "Steuerung", front_screen() == F_NONE); RAW(640, .5f, .5f); AT(646, "Tipp schliesst sie", front_screen() == F_NONE); PAUSE_(658); AT(666, "wieder Pause", front_screen() == F_PAUSE);
    static int was[2]; if (t == 670) { was[0] = pixel_; was[1] = W.fx; }
    TIP(672, 0, 4); AT(676, "Optionen aus der Pause", front_screen() == F_OPTIONS && front_behind()); TIP(678, 0, OPT_PIXEL); TIP(682, 0, OPT_FX); AT(688, "Pixel und Effekte umgestellt", pixel_ == was[0] % 5 + 1 && W.fx == !was[1]);
    TIP(690, 0, OPT_VOLMU); TIP(694, 0, OPT_MON); AT(697, "Musik und Monster umgestellt", g_opt[OPT_VOLMU] != 80 && W.monmode == MON_ORIG);
    AT(683, "Eigenbeschuss ab Werk aus", !g_friendly); TIP(698, 0, OPT_FRIEND); AT(701, "Eigenbeschuss angeschaltet", g_friendly); TIP(702, 0, OPT_FRIEND); AT(705, "und wieder aus", !g_friendly);
    if (t == 706) { was[0] = s_cross; was[1] = s_crosscol; check(a, "Fadenkreuz: kleines Kreuz, weiss", s_cross == 1 && s_crosscol == 0); } TIP(680, 0, OPT_CROSS); TIP(684, 0, OPT_CROSSCOL); TIP(686, 0, OPT_CROSSCOL); if (t == 689) check(a, "Fadenkreuz umgestellt", s_cross == 2 && s_crosscol == 2); if (t == 696) { s_cross = 1; s_crosscol = 0; }
    TIP(706, 0, OPT_LOAD); AT(708, "Automatisch nachladen angeschaltet", g_autoload); TIP(709, 0, OPT_LOAD); AT(711, "und wieder aus ", !g_autoload); TIP(712, 0, OPT_COUNT); AT(714, "zurueck in die Pause", front_screen() == F_PAUSE);
    TIP(740, 0, 5); AT(744, "Wer spielt wen", front_screen() == F_WHO); TIP(746, 5, 0); AT(750, "Tipp: Netzwerk offen", net_mode() == NET_HOST); TIP(752, 5, 0); AT(756, "und wieder zu", net_mode() != NET_HOST);
    if (t == 757) o_ = g_own[2]; TIP(758, 6, 2); AT(762, "Figur angetippt: genommen", o_ != 1 && g_own[2] == 1); TIP(764, 6, 2); AT(768, "nochmals: freigegeben", g_own[2] == 0); if (t == 770) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); } AT(776, "weiter im Einsatz", front_screen() == F_NONE);
    PAUSE_(780); TIP(792, 0, 8); AT(796, "Tipp: Hauptmenue", front_screen() == F_TITLE); TIP(800, 0, 4); AT(804, "Optionen vom Hauptmenue", front_screen() == F_OPTIONS && !front_behind()); TIP(810, 0, OPT_COUNT); AT(814, "wieder Hauptmenue", front_screen() == F_TITLE);
    return t < 820;
    #undef AT
    #undef RAW
    #undef PAUSE_
    #undef TIP
}
/* two players from the title on: who chooses whom, own pairs, swapping in the pause, leaving and going on */
static bool duotest(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    #define TAP(T, K) do { if (t == (T)) hold(a, B(K), true); if (t == (T) + 3) hold(a, B(K), false); } while (0)
    #define TAQ(T, K) do { if (t == (T)) SDL_JoystickSetVirtualButton(a->more[0], B(K), 1); if (t == (T) + 3) SDL_JoystickSetVirtualButton(a->more[0], B(K), 0); } while (0)
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    static float x0, y0, yaw; static int o0; float q, u;
    int t = a->f++;
    if (t >= 198 && t < 234) {                              /* inserted: all four chosen, who may take back the last one */
        const int e = t - 198;
        if (e == 2) hold(a, B(B), true); if (e == 5) hold(a, B(B), false);
        if (e == 8) check(a, "alle gewaehlt: Zurueck von Spieler 1 nimmt die Figur von Spieler 2 erst beim zweiten Mal", front_lastowner() == 2);
        if (e == 10) SDL_JoystickSetVirtualButton(a->more[0], B(B), 1); if (e == 13) SDL_JoystickSetVirtualButton(a->more[0], B(B), 0);
        if (e == 18) check(a, "Spieler 2 nimmt seine eigene zurueck", front_lastowner() == 0 && front_turn() == 2);
        if (e == 20) SDL_JoystickSetVirtualButton(a->more[0], B(A), 1); if (e == 23) SDL_JoystickSetVirtualButton(a->more[0], B(A), 0);
        if (e == 30) check(a, "und waehlt sie neu", front_lastowner() == 2);
        return true;
    }
    if (t >= 234) t -= 36;
    if (t == 0) a->more[0] = plug();
    AT(8, "Titel ohne Weiterspielen", front_screen() == F_TITLE && !front_spot(0, 5, &q, &u)); TAP(10, A); TAP(18, A); AT(24, "Wieviel Mitspieler?", front_screen() == F_PLAYERS);
    TAP(26, A); AT(32, "zwei Controller: zwei Spieler vorgewaehlt", front_screen() == F_JOIN && g_players == 2 && s_p1 >= 0 && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pads[s_p1].c)) == SDL_JoystickInstanceID(a->j));
    TAP(36, A); AT(50, "Spieler 1 kann nicht doppelt dabei sein", front_screen() == F_JOIN && !g_here[2]); TAQ(52, A); AT(58, "Spieler 2 ist dabei", g_here[2]); AT(120, "Teamwahl, Spieler 1 ist dran", front_screen() == F_TEAM && front_turn() == 1);
    TAQ(122, A); AT(128, "Spieler 2 muss warten", front_turn() == 1); TAP(130, A); AT(136, "dann waehlt Spieler 2", front_turn() == 2); TAP(138, A); AT(144, "jetzt muss Spieler 1 warten", front_turn() == 2);
    TAQ(146, DPAD_RIGHT); TAQ(154, A); AT(160, "Platz 3: Spieler 1", front_turn() == 1); TAP(162, DPAD_RIGHT); TAP(170, DPAD_RIGHT); TAP(178, A); AT(184, "Platz 4: Spieler 2", front_turn() == 2); TAQ(186, DPAD_RIGHT); TAQ(194, A); TAQ(202, A);
    AT(210, "Weltkarte", front_screen() == F_WORLD && g_team[0] == 1 && g_team[1] == 2 && g_team[2] == 4 && g_team[3] == 5 && g_own[0] == 1 && g_own[1] == 2 && g_own[2] == 1 && g_own[3] == 2);
    TAP(240, DPAD_UP); TAP(250, A); AT(258, "Einsatzbericht", front_screen() == F_BRIEF); TAP(300, A); AT(310, "jeder auf seinem Platz", front_screen() == F_NONE && W.active == 0 && slot_of(2) == 1 && others() == 1 && s_mode == 0);
    if (t == 312) W.monmode = MON_PEACE;
    AT(314, "jede Begleitfigur hat ihren Anfuehrer", g_leads[2] < 0 && g_leads[3] == 1);
    if (t == 320) { x0 = W.ch[0].x; y0 = W.ch[0].y; for (int d = 0; d < 4; d++) { float w = d * 1.5707963f, l = 0; while (l < 9 && ray_free(&W, W.ch[1].x, W.ch[1].y, W.ch[1].z + .4f, W.ch[1].x + sinf(w) * (l + .5f), W.ch[1].y - cosf(w) * (l + .5f), W.ch[1].z + .4f)) l += .5f; if (!d || l > yaw) { yaw = l; a->yaw = w; } } W.ch[1].yaw = a->yaw; SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 560) { SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTY, 0); }
    if (t == 660) { float d1 = hypotf(W.ch[3].x - W.ch[1].x, W.ch[3].y - W.ch[1].y), far_ = hypotf(W.ch[1].x - x0, W.ch[1].y - y0); printf("   Spieler 2 ist %.1f Felder weg, seine Begleitfigur %.1f von ihm\n", far_, d1); check(a, "sie folgt Spieler 2, nicht Spieler 1", far_ > 3 && d1 < 3); check(a, "die von Spieler 1 bleibt bei ihm", hypotf(W.ch[2].x - W.ch[0].x, W.ch[2].y - W.ch[0].y) < 4); }
    TAQ(670, RIGHTSHOULDER); AT(678, "RB: Spieler 2 wechselt in seinem Paar", slot_of(2) == 3 && g_leads[1] == 3); TAQ(680, RIGHTSHOULDER); AT(688, "und wieder zurueck", slot_of(2) == 1); TAP(690, RIGHTSHOULDER); AT(698, "RB: Spieler 1 wechselt in seinem", W.active == 2); TAP(700, LEFTSHOULDER); AT(708, "und wieder zurueck", W.active == 0);
    if (t == 712) { for (int i = 0; i < 4; i++) W.ch[i].order = O_FOLLOW; } TAQ(715, B); AT(724, "B von Spieler 2: nur seine haelt", W.ch[3].order == O_HOLD && W.ch[2].order == O_FOLLOW);
    if (t == 730) SDL_JoystickSetVirtualButton(a->more[0], B(B), 1); if (t == 748) SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTX, -32000); if (t == 752) { s_by = 2; check(a, "Spieler 2 hat ein eigenes Rad", s_cmds[2].on && !s_cmds[1].on && cmd_sel() == 6); s_by = 1; SDL_JoystickSetVirtualButton(a->more[0], B(B), 0); } if (t == 760) SDL_JoystickSetVirtualAxis(a->more[0], SDL_CONTROLLER_AXIS_LEFTX, 0);
    AT(765, "sein Befehl FOLGEN kommt an", W.ch[3].order == O_FOLLOW);
    TAQ(770, START); AT(776, "auch Spieler 2 kann anhalten", front_screen() == F_PAUSE); for (int k = 0; k < 5; k++) TAP(780 + k * 8, DPAD_DOWN); TAP(824, A); AT(830, "Wer spielt wen?", front_screen() == F_WHO && front_behind());
    TAP(832, DPAD_RIGHT); TAP(840, A); AT(846, "fremde Figur laesst sich nicht nehmen", g_own[1] == 2); TAQ(850, A); AT(856, "freigegeben", g_own[1] == 0); TAP(860, A); AT(866, "jetzt genommen", g_own[1] == 1); TAP(870, START);
    AT(878, "weiter mit neuer Verteilung", front_screen() == F_NONE && W.active == 0 && slot_of(2) == 3 && g_leads[1] < 0 && !W.ch[1].dead);
    if (t == 890) { x0 = W.ch[3].x; y0 = W.ch[3].y; o0 = W.L.num; check(a, "Hintergrundklang an", snd_atmos() >= 0); } TAP(892, START); AT(898, "in der Pause still", snd_atmos() < 0); for (int k = 0; k < 8; k++) TAP(900 + k * 8, DPAD_DOWN); TAP(966, A);
    AT(974, "Hauptmenue, still", front_screen() == F_TITLE && snd_atmos() < 0); AT(975, "Weiterspielen steht oben", front_spot(0, 5, &q, &u)); if (t == 976) { W.ch[3].x = 1; W.ch[3].y = 1; memset(g_own, 0, sizeof g_own); g_players = 1; }
    TAP(980, A); AT(990, "Weiterspielen: dieselbe Stelle", front_screen() == F_NONE && W.L.num == o0 && hypotf(W.ch[3].x - x0, W.ch[3].y - y0) < .3f); AT(991, "dieselben Spieler", g_players == 2 && g_own[0] == 1 && g_own[1] == 1 && g_own[2] == 1 && g_own[3] == 2 && slot_of(2) == 3 && W.active == 0); AT(1000, "Klang wieder an", snd_atmos() >= 0);
    TAP(1010, START); for (int k = 0; k < 7; k++) TAP(1020 + k * 8, DPAD_DOWN); TAP(1078, A); AT(1086, "Einsatz abgebrochen: Weltkarte", front_screen() == F_WORLD); TAP(1090, B); for (int k = 0; k < 6; k++) TAP(1100 + k * 8, DPAD_DOWN); TAP(1150, A); AT(1158, "Hauptmenue", front_screen() == F_TITLE);
    TAP(1162, A); AT(1170, "Weiterspielen fuehrt jetzt auf die Weltkarte", front_screen() == F_WORLD && g_game.place == 13 && g_players == 2);
    if (t == 1175) { front_open(F_BRIEF); } if (t == 1180) { g_game.dest = 7; unplug(a->more[0]); a->more[0] = NULL; } TAP(1200, A); AT(1215, "ohne Spieler 2 fuehrt Spieler 1 alle", front_screen() == F_NONE && others() == 0 && g_leads[3] < 0); if (t == 1216) W.monmode = MON_PEACE;
    if (t == 1220) a->more[0] = plug(); AT(1235, "kommt er wieder, bekommt er seine Figur", slot_of(2) == 1 && others() == 1);
    return t < 1240;
    #undef B
    #undef TAP
    #undef TAQ
    #undef AT
}
#ifndef __ANDROID__
/* everything at random: keys, mouse, fingers, controllers that come and go, window sizes, missions won, lost, saved and loaded */
static bool wildtest(Auto *a)
{
    static const SDL_Keycode K[] = { SDLK_RETURN, SDLK_RETURN, SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_SPACE, SDLK_BACKSPACE, SDLK_TAB, SDLK_e, SDLK_r, SDLK_x, SDLK_q, SDLK_v, SDLK_n, SDLK_b, SDLK_f, SDLK_t, SDLK_g, SDLK_l, SDLK_m, SDLK_c, SDLK_i,
        SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_PLUS, SDLK_MINUS, SDLK_PAGEUP, SDLK_PAGEDOWN, SDLK_HOME, SDLK_F1, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10 };
    if (!a->f && getenv("WURF")) for (int i = atoi(getenv("WURF")) * 7919; i > 0; i--) frnd();
    if (s_nettest && net_mode() != NET_HOST) net_open();
    static int seen[F_COUNT], wins, losses; const int t = a->f++, scr = front_screen(); int w, h; SDL_Window *win = SDL_GL_GetCurrentWindow(); SDL_GL_GetDrawableSize(win, &w, &h);
    #define ODDS(P) (frnd() < (P))
    if (scr >= 0 && scr < F_COUNT) seen[scr]++;
    SDL_Event e; memset(&e, 0, sizeof e);
    if (ODDS(.12f)) { e.type = ODDS(.6f) ? SDL_KEYDOWN : SDL_KEYUP; e.key.keysym.sym = K[(int)(frnd() * (sizeof K / sizeof *K)) % (sizeof K / sizeof *K)]; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (scr == F_NONE && ODDS(.004f)) front_open(F_PAUSE);
    if (scr != F_NONE && ODDS(.25f)) { static const SDL_Keycode M[] = { SDLK_RETURN, SDLK_RETURN, SDLK_UP, SDLK_DOWN, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT }; e.type = SDL_KEYDOWN; e.key.keysym.sym = M[(int)(frnd() * 7) % 7]; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (scr != F_NONE && ODDS(.02f)) { e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (ODDS(.04f)) { e.type = ODDS(.5f) ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; e.button.button = 1 + (int)(frnd() * 3) % 3; e.button.x = (int)(frnd() * w); e.button.y = (int)(frnd() * h); if (ODDS(.3f)) e.button.which = SDL_TOUCH_MOUSEID; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (ODDS(.05f)) { e.type = SDL_MOUSEMOTION; e.motion.x = (int)(frnd() * w); e.motion.y = (int)(frnd() * h); e.motion.xrel = (int)(frnd() * 400) - 200; e.motion.yrel = (int)(frnd() * 200) - 100; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (ODDS(.02f)) { e.type = SDL_MOUSEWHEEL; e.wheel.y = ODDS(.5f) ? 1 : -1; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    if (ODDS(.10f)) finger(1 + (int)(frnd() * 12) % 12, (int)(frnd() * 3) % 3, frnd(), frnd());
    if (ODDS(.005f)) { e.type = SDL_WINDOWEVENT; e.window.event = ODDS(.5f) ? SDL_WINDOWEVENT_FOCUS_LOST : SDL_WINDOWEVENT_FOCUS_GAINED; SDL_PushEvent(&e); memset(&e, 0, sizeof e); }
    for (int k = 0; k < 4; k++) {
        SDL_Joystick **j = k ? &a->more[k - 1] : &a->j;
        if (k && !s_nettest && ODDS(.002f)) { if (*j) { unplug(*j); *j = NULL; } else *j = plug(); }
        if (!*j) continue;
        if (ODDS(.12f)) SDL_JoystickSetVirtualButton(*j, (int)(frnd() * SDL_CONTROLLER_BUTTON_MAX) % SDL_CONTROLLER_BUTTON_MAX, ODDS(.45f));
        if (ODDS(.04f)) SDL_JoystickSetVirtualAxis(*j, (int)(frnd() * SDL_CONTROLLER_AXIS_MAX) % SDL_CONTROLLER_AXIS_MAX, (Sint16)(frnd() * 65535 - 32768));
    }
    if (ODDS(.002f)) SDL_SetWindowSize(win, 200 + (int)(frnd() * 2600), 160 + (int)(frnd() * 1500));
    if (scr == F_NONE && W.goal) {                      /* missions come to an end now and then */
        if (ODDS(.001f)) { for (int i = 0; i < 4; i++) if (!W.ch[i].dead) { W.ch[i].exited = true; W.nexit++; } wins++; }
        if (ODDS(.0007f)) { W.timeleft = .01f; losses++; }
        if (ODDS(.0007f)) { for (int i = 0; i < 4; i++) W.ch[i].dead = true; losses++; }
    }
    for (int i = 0; i < 4 && scr == F_NONE; i++) { const Char *c = &W.ch[i]; if (!isfinite(c->x + c->y + c->z + c->yaw + c->pitch) || c->fitness < 0 || c->fitness > 65535) { printf("Bild %d: Figur %d ungueltig (%f %f %f, Gesundheit %d)\n", t, i, c->x, c->y, c->z, c->fitness); a->fail++; return false; } }
    if (W.active < 0 || W.active > 3) { printf("Bild %d: aktive Figur %d\n", t, W.active); a->fail++; return false; }
    { const GLenum g = glGetError(); if (g) { printf("Bild %d: GL-Fehler %x auf Seite %d\n", t, g, scr); a->fail++; } }
    if (t + 1 < a->len) return true;
    printf("Zufallsspieler: %d Bilder, gewonnen %d, verloren %d; Bilder je Seite:", t + 1, wins, losses); for (int i = 0; i < F_COUNT; i++) printf(" %d", seen[i]); printf("\n");
    #undef ODDS
    return false;
}
#endif
/* two programs on one machine: --netzhost opens its game and stands still, --netzgast <address> joins, walks, shoots, turns, gives orders, changes the figure and looks into the bag */
static const char *s_netaddr;
/* --netzmenue <guests>: signing on, team, map, briefing, mission, who plays whom, results, with one more controller at the host; the guests run --netzwahl <address> and choose for themselves */
static struct { SDL_Joystick *j; int b, t; } s_down[8];
static void push(SDL_Joystick *j, int b) { for (int i = 0; i < 8; i++) if (!s_down[i].t) { s_down[i].j = j; s_down[i].b = b; s_down[i].t = 4; SDL_JoystickSetVirtualButton(j, b, 1); return; } }
static void unpress(void) { for (int i = 0; i < 8; i++) if (s_down[i].t && !--s_down[i].t) SDL_JoystickSetVirtualButton(s_down[i].j, s_down[i].b, 0); }
static void tapat(int kind, int val) { float x = 0, y = 0; if (!front_spot(kind, val, &x, &y)) return; SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.which = SDL_TOUCH_MOUSEID; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)x; e.button.y = (int)y; SDL_PushEvent(&e); }
static bool choose(SDL_Joystick *j, int me, int f)  /* somebody's turn in the team selection: a few to the right, then take it; on if it is taken already */
{
    static int was = -1, n, wait; static int moved[5];
    if (front_turn() != me) { if (was == me) was = -1; return false; }
    if (was != me) { was = me; n = 0; wait = f + 12; moved[me] = me; }
    if (f < wait) return true;
    static int undo; if (getenv("HG_ZURUECK") && me > 1 && undo < 2) { undo++; wait = f + 30; if (getenv("HG_FINGER")) tapat(2, 0); else push(j, SDL_CONTROLLER_BUTTON_B); return true; }         /* must not throw out what somebody else has chosen */
    if (getenv("HG_FINGER")) { wait = f + 30; if (n++ % 2 == 0) tapat(1, n == 1 ? 3 : 1); else tapat(3, 0); return true; }        /* a face three places away, then the bright one */
    wait = f + 9;
    if (n < moved[me]) { n++; push(j, SDL_CONTROLLER_BUTTON_DPAD_RIGHT); } else { push(j, SDL_CONTROLLER_BUTTON_A); n = moved[me] - 1; wait = f + 24; }
    return true;
}
static bool menuhost(Auto *a, int f)
{
    static int st, since, total, want; static bool ok_; char n[80];
    SDL_Joystick *one = a->j, *two = a->more[0]; const int scr = front_screen();
    static const char *late; if (!f) late = getenv("HG_SPAET");                 /* the guest is there before the new game, or comes during the team selection or the briefing; player 1 never asks for a second player */
    if (late && !strcmp(late, "vorher") && !f) net_open();
    if (late && st == 0 && !strcmp(late, "vorher") && !net_guests()) { since = 0; if (f < 600) return true; }
    if (!f) { want = atoi(s_netaddr); const bool more = want < 3 && !getenv("HG_ALLEIN") && !late; total = want + 1 + more; if (more) a->more[0] = plug(); }
    unpress(); since++;
    #define GO(S) do { st = (S); since = 0; } while (0)
    #define EVERY(N) (since % (N) == (N) - 1)
    if (f > 5400) { snprintf(n, sizeof n, "haengt in Stufe %d, Seite %d", st, scr); check(a, n, false); return false; }
    switch (st) {
    case 0: if (since < 20) break; if (scr == F_TITLE || scr == F_KIND) { if (EVERY(12)) push(one, SDL_CONTROLLER_BUTTON_A); } else if (scr == F_PLAYERS) GO(1); break;
    case 1: if (late) {
            if (scr == F_PLAYERS && EVERY(12)) { push(one, SDL_CONTROLLER_BUTTON_A); }
            if (!strcmp(late, "vorher") ? scr == F_JOIN : scr == F_TEAM) { if (!strcmp(late, "vorher")) check(a, "verbundener Spieler zaehlt mit", g_players == 2); GO(2); since = 100; }
            break;
        }
        if (scr == F_JOIN) { check(a, "Anzahl Spieler gewaehlt", g_players == total); GO(2); } else if (EVERY(10)) { const int k = g_pads < 1 ? 1 : g_pads; static int down; if (k + down < total) { down++; push(one, SDL_CONTROLLER_BUTTON_DPAD_DOWN); } else push(one, SDL_CONTROLLER_BUTTON_A); } break;
    case 2: if (getenv("HG_WELT")) {                    /* the guests come by a code, HG_WELT = file that carries it */
            if (getenv("HG_MUESSIG") && since == 4) plug();                                     /* a controller that only lies there must not count as a player */
            if (since == 10) { if (getenv("HG_FINGER")) tapat(FS_INET, 0); else push(one, SDL_CONTROLLER_BUTTON_X); }
            static bool told; if (*net_code() && !told) { told = true; FILE *c = fopen(getenv("HG_WELT"), "w"); if (c) { fputs(net_code(), c); fclose(c); } check(a, "X holt einen Code", strlen(net_code()) == 6); printf("   Code nach %d Bildern\n", since); }
            if (net_worldfail()) { printf("   %s\n", net_note()); check(a, "Code", false); return false; }
            if (since == 24 && two) push(two, SDL_CONTROLLER_BUTTON_A);
            if (scr == F_TEAM) { remove(getenv("HG_WELT")); int c = 0; for (int p = 1; p < 5; p++) c += g_here[p]; check(a, "alle angemeldet", c == total); GO(3); }
            break;
        }
        if (late) {
            if (scr == F_TEAM && !strcmp(late, "team") && net_mode() != NET_HOST) { static int n_; if (EVERY(25)) { if (n_ < 4) push(one, n_++ & 1 ? SDL_CONTROLLER_BUTTON_DPAD_RIGHT : SDL_CONTROLLER_BUTTON_A); else net_open(); } }
            if (scr == F_TEAM && !strcmp(late, "bericht")) { static int got; if (EVERY(16)) { if (got++ & 1) push(one, SDL_CONTROLLER_BUTTON_DPAD_RIGHT); else push(one, SDL_CONTROLLER_BUTTON_A); } }
            if (scr == F_WORLD) { GO(4); } else if (scr == F_TEAM && g_here[2]) { check(a, "zwei Spieler, jeder zwei Figuren", g_players == 2 && g_own[0] == 1 && g_own[1] == 2 && g_own[2] == 1 && g_own[3] == 2); total = 2; GO(3); }
            if (f > 1500) { check(a, "Gast kommt dazu", false); return false; }
            break;
        }
        if (since == 10) push(one, SDL_CONTROLLER_BUTTON_Y); if (since == 20) check(a, "Y oeffnet das Netzwerk", net_mode() == NET_HOST); if (since == 24 && two) push(two, SDL_CONTROLLER_BUTTON_A);
        if (scr == F_TEAM) { int c = 0, far_ = 0; for (int p = 1; p < 5; p++) { c += g_here[p]; far_ += g_away[p]; } check(a, "alle angemeldet", c == total && far_ == want); GO(3); } break;
    case 3: { static int last_ = 1, turns; if (scr == F_TEAM && front_turn() != last_) { last_ = front_turn(); turns++; } if (scr == F_WORLD) check(a, "jeder Platz genau einmal gewaehlt", turns == 4); }
        if (choose(one, 1, f)) break; for (int i = 0; i < 4; i++) if (two && s_pads[i].c && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(isfar(i) ? NULL : s_pads[i].c)) == SDL_JoystickInstanceID(two) && choose(two, s_pads[i].num, f)) return true;
        if (!front_turn() && scr == F_TEAM && EVERY(30)) push(one, SDL_CONTROLLER_BUTTON_A);
        if (scr == F_WORLD) { bool dif = true; for (int i = 0; i < 4; i++) for (int k = 0; k < i; k++) dif &= g_team[i] != g_team[k]; printf("   Team %d %d %d %d, gehoert Spieler %d %d %d %d\n", g_team[0], g_team[1], g_team[2], g_team[3], g_own[0], g_own[1], g_own[2], g_own[3]); check(a, "vier verschiedene Figuren", dif); GO(4); } break;
    case 4: if (since == 40) push(one, SDL_CONTROLLER_BUTTON_DPAD_UP); if (since == 60) push(one, SDL_CONTROLLER_BUTTON_A); if (scr == F_BRIEF) GO(5); break;
    case 5: if (late && !strcmp(late, "bericht")) {
            static int was; if (since == 30) net_open();
            if (scr == F_WHO) { if (!was) { was = 1; check(a, "Bericht: Wer spielt wen geht auf", g_here[2]); } if (g_own[2] == 2 || g_own[1] == 2) { if (EVERY(60)) push(one, SDL_CONTROLLER_BUTTON_START); } else if (since > 900) { check(a, "Gast nimmt sich eine Figur", false); return false; } }
            if (was && scr == F_BRIEF && EVERY(60)) { total = 2; push(one, SDL_CONTROLLER_BUTTON_A); }
            if (scr == F_NONE) { W.monmode = MON_PEACE; check(a, "Gast hat sich eine Figur genommen", g_own[1] == 2 || g_own[2] == 2); GO(6); }
            if (since > 1500) { check(a, "Gast kommt dazu", false); return false; }
            break;
        }
        if (since == 60) push(one, SDL_CONTROLLER_BUTTON_A); if (scr == F_NONE) { W.monmode = MON_PEACE; GO(6); } break;
    case 6: if (since < 240) break; { bool each = true; for (int i = 0; i < 4; i++) if (s_pads[i].c && i != s_p1 && !(getenv("HG_MUESSIG") && !isfar(i))) each &= s_pads[i].ch >= 0 && g_own[s_pads[i].ch] == s_pads[i].num; check(a, "jeder spielt seine Figur", each && others() == total - 1); } push(one, SDL_CONTROLLER_BUTTON_START); GO(7); break;
    case 7: if (scr != F_WHO) { static int down; if (scr == F_PAUSE && EVERY(9)) { if (down < 5) { down++; push(one, SDL_CONTROLLER_BUTTON_DPAD_DOWN); } else push(one, SDL_CONTROLLER_BUTTON_A); } break; }
        ok_ = true; if (since < 220) break; push(one, SDL_CONTROLLER_BUTTON_START); GO(8); break;
    case 8: if (scr == F_WHO && EVERY(40)) push(one, SDL_CONTROLLER_BUTTON_START); if (scr != F_NONE || since < 60) break; { bool each = ok_; printf("   danach gehoert Spieler %d %d %d %d\n", g_own[0], g_own[1], g_own[2], g_own[3]); for (int i = 0; i < 4; i++) if (s_pads[i].c && i != s_p1 && !(getenv("HG_MUESSIG") && !isfar(i))) each &= s_pads[i].ch >= 0 && g_own[s_pads[i].ch] == s_pads[i].num; check(a, "nach Wer spielt wen: jeder die seine", each); } GO(9); break;
    case 9: if (since < 120) break; for (int c = 0; c < 4; c++) W.ch[c].exited = W.ch[c].dead ? 0 : 1; front_end(&W, true); check(a, "Ergebnis", front_screen() == F_DONE || front_screen() == F_OUTRO); GO(10); break;
    case 10: if (since == 90) push(one, SDL_CONTROLLER_BUTTON_A); if (scr == F_WORLD && since > 160) { check(a, "zurueck auf der Karte", true); return false; } break;
    }
    return true;
    #undef GO
    #undef EVERY
}
static bool menuguest(Auto *a, int f)
{
    static bool seen[F_COUNT], up, mission; static int me, gone, wait, moves, t, mate = -1, o0; const int scr = front_screen();
    unpress();
    if (getenv("HG_WELT")) {
        static char code[8]; static int typed, again; FILE *c = !up && !*code && f % 20 == 5 ? fopen(getenv("HG_WELT"), "r") : NULL;
        if (c) { if (fscanf(c, "%7s", code) != 1 || strlen(code) != 6) *code = 0; fclose(c); if (*code) { front_open(F_CODE); typed = 0; again++; } }
        if (*code && !up && typed < 6 && f % 5 == 0 && getenv("HG_FINGER")) { const int d = code[typed++] - '0'; tapat(0, d ? d - 1 : 10); }
        else if (*code && !up && typed < 6 && f % 5 == 0) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = code[typed++]; SDL_PushEvent(&k); }
        if (*code && !up && typed == 6 && !guest() && f % 50 == 49) { printf("   %s\n", net_note()); if (again > 2 || getenv("HG_EINMAL")) { check(a, "Verbindung mit Code", false); return false; } *code = 0; }
    } else if (!guest() && !up && f % 40 == 5) { front_open(F_NET); net_join(s_netaddr); }
    if (net_up()) { up = true; gone = 0; } else gone++;
    if (s_mirrored) { seen[scr] = true; if (g_me > 1) me = g_me; }
    if (scr == F_NONE && g_seen.on && ++t == 12) { for (int i = 0; i < 4; i++) if (commandable(i)) mate = i; if (mate >= 0) { o0 = W.ch[mate].order; push(a->j, SDL_CONTROLLER_BUTTON_B); } else printf("   kein eigener Begleiter\n"); }
    if (mate >= 0 && t > 12 && scr == F_NONE && g_seen.on) {
        static double since; static bool told; if (!since) since = net_clock();
        const bool does = g_leads[mate] == W.active && W.ch[mate].order != o0;
        if (!told && (does || net_clock() - since > 3)) { told = true; check(a, "Begleiter gehoert zu ihm und gehorcht", does); printf("   Befehl hin und zurueck: %.0f ms\n", (net_clock() - since) * 1000); }
    }
    if (scr == F_NONE && g_seen.on) { mission = true; if (f % 50 == 0) axis(a, SDL_CONTROLLER_AXIS_RIGHTX, f % 100 ? 20000 : 0); }
    if (s_mirrored && scr == F_TEAM && g_me > 1) choose(a->j, g_me, f);
    if (s_mirrored && scr == F_WHO && moves < 2 && f > wait) { wait = f + 25; push(a->j, mate >= 0 || moves ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_DPAD_RIGHT); moves += mate >= 0 ? 2 : 1; }
    if ((up && gone > 60) || f > 5600) {
        check(a, "war dabei", up); check(a, "eigener Platz", me > 1); const char *l = getenv("HG_SPAET"); const bool b_ = l && !strcmp(l, "bericht");
        check(a, "Anmeldung, Team, Karte, Bericht gesehen", (seen[F_JOIN] || l) && (b_ || (seen[F_TEAM] && seen[F_WORLD])) && seen[F_BRIEF]);
        check(a, "Wer spielt wen und Ergebnis gesehen", seen[F_WHO] && (seen[F_DONE] || seen[F_OUTRO])); check(a, "im Einsatz", mission); check(a, "Welt immer gleich", s_same > 100 && !s_differ); check(a, "nichts vom Gastgeber bleibt", g_game.kind == G_TEST && g_players == 1 && !s_mirrored);
        printf("   Spieler %d, %d Bilder verglichen, %d verschieden, %s\n", me, s_same + s_differ, s_differ, net_note()); return false;
    }
    return true;
}
static bool nettest(Auto *a)
{
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    #define TAP(T, K) do { if (t == (T)) hold(a, B(K), true); if (t == (T) + 4) hold(a, B(K), false); } while (0)
    static double next; static int t, who = -1, ammo, o0, left, d0; static float x, y, yaw; static bool in;
    const double now = net_clock(); const int f = a->f++;
    if (next < now - .1) next = now;
    next += 1 / 60.; if (next > now) net_sleep((int)((next - now) * 1000));
    if (s_nettest == 5) return menuhost(a, f);
    if (s_nettest == 6) return menuguest(a, f);
    if (s_nettest == 4) {                           /* --netzfeldzug <guests>: from map to map; does everybody keep the figure? */
        static const int DEST[5] = { 7, 1, 2, 18, 3 }; static int step, since, had[GUESTS], hadnum[GUESTS], act, ok = 1; static Char own_[4]; const int want = atoi(s_netaddr);
        if (!f) { W.monmode = MON_PEACE; net_open(); static const int STD[4] = { 1, 2, 6, 7 }; memset(&g_game, 0, sizeof g_game); g_game.kind = G_CAMPAIGN; memcpy(g_game.team, STD, sizeof STD); memcpy(g_team, STD, sizeof STD); g_game.dest = g_game.place = DEST[0]; play(true); W.active = 1; front_open(F_NONE); }
        int here = 0; for (int g = 0; g < GUESTS; g++) here += s_farpad[g] >= 0 && s_pads[s_farpad[g]].ch >= 0;
        since++;
        if (step == 0 && here == want && since > 60) { for (int g = 0; g < want; g++) { had[g] = s_pads[s_farpad[g]].ch; hadnum[g] = s_pads[s_farpad[g]].num; } act = W.active; printf("   Gastgeber Figur %d, Gaeste %d %d %d\n", act, had[0], want > 1 ? had[1] : -1, want > 2 ? had[2] : -1); step = 1; since = 0; }
        else if (step > 0 && step % 2 == 1 && since > 60) {                                       /* everybody has found something and leaves: the real end of a mission */
            for (int c = 0; c < 4; c++) { Char *q = &W.ch[c]; int n = 0; while (n < BAG && q->bag[n].id) n++; if (n < BAG) q->bag[n] = (Slot){ (uint8_t)(16 + c + step), (uint8_t)(3 + c), (uint8_t)(5 + step), 0 }; q->experience += 100 * (c + 1) + step; items_weigh(q); own_[c] = *q; q->exited = q->dead = true; }
            front_end(&W, true); step++; since = 0;
        }
        else if (step > 0 && step % 2 == 0 && since == 30) front_open(F_WORLD);
        else if (step > 0 && step % 2 == 0 && since > 90) { g_game.dest = DEST[step / 2]; front_open(F_NONE); if (!play(true)) ok = 0; step++; since = 0; }
        else if (step > 1 && step % 2 == 1 && since == 40) {
            char n[60]; bool same = here == want && W.active == act; for (int g = 0; g < want; g++) same &= s_farpad[g] >= 0 && s_pads[s_farpad[g]].ch == had[g] && s_pads[s_farpad[g]].num == hadnum[g];
            snprintf(n, sizeof n, "Karte %d: jeder seine Figur", W.L.num); check(a, n, same);
            for (int c = 0; c < 4; c++) { const Char *q = &W.ch[c], *o = &own_[c]; bool kept = q->experience == o->experience && q->hand.id == o->hand.id && q->hand.ammo == o->hand.ammo; int things = 0; for (int k = 0; k < BAG; k++) { things += o->bag[k].id != 0; kept &= q->bag[k].id == o->bag[k].id && q->bag[k].ammo == o->bag[k].ammo && q->bag[k].dmg == o->bag[k].dmg; }
                snprintf(n, sizeof n, "   %s behaelt %d Dinge, Erfahrung %d", W.ch[c].name, things, q->experience); check(a, n, kept && things > 0); } if (step == 9) return false;
        }
        if (f > 3600) { check(a, "alle Gaeste da", false); return false; }
        (void)ok; return true;
    }
    if (s_nettest == 1) {
        static int fig = -1, seated = -1;
        if (seated >= 0 && f == seated + 60) check(a, "Blick bleibt beim Zuteilen", fabsf(remainderf(W.ch[fig].yaw - yaw, 6.2831853f)) < .01f);      /* the guest's keys from before he knew his figure turned it to the north */
        if (!f) { W.monmode = MON_PEACE; check(a, "Spiel geoeffnet", net_open()); }
        if (!in && net_guests() && s_farpad[0] >= 0 && s_pads[s_farpad[0]].ch >= 0) {
            in = true; seated = f; fig = s_pads[s_farpad[0]].ch; x = W.ch[fig].x; y = W.ch[fig].y; yaw = W.ch[fig].yaw; o0 = W.ch[fig].hand.ammo;
            for (int c = 0; c < 4; c++) if (!player_of(c)) { g_own[c] = s_pads[s_farpad[0]].num; break; }            /* one companion for him */
        }
        if (in && !left && !net_guests()) {
            left = f; check(a, "Gast weg: Figur gehoert wieder zum Team", others() == 0 && player_of(fig) == 0); check(a, "Figur des Gastes ist gelaufen", hypotf(W.ch[fig].x - x, W.ch[fig].y - y) > .4f || W.ch[fig].kills); printf("   gesendet: %d Bilder, im Mittel %d Byte\n", g_syncframes, g_syncframes ? g_syncbytes / g_syncframes : 0);
        }
        if (f > 3600 && !in) { check(a, "ein Gast kommt", false); return false; }
        return !left || f < left + 30;
    }
    if (getenv("HG_SUCHE") && !f) front_open(F_NET);
    if (getenv("HG_SUCHE")) { const NetGame *g; net_search(); const int n = net_games(&g); if (f % 60 == 59) printf("   Suche: %d Spiele, gesperrt %d %s\n", n, net_barred(), n ? g[0].addr : ""); fflush(stdout); return f < atoi(getenv("HG_SUCHE")) * 60; }          /* only looks around */
    if (!f) check(a, "Verbindung begonnen", net_join(s_netaddr));
    if (s_nettest == 3) {                           /* --netzmit <address>: presses anything as long as the host is there, through all his missions */
        static const int AX_[4] = { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_TRIGGERRIGHT }, BU[9] = { B(A), B(B), B(X), B(Y), B(LEFTSHOULDER), B(RIGHTSHOULDER), B(DPAD_UP), B(DPAD_DOWN), B(DPAD_RIGHT) };
        static int maps, was; static bool seen;
        if (W.L.num != was && g_seen.on) { was = W.L.num; maps++; }
        seen |= net_up();
        if (front_screen() == F_NONE && f % 9 == 0 && !getenv("HG_STILL")) { axis(a, AX_[(int)(frnd() * 4) & 3], (int)(frnd() * 65000) - 32500); hold(a, BU[(int)(frnd() * 9) % 9], frnd() < .4f); }
        unpress();
        if (!getenv("HG_STILL") && f % 7 == 0 && s_mirrored) push(a->j, frnd() < .4f ? B(A) : frnd() < .7f ? B(DPAD_RIGHT) : frnd() < .9f ? B(DPAD_LEFT) : B(B));
        if (f % 25 == 0 && !s_mirrored && front_screen() == F_PAUSE) push(a->j, B(B));
        static int gone; gone = net_up() ? 0 : gone + 1;
        if (seen && !guest() && gone % 60 == 59) net_join(s_netaddr);         /* the host may have closed and opened his game */
        if (f > 20000 || gone > 600 || (!seen && f > 1800)) { check(a, "war dabei", seen); check(a, "Welt immer gleich", s_same > 100 && !s_differ); printf("   %d Karten, %d Bilder verglichen, %d verschieden, %s\n", maps, s_same + s_differ, s_differ, net_note()); return false; }
        return true;
    }
    if (!g_seen.on || front_screen() != F_NONE) { if (in) { check(a, "Gastgeber noch da", false); return false; } if (f > 1800) { check(a, "Einsatz kommt an", false); printf("   %s\n", net_note()); return false; } return true; }
    if (!in) { in = true; printf("   im Einsatz nach %d Bildern, Figur %d\n", f, g_seen.you); }
    Char *c = &W.ch[W.active]; const int me = W.active; t++;
    if (t == 20) { who = me; x = c->x; y = c->y; check(a, "eigene Figur, Spieler 2", me >= 0 && g_seen.who[me] == 2 && mine(player_of(me))); check(a, "vier Figuren mit Namen", W.ch[0].name[0] && W.ch[3].name[0]); axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000); }
    if (t == 80) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    AT(95, "laeuft", hypotf(c->x - x, c->y - y) > .4f);
    if (t == 100) { yaw = c->yaw; axis(a, SDL_CONTROLLER_AXIS_RIGHTX, 32000); } if (t == 112) axis(a, SDL_CONTROLLER_AXIS_RIGHTX, 0);
    AT(130, "dreht sich, auch beim Gastgeber", fabsf(remainderf(c->yaw - yaw, 6.28318f)) > .2f && fabsf(remainderf(sync_yaw(me) - c->yaw, 6.28318f)) < .01f);
    if (t == 135) { d0 = 0; for (int i = 0; i < MAXDECAL; i++) d0 += g_decal[i].size > 0; c->pitch = -.7f; ammo = c->hand.ammo; o0 = 0; for (int b = 0; b < 3; b++) for (int i = 0; i < 32; i++) o0 += snd_count[b][i]; axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767); } if (t == 165) axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    if (t == 185) { int n = 0; for (int b = 0; b < 3; b++) for (int i = 0; i < 32; i++) n += snd_count[b][i]; check(a, "schiesst", c->hand.ammo < ammo); check(a, "hoert es", n > o0); check(a, "sieht Funken und Huelsen", W.nshell > 0); { int nd = 0; for (int i = 0; i < MAXDECAL; i++) nd += g_decal[i].size > 0; int egg = -1; for (float q = .1f; q < 40 && egg < 0; q += .02f) { const float X = c->x + sinf(c->yaw) * q, Y = c->y - cosf(c->yaw) * q; const int x_ = (int)floorf(X), y_ = (int)floorf(Y), z_ = (int)floorf(c->z + .3f); if (!in3(x_, y_, z_) || solidpt(&W, X, Y, c->z + EYEH)) break; if ((W.L.c[idx3(x_, y_, z_)] & M_AUX) == C_AUX && hypotf(X - x_ - .5f, Y - y_ - .5f) < .27f) egg = idx3(x_, y_, z_); }
            if (nd <= d0 && egg >= 0) printf("   ein Ei in der Schusslinie faengt die Kugeln\n"); else check(a, "sieht die Einschuesse", nd > d0); } }
    if (t == 190) { left = -1; for (int i = 0; i < 4; i++) if (commandable(i)) left = i; o0 = left >= 0 ? W.ch[left].order : -1; check(a, "ein Begleiter gehoert zu ihm", left >= 0); } TAP(192, B);
    AT(225, "Befehl kommt an", left >= 0 && W.ch[left].order != o0);
    TAP(230, Y); AT(255, "Inventar offen", c->win == WIN_STORE); TAP(260, B); AT(280, "Inventar zu", c->win == WIN_VIEW);
    TAP(285, RIGHTSTICK); AT(310, "Lampe an", c->lamp);
    TAP(320, RIGHTSHOULDER); AT(350, "andere Figur", me != who && g_seen.who[me] == 2);
    if (t == 420) { check(a, "Welt immer gleich", s_same > 200 && !s_differ); printf("   %d Bilder verglichen, %d verschieden, im Mittel %d Byte\n", s_same + s_differ, s_differ, g_syncframes ? g_syncbytes / g_syncframes : 0); return false; }
    return true;
    #undef B
    #undef AT
    #undef TAP
}
/* windows, map and the stick on the command wheel */
static void finger(int id, int what, float x, float y)            /* in parts of the picture */
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = what == 0 ? SDL_FINGERDOWN : what == 1 ? SDL_FINGERMOTION : SDL_FINGERUP; e.tfinger.fingerId = id; e.tfinger.x = x; e.tfinger.y = y; SDL_PushEvent(&e);
}
static void thumb(int id, int what, int b, Auto *a) { static float x, y; int w, h; SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &w, &h); if (!touch_spot(b, &x, &y) && what == 0) { printf("Taste %d fehlt\n", b); a->fail++; return; } finger(id, what, x / w, y / h); }
static bool fingertest(Auto *a)
{
    static float x0, y0, yaw, mt, mx; static int n0, mode0, other; static Monster *prey, *far_;
    Char *c = &W.ch[W.active];
    float x, y, q; int l, t = a->f++, w, h;
    SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &w, &h);
    #define AT(T, N, E) if (t == (T)) check(a, N, E)
    #define PRESS(T, B) if (t == (T)) thumb(7, 0, B, a); if (t == (T) + 3) thumb(7, 2, B, a)
    #define FIN(T, ID, WHAT, X, Y) if (t == (T)) finger(ID, WHAT, X, Y)
    if (t == 0) { s_mode = 2; W.monmode = MON_PEACE; for (int i = 0; i < 4; i++) W.ch[i].order = O_HOLD; float best = 0; const float from = c->yaw; for (int k = 0; k < 16; k++) { float d = .3f, an = from + k * .3927f; while (d < 5 && !solidpt(&W, c->x + sinf(an) * d, c->y - cosf(an) * d, c->z + .5f) && world_floor(&W, c->x + sinf(an) * d, c->y - cosf(an) * d, c->z + .1f) == c->z) d += .1f; if (d > best) { best = d; c->yaw = an; } } }      /* towards the longest free way */
    /* walking with the left thumb */
    FIN(2, 1, 0, .5f, .5f); FIN(5, 1, 2, .5f, .5f);                   /* the first tap only closes the help page */
    if (t == 10) { x0 = c->x; y0 = c->y; yaw = c->yaw; } FIN(10, 1, 0, .2f, .8f); for (int k = 0; k < 10; k++) FIN(11 + k, 1, 1, .2f, .8f - k * .018f);
    if (t == 60) { const float d = (c->x - x0) * sinf(yaw) - (c->y - y0) * cosf(yaw); check(a, "links schieben: laeuft vorwaerts", d > .5f); check(a, "und rennt, wenn man weit schiebt", hypotf(c->vx, c->vy) > 2.2f || d > 1.5f); }
    /* the left half never shoots: a second finger there that stays, and a tap there */
    if (t == 26) { c->hand = (Slot){ 25, 0, 60, 0 }; c->cool = c->reload = 0; n0 = c->hand.ammo; } FIN(27, 2, 0, .3f, .4f); FIN(50, 2, 2, .3f, .4f); FIN(52, 2, 0, .35f, .3f); FIN(55, 2, 2, .35f, .3f);
    AT(59, "links liegen lassen und antippen: kein Schuss", c->hand.ammo == n0);
    /* meanwhile the right thumb looks around */
    FIN(62, 2, 0, .7f, .6f); for (int k = 0; k < 10; k++) FIN(63 + k, 2, 1, .7f + k * .012f, .6f);
    AT(76, "rechts wischen: dreht sich dabei", remainderf(c->yaw - yaw, 6.2831853f) > .15f); if (t == 76) { x0 = c->x; y0 = c->y; n0 = c->hand.ammo; }
    FIN(77, 2, 2, .82f, .6f); FIN(78, 1, 2, .2f, .64f); AT(82, "kein Schuss beim Wischen", c->hand.ammo == n0); if (t == 100) { x0 = c->x; y0 = c->y; } AT(115, "losgelassen: bleibt stehen", hypotf(c->x - x0, c->y - y0) < .02f);
    /* a tap shoots at the crosshair as the mouse does, wherever the finger is: one monster under the crosshair, one under the finger */
    if (t == 120) { c->hand = (Slot){ 25, 0, 60, 0 }; c->cool = c->reload = 0; c->pitch = 0; float best = 0; for (int k = 0; k < 16; k++) { float d = .6f, an = k * .3927f; while (d < 3 && !solidpt(&W, c->x + sinf(an) * d, c->y - cosf(an) * d, c->z + .5f)) d += .1f; if (d > best) { best = d; c->yaw = an; } }
        for (int i = 0; i < W.nmon; i++) W.mon[i].on = false; const int at_ = idx3((int)c->x, (int)c->y, (int)(c->z + .3f)); prey = mon_add(&W, 79, at_); far_ = mon_add(&W, 79, at_); yaw = c->yaw; }
    if (t > 120 && t < 170 && prey && far_) { for (int k = 0; k < 2; k++) { Monster *m = k ? far_ : prey; const float an = yaw + .42f * k; m->on = true; m->x = m->fx = c->x + sinf(an) * 1.2f; m->y = m->fy = c->y - cosf(an) * 1.2f; m->z = c->z; m->t = 0; m->dur = 99; if (t == 121) m->hp = 65535; } if (t == 124) { n0 = c->hand.ammo; mt = prey->hp; mx = far_->hp; } }
    FIN(124, 3, 0, .72f, .55f); FIN(127, 3, 1, .728f, .56f); FIN(128, 3, 2, .728f, .56f);          /* the thumb rolls a little */
    AT(150, "antippen: Schuss faellt", c->hand.ammo < n0); AT(151, "trifft, was im Fadenkreuz ist", prey->hp < mt); AT(152, "und nicht, was unter dem Finger ist", far_->hp == mx); AT(153, "der Blick bleibt, wo er war", fabsf(remainderf(c->yaw - yaw, 6.2831853f)) < .01f);
    if (t == 156) n0 = c->hand.ammo; FIN(157, 3, 0, .72f, .55f); FIN(160, 3, 1, .73f, .567f); FIN(161, 3, 2, .73f, .567f); AT(166, "unruhiger Tipp: kein Schuss", c->hand.ammo == n0);
    if (t == 170) { prey->on = far_->on = false; n0 = c->hand.ammo; } FIN(172, 3, 0, .6f, .5f); AT(187, "kurz liegen lassen: noch kein Feuer", c->hand.ammo == n0); AT(220, "Finger bleibt liegen: Dauerfeuer", c->hand.ammo <= n0 - 5);
    for (int k = 1; k < 9; k++) FIN(221 + k, 3, 1, .6f + k * .012f, .5f); if (t == 221) n0 = c->hand.ammo; AT(233, "Wischen zielt dabei", remainderf(c->yaw - yaw, 6.2831853f) > .1f && c->hand.ammo < n0); FIN(234, 3, 2, .696f, .5f); if (t == 240) n0 = c->hand.ammo; AT(252, "losgelassen: Feuer aus", c->hand.ammo == n0);
    /* buttons */
    if (t == 255) { c->hand = (Slot){ 25, 0, 10, 0 }; memset(c->bag, 0, sizeof c->bag); c->bag[0] = (Slot){ item(25)[281], 0, 200, 0 }; c->bag[1] = (Slot){ 13, 0, 50, 0 }; for (int i = 2; i < 14; i++) c->bag[i] = (Slot){ 57, 0, 1, 0 }; c->bag[14] = (Slot){ 79, 0, 1, 0 }; c->bagpos = 0; }
    PRESS(260, TB_LOAD); AT(266, "Taste LADEN", c->reload > 0); PRESS(400, TB_GUN); AT(425, "Taste WAFFE", c->hand.id == 13);
    if (t == 430) n0 = c->lamp; PRESS(430, TB_LAMP); AT(436, "Taste LAMPE", c->lamp != (n0 != 0)); PRESS(440, TB_LAMP);
    if (t == 450) { mode0 = s_mode; } PRESS(450, TB_VIEW); AT(456, "Taste ANSICHT", s_mode != mode0); PRESS(460, TB_VIEW); PRESS(470, TB_VIEW); AT(492, "die vierte zeigt nur die eigene Figur", s_mode != 3 || s_cur[(W.active + 1) & 3].y + s_cur[(W.active + 1) & 3].h <= 0); PRESS(492, TB_VIEW); AT(498, "viermal: wieder wie zuvor", s_mode == mode0);
    PRESS(500, TB_BAG); AT(506, "Taste INVENTAR", c->win == WIN_STORE && c->bagpos == 0);
    FIN(510, 4, 0, .5f, .75f); for (int k = 1; k < 11; k++) FIN(510 + k, 4, 1, .5f, .75f - k * .03f); FIN(522, 4, 2, .5f, .45f); if (t == 530) { n0 = c->bagpos; check(a, "Liste folgt dem Finger", n0 >= 4 && n0 <= 6); c->fitness = 20000; l = c->hand.id; a->ammo = l; }
    PRESS(535, TB_EAT); AT(541, "Taste BENUTZEN isst", c->fitness > 20000 && c->hand.id == a->ammo); PRESS(545, TB_CLOSE); AT(551, "Taste ZU", c->win == WIN_VIEW);
    PRESS(555, TB_MAP); AT(561, "Taste KARTE", c->win == WIN_MAP); if (t == 565) win_mapstate(W.active, &x0, &y0, &mt, &l);
    FIN(570, 4, 0, .4f, .5f); for (int k = 1; k < 9; k++) FIN(570 + k, 4, 1, .4f - k * .015f, .5f); FIN(580, 4, 2, .28f, .5f); if (t == 584) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "ein Finger schiebt die Karte", x - x0 > .4f && fabsf(y - y0) < .05f); }
    FIN(590, 4, 0, .45f, .5f); FIN(590, 5, 0, .55f, .5f); for (int k = 1; k < 9; k++) { FIN(590 + k, 4, 1, .45f - k * .012f, .5f); FIN(590 + k, 5, 1, .55f + k * .012f, .5f); } FIN(600, 4, 2, .354f, .5f); FIN(600, 5, 2, .646f, .5f); if (t == 604) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "zwei Finger zoomen", q > mt * 1.4f); }
    PRESS(610, TB_UP); if (t == 616) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "Taste HOEHER", l == 1); } PRESS(620, TB_CLOSE); AT(626, "wieder im Spiel", c->win == WIN_VIEW);
    /* the team */
    if (t == 630) { other = 0; while (other == W.active || W.ch[other].dead) other++; for (int i = 0; i < 4; i++) W.ch[i].order = O_FOLLOW; } PRESS(632, TB_TEAM); AT(638, "Taste TEAM: alle warten", W.ch[other].order == O_HOLD);
    PRESS(645, TB_RALLY); AT(651, "Taste SAMMELN", W.ch[other].order == O_GATHER || W.ch[other].order == O_FOLLOW);
    if (t == 660) thumb(7, 0, TB_TEAM, a); if (t == 680 && touch_spot(TB_TEAM, &x, &y)) { check(a, "TEAM halten: Befehlsrad", s_cmd.on); finger(7, 1, x / w, (y + .12f * h) / h); } AT(684, "nach unten gezogen: HALTEN", cmd_sel() == 4); if (t == 686 && touch_spot(TB_TEAM, &x, &y)) finger(7, 2, x / w, (y + .12f * h) / h); AT(690, "Befehl kommt an", W.ch[other].order == O_HOLD && !s_cmd.on);
    if (t == 695) c->pitch = -.5f; PRESS(700, TB_GO); AT(706, "Taste DORTHIN", W.ch[other].order == O_GOTO || W.ch[other].order == O_PICK);
    if (t == 710) n0 = W.active; if ((t == 720 || t == 723) && n0 == W.active) { const int o = (n0 + 1) & 3; finger(6, t == 720 ? 0 : 2, (s_cur[o].x + s_cur[o].w / 2) / w, (s_cur[o].y + s_cur[o].h / 2) / h); } AT(728, "kleine Ansicht antippen: andere Figur", W.active == ((n0 + 1) & 3));
    PRESS(740, TB_PAUSE); AT(748, "Taste PAUSE", front_screen() == F_PAUSE); if (t == 750) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); } AT(756, "zurueck im Einsatz", front_screen() == F_NONE);
    if (t == 760) hold(a, SDL_CONTROLLER_BUTTON_LEFTSTICK, true); if (t == 763) hold(a, SDL_CONTROLLER_BUTTON_LEFTSTICK, false); AT(768, "Controller benutzt: Tasten verschwinden", !s_fingers); FIN(772, 1, 0, .3f, .9f); FIN(780, 1, 2, .3f, .9f); AT(784, "Finger benutzt: Tasten sind wieder da", s_fingers);
    /* four equal views: the own one on the left still shoots when tapped */
    if (t == 786) { mode0 = s_mode; s_mode = 0; s_curok = false; if (!W.ch[0].dead) W.active = 0; c = &W.ch[W.active]; c->hand = (Slot){ 25, 0, 60, 0 }; c->cool = c->reload = 0; }
    if (t == 789) { n0 = c->hand.ammo; finger(3, 0, (s_cur[W.active].x + s_cur[W.active].w * .5f) / w, (s_cur[W.active].y + s_cur[W.active].h * .5f) / h); } if (t == 792) finger(3, 2, (s_cur[W.active].x + s_cur[W.active].w * .5f) / w, (s_cur[W.active].y + s_cur[W.active].h * .5f) / h);
    AT(798, "vier Ansichten: eigene Ansicht links antippen schiesst", c->hand.ammo < n0); if (t == 798) s_mode = mode0;
    /* arranging the buttons */
    #define PICK_(T, K) if (t == (T)) { if (!front_spot(0, K, &x, &y)) check(a, "Eintrag " #K, false); SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.which = SDL_TOUCH_MOUSEID; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)x; e.button.y = (int)y; SDL_PushEvent(&e); }
    #define HAUL(T, B, X, Y) if (t == (T) && touch_spot(B, &x, &y)) finger(9, 0, x / w, y / h); for (int k = 1; k < 9; k++) if (t == (T) + k) finger(9, 1, x0 + ((X) - x0) * k / 8, y0 + ((Y) - y0) * k / 8); FIN((T) + 10, 9, 2, X, Y)
    #define SPOT(B) (touch_spot(B, &x, &y), x /= w, y /= h)
    PRESS(800, TB_PAUSE); PICK_(808, 4 - (g_game.kind == G_TEST) * 2); AT(814, "Pause, Optionen", front_screen() == F_OPTIONS); PICK_(816, OPT_KEYS); AT(822, "Seite Tasten", front_screen() == F_KEYS);
    if (t == 824) { SPOT(TB_LOAD); x0 = x; y0 = y; check(a, "LADEN liegt rechts unten", x > .8f && y > .85f); SPOT(TB_USE); check(a, "AKTION liegt links unten", x < .2f && y > .85f); }
    HAUL(825, TB_LOAD, .6f, .74f); if (t == 840) { SPOT(TB_LOAD); check(a, "LADEN folgt dem Finger", fabsf(x - .6f) < .01f && fabsf(y - .74f) < .01f); SPOT(TB_USE); x0 = x; y0 = y; }
    HAUL(842, TB_USE, .61f, .75f); if (t == 857) { SPOT(TB_USE); check(a, "aufeinander: springt zurueck", fabsf(x - x0) < .01f && fabsf(y - y0) < .01f); x0 = x; y0 = y; }
    HAUL(860, TB_USE, .0f, .0f); if (t == 875) { const bool ok = touch_spot(TB_USE, &x, &y); check(a, "bleibt im Bild", ok && x > .1f * h && y > .05f * h); }
    if (t == 876) { FILE *f = tmpfile(); SPOT(TB_LOAD); x0 = x; y0 = y; if (f) { touch_save(f); touch_default(); rewind(f); touch_load(f); fclose(f); } } if (t == 879) { SPOT(TB_LOAD); check(a, "gespeichert und wieder geladen", fabsf(x - x0) < .002f && fabsf(y - y0) < .002f); }
    PRESS(880, TB_DONE); AT(887, "FERTIG", front_screen() == F_OPTIONS); if (t == 890) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); } if (t == 894) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); }
    if (t == 900) { SPOT(TB_LOAD); check(a, "im Einsatz am neuen Platz", front_screen() == F_NONE && fabsf(x - .6f) < .01f && fabsf(y - .74f) < .01f); c->hand = (Slot){ 25, 0, 10, 0 }; c->bag[0] = (Slot){ item(25)[281], 0, 200, 0 }; c->reload = c->cool = 0; } PRESS(902, TB_LOAD); AT(908, "und laedt dort nach", c->reload > 0);
    PRESS(912, TB_PAUSE); PICK_(920, 4 - (g_game.kind == G_TEST) * 2); PICK_(928, OPT_KEYS); PRESS(936, TB_RESET); PRESS(942, TB_DONE); if (t == 948) { SPOT(TB_RESET); } AT(950, "zurueck in den Optionen", front_screen() == F_OPTIONS);
    if (t == 952 || t == 956) { SDL_Event k; memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&k); } if (t == 964) { SPOT(TB_LOAD); check(a, "STANDARD: wieder rechts unten", front_screen() == F_NONE && x > .8f && y > .85f); }
    return t < 970;
    #undef PICK_
    #undef HAUL
    #undef SPOT
    #undef AT
    #undef PRESS
    #undef FIN
}
static bool helpfits(void)                           /* every column of the help pages in both languages */
{
    const int was = g_lang; bool ok = true;
    for (g_lang = 0; g_lang < 2; g_lang++) for (int k = 0; k < 2; k++) for (int i = 0, n = k ? sizeof HELPF / sizeof *HELPF : sizeof HELP / sizeof *HELP; i < n; i++) {
        char b[200]; snprintf(b, sizeof b, "%s", tr((k ? HELPF : HELP)[i]));
        for (char *p = b, *e; p; p = e) {
            int c = 0; e = strchr(p, '\t'); for (const char *q = b; q < p; q++) c += !*q;
            if (e) *e++ = 0;
            const int room = e ? HELPCOL[c + 1] - HELPCOL[c] : HELPW - 4 - HELPCOL[c], w = win_width(p);
            if (*p && w >= room) { printf("   zu breit (%d von %d): %s\n", w, room, p); ok = false; }
        }
    }
    g_lang = was; return ok;
}
static bool wintest(Auto *a)
{
    if (!a->f) check(a, "Hilfe passt, beide Sprachen", helpfits());
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    #define TAP(T, K) do { if (t == (T)) hold(a, B(K), true); if (t == (T) + 3) hold(a, B(K), false); } while (0)
    #define AT(T, N, E) do { if (t == (T)) check(a, N, E); } while (0)
    #define KEY(T, S, DOWN) do { if (t == (T)) { SDL_Event k; memset(&k, 0, sizeof k); k.type = DOWN ? SDL_KEYDOWN : SDL_KEYUP; k.key.keysym.sym = S; SDL_PushEvent(&k); } } while (0)
    Char *c = &W.ch[W.active];
    static float x0, y0, mx, my, mt; static int id, ml, n0, am, other; float x, y, q; int l;
    int t = a->f++, n = 0;
    while (n < BAG && c->bag[n].id) n++;
    if (t == 0) { for (int i = 0; i < BAG; i++) c->bag[i] = (Slot){ 0 }; for (int i = 0; i < 27; i++) c->bag[i] = (Slot){ 54 + i % 10, 0, 1, 0 }; c->bag[20] = (Slot){ 79, 0, 1, 0 }; c->bagpos = 0; other = (W.active + 1) & 3; }
    TAP(5, Y); AT(12, "Y: Inventar", c->win == WIN_STORE); TAP(15, DPAD_RIGHT); AT(22, "Kreuz rechts: Karte", c->win == WIN_MAP); TAP(25, DPAD_RIGHT); AT(32, "Kreuz rechts: Werte", c->win == WIN_STATS);
    TAP(35, DPAD_RIGHT); AT(42, "weiter zum Inventar", c->win == WIN_STORE); TAP(45, DPAD_LEFT); AT(52, "Kreuz links: Werte", c->win == WIN_STATS); TAP(55, B); AT(62, "B schliesst", c->win == WIN_VIEW);
    TAP(65, BACK); AT(72, "BACK: Karte", c->win == WIN_MAP); TAP(75, Y); AT(82, "Y: Werte", c->win == WIN_STATS); TAP(85, Y); AT(92, "Y: nach den Werten das Inventar", c->win == WIN_STORE); TAP(95, Y); AT(102, "Y: wieder Karte", c->win == WIN_MAP);
    TAP(105, BACK); AT(112, "BACK schliesst die Karte", c->win == WIN_VIEW);
    if (t == 113) n0 = s_a1200 * 2 + s_softpan; if (t == 114) hold(a, B(BACK), true); TAP(117, Y); TAP(123, X); if (t == 130) hold(a, B(BACK), false); AT(134, "BACK+X, BACK+Y stellen den Klang nicht mehr um", n0 == s_a1200 * 2 + s_softpan);
    if (t == 135) c->win = WIN_VIEW;
    TAP(140, Y); TAP(150, DPAD_DOWN); AT(160, "kurz gedrueckt: ein Ding weiter", c->win == WIN_STORE && c->bagpos == 1);
    if (t == 170) { hold(a, B(DPAD_DOWN), true); n0 = c->bagpos; } AT(185, "nach einer Viertelsekunde erst eins", c->bagpos == n0 + 1);
    if (t == 230) { id = c->bagpos - n0; check(a, "gehalten: laeuft von selbst", id >= 7 && id <= 11); } if (t == 260) { check(a, "und wird schneller", c->bagpos - n0 - id >= 10); hold(a, B(DPAD_DOWN), false); }
    if (t == 262) hold(a, B(DPAD_DOWN), true); if (t == 400) { hold(a, B(DPAD_DOWN), false); check(a, "am Ende der leere Platz", c->bagpos == n && !c->bag[n].id); id = c->hand.id; n0 = n; }
    TAP(405, A); AT(425, "A auf dem leeren Platz: Hand leer", !c->hand.id && n == n0 + 1 && c->win == WIN_STORE);
    if (t == 430) hold(a, B(DPAD_UP), true); if (t == 560) { hold(a, B(DPAD_UP), false); check(a, "wieder ganz oben", c->bagpos == 0); n0 = c->bag[0].id; } TAP(565, A); AT(585, "A nimmt es in die Hand", c->hand.id == n0);
    if (t == 586) { c->hand = (Slot){ 25, 0, 64, 0 }; }
    TAP(590, DPAD_RIGHT); if (t == 600) { x0 = c->x; y0 = c->y; am = c->hand.ammo; check(a, "Karte offen", win_mapstate(W.active, &mx, &my, &mt, &ml) && !ml && hypotf(mx - c->x, my - c->y) < .1f); axis(a, SDL_CONTROLLER_AXIS_LEFTX, 30000); }
    if (t == 630) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "linker Stick schiebt die Karte", x - mx > .5f && fabsf(y - my) < .01f); check(a, "die Figur bleibt stehen", hypotf(c->x - x0, c->y - y0) < .01f); axis(a, SDL_CONTROLLER_AXIS_LEFTX, 0); axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32000); }
    if (t == 650) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "RT zoomt heran", q > mt * 1.3f); check(a, "und schiesst nicht", c->hand.ammo == am); mt = q; axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32000); }
    if (t == 700) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "LT zoomt heraus", q < mt * .5f); axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768); }
    TAP(705, DPAD_UP); if (t == 712) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "Kreuz hoch: eine Ebene hoeher", l == 1); } TAP(715, DPAD_DOWN); TAP(723, DPAD_DOWN); if (t == 732) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "Kreuz runter: tiefer", l == -1); }
    TAP(735, A); if (t == 775) { win_mapstate(W.active, &x, &y, &q, &l); check(a, "A: zurueck zur Figur", !l && hypotf(x - c->x, y - c->y) < .05f && c->win == WIN_MAP); } TAP(780, B);
    if (t == 790) c->win = WIN_STORE, c->bagpos = 0; KEY(792, SDLK_DOWN, 1); KEY(795, SDLK_DOWN, 0); AT(800, "Pfeil runter: eins weiter", c->bagpos == 1); KEY(801, SDLK_DOWN, 1); KEY(861, SDLK_DOWN, 0); AT(870, "Pfeil gehalten: schnell", c->bagpos >= 8 && c->bagpos <= 13);
    KEY(872, SDLK_RIGHT, 1); KEY(873, SDLK_RIGHT, 0); AT(878, "Pfeil rechts: Karte", c->win == WIN_MAP); KEY(880, SDLK_q, 1); KEY(881, SDLK_q, 0); AT(886, "Q: Werte", c->win == WIN_STATS); KEY(888, SDLK_ESCAPE, 1); KEY(889, SDLK_ESCAPE, 0); AT(894, "ESC schliesst", c->win == WIN_VIEW);
    /* the wheel: walking on while it opens chooses nothing; then the left stick chooses and nobody walks */
    if (t == 900) { for (int i = 0; i < 4; i++) W.ch[i].order = O_FOLLOW; axis(a, SDL_CONTROLLER_AXIS_LEFTY, 30000); } if (t == 905) hold(a, B(B), true); if (t == 925) { check(a, "Rad offen", s_cmd.on); check(a, "wer laeuft, waehlt noch nichts", cmd_sel() < 0); hold(a, B(B), false); }
    AT(930, "kein Befehl gegeben", W.ch[other].order == O_FOLLOW); if (t == 931) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0);
    if (t == 960) hold(a, B(B), true); if (t == 978) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 30000); if (t == 982) { x0 = c->x; y0 = c->y; check(a, "linker Stick waehlt HALTEN", s_cmd.on && cmd_sel() == 4); } if (t == 985) hold(a, B(B), false);
    if (t == 1010) { check(a, "alle halten", W.ch[other].order == O_HOLD); check(a, "der Anfuehrer ist dabei nicht gelaufen", hypotf(c->x - x0, c->y - y0) < .06f); axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0); } if (t == 1020) axis(a, SDL_CONTROLLER_AXIS_LEFTY, 30000);
    AT(1050, "danach laeuft er wieder", hypotf(c->x - x0, c->y - y0) > .1f);
#ifdef _WIN32
    static SDL_Joystick *nano; SDL_GameController *gc;
    if (t == 1030) nano = plug();
    if (t == 1035 && nano) { static const uint8_t R[17] = { 1, 0x00, 0x80, 0x00, 0x00, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0xff, 0x03, 0x03, 0x41, 0x28, 0 }; bridge_feed(nano, R, 17); }      /* left stick up, right stick right, RT, cross right and down... */
    if (t == 1038 && nano) { gc = SDL_GameControllerFromInstanceID(SDL_JoystickInstanceID(nano)); int v[6]; for (int k = 0; k < 6; k++) v[k] = gc ? SDL_GameControllerGetAxis(gc, k) : 0;
        check(a, "Nano: Sticks und Trigger", gc && v[0] == 0 && v[1] < -32000 && v[2] > 32000 && v[3] == 0 && v[4] < 300 && v[5] > 32000);
        check(a, "Nano: Tasten und Kreuz", gc && SDL_GameControllerGetButton(gc, B(A)) && SDL_GameControllerGetButton(gc, B(LEFTSHOULDER)) && !SDL_GameControllerGetButton(gc, B(B)) && !SDL_GameControllerGetButton(gc, B(RIGHTSHOULDER)) && SDL_GameControllerGetButton(gc, B(START)) && SDL_GameControllerGetButton(gc, B(LEFTSTICK)) && !SDL_GameControllerGetButton(gc, B(BACK)) && SDL_GameControllerGetButton(gc, B(DPAD_RIGHT)) && !SDL_GameControllerGetButton(gc, B(DPAD_UP)) && !SDL_GameControllerGetButton(gc, B(DPAD_DOWN)));
        unplug(nano); nano = NULL; }
#endif
    AT(1051, "Lampe beim Start aus", !W.ch[0].lamp && !W.ch[1].lamp && !W.ch[2].lamp && !W.ch[3].lamp);
    /* right trigger in the open bag: uses what is chosen in the list, the gun stays in the hand */
    if (t == 1060) { c->win = WIN_STORE; memset(c->bag, 0, sizeof c->bag); c->hand = (Slot){ 25, 0, 30, 0 }; c->bag[0] = (Slot){ 13, 0, 40, 0 }; c->bag[1] = (Slot){ 57, 0, 1, 0 }; c->bag[2] = (Slot){ 34, 0, 1, 0 }; c->bagpos = 1; c->fitness = 20000; c->poison = 0; W.monmode = MON_PEACE; n0 = c->fitness;
        for (int i = 0; i < 4 && (c->race == 1 || c->race == 4); i++) if (W.ch[i].race != 1 && W.ch[i].race != 4) c->race = W.ch[i].race; }
    #define TRIG(T) if (t == (T)) axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32000); if (t == (T) + 5) axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768)
    TRIG(1065); AT(1075, "RT isst das Ausgewaehlte", c->fitness > n0 && c->bag[1].id == 34 && !c->bag[2].id && c->win == WIN_STORE); AT(1076, "Waffe bleibt in der Hand", c->hand.id == 25 && c->hand.ammo == 30);
    if (t == 1078) c->bagpos = 0; TRIG(1080); AT(1090, "Waffe ausgewaehlt: nichts geht los", c->hand.ammo == 30 && c->bag[0].id == 13 && c->bag[0].ammo == 40);
    if (t == 1092) c->bagpos = 1; TRIG(1094); AT(1104, "Mine ausgewaehlt: nichts geht los", c->bag[1].id == 34 && c->hand.id == 25);
    if (t == 1106) { c->bag[2] = (Slot){ 57, 0, 1, 0 }; c->bagpos = 2; c->fitness = 65535; } TRIG(1108); AT(1118, "ganz gesund: Essen bleibt", c->bag[2].id == 57);
    if (t == 1120) c->fitness = 20000; KEY(1122, SDLK_SPACE, 1); if (t == 1122) s_space = true; if (t == 1126) s_space = false; AT(1130, "Leertaste isst auch", !c->bag[2].id && c->fitness > 20000);
    if (t == 1132) { c->win = WIN_VIEW; c->hand = (Slot){ 25, 0, 10, 0 }; memset(c->bag, 0, sizeof c->bag); c->bag[0] = (Slot){ item(25)[281], 0, 60, 0 }; c->reload = 0; axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32000); }
    AT(1140, "LT laedt nach", c->reload > 0); if (t == 1141) axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    if (t == 1143) { W.msgt = 0; c->reload = 0; c->hand = (Slot){ 25, 0, 0, 0 }; c->bag[0] = (Slot){ item(25)[281], 0, 60, 0 }; check(a, "Nachladen ab Werk nicht von selbst", !g_autoload); }
    TRIG(1145); AT(1152, "leer und abgedrueckt: nur ein Klick", c->reload <= 0 && !c->hand.ammo && W.msgt <= 0); if (t == 1153) { c->cool = 0; g_autoload = true; }
    TRIG(1155); AT(1162, "Schalter an: laedt von selbst", c->reload > 0); if (t == 1163) g_autoload = false;
    /* the mouse: free in the menu, back in the mission without a click */
    #define CLICK(T, K) if (t == (T)) { float u = 0, v = 0; if (!front_spot(0, K, &u, &v)) check(a, "Eintrag im Menue", false); SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)u; e.button.y = (int)v; SDL_PushEvent(&e); }
#ifndef __ANDROID__                                  /* nothing catches a mouse there */
    AT(1166, "Maus gehoert dem Einsatz", grab); if (t == 1168) front_open(F_PAUSE); AT(1174, "Pause: Maus ist frei", front_screen() == F_PAUSE && !grab); if (t == 1175) am = c->hand.ammo;
    CLICK(1176, 0); AT(1180, "Weiterspielen angeklickt: Maus sofort im Spiel", front_screen() == F_NONE && grab); AT(1182, "ohne Schuss dabei", c->hand.ammo == am);
    if (t == 1184) front_open(F_PAUSE); KEY(1190, SDLK_ESCAPE, true); AT(1194, "mit ESC genauso", front_screen() == F_NONE && grab);
    if (t == 1196) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_LOST; SDL_PushEvent(&e); } AT(1199, "anderes Fenster und zurueck", grab);
#endif
    #undef CLICK
    return t < 1202;
    #undef TRIG
    #undef B
    #undef TAP
    #undef AT
    #undef KEY
}
static bool autostep(Auto *a, bool help, int mode, int pixel, int mi)          /* false = finished */
{
#ifndef __ANDROID__
    if (a->wild) return wildtest(a);
#endif
    if (a->coop) return cooptest(a);
    if (a->duo) return duotest(a);
    if (a->fing) return fingertest(a);
    if (a->net) return nettest(a);
    if (a->wins) return wintest(a);
    if (a->taps) return taptest(a, pixel);
    if (a->game) return s_buildtest ? buildtest(a) : gametest(a);
    if (a->gear) return s_show ? gearshow(a) : geartest(a);
    if (a->orders) return s_show ? ordershow(a) : ordertest(a);
    #define B(n) SDL_CONTROLLER_BUTTON_##n
    static const struct { int hold, b; const char *n; } ST[] = { { -1, B(START), "START Hilfe" }, { -1, B(LEFTSTICK), "linker Stick gedrueckt: Ansicht" }, { -1, B(LEFTSTICK), "linker Stick gedrueckt: Ansicht" }, { -1, B(LEFTSTICK), "linker Stick gedrueckt: Ansicht" },
        { -1, B(RIGHTSHOULDER), "RB Figur" }, { -1, B(LEFTSHOULDER), "LB Figur" }, { -1, B(B), "B Folgen" }, { -1, B(B), "B Folgen" }, { -1, B(RIGHTSTICK), "R3 Lampe" }, { -1, B(DPAD_RIGHT), "Kreuz rechts Waffe" }, { -1, B(DPAD_LEFT), "Kreuz links Waffe" },
        { -1, B(Y), "Y Inventar" }, { -1, B(DPAD_DOWN), "Inventar blaettern" }, { -1, B(DPAD_RIGHT), "Inventar in die Hand" }, { -1, B(DPAD_LEFT), "Inventar zurueck" }, { -1, B(RIGHTSTICK), "Inventar Info" }, { -1, B(X), "Inventar ablegen" }, { -1, B(A), "A aufnehmen" },
        { -1, B(Y), "Y Automap" }, { -1, B(Y), "Y Werte" }, { -1, B(B), "B Fenster zu" }, { -1, B(BACK), "BACK Automap" }, { -1, B(BACK), "BACK Automap zu" }, { B(BACK), B(RIGHTSHOULDER), "BACK+RB Karte" }, { B(BACK), B(LEFTSHOULDER), "BACK+LB Karte" } };
    enum { NS = sizeof ST / sizeof *ST };
    Char *c = &W.ch[W.active];
    unsigned sum = 0; int st = a->f / 20, f = a->f % 20;
    for (int i = 0; i < BAG; i++) sum = sum * 31 + c->bag[i].id;
    int now[10] = { help, mode, W.active * 10 + W.follow, c->lamp, c->win, c->bagpos, c->hand.id * 1000 + c->info, pixel, mi, sum };
    if (st < NS) {
        if (!f) memcpy(a->was, now, sizeof now);
        if (ST[st].hold >= 0) SDL_JoystickSetVirtualButton(a->j, ST[st].hold, f >= 1 && f < 9);
        SDL_JoystickSetVirtualButton(a->j, ST[st].b, f >= 3 && f < 6);
        if (f == 19) check(a, ST[st].n, memcmp(a->was, now, sizeof now) != 0);
    }
    int t = a->f - NS * 20;
    if (t == 0) { a->x = c->x; a->y = c->y; a->yaw = c->yaw; }
    if (t >= 0 && t < 40) axis(a, SDL_CONTROLLER_AXIS_RIGHTX, 26000);
    if (t == 40) { axis(a, SDL_CONTROLLER_AXIS_RIGHTX, 0); check(a, "rechter Stick", fabsf(remainderf(c->yaw - a->yaw, 6.2831853f)) > .05f); }
    if (t >= 40 && t < 100) axis(a, SDL_CONTROLLER_AXIS_LEFTY, -32000);
    if (t == 100) { axis(a, SDL_CONTROLLER_AXIS_LEFTY, 0); check(a, "linker Stick", hypotf(c->x - a->x, c->y - a->y) > .3f); a->ammo = c->hand.ammo; }
    if (t >= 100 && t < 130) axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32000);
    if (t == 131) { axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); check(a, "RT schiessen", c->hand.ammo < a->ammo); a->ammo = c->hand.ammo; }
    if (t == 140) SDL_JoystickSetVirtualButton(a->j, B(X), 1);
    if (t == 144) { SDL_JoystickSetVirtualButton(a->j, B(X), 0); check(a, "X nachladen", c->reload > 0); }
    if (t == 250) { check(a, "Magazin wieder voll", c->hand.ammo > a->ammo); c->hand = (Slot){ 27, 0, 6, 0 }; axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32000); }
    if (t == 253) { bool g = false; for (int i = 0; i < 16; i++) g |= W.gr[i].on; check(a, "LT wirft nichts mehr", !g); axis(a, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768); axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32000); }
    if (t == 256) { bool g = false; for (int i = 0; i < 16; i++) g |= W.gr[i].on; check(a, "Granate aus der Hand", g && c->hand.ammo == 5); axis(a, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); }
    if (t >= 280 && t % 4 == 0) {                                   /* then every key in turn, including a change through all maps */
        static const SDL_Keycode K[] = { SDLK_TAB, SDLK_PAGEDOWN, SDLK_2, SDLK_e, SDLK_i, SDLK_PAGEDOWN, SDLK_f, SDLK_r, SDLK_m, SDLK_F2, SDLK_PAGEDOWN, SDLK_3, SDLK_i, SDLK_DOWN, SDLK_RIGHT, SDLK_LEFT, SDLK_g, SDLK_b, SDLK_l, SDLK_PAGEDOWN, SDLK_F3, SDLK_c, SDLK_F1, SDLK_F4, SDLK_PAGEDOWN, SDLK_4, SDLK_q, SDLK_t, SDLK_1 };
        SDL_Event k;
        memset(&k, 0, sizeof k); k.type = SDL_KEYDOWN; k.key.keysym.sym = K[a->keys++ % (sizeof K / sizeof *K)]; SDL_PushEvent(&k); k.type = SDL_KEYUP; SDL_PushEvent(&k);
    }
    return a->f++ < NS * 20 + 280 + a->len;
    #undef B
}

/* a real run for looking at: walks about, shoots at what comes, reloads; pictures (raw, upside down) to the standard output for ffmpeg, sound to <name>.wav */
static bool parade;
static int filmrun(const char *name, int ww, int wh, int mode, int who, int frames)
{
    char wav[600];
    snprintf(wav, sizeof wav, "%s.wav", name);
    _setmode(_fileno(stdout), _O_BINARY);
    FILE *p = stdout, *a = wavopen(wav);
    uint8_t *o = malloc((size_t)ww * wh * 4);
    if (!p || !a || !o) return 1;
    float px = 0, py = 0, turn = 0;
    int burst = 0, shots = 0;
    for (int f = 0; f < frames; f++) {
        Char *c = &W.ch[who];
        Input in[4]; bool hum[4] = { 0 };
        memset(in, 0, sizeof in); hum[who] = true;
        Input *q = &in[who];
        Monster *best = NULL; float bd = 7.5f;
        for (int k = 0; k < W.nmon && W.monmode != MON_PEACE && !parade; k++) { Monster *m = &W.mon[k]; float d = hypotf(hypotf(m->x - c->x, m->y - c->y), 2 * (m->z - c->z)); if (m->on && d < bd && ray_free(&W, c->x, c->y, c->z + EYEH, m->x, m->y, m->z + .45f)) { bd = d; best = m; } }
        if (best) {
            const Sprite *sp = &W.L.spr[S_MON + best->kind * 4];
            float dx = best->x - c->x, dy = best->y - c->y, d = hypotf(dx, dy), t = remainderf(atan2f(dx, -dy) - c->yaw, 6.2831853f), v = atan2f(best->z + (sp->oz + sp->ch * .5f) * FIGS - c->z - EYEH, d) - c->pitch;
            q->lookx = fmaxf(-.07f, fminf(.07f, t * .16f)); q->looky = fmaxf(-.05f, fminf(.05f, v * .16f));
            if (fabsf(t) < .12f) { if (--burst < -14) burst = 26; q->fire = burst > 0; }
            q->my = d < 1.8f ? -.8f : d > 4 ? .7f : 0; q->mx = sinf(f * .03f) * .6f;
        } else {
            q->looky = -c->pitch * .05f; burst = 0;
            if (f % 30 == 0) { if (hypotf(c->x - px, c->y - py) < .5f) turn = (f / 30 & 1 ? 1.3f : -1.1f); px = c->x; py = c->y; }
            q->my = .85f; q->lookx = fmaxf(-.04f, fminf(.04f, turn)); turn -= q->lookx;
            q->fire = f % 200 > 120 && f % 200 < 150;
        }
        if (parade) {                               /* one gun after the other */
            static int last; int g = f / 84, k = 0, id = 0;
            for (id = 1; id < 27; id++) if (item_isgun(id) && k++ == g) break;
            if (id != last) { last = id; c->hand = (Slot){ id, 0, item(id)[284], 0 }; c->reload = 0; c->swapt = .3f; c->series = 0; }
            c->fitness = 65535; c->bag[0] = (Slot){ item(id)[281], 0, 250, 0 };
            int p = f % 84; bool autom = item(id)[254] == 15 || (int8_t)item(id)[265] > 2;
            q->fire = p > 22 && p < 72 && (autom || p % 8 < 4); q->reload = false;
            q->mx = q->my = 0; q->lookx = sinf(f * .016f) * .0035f; q->looky = -c->pitch * .04f;
        } else if (c->hand.ammo < 12 && !c->reload) q->reload = true;
        int am = c->hand.ammo;
        world_step(&W, in, hum, 1 / 60.f); deaths(1 / 60.f);
        shots += c->hand.ammo < am;
        draw(ww, wh, mode, 1, 1 / 60.f, false, 0, 0); gfx_read(ww, wh, o); fwrite(o, 4, (size_t)ww * wh, p); wavput(a, 800);
    }
    wavclose(a); fflush(p); free(o);
    int kills = 0, dead = 0; for (int i = 0; i < 4; i++) { kills += W.ch[i].kills; dead += W.ch[i].dead; }
    fprintf(stderr, "Film %s: %d Bilder, %d Schuss des Spielers, erlegt %d, gefallen %d\n", name, frames, shots, kills, dead);
    return 0;
}

#ifndef __ANDROID__
bool start_run(SDL_Window *win, const char *base, bool broken); extern const char *g_firsttest;       /* start.c */
/* The game files are not there yet: whatever lies next to the program is taken without asking; if there is nothing, the page of the first start asks for them */
static bool takeover(const char *base)
{
    char to[1100], fresh[1100], dir[1100];
    snprintf(to, sizeof to, "%sdaten", base); snprintf(fresh, sizeof fresh, "%sdaten.neu", base); snprintf(dir, sizeof dir, "%s", *base ? base : "."); 
    for (char *p = dir; *p; p++) if (*p == '\\') *p = '/';
    if (strlen(dir) > 1 && dir[strlen(dir) - 1] == '/') dir[strlen(dir) - 1] = 0;
    static char skip[1200]; snprintf(skip, sizeof skip, "%s/daten", dir); import_skip = skip;        /* it is not there, or the game cannot read what is there */
#ifdef __APPLE__
    const char *hg_Bundled(const char *name); const char *z = hg_Bundled("daten.zip");      /* only in a personal build */
    if (z && import_zip(z, fresh) && import_settle(fresh, to)) return true;
#endif
    if (import_search(dir, fresh, 2) && data_init(fresh) && import_settle(fresh, to)) return true;
    import_clear(fresh); return false;
}
#endif
#ifndef __ANDROID__
static void fit(int *w, int *h)                      /* the window never larger than the screen */
{
    SDL_Rect r; if (SDL_GetDisplayUsableBounds(0, &r) || r.w < 640 || r.h < 440) return;
    const float k = fminf(1, fminf(r.w * .94f / *w, r.h * .9f / *h)); *w = (int)(*w * k); *h = (int)(*h * k);
}
#endif
extern bool g_langset;                                /* start.c */
static bool german(void)                              /* what the system speaks: German or, for everybody else, English; only until the player chooses */
{
    SDL_Locale *l = SDL_GetPreferredLocales(); const bool g = l && l->language && !strncmp(l->language, "de", 2);
    SDL_free(l); return g;
}
/* A slow graphics chip: after a few seconds below 45 pictures a second the dots of the view get coarser by one step, as long as the player has never chosen their size. If that does not help, it was something else: back, and never again. */
static bool s_pixset;
static void quicken(int *pixel, float dt, bool measure)
{
    static float sum, rest, before; static int n, from;
    if (s_pixset || !measure) { sum = rest = 0; n = 0; return; }
    if (rest < 1.5f) { rest += dt; return; }                          /* loading and the first pictures do not count */
    sum += dt; n++;
    if (sum < 2.5f) return;
    const float avg = sum / n; sum = 0; n = 0;
    const int was = *pixel;
    if (from && avg > before * .85f) { *pixel = from; from = 0; s_pixset = true; }
    else if (avg > 1 / 45.f && *pixel < 3) { from = *pixel; before = avg; ++*pixel; rest = 0; note("PIXELGRÖSSE %.0s%d: SO LÄUFT ES FLÜSSIGER", "", *pixel); }
    else from = 0;
    if (getenv("HG_LAHM")) printf("   %.1f ms je Bild: Pixelgroesse %d -> %d\n", avg * 1000, was, *pixel);
}
static void savecfg(const char *name, int pixel)
{
    FILE *f = fopen(name, "w");
    if (f) { fprintf(f, "modus %d pixel %d effekte %d deutsch %d lautstaerke %d musik %d a1200 %d weich %d monster %d eigen %d nachladen %d kreuz %d farbe %d\n", s_modewas >= 0 ? s_modewas : s_mode, pixel, W.fx, g_lang, s_volfx, s_volmu, s_a1200, s_softpan, W.monmode, g_friendly, g_autoload, s_cross, s_crosscol); fprintf(f, "pixelwahl %d\nsturz %d wasser %d\n", s_pixset, g_softfall, g_softwet); touch_save(f); fclose(f); }
}
int main(int ac, char **av)
{
    int map = 1, mode = 0, ww = 1600, wh = 900, pixel = 1, steps = 0, fire = 0, gren = 0, bench = 0, full = 0, who = 0, win0 = 0, give = 0, autot = 0, coop = 0, orders = 0, gear = 0, game = 0; bool direct = false;
    const char *shot = NULL, *data = NULL, *at = NULL, *allat = NULL, *kcode = NULL;
    int shove = 0, tug = 0; bool taps = false, winst = false, fing = false, duo = false, wild = false; bool silent = getenv("SDL_AUDIODRIVER") && !strcmp(getenv("SDL_AUDIODRIVER"), "dummy"); const char *wav = NULL, *pic = NULL; int picat = 0; int foes = 0, refill = -1; bool back = false; const char *guns = "", *film = NULL; bool war = false, mute = false, shown = false, help = true, fwd = false, testhelp = false, infow = false, tuse = false;
    char path[1200] = ""; bool sized = false, first = false; (void)sized; (void)first;                 /* first: self test of the first start */
    W.fx = 1; W.follow = true;
    for (int i = 1; i < ac; i++) {
        #define ARG(n) (!strcmp(av[i], n) && i + 1 < ac)
        if (ARG("--shot")) shot = av[++i]; else if (ARG("--data")) data = av[++i]; else if (ARG("--map")) map = atoi(av[++i]); else if (ARG("--karte")) kcode = av[++i];
        else if (ARG("--mode")) mode = atoi(av[++i]) & 3; else if (ARG("--size")) sized = sscanf(av[++i], "%dx%d", &ww, &wh) == 2; else if (ARG("--at")) at = av[++i];
        else if (ARG("--steps")) steps = atoi(av[++i]); else if (ARG("--fire")) fire = atoi(av[++i]); else if (ARG("--schieben")) shove = atoi(av[++i]); else if (ARG("--ziehen")) tug = atoi(av[++i]); else if (ARG("--gren")) gren = atoi(av[++i]);
        else if (ARG("--pixel")) pixel = atoi(av[++i]); else if (ARG("--bench")) bench = atoi(av[++i]); else if (ARG("--autotest")) autot = atoi(av[++i]);
        else if (ARG("--team")) sscanf(av[++i], "%d,%d,%d,%d", &g_team[0], &g_team[1], &g_team[2], &g_team[3]); else if (ARG("--char")) who = atoi(av[++i]) & 3; else if (ARG("--others")) allat = av[++i]; else if (ARG("--win")) win0 = atoi(av[++i]); else if (ARG("--item")) give = atoi(av[++i]); else if (ARG("--lang")) g_lang = atoi(av[++i]) & 1;
        else if (!strcmp(av[i], "--nofx")) W.fx = 0; else if (!strcmp(av[i], "--sichtbar")) shown = true; else if (!strcmp(av[i], "--koop")) coop = autot = 1; else if (!strcmp(av[i], "--befehle")) orders = autot = 1; else if (!strcmp(av[i], "--ausruestung")) gear = autot = 1; else if (!strcmp(av[i], "--spiel")) game = autot = 1; else if (!strcmp(av[i], "--baukasten")) game = autot = s_buildtest = 1; else if (!strcmp(av[i], "--karte-direkt")) direct = true; else if (!strcmp(av[i], "--vorfuehren2")) gear = autot = 1, s_show = true, help = false; else if (!strcmp(av[i], "--vorfuehren")) orders = autot = 1, s_show = true; else if (!strcmp(av[i], "--orig")) g_near = .5f; else if (!strcmp(av[i], "--kampf")) war = true; else if (!strcmp(av[i], "--waffen") && i + 1 < ac) guns = av[++i]; else if (!strcmp(av[i], "--mitte")) g_hold = 0; else if (!strcmp(av[i], "--parade")) parade = true; else if (!strcmp(av[i], "--boden")) back = true; else if (!strcmp(av[i], "--film") && i + 1 < ac) film = av[++i]; else if (!strcmp(av[i], "--nachladen") && i + 1 < ac) refill = atoi(av[++i]); else if (!strcmp(av[i], "--monster") && i + 1 < ac) foes = atoi(av[++i]); else if (!strcmp(av[i], "--stumm")) mute = true; else if (!strcmp(av[i], "--wav") && i + 1 < ac) wav = av[++i]; else if (!strcmp(av[i], "--bild") && i + 2 < ac) { picat = atoi(av[++i]); pic = av[++i]; } else if (!strcmp(av[i], "--vollbild")) full = 1; else if (!strcmp(av[i], "--forward")) fwd = true;
        else if (!strcmp(av[i], "--gles")) g_es = true; else if (!strcmp(av[i], "--netzhost")) { s_nettest = autot = 1; } else if (ARG("--netzfeldzug")) { s_nettest = 4; autot = 1; s_netaddr = av[++i]; } else if (ARG("--netzmenue")) { s_nettest = 5; autot = 1; game = true; s_netaddr = av[++i]; } else if (ARG("--netzwahl")) { s_nettest = 6; autot = 1; game = true; s_netaddr = av[++i]; } else if (ARG("--netzmit")) { s_nettest = 3; autot = 1; s_netaddr = av[++i]; } else if (ARG("--netzgast")) { s_nettest = 2; autot = 1; s_netaddr = av[++i]; } else if (!strcmp(av[i], "--affe") && i + 1 < ac) { wild = true; game = true; autot = atoi(av[++i]); } else if (!strcmp(av[i], "--mitspieler")) { duo = true; game = true; autot = 1; } else if (!strcmp(av[i], "--fenster")) { winst = true; autot = 1; } else if (!strcmp(av[i], "--finger")) { fing = true; autot = 1; } else if (!strcmp(av[i], "--tippen")) { taps = true; game = true; autot = 1; } else if (!strcmp(av[i], "--help")) testhelp = true; else if (!strcmp(av[i], "--info")) infow = true; else if (!strcmp(av[i], "--use")) tuse = true;
#ifndef __ANDROID__
        else if (ARG("--erststart")) { g_firsttest = av[++i]; first = true; }
#endif
        else if (!strncmp(av[i], "--", 2) && (i == 1 || strncmp(av[i - 1], "--", 2))) { printf("Unbekannter Schalter: %s\n", av[i]); return 2; }          /* never opens a window by mistake */
    }
    bool test = shot || bench || (film && !autot), hidden = (test || autot) && !shown;
    if (shown) SDL_SetHint("SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0");
    if (pixel < 1) pixel = 1;
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (autot) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (hidden) SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");      /* tests do not push themselves in front there */
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | (test ? 0u : SDL_INIT_GAMECONTROLLER) | (test || mute || (autot && !silent) ? 0u : SDL_INIT_AUDIO)) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (!test && !autot && !g_langset && !first) g_lang = german();         /* tests speak German unless they are told otherwise */
    char *base = SDL_GetBasePath();
    static const char *TRY[] = { "daten", "../../orig/hd" };
    bool ok = false, ask = false, broken = false;   /* ask: the page of the first start; broken: the game files are there, but cannot be read */
    (void)broken; if (data) ok = data_init(data);
    for (int i = 0; i < 2 && !ok && !data; i++) { snprintf(path, sizeof path, "%s%s", base ? base : "", TRY[i]); ok = data_init(path); }
#ifndef __ANDROID__
    if (!ok && !data) {                             /* the first start */
        snprintf(path, sizeof path, "%sdaten", base ? base : "");
        if (takeover(base ? base : "")) ok = data_init(path); else { broken = import_ok(path); ask = !autot && !test; }
    }
    if (g_firsttest) { ok = false; ask = hidden = true; }
    if (!hidden && !shown && !full && !sized) fit(&ww, &wh);
#endif
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, g_es ? 0 : 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, g_es ? SDL_GL_CONTEXT_PROFILE_ES : SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_Window *win = ok || ask ? SDL_CreateWindow("SuperHiredGuns", shown ? 9000 : SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh, SDL_WINDOW_OPENGL | (hidden ? SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS : SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0))) : NULL;
#ifndef __ANDROID__
    if (win && !hidden) SDL_SetWindowMinimumSize(win, 640, 440);               /* what the menus need */
#endif
    SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : NULL;
#ifndef __ANDROID__
    if (ask && ctx) {
        char own[1100]; snprintf(own, sizeof own, "%s%s%s", base ? base : "", g_firsttest ? "erststart_" : "", g_firsttest && getenv("HG_NR") ? getenv("HG_NR") : ""); if (first && getenv("HG_PAD")) SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
        ok = start_run(win, own, broken);
        if (g_firsttest) {
            int n = 0; if (getenv("HG_PAD")) for (SDL_Event e; SDL_PollEvent(&e);) n += e.type == SDL_CONTROLLERDEVICEADDED;
            printf("Erster Start: %s, Controller fuer das Spiel: %d\n", ok ? "uebernommen" : "nichts", n); if (!(autot || test) || !ok) return !ok;                  /* else another self test goes on with these files */
        }
        if (!ok) { SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit(); return 0; }
        if (first) snprintf(path, sizeof path, "%sdaten", own);
        ok = data_init(path);
    }
#endif
    if ((ok || ask) && !ctx) { snprintf(g_err, sizeof g_err, "OpenGL %s: %.200s", g_es ? "ES 3" : "3.3", SDL_GetError()); ok = false; }
    if (ok) ok = gfx_init(SDL_GL_GetProcAddress);
    if (ok) for (int i = 0; i < 2; i++) { char p[1100]; snprintf(p, sizeof p, "%s%swaffen_%s.dat", *guns ? "" : base ? base : "", guns, i ? "rechts" : "mitte"); gfx_guns(p, i); }
    W.active = who;
    if (ok) ok = snd_init(alock);
    if (autot || test || s_nettest || getenv("HG_OFFEN")) g_netport = TEST_PORT;
    g_netlayout = sync_layout(); if (s_nettest) printf("Kennung %u\n", g_netlayout); g_netlocal = (autot || test) && !(s_netaddr && s_nettest != 4 && s_nettest != 5 && strcmp(s_netaddr, "127.0.0.1")) && !getenv("HG_NETZ");
    W.monmode = (test || autot) && !war ? MON_PEACE : MON_ORIG;
    if (ok && kcode) {                              /* a map of the builder, by its code */
        GenSet gs;
        if (!gen_decode(kcode, &gs)) { snprintf(g_err, sizeof g_err, "%s", tr("Code ungültig")); ok = false; }
        else if ((ok = gen_build(&gs))) { map = GEN_MAP; data_extra(GEN_MAP); }
    }
    if (ok) ok = loadmap(map);
    if (ok && !test) ok = front_init(game || s_nettest ? "test_" : base ? base : "");
    if (!ok) { fprintf(stderr, "Fehler: %s\n", g_err); if (!hidden) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SuperHiredGuns", g_err, win); return 1; }

    if (test) {                                     /* hidden window, no sound, no controllers */
        Input in[4];
        if (getenv("HG_STAND")) {                   /* picture test from a saved game: test_spielstaende/standN.sav, N = HG_STAND */
            int act = 0; ok = front_init("test_") && front_load(&W, atoi(getenv("HG_STAND"))) && loadmap(front_savedmap(&act)) && front_load(&W, -1);
            if (!ok) { fprintf(stderr, "Spielstand %s nicht geladen\n", getenv("HG_STAND")); return 1; }
            gfx_level(&W); who = W.active;
        }
        bool hum[4] = { 0 };
        Char *me = &W.ch[who];
        hum[who] = true;
        if (at) { float x, y, z, a = 0, p = 0; if (sscanf(at, "%f,%f,%f,%f,%f", &x, &y, &z, &a, &p) >= 3) { me->x = x; me->y = y; me->z = z; me->yaw = a * .01745329f; me->pitch = p * .01745329f; } }
        if (allat) { float o[12]; if (sscanf(allat, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", o, o + 1, o + 2, o + 3, o + 4, o + 5, o + 6, o + 7, o + 8, o + 9, o + 10, o + 11) == 12) for (int i = 0, k = 0; i < 4; i++) if (i != who) { Char *c = &W.ch[i]; c->x = o[k * 4]; c->y = o[k * 4 + 1]; c->z = o[k * 4 + 2]; c->yaw = c->aimyaw = o[k * 4 + 3] * .01745329f; c->turnwait = 99; k++; } }
        if (give) me->hand = (Slot){ give, 0, item(give)[284], 0 };
        for (int k = 0, i = 0; k < foes && i < CELLS; i++) {                    /* picture test: some of the monsters of this map, right ahead */
            if ((W.L.c[i] & M_AUX) != C_AUX) continue;
            const uint8_t *q = mon_type(W.L.c2[i] >> 12 & 255);
            if ((q[8] == W.L.mons[0] ? 0 : 1) != (k & 1) && W.L.mons[k & 1]) continue;
            float a = me->yaw, d = 1.0f + (k >> 1) * 1.2f, o = k & 1 ? .6f : -.4f;
            int x = (int)floorf(me->x + sinf(a) * d + cosf(a) * o), y = (int)floorf(me->y - cosf(a) * d + sinf(a) * o), z = (int)me->z;
            if (in3(x, y, z) && !(W.L.c[idx3(x, y, z)] & C_BLOCK)) mon_add(&W, W.L.c2[i] >> 12 & 255, idx3(x, y, z));
            k++;
        }
        if (film) { int e = filmrun(film, ww, wh, mode, who, steps); SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit(); return e; }
        if (getenv("HG_LEER")) { W.nmon = 0; memset(W.mon, 0, sizeof W.mon); }                     /* picture test: nobody in the way */
        for (int s = 0; s <= steps; s++) {
            const uint8_t *t = item(me->hand.id);
            bool autom = t && (t[254] == 15 || (int8_t)t[265] > 2);
            memset(in, 0, sizeof in);
            in[who].fire = fire && s >= steps - fire && (autom || ((steps - s) & 1) == 0);
            { static float y0, p0; if (getenv("HG_STREU") && s == 0) { y0 = me->yaw; p0 = me->pitch; } if (getenv("HG_STREU") && s > steps - 90) { in[who].fire = false; me->yaw = y0; me->pitch = p0; } }          /* and the dust settles, the view as it was */
            if (getenv("HG_STREU") && in[who].fire) { me->yaw += .04f * sinf(s * .37f); me->pitch = .12f * sinf(s * .23f); }      /* picture test: shots spread over the wall */
            if (gren && s == steps - gren) { me->hand = (Slot){ 27, 0, 6, 0 }; in[who].fire = true; }
            in[who].my = fwd ? 1 : 0; in[who].use = tuse && s == steps - 2; if (shove || tug) { hum[0] = true; in[0].use |= shove && s == shove; in[0].reload = tug && s == tug; }
            if (s == steps - refill) { me->hand.ammo = 3; items_reload(&W, me); }
            if (s < steps || fire || gren) world_step(&W, in, hum, 1 / 60.f);
            if (getenv("HG_TEAM") && s % 30 == 0) { printf("s%d Karte %d Spur %d Anfuehrer %d %d %d %d", s, W.L.num, W.ntrail, g_leads[0], g_leads[1], g_leads[2], g_leads[3]); for (int i = 0; i < 4; i++) { const Char *q = &W.ch[i]; printf(" | %d%s (%.2f %.2f %.1f) B%d Ziel%d Weg%d/%d fest%.1f kein%.1f", i, q->dead ? "tot" : i == who ? "*" : "", q->x, q->y, q->z, q->order, q->goal, q->ipath, q->npath, q->stuckt, q->noway); } puts(""); }
            if (getenv("HG_ZEIG") && s % 20 == 0) { const Char *q = &W.ch[who]; const float ws = waterz(&W, q->x, q->y, q->z + .05f); printf("s%d pos %.2f %.2f %.2f vz %.2f boden %d unter %d wasser %.2f boden %.2f\n", s, q->x, q->y, q->z, q->vz, q->ground, q->underwater, ws, world_floor(&W, q->x, q->y, q->z + .34f)); }
        }
        if (back) { me->x -= sinf(me->yaw) * .4f; me->y += cosf(me->yaw) * .4f; me->yaw += 1.05f; me->pitch = -.5f; }       /* picture test: one step back, look at the floor */
        if (win0 > 9) for (int i = 0; i < 4; i++) W.ch[i].win = i; else me->win = win0;
        me->info = infow;
        if (bench) {
            SDL_GL_SetSwapInterval(0);
            uint8_t px[4];
            for (int i = 0; i < 5; i++) { draw(ww, wh, mode, pixel, 1, false, 0, 0); gfx_read(1, 1, px); }
            Uint64 t = SDL_GetPerformanceCounter();
            for (int i = 0; i < bench; i++) { world_step(&W, in, hum, 1 / 60.f); draw(ww, wh, mode, pixel, 1, false, 0, 0); gfx_read(1, 1, px); }
            double ms = (SDL_GetPerformanceCounter() - t) * 1000.0 / SDL_GetPerformanceFrequency() / bench;
            printf("Karte %d Modus %d %dx%d Pixel %d: %.2f ms pro Bild, %.0f Bilder/s, Partikel %d, GL-Fehler %x (%s)\n", map, mode, ww, wh, pixel, ms, 1000 / ms, W.npart, glGetError(), glGetString(GL_RENDERER));
        }
        if (shot) {
            uint8_t *o = malloc((size_t)ww * wh * 4);
            if (getenv("HG_PROBE")) {           /* picture test: both kinds of monsters of this map right before the viewer (1 standing, 2 biting, 3 dead) or things on the floor (4, 5) */
                const int what = atoi(getenv("HG_PROBE")); W.nmon = 0; memset(W.mon, 0, sizeof W.mon);
                for (int k = 0; k < (what < 4 ? 2 : 3); k++) {
                    const float d = what == 2 ? .95f : getenv("HG_NAH") ? atof(getenv("HG_NAH")) : 1.3f, side = what < 4 ? k * .9f - .45f : k - 1, x = me->x + sinf(me->yaw) * d + cosf(me->yaw) * side, y = me->y - cosf(me->yaw) * d + sinf(me->yaw) * side; const int cell_ = idx3((int)floorf(x), (int)floorf(y), (int)me->z + (getenv("HG_HOCH") ? atoi(getenv("HG_HOCH")) : 0));
                    if (what < 3) W.mon[W.nmon++] = (Monster){ .on = true, .kind = k, .x = x, .y = y, .z = me->z, .yaw = me->yaw + 3.14159f + (getenv("HG_DREH") ? atof(getenv("HG_DREH")) : 0), .bite = what == 2, .hp = 100 };
                    else W.L.c[cell_] = (W.L.c[cell_] & ~M_AUX) | C_AUX | (uint32_t)(what == 3 ? 14 + k : what == 4 ? 2 + k : 5 + k) << 28;
                }
                W.dirty = true;
            }
            draw(ww, wh, mode, pixel, 1, testhelp, 0, 0); gfx_read(ww, wh, o);
            if (!png_write(shot, ww, wh, o, true)) fprintf(stderr, "kann %s nicht schreiben\n", shot);
            GLenum e = glGetError();
            if (e) printf("GL-Fehler %x\n", e);
            { int on = 0, rest = 0; for (int i = 0; i < MAXSHELL; i++) { on += W.shell[i].on; rest += W.shell[i].on && W.shell[i].rest; } printf("Huelsen %d ausgeworfen, %d da, %d liegen, erste bei %.2f %.2f %.3f\n", W.nshell, on, rest, W.shell[0].x, W.shell[0].y, W.shell[0].z); }
            printf("pos %.2f %.2f %.2f hand %d/%d partikel %d", me->x, me->y, me->z, me->hand.id, me->hand.ammo, W.npart);
            for (int i = 0; i < W.nmon && i < 10; i++) printf(" M%d(%.1f %.1f %.0f)", W.mon[i].kind, W.mon[i].x, W.mon[i].y, W.mon[i].z);
            puts(""); free(o);
        }
        SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit(); return 0;
    }

    char cfg[1100];
    snprintf(cfg, sizeof cfg, "%seinstellungen.txt", base ? base : "");
    s_mode = mode;
#ifdef __ANDROID__
    if (!autot && !test) { s_mode = 2; g_touch = true; }       /* the whole screen for one figure: the buttons would cover the views of the others */
#endif
    if (!autot && !test) g_softfall = g_softwet = 1;            /* modern falls, and water takes half of what it does in the original, until the player decides (players found the full damage frustrating); the tests keep to the original */
    FILE *cf = autot ? NULL : fopen(cfg, "r");      /* settings next to the program */
    if (cf) { int m, px_, fx, la, vf, vm, a12, so, mo = 0, ff = 0, al = 0, kr = 1, kf = 0; if (fscanf(cf, "modus %d pixel %d effekte %d deutsch %d lautstaerke %d musik %d a1200 %d weich %d monster %d eigen %d nachladen %d kreuz %d farbe %d", &m, &px_, &fx, &la, &vf, &vm, &a12, &so, &mo, &ff, &al, &kr, &kf) >= 8) { s_mode = m & 3; pixel = px_ < 1 || px_ > 5 ? 1 : px_; W.fx = fx & 1; g_lang = la & 1; s_volfx = vf % 101; s_volmu = vm % 101; s_a1200 = a12; s_softpan = so; W.monmode = mo < 0 || mo > 2 ? 0 : mo; g_friendly = ff == 1; g_autoload = al == 1; s_cross = kr < 0 || kr > 2 ? 1 : kr; s_crosscol = kf < 0 || kf > 2 ? 0 : kf; int set_ = pixel > 1; if (fscanf(cf, " pixelwahl %d", &set_) != 1) set_ = pixel > 1; s_pixset = set_ != 0; int sf = g_softfall, sw = g_softwet; if (fscanf(cf, " sturz %d wasser %d", &sf, &sw) == 2) { g_softfall = sf < 0 || sf > 2 ? 0 : sf; g_softwet = sw < 0 || sw > 2 ? 0 : sw; } touch_load(cf); } fclose(cf); }
#ifdef __APPLE__                                        /* screens with very fine dots: half as many for the view are still sharp, and four times faster */
    if (!autot && !cf && win) { int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh); if ((double)dw * dh > 4.2e6) pixel = 2; }
#endif
#ifdef __ANDROID__
    if (SDL_ShortSide() > 0 && SDL_ShortSide() < 540) g_touchsize = 1.2f;
#endif
    if (getenv("HG_HANDY")) g_touchsize = 1.2f;
    soundset();
    if (silent && (!SDL_GetCurrentAudioDriver() || strcmp(SDL_GetCurrentAudioDriver(), "dummy"))) silent = false;
    if ((!autot || silent) && !mute) {              /* sound only in the real program; hidden tests get no device or the silent one */
        SDL_AudioSpec want, got;
        memset(&want, 0, sizeof want); want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512; want.callback = audio;
        s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
        if (s_dev) SDL_PauseAudioDevice(s_dev, 0);
        if (silent) printf("stummes Tongeraet %s, %d Hz, Puffer %d\n", s_dev ? "offen" : SDL_GetError(), got.freq, got.samples);
    }
    const int *maps;
    int nm = data_maps(&maps), mi = 0;
    for (int i = 0; i < nm; i++) if (maps[i] == map) mi = i;
    FILE *fo = NULL;
    if (film && autot) { _setmode(_fileno(stdout), _O_BINARY); fo = _fdopen(_dup(_fileno(stdout)), "wb"); _dup2(_fileno(stderr), _fileno(stdout)); }       /* pictures go to the pipe, messages to the error output */
    FILE *wf = wav && autot ? wavopen(wav) : NULL;  /* silent test: what would be heard goes into a file */
    bool run = true, fs = full, hushed = false, away = true;       /* away: the mission has not got the mouse (menu, other window) */
    (void)away;
    float info = 6, fps = 60, kbd = -1e9f, clock = 0;
    for (int i = 0; i < 4; i++) s_pads[i].ch = -1;
    SDL_GL_SetSwapInterval(autot && !shown ? 0 : 1);
    Auto at_ = { 0 };                               /* self test: only a virtual controller, never the real ones */
    if (autot) {
        int id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
        at_.coop = coop; at_.orders = orders; at_.gear = gear; at_.game = game; at_.taps = taps; at_.wins = winst; at_.fing = fing; at_.duo = duo; at_.wild = wild; at_.net = s_nettest; at_.len = autot; at_.j = id >= 0 ? SDL_JoystickOpen(id) : NULL;
        if (!at_.j) { printf("virtueller Controller: %s\n", SDL_GetError()); return 1; }
        axis(&at_, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768); axis(&at_, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    }
    Uint64 last = SDL_GetPerformanceCounter();
    if (autot && getenv("HG_OFFEN")) { s_nettest = s_nettest ? s_nettest : 1; net_open(); }          /* any self test with an open game: guests take part */
    if (game) front_wipe();                         /* self test: begins without saved games of its own */
    if (game || (!autot && !direct)) { front_open(F_TITLE); help = false; }
    while (run) {
        if (guest()) { host_listen(false); if (!guest_listen() && !autot) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SuperHiredGuns", g_err, win); if (guest() && front_screen() == F_TITLE) { net_close(); guest_over(); front_open(F_TITLE); } } else host_listen(front_screen() == F_NONE);
        Nav nav = { 0 };
        const bool front = front_screen() != F_NONE;                    /* only now: a message may have opened or closed a page */
        Input in[4];
        bool hum[4] = { 0 };
        int relx = 0, rely = 0, dmap = 0, sw = 0, wheel = 0;
        SDL_Event e;
        memset(in, 0, sizeof in);
        Char *a = &W.ch[W.active];
        Input *me = &in[W.active];
        if (autot && !autostep(&at_, help, s_mode, pixel, mi)) { printf("Selbsttest: %d Fehler, %d Tastendruecke, Karte %d, GL-Fehler %x, %.0f Bilder/s\n", at_.fail, at_.keys, W.L.num, glGetError(), fps); run = false; }
#ifdef _WIN32
        bridge_step();
#endif
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            else if (e.type == SDL_CONTROLLERDEVICEADDED) {
                if (autot && !SDL_JoystickIsVirtual(e.cdevice.which)) continue;
                int i = 0;
                while (i < 4 && s_pads[i].c) i++;
                if (i == 4 || !(s_pads[i].c = SDL_GameControllerOpen(e.cdevice.which))) continue;
                bool twice = false; for (int k = 0; k < 4; k++) twice |= k != i && s_pads[k].c == s_pads[i].c;          /* announced again: came back while the page of the first start was open */
                if (twice) { SDL_GameControllerClose(s_pads[i].c); s_pads[i].c = NULL; continue; }
                s_pads[i].ch = -1; s_pads[i].was = ~0u;
#ifdef __ANDROID__
                if (!autot) s_pad = true;               /* the hints name its buttons, until somebody touches the screen */
#endif
                bool late = clock > 2 || coop;      /* plugged in while playing: joins at once; lying around since the start: joins with the first button */
                if (s_p1 < 0 && (!late || clock - kbd > 30)) s_p1 = i; else if (late) join(i); else s_pads[i].wait = true;
            }
#ifdef _WIN32
            else if (e.type == SDL_JOYDEVICEADDED) {         /* something that is no controller to SDL */
                if (autot || SDL_IsGameController(e.jdevice.which) || SDL_JoystickIsVirtual(e.jdevice.which)) continue;
                if (SDL_JoystickGetDeviceVendor(e.jdevice.which) == 0x045e && bridge_open(SDL_JoystickGetDeviceProduct(e.jdevice.which))) continue;
                SDL_Joystick *j = clock > 2 ? SDL_JoystickOpen(e.jdevice.which) : NULL;
                if (j && SDL_JoystickNumAxes(j) >= 4 && SDL_JoystickNumButtons(j) >= 8) { if (front) front_hint("Dieser Controller wird nicht erkannt"); else say(&W, "DIESER CONTROLLER WIRD NICHT ERKANNT"); }
                if (j) SDL_JoystickClose(j);
            }
#endif
            else if (e.type == SDL_CONTROLLERDEVICEREMOVED) { for (int i = 0; i < 4; i++) if (s_pads[i].c && !isfar(i) && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pads[i].c)) == e.cdevice.which) leave(i, true);
#ifdef __ANDROID__
                if (!autot && s_p1 < 0 && !others() && clock - kbd > 30 && front_screen() == F_NONE) { front_open(F_PAUSE); front_hint("Controller getrennt"); }
#endif
            }
            else if (front && e.type == SDL_KEYDOWN) {
                s_pad = false; if (!autot) kbd = clock;
                if ((front_screen() == F_NET || front_screen() == F_CODE || front_screen() == F_GENCODE) && front_type((int)e.key.keysym.sym)) continue;
                switch (e.key.keysym.sym) {
                case SDLK_UP: case SDLK_w: nav.dy = -1; break;
                case SDLK_DOWN: case SDLK_s: nav.dy = 1; break;
                case SDLK_LEFT: case SDLK_a: nav.dx = -1; break;
                case SDLK_RIGHT: case SDLK_d: nav.dx = 1; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: if (e.key.keysym.mod & KMOD_ALT) { fs = !fs; SDL_SetWindowFullscreen(win, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); } else nav.ok = !e.key.repeat; break;
                case SDLK_ESCAPE: nav.back = !e.key.repeat; break;
                case SDLK_BACKSPACE: nav.x = true; break;
                case SDLK_SPACE: nav.y = !e.key.repeat; break;
                case SDLK_F4: g_lang ^= 1; break;
                case SDLK_F8: s_volfx = s_volfx < 20 ? 100 : s_volfx - 20; soundset(); break;
                case SDLK_F9: s_volmu = s_volmu < 20 ? 100 : s_volmu - 20; soundset(); break;
                case SDLK_F11: fs = !fs; SDL_SetWindowFullscreen(win, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); break;
                default: break;
                }
            }
            else if (front && front_screen() == F_KEYS && (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP)) {
                int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
                touch_event((long long)e.tfinger.fingerId, e.type == SDL_FINGERDOWN ? 0 : e.type == SDL_FINGERMOTION ? 1 : 2, e.tfinger.x * dw, e.tfinger.y * dh);
            }
#ifndef __ANDROID__
            else if (front && front_screen() == F_KEYS && (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEMOTION)) {        /* the mouse does as a finger here */
                if ((e.type == SDL_MOUSEMOTION ? e.motion.which : e.button.which) == SDL_TOUCH_MOUSEID) continue;
                int dw, dh, ww_, wh_; SDL_GL_GetDrawableSize(win, &dw, &dh); SDL_GetWindowSize(win, &ww_, &wh_);
                const float k = ww_ > 0 ? (float)dw / ww_ : 1;
                if (e.type == SDL_MOUSEMOTION) touch_event(-1, 1, e.motion.x * k, e.motion.y * k); else if (e.button.button == SDL_BUTTON_LEFT) touch_event(-1, e.type == SDL_MOUSEBUTTONDOWN ? 0 : 2, e.button.x * k, e.button.y * k);
            }
#endif
            else if (front && e.type == SDL_MOUSEBUTTONDOWN) { if (e.button.button == SDL_BUTTON_LEFT) { int a1, b1, a2, b2; SDL_GetWindowSize(win, &a1, &b1); SDL_GL_GetDrawableSize(win, &a2, &b2); g_touch = e.button.which == SDL_TOUCH_MOUSEID; s_pad = false; if (a1 > 0 && b1 > 0) front_tap((float)e.button.x * a2 / a1, (float)e.button.y * b2 / b1, &nav); } else if (e.button.button == SDL_BUTTON_RIGHT) nav.back = true; }
            else if (front && e.type == SDL_MOUSEWHEEL) { const int n = wheelsteps(&e); if (n && front_screen() == F_TEAM) nav.dx = n > 0 ? -1 : 1; else if (n) nav.dy = n > 0 ? -1 : 1; }      /* choosing the figures it pages like left and right */
            else if (front && e.type != SDL_WINDOWEVENT) ;
            else if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) {
                int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
                if (help) { if (e.type == SDL_FINGERDOWN) help = false; continue; }
                if (e.type == SDL_FINGERDOWN) { s_fingers = g_touch = true; s_pad = false; }
                touch_event((long long)e.tfinger.fingerId, e.type == SDL_FINGERDOWN ? 0 : e.type == SDL_FINGERMOTION ? 1 : 2, e.tfinger.x * dw, e.tfinger.y * dh);
            }
            else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.which == SDL_TOUCH_MOUSEID) ;         /* the same finger once more, as a mouse */
            else if (e.type == SDL_MOUSEBUTTONDOWN && !grab) { capture(true, !autot); s_pad = s_fingers = false; kbd = clock; }
            else if (e.type == SDL_MOUSEBUTTONDOWN) {
                if (a->win == WIN_STORE) { if (e.button.button == SDL_BUTTON_LEFT) me->bagx = 1; else if (e.button.button == SDL_BUTTON_RIGHT) me->bagx = -1; }
                else if (a->win != WIN_MAP && e.button.button == SDL_BUTTON_RIGHT) me->load = true;          /* as on the Amiga */
                else if (a->win == WIN_MAP) { if (e.button.button != SDL_BUTTON_LEFT) win_mapmove(&W, W.active, 0, 0, 1, 0, true); }
                else if (e.button.button == SDL_BUTTON_MIDDLE) cmd_point();
            }
            else if (e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_f) { if (s_cmd.key) cmd_release(); }
            else if (e.type == SDL_MOUSEWHEEL) { const int n = wheelsteps(&e); if (!n) ; else if (s_cmd.on) cmd_next(n > 0 ? -1 : 1); else if (a->win == WIN_MAP) win_mapmove(&W, W.active, 0, 0, n > 0 ? 1.25f : .8f, 0, false); else wheel += n; }
            else if (e.type == SDL_KEYUP && (e.key.keysym.sym == SDLK_UP || e.key.keysym.sym == SDLK_DOWN)) s_arrow = 0;
            else if (e.type == SDL_MOUSEMOTION && grab) { relx += e.motion.xrel; rely += e.motion.yrel; }
            else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                s_arrow = 0;
                capture(false, !autot); away = true;
#ifdef __ANDROID__                                      /* the system may end the app at any time once it is in the background */
                if (!autot) { if (guest() && s_mirrored) guest_over(); if (front_screen() == F_NONE) front_open(F_PAUSE); front_suspend(&W); savecfg(cfg, pixel); }
#endif
            }
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                s_pad = false;
                if (!autot) kbd = clock;
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: if (help) help = false; else if (a->win) me->win = -1; else if (autot) run = false; else { capture(false, !autot); front_open(F_PAUSE); } break;
                case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: { int n = e.key.keysym.sym - SDLK_1; if (s_cmd.on) s_cmd.to = commandable(n) && s_cmd.to != n ? n : -1; else sw = n + 10; break; }
                case SDLK_TAB: nextview(); info = 3; break;
                case SDLK_e: if (a->win == WIN_STORE) me->bagx = 1; else me->use = true; break;
                case SDLK_t: me->force = true; break;
                case SDLK_r: me->reload = true; break;
                case SDLK_g: me->drop = true; break;
                case SDLK_b: me->info = true; break;
                case SDLK_q: me->win = 1; break;
                case SDLK_i: me->win = 10 + WIN_STORE; break;
                case SDLK_m: me->win = 10 + WIN_MAP; break;
                case SDLK_c: me->win = 10 + WIN_STATS; break;
                case SDLK_UP: if (a->win == WIN_MAP) win_mapmove(&W, W.active, 0, 0, 1, 1, false); else s_arrow = -1; break;
                case SDLK_DOWN: if (a->win == WIN_MAP) win_mapmove(&W, W.active, 0, 0, 1, -1, false); else s_arrow = 1; break;
                case SDLK_RIGHT: if (a->win) me->win = 1; else me->gun = 1; break;
                case SDLK_LEFT: if (a->win) me->win = 2; else me->gun = -1; break;
                case SDLK_f: if (!s_cmd.key) { s_cmd.key = true; s_cmd.t = 0; } break;
                case SDLK_v: cmd_point(); break;
                case SDLK_l: a->lamp = !a->lamp; break;
                case SDLK_PAGEDOWN: dmap = !W.goal; break;
                case SDLK_PAGEUP: dmap = -!W.goal; break;
                case SDLK_F1: help = !help; break;
                case SDLK_F2: W.fx = !W.fx; W.npart = 0; info = 3; break;
                case SDLK_F3: pixel = pixel >= 5 ? 1 : pixel + 1; s_pixset = true; info = 3; break;
                case SDLK_F4: g_lang ^= 1; say(&W, g_lang ? "SPRACHE: DEUTSCH" : "LANGUAGE: ENGLISH"); break;
                case SDLK_F5: s_juke = s_juke + 1 >= SONGS ? -1 : s_juke + 1; note("MUSIK: %s", snd_songname(s_juke), 0); break;
                case SDLK_F6: s_a1200 = !s_a1200; soundset(); note("KLANGBILD: %s", s_a1200 ? "AMIGA 1200, HELL" : "AMIGA 500, WARM", 0); break;
                case SDLK_F7: s_softpan = !s_softpan; soundset(); note("STEREO: %s", s_softpan ? "WEICH, FÜR KOPFHÖRER" : "WIE AM AMIGA", 0); break;
                case SDLK_F8: s_volfx = s_volfx < 20 ? 100 : s_volfx - 20; soundset(); note("%s %d", "EFFEKTE", s_volfx); break;
                case SDLK_F9: s_volmu = s_volmu < 20 ? 100 : s_volmu - 20; soundset(); note("%s %d", "MUSIK", s_volmu); break;
                case SDLK_F10: monmode(); break;
                case SDLK_F11: fs = !fs; SDL_SetWindowFullscreen(win, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); break;
                case SDLK_RETURN: if (e.key.keysym.mod & KMOD_ALT) { fs = !fs; SDL_SetWindowFullscreen(win, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); } else if (a->win == WIN_STORE) me->bagx = 1; else help = false; break;
                default: break;
                }
            }
        }
        if (wheel) { if (a->win == WIN_STORE) me->bagy = wheel > 0 ? -1 : 1; else me->gun = wheel > 0 ? -1 : 1; }
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)((now - last) / (double)SDL_GetPerformanceFrequency());
        last = now;
        if (dt > .1f) dt = .1f;
        fps += (1 / (dt > 1e-4f ? dt : 1e-4f) - fps) * .05f;
        if (autot) dt = 1 / 60.f;
        info -= dt; clock += dt;

#ifdef __ANDROID__
        SDL_RawFingers(!front || front_screen() == F_KEYS);
#endif
        if (front) {                                /* menus: any controller may steer them, except where every player chooses alone */
            const int turn = front_turn();
            bool there_ = false;
            g_pads = 0; g_newpad = g_okpad = -1;
            for (int i = 0; i < 4; i++) if (s_pads[i].c && !isfar(i)) { g_pads++; there_ |= (i == s_p1 ? 1 : s_pads[i].num) == turn; }
            if (front_screen() != F_KEYS) touch_reset();
            else {                                  /* arranging the buttons */
                int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
                touch_arrange(dw, dh);
                if (touch_arranged()) nav.back = true;
                if (nav.back && !autot) savecfg(cfg, pixel);                  /* at once: an app may be ended at any time */
            }
            if (!s_mirrored) memset(g_here, 0, sizeof g_here);
            memset(g_nav, 0, sizeof g_nav); for (int g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0) there_ |= s_pads[s_farpad[g]].num == turn;
            if (!s_mirrored) g_here[1] = true;
            if (!guest()) for (int i = 0; i < 4; i++) if (s_pads[i].c && i != s_p1 && s_pads[i].num >= 2) g_here[s_pads[i].num] = true;
            if (turn > 1 && there_ && !guest()) nav = (Nav){ .back = nav.back };                /* somebody else's turn: the keyboard has to wait, but can always go back */
            g_nav[1] = nav;
            bool look = autot || (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS);
            if (grab) capture(false, !autot);
            away = true;
            for (int i = 0; i < 4 && look; i++) {
                SDL_GameController *p = s_pads[i].c;
                if (!p || isfar(i)) continue;
                uint32_t b = 0, d;
                for (int k = 0; k < SDL_CONTROLLER_BUTTON_MAX; k++) if (SDL_GameControllerGetButton(p, k)) b |= 1u << k;
                d = b & ~s_pads[i].was; s_pads[i].was = b;
                #define BT(n) (1u << SDL_CONTROLLER_BUTTON_##n)
                if (d) s_pad = true;
                const int num = i == s_p1 ? 1 : s_pads[i].num;
                Nav v = { 0 };
                int hx = 0, hy = 0;
                v.ok = (d & BT(A)) != 0; v.back = (d & BT(B)) != 0; v.x = (d & BT(X)) != 0; v.y = (d & BT(Y)) != 0; v.start = (d & BT(START)) != 0;
                float lx = stick(SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_LEFTX)), ly = stick(SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_LEFTY));
                if (b & BT(DPAD_LEFT)) hx = -1;
                if (b & BT(DPAD_RIGHT)) hx = 1;
                if (b & BT(DPAD_UP)) hy = -1;
                if (b & BT(DPAD_DOWN)) hy = 1;
                if (front_screen() == F_WORLD) { v.ax = lx; v.ay = ly; }
                else if (!hx && !hy) { if (fabsf(lx) > .55f && fabsf(lx) > fabsf(ly)) hx = lx > 0 ? 1 : -1; else if (fabsf(ly) > .55f) hy = ly > 0 ? 1 : -1; }
                if (lx != 0 || ly != 0) s_pad = true;
                int now_ = hx * 3 + hy;
                if (now_ && (now_ != s_pads[i].navheld || (s_pads[i].navrep -= dt) <= 0)) { v.dx = hx; v.dy = hy; s_pads[i].navrep = now_ != s_pads[i].navheld ? .38f : .13f; }       /* held down: repeats */
                s_pads[i].navheld = now_;
                if (d & BT(LEFTSHOULDER)) v.dx = -1;
                if (d & BT(RIGHTSHOULDER)) v.dx = 1;
                if (v.ok && num < 2 && i != s_p1) g_newpad = i;
                if (num) { Nav *o = &g_nav[num]; o->dx += v.dx; o->dy += v.dy; o->ok |= v.ok; o->back |= v.back; o->x |= v.x; o->y |= v.y; o->start |= v.start; }
                if (turn && there_ && num != turn && !guest()) { if (num == 1) nav.back |= v.back; continue; }
                if (front_lastowner() && !guest()) {         /* all four chosen: anybody may go on, but only the owner takes back the last choice, player 1 others too (pressing twice) */
                    if (num == 1) { v.back |= v.x; v.x = false; } else { if (num == front_lastowner()) v.x |= v.back; else v.x = false; v.back = false; }
                }
                if (turn > 1 && num == turn && !guest()) { v.x |= v.back; v.back = false; }          /* takes back what is his or her own, nothing else */
                if (v.ok) g_okpad = i;
                if (v.dx) nav.dx = v.dx;
                if (v.dy) nav.dy = v.dy;
                nav.ok |= v.ok; nav.back |= v.back; nav.x |= v.x; nav.y |= v.y; nav.start |= v.start; nav.ax += v.ax; nav.ay += v.ay;
            }
            const int set[OPT_COUNT] = { s_mode, pixel, s_cross, s_crosscol, W.fx != 0, g_lang, s_volfx, s_volmu, s_a1200, s_softpan, W.monmode, g_friendly, g_autoload, g_softfall, g_softwet };
            memcpy(g_opt, set, sizeof set);
            for (int g = 0; g < GUESTS; g++) if (s_farpad[g] >= 0) {                              /* those at other machines: their own choice, nothing else */
                const FarNav v = s_farnav[g]; const int num = s_pads[s_farpad[g]].num; memset(&s_farnav[g], 0, sizeof s_farnav[g]);
                if (num < 2) continue;
                if (front_screen() == F_WHO) { g_nav[num].dx = v.dx; g_nav[num].ok = v.ok; g_nav[num].pick = v.pick; }
                if (turn == num) { nav.dx = v.dx; nav.ok = v.ok; nav.x = v.back; }
                if (front_lastowner() == num) nav.x |= v.back;
            }
            int cmd = C_NONE;
            if (guest() && s_mirrored) {
                if (nav.start || (nav.back && !(front_screen() == F_TEAM && front_turn() == g_me))) { guest_over(); front_open(F_PAUSE); }         /* one's own menu */
                else if (nav.dx || nav.ok || nav.back || nav.x) { const FarNav v = { (int8_t)nav.dx, nav.ok, nav.back || nav.x, (uint8_t)nav.pick }; net_send(0, M_NAV, &v, sizeof v); }
            } else cmd = front_step(&W, &nav, dt);
            if (guest() && front_screen() == F_NONE && s_hoststate == ST_ELSE) front_open(F_NETWAIT);       /* left one's own menu, but there is no mission at the moment */
            if (guest() && front_behind() && !s_mirrored) guest_step(&(Input){ 0 }, dt);       /* a guest's menu does not stop the game of the others */
            if (cmd == C_OPTIONS) {
                s_mode = g_opt[OPT_VIEW]; if (pixel != g_opt[OPT_PIXEL]) s_pixset = true; pixel = g_opt[OPT_PIXEL]; s_cross = g_opt[OPT_CROSS]; s_crosscol = g_opt[OPT_CROSSCOL]; g_lang = g_opt[OPT_LANG]; s_volfx = g_opt[OPT_VOLFX]; s_volmu = g_opt[OPT_VOLMU]; s_a1200 = g_opt[OPT_CHIP]; s_softpan = g_opt[OPT_PAN]; W.monmode = g_opt[OPT_MON]; g_friendly = g_opt[OPT_FRIEND] != 0; g_autoload = g_opt[OPT_LOAD] != 0; g_softfall = g_opt[OPT_FALL]; g_softwet = g_opt[OPT_WET];
                if (W.fx != g_opt[OPT_FX]) { W.fx = g_opt[OPT_FX]; W.npart = 0; }
                if (s_mode) s_modewas = -1;             /* chosen on purpose, also with several players */
                soundset();
                if (front_behind() || front_screen() == F_OPTIONS) snd_sfx(SB_CHIP, 7, V_PLACE, 40, 182, SP_NONE);          /* lets one hear the loudness */
            }
            bool fine = true;
            if (cmd == C_FIRST) {                   /* whoever answered how many are playing is player one */
                for (int i = 0; i < 4; i++) { s_pads[i].num = 0; s_pads[i].ch = -1; }
                s_p1 = g_okpad >= 0 ? g_okpad : g_players > 1 ? -1 : s_p1;
            }
            if (cmd == C_SEAT && g_newpad >= 0) { s_pads[g_newpad].num = g_seat; s_pads[g_newpad].wait = true; }
            if (cmd == C_SWAP) {                    /* whoever gave a figure away and has another one leaves it */
                for (int i = 0; i < 4; i++) if (s_pads[i].c && i != s_p1 && s_pads[i].ch >= 0 && g_own[s_pads[i].ch] != s_pads[i].num) for (int c = 0; c < 4; c++) if (g_own[c] == s_pads[i].num && !W.ch[c].dead) { W.ch[s_pads[i].ch].win = WIN_VIEW; s_pads[i].ch = -1; break; }
                seat(false); cmd = C_RESUME;
            }
            if (cmd == C_QUIT) { if (at_.wild) front_open(F_TITLE); else run = false; }
            else if (cmd == C_PLAY) fine = play(true);
            else if (cmd == C_LOADED) fine = play(false);
            else if (cmd == C_TEST) { static const int STD[4] = { 1, 2, 6, 7 }; memcpy(g_team, STD, sizeof g_team); memset(g_own, 0, sizeof g_own); g_players = 1; fine = loadmap(maps[mi]); W.active = 0; info = 6; for (int i = 0; i < 4; i++) { s_pads[i].ch = -1; s_pads[i].wait = true; } }
            else if (cmd == C_HELP) help = true;
            if (!fine && autot) { printf("Einsatz laedt nicht: %s\n", g_err); at_.fail++; front_open(F_TITLE); }
            else if (!fine) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SuperHiredGuns", g_err, win); front_open(F_TITLE); }
            if (cmd == C_PLAY || cmd == C_LOADED || cmd == C_TEST) { snd_quiet(); help = false; W.npart = 0; last = SDL_GetPerformanceCounter(); }
            if (front_screen() != F_NONE && !hushed) { hushed = true; snd_quiet(); }                        /* menus and the pause: the mission falls silent; it picks up its endless sounds by itself */
            if (hushed) W.liftsound = false;
            snd_song(front_song());
            int dw, dh;
            SDL_GL_GetDrawableSize(win, &dw, &dh);
            if (dw > 16 && dh > 16 && front_screen() != F_NONE) {
                if (front_behind()) draw(dw, dh, s_mode, pixel, 0, false, 0, fps); else gfx_clear(dw, dh);
                front_draw(&W, dw, dh, s_pad);
                if (front_screen() == F_KEYS) { touch_draw(); gfx_ui_flush(dw, dh); }
            }
            if (wf) wavput(wf, 800);
            if (film && fo) { static uint8_t *o; if (!o) o = malloc((size_t)dw * dh * 4); if (o) { gfx_read(dw, dh, o); fwrite(o, 4, (size_t)dw * dh, fo); } }
            if (autot && pic && at_.f == picat) { uint8_t *o = malloc((size_t)dw * dh * 4); if (o) { gfx_read(dw, dh, o); png_write(pic, dw, dh, o, true); free(o); } }
            SDL_GL_SwapWindow(win);
            continue;
        }

        hushed = false;
#ifndef __ANDROID__
        if (away && !s_fingers && (autot || (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS))) { away = false; capture(true, !autot); relx = rely = 0; }      /* back from a menu or another window: no click needed */
#endif
#ifdef __ANDROID__
        { bool pads = false; for (int i = 0; i < 4; i++) pads |= s_pads[i].c && !isfar(i); if (!pads) s_fingers = true; }           /* nothing connected: the buttons are there from the start */
#endif
        if (s_fingers) {
            int dw, dh; bool stop = false;
            SDL_GL_GetDrawableSize(win, &dw, &dh);
            kbd = clock;
            const int pick = help ? -1 : fingers(dw, dh, me, &stop, &info, dt);
            if (pick >= 0) sw = 10 + pick;
            if (stop) { touch_reset(); front_open(F_PAUSE); }
        }
        const Uint8 *ks = SDL_GetKeyboardState(NULL);
        hum[W.active] = true;
        if (SDL_GetKeyboardFocus() == win) {
            if (!ks[SDL_SCANCODE_SPACE] && !autot) s_space = false;
            me->mx += ks[SDL_SCANCODE_D] - ks[SDL_SCANCODE_A]; me->my += ks[SDL_SCANCODE_W] - ks[SDL_SCANCODE_S];
            me->run |= ks[SDL_SCANCODE_LSHIFT]; if (a->win == WIN_STORE) s_space |= ks[SDL_SCANCODE_SPACE] != 0; else me->jump |= ks[SDL_SCANCODE_SPACE];
            if (s_cmd.on && grab) { s_cmd.x += relx * .012f; s_cmd.y += rely * .012f; float n = hypotf(s_cmd.x, s_cmd.y); if (n > 1) { s_cmd.x /= n; s_cmd.y /= n; } relx = rely = 0; }
            if (grab && a->win == WIN_MAP && (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK)) { win_mapmove(&W, W.active, -relx * 1.5f, -rely * 1.5f, 1, 0, false); relx = rely = 0; }
            if (grab) { if (relx || rely || me->mx != 0 || me->my != 0) kbd = clock; me->lookx += relx * .0022f; me->looky -= rely * .0022f; if (a->win != WIN_STORE && a->win != WIN_MAP) { const bool down = SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK; s_press &= down; me->fire |= down && !s_press; } }
        }
        if (s_space && a->win == WIN_STORE) me->fire = true;
        { static int held; int r = again(&held, &s_arrowt, a->win == WIN_STORE ? s_arrow : 0, dt); if (r) me->bagy = r; }
        bool focus = autot || (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS);
        for (int i = 0; i < 4; i++) {
            Pad *P = &s_pads[i];
            SDL_GameController *p = P->c;
            bool one = i == s_p1;
            s_by = 1;
            if (!p || !focus || isfar(i)) continue;
            #define AX(x) SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_##x)
            #define BIT(n) (1u << SDL_CONTROLLER_BUTTON_##n)
            uint32_t b = 0;
            for (int k = 0; k < SDL_CONTROLLER_BUTTON_MAX; k++) if (SDL_GameControllerGetButton(p, k)) b |= 1u << k;
            uint32_t d = b & ~P->was, u = P->was & ~b;
            P->was = b;
            if (guest() && !one) { if (d && s_p1 < 0) s_p1 = i; continue; }          /* only one player at the machine of a guest */
            if (!one && P->ch < 0) { if (d & ~BIT(BACK)) { if (s_p1 < 0 && ((d & BIT(START)) || clock - kbd > 30)) { s_p1 = i; P->wait = P->back = P->combo = false; } else join(i); } continue; }       /* waiting: START plays along with the keyboard, any other button joins */
            int c = one ? W.active : P->ch;
            s_by = one ? 1 : P->num;
            bool cmdr = one;                        /* has somebody to give orders to */
            for (int k = 0; k < 4; k++) cmdr |= commandable(k);
            Input *q = &in[c];
            Char *pc = &W.ch[c];
            hum[c] = true;
            float lx = stick(AX(LEFTX)), ly = stick(AX(LEFTY)), rx = stick(AX(RIGHTX)), ry = stick(AX(RIGHTY)), rt = AX(TRIGGERRIGHT) / 32767.f;
            const bool map = pc->win == WIN_MAP;
            const float ln = hypotf(lx, ly);
            if (cmdr && s_cmd.on) {                 /* B is held with the right thumb, so the left stick chooses. Somebody who was walking keeps walking until the stick lets go or turns */
                if (!s_cmd.seen) { s_cmd.seen = true; s_cmd.ax = lx; s_cmd.ay = ly; s_cmd.ready = ln < .5f; }
                else if (!s_cmd.ready) s_cmd.ready = ln < .4f || lx * s_cmd.ax + ly * s_cmd.ay < .8f * ln * hypotf(s_cmd.ax, s_cmd.ay);
                if (s_cmd.ready) { if (ln > .5f) { s_cmd.x = lx; s_cmd.y = ly; } lx = ly = 0; P->still = true; }
                if (hypotf(rx, ry) > .5f) { s_cmd.x = rx; s_cmd.y = ry; }
                rx = ry = 0;
            } else if (P->still) { if (ln > .35f) lx = ly = 0; else P->still = false; }                     /* the choice must not turn into a step */
            const float lt = AX(TRIGGERLEFT) / 32767.f;
            if (lt > .35f && !P->lt && !map && !(b & BIT(BACK))) { q->load = true; if (one) s_pad = true; }
            P->lt = lt > .35f;
            if (map) {
                float z = (rt > .12f ? rt : 0) - (lt > .12f ? lt : 0);
                int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
                win_mapmove(&W, c, lx * ln * dh * .95f * dt, ly * ln * dh * .95f * dt, z != 0 ? expf(z * dt * 1.7f) : 1, d & BIT(DPAD_UP) ? 1 : d & BIT(DPAD_DOWN) ? -1 : 0, (d & BIT(A)) != 0);
                lx = ly = rt = 0;
            }
            q->mx += lx; q->my -= ly;
            q->lookx += rx * fabsf(rx) * 3.4f * dt + rx * .6f * dt; q->looky -= (ry * fabsf(ry) * 2.2f + ry * .4f) * dt;
            q->fire |= rt > .35f;
            if (one && (d || rt > .35f || fabsf(lx) + fabsf(ly) > .3f)) { s_pad = true; s_fingers = false; }
            if (hypotf(lx, ly) > .93f) q->run = true;
            q->jump |= (b & BIT(A)) != 0 && pc->win != WIN_STORE && !map;
            if (help && (d & ~BIT(START)) && !(b & BIT(BACK))) help = false;
            if (b & BIT(BACK)) {                    /* held: special functions */
                if (d & BIT(BACK)) P->back = true;  /* a fresh press, not one held while plugging in */
                if (d & ~BIT(BACK)) P->combo = true;
                if (d & BIT(A)) q->force = true;
                if (one && guest()) continue;
                if (one && (d & BIT(B))) { s_p1 = -1; if (!join(i)) s_p1 = i; continue; }                       /* keyboard and controller become two players */
                if (one) {
                    if ((d & BIT(RIGHTSHOULDER)) && !W.goal) dmap = 1;         /* other maps only on the testing ground */
                    if ((d & BIT(LEFTSHOULDER)) && !W.goal) dmap = -1;
                    if (d & BIT(DPAD_UP)) { s_juke = s_juke + 1 >= SONGS ? -1 : s_juke + 1; note("MUSIK: %s", snd_songname(s_juke), 0); }
                    if (d & BIT(DPAD_DOWN)) { s_juke = -1; note("MUSIK: %s", "AUS", 0); }
                    if (d & (BIT(DPAD_LEFT) | BIT(DPAD_RIGHT))) { int v = d & BIT(DPAD_RIGHT) ? 10 : -10; s_volfx = imax(0, imin(100, s_volfx + v)); s_volmu = imax(0, imin(100, s_volmu + v)); soundset(); note("%s %d", "LAUTSTÄRKE", s_volfx); }
                    if (d & BIT(RIGHTSTICK)) monmode();
                } else if (d & BIT(B)) { leave(i, false); hum[c] = false; memset(q, 0, sizeof *q); }
                continue;
            }
            if (u & BIT(BACK)) { if (P->back && !P->combo) q->win = 10 + WIN_MAP; P->back = P->combo = false; }
            bool bag = pc->win == WIN_STORE;
            if (d & BIT(A)) { if (bag) q->bagx = 1; else if (!map) q->use = true; }
            if (d & BIT(X)) { if (bag) q->drop = true; else q->reload = true; }
            if (d & BIT(Y)) q->win = 1;
            if (d & BIT(B)) { if (pc->win) q->win = -1; else if (cmdr) { s_cmd.pad = true; s_cmd.t = 0; } }
            if ((u & BIT(B)) && s_cmd.pad) cmd_release();
            if (d & BIT(RIGHTSTICK)) { if (bag) q->info = true; else pc->lamp = !pc->lamp; }
            if ((d & BIT(LEFTSTICK)) && one) { nextview(); info = 3; }
            if (pc->win) {                          /* an open window: left and right leaf through the tabs, up and down through the things */
                if (d & BIT(DPAD_RIGHT)) q->win = 1;
                if (d & BIT(DPAD_LEFT)) q->win = 2;
                int r = again(&P->rep.dir, &P->rep.t, bag ? ((b & BIT(DPAD_DOWN)) != 0) - ((b & BIT(DPAD_UP)) != 0) : 0, dt);
                if (r) q->bagy = r;
            } else { if (d & BIT(DPAD_RIGHT)) q->gun = 1; if (d & BIT(DPAD_LEFT)) q->gun = -1; if ((d & BIT(DPAD_UP)) && cmdr) { s_cmd.to = -1; cmd_point(); } if ((d & BIT(DPAD_DOWN)) && cmdr) cmd_rally(); }
            int dir = d & BIT(RIGHTSHOULDER) ? 1 : d & BIT(LEFTSHOULDER) ? -1 : 0;
            if (cmdr && s_cmd.on) { if (dir) cmd_next(dir); dir = 0; }
            if (dir && one) sw = dir;
            else if (dir) {                         /* further players change among the free ones */
                int n = freechar(P->num, P->ch, dir);
                if (n >= 0) { int o = P->ch; W.ch[o].win = WIN_VIEW; P->ch = n; W.ch[n].cool = 0; if (g_own[o] == P->num && !W.ch[o].dead) { leads(); order_changed(&W, o, n); } else toteam(o); hum[o] = false; hum[n] = true; in[n] = (Input){ 0 }; in[o] = (Input){ 0 }; }
            }
            if (d & BIT(START)) { if (help || (autot && !game)) help = !help; else front_open(F_PAUSE); }
        }
        s_by = 1;
        if (guest()) {
            dmap = 0; if (sw) { const int8_t v = (int8_t)sw; net_send(0, M_SWITCH, &v, 1); sw = 0; }
            guest_step(&in[W.active], dt);
        } else { host_inputs(in, hum); leads(); memcpy(s_hum, hum, sizeof s_hum); }
        if (dmap) {
            mi = (mi + dmap + nm) % nm;
            if (!loadmap(maps[mi])) { if (autot) { printf("Karte %d: %s\n", maps[mi], g_err); return 1; } SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SuperHiredGuns", g_err, win); break; }
            info = 4; last = SDL_GetPerformanceCounter(); continue;
        }
        if (!guest()) {
            leads(); g_sndtap = net_mode() == NET_HOST ? sync_sound : NULL;
            if (!(help && W.goal) || others()) { world_step(&W, in, hum, dt); deaths(dt); remarks(dt); }            /* reading the help stops the mission, unless somebody else is playing */
            g_sndtap = NULL;
        }
        if (sw) lead(sw >= 10 ? sw - 10 : freechar(1, W.active, sw));
        cmd_step(dt);
        if (!guest()) host_tell(front_screen() != F_NONE);
        snd_song(W.overt > 0 ? 10 : s_juke >= 0 ? s_juke : help ? 0 : -1);             /* title music while the help page is open */
        int dw, dh;
        SDL_GL_GetDrawableSize(win, &dw, &dh);
        if (dw > 16 && dh > 16) draw(dw, dh, s_mode, pixel, dt, help, info, fps);
        if (!autot || getenv("HG_LAHM")) quicken(&pixel, getenv("HG_LAHM") ? (float)atof(getenv("HG_LAHM")) / (getenv("HG_STARR") ? 1 : pixel * pixel) : dt, front_screen() == F_NONE && (!help || autot) && (autot || (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS)));
        if (wf) wavput(wf, 800);
        if (film && fo) { static uint8_t *o; if (!o) o = malloc((size_t)dw * dh * 4); if (o) { gfx_read(dw, dh, o); fwrite(o, 4, (size_t)dw * dh, fo); } }
        if (autot && pic && at_.f == picat) { uint8_t *o = malloc((size_t)dw * dh * 4); if (o) { gfx_read(dw, dh, o); png_write(pic, dw, dh, o, true); free(o); } }
        SDL_GL_SwapWindow(win);
    }
    if (wf) wavclose(wf);
    if (fo) fclose(fo);
    if (silent) printf("%d Tonpuffer geliefert\n", s_calls);
    if (autot) for (int b = 0; b < 3; b++) { printf("Klang %s:", b == 0 ? "Chip" : b == 1 ? "Fast" : "Extra"); for (int i = 1; i < 32; i++) if (snd_count[b][i]) printf(" %d:%d", i, snd_count[b][i]); printf("\n"); }
    if (s_dev) SDL_CloseAudioDevice(s_dev);
    if (guest()) guest_over();
    net_close(); net_bye();
    if (!autot) { front_suspend(&W); savecfg(cfg, pixel); }      /* closing the window in a mission keeps it */
    SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit();
    return at_.fail != 0;
}
