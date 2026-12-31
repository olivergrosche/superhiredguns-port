/* Across the internet: code, way through the routers, and a reliable stream over UDP. See wan.h. Nothing here waits: whatever could (names, the web server) is done by a thread. */
#ifdef _WIN32
#define _CRT_RAND_S                             /* rand_s() */
#endif
#include <stdlib.h>
#include "sock.h"
#include "net.h"
#include "wan.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <pthread.h>
#endif
#include "meet.h"                               /* written by embed.py: HG_MEET, if the one who builds gave an address */
#ifndef HG_MEET
#define HG_MEET ""                              /* address of the script, "https://host/folder/" (http:// only for tests), that introduces players; empty = this program cannot play across the internet */
#endif
enum { MSS = 1150, HEAD = 9, MAXOUT = 4 << 20, WINDOW = 1 << 20, SEGS = 1024, WAYS = 3, KIND = 2 };            /* KIND: raise it whenever the packets change, old and new programs then do not find each other */
typedef struct { struct sockaddr_storage a; Len n; } Addr;
typedef struct { uint32_t a; uint16_t n; uint8_t *d; } Seg;                              /* came before something that is still missing; sorted */
struct Link {
    uint8_t key[8]; Addr to; bool gone; double heard, sent;
    uint8_t *out; size_t cap, nout, off; uint32_t una;                                    /* out[0] has the number una; off bytes of it have been sent once */
    double srtt, var, rto, since, hole, lost, probet; uint32_t probe; bool probing; size_t cwnd, calm;
    struct { uint32_t a, b; } sack[3]; int nsack;
    uint8_t *in; size_t nin, cin; uint32_t next; Seg seg[SEGS]; int nseg; bool ack;
    int packets, again, told;
};
typedef struct { uint8_t key[8]; Addr way[WAYS]; int n, id; double since, last; bool on; } Punch;

static enum { W_OFF, W_NAMES, W_LOOK, W_ASK, W_OPEN, W_PUNCH, W_DONE, W_FAILED } s_st;
static bool s_giver; static char s_code[8], s_token[32], s_note[96], s_mine[300];
static Sock s_s4 = BAD, s_s6 = BAD; static Addr s_stun[4]; static int s_nstun; static char s_seen4[64], s_seen6[80]; static double s_t, s_asked, s_looked;
static bool s_full; static uint8_t s_ask[12], s_secret[16];                                /* the number of our question to the STUN servers; what mark() is made from */
static Punch s_p[8]; static int s_known[64], s_nknown; static Link *s_l[8];

static const char *meet(void) { const char *e = getenv("HG_TREFF"); return e ? e : HG_MEET; }
bool wan_ready(void) { return *meet() != 0; }
bool wan_on(void) { return s_st != W_OFF; }
bool wan_failed(void) { return s_st == W_FAILED; }
const char *wan_code(void) { return s_giver && s_st == W_OPEN ? s_code : ""; }
const char *wan_note(void) { return s_note; }
static void say(const char *t) { snprintf(s_note, sizeof s_note, "%s", t); }
static void fail(const char *t) { say(t); s_st = W_FAILED; }

static void chance(uint8_t *b, int n)           /* numbers nobody can work out */
{
#ifdef _WIN32
    for (int i = 0; i < n; i++) { unsigned v = 0; rand_s(&v); b[i] = (uint8_t)(v >> 11); }
#else
    FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(b, 1, (size_t)n, f) != (size_t)n) for (int i = 0; i < n; i++) b[i] ^= (uint8_t)(rand() >> 7);
    if (f) fclose(f);
#endif
}

/* ---------------------------------------------------------------- the thread: names and one question to the web server at a time */
static struct { atomic_int st; bool names; char body[900], out[3000]; int status; Addr stun[4]; int nstun; unsigned gen; } s_j;         /* st: 0 free, 1 at work, 2 finished */
static unsigned s_gen;
static void timeouts(Sock s, int ms)
{
#ifdef _WIN32
    DWORD t = (DWORD)ms; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&t, sizeof t);
#else
    struct timeval t = { ms / 1000, ms % 1000 * 1000 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
#endif
#ifdef __APPLE__
    int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}
static int reach(Sock s, const struct addrinfo *q, int ms)                                /* connect() that gives up */
{
    sock_soft(s); int e = 0; Len l = sizeof e; fd_set w, x; struct timeval t = { ms / 1000, ms % 1000 * 1000 };
    if (connect(s, q->ai_addr, (Len)q->ai_addrlen) != 0) {
        if (!AGAIN) return -1;
        FD_ZERO(&w); FD_ZERO(&x); FD_SET(s, &w); FD_SET(s, &x);
        if (select((int)s + 1, NULL, &w, &x, &t) <= 0 || getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&e, &l) != 0 || e) return -1;
    }
#ifdef _WIN32
    u_long no = 0; ioctlsocket(s, FIONBIO, &no);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
