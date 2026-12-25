/* Hired Guns raycaster test program - shared declarations.
 * World space: x = east, y = south, z = up, one unit = one map cell (original grid 23 x 23 x 20). */
#ifndef HG_H
#define HG_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { MW = 23, MH = 20, AREA = MW * MW, CELLS = AREA * MH };
enum { TEX = 80 };

/* cell word, plane 1 of the map */
#define C_FLOOR   0x01u
#define C_BLOCK   0x02u
#define C_WATER   0x04u
#define C_PANEL   0x08u
#define C_AUX     0x20u
#define C_OPAQUE  0x40u
#define C_MOVES   0x100u                         /* can be pushed */
#define FLOORT(c) ((c) >> 9 & 3u)
#define BLK(c)    ((c) >> 11 & 63u)
#define WATERT(c) ((c) >> 17 & 3u)
#define PANELT(c) ((c) >> 19 & 3u)
#define VARIANT(c) ((c) >> 23 & 31u)
#define AUXT(c)   ((c) >> 28 & 15u)
#define M_BLOCK   0x0001F802u
#define M_FLOOR   0x00000601u
#define M_PANEL   0x00180008u
#define M_AUX     0xF0000020u

enum { B_WALL = 0, B_CRATE = 1, B_HEAL = 2, B_EXIT = 3, B_SCENERY = 4, B_REPEL = 5, B_TELEPORT = 6, B_PIPE = 7,
       B_STAIRS = 16, B_DOOR = 20, B_NONE = 99 };

/* texture layers */
enum { L_WALL, L_TOP, L_UNDER, L_CRATE, L_CRATETOP, L_FLOOR, L_LIFT, L_STAIN, L_DOOR, L_FRAME, L_STEP, L_BTN_IN, L_BTN_OUT,
       L_TEXT, L_COUNT = L_TEXT + 32 };

/* sprites */
enum { S_SCENERY, S_PIPE, S_AUX, S_MON = S_AUX + 8, S_DEAD = S_MON + 8, S_BITE = S_DEAD + 2, S_FIG = S_BITE + 2, S_FACE = S_FIG + 16, S_FLASH = S_FACE + 4, S_HIT = S_FLASH + 15, S_SENTRY = S_HIT + 36, S_COUNT = S_SENTRY + 4 };
typedef struct { int x, y, w, h; float ox, oz, cw, ch; } Sprite;   /* atlas rect, offset of lower left from cell centre/floor, size in cells */
enum { ATLAS = 1024 };
typedef struct { uint8_t *p; size_t n; } Blob;
extern Blob g_misc, g_fast, g_chip, g_icons, g_font[2], g_items[2], g_phrase[2], g_chars;     /* [0] English, [1] German */
extern int g_lang;                                   /* 1 German, 0 English: the files of the original as well as the texts of the port */
const char *tr(const char *german) __attribute__((format_arg(1)));        /* text.c: the same in the language of the game */
int text_count(void); const char *text_pair(int i, bool english);
extern int g_team[4];                           /* who plays: 0..11 in Characters.dat */
const uint8_t *data_char(int id, int lang);     /* 272 bytes: texts, skills, equipment */
void data_charname(int id, char *out, bool upper);
enum { ITEMREC = 286, ITEMS = 114 };
const uint8_t *item(int id);                    /* record of 286 bytes, NULL if there is none */

typedef struct {
    int num, style, sky, mons[2], atmos, limit;                 /* limit: time for the short missions in units of 12 seconds */
    uint32_t c[CELLS], c2[CELLS], c3[CELLS];
    uint8_t start[4][3];
    uint8_t buttons[32][28], lifts[32][10], doors[32][12];
    uint8_t horizon[4][576];
    uint8_t skyrgb[44][3], planetrgb[44][3];
    uint8_t planet[42][96];
    uint8_t *layers;             /* L_COUNT * TEX * TEX * 4 */
    uint8_t *atlas;              /* ATLAS * ATLAS * 4 */
    Sprite spr[S_COUNT];
    Blob style_gfx, fig[4];
    struct { int cell; uint32_t look; } blocks[32];              /* those that can be pushed; cell 0 = none */
    uint32_t trig[50]; uint16_t trigat[50]; int ntrig; uint8_t story[4590];      /* places where somebody says something */
} Level;

