/* Connections for playing over the network: TCP for the game (everything arrives, in order), UDP broadcasts to find games in the local network. Nothing here knows the game. */
#include "sock.h"
#include "net.h"
#include "wan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PROTO = 4, MAXMSG = 1 << 20, MAXQUEUE = 4 << 20 };
typedef struct { Sock s; Link *l; bool on, ready, connecting, told;      /* l: across the internet, see wan.c, instead of s */
    double since; uint8_t *in, *out; size_t nin, nout, cin, cout, used; } Peer;
static Peer s_p[GUESTS];                        /* host: the guests; guest: [0] is the host */
static Sock s_listen = BAD, s_udp = BAD, s_ask = BAD;
static int s_mode;
static char s_note[96], s_name[32]; static bool s_far;                 /* guest: on the way to a host in the internet */
static NetGame s_g[NETGAMES]; static int s_ng;
uint32_t g_netlayout; bool g_netlocal; int g_netport = NET_PORT;
static const char MAGIC[4] = { 'S', 'H', 'G', 'N' };

double net_clock(void)
{
#ifdef _WIN32
    static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec * 1e-9;
#endif
}
void net_sleep(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t = { ms / 1000, ms % 1000 * 1000000L }; nanosleep(&t, NULL);
#endif
}
#define up sock_up
static void soft(Sock s) { int one = 1; sock_soft(s); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one); }         /* never waits; small messages leave at once */
static void note(const char *t) { snprintf(s_note, sizeof s_note, "%s", t); }
const char *net_note(void) { return (s_far || (s_mode == NET_HOST && wan_on())) && *wan_note() ? wan_note() : s_note; }
int net_mode(void) { return s_mode; }
bool net_up(void) { return s_mode == NET_GUEST && s_p[0].on && s_p[0].ready; }
int net_guests(void) { int n = 0; for (int i = 0; i < GUESTS && s_mode == NET_HOST; i++) n += s_p[i].on && s_p[i].ready; return n; }
static void drop(Peer *p) { if (p->on && p->l) link_close(p->l); else if (p->on && p->s != BAD) shut(p->s); free(p->in); free(p->out); memset(p, 0, sizeof *p); p->s = BAD; }
void net_close(void)
{
    wan_stop(); s_far = false;
    for (int i = 0; i < GUESTS; i++) drop(&s_p[i]);
    if (s_listen != BAD) shut(s_listen);
    if (s_udp != BAD) shut(s_udp);
    s_listen = s_udp = BAD; s_mode = NET_OFF; s_note[0] = 0;
}
static bool grow(uint8_t **b, size_t *cap, size_t need)
{
    if (need <= *cap) return true;
    size_t c = *cap ? *cap : 4096; while (c < need) c *= 2;
    uint8_t *q = realloc(*b, c); if (!q) return false;
    *b = q; *cap = c; return true;
}
static void push(Peer *p)                       /* sends what is waiting, as far as the connection takes it */
{
    while (p->on && !p->connecting && p->nout) {
        const int part = (int)(p->nout > 65536 ? 65536 : p->nout), n = p->l ? link_write(p->l, p->out, part) : (int)send(p->s, (const char *)p->out, part, SENDFLAGS);
        if (n > 0) { memmove(p->out, p->out + n, p->nout - n); p->nout -= n; continue; }
        if (p->l ? n < 0 : !AGAIN) p->told = true;             /* broken: reported by net_next() */
        break;
    }
}
static bool post(Peer *p, int type, const void *d, size_t n)
{
    if (!p->on || n > MAXMSG || p->nout + n + 5 > MAXQUEUE || !grow(&p->out, &p->cout, p->nout + n + 5)) return false;
    uint8_t *o = p->out + p->nout; const uint32_t k = (uint32_t)n + 1;
    for (int i = 0; i < 4; i++) o[i] = (uint8_t)(k >> (8 * i));
    o[4] = (uint8_t)type; if (n) memcpy(o + 5, d, n);
    p->nout += n + 5; push(p); return true;
}
bool net_send(int i, int type, const void *d, size_t n) { return i >= 0 && i < GUESTS && s_p[i].ready && post(&s_p[i], type, d, n); }
size_t net_waiting(int i) { return i >= 0 && i < GUESTS && s_p[i].on ? s_p[i].nout + (s_p[i].l ? link_waiting(s_p[i].l) : 0) : 0; }

