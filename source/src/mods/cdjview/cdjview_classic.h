/* cdjview_classic.h -- ExtendRR: CDJ View without waveforms (cdjview_classic.c). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CDJVIEW_CLASSIC_H
#define CDJVIEW_CLASSIC_H
#include "cdjview_int.h"

#define CLASSIC(s) ((s)->extra & CDJV_X_CLASSIC && (s)->layout < CDJV_DJ)          /* the four layouts; the decks under VJ View's picture keep their waveforms */

/* what is on the screen, piece by piece: a piece is drawn again when its record differs */
struct cls_ring { uint16_t at, cue; uint8_t on, play; };       /* the marks, 1024 = once round; cue 0xffff = none; play: 0 unknown, 1 stopped, 2 playing */
struct cls_beat { uint8_t beat, run, master, glow; int16_t off; uint8_t deck, says, tone; };     /* one deck's row: the beat that is lit, 0 = none; glow: of 128, less towards the next beat; off: so far it stands beside its place; says: 1 no beat grid, 2 by ear */
enum { CLS_HAND = 1, CLS_OTHER, CLS_OUT };                     /* tone, with three decks or four: 0 = the deck's own colour. As the meter there: white in the hand, the others grey, red out of time. Decks with colours of their own keep them */
struct cls_time { uint8_t on, msg, load, left, cue; char t[6], loop[10]; };
struct cls_tempo { uint8_t on, range, hidden; char t[8]; };
struct cls_bpm { uint8_t on, master, sync, hidden; char whole[4], part[2]; };
struct cls_key { uint8_t on, quantize, mtempo, fits; char key[9]; };
struct cls_bar { struct over_view o; uint8_t end; };           /* end: the last 30 s, 1 lit, 2 dark */
struct cls_shown { struct cls_ring ring; struct cls_beat beat[2]; struct cls_time time; char fr[4]; struct cls_tempo tempo; struct cls_bpm bpm; struct cls_key key; struct cls_bar bar; };

/* pane i of a layout: the two pieces that cdjview_draw.c draws as ever, and SINGLE's box for the other deck */
void cls_layout(const struct cdjv_state *s, int i, struct cdjv_rect *num, struct cdjv_rect *head, struct cdjv_rect *other);
/* the rest of pane i, deck d. What it changed goes into c->rect, but with full */
void cls_pane(const struct cdjv_state *s, int i, int d, struct cdjv_canvas *c, struct cv *v, struct cls_shown *o, struct over_cols *q, int full);

/* The same for one deck of a picture that has its own numbers (../deckc/dc_three.c): the ring and the beats in the waveform's place, the bar in that of the whole song (w 0 = none).
 * s: a state with that deck as d, and as the other one the deck its beats are compared with; n: its number, 0 .. 3; tone: CLS_* */
void cls_deck(const struct cdjv_state *s, int d, int n, int tone, const struct cdjv_rect *lane, const struct cdjv_rect *whole, int up, struct cdjv_canvas *c, struct cv *v, struct cls_shown *o, struct over_cols *q, int full);

#endif