#endif
    timeouts(s, 6000); return 0;
}
#ifdef _WIN32
#include <winhttp.h>
static int hg_https(const char *url, const char *body, char *out, int size)               /* the status, 0 = no answer */
{
    wchar_t u[400], host[200], path[200]; URL_COMPONENTS c; DWORD st = 0, z = sizeof st, n; int k = 0; memset(&c, 0, sizeof c); c.dwStructSize = sizeof c; c.lpszHostName = host; c.dwHostNameLength = 200; c.lpszUrlPath = path; c.dwUrlPathLength = 200;
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, u, 400) || !WinHttpCrackUrl(u, 0, 0, &c)) return 0;
    HINTERNET a = WinHttpOpen(L"SuperHiredGuns", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), b = NULL, r = NULL; const ULONGLONG end = GetTickCount64() + 12000;
    if (a) { WinHttpSetTimeouts(a, 5000, 5000, 6000, 6000); b = WinHttpConnect(a, host, c.nPort, 0); }              /* the limits first: what is opened later takes them over */
    if (b) r = WinHttpOpenRequest(b, L"POST", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (r && WinHttpSendRequest(r, L"Content-Type: application/x-www-form-urlencoded\r\n", (DWORD)-1, (void *)body, (DWORD)strlen(body), (DWORD)strlen(body), 0) && WinHttpReceiveResponse(r, NULL)
        && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &st, &z, NULL)) while (k < size - 1 && GetTickCount64() < end && WinHttpReadData(r, out + k, size - 1 - k, &n) && n) k += (int)n;
    out[k] = 0; if (r) WinHttpCloseHandle(r); if (b) WinHttpCloseHandle(b); if (a) WinHttpCloseHandle(a);
    return (int)st;
}
#else
int hg_https(const char *url, const char *body, char *out, int size);                     /* mac/pick.m, linux/pick.c, android.c */
#endif
static void ask_server(void)
{
    if (!strncmp(meet(), "https://", 8)) { s_j.out[0] = 0; s_j.status = hg_https(meet(), s_j.body, s_j.out, sizeof s_j.out); return; }
    char host[200], port[8] = "80", req[1600]; const char *m = meet() + (strncmp(meet(), "http://", 7) ? 0 : 7), *sl = strchr(m, '/'); snprintf(host, sizeof host, "%.*s", sl ? (int)(sl - m) : (int)strlen(m), m); s_j.status = 0; s_j.out[0] = 0;
    char *c = strrchr(host, ':'); if (c) { *c = 0; snprintf(port, sizeof port, "%.5s", c + 1); }
    struct addrinfo h, *r = NULL; memset(&h, 0, sizeof h); h.ai_socktype = SOCK_STREAM; if (getaddrinfo(host, port, &h, &r) != 0) return;
    Sock s = BAD; for (struct addrinfo *q = r; q && s == BAD; q = q->ai_next) { s = socket(q->ai_family, SOCK_STREAM, 0); if (s != BAD && reach(s, q, 5000) != 0) { shut(s); s = BAD; } }
    freeaddrinfo(r); if (s == BAD) return;
    const int n = snprintf(req, sizeof req, "POST %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: SuperHiredGuns\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s", sl ? sl : "/", host, (int)strlen(s_j.body), s_j.body);
    static char b[6000]; int k = 0, g;
    if (send(s, req, n, SENDFLAGS) == n) while (k < (int)sizeof b - 1 && (g = (int)recv(s, b + k, (int)sizeof b - 1 - k, 0)) > 0) k += g;
    shut(s); b[k] = 0;
    if (strncmp(b, "HTTP/1.", 7)) return;
    s_j.status = atoi(b + 9); const char *d = strstr(b, "\r\n\r\n"); if (d) snprintf(s_j.out, sizeof s_j.out, "%s", d + 4);
}
static void ask_names(void)                     /* servers that tell a machine what it looks like from outside */
{
    static const char *const H[4][2] = { { "stun.sipgate.net", "3478" }, { "stun.nextcloud.com", "443" }, { "stun.cloudflare.com", "3478" }, { "stun.nextcloud.com", "443" } };
    const char *e = getenv("HG_STUN"); s_j.nstun = 0;
    for (int i = 0; i < 4; i++) {
        char n[100], p[8]; if (e) { if (i) break; snprintf(n, sizeof n, "%.90s", e); char *c = strrchr(n, ':'); if (!c) break; *c = 0; snprintf(p, sizeof p, "%.5s", c + 1); } else { snprintf(n, sizeof n, "%s", H[i][0]); snprintf(p, sizeof p, "%s", H[i][1]); }
        struct addrinfo h, *r = NULL; memset(&h, 0, sizeof h); h.ai_socktype = SOCK_DGRAM; h.ai_family = i == 3 ? AF_INET6 : AF_INET;
        if (getaddrinfo(n, p, &h, &r) != 0 || !r) continue;
        memcpy(&s_j.stun[s_j.nstun].a, r->ai_addr, r->ai_addrlen); s_j.stun[s_j.nstun++].n = (Len)r->ai_addrlen; freeaddrinfo(r);
    }
}
static char s_give[80]; static atomic_int s_giving;                                       /* a code to be given back as soon as the question under way has been answered */
static void work(void)
{
    if (s_j.names) ask_names(); else ask_server();
    if (atomic_exchange(&s_giving, 0)) { char c[8], t[32]; if (!strncmp(s_j.body, "a=open", 6) && sscanf(s_j.out, "OK %7s %31s", c, t) == 2) snprintf(s_give, sizeof s_give, "a=close&c=%s&t=%s", c, t); snprintf(s_j.body, sizeof s_j.body, "%s", s_give); ask_server(); }
    atomic_store(&s_j.st, 2);
}
#ifdef _WIN32
static DWORD WINAPI worker(LPVOID u) { (void)u; work(); return 0; }
#else
static void *worker(void *u) { (void)u; work(); return NULL; }
#endif
static bool job(bool names, const char *body)
{
    if (atomic_load(&s_j.st) != 0) return false;
    s_j.names = names; s_j.gen = s_gen; snprintf(s_j.body, sizeof s_j.body, "%s", body ? body : ""); atomic_store(&s_j.st, 1);
#ifdef _WIN32
    HANDLE h = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (h) { CloseHandle(h); return true; }
#else
    pthread_t t; if (pthread_create(&t, NULL, worker, NULL) == 0) { pthread_detach(t); return true; }
#endif
    atomic_store(&s_j.st, 0); return false;
}

