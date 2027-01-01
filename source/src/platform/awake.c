/* awake.c -- ExtendRR platform: the player's own screen saver and its power off by itself (awake.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../core/xrr.h"
#include "../abi/rr108.h"
#include "peek.h"
#include "msgask.h"
#include "awake.h"

typedef void *(*fn_mgr)(void);
typedef void (*fn_obj)(void *);
typedef void (*fn_set)(void *, int);
typedef int64_t (*fn_now)(void);
typedef void (*fn_step)(int);
typedef int (*fn_own)(void);

static uint32_t manager(uintptr_t get, uint32_t vptr)           /* 0 = not made yet, or not the known one */
{
    uint32_t g[2], o, v;
    if (rrp_peek(get, g, sizeof g) || g[0] != PMG_W0 || g[1] != PMG_W1) return 0;
    o = (uint32_t)(uintptr_t)CALL(fn_mgr, get)();
    return o && !rrp_peek_word(o, &v) && v == vptr ? o : 0;
}
static int runs(uint32_t period) { return (int32_t)period > 0; }

/* ---- the time begins anew ---- */
static int anew(uintptr_t get, uint32_t vptr, uint32_t start, uint32_t period, uint32_t now)
{
    const uint32_t o = manager(get, vptr); uint32_t from, all;
    if (!o || rrp_peek_word(o + start, &from) || rrp_peek_word(o + period, &all)) return 0;
    if (!runs(all) || now - from > all) return 0;
    *(volatile uint32_t *)(uintptr_t)(o + start) = now;
    return 1;
}
int rrp_awake_anew(int which)
{
    uint32_t w[2]; int did = 0;
    if (rrp_peek(A_JUCE_NOW, w, sizeof w) || w[0] != JUCE_NOW_W0 || w[1] != JUCE_NOW_W1) return 0;
    const uint32_t now = (uint32_t)CALL(fn_now, A_JUCE_NOW)();
    if (which & RRP_SAVER && anew(A_SSM_GET, SSM_VPTR, SSM_T_START, SSM_T_PERIOD, now)) did |= RRP_SAVER;
    if (which & RRP_STANDBY && anew(A_PM_GET, PM_VPTR, PM_T_START, PM_T_PERIOD, now)) did |= RRP_STANDBY;
    return did;
}
static long g_until;                             /* xrr_now_ms; 0 = nobody said so */
int rrp_stay_awake(long ms)
{
    __atomic_store_n(&g_until, xrr_now_ms() + ms, __ATOMIC_RELAXED);
    return rrp_awake_anew(RRP_SAVER | RRP_STANDBY);
}
int rrp_kept_awake(void) { const long t = __atomic_load_n(&g_until, __ATOMIC_RELAXED); return t && t - xrr_now_ms() > 0; }

/* ---- the light ---- */
int rrp_saver_look(struct rrp_saver *s)
{
    const uint32_t o = manager(A_SSM_GET, SSM_VPTR); uint32_t all; uint8_t may;
    if (!o || rrp_peek_word(o + SSM_T_PERIOD, &all) || rrp_peek(o + SSM_CACHED, &may, 1)) return -1;
    s->runs = runs(all); s->may = may != 0;
    return 0;
}
static int same_code(const uint32_t (*W)[2], unsigned n, volatile int *known)      /* known: 1 yes, -1 no, 0 not looked: the code does not change while it runs */
{
    if (*known) return *known > 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t w = 0;
        if (!rrp_peek_word(W[i][0], &w) && w == W[i][1]) continue;
        xrr_log("AWAKE_REFUSED 0x%x holds %08x, expected %08x: the light of the screen stays the player's alone", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]);
        *known = -1; return 0;
    }
    *known = 1; return 1;
}
#define SAME(...) ({ static const uint32_t W[][2] = { __VA_ARGS__ }; static volatile int known; same_code(W, sizeof W / sizeof *W, &known); })
static int code_known(void) { return SAME(SSM_CODE); }
/* What timerCallback does (rr108.h), without the question for the setting. The timer goes first: while it runs no button brings the light back */
static void *dim(void *o)
{
    if (runs(*(volatile uint32_t *)((char *)o + SSM_T_PERIOD))) CALL(fn_obj, A_UT_STOP)((char *)o + SSM_TIMER);
    CALL(fn_set, A_SSM_SET)(o, 1);
    return NULL;
}
static void *wake(void *o) { CALL(fn_obj, A_SSM_OFF)(o); return NULL; }
static void *notify(void *o) { CALL(fn_obj, A_PM_NOTIFY)(o); return NULL; }
static int on_message_thread(void *(*fn)(void *), uint32_t o, int late)      /* late: what brings the light back is done however late */
{
    return o && rrp_ask("the light of the screen", fn, (void *)(uintptr_t)o, RRP_ASK_MS + late) != RRP_NO_ANSWER ? 0 : -1;
}
int rrp_saver_dim(void)  { return code_known() ? on_message_thread(dim, manager(A_SSM_GET, SSM_VPTR), 0) : -1; }
int rrp_saver_wake(void) { return code_known() ? on_message_thread(wake, manager(A_SSM_GET, SSM_VPTR), RRP_LATE) : -1; }
static void *shine(void *step) { CALL(fn_step, A_LIGHT)((int)(uintptr_t)step); return NULL; }
int rrp_light(int step)
{
    if (step < 0 || step > 5 || !SAME(LIGHT_CODE)) return -1;
    const int own = CALL(fn_own, A_LIGHT_SET)();
    if (own < 1 || own > 5) return -1;           /* not there yet */
    return on_message_thread(shine, (uint32_t)(step && step < own ? step : own), step ? 0 : RRP_LATE);
}

/* ---- power off by itself ---- */
int rrp_standby_begin(void)
{
    uint32_t w[2], all; const uint32_t o = manager(A_PM_GET, PM_VPTR);
    if (rrp_peek(A_PM_NOTIFY, w, sizeof w) || w[0] != PMN_W0 || w[1] != PMN_W1 || on_message_thread(notify, o, 0) || rrp_peek_word(o + PM_T_PERIOD, &all)) return -1;
    return runs(all);
}
