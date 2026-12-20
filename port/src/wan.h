/* Playing across the internet without touching a router. A small script on a web server (port/web/index.php) only introduces the machines to each other: the host gets a code of six digits,
 * a guest brings the code, and both learn under which addresses the other one can be reached. Then both send to each other at the same time, which opens the way through both routers,
 * and from there on everything goes directly from machine to machine. Routers that show another address to everybody (mobile networks, some companies) make that impossible. */
#ifndef HG_WAN_H
#define HG_WAN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct Link Link;                       /* a reliable stream of bytes like TCP, made of UDP packets */
bool wan_ready(void);                           /* does this program know a server? */
void wan_host(void); void wan_join(const char *code); void wan_stop(void);
void wan_full(bool yes);                        /* host: nobody is missing any more, the server closes the code until somebody is */
void wan_bye(void);                             /* at the end of the program: waits until the server has been told that the code is given back, a second and a half at most */
bool wan_on(void);
const char *wan_code(void);                     /* host: six digits, "" = not yet */
const char *wan_note(void);                     /* what is going on or went wrong, German, "" = nothing */
bool wan_failed(void);
Link *wan_next(void);                           /* a new connection, NULL = none. Call it often: it does all the work */
int  link_write(Link *l, const uint8_t *d, int n);      /* how much was taken */
int  link_read(Link *l, uint8_t *d, int n);     /* 0 = nothing at the moment, -1 = the other side is gone */
size_t link_waiting(const Link *l);             /* bytes the other side has not confirmed */
void link_close(Link *l);
void link_numbers(const Link *l, float *ms, int *sent, int *again);      /* round trip, packets, repeated ones */
#endif
