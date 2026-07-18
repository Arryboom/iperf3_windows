/*
 * sys/uio.h - wincompat shim.  iperf3 references writev/readv only in
 * code paths guarded by HAVE_UDP_SEGMENT/HAVE_UDP_GRO (Linux-specific), so
 * we provide harmless fallbacks.
 */
#ifndef IPERF_WC_SYS_UIO_H
#define IPERF_WC_SYS_UIO_H

#include <sys/types.h>

struct iovec {
    void  *iov_base;
    size_t iov_len;
};

#ifdef __cplusplus
extern "C" {
#endif
ssize_t readv(int fd, const struct iovec *iov, int iovcnt);
ssize_t writev(int fd, const struct iovec *iov, int iovcnt);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_SYS_UIO_H */
