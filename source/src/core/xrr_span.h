/* xrr_span.h -- ExtendRR core: how long our own hooks and pictures take, while a test asks for it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   long t = xrr_span_in();  ... the work ...  xrr_span_out(SP_KEY, t);
 *
 * With nobody measuring (always, but for a test that was started by hand) that is one read of a word each way, and nothing is kept.
 * While somebody does, it is two readings of the clock and three additions: no lock, no log, so also right for the sound thread.
 * The sums only ever grow and the reader takes the difference: nobody waits for anybody, and nothing is lost.
 *
 * All of it is in this header, its few words as weak definitions (the linker keeps one of each), so that a file with a hook needs
 * nothing else to be built, on the player or in a test.
 */
#ifndef XRR_SPAN_H
#define XRR_SPAN_H
#include <stdint.h>
#if __has_include(<sys/syscall.h>)
#include <sys/syscall.h>
#include <unistd.h>
#endif

enum { SP_POLL, SP_KEY, SP_LED, SP_BFX, SP_CFX, SP_MASTER, SP_DRAW, SP_COPY, SP_BOX, SP_PAGE, SP_DECKS, SP_VSCENE, SP_VGLOW, SP_VGROW, SP_VWORDS, SP_CNEW, SP_CLANE, SP_N };
#define XRR_SPAN_NAMES { "settings and tests", "keys", "lights", "Beat FX", "Color FX", "master", "our view, drawing", "our view, copying", "menu and boxes", "FX page", "Decks 3 and 4", "VJ View 1, the scene", "VJ View 2, glow and light", "VJ View 3, larger and to the screen's colours", "VJ View 4, words and strip", \
                         "CDJ View 1, new pieces of waveform", "CDJ View 2, waveform onto the picture" }       /* stages: they are inside "our view, drawing" */
struct xrr_span { unsigned n, us, longest, amount; };       /* how often; together; the longest since the last take; SP_COPY: KB */

__attribute__((weak)) int xrr_span_users;                   /* how many want it: xrr_span_use */
__attribute__((weak)) struct xrr_span xrr_span_sum[SP_N];

static inline long xrr_span_clock(void)                     /* microseconds, never 0; starts anew every 1000 s */
{
    struct { int sec, nsec; } t = { 0, 0 };
#if __has_include(<sys/syscall.h>)                          /* Studio's pictures have no kernel, and nobody measures there */
    syscall(263, 1 /* CLOCK_MONOTONIC */, &t);
#endif
    long us = (long)(t.sec % 1000) * 1000000 + t.nsec / 1000;
    return us ? us : 1;
}
static inline void xrr_span_put(int which, unsigned us, unsigned amount)       /* a time that somebody measured already */
{
    struct xrr_span *s = &xrr_span_sum[which];
    __atomic_fetch_add(&s->n, 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(&s->us, us, __ATOMIC_RELAXED);
    if (amount) __atomic_fetch_add(&s->amount, amount, __ATOMIC_RELAXED);
    if (us > __atomic_load_n(&s->longest, __ATOMIC_RELAXED)) __atomic_store_n(&s->longest, us, __ATOMIC_RELAXED);
}
static inline long xrr_span_since(long since, long now) { long us = now - since; return us < 0 ? us + 1000000000l : us; }
static inline void xrr_span_add(int which, long since, unsigned amount)
{
    if (since) xrr_span_put(which, (unsigned)xrr_span_since(since, xrr_span_clock()), amount);
}
static inline long xrr_span_in(void) { return __atomic_load_n(&xrr_span_users, __ATOMIC_RELAXED) ? xrr_span_clock() : 0; }
static inline void xrr_span_out(int which, long since) { if (since) xrr_span_add(which, since, 0); }

static inline void xrr_span_use(int on) { __atomic_fetch_add(&xrr_span_users, on ? 1 : -1, __ATOMIC_RELAXED); }      /* 1 begins, 0 ends */
/* What came since the last take. had: the reader's own, all 0 before the first one, which then has everything since power on */
static inline void xrr_span_take(struct xrr_span out[SP_N], struct xrr_span had[SP_N])
{
    for (int i = 0; i < SP_N; i++) {
        struct xrr_span *s = &xrr_span_sum[i];
        struct xrr_span now = { __atomic_load_n(&s->n, __ATOMIC_RELAXED), __atomic_load_n(&s->us, __ATOMIC_RELAXED),
                                __atomic_exchange_n(&s->longest, 0, __ATOMIC_RELAXED), __atomic_load_n(&s->amount, __ATOMIC_RELAXED) };
        out[i] = (struct xrr_span){ now.n - had[i].n, now.us - had[i].us, now.longest, now.amount - had[i].amount };
        had[i] = now;
    }
}

#endif
