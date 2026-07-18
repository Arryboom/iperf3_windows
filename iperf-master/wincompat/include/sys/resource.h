/*
 * sys/resource.h - wincompat shim.  iperf3 uses getrusage() for CPU usage
 * accounting and setpriority()/PRIO_PROCESS in main.c (guarded by
 * TEST_PROC_AFFINITY).  We provide a best-effort implementation.
 */
#ifndef IPERF_WC_SYS_RESOURCE_H
#define IPERF_WC_SYS_RESOURCE_H

#include <sys/types.h>
#include <time.h>     /* for struct timeval via winsock */

#ifndef _ID_T_DECLARED
typedef long id_t;
#define _ID_T_DECLARED
#endif

#ifndef RUSAGE_SELF
#define RUSAGE_SELF 0
#endif

struct rusage {
    struct timeval ru_utime;  /* user CPU time used */
    struct timeval ru_stime;  /* system CPU time used */
    long ru_maxrss;
    long ru_ixrss;
    long ru_idrss;
    long ru_isrss;
    long ru_minflt;
    long ru_majflt;
    long ru_nswap;
    long ru_inblock;
    long ru_oublock;
    long ru_msgsnd;
    long ru_msgrcv;
    long ru_nsignals;
    long ru_nvcsw;
    long ru_nivcsw;
};

#ifndef PRIO_PROCESS
#define PRIO_PROCESS 0
#endif
#ifndef PRIO_PGRP
#define PRIO_PGRP    1
#endif
#ifndef PRIO_USER
#define PRIO_USER    2
#endif

#ifdef __cplusplus
extern "C" {
#endif
int getrusage(int who, struct rusage *usage);
int getpriority(int which, id_t who);
int setpriority(int which, id_t who, int prio);
#ifdef __cplusplus
}
#endif

#endif /* IPERF_WC_SYS_RESOURCE_H */
