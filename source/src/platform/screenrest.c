/* screenrest.c -- ExtendRR platform: the player's screen is not put together while ours covers all of it (screen_rest = on | off,
 * default on).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's screen task goes round 20 times a second: it does what is in its queue, draws texts and waveforms into windows, and then
 * copies all windows that changed, one over the other, into the picture memory. That last step is about 25 % of processor 1 (*seen* on a
 * unit, test12), also while CDJ View or another full picture of ours is over it and nobody can see it. It is one call, and we stand there.
 *
 * Only that call is left out. The queue, the texts, the boxes, the timers go on, and the task still sleeps the rest of its 50 ms. The
 * player keeps one box round everything that changed and empties it only when it has copied (CODE, rr108.h SU_WORDS), so nothing is
 * lost: the first update after a rest paints all that has changed since.
 *
 * It is never left out while
 *   - a part of the player's screen can be seen: a small picture of ours, a see-through menu, our song list, the plane dark;
 *   - the start animation has the plane (display.h, the curtain): it reads the player's screen from under it, and any key can end it;
 *   - all mods are off.
 * And ONE update a second goes on (EVERY_MS): where ours has to go without waiting for anybody (rrp_fb1_dark, a view that does not come
 * up), the player's screen is a second old at most, for less than a tenth of a second. Everywhere else xrr_stock_whole() waits for
 * a whole, new one before ours goes. Whole = with the waveforms, if those had been left out too (stockrest.c): this task draws them just
 * before it updates.
 *
 * Log: SCREEN_REST. Reading fb0: src/mods/splash/splash_shot.c and the Screenshot (src/mods/browse/probe.c) do, and both only
 * where the player's screen can be seen; then nothing rests.
 */
#include "../core/xrr.h"
#include "../abi/rr108.h"
#include "display.h"
#include "peek.h"
#include "stockrest.h"
#include "screenrest.h"

#define EVERY_MS 1000
#define WHOLE_MS 250                             /* two rounds and a half */
#define ADD(x, v) __atomic_fetch_add(&(x), (v), __ATOMIC_RELAXED)
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_RELAXED)

typedef void (*fn_update)(uint32_t, uint32_t, uint32_t, uint32_t);
static fn_update g_watch;                        /* prof's, else NULL */
static void (*g_before)(uint32_t), (*g_after)(void);       /* who only looks (gfxtest), else NULL */
static volatile int g_on, g_there, g_resting;    /* the setting; the player's code: 1 = as we know it, -1 = not; the last round was left out */
static volatile long g_wake;                     /* somebody wants a whole picture since (ms) */
static volatile unsigned g_whole;                /* whole pictures copied, ever */
static unsigned g_left, g_kept, g_n, g_us;       /* updates left out; made under the cover all the same; timed, and their time */

static long own_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t); return (long)(t.s % 1000) * 1000000L + t.ns / 1000; }
static int may_rest(long now)
{
    const long wake = g_wake;
    return g_on && !(wake && now - wake < 2 * WHOLE_MS) && rrp_fb1_covers() && !rrp_fb1_curtain_up() && xrr_mods_on();
}
static void update(uint32_t a, uint32_t b, uint32_t c, uint32_t d)      /* screen task */
{
    static long last;
    void (*const before)(uint32_t) = __atomic_load_n(&g_before, __ATOMIC_ACQUIRE); void (*const after)(void) = before ? __atomic_load_n(&g_after, __ATOMIC_ACQUIRE) : NULL;
    const long now = xrr_now_ms(); const int may = !before && may_rest(now);
    if (may && now - last < EVERY_MS) { ADD(g_left, 1); g_resting = 1; return; }
    const int waves = xrr_stock_resting() <= 0;  /* asked in this same round, just before */
    const fn_update w = __atomic_load_n(&g_watch, __ATOMIC_ACQUIRE);
    if (before) before(a);
    const long t = g_on ? own_us() : 0;
    if (w) w(a, b, c, d); else CALL(fn_update, SU_FN)(a, b, c, d);
    if (after) after();
    if (t) { const long us = own_us() - t; if (us >= 0) { ADD(g_us, (unsigned)us); ADD(g_n, 1); } }
    last = now;
    if (may) ADD(g_kept, 1);
    if (!may) g_resting = 0;                     /* one that is made under the cover is not the end of the rest */
    if (waves) __atomic_add_fetch(&g_whole, 1, __ATOMIC_RELEASE);
}

