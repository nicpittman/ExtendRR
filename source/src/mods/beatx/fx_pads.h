/* fx_pads.h -- ExtendRR: the 8 pads play the 8 tiles of the FX page WITH DECKS, for as long as it is open (fx_pads.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_PADS_H
#define XRR_FX_PADS_H
#include <stdint.h>
#include "../../platform/nap.h"
#include "../../ask/busy.h"          /* xrr_fxpage_pads, _active, _takes: for the others */

enum { FXP_PLAYER, FXP_FX, FXP_SAMPLES, FXP_GROOVE, FXP_STEMS, FXP_DECK3 };     /* who has the pads of a side */
struct fx_pad { uint8_t pad, down, shift; int ms; };        /* 0 .. 3 deck 1's, 4 .. 7 deck 2's; let go: held for so long */

/* the page's thread */
void fx_pads_page(int up, int opens);                /* with every look: the tiles are there; opens: anew, both sides are theirs again */
int  fx_pads_next(struct fx_pad *o);                 /* 1 = one more press or release. What came as a press always comes as a release too */
/* each pad lit as its tile looks: dark = nothing there, or not possible now; dim = press it; white = it goes with the one that is held, or a snapshot is
 * kept there; green = it sounds; amber, flashing = it waits for its beat */
enum { FXPL_DARK, FXPL_THERE, FXPL_WHITE, FXPL_ON, FXPL_WAITS };
void fx_pads_light(const uint8_t is[8]);
unsigned fx_pads_held(void);                         /* the pads that are down and the page's, a bit each */
void fx_pads_beat(int thousandths);                  /* the sound thread: where in its beat the song is. The pad that is held flashes with it */
const char *fx_pads_mode(int d);                     /* what the player's own pads are on that side: "HOT CUE" */
extern rrp_nap_t fx_nap;                             /* its sleep, ended by a press: an effect starts at once */
/* the key thread: a claim, so nobody else gets a pad that is an effect */
int  fx_pads_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key);
/* any thread */
int  fx_pads_who(int d);
#endif
