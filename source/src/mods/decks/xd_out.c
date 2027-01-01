/* xd_out.c -- ExtendRR, extra decks: where their sound goes. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two ways out, each a hook of its own, put in by xd_ways() only when it is asked for:
 *   headphones   after HeadphoneChannel::update has added up what has CUE on, our block is added to that sum. MIXING, LEVEL
 *                and MONO SPLIT come later, so they work on it as on any deck with CUE, and it is as loud there as one with TRIM
 *                in the middle (STRIP_GAIN). That buffer goes nowhere else.
 *   a channel of its own   xd_join.c.
 *   a deck's place   MixerChannel::update asks one table where its deck's sound lies. For the length of that call the table
 *                says: here. So everything of that channel is the player's own, TRIM, EQ, Color FX, Beat FX, fader, cross fader,
 *                CUE and meter, and the sum in the master can never be more than the player's own two decks.
 * With the headphones alone the second hook is not there: nothing of ours writes to anything the speakers get.
 *
 * A place changes hands here, in the audio thread, and only while that channel's fader is at zero, or while neither of
 * the two makes a sound: so there is never a step in the sound, whatever the caller asks for.
 */
#include "xd_int.h"
#include <arm_neon.h>

static volatile int g_ways;                      /* XD_PHONES, XD_DECK1 | XD_DECK2: the hooks that are in */
static volatile int g_seat[2];                   /* who has the place of deck 1, 2: 0 = the player's deck, else x + 1. Audio thread */
static int g_taken;                              /* this round's blocks are out of the rings already. Audio thread */
static float g_phones[XD_MAX];

static int silent(const xd_f2 *x) { return xd_peak(x) == 0.f; }
static int nought(uint32_t ch, int at) { return ((I32(ch, at) | I32(ch, at + 4)) & INT32_MAX) == 0; }      /* a gain, left and right */
int xd_seat(int d) { return __atomic_load_n(&g_seat[d & 1], __ATOMIC_ACQUIRE); }
int xd_ways_in(void) { return g_ways; }

/* ------------------------------- audio thread ---------------------------- */
void xd_round(void) { if (!g_taken) { g_taken = 1; xd_take_all(); } }
void xd_round_over(void) { xd_round(); g_taken = 0; }        /* the master's update: once in every round, after the channels */

/* Who plays in deck d's place in this block */
static int seat(uint32_t ch, uint32_t d, const xd_f2 *own)
{
    int now = g_seat[d], want = 0;
    for (int x = 0; x < XD_MAX && !want; x++) if (xd_deck[x].where & (XD_DECK1 << d)) want = x + 1;
    if (want == now) return now;
    /* taken only at zero, so that the room hears an extra deck only once somebody pushes the fader up; given back also when nothing sounds */
    if (!(nought(ch, IC_FADE_NOW) && nought(ch, IC_FADE_TO)) && !(!want && (!own || silent(own)) && (!now || silent(xd_deck[now - 1].now)))) return now;
    __atomic_store_n(&g_seat[d], want, __ATOMIC_RELEASE);
    return want;
}
static volatile uint32_t g_under = A_MIXCH_UPDATE;           /* what runs below ours: the player's, or Automix's */
static void h_channel(void *self, int frames)
{
    uint32_t d = U32(self, IC_NUMBER), entry = d < 2 && frames == XD_BLOCK ? U32(MIXCH_ROUTE + sizeof(uint32_t) * d, 0) : 0;
    if (entry) {
        xd_round();
        uint32_t own = U32(entry, ROUTE_SOUND); int who = seat((uint32_t)(uintptr_t)self, d, (const xd_f2 *)(uintptr_t)own);
        if (who) {
            U32(entry, ROUTE_SOUND) = (uint32_t)(uintptr_t)xd_deck[who - 1].now;
            CALL(void (*)(void *, int), g_under)(self, frames);
            U32(entry, ROUTE_SOUND) = own;
            xd_deck[who - 1].cue = *((volatile uint8_t *)self + IC_CUE_ON);
            return;
        }
    }
    CALL(void (*)(void *, int), g_under)(self, frames);
}
static void h_phones(void *self, int frames)
{
    CALL(void (*)(void *, int), A_HPCH_UPDATE)(self, frames);
    xd_f2 *b = (xd_f2 *)(uintptr_t)U32(self, HPCH_BUFFER);
    if (frames != XD_BLOCK || !b) return;
    for (int x = 0; x < XD_MAX; x++) {
        struct xd_deck *k = &xd_deck[x]; int s = g_seat[0] == x + 1 || g_seat[1] == x + 1;
        /* in a deck's place the channel's own CUE button may bring it already: then not twice */
        float want = k->where & XD_PHONES && (!s || !k->cue) ? STRIP_GAIN : 0.f;
        if (want == 0.f && g_phones[x] == 0.f) continue;
        xd_f2 t[XD_BLOCK];
        memcpy(t, k->now, sizeof t);
        xd_gain_run(&g_phones[x], want, t);
        for (int i = 0; i < XD_BLOCK; i += 2) vst1q_f32(&b[i].l, vaddq_f32(vld1q_f32(&b[i].l), vld1q_f32(&t[i].l)));
    }
}

