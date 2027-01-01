/* dc_heard.h -- ExtendRR, extra decks: what the room hears of the two decks of one side, and what that means for the headphones and the
 * lights. Numbers in, numbers out; nothing of the player in here, no clock, no lock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A side has a deck of its own and an extra one, and the hands hold one of them. The other one sounds on as it was, whatever the fader on
 * the panel says. So it is named, with its volume; and where the fader is down all the same, the button that gets that deck flashes.
 */
#ifndef XRR_DC_HEARD_H
#define XRR_DC_HEARD_H
#include <stdint.h>

/* ---- the headphones: CUE goes off by itself near full volume (deckc_cueoff) ----
 * Once for each push of the fader, and it comes back on the way down. With room between the two, so a fader near one of them does not
 * switch to and fro. A press of CUE by hand wins, until the fader has been down */
enum { HD_FULL = 95, HD_BACK = 80 };             /* of 100 */
struct hd_cue { uint8_t off, hand; };            /* we have taken it out; a hand has pressed CUE since the fader was down */
static inline int hd_cue_step(struct hd_cue *c, int wanted, int level, int on)       /* level: what the room gets, 0 .. 100. on: its CUE. -> its CUE now */
{
    int back = c->off && (!wanted || level < HD_BACK);
    if (level <= 0) c->hand = 0;
    if (back) { c->off = 0; return 1; }
    if (!wanted || c->hand || c->off || !on || level < HD_FULL) return on;
    c->off = 1;
    return 0;
}
static inline void hd_cue_press(struct hd_cue *c) { c->off = 0; c->hand = 1; }

/* ---- the deck of this side that is not in the hands ---- */
struct hd_rest { uint8_t deck, pct, lies; };     /* its number, 0 = the room hears nothing of it; how loud, 1 .. 100; the fader in the hand is down although it sounds */
/* own, extra: the numbers of the two; at: what the room gets of each, 0 .. 100; hand: where the side's fader stands, 0 .. 1, below 0 = it belongs to one of them alone */
static inline struct hd_rest hd_rest_of(int own, int extra, int in_hand, const int at[2], float hand, float down)
{
    int i = in_hand != extra;                    /* the hands are on its own deck: the extra one rests */
    struct hd_rest r = { 0, 0, 0 };
    if (at[i] <= 0) return r;
    r.deck = (uint8_t)(i ? extra : own); r.pct = (uint8_t)(at[i] > 100 ? 100 : at[i]); r.lies = hand >= 0 && hand <= down;
    return r;
}
#endif
