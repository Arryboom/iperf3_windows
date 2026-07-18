# iperf3 Windows (Win10+) Port — Build & Status

This directory contains a Windows port of iperf3 built with MSYS2 MinGW-w64.
It targets **Windows 10 and later** only.

## Overview

The upstream iperf3 source (`iperf-master/`) is written for POSIX systems.
This port adds a thin compatibility layer (`wincompat/`) that maps the POSIX
socket/resource/mman APIs iperf3 expects onto Winsock2 and the Win32 API,
plus a self-contained `Makefile.win` that builds without autotools.

```
iperf-master/
├── Makefile.win          # MinGW build (no autotools required)
├── wincompat/
│   ├── include/          # POSIX header shims (sys/socket.h, netdb.h, ...)
│   │   └── wincompat.h   # force-included; pulls in winsock2 + decls
│   └── wincompat.c       # WSAStartup, poll(), mmap→heap, uname, getrusage,
│                         #   setpriority, fcntl, strndup, strsignal, kill,
│                         #   fork/setsid stubs, if_nametoindex, ...
└── src/                  # upstream iperf3 sources (with minimal _WIN32 guards)
```

## Prerequisites

Install MSYS2 from https://www.msys2.org/ at `C:\msys64`, then in an
**mingw64** shell:

```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-openssl
```

(OpenSSL provides the auth feature; winpthreads ships with the mingw runtime.)

## Build

Open an MSYS2 **mingw64** shell and run:

```bash
cd /d/projects/iperf_windows/iperf-master
make -f Makefile.win
```

This produces `src/iperf3.exe` (~1.25 MB) as the build intermediate.

For a **self-contained, redistributable bundle**, run:

```bash
make -f Makefile.win release
```

This assembles `release/` containing `iperf3.exe` plus the three runtime
DLLs it depends on (`libcrypto-3-x64.dll`, `libssl-3-x64.dll`,
`libwinpthread-1.dll`), so the whole `release/` folder can be copied to any
Win10+ machine and run directly - no MSYS2 or PATH setup needed:

```
release/
├── iperf3.exe           (1.18 MB)
├── libcrypto-3-x64.dll  (5.61 MB)
├── libssl-3-x64.dll     (1.01 MB)
└── libwinpthread-1.dll  (64 KB)
```

`make -f Makefile.win clean` removes both build artifacts and `release/`.

## Generate iperf_config.h (one-time, already done)

The autotools `configure` step generates `src/iperf_config.h`.  It was run
from the mingw64 shell with Windows-aware overrides:

```bash
env ac_cv_search_socket='none required' \
    ac_cv_search_inet_ntop='none required' \
    LIBS='-lws2_32' \
    ./configure --with-openssl=/mingw64
```

configure detected: `HAVE_SSL`, `HAVE_PTHREAD`, `HAVE_SETPROCESSAFFINITYMASK`
(CPU affinity), `HAVE_CLOCK_GETTIME`, `HAVE_NANOSLEEP`,
`HAVE_CLOCK_NANOSLEEP`, `HAVE_STDATOMIC_H`.  Linux-only features (SCTP,
flowlabel, SO_BINDTODEVICE, SO_MAX_PACING_RATE, UDP_GRO/SEGMENT, sendfile,
TCP_CONGESTION) are disabled, as expected on Windows.

## Smoke test

```bash
# version (works):
iperf3.exe --version
# -> iperf 3.21+ (cJSON 1.7.15)
#    Windows <host> 10.0.19045 Windows 10.0 x86_64
#    Optional features available: CPU affinity setting, authentication, POSIX threads

# TCP loopback (server in one shell, client in another):
iperf3.exe -s -p 5201 -1
iperf3.exe -c 127.0.0.1 -p 5201 -t 3
```

## Current status / verified working

- **Build**: clean, no warnings beyond the cosmetic `fork` builtin mismatch.
- **`iperf3 --version`**: works, reports `iperf 3.21+`, `Windows 10.0 x86_64`,
  feature list (CPU affinity / authentication / POSIX threads).
- **TCP loopback test** (verified):
  `iperf3 -s -p 5201 -1` + `iperf3 -c 127.0.0.1 -p 5201 -t 2`
  → **30.8 Gbits/sec**, 7.20 GBytes, sender/receiver agree.
- **UDP loopback test** (verified):
  `iperf3 -c 127.0.0.1 -p 5201 -u -b 1G -t 2`
  → **1000 Mbits/sec**, 239 MBytes, **0% packet loss**, 0.002 ms jitter.
- **Control channel** (TCP connection, cookie + JSON parameter exchange):
  works.

## Key runtime fixes (in addition to the wincompat layer)

1. `wincompat/wincompat.c` `poll()` — removed the POSIX `fd < FD_SETSIZE`
   index guard: on Windows winsock's `fd_set` is an array (not a bitmask),
   so socket HANDLE values (which can be > 64) must be added to the set.
   This was the root cause of the data-stream `Bad file descriptor`.
2. `src/net.c` `timeout_connect` — translates the WSAEWOULDBLOCK returned
   by a non-blocking winsock `connect()` into POSIX `EINPROGRESS`.
3. `src/net.c` `Nrecv`/`Nrecv_no_select`/`Nwrite` — use `recv()`/`send()`
   instead of CRT `read()`/`write()` on sockets (Windows sockets are not
   CRT file descriptors).
