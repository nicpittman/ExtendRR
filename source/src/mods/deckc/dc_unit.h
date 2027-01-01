/* dc_unit.h -- ExtendRR, deck 3: a drawing of a part of the unit with one or two of its controls lit. Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_UNIT_H
#define XRR_DC_UNIT_H
#include "../cdjview/cdj_parts.h"
enum unit_part { UNIT_DECK, UNIT_SCREEN, UNIT_MIXER, UNIT_FRONT };           /* a side's deck; screen, knob and LOAD; mixer; the front edge */
enum unit_ctl { UC_NONE, UC_PLAY, UC_CUE, UC_SHIFT, UC_VINYL, UC_SYNC, UC_JOG, UC_LOAD1, UC_LOAD2, UC_KNOB, UC_DECK12, UC_XFADER, UC_MIXING, UC_PHLEVEL, UC_CURVE, UC_MICHI, UC_MICLOW, UC_FADER1, UC_LOW1 };
/* in the box x, y, w, h; a, b: lit, with their names */
void unit_draw(struct cv *v, int x, int y, int w, int h, int part, int right, int a, int b);          /* right: the crossfader stands at its right end and goes left */
#endif
