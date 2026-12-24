/* What travels between the machines of a network game, see net.h */
#ifndef HG_SYNC_H
#define HG_SYNC_H
#include "hg.h"
#include "net.h"
#include "gen.h"
/* one step of a guest's player. The view is the guest's own business (he must not feel the way there and back), so its direction is sent as it is, not as a turn */
enum { K_FIRE = 1, K_JUMP = 2, K_RUN = 4, K_USE = 8, K_RELOAD = 16, K_FORCE = 32, K_DROP = 64, K_INFO = 128, K_LOAD = 256, K_LAMP = 512 };
typedef struct { float mx, my, yaw, pitch; uint16_t keys; int8_t gun, win, bagy, bagx, me; } Keys;      /* me: the figure whose view yaw and pitch are, -1 = none yet */
typedef struct { int map, team[4], goal, kind, limit; char code[GEN_CODE]; uint32_t sum; } Start;          /* code, sum: a built map (GEN_MAP), the guest builds it himself and compares */
typedef struct { int8_t to, what; int cell, foe; } Order;
enum { ST_PLAY, ST_PAUSE, ST_ELSE };            /* what the host is doing */
uint32_t sync_layout(void);
/* host */
void sync_begin(int guest);                     /* a new mission: everything is sent once */
void sync_end(int guest);
void sync_collect(World *w);                    /* after each step: new particles, cases, changes of the light */
bool sync_send(const World *w, int guest, const uint8_t who[4], int you, const int leads[4]);
void sync_sound(int bank, int num, int ch, int vol, int per, int spread);       /* hangs in snd_sfx() while the mission runs */
void sync_keys(int guest, const Keys *k);       /* arrived: kept until the next step */
void sync_input(int guest, int fig, const Char *c, Input *in, bool *lamp);
/* guest */
void sync_reset(void);
bool sync_take(const uint8_t *d, size_t n);     /* a frame has arrived */
typedef struct { bool on; uint8_t who[4]; int you, leads[4]; } Seen;
extern Seen g_seen;
void sync_show(World *w, float dt);             /* puts the newest state into the world, moving things glide */
Keys sync_press(World *w, const Input *in);     /* turns the view at once and packs the rest */
extern int g_syncbytes, g_syncframes;           /* for tests and the line at the bottom */
uint32_t sync_sum(const World *w);              /* test: the same on both sides? */
float sync_yaw(int figure);                     /* guest: where the host thinks it looks */
uint32_t sync_basesum(const World *w);          /* of what has arrived, also when it is not shown yet */
#endif
