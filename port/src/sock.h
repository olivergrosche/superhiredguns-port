/* sockets of the different systems under the same names, for net.c and wan.c */
#ifndef HG_SOCK_H
#define HG_SOCK_H
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock; typedef int Len;
#define BAD INVALID_SOCKET
#define AGAIN (WSAGetLastError() == WSAEWOULDBLOCK || WSAGetLastError() == WSAEINPROGRESS)
#define shut closesocket
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
typedef int Sock; typedef socklen_t Len;
#define BAD (-1)
#define AGAIN (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR)
#define shut close
#endif
#if defined __APPLE__ || defined _WIN32
#define SENDFLAGS 0
#else
#define SENDFLAGS MSG_NOSIGNAL
#endif
#include <stdbool.h>
static inline bool sock_up(void)
{
#ifdef _WIN32
    static bool done, ok; if (!done) { WSADATA d; ok = WSAStartup(MAKEWORD(2, 2), &d) == 0; done = true; } return ok;
#else
    signal(SIGPIPE, SIG_IGN); return true;                 /* a connection that breaks must not end the game */
#endif
}
static inline void sock_soft(Sock s)            /* never waits */
{
#ifdef _WIN32
    u_long y = 1; ioctlsocket(s, FIONBIO, &y);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
#ifdef __APPLE__
    int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}
#endif
