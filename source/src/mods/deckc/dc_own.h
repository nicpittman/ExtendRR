/* dc_own.h -- ExtendRR, decks 3 and 4: two knobs of their own, MIC EQ HI and MIC EQ LOW, while MIC is on OFF. Which knob is what, and how a volume
 * takes one over. Numbers in, numbers out; nothing of the player in here, no clock, no lock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As delivered (deckc_fader = mic knobs), so that a third deck takes nothing away from deck 1. In ten lines why it is so:
 *  1 The volume of a deck has to be under the hand at any time, whichever deck the left side works. So it needs a control that nobody else has.
 *  2 Of the four on the front that DJs leave alone, MIC LEVEL never reaches the player's program, and the crossfader is free only on THRU.
 *    MIC EQ HI and LOW send every turn, also with MIC on OFF, and the room hears nothing of that.
 *  3 Three decks: HI is the volume, LOW the bass, the two things a blend needs. Left is less on both, as on every knob of the mixer.
 *  4 Four decks: HI is the volume of deck 3, LOW of deck 4. They lie in that order from left to right. Volume goes before bass, for only a volume
 *    can bring silence: both knobs left, and the room has decks 1 and 2 alone. Their EQ is then on the left and right side (deckc_fader = fader 1).
 *  5 The alternative was HI volume and LOW bass of the deck that the hands are on. Then the other one cannot be silenced at once, and one knob
 *    has two values that have to be met at each change of deck. That is what was hard to use about FADER 1.
 *  6 A new song is silent, and stays so until its knob was all the way left and goes up from there: a move that nobody makes by accident.
 *  7 A knob that stands elsewhere does nothing until it meets the value. But the left end always takes it: silence needs no search.
 *  8 LOW begins as in the song and has to pass the middle once; what the hand has then stays for the next song, as on a channel.
 *  9 MIC on ON or TALK OVER: both knobs are the microphone's at once, and the decks keep what they have.
 * 10 While deck 3 is on, FX EQ and RISER wait for these knobs, and pick them up anew afterwards. The menu and the panel say whose they are.
 */
#ifndef XRR_DC_OWN_H
#define XRR_DC_OWN_H
#include <stdint.h>
#include "dc_hands.h"

enum { OWN_LOW, OWN_HI, OWN_KNOBS };             /* as xrr_mic_knob_get() counts them */
enum { OWN_NOTHING, OWN_VOLUME, OWN_BASS };
struct own_job { uint8_t deck, what; };          /* the DJ's count: 3, 4 */
static inline struct own_job own_job(int decks, int knob)
{
    if (decks < 3) return (struct own_job){ 0, OWN_NOTHING };
    if (knob == OWN_HI) return (struct own_job){ 3, OWN_VOLUME };
    return decks > 3 ? (struct own_job){ 4, OWN_VOLUME } : (struct own_job){ 3, OWN_BASS };
}
/* the knob that is this deck's volume or bass; -1 = none */
static inline int own_knob(int decks, int deck, int what) { for (int k = 0; k < OWN_KNOBS; k++) { const struct own_job j = own_job(decks, k); if (j.deck == deck && j.what == what) return k; } return -1; }

struct own_vol { float val, hand; uint8_t live; };          /* 0 .. 1: what the deck has; where the knob is, below 0 = nobody has seen it move; the hand has it */
static inline void own_init(struct own_vol *o) { o->val = 0; o->hand = -1; o->live = 0; }
static inline void own_shut(struct own_vol *o) { o->val = 0; o->live = o->hand >= 0 && o->hand <= LH_DOWN; }       /* silent, and from the left end again */
/* The knob moved to v. ours: it is a deck's now, not the microphone's. -> 1 = it is ours and does nothing yet */
static inline int own_turn(struct own_vol *o, float v, int ours)
{
    const float was = o->hand;
    if (!(v >= 0 && v <= 1)) return 0;
    o->hand = v;
    if (!ours) { if (!(v - o->val <= LH_NEAR && o->val - v <= LH_NEAR)) o->live = 0; return 0; }
    if (!o->live) o->live = v <= LH_DOWN || (o->val > LH_DOWN && ((v - o->val <= LH_NEAR && o->val - v <= LH_NEAR) || (was >= 0 && (was < o->val) != (v < o->val))));
    if (o->live) o->val = v <= LH_DOWN ? 0 : v;
    return !o->live;
}
static inline int own_waits(const struct own_vol *o) { return !o->live; }
#endif