extern char g_err[256];
extern bool g_es;                               /* OpenGL ES 3.0 (Android) instead of OpenGL 3.3 */
bool data_init(const char *dir);                /* folder with the installed Amiga game */
int  data_maps(const int **list);
void data_extra(int num);                       /* tests: one more map in the list, e.g. GEN_MAP */
bool level_load(Level *L, int num);             /* 99 = GEN_MAP: the map gen.c has built */
extern const uint8_t *g_genmap;                 /* set by gen.c, NULL = none */
static inline bool hatches(const Level *L) { return L->style != 4 || L->num == 99; }      /* no eggs hatch in the spaceport of the original; built maps may have some */
extern const uint8_t PAL[32][3];
bool png_write(const char *path, int w, int h, const uint8_t *rgba, bool flip);

/* ---- world ---- */
typedef struct { float x, y, z; } V3;
typedef struct { uint8_t id, dmg, ammo, fresh; } Slot;
enum { BAG = 30, MAXPATH = 96 };
enum { O_FOLLOW, O_HOLD, O_GOTO, O_ATTACK, O_GATHER, O_PICK, ORDERS, O_FIRE, O_HEAL, O_LOOT };      /* orders; fire and heal happen at once, loot = pick up everything around */
enum { WIN_VIEW, WIN_STORE, WIN_MAP, WIN_STATS };
typedef struct {
    float x, y, z, vx, vy, vz, yaw, pitch;
    Slot hand, bag[BAG];
    int bagpos, win;
    bool info, heavy, trig;
    char title[17];
    int sex, race, cls, fitness, physique, agility, experience;     /* fitness 0..65535 */
    uint32_t weight;                                                /* grams */
    int steptone, paintone;                                         /* pitch of footsteps and grunts, different for everybody */
    float stepd, bumpt, paint;
    int order, back, post, post0, foe, goal, npath, ipath; int bend, tries; bool loot, dive; float lx, ly, lz; int16_t path[96];         /* companions, see orders.c */
    int strong, shield, aqua; float strongt, shieldt, aquat, feathert, immunet, armedt, misst, soakt, fallz;      /* powers at work: added strength, item number of the shield and of gills or watertight; seconds left */
    bool holdfire; float postyaw, replan, stuckt, noway, lost, calm, provoked;
    bool dead; int poison, kills; float poisont, deadt, claw, hitdir, stuck, aimt, healt;
    float noammo, noroom, tooheavy, lockt, usedt, blockedt, invalidt, air, hurt;                  /* hurt: no longer used, keeps its place for the saved games */
    int lockkey, usedkey, burst, series;
    float reload, reloadmax, fireshow, scrollpx, swapt, seent, usewait;
    int swapdir, fireanim, fireframe, firex, firecol;
    bool ground, underwater, exited;
    float bob, bobamp, recoil, cool, gcool, shake, flash, turnwait, aimyaw;
    float flashcol[3];
    int lastcell, trail;
    bool lamp;
    char name[16]; int hlevel, leaving; float pullx, pully, pullt; float saidt;
} Char;
typedef struct {
    bool on;
    int kind, type, phys, cx, cy, cz, dir, timer, index, stun;                      /* kind = which of the two pictures of the map; the cell it is in; see monster.c */
    uint8_t plan[4];
    float x, y, z, yaw, hp, hit, fx, fy, fz, t, dur, bite, lx, ly;                  /* what is shown glides from f to the cell */
} Monster;
typedef struct { bool on; int x, y, z, dir, period, count, dens, mode, avoid; float fx, fy, fz, t, px, py, pz; bool loose; float ox, oy, oz, dx, dy, dz; } Ball;      /* fire of the monsters, flies from cell to cell */
typedef struct { float x, y, z, vx, vy, vz, life, max, size, grow, grav; uint8_t rgb[3]; uint8_t type, ramp, born; } Part;      /* born: new since the last look of sync.c; lies where there was a gap, so saved games stay valid */
typedef struct { float x, y, z, nx, ny, nz, size, seed; int kind, born; } Decal;      /* bullet hole (0), soot (1), burn (2): only for the eye, not saved, sent once (born); size 0 = empty; not in the original */
enum { MAXDECAL = 256 };
extern Decal g_decal[MAXDECAL]; extern int g_ndecal;                               /* a ring: g_ndecal is the place of the next one */
void decal_add(const Decal *d);
/* particle types: 0 glowing square, 1 lit square, 2 smoke disc, 3 firefly */
typedef struct { float x, y, z, r, g, b, rad, life, max; } Light;
typedef struct { bool on, rest, born; float x, y, z, vx, vy, vz, turn, spin; int kind; } Shell;             /* empty case */
typedef struct { bool on; int kind, col; float x, y, z, vx, vy, vz, fuse; } Grenade;      /* kind 0 thrown, 1 launched, 2 rocket, 3 energy */
typedef struct { float x, y, z, life; int col, pic; } Hit;
typedef struct { int cell; bool on; float open; int st; float wait, delay; bool locked, remote, moving; int key; } Door;
typedef struct { bool on; int x, y, z, dir, id, owner, arm, hp, phys, turn, range, dens; bool multi, all; float yaw, hit, kick, fz; } Sentry;
typedef struct { bool on; int x, y; float z; int lo, hi, dir, nup, ndown, automove; float pause; bool carry; } Lift;

