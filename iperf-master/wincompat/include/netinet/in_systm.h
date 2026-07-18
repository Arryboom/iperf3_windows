/*
 * netinet/in_systm.h - wincompat shim.  dscp.c includes it conditionally;
 * provide the only type it defines.
 */
#ifndef IPERF_WC_NETINET_IN_SYSTM_H
#define IPERF_WC_NETINET_IN_SYSTM_H

#include <sys/types.h>

#ifndef _NETINET_IN_SYSTM_H_
typedef unsigned short n_short;
typedef unsigned int   n_long;
typedef unsigned int   n_time;
#endif

#endif /* IPERF_WC_NETINET_IN_SYSTM_H */
