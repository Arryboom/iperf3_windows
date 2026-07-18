/*
 * sys/socket.h - wincompat shim.
 * Provides POSIX socket types/macros/calls by re-exporting winsock2.
 * wincompat.h (force-included) has already pulled in <winsock2.h> and
 * <ws2tcpip.h>, so here we only fill the gaps iperf3 references.
 */
#ifndef IPERF_WC_SYS_SOCKET_H
#define IPERF_WC_SYS_SOCKET_H

/* winsock2.h is brought in by wincompat.h, but be defensive in case this
 * header is the first one included. */
#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <sys/types.h>

#ifndef _SOCKLEN_T_DEFINED
typedef int socklen_t;
#define _SOCKLEN_T_DEFINED
#endif

#ifndef SOCK_CLOEXEC
#define SOCK_CLOEXEC 0
#endif

/* accept4 / sendmsg/recvmsg are not used by iperf3, but define accept4 as
 * a no-op-flag wrapper in case it's referenced. */
static inline int __wc_accept4(SOCKET s, struct sockaddr *a, socklen_t *l, int f)
{ (void)f; return (int)accept(s, a, l); }
#define accept4(s,a,l,f) __wc_accept4((s),(a),(l),(f))

#endif /* IPERF_WC_SYS_SOCKET_H */