enum { MAXPART = 6000, MAXLIGHT = 24, MAXMON = 93, MAXBALL = 32, MAXSHELL = 800, MAXSENTRY = 16, MAXBLOCK = 32, MAXSLIDE = 8 };
#define SLIDET .3f                               /* seconds for one cell */
typedef struct { bool on; int cell; uint32_t look; float x, y, z, t; } Slide;      /* a block on its way to a cell, only for the eye */
enum { MON_ORIG, MON_EASY, MON_PEACE };                    /* easy: a quarter of the damage, also a switch of the original */
typedef struct {
    Level L;
    bool dirty;                  /* cell texture must be uploaded */
    bool relight;                /* light volume must be baked again */
    uint8_t anim[CELLS][2];      /* door opening, lift platform height */
    uint8_t light[CELLS][4];
    Char ch[4];
    int active; bool follow, human[4];
    Monster mon[MAXMON]; int nmon, monmode, eggy, eggz;
    Ball ball[MAXBALL]; Sentry sentry[MAXSENTRY]; Slide slide[MAXSLIDE];
    float mont, ballt, fallt, eggt, overt;
    Door door[32]; Lift lift[32];
    Part part[MAXPART]; int npart;
    Shell shell[MAXSHELL]; int nshell;                      /* ring: the oldest goes first */
    Light lt[MAXLIGHT];
    Grenade gr[16];
    Hit hit[16]; int nhit;
    int lang;
    float time;
    char msg[160]; float msgt;
    float trail[4096][3]; int ntrail;
    int fx;                      /* 1 = modern effects, 0 = plain */
    bool liftsound;
    float timeleft;              /* 0 = no limit */
    int goal, nexit, rings;      /* 0 = just looking around, 1 = everybody has to leave, 2 = the first one to reach the exit wins; how many are out; power core rings in place */
    char talk[6][150]; int ntalk;
} World;

typedef struct { float mx, my, lookx, looky; bool fire, use, jump, run, reload, force, drop, info, load; int gun, win, bagy, bagx; } Input;          /* reload also pulls a block, load never does */

