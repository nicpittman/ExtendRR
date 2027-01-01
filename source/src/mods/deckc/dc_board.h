/* dc_board.h -- ExtendRR, deck 3: what the three decks and their mixer are at this moment, for the screen (dc_desk.h), and what the DJ
 * does next. Numbers in, numbers and words out; nothing of the player in here, no clock, no lock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_BOARD_H
#define XRR_DC_BOARD_H
#include "dc_core.h"
#include "dc_desk.h"
#include "dc_eq.h"
#include "dc_hands.h"

/* a deck of the player: k as CDJ View has it (title, time, tempo, EQ knobs, level 0 .. 256); fader 0 .. 256, -1 = not known; cue: 0, 1, 2 = not known */
void board_real(struct desk_deck *o, int d, const struct cdjv_deck *k, int fader, int cue);
/* deck 3: k its song; artist, key as text; cued: it stands at a place the DJ chose; knobs LOW, HI: where the hand has them (0 .. 1000), -1 = nobody can say */
struct board_three { const struct cdjv_deck *k; int load, starts_in, cued, knob[2], picks; const struct dc_hands *st; int can; };          /* load as dc_picture.load; picks: DC_EQ_LOW | DC_EQ_HIGH that do nothing yet; -1 = the knobs are not deck 3's; st: the left side's fader and knobs as its own, NULL = none; can: they go with the hands */
void board_three(struct desk_deck *o, const struct dc *h, const struct dc_in *in, const struct dc_words *w, const struct board_three *t);
void board_clock(struct desk_deck *o, const struct cdjv_deck *k, int up);          /* the time that is left; up: how long it has played, as TIME MODE of its side says */
void board_rest(struct desk *k);                 /* of decks 1 and 3 the one that the left side's buttons do not work is dimmed: k->left */
const char *board_move_name(int what);            /* DM_*: without the channel, for "HI 1 0" can be read as HI 10. The line begins with the deck, and it is always the left side's */
void board_back(struct desk *k);                 /* after board_real() of decks 1 and 2: their controls that wait for the hand */
struct xdeck; struct own_vol;
void board_fourth(struct desk_deck *o, const struct xdeck *x, const struct own_vol *v);          /* deck 4, from what every screen knows of it (dc_line.h). v: its volume on MIC EQ LOW, NULL = it has no channel of its own */
void board_keys(struct desk *k);                                         /* one way to write the keys, and which go with the deck that is heard */
/* The next useful step, one sentence that fits the strip on the stock screen; -> 1 = it is a warning */
int  board_next(char *o, unsigned n, const struct dc *h, const struct dc_in *in, const struct dc_more *m, const struct dc_words *w);
void board_halted(char *o, unsigned n, const char *why, int side, int hand);             /* the guard stopped the song: why, and what starts it again */
void board_say(char *o, unsigned n, const char *caps);                   /* THE ROOM HEARS IT -> The room hears it; what is printed on the unit stays in capitals */
#endif
