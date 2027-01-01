/* dc_eq.h -- ExtendRR, deck C: MIC EQ LOW and HI as its bass and highs. Knobs in, two gains out; nothing of the player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With MIC on OFF the two knobs do nothing, so deck C may have them, as long as "Mic EQ knobs" is on STOCK: who chose FX EQ or
 * RISER keeps that. A song that may come into the mix begins WITHOUT ITS BASS, so that two basses never meet unasked; its highs are as
 * in the song. A knob that is not used rests anywhere, so each one does nothing until it has been where its value is: LOW all the way
 * left once, HI in the middle once (core/pickup.h). When MIC goes on, the sound of deck C stays as it is, also while the mic's EQ is turned: bass that comes back
 * by itself is heard by the whole room. After that a knob takes its value over where it left it.
 */
#ifndef XRR_DC_EQ_H
#define XRR_DC_EQ_H
#include "../../core/pickup.h"

enum { DC_EQ_LOW = 1, DC_EQ_HIGH = 2, DC_EQ_WAITS = 4 };         /* a knob was turned; and does nothing yet */
struct dc_eq { xrr_pickup p[2]; unsigned seen[2]; uint8_t init; };       /* all 0 at the start */

static inline float dc_eq_gain(float v)  /* 0 = gone .. 1 in the middle .. 2 = 6 dB more */
{
    if (v > 0.48f && v < 0.52f) return 1.f;
    if (v <= 0.48f) { float t = v < 0.02f ? 0 : v / 0.48f; return t * t; }
    float t = (v - 0.52f) / 0.46f; return 1.f + (t > 1 ? 1 : t);
}
static inline void dc_eq_song(struct dc_eq *e, int no_bass) { for (int b = 0; b < 2; b++) xrr_pickup_anew(&e->p[b]); if (no_bass) e->p[0].val = 0; }          /* another song */
static inline int dc_eq_waits(const struct dc_eq *e) { return (xrr_pickup_ready(&e->p[0]) ? 0 : DC_EQ_LOW) | (xrr_pickup_ready(&e->p[1]) ? 0 : DC_EQ_HIGH); }          /* those that do nothing yet */
/* v 0..1 and events, counted: LOW, HI. ours: those that are deck C's EQ now, DC_EQ_LOW | DC_EQ_HIGH. -> what was turned, DC_EQ_* */
static inline int dc_eq_step(struct dc_eq *e, const float v[2], const unsigned events[2], int ours, float gain[2])
{
    int did = 0;
    if (!e->init) { e->init = 1; for (int b = 0; b < 2; b++) { e->p[b] = (xrr_pickup)XRR_PICKUP_INIT; e->seen[b] = events[b]; } }
    for (int b = 0; b < 2; b++) {
        if (events[b] != e->seen[b]) {
            e->seen[b] = events[b];
            if (!(ours >> b & 1)) xrr_pickup_lost(&e->p[b]);
            else { xrr_pickup_turn(&e->p[b], v[b], 1); did |= (b ? DC_EQ_HIGH : DC_EQ_LOW) | (e->p[b].live ? 0 : DC_EQ_WAITS); }
        }
        gain[b] = dc_eq_gain(e->p[b].val);
    }
    return did;
}
#endif
