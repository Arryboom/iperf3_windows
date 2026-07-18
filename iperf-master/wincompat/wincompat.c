/*
 * wincompat.c - Windows (Win10+) compatibility implementation for iperf3.
 *
 * Provides POSIX functions that MinGW-w64 lacks or implements differently:
 *   - WSAStartup bootstrap + winsock error translation
 *   - poll(2) over select()
 *   - mmap/munmap backed by heap allocation
 *   - mkstemp / ftruncate / unlink fallbacks for the buffer path
 *   - uname / getrusage / setpriority / sysconf
 *   - sendfile stub
 *   - termios no-ops
 *   - readv/writev fallbacks
 *
 * Build: gcc -c wincompat/wincompat.c -I wincompat/include
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mswsock.h>

#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <time.h>

#include "wincompat.h"
#include <sys/utsname.h>
#include <sys/resource.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <termios.h>

/* ----------------------------------------------------------------- *
 * Winsock bootstrap.  Called from a constructor so the application
 * does not need an explicit init.  Also called defensively from
 * wincompat_startup().
 * ----------------------------------------------------------------- */
static int wincompat_done = 0;

static void __attribute__((constructor))
wincompat_ctor(void)
{
    wincompat_startup();
}

/* wincompat_close: dispatch close() to closesocket() for Winsock SOCKET
 * handles and _close() for real CRT file descriptors.  iperf3 uses close()
 * on both; CRT close() does not release a SOCKET, which leaks sockets and
 * makes a persistent server hang on the 2nd+ test. */
int
wincompat_close(int fd)
{
    int optval;
    int optlen = sizeof(optval);
    /* getsockopt succeeds (returns 0) only for valid sockets. */
    if (getsockopt((SOCKET)fd, SOL_SOCKET, SO_TYPE, (char *)&optval,
                   &optlen) == 0) {
        return (closesocket((SOCKET)fd) == 0) ? 0 : -1;
    }
    /* Not a socket (or already closed): treat as a CRT file descriptor. */
    return _close(fd);
}

int
wincompat_startup(void)
{
    if (wincompat_done)
        return 0;
    WORD wVersionRequested = MAKEWORD(2, 2);
    WSADATA wsaData;
    int rc = WSAStartup(wVersionRequested, &wsaData);
    if (rc == 0)
        wincompat_done = 1;
    return rc;
}

/* ----------------------------------------------------------------- *
 * Disable the bogus "connection reset" behavior on a connected UDP
 * socket.  On Windows, a UDP socket that receives an ICMP "port
 * unreachable" (e.g. from a packet sent before the peer was ready)
 * reports WSAECONNRESET on the next recv(), which iperf3 treats as a
 * fatal error (IESTREAMREAD).  SIO_UDP_CONNRESET (WSAIoctl) disables
 * this so recv() simply blocks/returns EWOULDBLOCK instead.
 * Call once per UDP socket, right after creation.
 * ----------------------------------------------------------------- */
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
int
wincompat_udp_disable_connreset(int fd)
{
    BOOL bNewBehavior = FALSE;
    DWORD dwBytesReturned = 0;
    if (WSAIoctl((SOCKET)fd, SIO_UDP_CONNRESET, &bNewBehavior,
                 sizeof(bNewBehavior), NULL, 0, &dwBytesReturned, NULL,
                 NULL) == SOCKET_ERROR) {
        /* Not fatal: some older platforms lack this ioctl. */
        return -1;
    }
    return 0;
}

/* ----------------------------------------------------------------- *
 * Winsock error -> POSIX errno translation.  iperf3 assigns and reads
 * errno around socket calls; winsock sets WSAGetLastError instead.
 * ----------------------------------------------------------------- */
