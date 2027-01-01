/* fxeq.h -- ExtendRR: public interface of the FX EQ module (src/mods/fxeq).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_FXEQ_H
#define XRR_FXEQ_H
#include <stddef.h>
#include <stdint.h>

/* our own effects call this after writing out */
void  xrr_fxeq_apply(void *obj, float sr, const float *in, float *out, int n);
int   xrr_fxeq_info(int *low_mdb, int *high_mdb, int *mic_off);

/* The mic EQ knobs belong to the FX EQ (fxeq = on) or to the riser (riser = on, src/mods/riser; it wins).
 * xrr_fxeq_there: 1 = the hooks are in, so it can be switched while the player runs. xrr_fxeq_use: a setting has changed
 * (poll thread). xrr_fxeq_no_riser: it could not start, the knobs stay with FX EQ. */
int   xrr_fxeq_there(void);
void  xrr_fxeq_use(void);
void  xrr_fxeq_no_riser(void);
/* Deck 3 is on or off (0): for so long both knobs are its own (src/mods/deckc). 1 = its EQ, unless the riser has them; 2 = its volume, too: then the
 * riser waits as well, for the room may hear nothing but what the hand means. FX EQ is flat meanwhile, the riser silent, and both are picked up anew
 * afterwards. Poll thread */
void  xrr_fxeq_lend(int deck3);
/* What the knobs do for the FX EQ right now; LOW_ONCE, HIGH_ONCE: only that one still waits; DECK3: deck 3 has them. -1 = they are not its. Any thread */
enum { FXEQ_WORKS, FXEQ_IN_USE, FXEQ_CENTRE_ONCE, FXEQ_LOW_ONCE, FXEQ_HIGH_ONCE, FXEQ_DECK3 };
int   xrr_fxeq_why(void);

/* For the riser, any thread, the audio thread included. v 0..1, 0.5 = centre; events: how often it was moved since
 * power-on (0: v is only what the player had at the start), odd: values that were none; riser: 1 = the knobs are the
 * riser's now. -1 = not followed. */
typedef struct { float v; unsigned events, odd; int riser; } xrr_mic_knob;
int   xrr_mic_knob_get(int high, xrr_mic_knob *k);
/* 0 = the knobs are followed. With fxeq and riser both off at power-on they are not; then this follows them from now on: the mic's own three handlers and
 * nothing of the effects. Poll thread */
int   xrr_mic_knobs_in(void);
int   xrr_fxeq_lent(void);                       /* what xrr_fxeq_lend() was told last */

#endif
