/* padlights_core.h -- ExtendRR: the pad light show, which pads are lit (no player addresses, no clock: tested on a computer).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Everything comes from where the track is on its beat grid, so the lights are always on the beat, both decks show
 * whether they run together, and a loop or a jump takes them along. Nothing changes faster than half a beat, except the
 * flash of all four in the show, on the "one" after a bar that filled up.
 */
#ifndef PADLIGHTS_CORE_H
#define PADLIGHTS_CORE_H
#include <stdint.h>
enum { PADL_OFF, PADL_BEAT, PADL_CHASE, PADL_SHOW, PADL_COLOUR };      /* COLOUR: the show, each pad with a colour */
/* beat_q16: beats x 65536 since the first one of the grid; bar: the beat of the bar there, 1..4; mirror: deck 2 runs
 * the other way round. -> bit 0 = pad 1; colour (4) gets 0xrrggbb each */
unsigned padl_pattern(int mode, int64_t beat_q16, unsigned bar, int mirror, uint32_t *colour);
#endif
