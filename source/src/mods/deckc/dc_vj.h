/* dc_vj.h -- ExtendRR, deck 3: the decks along the bottom of VJ View (dc_vj.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_VJ_H
#define XRR_DC_VJ_H
#include "dc_desk.h"

#define VJ_MOST     4
#define VJ_LINE_H   22                   /* the help under the strip, while there is something to say */
#define VJ_TITLE_MS 4000                 /* so long a title shows */
#define VJ_LINE_MS  1500                 /* and the line stays so long after its last word: it does not come and go */
/* What the strip showed. All 0 = it is new: no title for what was there before */
struct vj_seen { uint8_t begun, chosen; char song[VJ_MOST][72]; long title_at[VJ_MOST], line_at; };

int  vj_says(const struct desk *k);                                      /* the hands are asked for something */
/* decks: how many there are, 3 or 4 */
int  vj_look(struct vj_seen *w, const struct desk *k, int decks, long now);         /* once for each picture, before it is drawn. -> rows for the line under the strip, 0 = none */
void vj_strip_draw(uint16_t *px, const struct desk *k, int decks, const struct vj_seen *w, int line, long now);      /* on the finished 800 x 480 picture; line: what vj_look said */
/* dc_scene.c, for CDJ View and VJ View. The view's thread */
struct cdjv_state; struct cdjv_canvas; struct cdjv_deck;
int  xrr_deck3_draw(const struct cdjv_state *s, struct cdjv_canvas *c);        /* CDJ View with 3 or 4 decks. -> how many it drew, 0 = the view draws its own two */
int  xrr_deck3_vj(const struct cdjv_state *s, const struct cdjv_deck **extra, int room, int *line);        /* the decks for the strip in VJ View */
void xrr_deck3_vj_done(uint16_t *px, int line);          /* px: the picture, with the strip on it; NULL: there is none */
#endif
