/* joglog.c -- ExtendRR: what the wheel does after the hand lets go of it. Watch only, and only with debug = on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How long a spin should last can only be decided once it is known how fast the real wheel slows down and how
 * often the player is told its speed. So: from letting go until the player no longer follows the wheel, the time
 * and the speed of every jog event are kept in RAM, and each spin becomes one line in the log:
 *
 *   JOGSPIN 3 deck 1 forwards, playing: 143 events in 1180 ms, gap 4/8/24 ms; ms:speed x 1000 0:4120 48:3904 ...;
 *   song's own speed from 812 ms (0.985), wheel done at 1180 ms (0.394)
 *
 * gap = shortest / middle / longest time between two events. "Song's own speed from": the player stopped following
 * the wheel and plays on at its tempo (rr108.h, jog wheel). The key thread only stores numbers, the poll thread
 * writes. Nothing is held back or changed. At most 40 lines until power off.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"

#ifndef SPINS                            /* the native test has its own */
#define SPINS 40
#endif
#define EVENTS 1024                      /* of one spin; later ones are only counted */
#define RECS 4
#define QUIET_MS 400                     /* no event for so long: the wheel stands still */
#define POINTS 20                        /* of a spin's curve in the line */

/* A record belongs to the key thread while LIVE or BUSY (being written), to the poll thread while TAKEN. */
enum { FREE, LIVE, BUSY, TAKEN };
struct ev { uint16_t ms; int16_t v; };   /* since the hand let go; speed in thousandths */
struct rec {
    volatile int st, last;               /* last: ms of the last event */
    int deck, playing, spun, hand;       /* spun: the player did follow the free wheel; hand: ms of the next touch, 0 = none */
    long t0; uint32_t n;
    int own_ms, own_v, done_ms, done_v;  /* the event that made the player go back to its own speed / end the spin; ms -1: not yet */
    struct ev ev[EVENTS], now;           /* now: the last event, stored or not */
};
static struct rec g_rec[RECS], *g_of[2];
static volatile int g_on, g_lost;
static int g_lines;                      /* poll thread */

typedef int (*fn_deck_ask)(void *dj, int ch);
static int ask(uintptr_t getter, int deck) { void *dj = xrr_dj(); return dj ? CALL(fn_deck_ask, getter)(dj, deck) & 0xff : 0; }

/* what the event before this moment made of the spin; 1 = it is over */
static int look(struct rec *r)
{
    int follows = ask(A_DJ_ISSPINNING2, r->deck), spins = ask(A_DJ_ISSPINNING, r->deck);
    if (follows) r->spun = 1;
    if (!r->spun || !r->n) return 0;
    if (!follows && r->own_ms < 0) { r->own_ms = r->now.ms; r->own_v = r->now.v; }
    if (!spins) { r->done_ms = r->now.ms; r->done_v = r->now.v; }
    return !spins;
}
static void let_go(int deck, long now)
{
    for (int i = 0; i < RECS; i++) {
        struct rec *r = &g_rec[i];
        if (__atomic_load_n(&r->st, __ATOMIC_ACQUIRE) != FREE) continue;
        for (int d = 0; d < 2; d++) if (g_of[d] == r) g_of[d] = NULL;      /* it was another spin's before */
        r->deck = deck; r->spun = r->hand = 0; r->n = 0; r->own_ms = r->done_ms = -1;
        __atomic_store_n(&r->t0, now, __ATOMIC_RELAXED); __atomic_store_n(&r->last, 0, __ATOMIC_RELAXED);      /* the poll thread looks at these two before the spin is its own */
        r->playing = ask(A_DJ_ISPLAYING, deck);
        g_of[deck] = r;
        __atomic_store_n(&r->st, LIVE, __ATOMIC_RELEASE);
        return;
    }
    __atomic_fetch_add(&g_lost, 1, __ATOMIC_RELAXED);
}
/* key thread: stores, never logs, never waits, never keeps a key */
static int jl_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    if ((id != RRP_KEY_JOG && id != RRP_KEY_JOGTOUCH) || ch - 1 > 1 || !__atomic_load_n(&g_on, __ATOMIC_ACQUIRE)) return 0;
    int deck = (int)ch - 1, st = LIVE; long now = xrr_now_ms(); struct rec *r = g_of[deck];
    if (r && !__atomic_compare_exchange_n(&r->st, &st, BUSY, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) r = g_of[deck] = NULL;
    if (r) {
        long ms = now - r->t0; float v;
        int over = look(r) || ms > 60000;
        if (id == RRP_KEY_JOGTOUCH && !over) { r->hand = ms > 0 ? (int)ms : 1; over = 1; }
        if (id == RRP_KEY_JOG && op == RRP_OP_TURN && !over) {
            memcpy(&v, key + JOG_KEY_SPEED, 4);
            r->now.ms = (uint16_t)ms; r->now.v = (int16_t)(v > 30 ? 30000 : v < -30 ? -30000 : v == v ? v * 1000 + (v < 0 ? -0.5f : 0.5f) : 0);
            if (r->n < EVENTS) r->ev[r->n] = r->now;
            r->n++; __atomic_store_n(&r->last, (int)ms, __ATOMIC_RELAXED);
        }
        if (over) { g_of[deck] = NULL; __atomic_store_n(&r->last, -2 * QUIET_MS, __ATOMIC_RELAXED); }       /* the poll thread takes it at its next look */
        __atomic_store_n(&r->st, over && !(r->spun && r->n) ? FREE : LIVE, __ATOMIC_RELEASE);      /* only touched: free again at once */
    }
    if (id == RRP_KEY_JOGTOUCH && op != RRP_OP_DOWN && op != RRP_OP_HOLD) let_go(deck, now);
    return 0;
}

