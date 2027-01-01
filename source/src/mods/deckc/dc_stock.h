/* dc_stock.h -- ExtendRR, decks 3 and 4 on the player's own screen (deckc_stock = swap): the same two panels that it has for decks 1 and 2. Numbers in, a picture out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_STOCK_H
#define XRR_DC_STOCK_H
#include "dc_desk.h"
#include "../cdjview/cdj_parts.h"

/* Above: the tab, the stick, the key and the waveform. Deck 1's place, and right below it deck 2's */
#define SWAP_W     688                   /* up to the Beat FX */
#define SWAP_Y     14
#define SWAP_H     140
#define SWAP_H2    150
#define SWAP_WAVE  131                   /* the waveform's left edge */
#define SWAP_LANE  536
#define SWAP_EXT   52                    /* rows from its middle, WV_TOP: a height is a row */
/* Below: the song's name, its time, tempo and all of it in small. x: 0 or 400. Nothing in there is see-through */
#define SWAP_FOOT_Y 310
#define SWAP_FOOT_H 170
#define SWAP_FOOT_W 400
#define SWAP_CLOCK_X 130                 /* the time alone: the only thing down there that changes with every picture */
#define SWAP_CLOCK_Y 368
#define SWAP_CLOCK_W 182
#define SWAP_CLOCK_H 36
struct swap_keep { uint16_t ring[SWAP_LANE * SWAP_EXT]; struct ring_key key; struct cdjv_peaks peaks; struct over_cols over; };      /* one for each deck: only new columns are painted */
/* px: 800 columns a row. head: the column of "now", as the player has it; the scale is s->zoom_q8 */
void swap_draw(uint16_t *px, int y, int h, int head, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int which, struct swap_keep *q);
void swap_foot(uint16_t *px, int x, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int which, struct swap_keep *q);
void swap_clock(uint16_t *px, int x, const struct cdjv_deck *song, const struct desk *k, int which);
/* What there is to say, one line at x, y between the two waveforms, SWAP_LANE wide: a warning, the next step, or a control
 * that a hand moves and that first has to go somewhere. -> 0 = nothing: the usual */
int  swap_says(const struct desk *k);
void swap_line(uint16_t *px, int x, int y, int h, const struct desk *k);
#endif
