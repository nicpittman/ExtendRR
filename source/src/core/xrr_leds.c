/* xrr_leds.c -- ExtendRR core: mixer button LED overrides.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How rbp 1.08 drives the panel LEDs:
 *   uif::LedManager::refStates() clears a scratch uif::LedStat every refresh,
 *   stores the time (ms) at LedStat+0 and asks every server to fill it in.
 *   ui::Mixer is asked through MixerSkeleton::onLedStatAsked, which calls the
 *   virtual ui::Mixer::checkLedStat(LedStat&) (vtable slot 0x46d3d4). That
 *   sets each mixer LED record with uif::Led::setState: 1 = on, 2 = blink
 *   (period at +28, phase at +32 = LedStat time), 0 = off. The panel encoder
 *   (EupMiconTx/SubMiconTx::formatMixer) turns each record into ONE bit, so
 *   mixer LEDs have no brightness levels.
 *
 * LedStat layout: +0 time, +4 u16 record count, +8 records (44 bytes each),
 *   +14 u16 stride, +16 u16 index table; record for (id, channel 0) =
 *   records + (index[stride * id] - 1) * 44, index 0 = no record.
 * Record: +8/+12 sync source (0), +16 state, +24 u8 forced (leave alone),
 *   +28 blink period, +32 blink phase.
 *
 * We call the stock checkLedStat first and only then change records of the
 * LEDs that have an active override. The scratch LedStat is rebuilt every
 * refresh, so when an override ends the LED is exactly stock again.
 *
 * For some LEDs stock makes no record while they are off: headphones CUE has one
 * only while that channel's own CUE is on (0x24872c, bit 0 of the channel). So an
 * override that lights one makes the record, the way uif::LedStat::setLedState does.
 */
#include "xrr.h"

typedef void (*fn_ledstat)(void *mixer, void *ls);

#define NLED (2 * XRR_LED_RIGHT)                 /* id, + XRR_LED_RIGHT for channel 2's */
static volatile int  g_mode[NLED];
static volatile int  g_period[NLED];
static volatile long g_until[NLED];              /* 0 = no end */
static volatile int  g_any;
static volatile int  g_installed;

#define XRR_MAXTICK 4
static xrr_led_tick_fn g_tick[XRR_MAXTICK];
static int g_ntick;
static void (*g_around[XRR_MAXTICK])(void *mixer, int after);

void xrr_led_tick_subscribe(xrr_led_tick_fn fn)      /* the poll thread's. The light thread may be looking already: first the function, then the count */
{
    const int n = __atomic_load_n(&g_ntick, __ATOMIC_RELAXED);
    if (n >= XRR_MAXTICK) { xrr_log("LEDS no place for one more that wants each round of the lights"); return; }
    g_tick[n] = fn;
    __atomic_store_n(&g_ntick, n + 1, __ATOMIC_RELEASE);
}