bool world_load(World *w, int map);
void world_step(World *w, const Input in[4], const bool human[4], float dt);
void world_bake(World *w);
void world_visuals(World *w, float dt);         /* what only the eye and the ear notice: particles, cases, the endless sound of the place */
static inline int idx3(int x, int y, int z) { return z * AREA + y * MW + x; }
static inline bool in3(int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < MW && y < MW && z < MH; }
float stair_s(int dir, float fx, float fy);     /* 0..1 along the climbing direction (0 N, 1 E, 2 S, 3 W) */
float world_floor(const World *w, float x, float y, float zmax);
bool world_walktest(World *w, char *out, size_t n);
extern const float WATERH[4];
extern float g_near;                                /* test only: the view starts this far ahead of the eye, as in the original picture */
#define EYEH .76f                                /* eyes at three quarters of a cell */
#define FIGS .82f                                /* figures and monsters: .86 of a cell tall, so that faces meet the eye */
float frnd(void);
void say(World *w, const char *t);
void talk(World *w, int group, int who);             /* one of the remarks of the original; group 0-3 pushed aside, 4 start, 5-20 wounds, 21-24 new leader, 25 the charge is set */
void talk_next(World *w);
/* shared with items.c */
Part *padd(World *w, int type, float x, float y, float z, float vx, float vy, float vz, float life, float size, int col);
void light(World *w, float x, float y, float z, float r, float g, float b, float rad, float life);
int  facing(float yaw, float view);              /* which of the four pictures of a figure somebody sees who looks in this direction */
int  mon_pic(const World *w, const Monster *m, float view);
void shoot(World *w, int who, float spread, float damage, int col, int round);      /* round: 0 energy, 1 a real round, 2 the further pellets of one shot (silent) */
void decal_soot(const World *w, float x, float y, float z, float r);
float waterz(const World *w, float x, float y, float z);      /* water surface above this point, -1 = dry */
void eject(World *w, int who, int kind, bool drop);
void blast(World *w, int x, int y, int z, int owner);                        /* $1c826: what a grenade does, cell by cell */
void explode(World *w, float x, float y, float z, int kind, int dir, int col, int owner);       /* kind as in Grenade; dir = where it was flying */
void launch(World *w, int who, int kind, float speed, int col);
void flame(World *w, int who, float power);
void hurt(World *w, Char *c, float amount);
/* monster.c */
const uint8_t *mon_type(int id);
Monster *mon_add(World *w, int type, int cell);
bool mon_wound(World *w, Monster *m, uint32_t amount, int who);       /* true = dead */
bool mon_shot(World *w, Monster *m, uint32_t amount, int who, int series);      /* one round of a burst */
void mon_tick(World *w); void ball_tick(World *w); void mon_fall(World *w);
void mon_step(World *w, float dt);
void player_hurt(World *w, int who, int amount);
int player_in(const World *w, int x, int y, int z);
Monster *mon_in(World *w, int x, int y, int z);
int mon_roll(int mul, int bits);                                        /* the one random number of the original */
void ball_put(World *w, int x, int y, int z, int dir, int period, int dens, int mode, int avoid, float fx, float fy, float fz);      /* fire that travels from cell to cell, starts right here */
void ball_from(World *w, int x, int y, int z, int dir, int period, int dens, int mode, int way, float fx, float fy, float fz);      /* starts in the next cell if there is room; way = direction it must not bounce back against */
void ball_throw(World *w, int who, int dens);                           /* aimed freely */
bool ball_in(const World *w, int x, int y, int z);
/* ---- gear: mines, sentries, powers, wear ---- */
int gear_front(const Char *c);                                          /* cell in front, -1 = outside */
void gear_wear(World *w, Char *c, uint32_t amount);
void gear_fall(World *w, int who, int levels, uint32_t cell);
void gear_step(World *w, int who, float dt);
void gear_soak(World *w, Char *c);
int mine_at(const World *w, int cell);
uint32_t mine_blow(World *w, int cell);
Sentry *sentry_in(World *w, int x, int y, int z);
Sentry *sentry_add(World *w, int id, int cell, int dir, int owner);
bool sentry_place(World *w, int who);
void sentry_loss(World *w, Sentry *s, uint32_t loss);
void sentry_wound(World *w, Sentry *s, uint32_t amount);
void sentry_tick(World *w); void sentry_fall(World *w); void sentry_step(World *w, float dt);
bool psi_cast(World *w, int who, int id);
bool psi_bag(World *w, int who, int id);
/* ---- block: things to push and pull ---- */
int block_front(const World *w, const Char *c);
bool block_push(World *w, int who);
bool block_pull(World *w, int who);
bool block_to(World *w, int src, int dst);
void block_fall(World *w); void block_step(World *w, float dt);
void boomfx(World *w, float x, float y, float z, float power, int col);
bool solidpt(const World *w, float x, float y, float z);
int  hearing(const World *w, float x, float y, float z);     /* volume 0..63 by the distance to the nearest of the four */

/* ---- items ---- */
void items_start(World *w);
void items_step(World *w, int who, const Input *in, bool human, float dt);
int  items_near(const World *w, const Char *c);             /* cell with a container in reach, -1 = none */
void items_weigh(Char *c);
void items_take1(Char *c, int i);
bool items_key(Char *c, int id);                            /* has and uses up a key */
bool items_has(const Char *c, int id);
void items_reload(World *w, Char *c);
void items_body(World *w, int who, int cell);               /* what a dead character carried can be taken from the body */
bool items_selfheal(World *w, Char *c);
bool items_take(World *w, Char *c, int cell);
bool items_cantake(const World *w, const Char *c, int cell);
bool items_socket(World *w, int who);                       /* puts a power core ring into its place in the spaceport */
/* orders.c */
void order_set(World *w, int i, int what, int cell, int foe);
extern int g_leads[4];
bool order_give(World *w, int by, int who, int what, int cell, int foe);      /* by = who gives it; who = -1: all who follow this one; O_FIRE: cell 1 = hold fire */
int  order_aim(World *w, int by, int *cell, int *foe);                         /* what the leader points at: O_ATTACK, O_PICK, O_GOTO, -1 */
void order_changed(World *w, int was, int now);
void order_trail(World *w, int leader);
void order_reset(void);
void order_mark(World *w, int cell, float dt);
const char *order_name(const World *w, int i);
int  order_reach(World *w, int i, int *cells, int max, int limit);
int  item_breath(const Char *c);
bool items_rearm(Char *c);                                  /* takes a loaded gun out of the bag */
int  item_reserve(const Char *c);                           /* rounds in the bag that fit the gun in hand */
bool item_isgun(int id);
extern float g_mark[4];                               /* how long the white star around the life bar still shows a hit, in turns of .08 s ($90 of the original) */
extern int g_softfall, g_softwet;                       /* what a fall costs: 0 as in the original, 1 modern (free from one block), 2 nothing; what water does to the things one carries: 0 as in the original, 1 half, 2 nothing; switches in the options */
extern bool g_autoload;                               /* pulling the trigger of an empty gun loads it; off = it only clicks, as in the original */
extern bool g_friendly;                               /* shots of the players hurt their own people, as in the original; a switch in the options */
bool item_eatable(int id);                               /* food, repair kits, antidote */
bool items_test(char *out, size_t n, World *w);

