/* fx_beat.h -- ExtendRR: where the song is on its beat grid, for the effects of the FX page.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_BEAT_H
#define XRR_FX_BEAT_H
#include "fx_unit.h"

const char *fx_beat_check(void);                       /* NULL = the player's code is the known one; else which part is not */
void fx_beat_touch(void);                              /* once, at the start: its memory is there from then on */
void fx_beat_look(void);                               /* the page's thread, a few times a second: the grids of the loaded songs */
void fx_beat_now(struct fx_beat *o, float sr, int n);  /* the sound thread, once in every block: the block's first frame */
#endif
