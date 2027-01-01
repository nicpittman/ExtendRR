/* dc_cross.c -- ExtendRR, deck C: the crossfader as its volume. See dc_cross.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "dc_cross.h"

#define LEAP 150
void dc_cross_close(struct dc_cross *c) { c->open = 0; }
int dc_cross_step(struct dc_cross *c, int where, int thru, int right, float *volume)
{
    *volume = 0;
    if (!thru || where < 0 || where > 1000) { dc_cross_close(c); return DC_XF_NOT_THRU; }
    int up = right ? 1000 - where : where, by = where - c->last;
    if (c->right != !!right) { c->right = !!right; dc_cross_close(c); }              /* the setting was changed under it */
    if (up <= DC_XF_END) c->open = 1;
    if (c->seen && by && !c->moved) { c->moved = 1; if (by > LEAP || by < -LEAP) c->open = up <= DC_XF_END; }
    c->seen = 1; c->last = where;
    if (!c->open) return DC_XF_LOCKED;
    float x = (float)(up - DC_XF_END) / (1000 - 2 * DC_XF_END);
    if (x > 1) x = 1;
    if (x < 0) x = 0;
    *volume = x * (0.76f + 0.24f * x);                                                /* the channel fader of this player: x 0.44 in the middle */
    return DC_XF_OPEN;
}