/* ---------------------------------------------------------------- packets */
static struct { double at; Sock s; Addr a; int n; uint8_t d[1300]; } *s_late; static int s_nlate;            /* tests: HG_LEITUNG="lost%,ms,ms more at random" makes the line bad */
static void transmit(Sock s, const void *d, int n, const Addr *a) { if (s != BAD) sendto(s, (const char *)d, n, 0, (const struct sockaddr *)&a->a, a->n); }
static void throw_(const Addr *a, const void *d, int n)
{
    static int lost = -1, ms, more; const Sock s = a->a.ss_family == AF_INET6 ? s_s6 : s_s4;
    if (lost < 0) { const char *e = getenv("HG_LEITUNG"); lost = 0; if (e) sscanf(e, "%d,%d,%d", &lost, &ms, &more); }
    if (!lost && !ms) { transmit(s, d, n, a); return; }
    if (rand() % 100 < lost || n > 1300) return;
    if (!s_late) s_late = calloc(4000, sizeof *s_late);
    if (!s_late || s_nlate >= 4000) return;
    s_late[s_nlate].at = net_clock() + (ms + (more ? rand() % more : 0)) * .001; s_late[s_nlate].s = s; s_late[s_nlate].a = *a; s_late[s_nlate].n = n; memcpy(s_late[s_nlate++].d, d, n);
}
static void late(void) { const double t = net_clock(); for (int i = 0; i < s_nlate; i++) if (s_late[i].at <= t) { transmit(s_late[i].s, s_late[i].d, s_late[i].n, &s_late[i].a); s_late[i--] = s_late[--s_nlate]; } }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int32_t after(uint32_t a, uint32_t b) { return (int32_t)(a - b); }                 /* > 0: a is later */
static bool same(const Addr *a, const Addr *b)
{
    if (a->a.ss_family != b->a.ss_family) return false;
    if (a->a.ss_family == AF_INET) { const struct sockaddr_in *x = (const void *)&a->a, *y = (const void *)&b->a; return x->sin_port == y->sin_port && x->sin_addr.s_addr == y->sin_addr.s_addr; }
    const struct sockaddr_in6 *x = (const void *)&a->a, *y = (const void *)&b->a; return x->sin6_port == y->sin6_port && !memcmp(&x->sin6_addr, &y->sin6_addr, 16);
}
static uint32_t mark(const Addr *a)             /* a number only this address is told: whoever sends it back receives there. So nobody can have the game sent to somebody else */
{
    uint8_t b[18]; int n; if (a->a.ss_family == AF_INET) { const struct sockaddr_in *x = (const void *)&a->a; memcpy(b, &x->sin_addr, 4); memcpy(b + 4, &x->sin_port, 2); n = 6; } else { const struct sockaddr_in6 *x = (const void *)&a->a; memcpy(b, &x->sin6_addr, 16); memcpy(b + 16, &x->sin6_port, 2); n = 18; }
    uint64_t h = 14695981039346656037u; for (int i = 0; i < 32; i++) h = (h ^ s_secret[i % 16]) * 1099511628211u ^ h >> 31; for (int i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u ^ h >> 31; for (int i = 0; i < 16; i++) h = (h ^ s_secret[i]) * 1099511628211u ^ h >> 31;
    return (uint32_t)(h >> 32) | 1;
}
/* key, 'P', our number for this address, the number last heard from there (0 = none yet) */
static void knock(const uint8_t *key, uint32_t theirs, const Addr *a) { uint8_t b[HEAD + 8]; memcpy(b, key, 8); b[8] = 'P'; put32(b + 9, mark(a)); put32(b + 13, theirs); throw_(a, b, sizeof b); }

/* ---------------------------------------------------------------- the stream */
static void sendpart(Link *l, size_t from, size_t n, bool again)                          /* every packet also says what has arrived here */
{
    uint8_t b[HEAD + 9 + 24 + MSS]; int k = HEAD + 9, r = 0; const double t = net_clock(); memcpy(b, l->key, 8); b[8] = 'D'; put32(b + 9, l->una + (uint32_t)from); put32(b + 13, l->next);
    for (int i = 0; i < l->nseg && r < 3; r++) { const uint32_t a = l->seg[i].a; uint32_t e = a + l->seg[i].n; for (i++; i < l->nseg && after(l->seg[i].a, e) <= 0; i++) if (after(l->seg[i].a + l->seg[i].n, e) > 0) e = l->seg[i].a + l->seg[i].n; put32(b + k, a); put32(b + k + 4, e); k += 8; }
    b[17] = (uint8_t)r; if (n) memcpy(b + k, l->out + from, n);
    throw_(&l->to, b, k + (int)n); l->sent = t; l->ack = false; l->packets++; l->again += again;
    if (n && !again && !l->probing) { l->probing = true; l->probe = l->una + (uint32_t)(from + n); l->probet = t; }
}
static void flush_(Link *l)
{
    const double t = net_clock(); if (l->gone) return;
    if (l->off && t - l->since > l->rto) {                                                /* nothing confirmed for too long: the oldest part once more, and slower */
        sendpart(l, 0, l->off > MSS ? MSS : l->off, true); l->since = l->hole = t; l->rto = l->rto * 1.5 > 1 ? 1 : l->rto * 1.5; l->probing = false;
        if (t - l->lost > l->srtt) { l->lost = t; l->calm = l->cwnd / 2 < 8 * MSS ? 8 * MSS : l->cwnd / 2; l->cwnd = l->calm; }
    } else if (l->nsack && t - l->hole > l->srtt * .6 + .012) {                           /* later parts have arrived: send what lies between */
        uint32_t a = l->una; int sent = 0; l->hole = t; l->probing = false;
        for (int i = 0; i < l->nsack && sent < 24; i++) { while (after(l->sack[i].a, a) > 0 && sent < 24) { int32_t n = after(l->sack[i].a, a); if (n > MSS) n = MSS; if ((size_t)(a - l->una) + n > l->off) break; sendpart(l, a - l->una, n, true); a += n; sent++; } if (after(l->sack[i].b, a) > 0) a = l->sack[i].b; }
        if (++l->told > 3) l->nsack = 0;                                                  /* one report is good for so many repairs, then a new one has to come */
        if (t - l->lost > l->srtt) { l->lost = t; l->calm = l->cwnd * 7 / 10 < 8 * MSS ? 8 * MSS : l->cwnd * 7 / 10; l->cwnd = l->calm; }
    }
    while (l->off < l->nout && l->off < l->cwnd) {
        const size_t n = l->nout - l->off > MSS ? MSS : l->nout - l->off, back = n < MSS ? (l->off < MSS - n ? l->off : MSS - n) : 0;         /* room left in the packet: repeat what is not confirmed yet, so a single lost packet does no harm */
        if (!l->off) l->since = t;
        sendpart(l, l->off - back, n + back, false); l->off += n;
    }
    if (l->ack || t - l->sent > 1) sendpart(l, 0, 0, false);
    if (t - l->heard > 10) l->gone = true;
}
static void stash(Link *l, uint32_t a, const uint8_t *d, int n)
{
    int i = l->nseg; while (i > 0 && after(l->seg[i - 1].a, a) > 0) i--;
    if (i > 0 && after(l->seg[i - 1].a + l->seg[i - 1].n, a + n) >= 0) return;            /* there already */
    if (l->nseg == SEGS || after(a, l->next) > WINDOW) return;
    uint8_t *q = malloc(n); if (!q) return;
    memcpy(q, d, n); memmove(l->seg + i + 1, l->seg + i, (l->nseg - i) * sizeof(Seg)); l->seg[i] = (Seg){ a, (uint16_t)n, q }; l->nseg++;
}
static bool take(Link *l, uint32_t a, const uint8_t *d, int n)                            /* the next part of the stream, or something that overlaps it */
{
    const int32_t old = after(l->next, a); if (old < 0) return false;
    if (old >= n) return true;
    const size_t k = n - old; if (l->nin + k > l->cin) { size_t c = l->cin ? l->cin : 8192; while (c < l->nin + k) c *= 2; uint8_t *q = realloc(l->in, c); if (!q) return true; l->in = q; l->cin = c; }
    memcpy(l->in + l->nin, d + old, k); l->nin += k; l->next += (uint32_t)k; return true;
}
static void arrive(Link *l, const uint8_t *b, int n, const Addr *from)
{
    const double t = net_clock(); if (n < HEAD + 9 || b[17] > 3) return;
    const uint32_t seq = get32(b + 9), ack = get32(b + 13); const int r = b[17], k = HEAD + 9 + r * 8; if (n < k) return;
    l->heard = t; if (!same(&l->to, from)) knock(l->key, 0, from);                        /* the key is right: the other side may have moved to another network. It has to show that it receives there, see receive() */
    const int32_t done = after(ack, l->una);
    if (done > 0 && (size_t)done <= l->off) {
        memmove(l->out, l->out + done, l->nout - done); l->nout -= done; l->off -= done; l->una = ack; l->since = t;
        l->cwnd += l->cwnd < l->calm ? (size_t)done : (size_t)done * MSS / l->cwnd; if (l->cwnd > 512 * 1024) l->cwnd = 512 * 1024;
        if (l->probing && after(ack, l->probe) >= 0) { const double m = t - l->probet; l->probing = false; if (l->srtt == 0) { l->srtt = m; l->var = m / 2; } else { const double e = m - l->srtt; l->srtt += e / 8; l->var += ((e < 0 ? -e : e) - l->var) / 4; } }
        l->rto = l->srtt + 4 * l->var + .02; if (l->rto < .05) l->rto = .05; if (l->rto > 1) l->rto = 1;
    }
    if (after(ack, l->una) >= 0) { l->nsack = l->told = 0; for (int i = 0; i < r; i++) { const uint32_t a = get32(b + 18 + i * 8), e = get32(b + 22 + i * 8); if (after(a, l->una) > 0 && after(e, a) > 0 && (size_t)(uint32_t)(e - l->una) <= l->off) { l->sack[l->nsack].a = a; l->sack[l->nsack++].b = e; } } }
    if (n == k || l->nin > MAXOUT) return;                                                /* nobody fetches it: do not take more, the other side will say it again */
    l->ack = true;
    if (!take(l, seq, b + k, n - k)) { stash(l, seq, b + k, n - k); return; }
    while (l->nseg && take(l, l->seg[0].a, l->seg[0].d, l->seg[0].n)) { free(l->seg[0].d); memmove(l->seg, l->seg + 1, --l->nseg * sizeof(Seg)); }
}
int link_write(Link *l, const uint8_t *d, int n)
{
    if (l->gone) return -1;
    if (l->nout + n > MAXOUT) n = (int)(MAXOUT - l->nout);
    if (n <= 0) return 0;
    if (l->nout + n > l->cap) { size_t c = l->cap ? l->cap : 16384; while (c < l->nout + n) c *= 2; uint8_t *q = realloc(l->out, c); if (!q) return 0; l->out = q; l->cap = c; }
    memcpy(l->out + l->nout, d, n); l->nout += n; flush_(l); return n;
}
int link_read(Link *l, uint8_t *d, int n) { if (!l->nin) return l->gone ? -1 : 0; if ((size_t)n > l->nin) n = (int)l->nin; memcpy(d, l->in, n); memmove(l->in, l->in + n, l->nin - n); l->nin -= n; return n; }
size_t link_waiting(const Link *l) { return l->nout; }
void link_numbers(const Link *l, float *ms, int *sent, int *again) { *ms = (float)(l->srtt * 1000); *sent = l->packets; *again = l->again; }
static void sockets(bool on)
{
    for (int v = 0; v < 2; v++) {
        Sock *s = v ? &s_s6 : &s_s4; if (*s != BAD) { if (!on) { shut(*s); *s = BAD; } continue; } if (!on) continue;
        *s = socket(v ? AF_INET6 : AF_INET, SOCK_DGRAM, 0); if (*s == BAD) continue;
        int one = 1, big = 1 << 20; struct sockaddr_storage a; memset(&a, 0, sizeof a); a.ss_family = v ? AF_INET6 : AF_INET; if (v) setsockopt(*s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&one, sizeof one);
        if (!v && g_netlocal) ((struct sockaddr_in *)&a)->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (v && g_netlocal) ((struct sockaddr_in6 *)&a)->sin6_addr = in6addr_loopback;
        sock_soft(*s); setsockopt(*s, SOL_SOCKET, SO_RCVBUF, (const char *)&big, sizeof big); setsockopt(*s, SOL_SOCKET, SO_SNDBUF, (const char *)&big, sizeof big);
#ifdef _WIN32
        DWORD no = 0, got; WSAIoctl(*s, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, NULL, 0, &got, NULL, NULL);                /* "nobody there" about one packet must not break the socket */
#endif
        if (bind(*s, (struct sockaddr *)&a, v ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in)) != 0) { shut(*s); *s = BAD; }
    }
}
static int links(void) { int n = 0; for (int i = 0; i < 8; i++) n += s_l[i] != NULL; return n; }
void link_close(Link *l)
{
    uint8_t b[HEAD]; if (!l) return;
    memcpy(b, l->key, 8); b[8] = 'X'; for (int i = 0; i < 3; i++) throw_(&l->to, b, HEAD);
    for (int i = 0; i < 8; i++) if (s_l[i] == l) s_l[i] = NULL;
    for (int i = 0; i < l->nseg; i++) free(l->seg[i].d);
    free(l->in); free(l->out); free(l);
    if (!links() && s_st == W_OFF) sockets(false);
}

