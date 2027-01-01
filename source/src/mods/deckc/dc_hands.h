/* dc_hands.h -- ExtendRR, deck 3: the left side's fader and knobs as deck 3's own, while the hands are on it. Places of the hand in,
 * deck 3's values out; nothing of the player in here, no clock, no lock. What deck 1 keeps meanwhile is ../automix/hold.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * FADER 1, TRIM 1, HI 1, MID 1 and LOW 1 have two decks to work for. So deck 3 has values of its own, and the hand and the value have to
 * meet before a control does anything (soft takeover): the sound never jumps, neither when the hands come nor when they go. When they go
 * the values stay. MIC EQ LOW and HI work on the same two values, with a meeting of their own (dc_eq.h).
 * A song begins with its fader DOWN, as on a deck that is brought in: the hand has to be down once. Its knobs stay where a hand has
 * them; a knob that nobody has is in the middle again.
 */
#ifndef XRR_DC_HANDS_H
#define XRR_DC_HANDS_H
#include <stdint.h>
#include <string.h>

enum { LH_TRIM, LH_HI, LH_MID, LH_LOW, LH_FADER, LH_N };         /* as HOLD_* in ../automix/hold.h */
#define LH_KNOBS 0x0f            /* without the fader */
#define LH_ALL   0x1f
#define LH_DOWN  0.03f           /* a fader that was pulled down in a hurry stands this near its end */
#define LH_NEAR  0.02f           /* the hand and the value have met */
#define LH_STIR  0.015f          /* less than that is no hand: a knob wavers by itself */

struct lh_ctl { float val, hand, told; uint8_t live; };          /* 0 .. 1: what deck 3 has; where the hand is, below 0 = nobody knows; where it was when it was last noticed; the hand has it */
struct dc_hands { struct lh_ctl c[LH_N]; uint8_t on; };          /* on: these are deck 3's now, 1 << LH_* */

static inline int lh_met(int i, float val, float hand)
{
    if (!(hand >= 0)) return 0;
    if (i == LH_FADER && val <= LH_DOWN) return hand <= LH_DOWN;
    return hand - val <= LH_NEAR && val - hand <= LH_NEAR;
}
static inline void lh_init(struct dc_hands *h)
{
    memset(h, 0, sizeof *h);
    for (int i = 0; i < LH_N; i++) { h->c[i].val = i == LH_FADER ? 0.f : .5f; h->c[i].hand = h->c[i].told = -1; }
}
/* The hands come to these controls, 0 = they go. hand: where they stand */
static inline void lh_take(struct dc_hands *h, int on, const float hand[LH_N])
{
    for (int i = 0; i < LH_N; i++) {
        struct lh_ctl *c = &h->c[i];
        if (!(on >> i & 1)) { c->live = 0; continue; }
        if (h->on >> i & 1) continue;
        c->hand = c->told = hand[i]; c->live = (uint8_t)lh_met(i, c->val, hand[i]);
    }
    h->on = (uint8_t)on;
}
/* As often as you like. -> the controls that a hand has moved, 1 << LH_* */
static inline int lh_look(struct dc_hands *h, const float hand[LH_N])
{
    int did = 0;
    for (int i = 0; i < LH_N; i++) {
        struct lh_ctl *c = &h->c[i]; float v = hand[i], was = c->hand;
        if (!(h->on >> i & 1) || !(v >= 0 && v <= 1) || v == was) continue;
        c->hand = v;
        if (!c->live) c->live = lh_met(i, c->val, v) || (was >= 0 && (was < c->val) != (v < c->val));          /* a fast hand jumps over the place */
        if (c->live) c->val = v;
        if (v - c->told >= LH_STIR || c->told - v >= LH_STIR || c->told < 0) { c->told = v; did |= 1 << i; }
    }
    return did;
}
static inline int lh_waits(const struct dc_hands *h, int i) { return h->on >> i & 1 && !h->c[i].live; }         /* it is deck 3's, and does nothing yet */
static inline int lh_up(const struct lh_ctl *c) { return c->val > c->hand; }                                      /* the way from the hand to the value: up, to the right */
/* Somebody else has set it */
static inline void lh_set(struct dc_hands *h, int i, float v) { h->c[i].val = v; h->c[i].live = (uint8_t)(h->on >> i & 1 && lh_met(i, v, h->c[i].hand)); }
static inline void lh_shut(struct dc_hands *h) { lh_set(h, LH_FADER, 0); }          /* silent, and from the bottom again */
static inline void lh_song(struct dc_hands *h)   /* another song */
{
    lh_shut(h);
    for (int i = 0; i < LH_FADER; i++) if (!h->c[i].live) lh_set(h, i, .5f);
}
static inline float lh_volume(float v)           /* the channel fader of this player: x 0.44 in the middle */
{
    float x = (v - LH_DOWN) / (1.f - 2 * LH_DOWN);
    x = x > 1 ? 1 : x > 0 ? x : 0;
    return x * (0.76f + 0.24f * x);
}
#endif
