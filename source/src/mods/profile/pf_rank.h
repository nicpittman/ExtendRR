/* pf_rank.h -- ExtendRR: "Find savings", the numbers behind the answer: what a saving brings, whether that is more than chance, whether the
 * sound is as good as with the player alone, and the lines of the result, the largest gain first. Plain C without a call to the player:
 * tests/host_findsave_test.c runs all of it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A point is one hundredth of one processor. All points are in tenths: 241 = 24.1.
 */
#ifndef XRR_PF_RANK_H
#define XRR_PF_RANK_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/prof.h"

#define PF_LEAST_MB 80                           /* so much memory has to be left */

/* one stretch of time that was measured */
struct pf_pass {
    int32_t ms, busy[2], mhz, mb;                /* both processors, tenths of a percent; MHz, 0 = not known; memory left */
    int32_t done;                                /* of the time that was asked for: a long stretch is measured in pieces, and one that was disturbed is not in it */
    uint32_t of[2], idle[2];                     /* what `busy` is worked out from */
    struct xrr_prof_near s;                      /* the sound; blocks 0 = it was not counted */
};
/* the sound of it, or of several together, in a few numbers */
void pf_and(struct pf_pass *o, const struct pf_pass *more);           /* one piece after the other: as if it had been measured in one go */
struct pf_snd { int32_t known, mean, most999, longest, close, late, gap; };      /* us; most999: 999 of 1,000 blocks took no longer; late: over 1,451 us, or a gap over 2.4 ms */
void pf_snd_of(struct pf_snd *o, const struct pf_pass *p);
void pf_snd_and(struct pf_snd *o, const struct pf_snd *more);         /* the worse of both; the late ones are added */
int  pf_most(const uint32_t *step, uint32_t blocks, int of1000);      /* us: so many of 1,000 blocks took no longer; the upper end of a step of 25 */
/* 1 = as good as `alone`: no more late blocks, and the longest one is under the limit or no longer than there; 0 = not; -1 = not known */
int  pf_as_good(const struct pf_snd *with, const struct pf_snd *alone);

enum { PF_MEASURED = 1, PF_COUNTED };            /* switched on and off; or worked out from what the player does, and not tried */
struct pf_saved {
    char name[32];
    int8_t how, proven[2], sound, one;           /* how: 0 = not measured, `why` says it; proven: more than the spread; sound: pf_as_good; one: only one on and one off, so nobody knows the spread */
    int32_t gain[2], spread[2], us;              /* points on each processor, and how far equal quarters lay apart; us less in each block of the sound */
    char why[56];
};
/* q: on, off, off, on. What changes slowly meanwhile (heat, the song) takes itself out in that order */
void pf_gain(struct pf_saved *o, const struct pf_pass q[4]);
void pf_gain_one(struct pf_saved *o, const struct pf_pass q[2]);      /* the first two of them, when the others are missing */
void pf_rank(struct pf_saved *r, int n);         /* the largest gain first, then one pair, then what is not proven, then what was not measured */
void pf_saved_line(const struct pf_saved *r, char *o, size_t n);      /* for the page, below 80 letters */

/* one step of the load test */
/* is: 0 left out, 1 measured, 2 the sound got tight in it.
 * cut: the load went before a block of it was counted, so there are no figures */
struct pf_step { const char *nr, *name; int8_t is, good, cut; struct pf_pass p; struct pf_snd snd; char why[56]; };
int  pf_holds(const struct pf_step *s, int n);   /* the last step, from the first one on, until which no block was late or close and enough memory was left; -1 = not one */
#endif
