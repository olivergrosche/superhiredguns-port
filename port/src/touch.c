/* Playing with the fingers, for tablets and phones without a controller. No sticks on the screen: a finger that goes down on the left walks, one on the right looks around,
 * a short calm tap on the right shoots, a finger that stays on its spot there keeps firing and can aim at the same time; the left half never shoots (too many shots went off by mistake).
 * Shots go to the crosshair, exactly as with mouse and controller
 * (a first version shot at the spot that was touched: nobody could tell where the rounds went). Everything else has a button at the edge.
 * This file only knows fingers and buttons; main.c turns the result into the same input a controller gives. */
#include "hg.h"
#include "touch.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { FREE, WALK, LOOK, FIRE, BUTTON, DRAG, DONE, MOVE };
typedef struct { bool set, right; float off, y; } Place;                /* distance from the nearer side and from the top, in heights of the screen: fits every screen */
typedef struct { long long id; int role, b; float x0, y0, x, y, px, py, t, far; bool moved, left; Place was; } Finger;
enum { OWN = TB_LOAD + 1, ARRANGE = -2 };                                /* buttons that can be moved; "window" of the page that does it */
static Place s_place[OWN];
static Finger s_f[10];
typedef struct { bool on; float x, y, w, h; const char *t; } Button;
static Button s_b[TB_COUNT];
static float s_w = 1280, s_h = 720, s_run; float g_touchsize = 1;
static uint32_t s_hit;                              /* buttons pressed or let go since the last frame */
static int s_win, s_pick = -1;
static bool s_tap;
static float s_pinch;
static RectF s_other[4], s_own;                     /* s_own: the view of the figure played, only when it is one of four equal ones */
enum { TAPMS = 150, HOLDMS = 300 };                 /* shorter than TAPMS and calm: a tap; still for HOLDMS on the right: keeps firing. In between nothing, a finger may rest */

void touch_reset(void) { memset(s_f, 0, sizeof s_f); s_hit = 0; s_tap = false; s_pick = -1; s_pinch = 0; }
/* Three sizes. Held in both hands the thumbs rest at the sides in the lower half: what a fight needs lies there and is large; orders are above the walking thumb;
 * what is rarely needed is small and at the top. The middle stays free for walking, looking and shooting. All measures in heights of the screen. */
