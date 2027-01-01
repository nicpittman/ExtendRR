/* kart_rows.h -- ExtendRR: RACERR, big slanted shapes one pixel row at a time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The road, its edges and what lies on it. arc_strip does the same for steep sides; those of a road close to the driver are flatter
 * than 45 degrees, and there it takes arc_poly's way, which looks at every pixel of the box around a shape. JOIN: arc_shape.c would
 * be the better home for it: this uses the kit's inside, arc_int.h.
 */
#ifndef XRR_KART_ROWS_H
#define XRR_KART_ROWS_H
#include "arc_int.h"

/* The part of a pixel row between two lines that cross it: x where each comes in and goes out */
static inline void fk_strip(struct arc_canvas *c, int y, float la, float lb, float ra, float rb, uint32_t ink, unsigned a)
{
    float lm = (la + lb) / 2, rm = (ra + rb) / 2, lw = la < lb ? lb - la : la - lb, rw = ra < rb ? rb - ra : ra - rb; if (lw < 1) lw = 1; if (rw < 1) rw = 1;
    if (!sane(lm) || !sane(rm) || rm + rw / 2 < (float)(c->x0) || lm - lw / 2 > (float)(c->x1)) return;
    int x = imax(down(lm - lw / 2), c->x0), end = imin(up(rm + rw / 2), c->x1), in = up(lm + lw / 2), out = down(rm - rw / 2); lw = 1 / lw; rw = 1 / rw;
    if (end - x > 90 && in >= out) return;                                /* as good as level: nothing to see of it */
    while (x < end) {
        if (x >= in && x < out) { arc_span(c, y, x, imin(out, end), ink, a); x = out; continue; }
        float l = arc_clamp(((float)(x) + .5f - lm) * lw + .5f, 0, 1), r = arc_clamp(((float)(x) + .5f - rm) * rw + .5f, 0, 1); if (l > r) arc_span(c, y, x, x + 1, ink, (unsigned)((float)(a) * (l - r) + .5f));
        x++;
    }
}
/* A shape with a level top and bottom, on whole pixel rows: from ya, where it reaches from la to ra, down to yb, lb and rb */
static inline void fk_quad(struct arc_canvas *c, float ya, float la, float ra, float yb, float lb, float rb, arc_rgb col, int alpha)
{
    const float k = c->k; int y0 = (int)(ya * k + .5f), y1 = (int)(yb * k + .5f); if (y1 <= y0 || !sane(ya) || !sane(yb)) return;
    const uint32_t ink = spread(to565(col)); const unsigned a = alpha32(alpha); float kl = (lb - la) / (yb - ya), kr = (rb - ra) / (yb - ya), l = la * k + kl * ((float)(y0) - ya * k), r = ra * k + kr * ((float)(y0) - ya * k);
    for (int y = y0; y < y1; y++, l += kl, r += kr) if (y >= c->y0 && y < c->y1) fk_strip(c, y, l, l + kl, r, r + kr, ink, a);
}
#endif
