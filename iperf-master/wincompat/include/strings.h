/*
 * strings.h - wincompat shim.  MinGW provides strcasecmp/strncasecmp via
 * <strings.h> already, but guard in case it's the conservative version.
 */
#ifndef IPERF_WC_STRINGS_H
#define IPERF_WC_STRINGS_H

#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
#if !defined(_MSC_VER)
/* MinGW provides these, but declare explicitly for portability. */
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
#endif
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_STRINGS_H */
