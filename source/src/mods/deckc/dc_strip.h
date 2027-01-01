/* dc_strip.h -- ExtendRR, deck 3: its strip between the two waveforms of the stock screen. Numbers in, a picture out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_STRIP_H
#define XRR_DC_STRIP_H
#include "dc_desk.h"
#include "../cdjview/cdj_parts.h"
#define STRIP_X    132                   /* right of what the stock screen says about decks 1 and 2, left of its Beat FX */
#define STRIP_Y    124
#define STRIP_W    536                   /* as all that stand there: the display unit takes steps of 8 (platform/display.c) */
#define STRIP_H    58
#define STRIP_ZOOM 512                   /* and its scale: 2 entries of the waveform to a column */
#define STRIP_HEAD 268                   /* the stock waveform's playhead, in columns of the strip, whose left edge is the waveform's: the three have one line for "now" */
/* px: 800 columns a row; the strip is drawn at x, y. head: where "now" is, as STRIP_HEAD; the scale is s->zoom_q8 */
void strip_draw(uint16_t *px, int x, int y, int head, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, struct cdjv_peaks *q);
#endif
