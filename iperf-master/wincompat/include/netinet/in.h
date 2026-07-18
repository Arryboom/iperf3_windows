/*
 * netinet/in.h - wincompat shim.  winsock2/ws2tcpip provides in_addr,
 * sockaddr_in, IPPROTO_*, INADDR_*, IN6ADDR_*, etc.
 */
#ifndef IPERF_WC_NETINET_IN_H
#define IPERF_WC_NETINET_IN_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

/* IPv6 hop-by-hop / tclass constants iperf3 may reference. */
#ifndef IPV6_TCLASS
#define IPV6_TCLASS 35
#endif
#ifndef IPV6_FLOWINFO_SEND
#define IPV6_FLOWINFO_SEND 33
#endif

#endif /* IPERF_WC_NETINET_IN_H */
