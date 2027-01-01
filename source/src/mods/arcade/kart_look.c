/* kart_look.c -- ExtendRR: RR Arcade, RACERR: what lies on the road, and the pictures of what one has.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define FK_SMALL
#include "kart.h"
#include "arc_gfx.h"
#include "kart_look.h"

#define DARK 0x0a0c16

/* What can be picked up: a record that turns, standing over the road */
void ka_record(struct arc_canvas *c, float x, float y, float s, float beat, arc_rgb col, int alpha)
{
    float w = arc_cos(beat / 4), r = .72f * s; if (r < 1.3f) { arc_disc(c, x, y - 1.3f, 1.1f, col, alpha); return; } if (w < 0) w = -w;
    w = .15f + .85f * w; y -= .95f * s; arc_oval(c, x, y, r * w, r, 0x1a1138, alpha); arc_hoop(c, x, y, r * w, r, s * .14f, col, alpha); arc_oval(c, x, y, r * w * .3f, r * .3f, col, alpha);
}
/* The picture of what one has, in a circle of radius r */
void ka_item(struct arc_canvas *c, int item, float x, float y, float r, float beat)
{
    float f;
    switch (item) {
    case KI_SLIPMAT: arc_oval(c, x, y + r * .1f, r * .72f, r * .44f, 0x2b3350, 255); arc_hoop(c, x, y + r * .1f, r * .72f, r * .44f, r * .1f, ARC_INK, 255); arc_oval(c, x, y + r * .1f, r * .12f, r * .08f, ARC_INK, 255); break;
    case KI_AIRHORN: { const float q[] = { x - r * .5f, y - r * .16f, x - r * .5f, y + r * .16f, x + r * .34f, y + r * .5f, x + r * .34f, y - r * .5f }; arc_poly(c, q, 4, 0xff4a3d, 255); arc_round(c, x - r * .72f, y - r * .2f, r * .26f, r * .7f, r * .08f, ARC_INK, 255); f = arc_sin(beat) * .06f; arc_arc(c, x + r * .3f, y, r * (.48f + f), r * .09f, .15f, .35f, ARC_INK, 255); break; }
    case KI_ECHO: for (int i = 0; i < 3; i++) arc_ring(c, x - r * .3f + (float)i * r * .3f, y, r * (.5f - (float)i * .13f), r * .1f, ARC_GOLD, 255 - i * 75); break;
    case KI_LEECH: arc_arc(c, x, y, r * .5f, r * .2f, .5f, 1.25f, ARC_MINT, 255); arc_disc(c, x + r * .5f, y, r * .17f, ARC_MINT, 255); arc_disc(c, x, y + r * .5f, r * .26f, ARC_MINT, 255); arc_disc(c, x - r * .02f, y + r * .47f, r * .08f, DARK, 255); break;
    default: break;
    }
}
