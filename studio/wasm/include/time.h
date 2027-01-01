#ifndef STUDIO_TIME_H
#define STUDIO_TIME_H
typedef long time_t;
struct timespec { long tv_sec, tv_nsec; };
#define CLOCK_MONOTONIC 1
#define CLOCK_PROCESS_CPUTIME_ID 2
#define CLOCK_THREAD_CPUTIME_ID 3
long xrr_now_ms(void);
/* Studio has one clock, that of the simulated player: how much a processor worked is not known there */
static inline int clock_gettime(int which, struct timespec *t) { const long ms = xrr_now_ms(); (void)which; t->tv_sec = ms / 1000; t->tv_nsec = ms % 1000 * 1000000; return 0; }
#endif
