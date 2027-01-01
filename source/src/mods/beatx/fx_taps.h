/* fx_taps.h -- ExtendRR: what a pad of the FX page does to the Beat FX that are on: one alone, two together, one for as long as it is held.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No player in here, only which effects are to be on. A press sounds at once, also the one that switches off; what else it meant is
 * known when the pad is let go:
 *   a tap               just that one (fx_tap = one effect), or it joins what is on (stack). On one that is on: that one is off, from the press on
 *   two together        both stay on. The same: one held, another one tapped
 *   one after the other fast, so that the first is still down for a moment at the second: just the second one
 *   held                on until it is let go, then as before. One effect: only that one sounds meanwhile
 *   held and set        (TURN: how much of it, BEAT: its own) it stays on when it is let go. One that this press switched off is back for that
 *   held, another one   one that this press switched off is back beside it: two together. Both were on and go down together: both off
 */
#ifndef XRR_FX_TAPS_H
#define XRR_FX_TAPS_H
#include "fx_chain.h"

#define FX_TAP_MS 300                        /* a pad held for so long is held, not tapped */
#define FX_CHORD_MS 80                       /* two pads down within this, or both down for longer than this, are meant together */
/* what is on: tiles. a = -1: nothing, b = -1: one. stand: the stock effect b plays for (fx_join), -1 = b is what was chosen */
struct fx_pair { int8_t a, b, stand; };
#define FX_PAIR_NONE ((struct fx_pair){ -1, -1, -1 })
int  fx_pair_has(const struct fx_pair *p, int x);                            /* also: b plays for x */
int  fx_pair_shown(const struct fx_pair *p, int i);                          /* tile 0 or 1 by the name it was chosen by, -1 = none */
struct fx_join fx_pair_add(struct fx_pair *p, int x, int two);               /* two: as fx_join */
void fx_pair_less(struct fx_pair *p, int x);                                 /* x goes; one that was played for a stock effect is that effect again */

struct fx_tap { int8_t cell, gone[2]; uint8_t lit, others, met, stays, set, off; long at, met_at; struct fx_pair was, left; };      /* gone: what this press took the place of. off: it switched its own off, was: what was on until then, left: since */
struct fx_taps { struct fx_tap p[8]; int last; };
void fx_taps_init(struct fx_taps *t);
/* one: a tap plays just that one. two: 1 = there is memory for a second one. -> 1 = *is changed: that is to be on now; *j says what a press did */
int  fx_taps_down(struct fx_taps *t, int pad, int cell, int one, int two, struct fx_pair *is, struct fx_join *j, long now);
int  fx_taps_up(struct fx_taps *t, int pad, int ms, int one, int two, struct fx_pair *is, long now);
int  fx_taps_held(const struct fx_taps *t, const struct fx_pair *is);        /* the pad held now whose effect is on, or was until this press: its tile, the last one pressed; -1 = none */
const struct fx_pair *fx_taps_off(const struct fx_taps *t, int cell);        /* its pad is held and switched it off: what was on until then. NULL = no */
int  fx_taps_set(struct fx_taps *t, int cell, int two, struct fx_pair *is);  /* it was set while it was held. 1 = it is back for that, *is is changed */
#endif