void xrr_led_around(void (*fn)(void *mixer, int after))
{
    for (int i = 0; i < XRR_MAXTICK; i++) { void (*none)(void *, int) = NULL; if (__atomic_load_n(&g_around[i], __ATOMIC_ACQUIRE) == fn || __atomic_compare_exchange_n(&g_around[i], &none, fn, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return; }
    xrr_log("LEDS no place for one more that looks at the mixer's lights");
}
static void around(void *mixer, int after)
{
    for (int i = 0; i < XRR_MAXTICK; i++) { void (*fn)(void *, int) = __atomic_load_n(&g_around[i], __ATOMIC_ACQUIRE); if (fn) fn(mixer, after); }
}

void xrr_led_set(unsigned id, int mode, int period_ms, long for_ms)
{
    if (id >= NLED) return;
    if (mode != XRR_LED_STOCK && g_mode[id] == mode && g_period[id] == (period_ms > 0 ? period_ms : 250) && for_ms > 0 && g_until[id]) { g_until[id] = xrr_now_ms() + for_ms; g_any = 1; return; }          /* said again: it only lasts longer, no round without it */
    g_mode[id] = XRR_LED_STOCK;                   /* hook ignores it while we edit */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    g_period[id] = period_ms > 0 ? period_ms : 250;
    g_until[id] = for_ms > 0 ? xrr_now_ms() + for_ms : 0;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    g_mode[id] = mode;
    if (mode != XRR_LED_STOCK) g_any = 1;
}

/* record of (id, channel) or NULL; make: with one of its own if stock made none */
static char *led_rec(void *ls, unsigned led, int make)
{
    unsigned stride = *(volatile uint16_t *)((char *)ls + 14), rows = *(volatile uint16_t *)((char *)ls + 12);
    unsigned count  = *(volatile uint16_t *)((char *)ls + 4), id = led % XRR_LED_RIGHT, right = led / XRR_LED_RIGHT;
    char *tbl  = (char *)(uintptr_t)U32(ls, 16);
    char *recs = (char *)(uintptr_t)U32(ls, 8);
    if (!tbl || !recs || right >= stride) return NULL;
    volatile uint16_t *ix = (volatile uint16_t *)(tbl + 2u * (stride * id + right));
    if (*ix) return *ix <= count ? recs + (*ix - 1) * 44u : NULL;
    if (!make || id >= rows || count >= LEDSTAT_MAX_RECS) return NULL;
    char *r = recs + count * 44u;
    memset(r, 0, 44); U32(r, 0) = id; U32(r, 4) = id == LED_PHONES_CUE ? right + 1 : 0;          /* the others of the mixer have no channel */
    *(volatile uint16_t *)((char *)ls + 4) = (uint16_t)(count + 1); *ix = (uint16_t)(count + 1);
    return r;
}

/* Diagnostics, logged once from the poll side (see xrr_leds_report). */
static volatile long g_calls;
static volatile int  g_seen_state[4] = { -1, -1, -1, -1 }, g_seen_period[4];
static const unsigned SEEN_ID[4] = { LED_CFX_DUBECHO, LED_CFX_PITCH, LED_CFX_NOISE, LED_CFX_FILTER };

static void h_led(void *mixer, void *ls)
{
    around(mixer, 0);
    CALL(fn_ledstat, MX_ORIG_LED)(mixer, ls);
    around(mixer, 1);
    g_calls++;
    if (!ls) return;
    long now = xrr_now_ms(), span = xrr_span_in();
    for (int i = 0, n = __atomic_load_n(&g_ntick, __ATOMIC_ACQUIRE); i < n; i++) g_tick[i](now);
    xrr_span_out(SP_LED, span);
    if (g_seen_state[0] < 0)
        for (int i = 0; i < 4; i++) {
            char *r = led_rec(ls, SEEN_ID[i], 0);
            g_seen_period[i] = r ? I32(r, 28) : 0;
            g_seen_state[i] = r ? I32(r, 16) : 99;
        }
    if (!g_any) return;
    g_any = 0;                                    /* before the round: what is set meanwhile sets it again */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    int left = 0;
    uint32_t t = U32(ls, 0);
    for (unsigned id = 0; id < NLED; id++) {
        int m = g_mode[id];
        if (m == XRR_LED_STOCK) continue;
        long until = g_until[id];
        if (until && now >= until) { g_mode[id] = XRR_LED_STOCK; continue; }
        left = 1;
        char *r = led_rec(ls, id, m != XRR_LED_DARK);
        if (!r || U8(r, 24)) continue;            /* no record: dark anyway / forced by rbp */
        I32(r, 8) = 0; I32(r, 12) = 0;
        if (m == XRR_LED_DARK || m == XRR_LED_ON) {
            I32(r, 16) = m == XRR_LED_ON; I32(r, 28) = 0; I32(r, 32) = 0;
        }
        else { I32(r, 16) = 2; I32(r, 28) = g_period[id]; U32(r, 32) = t; }
    }
    if (left) g_any = 1;
}

int xrr_leds_install(void)
{
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;      /* CDJ View's thread and the poll thread ask: the second must not find ours in the slot and call it "not stock" */
    xrr_patch p = { MX_SLOT_LED, MX_ORIG_LED, (void *)h_led, "Mixer::checkLedStat" };
    pthread_mutex_lock(&one);
    int rc = g_installed ? 0 : xrr_patch_all(&p, 1);
    if (rc == 0) g_installed = 1;
    pthread_mutex_unlock(&one);
    return rc;
}

/* Called from a module's poll: log the refresh rate and the stock records once. */
void xrr_leds_report(void)
{
    static long t0, c0;
    static int done_rate, done_seen;
    if (!g_installed) return;
    long now = xrr_now_ms();
    if (!t0) { t0 = now; c0 = g_calls; return; }
    if (!done_rate && now - t0 >= 5000) {
        done_rate = 1;
        xrr_log("LED_HOOK refreshes=%ld in %ld ms (%.1f per second)", g_calls - c0, now - t0,
                (double)(g_calls - c0) * 1000.0 / (double)(now - t0));
    }
    if (!done_seen && g_seen_state[3] >= 0) {
        done_seen = 1;
        xrr_log("LED_STOCK D.ECHO(41) state=%d period=%d  PITCH(42) state=%d period=%d  "
                "NOISE(43) state=%d period=%d  FILTER(38) state=%d period=%d  (99 = no record)",
                g_seen_state[0], g_seen_period[0], g_seen_state[1], g_seen_period[1],
                g_seen_state[2], g_seen_period[2], g_seen_state[3], g_seen_period[3]);
    }
}
