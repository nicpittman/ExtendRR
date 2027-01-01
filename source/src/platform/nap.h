/* nap.h -- a wait that another thread can end: for a thread that looks around for work and mostly finds none.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *     unsigned seen = rrp_nap_seen(&n);       first this,
 *     if (nothing to do) rrp_nap(&n, seen, 50);     then look, then sleep: what comes in between ends the sleep before it starts
 *
 * rrp_nap_end() is for any thread, also the player's key thread: it never waits, and while nobody sleeps it is two memory
 * accesses. One sleeper for each rrp_nap.
 *
 * The kernel's futex by its number, as clock_gettime in xrr_core.c: it counts by the clock that nobody sets. Where there is
 * none (ExtendRR Studio, where time is not real) rrp_nap returns 0 at once and the thread sleeps as before.
 */
#ifndef RRP_NAP_H
#define RRP_NAP_H

#include <errno.h>
#include <stddef.h>
#include <sys/syscall.h>
#include <unistd.h>

typedef struct { unsigned n, asleep; } rrp_nap_t;

static inline unsigned rrp_nap_seen(rrp_nap_t *p) { return __atomic_load_n(&p->n, __ATOMIC_SEQ_CST); }

/* 1 = the time is over, or somebody ended it; 0 = it did not sleep: use usleep */
static inline int rrp_nap(rrp_nap_t *p, unsigned seen, int ms)
{
#ifdef SYS_futex
    const struct { long sec, nsec; } t = { ms / 1000, ms % 1000 * 1000000L };
    __atomic_store_n(&p->asleep, 1, __ATOMIC_SEQ_CST);
    long rc = syscall(SYS_futex, &p->n, 128 /* WAIT, this process only */, seen, &t, NULL, 0);
    int e = errno;
    __atomic_store_n(&p->asleep, 0, __ATOMIC_SEQ_CST);
    return rc == 0 || e == ETIMEDOUT || e == EAGAIN;
#else
    (void)p; (void)seen; (void)ms;
    return 0;
#endif
}

static inline void rrp_nap_end(rrp_nap_t *p)
{
    __atomic_add_fetch(&p->n, 1, __ATOMIC_SEQ_CST);
#ifdef SYS_futex
    if (__atomic_load_n(&p->asleep, __ATOMIC_SEQ_CST)) syscall(SYS_futex, &p->n, 129 /* WAKE, this process only */, 1, NULL, NULL, 0);
#endif
}

#endif
