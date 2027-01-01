/* fishing_look.h -- ExtendRR: RR Arcade, FISHRR: one painter for every fish. fishing_look.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FISHING_LOOK_H
#define XRR_FISHING_LOOK_H
#include "arc_gfx.h"
/* s: size, 1 in the pond; way: 1 looks right, -1 left; at: 0 .. 1 again and again; flat: all in this colour, 0 = its own */
void fi_look(struct arc_canvas *c, int kind, float x, float y, float s, int way, float at, int alpha, arc_rgb flat);
float fi_look_size(int kind);             /* half its length in units at size 1 */
float fi_look_nose(int kind);             /* from its middle to where a line ends */
arc_rgb fi_look_colour(int kind);
#endif
