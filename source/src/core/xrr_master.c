/* xrr_master.c -- ExtendRR core: one way into the finished mix, before the MASTER knob.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MasterOutChannel::update (0x55050, CODE) makes the master once a block: the sum of the channels, then a Beat FX that stands on
 * MASTER, then MicTalkOver::attenuate, then the mic is added, then the MASTER knob. attenuate has one caller, that one, and is called
 * for every block, talkover or not. So its start is the place: what is added after it is not turned down by the talkover,
 * not touched by a Beat FX, and follows the MASTER knob.
 *
 * Nobody asks for it = nothing is patched. Patched and nobody sounds = one look at one word, then the player's function, which gets
 * its own arguments and returns to its own caller; the samples are not looked at. Each user (XRR_MASTER_) has a place of its own and is
 * called in that order with the sum so far; each keeps it at or below full scale, or below the peak it already had.
 *
 * Sound thread: no locks, no memory requests, no log.
 */
#include "xrr.h"

typedef void (*fn_att)(void *self, float *lr, int n);
static fn_att g_orig;                             /* set before the hook is live */
static void (*g_mix[XRR_MASTER_N])(float *lr, int n);
static unsigned g_run;                            /* one bit for each user that sounds */
static int g_in;                                  /* 0 not tried, 1 in, -1 refused */
static uint32_t g_used[XRR_MASTER_N];             /* us of each, while a test measures (xrr_span.h). Only grows */

static void h_att(void *self, float *lr, int n)
{
    unsigned run = __atomic_load_n(&g_run, __ATOMIC_ACQUIRE);
    g_orig(self, lr, n);
    long from = run ? xrr_span_in() : 0, at = from;
    for (int who = 0; run; who++, run >>= 1) {
        if (!(run & 1)) continue;
        void (*mix)(float *, int) = __atomic_load_n(&g_mix[who], __ATOMIC_ACQUIRE);
        if (mix && lr && n > 0 && n <= 4096) mix(lr, n); else xrr_master_run(who, 0);
        if (at) { long now = xrr_span_clock(); __atomic_fetch_add(&g_used[who], (uint32_t)xrr_span_since(at, now), __ATOMIC_RELAXED); at = now; }
    }
    if (from) xrr_span_put(SP_MASTER, (unsigned)xrr_span_since(from, at), 0);
}

static int install(void)
{
    uint32_t call = *(const volatile uint32_t *)(uintptr_t)TALKOVER_CALL;
    if (g_in) return g_in > 0 ? 0 : -1;
    g_in = -1;
    if (call != TALKOVER_CALL_W) { xrr_log("MASTER_REFUSED 0x%x holds %08x, expected %08x -- not changed", TALKOVER_CALL, (unsigned)call, TALKOVER_CALL_W); return -1; }
    if (xrr_inline_hook(A_TALKOVER_ATT, TALKOVER_ATT_W0, TALKOVER_ATT_W1, (void *)h_att, (void **)&g_orig)) return -1;
    g_in = 1;
    return 0;
}
int xrr_master_install(void)                      /* one at a time: a second caller meanwhile would be told "refused" */
{
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&one);
    const int rc = install();
    pthread_mutex_unlock(&one);
    return rc;
}
int xrr_master_set_mix(int who, void (*fn)(float *lr, int n))
{
    void (*was)(float *, int) = NULL;
    if (who < 0 || who >= XRR_MASTER_N) return -1;
    if (!fn) { xrr_master_run(who, 0); __atomic_store_n(&g_mix[who], fn, __ATOMIC_RELEASE); return 0; }
    return __atomic_compare_exchange_n(&g_mix[who], &was, fn, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) || was == fn ? 0 : -1;
}
void xrr_master_run(int who, int on)
{
    if (who < 0 || who >= XRR_MASTER_N) return;
    if (on) __atomic_fetch_or(&g_run, 1u << who, __ATOMIC_SEQ_CST); else __atomic_fetch_and(&g_run, ~(1u << who), __ATOMIC_SEQ_CST);
}
uint32_t xrr_master_used(int who) { return who >= 0 && who < XRR_MASTER_N ? __atomic_load_n(&g_used[who], __ATOMIC_RELAXED) : 0; }
int xrr_master_runs(int who) { return who >= 0 && who < XRR_MASTER_N && (__atomic_load_n(&g_run, __ATOMIC_RELAXED) >> who & 1); }