int xrr_screen_resting(void) { return g_resting; }
void xrr_screen_whole(void)
{
    const long from = xrr_now_ms(); const unsigned was = __atomic_load_n(&g_whole, __ATOMIC_ACQUIRE);
    g_wake = from ? from : 1;
    while (__atomic_load_n(&g_whole, __ATOMIC_ACQUIRE) == was && xrr_now_ms() - from < WHOLE_MS) usleep(4000);
}
static int hooked(void)                          /* the hook goes in when somebody needs it: until then nothing of the player's is changed */
{
    static volatile int once, in;                /* 1 = in, -1 = refused */
    if (g_there <= 0) return 0;
    if (in || __atomic_exchange_n(&once, 1, __ATOMIC_ACQ_REL)) return in > 0;
    in = xrr_call_hook_plain(SU_SITE, SU_FN, (void *)update) ? -1 : 1;
    if (in < 0) g_there = -1;
    return in > 0;
}
static int known(void)                           /* is it the player's code we know? */
{
    static const uint32_t CODE[][2] = SU_WORDS;
    if (g_there) return g_there > 0;
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(CODE[i][0], &w) == 0 && w == CODE[i][1]) continue;
        xrr_log("SCREEN_REST_REFUSED 0x%x holds %08x, expected %08x: the player's screen is put together as ever", (unsigned)CODE[i][0], (unsigned)w, (unsigned)CODE[i][1]);
        g_there = -1;
        return 0;
    }
    g_there = 1;
    return 1;
}
int xrr_screen_watch(void (*fn)(uint32_t, uint32_t, uint32_t, uint32_t))
{
    if (!known() || !hooked()) return -1;
    __atomic_store_n(&g_watch, fn, __ATOMIC_RELEASE);
    return 0;
}
int xrr_screen_look(void (*before)(uint32_t), void (*after)(void))
{
    if (before && (!known() || !hooked())) return -1;
    if (before) __atomic_store_n(&g_after, after, __ATOMIC_RELEASE);          /* it stays when the other goes: an update may be on its way */
    __atomic_store_n(&g_before, before, __ATOMIC_RELEASE);
    return 0;
}

/* ---- poll thread ---- */
static void say(const char *what)
{
    const unsigned left = GET(g_left), kept = GET(g_kept), us = GET(g_n) ? GET(g_us) / GET(g_n) : 0;
    xrr_log("SCREEN_REST %s. So far %u updates left out, %u made under the cover, one takes %u.%u ms: %u s of processor 1 saved", what, left, kept, us / 1000, us / 100 % 10,
            (unsigned)((unsigned long long)left * us / 1000000));
}
static int rest_init(void) { return known() ? 0 : -1; }
static void rest_poll(void)
{
    static int on, was; static unsigned n; static long told;
    const int want = g_there > 0 && xrr_cfg_on("screen_rest", 1) && hooked(), now = want && g_resting && xrr_mods_on();
    const long t = xrr_now_ms();
    g_on = want;
    if (want != on) { xrr_log("SCREEN_REST %s", want ? "on: the player's screen is not put together while ours covers it" : "off: it is put together all the time, as ever"); on = want; }
    if (now != was) { if (++n <= 20 || n % 100 == 0) say(now ? "it rests" : "it is drawn"); was = now; told = t; }
    else if (now && t - told > 600000) { say("it rests on"); told = t; }
}
static void rest_live(int on) { (void)on; }      /* that there is one lets the menu switch it (xrr_module_switch); rest_poll does it, right after this on the same thread */
/* def_on as rest_poll reads it, else the menu says OFF for what runs. Dynamic: always started, follows its setting itself */
const xrr_module xrr_mod_screen_rest = { "screen_rest", 1, rest_init, rest_poll, 1, rest_live, NULL };