static int
wsa_to_errno(int wsa)
{
    switch (wsa) {
    case 0:                   return 0;
    case WSAEWOULDBLOCK:      return EAGAIN;        /* non-blocking in progress */
    case WSAEINPROGRESS:     return EINPROGRESS;
    case WSAETIMEDOUT:        return ETIMEDOUT;
    case WSAECONNRESET:      return ECONNRESET;
    case WSAECONNREFUSED:    return ECONNREFUSED;
    case WSAECONNABORTED:    return ECONNABORTED;
    case WSAEHOSTUNREACH:    return EHOSTUNREACH;
    case WSAENETUNREACH:     return ENETUNREACH;
    case WSAENETRESET:       return ENETRESET;
#ifndef WSAEPIPE
#define WSAEPIPE 109
#endif
    case WSAEPIPE:           return EPIPE;
    case WSAEMFILE:          return EMFILE;
    case WSAEINVAL:          return EINVAL;
    case WSAEOPNOTSUPP:      return EOPNOTSUPP;
    case WSAEAFNOSUPPORT:    return EAFNOSUPPORT;
    case WSAEADDRINUSE:      return EADDRINUSE;
    case WSAEADDRNOTAVAIL:   return EADDRNOTAVAIL;
    case WSAENOBUFS:         return ENOBUFS;
    case WSAENOTSOCK:        return ENOTSOCK;
    case WSAEDESTADDRREQ:    return EDESTADDRREQ;
    case WSAEMSGSIZE:        return EMSGSIZE;
    case WSAENOPROTOOPT:     return ENOPROTOOPT;
    case WSAEPROTONOSUPPORT: return EPROTONOSUPPORT;
#ifndef WSAESOCKTNOSUPPORT
#define WSAESOCKTNOSUPPORT 10035
#endif
    case WSAESOCKTNOSUPPORT: return EOPNOTSUPP;
    case WSAENETDOWN:        return ENETDOWN;
    default:                 return EIO;
    }
}

void
wincompat_set_errno(void)
{
    errno = wsa_to_errno(WSAGetLastError());
}

int
wincompat_wsa_errno(void)
{
    return wsa_to_errno(WSAGetLastError());
}

/* ----------------------------------------------------------------- *
 * poll(2) over select().  Only the events iperf3 uses (POLLIN/POLLOUT)
 * are implemented.  Returns the number of fds with revents, 0 on timeout,
 * -1 on error with errno set.
 * ----------------------------------------------------------------- */
int
poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
    fd_set rset, wset, eset;
    struct timeval tv, *ptv;
    unsigned long i;
    int maxfd = -1, n, rc;

    FD_ZERO(&rset);
    FD_ZERO(&wset);
    FD_ZERO(&eset);

    for (i = 0; i < nfds; i++) {
        fds[i].revents = 0;
        if (fds[i].fd < 0)
            continue;
        /* On Windows, winsock's fd_set is an array (not a bitmask), so
         * the socket HANDLE value does NOT need to be < FD_SETSIZE; only
         * the number of descriptors must fit (and we have very few).  Do
         * not apply the POSIX fd<FD_SETSIZE index guard here. */
        if (fds[i].events & POLLIN)
            FD_SET(fds[i].fd, &rset);
        if (fds[i].events & POLLOUT)
            FD_SET(fds[i].fd, &wset);
        FD_SET(fds[i].fd, &eset);
        if (fds[i].fd > maxfd)
            maxfd = fds[i].fd;
    }

    if (timeout < 0)
        ptv = NULL;
    else {
        tv.tv_sec = timeout / 1000;
        tv.tv_usec = (timeout % 1000) * 1000;
        ptv = &tv;
    }

    n = select(maxfd + 1, &rset, &wset, &eset, ptv);
    if (n < 0) {
        wincompat_set_errno();
        return -1;
    }
    if (n == 0)
        return 0;

    rc = 0;
    for (i = 0; i < nfds; i++) {
        int fd = fds[i].fd;
        if (fd < 0)
            continue;
        if (FD_ISSET(fd, &rset))
            fds[i].revents |= POLLIN;
        if (FD_ISSET(fd, &wset))
            fds[i].revents |= POLLOUT;
        if (FD_ISSET(fd, &eset))
            fds[i].revents |= POLLERR;
        if (fds[i].revents)
            rc++;
    }
    return rc;
}

