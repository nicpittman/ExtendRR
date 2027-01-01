/* keep_limit.c -- ExtendRR: when the copying looks like trouble, it ends by itself. See keep_limit.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A deck must never be worse off with Song rescue than without it. The copy already makes way: it reads only while no deck needs the stick, and
 * half of the time. This here is for what nobody thought of. Any of these ends the copying for a while, and what is here stays:
 *   - three reads of ours in a minute over 300 ms: on the player the longest of thousands was 36 ms, on both sticks;
 *   - three reads of the player's own over 300 ms, each within a second of one of ours;
 *   - a deck that plays goes from 10 s of sound ahead to under 6 s, without a jump, and we have read from its stick meanwhile;
 *   - less memory is free than the least there should be: then from both sticks.
 * The first time for 2 minutes, the second for 10, then until another stick is in or Song rescue is switched off and on.
 */
#include "../../core/xrr.h"
#include "keep_limit.h"
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define SLOW_READ   300u
#define TIMES     3
#define WITHIN_MS 60000
#define BESIDE_MS 1000                           /* so near to a read of ours it may be our doing */
#define FULL_AT      441000                         /* frames: 10 s, under it nobody but the decks reads (xd_real_deck) */
#define LOW_AT       264600                         /* 6 s */
#define FOR_EVER  0x7fffffffL

static struct usb {
    uint32_t n[2], seen[2], worst[2]; long at[2][TIMES];      /* slow reads: ours, the player's */
    long read, until;                            /* our last read; copying rests until then, 0 = it does not */
    int times;
} g_usb[2];
static struct { int place, full; long since; } g_deck_was[2];
static int g_tight, g_low_deck[2], g_low_ms[2];  /* what the looks have found: MB free, 0 = enough; deck + 1 and its reserve in ms, for each stick */

static struct usb *port_of(int kind) { return kind == 2 || kind == 3 ? &g_usb[kind - 2] : NULL; }
static void slow_read(struct usb *p, int whose, uint32_t ms, long now)
{
    uint32_t i = __atomic_fetch_add(&p->n[whose], 1, __ATOMIC_SEQ_CST);
    SET(p->at[whose][i % TIMES], now); SET(p->worst[whose], ms);
}
void kl_ours(int kind, uint32_t ms, long now) { struct usb *p = port_of(kind); if (!p) return; SET(p->read, now); if (ms > SLOW_READ) slow_read(p, 0, ms, now); }
void kl_players(int kind, uint32_t ms, long now) { struct usb *p = port_of(kind); long r = p ? GET(p->read) : 0; if (ms > SLOW_READ && r && now - (long)ms - r < BESIDE_MS) slow_read(p, 1, ms, now); }
void kl_memory(int mb, int least, long now) { (void)now; g_tight = mb < least ? mb > 0 ? mb : 1 : 0; }
void kl_reserve(int d, int kind, int plays, int place, int ahead, long now)
{
    struct usb *p = port_of(kind); int moved = place - g_deck_was[d & 1].place; d &= 1; g_deck_was[d].place = place;
    if (!p || !plays || moved < 0 || moved > 88200) { g_deck_was[d].full = 0; return; }      /* a jump, a loop, another song: from the start */
    if (ahead >= FULL_AT) { g_deck_was[d].full = 1; g_deck_was[d].since = now; }
    else if (g_deck_was[d].full && ahead < LOW_AT) { g_deck_was[d].full = 0; if (GET(p->read) && GET(p->read) >= g_deck_was[d].since - WITHIN_MS / 6) { g_low_deck[p - g_usb] = d + 1; g_low_ms[p - g_usb] = ahead * 10 / 441; } }
}
static void stop_usb(int i, long now, const char *why)
{
    static const long MS[] = { 120000, 600000 }; struct usb *p = &g_usb[i]; int t = __atomic_fetch_add(&p->times, 1, __ATOMIC_SEQ_CST);
    SET(p->until, t < 2 ? now + MS[t] : FOR_EVER);
    xrr_log("KEEP stops copying from USB%d by itself, %s: %s. What is here stays, the decks read as on a stock player", i + 1, t == 0 ? "for 2 minutes" : t == 1 ? "for 10 minutes" : "until another stick is in or Song rescue is switched off and on", why);
}
int kl_look(long now)
{
    int did = 0;
    for (int i = 0; i < 2; i++) {
        struct usb *p = &g_usb[i]; char why[110] = "";
        for (int w = 0; w < 2; w++) {
            uint32_t n = GET(p->n[w]); long first = now;
            if (n - GET(p->seen[w]) < TIMES) continue;
            for (int j = 0; j < TIMES; j++) { long at = GET(p->at[w][j]); if (at < first) first = at; }
            if (now - first < WITHIN_MS) snprintf(why, sizeof why, "%s took over %u ms three times in a minute, the last one %u ms", w ? "the stock reads" : "its reads", SLOW_READ, (unsigned)GET(p->worst[w]));
        }
        if (g_low_deck[i]) snprintf(why, sizeof why, "deck %d went down to %d ms of sound ahead", g_low_deck[i], g_low_ms[i]);
        if (g_tight) snprintf(why, sizeof why, "only %d MB of memory are free", g_tight);
        g_low_deck[i] = 0;
        if (GET(p->until) && now >= GET(p->until)) { SET(p->until, 0); xrr_log("KEEP copies from USB%d again", i + 1); did = 1; }
        if (!why[0] || GET(p->until)) { if (GET(p->until)) for (int w = 0; w < 2; w++) SET(p->seen[w], GET(p->n[w])); continue; }
        for (int w = 0; w < 2; w++) SET(p->seen[w], GET(p->n[w]));
        stop_usb(i, now, why); did = 1;
    }
    return did;
}
int kl_stopped(int kind, long now) { struct usb *p = port_of(kind); long u = p ? GET(p->until) : 0; return u && now < u; }
void kl_new(int kind)
{
    for (int i = 0; i < 2; i++) if (!kind || kind == i + 2) { SET(g_usb[i].times, 0); SET(g_usb[i].until, 0); for (int w = 0; w < 2; w++) SET(g_usb[i].seen[w], GET(g_usb[i].n[w])); }
}
