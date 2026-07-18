/*
 * sys/mman.h - wincompat shim.
 *
 * iperf3 creates a temp file with mkstemp(), ftruncate()s it to the block
 * size, then mmap()s it PROT_READ|PROT_WRITE, MAP_SHARED as the per-stream
 * send/receive buffer, and later munmap()s it.  The fd is unlinked right
 * after creation, so the mapping is effectively private anonymous memory.
 *
 * On Windows we back this with a plain heap allocation.  We track each
 * mapping's base+size so munmap() can free it.  The "fd" returned by our
 * mkstemp() shim is an anonymous file handle that we keep but never read or
 * write through (the buffer lives in the heap allocation, not the file).
 */
#ifndef IPERF_WC_SYS_MMAN_H
#define IPERF_WC_SYS_MMAN_H

#include <sys/types.h>

#ifndef PROT_NONE
#define PROT_NONE   0x0
#endif
#ifndef PROT_READ
#define PROT_READ   0x1
#endif
#ifndef PROT_WRITE
#define PROT_WRITE  0x2
#endif
#ifndef PROT_EXEC
#define PROT_EXEC   0x4
#endif

#ifndef MAP_SHARED
#define MAP_SHARED  0x01
#endif
#ifndef MAP_PRIVATE
#define MAP_PRIVATE 0x02
#endif
#ifndef MAP_FAILED
#define MAP_FAILED  ((void *)-1)
#endif

#ifdef __cplusplus
extern "C" {
#endif
void *mmap(void *addr, size_t length, int prot, int flags, int fd, long long offset);
int   munmap(void *addr, size_t length);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_SYS_MMAN_H */
