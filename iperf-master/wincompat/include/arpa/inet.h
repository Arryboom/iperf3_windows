/*
 * arpa/inet.h - wincompat shim.  winsock2 provides inet_ntop/inet_pton,
 * htonl/ntohl/htons/ntohs.
 */
#ifndef IPERF_WC_ARPA_INET_H
#define IPERF_WC_ARPA_INET_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#ifndef inet_addr
#define inet_addr inet_addr
#endif

#endif /* IPERF_WC_ARPA_INET_H */