enum { SMALL, MEDIUM, LARGE };
static void put(int b, const char *t, int size, bool right, float off, float y)
{
    static const float W[3] = { .172f, .192f, .236f }, H[3] = { .070f, .086f, .118f };
    const float k = g_touchsize, bw = W[size] * s_h * k, bh = H[size] * s_h * k;
    if (y >= .5f) y = .968f - (.968f - y) * k; else if (y > .27f) y = .275f + (y - .275f) * k;             /* larger ones grow from the lower edge upwards, the column at the left downwards */
    const Place p = b < OWN && s_place[b].set ? s_place[b] : (Place){ true, right, .032f + off * k, y };
    const float m = fminf(p.off * s_h, s_w - bw);
    s_b[b] = (Button){ true, p.right ? s_w - m - bw : m, fminf(p.y * s_h, s_h - bh), bw, bh, t };
}
static void mission(bool crate)
{
    put(TB_PAUSE, "PAUSE", SMALL, false, 0, .135f); put(TB_BAG, "INVENTAR", SMALL, false, .184f, .135f); put(TB_MAP, "KARTE", SMALL, false, .368f, .135f);
    put(TB_LAMP, "LAMPE", SMALL, true, 0, .245f); put(TB_VIEW, "ANSICHT", SMALL, true, .184f, .245f);
    put(TB_TEAM, "TEAM", MEDIUM, false, 0, .275f); put(TB_GO, "DORTHIN", MEDIUM, false, 0, .376f); put(TB_RALLY, "SAMMELN", MEDIUM, false, 0, .477f);
    put(TB_GUN, "WAFFE", MEDIUM, true, 0, .745f); put(TB_LOAD, "LADEN", LARGE, true, 0, .850f);                   /* at the right thumb */
    put(TB_USE, crate && s_win != ARRANGE ? "SCHIEBEN" : "AKTION", LARGE, false, 0, .850f); if (crate) put(TB_PULL, "ZIEHEN", LARGE, false, .252f, .850f);       /* at the left one */
}
static void change(int win) { if (win != s_win) { for (int i = 0; i < 10; i++) if (s_f[i].role != FREE) s_f[i].role = DONE; s_win = win; } }        /* a finger that opened a window does nothing in it */
void touch_own(const RectF *r) { if (r) s_own = *r; else memset(&s_own, 0, sizeof s_own); }
void touch_layout(float w, float h, int win, bool crate, bool food, const RectF *others)
{
    s_w = w; s_h = h;
    change(win);
    memset(s_b, 0, sizeof s_b); memcpy(s_other, others, sizeof s_other);
    if (win == WIN_VIEW) { mission(crate); return; }
    put(TB_TAB, win == WIN_STORE ? "KARTE" : win == WIN_MAP ? "WERTE" : "INVENTAR", LARGE, false, 0, .715f); put(TB_CLOSE, "ZU", LARGE, false, 0, .850f);
    if (win == WIN_STORE) { put(TB_INFO, "INFO", MEDIUM, true, 0, .511f); put(TB_DROP, "ABLEGEN", MEDIUM, true, 0, .612f); if (food) put(TB_EAT, "BENUTZEN", LARGE, true, 0, .715f); put(TB_TAKE, "NEHMEN", LARGE, true, 0, .850f); }
    if (win == WIN_MAP) { put(TB_HOME, "FIGUR", MEDIUM, true, 0, .612f); put(TB_UP, "HÖHER", LARGE, true, 0, .715f); put(TB_DOWN, "TIEFER", LARGE, true, 0, .850f); }
}
/* ---------------------------------------------------------------- the page that arranges the buttons */
static bool s_done;
void touch_arrange(float w, float h)
{
    s_w = w; s_h = h;
    change(ARRANGE);
    memset(s_b, 0, sizeof s_b); memset(s_other, 0, sizeof s_other);
    mission(true);
    const float bw = .30f * h, bh = .086f * h;
    s_b[TB_DONE] = (Button){ true, (w - bw) / 2, .44f * h, bw, bh, "FERTIG" }; s_b[TB_RESET] = (Button){ true, (w - bw) / 2, .55f * h, bw, bh, "STANDARD" };
}
bool touch_arranged(void) { const bool d = s_done; s_done = false; return d; }
void touch_default(void) { memset(s_place, 0, sizeof s_place); }
static bool covers(int b)                                                /* lies on another one */
{
    for (int i = 0; i < TB_COUNT; i++) if (i != b && s_b[i].on && s_b[b].x < s_b[i].x + s_b[i].w && s_b[i].x < s_b[b].x + s_b[b].w && s_b[b].y < s_b[i].y + s_b[i].h && s_b[i].y < s_b[b].y + s_b[b].h) return true;
    return false;
}
static void drag(Finger *f, float x, float y)                            /* x0, y0: where in the button the finger holds it */
{
    Button *b = &s_b[f->b]; const float rim = .010f * s_h;
    b->x = fminf(fmaxf(x - f->x0, rim), s_w - b->w - rim); b->y = fminf(fmaxf(y - f->y0, rim), s_h - b->h - rim);
    const bool right = b->x + b->w / 2 > s_w / 2;
    s_place[f->b] = (Place){ true, right, (right ? s_w - b->w - b->x : b->x) / s_h, b->y / s_h };
}
void touch_save(FILE *f) { for (int i = 0; i < OWN; i++) if (s_place[i].set) fprintf(f, "taste %d %d %.4f %.4f\n", i, s_place[i].right, s_place[i].off, s_place[i].y); }
void touch_load(FILE *f)
{
    int i, right; float off, y;
    while (fscanf(f, " taste %d %d %f %f", &i, &right, &off, &y) == 4) if (i >= 0 && i < OWN && off >= 0 && off < 4 && y >= 0 && y < 1) s_place[i] = (Place){ true, right != 0, off, y };
}
static int at(float x, float y)                     /* the button under a finger, a little larger than it looks */
{
    const float m = .006f * s_h;
    for (int i = 0; i < TB_COUNT; i++) if (s_b[i].on && x >= s_b[i].x - m && x < s_b[i].x + s_b[i].w + m && y >= s_b[i].y - m && y < s_b[i].y + s_b[i].h + m) return i;
    return -1;
}
void touch_event(long long id, int what, float x, float y)
{
    Finger *f = NULL;
    for (int i = 0; i < 10 && !f; i++) if (s_f[i].role != FREE && s_f[i].id == id) f = &s_f[i];
    if (what == 0) {
        for (int i = 0; i < 10 && !f; i++) if (s_f[i].role == FREE) f = &s_f[i];
        if (!f) return;
        const int b = at(x, y);
        if (s_win == ARRANGE) {
            if (b < 0) return;
            for (int i = 0; i < 10; i++) if (s_f[i].role == MOVE && s_f[i].b == b) return;
            *f = (Finger){ .id = id, .role = b < OWN ? MOVE : BUTTON, .b = b, .x0 = x - s_b[b].x, .y0 = y - s_b[b].y, .x = x, .y = y };
            if (b < OWN) f->was = s_place[b];
            return;
        }
        bool walks = false;
        for (int i = 0; i < 10; i++) walks |= s_f[i].role == WALK;
        const bool own = s_own.w > 0 && x >= s_own.x && x < s_own.x + s_own.w && y >= s_own.y && y < s_own.y + s_own.h;     /* four views: its own may lie on the left, the right then holds only the others */
        *f = (Finger){ .id = id, .role = b >= 0 ? BUTTON : s_win != WIN_VIEW ? DRAG : x < s_w * .42f && !walks ? WALK : LOOK, .b = b, .x0 = x, .y0 = y, .x = x, .y = y, .px = x, .py = y, .left = x < s_w * .5f && !own };
        if (b >= 0 && b != TB_PAUSE) s_hit |= 1u << b;
        return;
    }
    if (!f) return;
    f->x = x; f->y = y;
    if (f->role == MOVE) {
        drag(f, x, y);
        if (what == 2) { if (covers(f->b)) s_place[f->b] = f->was; f->role = FREE; }                     /* not on top of another one: goes back */
        return;
    }
    if (s_win == ARRANGE) { if (what == 2) { if (f->role == BUTTON && at(x, y) == f->b) { if (f->b == TB_DONE) s_done = true; if (f->b == TB_RESET) touch_default(); } f->role = FREE; } return; }
    f->far = fmaxf(f->far, hypotf(x - f->x0, y - f->y0));
    if (f->far > .03f * s_h * g_touchsize) f->moved = true;                                    /* a thumb rolls a little when it taps */
    if (what != 2) return;
    if (f->role == BUTTON && f->b == TB_PAUSE && at(x, y) == TB_PAUSE) s_hit |= 1u << TB_PAUSE;           /* on letting go: the menu must not get the rest of this tap */
    if ((f->role == WALK || f->role == LOOK) && !f->moved && f->t * 1000 < TAPMS) {
        int who = -1;
        for (int i = 0; i < 4; i++) if (s_other[i].w > 0 && x >= s_other[i].x && x < s_other[i].x + s_other[i].w && y >= s_other[i].y && y < s_other[i].y + s_other[i].h) who = i;
        if (who >= 0) s_pick = who; else if (!f->left && f->far < .02f * s_h * g_touchsize) s_tap = true;
    }
    f->role = FREE;
}
void touch_frame(Touch *o, float dt)
{
    memset(o, 0, sizeof *o);
    o->zoom = 1; o->pick = s_pick; o->hit = s_hit; o->tap = s_tap;
    s_hit = 0; s_tap = false; s_pick = -1;
    const Finger *drag[2] = { NULL, NULL }; int nd = 0;
    for (int i = 0; i < 10; i++) {
        Finger *f = &s_f[i];
        if (f->role == FREE) continue;
        f->t += dt;
        const float dx = f->x - f->px, dy = f->y - f->py;
        f->px = f->x; f->py = f->y;
        switch (f->role) {
        case WALK: {
            const float R = .085f * s_h;            /* full speed after this way; the starting point follows a finger that goes further */
            float vx = (f->x - f->x0) / R, vy = (f->y - f->y0) / R, n = hypotf(vx, vy);
            if (n > 1.9f) { f->x0 = f->x - vx / n * 1.9f * R; f->y0 = f->y - vy / n * 1.9f * R; }
            if (n < .16f) break;
            const float g = fminf(1, (n - .16f) / .84f) / n;
            o->mx = vx * g; o->my = -vy * g; o->run = n > 1.5f;
            break; }
        case LOOK:
            if (!f->moved && !f->left && f->t * 1000 >= HOLDMS) f->role = FIRE;
            /* fall through */
        case FIRE:                                  /* goes on firing while the finger turns the view */
            o->fire |= f->role == FIRE;
            if (f->moved) { o->yaw += dx / s_h * 2.7f; o->pitch -= dy / s_h * 2.0f; }
            break;
        case BUTTON: o->held |= 1u << f->b; if (f->b == TB_TEAM) { o->wx = (f->x - f->x0) / (.11f * s_h); o->wy = (f->y - f->y0) / (.11f * s_h); const float n = hypotf(o->wx, o->wy); if (n > 1) { o->wx /= n; o->wy /= n; } } break;
        case DRAG: if (nd < 2) drag[nd++] = f; if (f->moved) { o->panx += dx; o->pany += dy; } break;
        }
    }
    if (nd == 2) {                                  /* two fingers on the map: closer and further */
        const float d = hypotf(drag[0]->x - drag[1]->x, drag[0]->y - drag[1]->y);
        if (s_pinch > 0 && d > 1) o->zoom = d / s_pinch;
        s_pinch = d; o->panx *= .5f; o->pany *= .5f;
    } else s_pinch = 0;
    if (s_win == WIN_STORE && nd) {                 /* the list of things runs along with the finger */
        s_run -= o->pany / (.055f * s_h);
        o->scroll = (int)s_run; s_run -= o->scroll;
    } else s_run = 0;
}
void touch_draw(void)
{
    uint32_t held = 0, bad = 0;
    for (int i = 0; i < 10; i++) { if (s_f[i].role == BUTTON || s_f[i].role == MOVE) held |= 1u << s_f[i].b; if (s_f[i].role == MOVE && covers(s_f[i].b)) bad |= 1u << s_f[i].b; }
    for (int i = 0; i < TB_COUNT; i++) if (s_b[i].on) {
        const Button *b = &s_b[i]; const char *t = tr(b->t);
        const bool in = held >> i & 1;
        const float e = fmaxf(2, floorf(s_h * .0022f)), x = floorf(b->x), y = floorf(b->y), w = floorf(b->w), h = floorf(b->h);
        const uint32_t line = bad >> i & 1 ? 0xFF3828FFu : in ? 0xFFD07AFFu : 0xB8C4D890u;
        int n = 0;
        for (const char *p = t; *p; p++) n += (*p & 0xC0) != 0x80;
        float s = floorf(w * .87f / 47);              /* the same size for all: eight letters fit */
        if (s < 1) s = 1;
        gfx_rect(x + e, y + e, w - 2 * e, h - 2 * e, in ? 0x4A3A1CB0u : 0x10161E78u);
        gfx_rect(x + 2 * e, y, w - 4 * e, e, line); gfx_rect(x + 2 * e, y + h - e, w - 4 * e, e, line);          /* the corners stay open, like the frames of the game */
        gfx_rect(x, y + 2 * e, e, h - 4 * e, line); gfx_rect(x + w - e, y + 2 * e, e, h - 4 * e, line);
        gfx_text(floorf(x + (w - (n * 6 - 1) * s) / 2), floorf(y + (h - 7 * s) / 2), s, in ? 0xFFE6B0FFu : 0xEEF2FAD8u, t);
    }
}
bool touch_spot(int b, float *x, float *y) { if (b < 0 || b >= TB_COUNT || !s_b[b].on) return false; *x = s_b[b].x + s_b[b].w / 2; *y = s_b[b].y + s_b[b].h / 2; return true; }