/* ---------------------------------------------------------------- finding each other */
const char *net_address(void)                   /* the one that would be used to reach the world; no packet is sent for that */
{
    if (g_netlocal) return getenv("HG_ADRESSE") ? getenv("HG_ADRESSE") : "127.0.0.1";          /* tests stay on this machine; HG_ADRESSE: what pictures for the documentation show */
    static double last = -99; static char t[64];
    if (net_clock() - last < 5) return t;
    last = net_clock(); t[0] = 0;
    if (!up()) return t;
    Sock s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a; Len n = sizeof a; if (s == BAD) return t;
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0x0A000001);
    if (connect(s, (struct sockaddr *)&a, sizeof a) == 0 && getsockname(s, (struct sockaddr *)&a, &n) == 0) inet_ntop(AF_INET, &a.sin_addr, t, sizeof t);
    shut(s); return t;
}
static Sock dgram(int port)
{
    Sock s = socket(AF_INET, SOCK_DGRAM, 0); int one = 1; struct sockaddr_in a; if (s == BAD) return BAD;
    soft(s); setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one); setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(g_netlocal ? INADDR_LOOPBACK : INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0) { shut(s); return BAD; }
    return s;
}
#ifdef __APPLE__
/* macOS lets a program into the local network only after the player has said yes. A look for a service by Bonjour makes the system ask. Until then, and after a no, a broadcast fails.
 * Sockets from that time stay shut out even when the player allows it later, so new ones are made as long as it fails. */
#include <dns_sd.h>
#include <poll.h>
static int s_barred;
static void DNSSD_API heard(DNSServiceRef r, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char *n, const char *t, const char *d, void *c) { (void)r; (void)f; (void)i; (void)e; (void)n; (void)t; (void)d; (void)c; }
static void permit(void)
{
    static DNSServiceRef ref; static double asked = -99, tried = -99; const double t = net_clock(); struct sockaddr_in a; char b[5];
    if (g_netlocal) return;
    if (t - tried > 1) {
        const Sock s = dgram(0); tried = t; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)g_netport); a.sin_addr.s_addr = htonl(INADDR_BROADCAST); memcpy(b, MAGIC, 4); b[4] = '.';          /* nobody answers to this */
        if (s != BAD) { const int was = s_barred; s_barred = sendto(s, b, 5, 0, (struct sockaddr *)&a, sizeof a) < 0 && !AGAIN ? errno : 0; shut(s);
            if (was || s_barred) { if (s_ask != BAD) { shut(s_ask); s_ask = BAD; } if (s_mode == NET_HOST && s_udp != BAD) { shut(s_udp); s_udp = dgram(g_netport); } } }
    }
    if (ref && t - asked > 10) { DNSServiceRefDeallocate(ref); ref = NULL; }
    if (!ref && t - asked > 10) { asked = t; if (DNSServiceBrowse(&ref, 0, 0, "_superhiredguns._tcp", NULL, heard, NULL) != kDNSServiceErr_NoError) ref = NULL; }
    if (ref) { struct pollfd p = { DNSServiceRefSockFD(ref), POLLIN, 0 }; if (poll(&p, 1, 0) > 0 && DNSServiceProcessResult(ref) != kDNSServiceErr_NoError) { DNSServiceRefDeallocate(ref); ref = NULL; } }
}
int net_barred(void) { return s_barred; }
#else
static void permit(void) {}
int net_barred(void) { return 0; }
#endif
void net_search(void)                           /* "SHGN?" to everybody, "SHGN!" + name from those who have a game open */
{
    static double last = -9; char b[64]; struct sockaddr_in a; const double t = net_clock();
    if (!up()) return;
    permit();
    if (s_ask == BAD) s_ask = dgram(0);
    if (s_ask == BAD) return;
    if (t - last > 1) {
        last = t; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)g_netport); memcpy(b, MAGIC, 4); b[4] = '?';
        a.sin_addr.s_addr = htonl(INADDR_BROADCAST); if (!g_netlocal) sendto(s_ask, b, 5, 0, (struct sockaddr *)&a, sizeof a);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); sendto(s_ask, b, 5, 0, (struct sockaddr *)&a, sizeof a);       /* two on one machine */
    }
    for (;;) {
        Len n = sizeof a; const int k = (int)recvfrom(s_ask, b, sizeof b - 1, 0, (struct sockaddr *)&a, &n); char ad[48]; int i = 0;
        if (k < 5) { if (k >= 0) continue; break; }
        if (memcmp(b, MAGIC, 4) || b[4] != '!') continue;
        b[k] = 0; inet_ntop(AF_INET, &a.sin_addr, ad, sizeof ad);
        while (i < s_ng && strcmp(s_g[i].addr, ad)) i++;
        if (i == NETGAMES) continue;
        if (i == s_ng) s_ng++;
        snprintf(s_g[i].addr, sizeof s_g[i].addr, "%s", ad); snprintf(s_g[i].name, sizeof s_g[i].name, "%.31s", b + 5); s_g[i].seen = t;
        for (char *q = s_g[i].name; *q; q++) if (*q < 32 || *q > 126) *q = '?';
    }
    for (int i = 0; i < s_ng; i++) if (t - s_g[i].seen > 5) { s_g[i] = s_g[--s_ng]; i--; }
}
int net_games(const NetGame **l) { *l = s_g; return s_mode == NET_HOST ? 0 : s_ng; }      /* not oneself */
static void answer(void)
{
    char b[64]; struct sockaddr_in a; Len n = sizeof a; int k, left = 64;
    if (s_udp == BAD) return;
    while (left-- && (k = (int)recvfrom(s_udp, b, sizeof b, 0, (struct sockaddr *)&a, &n)) >= 0) {
        if (k == 5 && !memcmp(b, MAGIC, 4) && b[4] == '?') { b[4] = '!'; const int m = snprintf(b + 5, sizeof b - 5, "%s", s_name); sendto(s_udp, b, 5 + m, 0, (struct sockaddr *)&a, sizeof a); }
        n = sizeof a;
    }
}

