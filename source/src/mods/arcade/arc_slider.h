/* arc_slider.h -- ExtendRR: RR Arcade: a TEMPO slider that a game has borrowed. No player address, no clock: tested on a computer.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * While the game has it the song keeps its tempo. After it the slider stands somewhere else, so it does nothing
 * until it is back where the player knows it, as the player's own does after SYNC: the song never jumps.
 */
#ifndef ARC_SLIDER_H
#define ARC_SLIDER_H
#define ARC_SLIDER_NEAR 0.012f            /* so near it is back: 0.1 % of tempo at 10 */
struct arc_slider { float told, v; unsigned char known, away; };        /* what the player knows; the last event; it is not back yet */
/* A slider event, -1 .. 1. 1 = kept: the player is not told. Its first event ever, in a game, is as good as where it stood */
static inline int arc_slider_keep(struct arc_slider *s, float v, int game)
{
    if (!s->known) { s->known = 1; s->told = s->v = v; }
    const float was = s->v - s->told, is = v - s->told;
    s->v = v;
    if (game) { s->away = 1; return 1; }
    if (s->away && (is > ARC_SLIDER_NEAR || is < -ARC_SLIDER_NEAR) && was * is > 0) return 1;
    s->away = 0; s->told = v; return 0;
}
#endif