static int thousandths(char *o, size_t n, int v) { return snprintf(o, n, "%s%d.%03d", v < 0 ? "-" : "", abs(v) / 1000, abs(v) % 1000); }
static void write_spin(const struct rec *r)
{
    static uint16_t gaps[256]; char curve[POINTS * 14 + 20], own[24] = "", done[24] = "", end[120]; int at = 0, most = 0, least = 255, mid = 0;
    uint32_t n = r->n < EVENTS ? r->n : EVENTS, step = (n + POINTS - 1) / POINTS, half = 0;
    memset(gaps, 0, sizeof gaps); curve[0] = 0;
    for (uint32_t i = 1; i < n; i++) { int g = r->ev[i].ms - r->ev[i - 1].ms; if (g > most) most = g; if (g < least) least = g; gaps[g > 255 ? 255 : g]++; }
    while (n > 1 && mid < 255 && (half += gaps[mid]) * 2 < n - 1) mid++;
    for (uint32_t i = 0; i < n; i += step) at += snprintf(curve + at, sizeof curve - (size_t)at, " %u:%d", r->ev[i].ms, r->ev[i].v);
    if ((n - 1) % step) snprintf(curve + at, sizeof curve - (size_t)at, " %u:%d", r->ev[n - 1].ms, r->ev[n - 1].v);
    thousandths(own, sizeof own, r->own_v); thousandths(done, sizeof done, r->done_v);
    at = 0; end[0] = 0;
    if (r->own_ms >= 0) at = snprintf(end, sizeof end, "song's own speed from %d ms (%s), ", r->own_ms, own);
    if (r->done_ms >= 0) snprintf(end + at, sizeof end - (size_t)at, "wheel done at %d ms (%s)", r->done_ms, done);
    else if (r->hand) snprintf(end + at, sizeof end - (size_t)at, "hand on the wheel again at %d ms", r->hand);
    else snprintf(end + at, sizeof end - (size_t)at, "no more events");
    xrr_log("JOGSPIN %d deck %d %s, %s: %u events in %u ms, gap %d/%d/%d ms; ms:speed x 1000%s; %s", ++g_lines, r->deck + 1, r->ev[0].v < 0 ? "backwards" : "forwards",
            r->playing ? "playing" : "not playing", (unsigned)r->n, r->now.ms, n > 1 ? least : 0, mid, most, curve, end);
}

/* everything the line relies on: the getters' own words, and where onKey_Jog reads the speed */
static int joglog_init(void)
{
    static const uint32_t KEEP[][2] = {
        { A_DJ_ISPLAYING + 8, DJ_GET_W2 }, { A_DJ_ISPLAYING + 12, DJ_GET_W3 }, { A_DJ_ISSPINNING + 8, DJ_GET_W2 }, { A_DJ_ISSPINNING + 12, DJ_GET_W3 },
        { A_DJ_ISSPINNING2 + 8, DJ_GET_W2 }, { A_DJ_ISSPINNING2 + 12, DJ_GET_W3 }, JOG_KEY_WORDS };
    for (unsigned i = 0; i < sizeof KEEP / sizeof *KEEP; i++) {
        uint32_t w = 0; int bad = rrp_peek_word(KEEP[i][0], &w);
        if (!bad && w == KEEP[i][1]) continue;
        xrr_log("JOGLOG_REFUSED 0x%x holds %08x, expected %08x", (unsigned)KEEP[i][0], (unsigned)w, (unsigned)KEEP[i][1]);
        return -1;
    }
    if (xrr_onkey_install() != 0) { xrr_log("JOGLOG_REFUSED no key stream"); return -1; }
    xrr_onkey_subscribe(jl_key);
    return 0;
}
static int is_over(struct rec *r) { return xrr_now_ms() - __atomic_load_n(&r->t0, __ATOMIC_RELAXED) - __atomic_load_n(&r->last, __ATOMIC_RELAXED) >= QUIET_MS; }
static void joglog_poll(void)
{
    int was = g_on, on = g_lines < SPINS && xrr_cfg_on("debug", 0), drop = !on || !was;
    if (on != was && g_lines < SPINS) xrr_log("JOGSPIN_LOG %s", on ? "ON: one line for every spin of a wheel that was let go" : "OFF");
    if (!on) __atomic_store_n(&g_on, 0, __ATOMIC_RELEASE);
    for (int i = 0; i < RECS; i++) {
        struct rec *r = &g_rec[i]; int st = LIVE;
        if (__atomic_load_n(&r->st, __ATOMIC_ACQUIRE) != LIVE || (!drop && !is_over(r))) continue;
        if (!__atomic_compare_exchange_n(&r->st, &st, TAKEN, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) continue;
        if (!drop && !is_over(r)) { __atomic_store_n(&r->st, LIVE, __ATOMIC_RELEASE); continue; }      /* another spin has begun in it meanwhile */
        if (!drop && g_lines < SPINS) {                    /* drop: from before it was switched, with a gap in it */
            if (!r->hand && r->done_ms < 0) look(r);       /* what the last event did */
            if (r->spun && r->n) write_spin(r);
            if (g_lines == SPINS) { on = 0; __atomic_store_n(&g_on, 0, __ATOMIC_RELEASE); xrr_log("JOGSPIN_LOG %d spins are written: no more until power off", SPINS); }
        }
        __atomic_store_n(&r->st, FREE, __ATOMIC_RELEASE);
    }
    int lost = __atomic_exchange_n(&g_lost, 0, __ATOMIC_RELAXED);
    if (lost && !drop) xrr_log("JOGSPIN_LOG %d spins were not kept: too many at once", lost);
    if (on) __atomic_store_n(&g_on, 1, __ATOMIC_RELEASE);
}
const xrr_module xrr_mod_joglog = { "joglog", 1, joglog_init, joglog_poll, 0 };