/* -------------------------------- in and out ----------------------------- */
#ifndef MIXCH_SLOT_NOW                           /* the host test has a table of its own */
#define MIXCH_SLOT_NOW U32(MIXCH_SLOT_UPDATE, 0)
#endif
static int stock(const uint32_t (*c)[2], unsigned n) { for (unsigned i = 0; i < n; i++) if (*(const volatile uint32_t *)(uintptr_t)c[i][0] != c[i][1]) return 0; return 1; }
int xd_ways(int want)
{
    static const uint32_t PHONES[][2] = { HPCH_CODE }, PLACE[][2] = { MIXCH_CODE }, JOIN[][2] = { MIXJOIN_CODE };
    static xrr_patch IN[2] = { { HPCH_SLOT_UPDATE, A_HPCH_UPDATE, h_phones, "extra decks: HeadphoneChannel::update" }, { MIXCH_SLOT_UPDATE, A_MIXCH_UPDATE, h_channel, "extra decks: MixerChannel::update" } };
    static const int BIT[2] = { XD_PHONES, XD_DECK1 | XD_DECK2 };
    for (int i = 0; i < 2; i++) {
        int is = g_ways & BIT[i], to = want & BIT[i];
        if (!is == !to) continue;
        if (to) {
            if (i && xrr_fade_hook && xrr_fade_init) xrr_fade_init();
            if (i) g_under = IN[1].expect = xrr_fade_hook && xrr_fade_hook() && MIXCH_SLOT_NOW == (uint32_t)xrr_fade_hook() ? (uint32_t)xrr_fade_hook() : (uint32_t)A_MIXCH_UPDATE;
            if (!(i ? stock(PLACE, sizeof PLACE / sizeof *PLACE) : stock(PHONES, sizeof PHONES / sizeof *PHONES)) || xrr_patch_all(&IN[i], 1)) return XD_W_OFF;
            g_ways |= BIT[i];
        } else {
            for (int x = 0; x < XD_MAX; x++) __atomic_fetch_and(&xd_deck[x].where, ~BIT[i], __ATOMIC_SEQ_CST);
            if (i && (xd_seat(0) || xd_seat(1))) return XD_W_BUSY;           /* the audio thread gives the place back when that makes no step */
            xrr_patch out = { IN[i].slot, (uint32_t)(uintptr_t)IN[i].fn, (void *)(uintptr_t)IN[i].expect, "extra decks: back to stock" };
            if (xrr_patch_all(&out, 1)) return XD_W_BUSY;
            g_ways &= ~BIT[i];
        }
    }
    if (want & XD_MIX && !(g_ways & XD_MIX)) { if (!stock(JOIN, sizeof JOIN / sizeof *JOIN)) return XD_W_OFF; g_ways |= XD_MIX; }         /* no hook: the engine's own calls xd_join */
    if (!(want & XD_MIX) && g_ways & XD_MIX) {
        for (int x = 0; x < XD_MAX; x++) __atomic_fetch_and(&xd_deck[x].where, ~XD_MIX, __ATOMIC_SEQ_CST);
        if (xd_join_heard()) return XD_W_BUSY;   /* it fades out first, about 50 ms */
        g_ways &= ~XD_MIX;
    }
    return XD_OK;
}
