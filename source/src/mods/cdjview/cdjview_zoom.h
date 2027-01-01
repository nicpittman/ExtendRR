/* cdjview_zoom.h -- ExtendRR: CDJ View, how much of the song a waveform shows (cdjview_zoom.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_ZOOM_H
#define XRR_CDJVIEW_ZOOM_H
#include <stddef.h>
#include <stdint.h>

struct cdjv_state;
/* A step of the knob: so many bars from the left edge to the right one, in every layout; the last one is the whole song */
enum { ZOOM_1, ZOOM_2, ZOOM_4, ZOOM_8, ZOOM_16, ZOOM_32, ZOOM_64, ZOOM_SONG, ZOOMS };
int  cdjv_zoom_read(const char *word, int layout);           /* cdjview_zoom in ExtendRR.txt -> a step; "normal", "" and what it does not know: the layout's own */
const char *cdjv_zoom_word(int step);                        /* as it stands there, and in capitals in the menu */
void cdjv_zoom_says(char *t, size_t cap, int step);          /* for the readout: "ZOOM 8 BARS" */
/* The view's thread, with every picture: s->zoom_q8 and s->whole for that step. *at: the step of the last picture, < 0 = there was none */
void cdjv_zoom_fill(struct cdjv_state *s, int step, int *at);
/* Deck 3, which is not in the state: after cdjv_zoom_fill, with every picture that shows it. Its bar in the same scale, k->bar_px */
struct cdjv_deck;
void cdjv_zoom_third(const struct cdjv_state *s, struct cdjv_deck *k);
#endif
