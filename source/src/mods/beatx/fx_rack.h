/* fx_rack.h -- ExtendRR: the two effects of the FX page and the channels they are on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every channel hands each of its blocks to fx_rack_run. A place works on one channel only. When it
 * is told to go to another, it fades out where it is, forgets everything it heard, and only then
 * starts on the new one: a piece of one song can never be heard on the other.
 *
 * On one channel the sound goes through the first place, then the second; MASTER comes after the
 * decks. The way out is made by the last one that is heard, the one before it goes into its echo.
 */
#ifndef XRR_FX_RACK_H
#define XRR_FX_RACK_H
#include "fx_unit.h"

enum { FXC_NONE = -1, FXC_DECK1, FXC_DECK2, FXC_DECK3, FXC_DECK4, FXC_MASTER, FXC_MIC, FXC_AUX, FXC_N };
enum { FXP_KEYS, FXP_KEPT, FXP_N };      /* the one on the controls, the one that is kept */

struct fx_place {
    struct fx_unit u;
    struct fx_want want, then;           /* what is asked of it; the same at the press of the way out */
    int   ch, to;                        /* where it is, where it should be */
    float leave;                         /* 1 .. 0 while it fades out to move */
    int   missed;                        /* blocks of the new channel since the old one was last heard */
    int   ends;                          /* the way out: 0 no, 1 it goes into the echo of the one behind it, 2 it makes the echo */
};
struct fx_rack { struct fx_place p[FXP_N]; int turned; unsigned presses; };      /* turned: the places have changed roles */

/* places: how many of them there is memory for, 1 = only FXP_KEYS, and nobody may ever set the other one. mem: places * FX_MEM
 * zeros, written once by the caller: the sound thread must not be the first to touch a page */
void fx_rack_init(struct fx_rack *r, float *mem, int places);
/* the rest runs on the sound thread, between blocks */
void fx_rack_set(struct fx_rack *r, int role, int ch, const struct fx_want *w);         /* role: FXP_KEYS or FXP_KEPT */
/* KEEP and SWAP: the two change roles, nothing changes in the sound. Call fx_rack_set for both afterwards. */
void fx_rack_swap(struct fx_rack *r);
/* the way out: presses counts them, held = still down. 0 = nothing runs, so it does nothing; bare = 1: the song goes into the echo
 * all the same, where FXP_KEYS stands (an effect of the player runs there). After it both stay off until fx_rack_set has said off once. */
int  fx_rack_way(struct fx_rack *r, unsigned presses, int held, int bare);
void fx_rack_run(struct fx_rack *r, int ch, const struct fx_beat *b, float sr, float *lr, int n);      /* a block of channel ch, in place, at most 1024 frames */
int  fx_rack_busy(const struct fx_rack *r, int role);                    /* something is heard of it */
#endif