/* ---------------------------------------------------------------- getting through */
static void stun_ask(void) { uint8_t b[20] = { 0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42 }; memcpy(b + 8, s_ask, 12); for (int i = 0; i < s_nstun; i++) transmit(s_stun[i].a.ss_family == AF_INET6 ? s_s6 : s_s4, b, 20, &s_stun[i]); }
static void stun_answer(const uint8_t *b, int n)
{
    for (int i = 20; i + 8 <= n;) {
        const int k = b[i] << 8 | b[i + 1], z = b[i + 2] << 8 | b[i + 3]; const uint8_t *v = b + i + 4; if (i + 4 + z > n) return;
        if ((k == 0x20 || k == 1) && z >= 8) {
            uint8_t a[16]; char t[64]; int p = v[2] << 8 | v[3]; const int w = v[1] == 2 ? 16 : 4; if (z < 4 + w) return;
            memcpy(a, v + 4, w); if (k == 0x20) { p ^= 0x2112; for (int q = 0; q < w; q++) a[q] ^= b[4 + q]; }              /* cookie and number of the question follow each other in the head */
            if (inet_ntop(w == 16 ? AF_INET6 : AF_INET, a, t, sizeof t)) { if (w == 16) snprintf(s_seen6, sizeof s_seen6, "[%s]:%d", t, p); else snprintf(s_seen4, sizeof s_seen4, "%s:%d", t, p); }
            return;
        }
        i += 4 + (z + 3) / 4 * 4;
    }
}
static void mine(void)                          /* all addresses under which this machine might be reached */
{
    struct sockaddr_storage a; Len n = sizeof a; s_mine[0] = 0; size_t k = 0; const char *lan = g_netlocal ? "127.0.0.1" : net_address();
    if (*s_seen6) k += snprintf(s_mine + k, sizeof s_mine - k, "%s,", s_seen6);
    if (*s_seen4) k += snprintf(s_mine + k, sizeof s_mine - k, "%s,", s_seen4);
    if (*lan && s_s4 != BAD && getsockname(s_s4, (struct sockaddr *)&a, &n) == 0) k += snprintf(s_mine + k, sizeof s_mine - k, "%s:%d,", lan, ntohs(((struct sockaddr_in *)&a)->sin_port));
    if (k) s_mine[k - 1] = 0;
}
static int hexkey(const char *t, uint8_t k[8]) { for (int i = 0; i < 8; i++) { unsigned v; if (sscanf(t + i * 2, "%2x", &v) != 1) return 0; k[i] = (uint8_t)v; } return 1; }
static bool fit(const Addr *a)                  /* could a player be there? */
{
    if (a->a.ss_family == AF_INET) { const struct sockaddr_in *q = (const void *)&a->a; const unsigned h = ntohl(q->sin_addr.s_addr) >> 24; return ntohs(q->sin_port) >= 1024 && (g_netlocal || (h && h != 127 && h < 224)); }
    const struct sockaddr_in6 *q = (const void *)&a->a; return ntohs(q->sin6_port) >= 1024 && (g_netlocal || (q->sin6_addr.s6_addr[0] & 0xE0) == 0x20);
}
static bool punch(int id, const char *key, const char *list)                              /* false = no place free just now */
{
    Punch *p = NULL; uint8_t k[8]; if (strlen(key) != 16 || !hexkey(key, k)) return true;
    for (int i = 0; i < 8; i++) if (!s_p[i].on) { p = &s_p[i]; break; }
    if (!p) return false;
    memset(p, 0, sizeof *p); memcpy(p->key, k, 8); p->id = id; p->since = net_clock();
    while (*list && p->n < WAYS) {
        char t[80]; const size_t z = strcspn(list, ", \r\n"); Addr *w = &p->way[p->n]; if (z >= sizeof t) break;
        memcpy(t, list, z); t[z] = 0; list += z + (list[z] == ','); char *c = strrchr(t, ':'); if (!c) { if (!z) break; continue; } *c = 0; const int port = atoi(c + 1);
        memset(w, 0, sizeof *w);
        if (t[0] == '[') { struct sockaddr_in6 *q = (void *)&w->a; char *e = strchr(t, ']'); if (!e) continue; *e = 0; q->sin6_family = AF_INET6; q->sin6_port = htons((uint16_t)port); w->n = sizeof *q; if (inet_pton(AF_INET6, t + 1, &q->sin6_addr) != 1 || s_s6 == BAD) continue; }
        else { struct sockaddr_in *q = (void *)&w->a; q->sin_family = AF_INET; q->sin_port = htons((uint16_t)port); w->n = sizeof *q; if (inet_pton(AF_INET, t, &q->sin_addr) != 1 || s_s4 == BAD) continue; }
        if (fit(w)) p->n++;
        if (*list == ' ' || *list == '\r' || *list == '\n') break;
    }
    p->on = p->n > 0; return true;
}
static Link *s_new[8]; static int s_nnew;
static void through(Punch *p, const Addr *a)    /* both have heard each other: from here on it is a connection */
{
    Link *l = calloc(1, sizeof *l); p->on = false; if (!l) return;
    memcpy(l->key, p->key, 8); l->to = *a; l->heard = l->sent = l->since = net_clock(); l->rto = .25; l->cwnd = 16 * MSS; l->calm = 512 * 1024;
    for (int i = 0; i < 8; i++) if (!s_l[i]) { s_l[i] = l; if (s_nnew < 8) s_new[s_nnew++] = l; return; }
    free(l);
}
static void receive(Sock s)
{
    static uint8_t b[2000]; if (s == BAD) return;
    for (int k = 0; k < 3000; k++) {
        Addr a; memset(&a, 0, sizeof a); a.n = sizeof a.a; const int n = (int)recvfrom(s, (char *)b, sizeof b, 0, (struct sockaddr *)&a.a, &a.n);
        if (n < 0) { if (AGAIN) break; continue; }
        if (n >= 20 && b[0] == 1 && b[1] == 1 && b[4] == 0x21 && b[5] == 0x12 && b[6] == 0xA4 && b[7] == 0x42) { for (int i = 0; i < s_nstun; i++) if (same(&a, &s_stun[i]) && !memcmp(b + 8, s_ask, 12)) { stun_answer(b, n); break; } continue; }        /* only from those who were asked */
        if (n < HEAD) continue;
        Link *l = NULL; for (int i = 0; i < 8 && !l; i++) if (s_l[i] && !memcmp(s_l[i]->key, b, 8)) l = s_l[i];
        if (l) {
            if (b[8] == 'D') arrive(l, b, n, &a); else if (b[8] == 'X') l->gone = true;
            else if (b[8] == 'P' && n >= HEAD + 8) { if (get32(b + 13) == mark(&a)) l->to = a; else knock(l->key, get32(b + 9), &a); }        /* it does receive there: go on to that address; or the other side is not that far yet */
            continue;
        }
        for (int i = 0; i < 8; i++) {
            Punch *p = &s_p[i]; if (!p->on || memcmp(p->key, b, 8)) continue;
            if (b[8] == 'P' && n >= HEAD + 8) { knock(p->key, get32(b + 9), &a); if (get32(b + 13) == mark(&a)) through(p, &a); } else if (b[8] == 'D' && n >= HEAD + 9) knock(p->key, 0, &a);          /* the answer goes to where it came from, even if a router shows another number to everybody. Data already: our last answer was lost there, ask again */
            break;
        }
    }
}
static void heard_of(const char *t)             /* host: the list of guests */
{
    while (t && *t) {
        int id, n = 0; char key[20], list[320]; if (sscanf(t, "%d %17s %319s%n", &id, key, list, &n) < 3) break;
        bool old = false; for (int i = 0; i < s_nknown; i++) old |= s_known[i] == id;
        if (!old && punch(id, key, list)) { if (s_nknown == 64) { memmove(s_known, s_known + 1, 63 * sizeof *s_known); s_nknown--; } s_known[s_nknown++] = id; }
        t = strchr(t + n, '\n'); if (t) t++;
    }
}
static void answer(void)                        /* the thread is done */
{
    const bool mine_ = s_j.gen == s_gen && s_st != W_OFF && s_st != W_FAILED; const int st = s_j.status; char *o = s_j.out;
    if (s_j.names && mine_) { memcpy(s_stun, s_j.stun, sizeof s_stun); s_nstun = s_j.nstun; s_st = W_LOOK; s_t = net_clock(); s_looked = -9; if (!s_nstun) fail("Kein Internet"); atomic_store(&s_j.st, 0); return; }
    if (!mine_) { atomic_store(&s_j.st, 0); return; }
    if (st != 200 || (strncmp(o, "OK\n", 3) && strncmp(o, "NO ", 3))) {
        if (s_st == W_OPEN) { atomic_store(&s_j.st, 0); return; }                         /* asks again soon */
        fail(st == 0 ? "Der Server für die Internet-Codes antwortet nicht" : "Der Server für die Internet-Codes hat gerade ein Problem"); atomic_store(&s_j.st, 0); return;
    }
    if (!strncmp(o, "NO ", 3)) {
        const char *w = o + 3;
        if (s_st == W_OPEN) { if (!strncmp(w, "code", 4)) { s_st = W_ASK; s_code[0] = s_token[0] = 0; s_nknown = 0; } }               /* forgotten there, for instance after a long sleep: a new one */
        else fail(!strncmp(w, "code", 4) ? "Diesen Code gibt es nicht oder nicht mehr" : !strncmp(w, "version", 7) ? "Dort läuft eine andere Version des Spiels" : !strncmp(w, "slow", 4) ? "Zu viele Versuche, bitte eine Minute warten" : !strncmp(w, "full", 4) ? "Das Spiel ist voll" : "Der Server für die Internet-Codes hat gerade ein Problem");
        atomic_store(&s_j.st, 0); return;
    }
    o += 3;
    if (s_st == W_ASK && s_giver) { if (sscanf(o, "%7s %31s", s_code, s_token) == 2) { s_st = W_OPEN; s_asked = net_clock(); say(""); } else fail("Der Server für die Internet-Codes hat gerade ein Problem"); }
    else if (s_st == W_ASK) { int id; char key[20], list[320]; if (sscanf(o, "%d %17s %319s", &id, key, list) == 3) { punch(id, key, list); s_st = W_PUNCH; s_t = net_clock(); say("Verbinde ..."); } else fail("Der Server für die Internet-Codes hat gerade ein Problem"); }
    else if (s_st == W_OPEN) heard_of(o);
    atomic_store(&s_j.st, 0);
}
static void begin(bool host)
{
    wan_stop(); s_gen++; s_giver = host; s_full = false; srand((unsigned)(net_clock() * 1e6) ^ rand()); chance(s_ask, sizeof s_ask); if (!links()) chance(s_secret, sizeof s_secret); s_seen4[0] = s_seen6[0] = s_code[0] = s_token[0] = 0; s_nknown = 0; s_st = W_NAMES; s_t = net_clock(); say(host ? "Hole einen Code ..." : "Suche das Spiel ...");
    if (!sock_up()) { fail("Netzwerk nicht verfügbar"); return; }
    sockets(true); if (s_s4 == BAD && s_s6 == BAD) fail("Netzwerk nicht verfügbar");
}
void wan_host(void) { begin(true); }
void wan_join(const char *code) { begin(false); snprintf(s_code, sizeof s_code, "%.6s", code); }
static void answer(void);
void wan_full(bool yes) { s_full = yes; }
void wan_bye(void) { for (int i = 0; i < 150 && atomic_load(&s_j.st) == 1; i++) net_sleep(10); }
void wan_stop(void)
{
    if (atomic_load(&s_j.st) == 2) answer();
    if (s_giver && (s_st == W_OPEN || s_st == W_ASK)) {                                   /* give the code back: the server forgets it at once */
        const int st = atomic_load(&s_j.st); snprintf(s_give, sizeof s_give, "a=close&c=%s&t=%s", s_code, s_token); s_gen++;
        if (st == 1) atomic_store(&s_giving, 1); else if (*s_token) { atomic_store(&s_j.st, 0); job(false, s_give); }
    }
    s_gen++; s_st = W_OFF; s_note[0] = s_code[0] = 0; memset(s_p, 0, sizeof s_p); while (s_nnew) link_close(s_new[--s_nnew]); if (!links()) sockets(false); }
