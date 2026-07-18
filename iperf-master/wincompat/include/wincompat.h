/*
 * wincompat.h - Windows (Win10+) compatibility shim for iperf3.
 *
 * This header is force-included (-include wincompat.h) before any system
 * headers on MinGW-w64 builds.  It pulls in the Winsock equivalents of the
 * POSIX socket headers that iperf3 expects, and provides declarations for
 * POSIX functions that are missing or behave differently under Win32.
 *
 * Only Win10+ is targeted, so we use the modern Winsock2 / IP Helper APIs.
 */
#ifndef IPERF_WINCOMPAT_H
#define IPERF_WINCOMPAT_H

/* Must be defined before including winsock2.h / windows.h. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00  /* Windows 10 */
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mswsock.h>
#include <signal.h>

/* Prevent iperf's own <sys/socket.h> etc. from re-including by providing the
 * POSIX header names as thin wrappers around the winsock symbols already in
 * scope.  The shim headers live in wincompat/include/. */

/* ---- errno / EAI / signal compatibility ---- */
#include <errno.h>

/* Winsock errors are not the same as errno values.  iperf3 expects the POSIX
 * errno namespace (EINPROGRESS, ETIMEDOUT, etc.) to be set after a failed
 * winsock call.  We provide a translation via WSAErrno() in wincompat.c and
 * remap via macros so the usual "errno = ..." assignments work. */

/* Map the BSD/POSIX socket constants that iperf3 references onto winsock. */
#ifndef EINPROGRESS
#define EINPROGRESS     WSAEWOULDBLOCK
#endif
#ifndef ETIMEDOUT
#define ETIMEDOUT       WSAETIMEDOUT
#endif
#ifndef ENOTSUP
#define ENOTSUP         WSAEOPNOTSUPP
#endif

/* ssize_t is provided by modern MinGW corecrt.h; no typedef needed. */
#include <sys/types.h>
#include <stdio.h>

/* Windows has no POSIX signal-set API.  iperf3 uses sigset_t / sigemptyset /
 * sigaddset / pthread_sigmask to block SIGTERM in a worker thread.  We
 * provide a stub type + no-op functions so the code compiles and threads
 * are not signal-blocked (acceptable on Windows where pthread cancel is
 * used instead). */
#ifndef _SIGSET_T_DEFINED
typedef int sigset_t;
#define _SIGSET_T_DEFINED
#endif
#ifndef sigemptyset
#define sigemptyset(set)   (*(set) = 0)
#endif
#ifndef sigfillset
#define sigfillset(set)    (*(set) = ~0)
#endif
#ifndef sigaddset
#define sigaddset(set,sig) ((void)(set),(void)(sig))
#endif
#ifndef sigdelset
#define sigdelset(set,sig) ((void)(set),(void)(sig))
#endif

/* u_char / u_short used in iperf3 socket code. */
#ifndef _UCHAR_DEFINED
typedef unsigned char  u_char;
typedef unsigned short u_short;
typedef unsigned int   u_int;
#define _UCHAR_DEFINED
#endif

/* iperf3 uses the BSD 'uint' typedef in a handful of struct fields.  Windows
 * headers don't define it; vxworks-only path in iperf.h does. */
#ifndef _UINT_TYPEDEF
typedef unsigned int uint;
#define _UINT_TYPEDEF
#endif

/* fcntl / F_GETFL / F_SETFL / O_NONBLOCK.  MinGW's <fcntl.h> doesn't
 * define the POSIX fcntl(2) interface; net.c uses it for non-blocking
 * sockets.  We implement fcntl via ioctlsocket(FIONBIO). */
#include <fcntl.h>
#ifndef F_GETFL
#define F_GETFL  3
#endif
#ifndef F_SETFL
#define F_SETFL  4
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x4000  /* only used as a flag we recognize */
#endif
#ifdef __cplusplus
extern "C" {
#endif
int fcntl(int fd, int cmd, ...);
#ifdef __cplusplus
}
#endif

