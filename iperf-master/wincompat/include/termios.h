/*
 * termios.h - wincompat shim.  iperf_auth.c uses tcgetattr/tcsetattr/cfmakeraw
 * only to disable echo when reading a password interactively.  On Windows
 * console echo is controlled differently; we provide no-op fallbacks that
 * leave the terminal untouched (password will be echoed).  A full impl could
 * use SetConsoleMode; kept simple here.
 */
#ifndef IPERF_WC_TERMIOS_H
#define IPERF_WC_TERMIOS_H

#include <sys/types.h>

typedef unsigned int tcflag_t;
typedef unsigned char cc_t;
typedef unsigned int speed_t;

#define NCCS 32
struct termios {
    tcflag_t c_iflag;
    tcflag_t c_oflag;
    tcflag_t c_cflag;
    tcflag_t c_lflag;
    cc_t     c_cc[NCCS];
    speed_t  c_ispeed;
    speed_t  c_ospeed;
};

#ifndef ECHO
#define ECHO 0x0008
#endif
#ifndef TCSAFLUSH
#define TCSAFLUSH 2
#endif

#ifdef __cplusplus
extern "C" {
#endif
int tcgetattr(int fd, struct termios *t);
int tcsetattr(int fd, int act, const struct termios *t);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_TERMIOS_H */