/* ---------------------------------------------------------------- host and guest */
bool net_open(void)
{
    struct sockaddr_in a; int one = 1;
    net_close();
    for (int i = 0; i < GUESTS; i++) s_p[i].s = BAD;
    if (!up() || (s_listen = socket(AF_INET, SOCK_STREAM, 0)) == BAD) { note("Netzwerk nicht verfügbar"); return false; }
#ifndef _WIN32                                  /* there this would let a second program take the same port */
    setsockopt(s_listen, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
#endif
    (void)one; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)g_netport); a.sin_addr.s_addr = htonl(g_netlocal ? INADDR_LOOPBACK : INADDR_ANY);
    if (bind(s_listen, (struct sockaddr *)&a, sizeof a) != 0 || listen(s_listen, 4) != 0) { shut(s_listen); s_listen = BAD; note("Auf diesem Gerät ist schon ein Spiel offen"); return false; }
    soft(s_listen); s_udp = dgram(g_netport);
    if (gethostname(s_name, sizeof s_name - 1) != 0 || !s_name[0]) snprintf(s_name, sizeof s_name, "SuperHiredGuns");
    char *dot = strchr(s_name, '.'); if (dot) *dot = 0;
    s_mode = NET_HOST; return true;
}
bool net_join(const char *addr)
{
    struct addrinfo h, *r = NULL; char port[8]; Peer *p = &s_p[0];
    net_close();
    for (int i = 0; i < GUESTS; i++) s_p[i].s = BAD;
    if (!up() || !addr || !*addr) { note("Keine Adresse"); return false; }
    memset(&h, 0, sizeof h); h.ai_family = AF_INET; h.ai_socktype = SOCK_STREAM; snprintf(port, sizeof port, "%d", g_netport);
    if (getaddrinfo(addr, port, &h, &r) != 0 || !r) { note("Adresse nicht gefunden"); return false; }
    p->s = socket(AF_INET, SOCK_STREAM, 0); if (p->s == BAD) { freeaddrinfo(r); note("Netzwerk nicht verfügbar"); return false; }
    soft(p->s); p->on = p->connecting = true; p->since = net_clock();
    const bool ok = connect(p->s, r->ai_addr, (Len)r->ai_addrlen) == 0 || AGAIN; freeaddrinfo(r);
    if (!ok) { drop(p); note("Keine Verbindung"); return false; }
    s_mode = NET_GUEST; note("Verbinde ..."); return true;
}
static void hello(Peer *p) { uint8_t b[10]; memcpy(b, MAGIC, 4); b[4] = PROTO; b[5] = 0; for (int i = 0; i < 4; i++) b[6 + i] = (uint8_t)(g_netlayout >> (8 * i)); post(p, M_HELLO, b, sizeof b); }
static int room(void)                           /* a free place; if there is none, that of the oldest who has not said who he is */
{
    for (int i = 0; i < GUESTS; i++) if (!s_p[i].on) return i;
    int i = GUESTS; for (int k = 0; k < GUESTS; k++) if (!s_p[k].ready && (i == GUESTS || s_p[k].since < s_p[i].since)) i = k;
    if (i < GUESTS) drop(&s_p[i]);
    return i;
}
static bool near_(const struct sockaddr_in *a)  /* from a network at home (or a tunnel like one); whoever comes from the internet needs the code */
{
    const uint32_t q = ntohl(a->sin_addr.s_addr); return q >> 24 == 10 || q >> 24 == 127 || q >> 20 == 0xAC1 || q >> 16 == 0xC0A8 || q >> 16 == 0xA9FE || q >> 22 == 0x191;
}
static void accept_all(void)
{
    for (int left = 16; left--;) {
        struct sockaddr_in a; Len n = sizeof a; memset(&a, 0, sizeof a); Sock s = accept(s_listen, (struct sockaddr *)&a, &n);
        if (s == BAD) return;
        if (!near_(&a)) { shut(s); continue; }
        soft(s); const int i = room();
        if (i == GUESTS) { shut(s); continue; }
        memset(&s_p[i], 0, sizeof s_p[i]); s_p[i].s = s; s_p[i].on = true; s_p[i].since = net_clock();
    }
}
static void welcome_links(void)                 /* somebody has come through from the internet */
{
    for (Link *l; (l = wan_next()) != NULL;) {
        const int i = s_mode == NET_HOST ? room() : s_p[0].on ? GUESTS : 0;
        if (s_mode == NET_OFF || i == GUESTS || (s_mode == NET_GUEST && (i || !s_far))) { link_close(l); continue; }
        memset(&s_p[i], 0, sizeof s_p[i]); s_p[i].s = BAD; s_p[i].l = l; s_p[i].on = true; s_p[i].since = net_clock();
        if (s_mode == NET_GUEST) { s_far = false; hello(&s_p[i]); }
    }
}
bool net_world(bool on)                         /* host: a code for the internet, or no longer */
{
    if (on && !wan_ready()) return false;
    if (on) { if (s_mode != NET_HOST && !net_open()) return false; wan_host(); } else wan_stop();
    return true;
}
void net_full(bool yes) { wan_full(yes); }
void net_bye(void) { wan_bye(); }
bool net_worldly(void) { return s_mode == NET_HOST && wan_on(); }
bool net_worldfail(void) { return s_mode == NET_HOST && wan_failed(); }
const char *net_code(void) { return s_mode == NET_HOST ? wan_code() : ""; }
bool net_meets(void) { return wan_ready(); }
bool net_joincode(const char *code)
{
    net_close(); for (int i = 0; i < GUESTS; i++) s_p[i].s = BAD;
    if (!wan_ready() || strlen(code) != 6) return false;
    s_mode = NET_GUEST; s_far = true; wan_join(code); return true;
}
bool net_coming(void) { return s_far; }
static int readsome(Peer *p)                    /* -1 = the other side is gone */
{
    for (int k = 0; k < 64; k++) {
        if (p->nin > MAXQUEUE) return 0;
        if (!grow(&p->in, &p->cin, p->nin + 65536)) return -1;
        const int n = p->l ? link_read(p->l, p->in + p->nin, 65536) : (int)recv(p->s, (char *)p->in + p->nin, 65536, 0);
        if (n > 0) { p->nin += n; continue; }
        if (p->l) return n;
        return n == 0 || !AGAIN ? -1 : 0;
    }
    return 0;
}
bool net_next(int *peer, int *type, const uint8_t **d, size_t *n)
{
    if (s_mode == NET_OFF) return false;
    welcome_links();
    if (s_far) { if (!wan_failed()) return false; char t[96]; snprintf(t, sizeof t, "%s", wan_note()); net_close(); note(t); *peer = 0; *type = M_LEFT; *d = NULL; *n = 0; return true; }
    if (s_mode == NET_HOST) { permit(); accept_all(); answer(); }
    static int turn;                                    /* everybody in turn, so nobody can keep the others waiting */
    for (int o = 0, first = turn; o < GUESTS; o++) {
        const int i = (first + o) % GUESTS; Peer *p = &s_p[i];
        if (!p->on) continue;
        *peer = i; *d = NULL; *n = 0;
        if (p->used > 65536 || p->used == p->nin) { memmove(p->in, p->in + p->used, p->nin - p->used); p->nin -= p->used; p->used = 0; }
        if (p->connecting) {                    /* guest: has the other side answered? */
            fd_set w, x; struct timeval t = { 0, 0 }; FD_ZERO(&w); FD_ZERO(&x); FD_SET(p->s, &w); FD_SET(p->s, &x);
            const int k = select((int)p->s + 1, NULL, &w, &x, &t); int e = 0; Len l = sizeof e;
            if (k > 0) getsockopt(p->s, SOL_SOCKET, SO_ERROR, (char *)&e, &l);
            if ((k > 0 && (e || FD_ISSET(p->s, &x))) || net_clock() - p->since > 8) { net_close(); note("Keine Verbindung"); *type = M_LEFT; return true; }
            if (k <= 0) continue;
            p->connecting = false; hello(p);
        }
        push(p);
        const int gone = p->told ? -1 : readsome(p);
        if (s_mode == NET_HOST && p->nin - p->used > 1 << 20) { p->nin = p->used = 0; p->told = true; }          /* a guest only sends keys: this would be those of ten minutes */
        while (p->nin - p->used >= 5) {
            const uint8_t *q = p->in + p->used; const uint32_t k = (uint32_t)q[0] | q[1] << 8 | q[2] << 16 | (uint32_t)q[3] << 24;
            if (k < 1 || k > (s_mode == NET_HOST ? 64u : MAXMSG) || q[4] >= M_JOINED) { p->nin = p->used = 0; p->told = true; break; }
            if (p->nin - p->used < 4 + (size_t)k) break;
            p->used += 4 + (size_t)k;
            if (!p->ready) {                    /* the first message decides */
                if (s_mode == NET_HOST) {
                    const bool same = q[4] == M_HELLO && k == 11 && !memcmp(q + 5, MAGIC, 4) && q[9] == PROTO && ((uint32_t)q[11] | q[12] << 8 | q[13] << 16 | (uint32_t)q[14] << 24) == g_netlayout;
                    if (!same) { post(p, M_REFUSED, NULL, 0); push(p); drop(p); break; }
                    p->ready = true; post(p, M_WELCOME, NULL, 0); *type = M_JOINED; return true;
                }
                if (q[4] == M_WELCOME) { p->ready = true; note("Verbunden"); *type = M_JOINED; return true; }
                net_close(); note("Dort läuft eine andere Fassung des Spiels"); *type = M_LEFT; return true;
            }
            turn = (i + 1) % GUESTS; *type = q[4]; *d = q + 5; *n = k - 1; return true;
        }
        if (!p->on) continue;
        if (gone < 0 || p->told || (!p->ready && net_clock() - p->since > 8)) {
            const bool was = p->ready; *type = M_LEFT;
            if (s_mode == NET_GUEST) { net_close(); note(was ? "Verbindung verloren" : "Keine Verbindung"); return true; }
            drop(p); if (was) return true;
        }
    }
    return false;
}
