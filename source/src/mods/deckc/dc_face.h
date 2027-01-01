/* dc_face.h -- ExtendRR, deck 3: how three decks and their mixer look. One place for the colours and the parts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As the stock screen: black, grey frames, slate tabs, navy title bars, white letters. No deck has a colour that means something:
 * its number and its place tell it apart. One tab is light: the deck one is on, with a white line around all of it (two
 * light ones did not say which). The lighter title bar is the deck the left side's buttons work; the other one of 1 and 3 is dimmed, but not what the
 * room hears: that says ON AIR and how loud, and how to take it. Amber is MASTER, red
 * is what the room hears (and the first beat of a bar), green is a thing that is on. The tab is xrr_deck_tile(), as everywhere, so it
 * follows the setting.
 */
#ifndef XRR_DC_FACE_H
#define XRR_DC_FACE_H
#include "../cdjview/cdj_parts.h"
#include "../../ui/deckcolor.h"
#include "dc_desk.h"

#define F_REST   CDJV_RGB(27, 35, 51)            /* a cell, a tab at rest */
#define F_FRAME  CDJV_RGB(154, 163, 173)
#define F_LINE   CDJV_RGB(60, 66, 76)
#define F_NAVY   CDJV_RGB(32, 58, 134)           /* the title's bar */
#define F_DIM    CDJV_RGB(20, 27, 48)            /* the same of the deck that the left side's buttons do not work now */
#define F_LIGHT  CDJV_RGB(222, 228, 238)         /* chosen */
#define F_LIFT   CDJV_RGB(52, 86, 182)           /* the same of the deck in hand */

uint16_t face_tile(const struct desk_deck *d, uint16_t *ink);               /* light: the deck one is on; slate: it has a song, dark: empty. With deck 3 off light is what plays, as everywhere */
void face_tab(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d);       /* the deck's number */
int  face_waits(struct cv *v, int x, int y, const struct desk_deck *d);                  /* its fader does nothing yet: a small fader, 16 high, and the way it has to go. -> how wide, 0 = nothing waits */
void face_fill(void *v, int x, int y, int w, int h, uint16_t c);                         /* cv_rect for ks_disk() */
void face_title(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d);
void face_outline(struct cv *v, int x, int y, int w, int h, uint16_t c);                 /* the deck one is on: all around it */
void face_strip(struct cv *v, int x, int y, int h, const struct desk_deck *d);           /* 32 wide, on its tile: HI, MID, LOW and fader, each with the place of the hand */
#define FACE_EDIT "MOVE TO MATCH"    /* the boxes of the controls that stand elsewhere for the deck that is in the hands now */
#define FACE_TAKE "VINYL: TAKE IT"                /* beside a deck that sounds while the fader in the hand, which is another deck's now, is down */
#define FACE_TAKE_1 "VINYL:"     /* the same in two short lines, where a column or a title has no room for it */
#define FACE_TAKE_2 "TAKE IT"
int  face_state(struct cv *v, int right, int y, int h, const struct desk_deck *d);        /* its state in a frame, ends at right; -> where it starts. v NULL: only that */
void face_cell(struct cv *v, int x, int y, int w, int h, uint16_t ground);  /* grey frame, soft corners */
void face_bpm(struct cv *v, int x, int y, int w, int h, int font, const struct desk_deck *d);
int  face_time(struct cv *v, int x, int y, int font, const struct desk_deck *d);
void face_play(struct cv *v, int x, int y, int play);
void face_phones(struct cv *v, int x, int y, uint16_t c);
void face_cue(struct cv *v, int x, int y, const struct desk_deck *d);         /* the same, 16 x 14: green = its headphones CUE is on, grey = off or not known */
void face_arrow(struct cv *v, int x, int y, int dir, int size, uint16_t c); /* its point at x, y. dir: 0 up, 1 right, 2 down, 3 left */
void face_knob(struct cv *v, int x, int y, int r, const struct desk_ctl *k, int rests);              /* middle and radius: where it is, and where it has to go */
void face_level(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d);     /* the bar beside a deck's number */
void face_small(struct cv *v, int x, int y, int w, const struct desk_deck *d);            /* the small mixer of one deck, 32 high */
void face_next(struct cv *v, int x, int y, int w, int h, const struct desk *d);           /* whose the left side is, and the next useful step: one line */
void face_brief(char *o, unsigned n, const char *t);                                      /* the same sentence for the strip on the stock screen: beside the sign there is room for some 40 letters */
int  face_next_w(int w, int h, int left);                                                 /* so wide its sentence may be there, in T_S. T_CHIP has no small letters: never for a sentence */
int  face_sign(struct cv *v, int x, int y, int h, int font, int narrow, const struct desk *d);      /* "DECK 3" in a light box, or "DECK 1" in a frame, and beside it LEFT SIDE; narrow: LEFT; -> how wide. v NULL: only that */
void side_what(char *o, unsigned n, const struct desk *d, int chosen);                      /* beside them, small: LEFT SIDE, or LEFT SIDE: DECK 3 */
const char *left_what(const struct desk *d);                                                /* the line below the large words there */
void face_row(struct cv *v, int x, int y, int w, int h, const struct desk *d);            /* 1 2 3, the chosen one light, and what it means: after DECK 1/2, 40 to 58 high */
#endif
