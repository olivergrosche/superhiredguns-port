/* Everything around the missions: title, kind of game, team, world map, briefing, pause, results, saved games. Pictures, fonts and texts of the original. */
#ifndef HG_FRONT_H
#define HG_FRONT_H
#include "hg.h"
enum { G_TEST, G_CAMPAIGN, G_ACTION, G_TRAINING, G_BUILD };                          /* G_BUILD: a map of the builder, GEN_MAP */
enum { F_NONE, F_TITLE, F_KIND, F_LIST, F_TEAM, F_WORLD, F_ASK, F_BRIEF, F_PAUSE, F_FAILED, F_DONE, F_OUTRO, F_SLOTS, F_OPTIONS, F_PLAYERS, F_JOIN, F_WHO, F_KEYS, F_NET, F_NETWAIT, F_CODE, F_BUILD, F_GENCODE, F_GENLIST, F_COUNT };                         /* F_KEYS: arranging the finger buttons; they are drawn by touch.c */
enum { C_NONE, C_QUIT, C_PLAY, C_RESUME, C_LOADED, C_TEST, C_HELP, C_OPTIONS, C_FIRST, C_SEAT, C_SWAP };            /* what the main program has to do */
typedef struct { bool dead; int physique, agility, experience, kills; Slot hand, bag[BAG]; } Member;
typedef struct { int kind, team[4], place, dest, missions, fallen, carry; bool seen[48]; Member m[4]; } Game;     /* carry = the members bring what they had */
typedef struct { int dx, dy; bool ok, back, x, y, start; float ax, ay; int pick; } Nav;          /* pick = 1 + figure a finger has tapped */
typedef struct { int8_t dx; uint8_t ok, back, pick; } FarNav;                         /* what a player at another machine may do on a page of the host */
enum { OPT_VIEW, OPT_PIXEL, OPT_CROSS, OPT_CROSSCOL, OPT_FX, OPT_LANG, OPT_VOLFX, OPT_VOLMU, OPT_CHIP, OPT_PAN, OPT_MON, OPT_FRIEND, OPT_LOAD, OPT_FALL, OPT_WET, OPT_KEYS, OPT_COUNT };
extern int g_opt[OPT_COUNT];                    /* the main program puts its settings in before front_step() and takes them back after C_OPTIONS */
extern Game g_game;
/* several players: how many were asked for, whom each character belongs to (1..4, 0 = nobody special), and what the main program tells about the controllers */
extern int g_players, g_own[4], g_pads, g_okpad, g_newpad, g_seat;          /* controllers present; the one that confirmed (-1 = keyboard); one without a player that pressed A; C_SEAT: player it becomes */
extern bool g_here[5];                          /* players who have a controller */
extern Nav g_nav[5];                            /* what every player does, 0 = controllers without a player */
int  front_turn(void);                          /* the only player who may choose now, 0 = anybody */
int  front_lastowner(void);                     /* team page with all four chosen: the player who chose the last one, else 0 */
void front_wipe(void);                          /* self test: deletes its saved games */
bool front_init(const char *dir);               /* dir: where saved games go */
void front_open(int screen);
int  front_screen(void);
bool front_behind(void);                        /* pause: the mission stands behind the menu */
void front_tap(float x, float y, Nav *n);       /* mouse or finger on the last picture drawn: chooses what lies there */
bool front_spot(int kind, int val, float *x, float *y);                         /* for the self test: where to tap; kind 0 entry, 1 step, 2 undo, 3 ok, 4 place on the map; FS_INET the row with the internet code */
enum { FS_INET = 100 };
void front_hint(const char *t);
/* other machines: the pages on which everybody takes part are shown there too, with the same numbers */
extern int g_me;                                /* number of the player at this machine, 0 = has no seat yet */
extern bool g_away[5];                          /* players who sit at another machine, seen from this one */
enum { MIRROR = 2048 };                         /* room for front_state() */
int front_expected(void);                       /* players the code is meant for, all together */
bool front_shared(void);                        /* is this one of those pages? */
size_t front_state(void *o, int you);           /* host */
bool front_mirror(const void *d, size_t n);     /* guest: shows the page of the host */
int  front_seat(void);                          /* host: somebody from another machine is there: his number, 0 = no seat to be had on this page */
bool front_type(int key);                       /* a key on the page of the network game: part of an address? */
extern bool g_touch;                            /* the last input was a finger: the hints at the bottom say so */
int  front_step(World *w, const Nav *n, float dt);                              /* returns C_... */
void front_draw(const World *w, int W, int H, bool pad);
int  front_song(void);                          /* -1 = silence */
int  front_map(void);                           /* number of the map to play */
int  front_cursor(void);                        /* the figure the cursor is on in the choice of the team (tests) */
int  front_goal(void);                          /* 1 = all have to leave, 2 = the first one wins */
void front_begin(World *w);                     /* after loading: gives the team what it carries */
void front_end(World *w, bool won);             /* mission over; lost with time left = everybody has fallen */
bool front_save(World *w, int slot, bool inside);                               /* slot 0 = automatic */
void front_suspend(World *w);                   /* the program may be ended from outside: keeps a mission in progress as the automatic saved game */
bool front_load(World *w, int slot);            /* fills g_game; slot -1 after the map has been loaded: puts the world back */
int  front_savedmap(int *active);
const char *front_gencode(void);                /* the code on the page of the map builder */
const char *front_kept(int i);                  /* the code of the i-th kept map, NULL past the end */
const char *front_keptname(int i);              /* and its name */
bool front_shows(const char *t);                /* tests: this text (German) is on the last picture */
#endif
