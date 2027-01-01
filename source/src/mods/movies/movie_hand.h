/* movie_hand.h -- ExtendRR: PLAY, CUE and the wheel of a deck work a film as they work a song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   PLAY           it stands, and goes on. While CUE is held: it goes on when CUE is let go
 *   CUE            while it plays: back to the cue point, and it stands there. Standing somewhere else: the cue point is here now. Standing
 *                  on it: it plays for as long as CUE is held, then it is back. The cue point is the start of the film until one is set
 *   wheel, turned  the film goes with the hand, silent, and plays on when the wheel rests (if it played)
 *   wheel, touched it stands for as long, as a song under a hand
 *
 * How far a turn goes: once round is a 20th of the film, from 5 s for a clip to 30 s for anything over 10 minutes: at that speed each step
 * is about one picture. Turned faster than half round a second it goes further with each step, up to 10 times: 90 minutes are 20 s of
 * spinning. A bump against the player moves a wheel by a step or two: that is not a hand.
 *
 * Pure: no player, no clock, no thread. One thread works it (movie_play.c, watch); all places are frames of the film (movie_file.h).
 */
#ifndef XRR_MOVIE_HAND_H
#define XRR_MOVIE_HAND_H
#include <stdint.h>
#include "movie_file.h"

#define MH_ROUND 720                       /* steps of the wheel, once round (arcade/arcade.h) */
#define MH_REST  250                       /* ms without a step: the wheel rests */
#define MH_BUMP  6                         /* steps within MH_REST: fewer are no hand, unless it touches the top */
#define MH_FAST  360                       /* steps a second: from here on each goes further */
#define MH_TIMES 10                        /* and at the most so many times */

struct movie_hand {
    uint32_t last, pic, cue;               /* the last frame a hand may go to; the length of a picture; the cue point */
    int32_t round;                         /* frames of the film, once round */
    int stands, held, scrubs, back;        /* PAUSE; CUE is held on the cue point and it plays; the wheel moves it, and backwards */
    unsigned touch;                        /* bit d: a hand is on the top of side d's wheel */
    uint32_t at;                           /* scrubs: where the hand has it */
    long moved; int32_t bump; float speed; /* its last step; steps that are no hand yet; steps a second, smoothed */
};

static inline void mh_begin(struct movie_hand *h, const struct movie_file *f, uint32_t cue)
{
    uint32_t end = f->frames / 8 < 5 * CLIP_RATE ? f->frames / 8 : 5 * CLIP_RATE, round = f->frames / 20;      /* the end stays in sight: 5 s, or an eighth of a short one */
    *h = (struct movie_hand){ .last = f->frames - end, .pic = 100u * CLIP_RATE / f->rate_x100, .cue = cue };
    h->round = (int32_t)(round < 5 * CLIP_RATE ? 5 * CLIP_RATE : round > 30 * CLIP_RATE ? 30 * CLIP_RATE : round);
    if (h->cue > h->last) h->cue = 0;
}
static inline int mh_runs(const struct movie_hand *h) { return h->held || (!h->stands && !h->scrubs && !h->touch); }      /* is it to be heard now? */
static inline int mh_on_cue(const struct movie_hand *h, uint32_t at) { return at + h->pic > h->cue && at < h->cue + h->pic; }

static inline void mh_play(struct movie_hand *h) { if (h->held) { h->held = 0; h->stands = 0; } else h->stands = !h->stands; }
/* down: CUE goes down, else up. at: where the film is. 1 = it goes to the cue point; 2 = the cue point is here now; 0 = neither */
static inline int mh_cue(struct movie_hand *h, int down, uint32_t at)
{
    if (!down) { int was = h->held; h->held = 0; return was; }
    if (h->held) return 0;
    if (!h->stands) { h->stands = 1; h->scrubs = 0; return 1; }
    h->scrubs = 0;
    if (mh_on_cue(h, at)) { h->held = 1; return 0; }
    h->cue = at;
    return 2;
}
static inline void mh_touch(struct movie_hand *h, unsigned d, int on) { if (on) h->touch |= 1u << d; else h->touch &= ~(1u << d); }
/* the wheel went so many steps, right is forward. 1 = the film is at h->at now */
static inline int mh_wheel(struct movie_hand *h, int steps, uint32_t at, long now)
{
    long gone = now - h->moved;
    if (!steps) return 0;
    if (!h->scrubs) {
        h->bump = gone < MH_REST ? h->bump + steps : steps; h->moved = now;
        if (!h->touch && h->bump < MH_BUMP && h->bump > -MH_BUMP) return 0;
        steps = h->bump; h->scrubs = 1; h->held = 0; h->at = at; h->speed = 0; h->bump = 0; gone = 10;
    }
    float v = (float)(steps < 0 ? -steps : steps) * 1000 / (float)(gone < 1 ? 1 : gone);
    h->speed += (v - h->speed) / 4;
    float times = h->speed / MH_FAST; times = times < 1 ? 1 : times > MH_TIMES ? MH_TIMES : times;
    int64_t to = (int64_t)h->at + (int64_t)((float)steps * times * (float)h->round / MH_ROUND);
    h->at = to < 0 ? 0 : to > h->last ? h->last : (uint32_t)to;
    h->back = steps < 0; h->moved = now;
    return 1;
}
/* with every look: 1 = the wheel has come to rest just now */
static inline int mh_rests(struct movie_hand *h, long now)
{
    if (!h->scrubs || h->touch || now - h->moved < MH_REST) return 0;
    h->scrubs = 0;
    return 1;
}
#endif
