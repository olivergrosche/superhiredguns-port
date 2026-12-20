/* Playing over the network: one machine computes the game (host), up to three others send what their players do and get the changes of the world back (guests).
 * net.c = connections and messages, sync.c = what is in them, main.c = who steers whom. */
#ifndef HG_NET_H
#define HG_NET_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { NET_OFF, NET_HOST, NET_GUEST };
enum { GUESTS = 3, NETGAMES = 4, NET_PORT = 28771, TEST_PORT = 28790 };
enum { M_HELLO = 1, M_WELCOME, M_REFUSED, M_START, M_FRAME, M_STATE, M_INPUT, M_ORDER, M_SWITCH, M_SUM, M_FRONT, M_NAV, M_JOINED = 100, M_LEFT };          /* the last two are not sent, net_next() reports them */
typedef struct { char name[32], addr[48]; double seen; } NetGame;
int  net_mode(void);
bool net_up(void);                              /* guest: accepted by the host */
bool net_open(void);                            /* becomes host: lets others in */
bool net_join(const char *addr);                /* becomes guest; goes on in net_next() */
void net_close(void);
/* across the internet, with a code of six digits; see wan.h */
bool net_meets(void);                           /* does this program know a server for that? */
bool net_world(bool on);                        /* host: gets a code (opens the game too), or stops; those who are connected stay */
void net_full(bool yes);                        /* host: everybody is here, the code lets nobody else in */
void net_bye(void);                             /* at the end of the program: wait a moment until the code is given back */
bool net_worldly(void);
bool net_worldfail(void);                       /* no code to be had, net_note() says why */
const char *net_code(void);                     /* "" = not there yet, net_note() says why */
bool net_joincode(const char *code);            /* guest */
bool net_coming(void);                          /* guest: still looking for the way */
void net_search(void);                          /* asks around in the local network, call it often */
int  net_barred(void);                          /* the system does not let this program into the local network (macOS): number of the error, 0 = all is well */
int  net_games(const NetGame **l);              /* who has answered lately */
const char *net_note(void);                     /* what is going on, a text of the port in German ("" = nothing) */
const char *net_address(void);                  /* of this machine in the local network */
int  net_guests(void);                          /* how many are connected */
bool net_send(int peer, int type, const void *d, size_t n);     /* a guest has only peer 0, the host */
size_t net_waiting(int peer);                   /* bytes that could not be sent yet */
bool net_next(int *peer, int *type, const uint8_t **d, size_t *n);      /* next message; d is valid until the next call */
double net_clock(void);                         /* seconds */
void net_sleep(int ms);
extern int g_netport;                           /* self tests have one of their own, or they walk into a real game on this machine */
extern bool g_netlocal;                         /* tests: never leaves this machine (and wakes no firewall) */
extern uint32_t g_netlayout;                    /* programs whose worlds look different cannot play together */
#endif