4. `src/iperf_udp.c` — the UDP connect/reply handshake used raw `write()`
   on the UDP socket; switched to `send()` on Windows.
5. `src/iperf_client_api.c` — control-channel state read uses `recv()`.
6. `src/iperf_api.c` `iperf_new_stream` — allocates the per-stream buffer
   on the heap (via the mmap shim) instead of mkstemp+ftruncate+mmap.
7. `src/iperf_util.c` `readentropy` — uses `BCryptGenRandom` instead of
   `/dev/urandom`.
8. `wincompat/include/wincompat.h` - inline `setsockopt/getsockopt/recv/
   send/recvfrom/sendto` wrappers cast pointer args and translate WSA
   errors to POSIX errno.
10. **`close()` -> `closesocket()` for sockets** - iperf3 uses `close()` on
    both SOCKET handles and real file fds.  CRT `close()` does NOT release a
    Winsock SOCKET, so sockets leaked and stayed bound; on a persistent
    server (`iperf3 -s`) this made the 2nd+ consecutive test hang (the new
    UDP listener couldn't rebind / datagrams routed to stale sockets).
    `wincompat_close()` dispatches to `closesocket()` for sockets (detected
    via `getsockopt(SO_TYPE)`) and `_close()` for real fds, and `close` is
    `#define`d to it.  Verified: 3 consecutive reverse-UDP tests on a
    persistent server all complete cleanly.
9. **UDP reverse-mode fix** - Windows connected UDP sockets surface ICMP
   "port unreachable" as `WSAECONNRESET` on the next `recv()`, which iperf3
   treated as a fatal `IESTREAMREAD`.  Three-layer fix:
   (a) `wincompat_udp_disable_connreset()` calls `WSAIoctl(SIO_UDP_CONNRESET,
       FALSE)` on every UDP socket right after creation (`net.c`
       `create_socket`/`netannounce`);
   (b) the ioctl is re-applied AFTER `connect()` in `iperf_udp_connect`
       (it must be set post-connect to suppress connreset from the connect
       datagram's ICMP);
   (c) the UDP connect-handshake `recv()` in `iperf_udp_connect` retries on
       `ECONNRESET` (benign ICMP from the connect packet arriving before the
       server bound its listener) instead of aborting with `IESTREAMREAD`;
       and `Nrecv`/`Nrecv_no_select` treat `ECONNRESET`/`EMSGSIZE` as soft
       errors.  This makes `-u -R` (reverse UDP) work on real networks.

## Known limitations

- **Disabled features** (Linux/BSD-only, by design): SCTP, IPv6 flowlabel,
  bind-to-device, socket pacing (SO_MAX_PACING_RATE), UDP GRO/segment,
  sendfile, TCP_CONGESTION, TCP_USER_TIMEOUT, TCP_KEEPIDLE.
- **UDP reverse-mode throughput / `-b 0`**: the `-u -R` abort is fixed
  (handshake WSAECONNRESET handled), but on real networks the reverse-UDP
  receiver throughput can be lower than the sender's reported rate, and
  `-b 0` (unlimited) may stall, because the Windows UDP receive path uses a
  blocking `recv()` drained one datagram per `select()` wake-up.  Use a
  finite `-b` (e.g. `-b 100M`) and/or `-w` to raise the socket buffer; a
  non-blocking drain loop would be needed for full line-rate reverse UDP.
- **Daemon mode** (`-D`): compiles via fork/setsid stubs that no-op; a real
  Windows service detach would need `FreeConsole`/`CreateService`.
- **Password echo** (`--username`): terminal echo is not suppressed (termios
  tcsetattr is a no-op); the password is read but echoed to the console.
- **Runtime DLLs**: `iperf3.exe` dynamically links `libcrypto-3-x64.dll`,
  `libssl-3-x64.dll`, `libwinpthread-1.dll`; `make -f Makefile.win release`
  bundles them next to the exe in `release/` for a no-installer single-folder
  deployment.
- `SOCKET` handles are stored in `int` fields (as elsewhere in iperf3);
  this is fine in practice on Win10 because socket handles are well below
  2^31, but a fully robust port would widen them to `SOCKET`.

## Files modified in the upstream tree

Only five upstream source files needed small `#ifdef _WIN32` guards so the
POSIX default path is unchanged on other platforms:

- `src/iperf_util.c`  — `readentropy()` uses BCryptGenRandom on Windows.
- `src/net.c`          — `Nrecv`/`Nrecv_no_select` use `recv()` instead of
                        `read()` on sockets; `Nwrite` uses `send()` instead
                        of `write()`; `timeout_connect` translates the
                        WSAEWOULDBLOCK→EINPROGRESS mapping for non-blocking
                        connects.
- `src/iperf_api.c`    — `iperf_new_stream` allocates the send buffer on the
                        heap (via the mmap shim) on Windows instead of the
                        mkstemp+ftruncate+mmap temp-file dance.
- `src/iperf_client_api.c` — the control-channel state read uses `recv()`
                        instead of `read()` on Windows.
- `src/iperf_udp.c`    — the UDP connect/reply handshake uses `send()`
                        instead of `write()` on Windows.

All other porting work lives in `wincompat/` and `Makefile.win`, so the
upstream code stays close to stock.
