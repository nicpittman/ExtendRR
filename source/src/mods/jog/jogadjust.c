/* jogadjust.c -- ExtendRR: jog_adjust = low / medium / high / -8 .. 8. How long a wheel that was let go keeps its speed.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player takes the sound's speed from each jog event (rr108.h, jog wheel). While a wheel runs free after a throw,
 * that number is changed before the player reads it. With v0 = the speed at which the hand let go and x = the setting:
 *   r = v0 * (v / v0) ^ p,  p = 2 ^ (-x / 5)          low -5: p = 2, falls faster. high 5: p = 1/2, falls slower
 * It begins at v0, never goes above it and is small when the wheel is slow, so nothing jumps and nothing runs on after
 * the wheel has stopped. No code of the player is patched and no event is added or held back.
 *   medium, 0, is the player's own feel: nothing is worked out and nothing is written, the event stays as it came.
 *   A change while a wheel runs counts from the next event on, from the speed it has just then: no jump there either.
 *   (A throw that began at 0 stays the player's own to its end.)
 *
 * Only with VINYL on: without it the wheel has no throws, it only nudges. xrr_jog_vinyl says how each deck stands.
 * Only a free wheel is changed: not with a hand on it, not while nudging, not with VINYL off, not in a search. It goes
 * on until the wheel rests, also after the song is back at its own speed: there the player takes what is left of the
 * speed for a nudge, and low would leave more of it than the player does. A new hand on the wheel's edge is not reported
 * as a touch; it shows as a speed that rises or turns round, and that ends it too.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../colorfx/cfx_dsp.h"          /* cfx_exp2, cfx_log2: no C library */
#include "jog.h"

/* ---- all limits. Not measured yet: joglog.c's lines from a real wheel decide them ---- */
#define REST       0.06f                 /* the player's own limit for a wheel that stands still */
#define HAND_TIMES 1.25f                 /* a wheel that gets faster than this times + this much more has a hand on it */
#define HAND_MORE  0.1f
#define START_MS   200                   /* so long after letting go the player may take to follow the free wheel */
#define QUIET_MS   500                   /* no event for so long: the wheel stood still, what comes now is something new */
/* JOG_MOST 8 (jog.h): there a throw at 4 times the speed is just down to the song's own speed when the wheel rests. At 9
 * and 10 it would still be 1.2 and 1.4 times as fast and then break off. */

enum { HAND, LET_GO, FREE };
static struct wheel {                    /* key thread only */
    int phase, x; long since, last;
    float v, top, from, to, r;           /* the wheel's last speed, its highest; from this speed of the wheel on, begun at `to`; the player's last */
} g_w[2];
static volatile int g_x, g_ok;
static int g_shown = -JOG_MOST - 1;      /* poll thread */

typedef int (*fn_deck_ask)(void *dj, int ch);
static int ask(uintptr_t getter, int deck) { void *dj = xrr_dj(); return dj ? CALL(fn_deck_ask, getter)(dj, deck) & 0xff : 0; }