Link *wan_next(void)
{
    const double t = net_clock(); char b[900];
    if (s_st == W_OFF && !links()) return NULL;
    if (atomic_load(&s_j.st) == 2) answer();
    late(); receive(s_s4); receive(s_s6);
    if (s_st == W_NAMES) { job(true, NULL); if (t - s_t > 12) fail("Kein Internet"); }
    if (s_st == W_LOOK) {
        if (t - s_looked > .35) { s_looked = t; stun_ask(); }
        if ((*s_seen4 && (*s_seen6 || t - s_t > .7)) || (*s_seen6 && t - s_t > 1.5)) { mine(); s_st = W_ASK; s_t = t; } else if (t - s_t > 5) fail("Kein Internet");
    }
    const unsigned kind = g_netlayout * 31 + KIND;
    if (s_st == W_ASK && atomic_load(&s_j.st) == 0) { mine(); if (s_giver) snprintf(b, sizeof b, "a=open&v=%x&e=%s", kind, s_mine); else snprintf(b, sizeof b, "a=join&c=%s&v=%x&e=%s", s_code, kind, s_mine); job(false, b); }
    if (s_st == W_OPEN) {
        if (t - s_looked > 12) { s_looked = t; stun_ask(); }                              /* keeps the way open and notices a new address */
        if (t - s_asked > (links() >= GUESTS ? 10 : 2.5) && atomic_load(&s_j.st) == 0) { s_asked = t; mine(); snprintf(b, sizeof b, "a=wait&c=%s&t=%s&e=%s%s", s_code, s_token, s_mine, s_full ? "&z=1" : ""); job(false, b); }
    }
    bool trying = false;
    for (int i = 0; i < 8; i++) {
        Punch *p = &s_p[i]; if (!p->on) continue;
        if (t - p->since > (s_giver ? 20 : 15)) { p->on = false; continue; }
        trying = true; if (t - p->last > (t - p->since < 3 ? .15 : .5)) { p->last = t; for (int w = 0; w < p->n; w++) knock(p->key, 0, &p->way[w]); }
    }
    if (s_st == W_PUNCH) { if (s_nnew) { s_st = W_DONE; say(""); } else if (!trying) fail("Keine direkte Verbindung möglich (Mobilfunk oder Firmennetz?)"); }
    for (int i = 0; i < 8; i++) if (s_l[i]) flush_(s_l[i]);
    if (!s_nnew) return NULL;
    Link *l = s_new[0]; memmove(s_new, s_new + 1, --s_nnew * sizeof *s_new); return l;
}