/* ----------------------------------------------------------------- *
 * mmap / munmap: heap-backed.  iperf3 unlinks the temp fd right after
 * mkstemp and only ever uses the mapping as an in-memory buffer, so a
 * malloc is functionally equivalent.  We keep a small registry so
 * munmap can free exactly the right pointer.
 * ----------------------------------------------------------------- */
typedef struct wc_map {
    void  *base;
    size_t len;
    struct wc_map *next;
} wc_map_t;

static wc_map_t *wc_maps = NULL;

/* ----------------------------------------------------------------- *
 * fcntl: implement F_GETFL/F_SETFL with O_NONBLOCK via ioctlsocket.
 * net.c uses it only to toggle non-blocking mode for connect timeout.
 * ----------------------------------------------------------------- */
int
fcntl(int fd, int cmd, ...)
{
    va_list ap;
    va_start(ap, cmd);
    if (cmd == F_GETFL) {
        va_end(ap);
        /* We don't track per-fd flags; report blocking (0).  net.c then
         * ORs in O_NONBLOCK and calls F_SETFL. */
        return 0;
    }
    if (cmd == F_SETFL) {
        int arg = va_arg(ap, int);
        va_end(ap);
        if (arg & O_NONBLOCK) {
            u_long mode = 1;  /* non-blocking */
            if (ioctlsocket((SOCKET)fd, FIONBIO, &mode) == SOCKET_ERROR) {
                wincompat_set_errno();
                return -1;
            }
        } else {
            u_long mode = 0;
            if (ioctlsocket((SOCKET)fd, FIONBIO, &mode) == SOCKET_ERROR) {
                wincompat_set_errno();
                return -1;
            }
        }
        return 0;
    }
    va_end(ap);
    errno = EINVAL;
    return -1;
}

void *
mmap(void *addr, size_t length, int prot, int flags, int fd, long long offset)
{
    void *p;
    wc_map_t *m;
    (void)addr; (void)prot; (void)flags; (void)fd; (void)offset;

    if (length == 0) {
        errno = EINVAL;
        return MAP_FAILED;
    }
    p = malloc(length);
    if (!p) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    memset(p, 0, length);
    m = (wc_map_t *)malloc(sizeof(*m));
    if (!m) {
        free(p);
        errno = ENOMEM;
        return MAP_FAILED;
    }
    m->base = p;
    m->len = length;
    m->next = wc_maps;
    wc_maps = m;
    return p;
}

int
munmap(void *addr, size_t length)
{
    wc_map_t *m, **prev;
    (void)length;
    prev = &wc_maps;
    for (m = wc_maps; m; prev = &m->next, m = m->next) {
        if (m->base == addr) {
            *prev = m->next;
            free(m->base);
            free(m);
            return 0;
        }
    }
    /* Allow munmap of a pointer not registered (e.g. MAP_FAILED guard). */
    return 0;
}

/* ----------------------------------------------------------------- *
 * uname: populate from Win32 OS version + computer name.
 * ----------------------------------------------------------------- */