/* the speed the player gets for the wheel's speed v */
static float shape(struct wheel *w, int deck, float v, long now)
{
    float a = v < 0 ? -v : v, was = w->v < 0 ? -w->v : w->v; int x = __atomic_load_n(&g_x, __ATOMIC_RELAXED);
    if (now - w->last > QUIET_MS || !(a >= REST) || ask(A_DJ_ISSCANNING, deck)) { w->phase = HAND; return v; }
    if (w->phase == LET_GO) {
        if (!ask(A_DJ_ISSPINNING2, deck)) { if (now - w->since > START_MS) w->phase = HAND; return v; }
        w->phase = FREE; w->top = w->from = w->to = w->r = was = a; w->v = v;
    }
    if ((v < 0) != (w->v < 0) || a > was * HAND_TIMES + HAND_MORE) { w->phase = HAND; return v; }
    if (x != w->x) { w->from = was; w->to = w->r; w->x = x; }                  /* changed on the way: on from here */
    if (a > w->top) { w->top = a; if (w->from == w->to) w->from = w->to = a; }
    float r = w->to * cfx_exp2(cfx_exp2((float)x * -0.2f) * cfx_log2(a / w->from));
    w->r = r = r < w->top ? r : w->top;
    return v < 0 ? -r : r;
}
/* runs before the player's own handling; the event is made for this one call (onKey takes it by non-const reference) */
static int ja_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    if ((id != RRP_KEY_JOG && id != RRP_KEY_JOGTOUCH) || ch - 1 > 1) return 0;
    struct wheel *w = &g_w[ch - 1]; long now; float v, r;
    if (id == RRP_KEY_JOGTOUCH) {
        w->phase = HAND; w->x = __atomic_load_n(&g_x, __ATOMIC_RELAXED);
        if (op != RRP_OP_DOWN && op != RRP_OP_HOLD && w->x) { w->phase = LET_GO; w->since = w->last = xrr_now_ms(); }
        return 0;
    }
    if (op != RRP_OP_TURN || w->phase == HAND) return 0;
    memcpy(&v, key + JOG_KEY_SPEED, 4); now = xrr_now_ms();
    r = shape(w, (int)ch - 1, v, now); w->v = v; w->last = now;
    if (w->phase == FREE) memcpy((uint8_t *)(uintptr_t)key + JOG_KEY_SPEED, &r, 4);
    return 0;
}

/* ExtendRR.txt's word or number; anything else is medium, a number beyond the end is the end */
static int wanted(void)
{
    char s[24]; const char *p = s; int n = 0, minus;
    if (!xrr_mods_on() || !xrr_cfg("jog_adjust", s, sizeof s)) return JOG_MEDIUM;
    if (!strcmp(s, "low")) return JOG_LOW;
    if (!strcmp(s, "high")) return JOG_HIGH;
    minus = *p == '-'; p += *p == '-' || *p == '+';
    if (!*p) return JOG_MEDIUM;
    for (; *p >= '0' && *p <= '9'; p++) if (n < 100) n = n * 10 + *p - '0';
    if (*p) return JOG_MEDIUM;
    if (n > JOG_MOST) n = JOG_MOST;
    return minus ? -n : n;
}
int xrr_jog_ok(void) { return g_ok; }
int xrr_jog_vinyl(int deck) { return g_ok && xrr_dj() ? ask(A_DJ_ISVINYL, deck & 1) != 0 : -1; }
int xrr_jog_adjust(void) { return __atomic_load_n(&g_x, __ATOMIC_RELAXED); }
int xrr_jog_adjust_read(void) { int x = wanted(); if (g_ok) __atomic_store_n(&g_x, x, __ATOMIC_RELAXED); return x; }

static int jogadjust_init(void)
{
    static const uint32_t KEEP[][2] = {
        { A_DJ_ISSPINNING2 + 8, DJ_GET_W2 }, { A_DJ_ISSPINNING2 + 12, DJ_GET_W3 }, { A_DJ_ISSCANNING + 8, DJ_GET_W2 }, { A_DJ_ISSCANNING + 12, DJ_GET_W3 },
        { A_DJ_ISVINYL + 8, DJ_GET_W2 }, { A_DJ_ISVINYL + 12, DJ_GET_W3 }, JOG_KEY_WORDS };
    for (unsigned i = 0; i < sizeof KEEP / sizeof *KEEP; i++) {
        uint32_t w = 0; int bad = rrp_peek_word(KEEP[i][0], &w);
        if (!bad && w == KEEP[i][1]) continue;
        xrr_log("JOGADJUST_REFUSED 0x%x holds %08x, expected %08x", (unsigned)KEEP[i][0], (unsigned)w, (unsigned)KEEP[i][1]);
        return -1;
    }
    if (xrr_onkey_install() != 0) { xrr_log("JOGADJUST_REFUSED no key stream"); return -1; }
    xrr_onkey_subscribe(ja_key);
    g_ok = 1;
    return 0;
}
static void jogadjust_poll(void)
{
    int x = xrr_jog_adjust_read();
    if (x == g_shown) return;
    g_shown = x; xrr_log("JOG_ADJUST %d%s", x, x ? "" : ": the player's own feel");
}
const xrr_module xrr_mod_jogadjust = { "jogadjust", 1, jogadjust_init, jogadjust_poll, 0 };
