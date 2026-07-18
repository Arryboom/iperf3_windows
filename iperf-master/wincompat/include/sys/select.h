/*
 * sys/select.h - wincompat shim.  winsock2 provides select() and the
 * fd_set / FD_* machinery.
 */
#ifndef IPERF_WC_SYS_SELECT_H
#define IPERF_WC_SYS_SELECT_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#endif

#endif /* IPERF_WC_SYS_SELECT_H */
