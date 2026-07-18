/*
 * sys/sendfile.h - wincompat shim.  iperf3 references sendfile() only under
 * HAVE_SENDFILE which is disabled on Windows, but provide a stub.
 */
#ifndef IPERF_WC_SYS_SENDFILE_H
#define IPERF_WC_SYS_SENDFILE_H

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif
ssize_t sendfile(int out_fd, int in_fd, long long *offset, size_t count);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_SYS_SENDFILE_H */