int
uname(struct utsname *buf)
{
    OSVERSIONINFOEXA osvi;
    SYSTEM_INFO si;
    char hostname[256];
    DWORD hlen = sizeof(hostname);

    if (!buf) {
        errno = EFAULT;
        return -1;
    }
    memset(buf, 0, sizeof(*buf));

    memset(&osvi, 0, sizeof(osvi));
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    /* GetVersionEx is deprecated but still returns the manifest-bound
     * version on Win10+, which is fine for display purposes. */
#pragma warning(suppress:4996)
    if (!GetVersionExA((OSVERSIONINFOA *)&osvi)) {
        osvi.dwMajorVersion = 10;
        osvi.dwMinorVersion = 0;
    }

    strncpy(buf->sysname, "Windows", sizeof(buf->sysname) - 1);
    snprintf(buf->release, sizeof(buf->release), "%lu.%lu.%lu",
             osvi.dwMajorVersion, osvi.dwMinorVersion, osvi.dwBuildNumber);
    snprintf(buf->version, sizeof(buf->version), "Windows %lu.%lu",
             osvi.dwMajorVersion, osvi.dwMinorVersion);

    if (GetComputerNameA(hostname, &hlen))
        strncpy(buf->nodename, hostname, sizeof(buf->nodename) - 1);

    GetNativeSystemInfo(&si);
    switch (si.wProcessorArchitecture) {
    case PROCESSOR_ARCHITECTURE_AMD64:
        strncpy(buf->machine, "x86_64", sizeof(buf->machine) - 1);
        break;
    case PROCESSOR_ARCHITECTURE_ARM64:
        strncpy(buf->machine, "aarch64", sizeof(buf->machine) - 1);
        break;
    case PROCESSOR_ARCHITECTURE_ARM:
        strncpy(buf->machine, "arm", sizeof(buf->machine) - 1);
        break;
    default:
        strncpy(buf->machine, "i686", sizeof(buf->machine) - 1);
        break;
    }
    return 0;
}

/* ----------------------------------------------------------------- *
 * getrusage: report process times via GetProcessTimes.  iperf3 uses
 * ru_utime/ru_stime for CPU utilization percentages.
 * ----------------------------------------------------------------- */
int
getrusage(int who, struct rusage *usage)
{
    FILETIME ct, et, kt, ut;
    ULARGE_INTEGER k, u;
    (void)who;

    if (!usage) {
        errno = EFAULT;
        return -1;
    }
    memset(usage, 0, sizeof(*usage));

    if (GetProcessTimes(GetCurrentProcess(), &ct, &et, &kt, &ut)) {
        k.LowPart = kt.dwLowDateTime;  k.HighPart = kt.dwHighDateTime;
        u.LowPart = ut.dwLowDateTime;  u.HighPart = ut.dwHighDateTime;
        /* FILETIME is in 100ns units; convert to sec+usec. */
        usage->ru_utime.tv_sec  = (long)(u.QuadPart / 10000000ULL);
        usage->ru_utime.tv_usec = (long)((u.QuadPart % 10000000ULL) / 10LL);
        usage->ru_stime.tv_sec  = (long)(k.QuadPart / 10000000ULL);
        usage->ru_stime.tv_usec = (long)((k.QuadPart % 10000000ULL) / 10LL);
    }
    return 0;
}

/* ----------------------------------------------------------------- *
 * Priority.  main.c calls setpriority only under TEST_PROC_AFFINITY.
 * Provide a best-effort mapping to SetPriorityClass.
 * ----------------------------------------------------------------- */
int
getpriority(int which, id_t who)
{
    (void)which; (void)who;
    return 0;
}

int
setpriority(int which, id_t who, int prio)
{
    DWORD cls;
    (void)which; (void)who;
    if (prio <= -15)
        cls = REALTIME_PRIORITY_CLASS;
    else if (prio <= 0)
        cls = HIGH_PRIORITY_CLASS;
    else
        cls = NORMAL_PRIORITY_CLASS;
    if (!SetPriorityClass(GetCurrentProcess(), cls)) {
        errno = EPERM;
        return -1;
    }
    return 0;
}

/* ----------------------------------------------------------------- *
 * sendfile stub (iperf3 only references it under HAVE_SENDFILE, off).
 * ----------------------------------------------------------------- */
ssize_t
sendfile(int out_fd, int in_fd, long long *offset, size_t count)
{
    (void)out_fd; (void)in_fd; (void)offset; (void)count;
    errno = ENOSYS;
    return -1;
}

/* ----------------------------------------------------------------- *
 * termios no-ops.  iperf_auth.c uses these to disable echo; on Windows
 * we leave the console as-is.  Returning 0 keeps the password prompt
 * path functioning (input is read, just echoed).
 * ----------------------------------------------------------------- */
int
tcgetattr(int fd, struct termios *t)
{
    (void)fd;
    if (t) memset(t, 0, sizeof(*t));
    return 0;
}