/* poll(2): iperf3's net.c uses it for non-blocking connect timeout, but
 * only includes <poll.h> when HAVE_POLL_H is defined (it isn't on Windows).
 * Pull in our poll.h shim (which defines struct pollfd + poll()) so it's
 * always visible, regardless of HAVE_POLL_H. */
#include <poll.h>

/* SIGPIPE doesn't exist on Windows (writes to closed sockets fail with
 * WSAECONNRESET instead).  Provide a harmless fake so iperf3's
 * signal(SIGPIPE, SIG_IGN) compiles.  iperf_catch_sigend installs handlers
 * for SIGINT/SIGTERM/SIGHUP, which mingw's <signal.h> does provide. */
#ifndef SIGPIPE
#define SIGPIPE 13
#endif
#ifndef SIGHUP
#define SIGHUP  1
#endif

/* fork / setsid: no real equivalent on Windows.  iperf3's daemon() fallback
 * (guarded by !HAVE_DAEMON) uses them; we instead force HAVE_DAEMON on
 * (via iperf_config.win.h) and provide a Windows daemon() that just
 * detaches the console.  Declare no-op stubs here in case other code paths
 * reference them. */
#ifndef fork
pid_t fork(void);
#endif
#ifndef setsid
pid_t setsid(void);
#endif

/* ---- gethostname / getaddrinfo / getnameinfo ----
 * All provided by <winsock2.h>/<ws2tcpip.h> when linking -lws2_32. */

/* ---- inet_pton / inet_ntop ----
 * Provided by <ws2tcpip.h> on Win10.  Declare explicitly if the header
 * version is conservative. */
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif
#ifndef INET6_ADDRSTRLEN
#define INET6_ADDRSTRLEN 46
#endif

/* ---- Functions provided by wincompat.c ---- */
#ifdef __cplusplus
extern "C" {
#endif

/* Translate a winsock WSA error into the closest POSIX errno value. */
int     wincompat_wsa_errno(void);
/* Refresh errno from the last winsock error (call on socket failure). */
void    wincompat_set_errno(void);

/* strsignal(3): not in mingw; iperf3 prints signal names in sigend path. */
const char *strsignal(int sig);

/* kill(2): iperf_create_pidfile uses kill(pid, 0) to check if a pid is
 * alive.  On Windows we approximate with OpenProcess. */
int kill(pid_t pid, int sig);

/* strndup(3): mingw lacks it; iperf_auth.c uses it. */
char *strndup(const char *s, size_t n);

/* getline(3): mingw lacks it.  iperf_util.c defines its own when
 * HAVE_GETLINE is unset, but iperf_auth.c references it without a visible
 * declaration.  We provide a declaration here; the iperf_util.c copy or our
 * own (in wincompat.c) supplies the definition.  To avoid a duplicate
 * symbol, wincompat.c only defines getline when the iperf copy is not
 * compiled in (it always is, since HAVE_GETLINE is unset), so we mark the
 * declaration weak-compatible. */
ssize_t getline(char **lineptr, size_t *n, FILE *stream);

int     wincompat_startup(void);   /* call WSAStartup once */

/* Disable the bogus "connection reset" (WSAECONNRESET) behavior on a
 * connected UDP socket.  On Windows, a UDP socket that receives an ICMP
 * "port unreachable" reports WSAECONNRESET on the next recv(), which iperf3
 * treats as a fatal error.  SIO_UDP_CONNRESET (via WSAIoctl) turns this off.
 * Call once per UDP socket, right after creation.  Returns 0 on success. */
int     wincompat_udp_disable_connreset(int fd);

/* close() on Windows: iperf3 calls close() on both Winsock SOCKET handles
 * and real CRT file descriptors.  close() (CRT) does NOT properly release a
 * SOCKET, so sockets leak and stay bound -- on a persistent server this
 * makes the 2nd+ test hang (the new listener can't rebind / datagrams route
 * to stale sockets).  wincompat_close() dispatches to closesocket() for
 * sockets and _close() for real fds.  We #define close to it on Windows. */
int     wincompat_close(int fd);

#ifdef __cplusplus
}
#endif

