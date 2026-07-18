/*
 * net/if.h - wincompat shim.  iperf3 uses IFNAMSIZ for the device-bind path
 * (HAVE_SO_BINDTODEVICE / HAVE_IP_BOUND_IF), both disabled on Windows, but
 * the constant is referenced in headers regardless.
 */
#ifndef IPERF_WC_NET_IF_H
#define IPERF_WC_NET_IF_H

#ifndef IFNAMSIZ
#define IFNAMSIZ 16
#endif

#ifdef __cplusplus
extern "C" {
#endif
unsigned int if_nametoindex(const char *ifname);
char        *if_indextoname(unsigned int ifindex, char *ifname);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_NET_IF_H */