int
tcsetattr(int fd, int act, const struct termios *t)
{
    (void)fd; (void)act; (void)t;
    return 0;
}

/* ----------------------------------------------------------------- *
 * readv/writev fallbacks.  Not used on Windows (guarded by
 * HAVE_UDP_SEGMENT/HAVE_UDP_GRO), but provide single-iov path.
 * ----------------------------------------------------------------- */
ssize_t
readv(int fd, const struct iovec *iov, int iovcnt)
{
    if (iovcnt <= 0)
        return 0;
    return read(fd, iov[0].iov_base, iov[0].iov_len);
}

ssize_t
writev(int fd, const struct iovec *iov, int iovcnt)
{
    if (iovcnt <= 0)
        return 0;
    return write(fd, iov[0].iov_base, iov[0].iov_len);
}

/* ----------------------------------------------------------------- *
 * strcasecmp/strncasecmp: MinGW provides these in libmingwex, but
 * declare here so the <strings.h> shim resolves at link time if the
 * header version was conservative.  Weak aliases avoid duplicate defs.
 * ----------------------------------------------------------------- */
int __attribute__((weak))
strcasecmp(const char *a, const char *b)
{
    return _stricmp(a, b);
}

int __attribute__((weak))
strncasecmp(const char *a, const char *b, size_t n)
{
    return _strnicmp(a, b, n);
}

/* ----------------------------------------------------------------- *
 * if_nametoindex / if_indextoname: iperf3 uses if_nametoindex in the
 * IP_BOUND_IF path (macOS, disabled on Windows).  Provide a fallback
 * via GetIfEntry on the loopback-only case; return 0 (unsupported) so
 * the disabled code path is never reached.
 * ----------------------------------------------------------------- */
unsigned int
if_nametoindex(const char *ifname)
{
    (void)ifname;
    return 0;
}

/* strndup: mingw lacks it; iperf_auth.c uses it. */
char *
strndup(const char *s, size_t n)
{
    size_t len;
    char *p;
    if (!s) {
        errno = EINVAL;
        return NULL;
    }
    len = strnlen(s, n);
    p = (char *)malloc(len + 1);
    if (!p) {
        errno = ENOMEM;
        return NULL;
    }
    memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

char *
if_indextoname(unsigned int ifindex, char *ifname)
{
    (void)ifindex;
    if (ifname)
        ifname[0] = '\0';
    return ifname;
}

/* ----------------------------------------------------------------- *
 * strsignal: iperf3 prints the signal name on SIGINT/SIGTERM/SIGHUP.
 * ----------------------------------------------------------------- */
const char *
strsignal(int sig)
{
    switch (sig) {
    case SIGINT:  return "Interrupt";
    case SIGTERM: return "Terminated";
    case SIGHUP:  return "Hangup";
    case SIGPIPE: return "Broken pipe";
    case SIGFPE:  return "Floating point exception";
    default:      return "Unknown signal";
    }
}

/* ----------------------------------------------------------------- *
 * kill(pid, 0): iperf_create_pidfile checks if a process is alive.
 * On Windows, OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION) approximates
 * this.  kill with a real signal is not supported (return -1/EPERM).
 * ----------------------------------------------------------------- */
int
kill(pid_t pid, int sig)
{
    if (sig == 0) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                (DWORD)pid);
        if (h == NULL) {
            errno = ESRCH;
            return -1;
        }
        CloseHandle(h);
        return 0;
    }
    errno = EPERM;
    return -1;
}

/* fork / setsid stubs.  Windows has no fork(); iperf3's daemon() fallback
 * (compiled when HAVE_DAEMON is unset) calls fork() twice.  We return 0
 * (pretend we are the child) so the parent-exit branches are skipped and
 * the process continues running detached-ish.  A real Windows daemon mode
 * would use FreeConsole; this is enough for the -D flag to not crash. */
pid_t
fork(void)
{
    return 0;
}

pid_t
setsid(void)
{
    return 0;
}
