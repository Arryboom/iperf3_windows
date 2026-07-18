/*
 * poll.h - wincompat shim.
 *
 * winsock2.h already defines `struct pollfd` (for WSAPoll) and the POLL*
 * constants, so we only provide a poll() function that wraps select() for
 * compatibility with iperf3's net.c (which calls poll() directly, not
 * WSAPoll).  wincompat.h force-includes this so the prototype is visible
 * even though HAVE_POLL_H is unset on Windows.
 */
#ifndef IPERF_WC_POLL_SHIM_H
#define IPERF_WC_POLL_SHIM_H

#if !defined(_WINSOCK2API_)
#include <winsock2.h>
#endif

/* winsock2.h provides struct pollfd, POLLIN, POLLOUT, etc. for WSAPoll.
 * Fill in any that might be missing on conservative header sets. */
#ifndef POLLIN
#define POLLIN  0x0001
#endif
#ifndef POLLOUT
#define POLLOUT 0x0004
#endif
#ifndef POLLERR
#define POLLERR 0x0008
#endif
#ifndef POLLHUP
#define POLLHUP 0x0010
#endif
#ifndef POLLNVAL
#define POLLNVAL 0x0020
#endif

#ifdef __cplusplus
extern "C" {
#endif
int poll(struct pollfd *fds, unsigned long nfds, int timeout);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_POLL_SHIM_H */