/* ---- sound ---- */
enum { SB_CHIP, SB_FAST, SB_EXTRA };                        /* the three sample banks of the original */
/* Voices. The original had four channels and nobody could walk and shoot at once; here steps would cut off the shots all the time. So every kind of
 * sound has a voice of its own. The last two bits are the channel of the original and decide about left (0, 3) or right (1, 2). */
enum { V_BOOM = 0, V_MISC = 1, V_DOOR = 2, V_PLACE = 3, V_GUNS = 4, V_BODY = 8, V_LAND = 12, V_PAIN = 14, V_HIT = 18, V_RICO = 22, V_LIFT = 26, V_AIR = 30, V_DRIP = 29, V_FIRE = 34, V_MON = 36, V_BLOCK = 45, VOICES = 48 };
static inline int vgun(int who) { return V_GUNS + (who < 2 ? who : 5 - who); }
static inline int vbody(int who) { return V_BODY + (who < 2 ? who : 5 - who); }
enum { SP_NONE, SP_NORMAL, SP_WIDE };                       /* random pitch: none, +-64, +-256 */
enum { SONGS = 11 };
bool snd_init(void (*lockfn)(bool));
void snd_sfx(int bank, int num, int ch, int vol, int per, int spread);
extern void (*g_sndtap)(int bank, int num, int ch, int vol, int per, int spread);          /* hears every sound too: for the guests of a network game */
void snd_stop(int ch);
extern int snd_count[3][32], snd_cut[96][96];
void snd_ambience(int atmos, int water);
void snd_quiet(void);
int  snd_atmos(void);                            /* endless sound of the place that is running, -1 = none */
void snd_song(int i);
int  snd_songnow(void);
const char *snd_songname(int i);
void snd_options(float vfx, float vmusic, bool a1200, float soften);
void snd_render(int16_t *o, int n, int rate);
bool data_file(const char *name, Blob *b);
bool data_figure(const char *name, Blob *b);

/* ---- original windows ---- */
typedef struct { int w, h; uint8_t *rgba; } Panel;
enum { PANELW = 1024, PANELH = 640, MAPX = 12, MAPY = 15, MAPR = 18, MAPB = 7 };          /* MAP..: margins of the map inside its window */
void win_compose(World *w, int who, int cw, int ch, int style, bool active, const char *key, Panel *out);   /* style 0 frame around the view, 1 strip for the full screen */
void win_wheel(int sel, const char *to, const char *aim, bool fireoff, bool pad, Panel *out);        /* orders around a circle, sel 0 = up, clockwise, -1 none */
void win_map(World *w, int who, int W, int H, int u, float dt, const int *player, const char *hint, Panel *out);       /* the map itself, finer than the window around it; player[4]: who is played by whom */
bool win_mapstate(int who, float *x, float *y, float *tile, int *lev);          /* for the self test */
void win_mapmove(World *w, int who, float dx, float dy, float zoom, int level, bool home);
void win_lines(const char *const *t, int n, const int *cols, int width, int col, bool box, Panel *out);
int  win_width(const char *t);

/* ---- gfx ---- */
typedef struct { float x, y, w, h; } RectF;
typedef struct { int char_id; RectF r; float dim; } ViewReq;
bool gfx_init(void *(*getproc)(const char *));
void gfx_level(World *w);
extern int g_hold;                                          /* guns held in the middle (0) or at the right (1) */
int  gfx_guns(const char *path, int set);                       /* pictures of the guns in the hands, returns how many */
void gfx_frame(World *w, const ViewReq *v, int n, int W, int H, int pixel);   /* renders into the default framebuffer */
void gfx_rect(float x, float y, float w, float h, uint32_t rgba);
void gfx_text(float x, float y, float s, uint32_t rgba, const char *t);
void gfx_sprite2d(int spr, float x, float y, float s, World *w);
void gfx_panel(int slot, const Panel *p, float x, float y, float s, int W, int H);
void gfx_ui_flush(int W, int H);
void gfx_clear(int W, int H);
void gfx_read(int W, int H, uint8_t *rgba);
extern float g_fov;
#endif
