/*
 * netdb.h - wincompat shim.
 * winsock2.h provides getaddrinfo / freeaddrinfo / getnameinfo / gai_strerror
 * under the names iperf3 expects.  We just re-export them and provide the
 * AI_* / EAI_* constants and h_errno.
 */
#ifndef IPERF_WC_NETDB_H
#define IPERF_WC_NETDB_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#ifndef EAI_NONAME
#include <ws2tcpip.h>
#endif

/* h_errno is provided by winsock; ensure a declaration exists. */
#ifndef h_errno
extern int h_errno;
#endif

#ifndef HOST_NOT_FOUND
#define HOST_NOT_FOUND WSAHOST_NOT_FOUND
#endif
#ifndef NO_DATA
#define NO_DATA WSANO_DATA
#endif
#ifndef NO_RECOVERY
#define NO_RECOVERY WSANO_RECOVERY
#endif
#ifndef TRY_AGAIN
#define TRY_AGAIN WSATRY_AGAIN
#endif

#endif /* IPERF_WC_NETDB_H */
