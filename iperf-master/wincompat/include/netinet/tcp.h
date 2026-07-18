/*
 * netinet/tcp.h - wincompat shim.  winsock2 provides TCP_NODELAY and basic
 * TCP sockopt constants.  TCP_INFO / TCP_KEEPIDLE etc. are Linux-specific and
 * not available on Windows; iperf3 guards them with HAVE_* macros.
 */
#ifndef IPERF_WC_NETINET_TCP_H
#define IPERF_WC_NETINET_TCP_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#ifndef TCP_NODELAY
#define TCP_NODELAY 0x0001
#endif
#ifndef TCP_MAXSEG
#define TCP_MAXSEG 2
#endif

/* Windows Sockets has SIO_KEEPALIVE_VALS for keepalive; iperf3 uses
 * TCP_KEEPIDLE/TCP_KEEPINTVL/TCP_KEEPCNT via setsockopt when HAVE_TCP_KEEPALIVE
 * is defined.  We disable that at configure time, so just provide harmless
 * fallbacks. */
#ifndef TCP_KEEPIDLE
#define TCP_KEEPIDLE 4
#endif
#ifndef TCP_KEEPINTVL
#define TCP_KEEPINTVL 5
#endif
#ifndef TCP_KEEPCNT
#define TCP_KEEPCNT 6
#endif

#endif /* IPERF_WC_NETINET_TCP_H */