/* Redirect close() to wincompat_close() so sockets are released with
 * closesocket() (CRT close() leaks SOCKET handles on Windows, which makes a
 * persistent server hang on the 2nd+ test).  Real file fds go to _close().
 * wincompat.c itself calls _close()/closesocket() directly, so this macro
 * is safe there.  Defined last so CRT <unistd.h>/<io.h> declarations are
 * already in scope. */
#define close(fd) wincompat_close(fd)

/* ----------------------------------------------------------------- *
 * setsockopt / getsockopt pointer-arg normalization.
 *
 * winsock's setsockopt takes a 'const char *' for optval whereas the
 * POSIX prototype iperf3 was written against takes 'const void *'.
 * Wrap with an inline cast so the many `setsockopt(s,l,n,&opt,sizeof opt)`
 * call sites compile without per-site (char*) casts.
 *
 * NOTE: we deliberately do NOT macro-wrap bind/connect/listen/accept/
 * socket, because iperf3 uses those names as struct member function
 * pointers (e.g. test->protocol->listen(test)).  winsock's prototypes
 * for those already accept the same sockaddr/socklen_t types, and the
 * int<->SOCKET width difference is benign on Win64 (SOCKET is a 64-bit
 * handle, but file-descriptor-style usage works fine within iperf).
 * ----------------------------------------------------------------- */
#include <sys/types.h>
#include <sys/socket.h>   /* our shim, brings in winsock2 */

static inline int __wc_setsockopt(int s, int l, int n, const void *v, socklen_t len)
{ return setsockopt((SOCKET)(s), (l), (n), (const char *)(v), (int)(len)); }
#define setsockopt(s,l,n,v,len) __wc_setsockopt((s),(l),(n),(v),(len))

static inline int __wc_getsockopt(int s, int l, int n, void *v, socklen_t *len)
{ return getsockopt((SOCKET)(s), (l), (n), (char *)(v), (int*)(len)); }
#define getsockopt(s,l,n,v,len) __wc_getsockopt((s),(l),(n),(v),(len))

/* connect/listen/accept/bind/socket are NOT macro-wrapped: `connect` and
 * `listen` are iperf3 protocol-struct member names (test->protocol->connect,
 * ->listen).  Instead, net.c's timeout_connect() handles WSA error
 * translation inline (see the _WIN32 branch there). */

/* send/recv/sendto/recvfrom: winsock wants 'char *' buffers; POSIX uses
 * 'void *'.  These names are not used as struct members in iperf3, so
 * macro-wrapping is safe.  They also take 'int' lengths. */
static inline int __wc_recv(int s, void *b, int l, int f)
{ int r = recv((SOCKET)(s), (char *)(b), (l), (f));
  if (r == SOCKET_ERROR) wincompat_set_errno(); return r; }
#define recv(s,b,l,f) __wc_recv((s),(b),(l),(f))

static inline int __wc_send(int s, const void *b, int l, int f)
{ int r = send((SOCKET)(s), (const char *)(b), (l), (f));
  if (r == SOCKET_ERROR) wincompat_set_errno(); return r; }
#define send(s,b,l,f) __wc_send((s),(b),(l),(f))

static inline int __wc_recvfrom(int s, void *b, int l, int f, struct sockaddr *a, socklen_t *n)
{ int r = recvfrom((SOCKET)(s), (char *)(b), (l), (f), (a), (int *)(n));
  if (r == SOCKET_ERROR) wincompat_set_errno(); return r; }
#define recvfrom(s,b,l,f,a,n) __wc_recvfrom((s),(b),(l),(f),(a),(n))

static inline int __wc_sendto(int s, const void *b, int l, int f, const struct sockaddr *a, socklen_t n)
{ int r = sendto((SOCKET)(s), (const char *)(b), (l), (f), (a), (int)(n));
  if (r == SOCKET_ERROR) wincompat_set_errno(); return r; }
#define sendto(s,b,l,f,a,n) __wc_sendto((s),(b),(l),(f),(a),(n))

#endif /* IPERF_WINCOMPAT_H */
