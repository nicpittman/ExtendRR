/* dc_desk.h -- ExtendRR, deck 3: three decks and a mixer as numbers. Everything the screens of deck 3 show comes from here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Decks 0, 1 are the player's and only shown. Deck 2 is what the DJ reads as deck 3, deck 3 what would be deck 4. Odd ones share the left side's
 * buttons, fader and knobs, even ones the right side's.
 */
#ifndef XRR_DC_DESK_H
#define XRR_DC_DESK_H
#include <stdint.h>
#include "../cdjview/cdjview_draw.h"

enum { DESK_MOST = 4 };                          /* so many decks a picture has room for; how many there are says desk.decks */
static inline int desk_side(int n) { return (n - 1) & 1; }          /* deck 1 .. 4 -> 0 left, 1 right */
enum desk_state { DS_EMPTY, DS_LOADS, DS_READY, DS_CUED, DS_SOON, DS_PHONES, DS_AIR, DS_SILENT };       /* DS_SILENT: it runs and nobody hears it */
/* A knob or a fader. 0 .. 1000; a knob's middle is 500 */
struct desk_ctl {
    uint8_t there;               /* there is one for it on the unit */
    uint8_t pick;                /* it moves nothing yet: 1 = from real it first has to go to now, 2 = where it stands is not known before it is turned */
    int16_t now, real;           /* what is heard; where the control on the unit stands, which is only shown while it waits (note 163) */
};
/* What stands elsewhere since the hands changed deck, and where to put it. The player asks for the same at its
 * TEMPO slider after SYNC. A line goes when that control does something again (dc_board.c) */
enum { DM_TRIM, DM_HI, DM_MID, DM_LOW, DM_FADER, DM_CROSS, DM_TEMPO };          /* the first five as LH_* in dc_hands.h */
struct desk_move { uint8_t what, up, stir, done; char to[10]; };              /* up: the way, to the right for a knob; stir: a hand moves it, and it does nothing; done: it is back; to: "80 %", "-20", "OFF", "DOWN", "LEFT", "+1.6 %" */
struct desk_moves { uint8_t n, left, deck; struct desk_move m[7]; };            /* deck: the one in the hands; left: so many are not back yet. One that is keeps its place until all are */
enum { DESK_HI, DESK_MID, DESK_LOW };
struct desk_deck {
    uint8_t  n, state, soon, load;               /* 1 .. 4; enum desk_state; beats until it starts; loading, of 100 */
    uint8_t  hand, play, master, red, fits;      /* a side's buttons work it (deck 3); 0 empty, 1 stands, 2 runs; its last seconds; its key goes with the master's */
    uint8_t  rest;                               /* the left side's buttons work the other one: it is dimmed */
    uint8_t  flac;                               /* [FLAC] beside the title: CDJV_X_FILE and the file type */
    uint8_t  chosen;                             /* the deck one is on, by DECK 1/2 or VINYL: the only light number, with the bold black line inside, and a white line around all of it */
    uint8_t  known;                              /* deck 3 is on, so that is said */
    uint8_t  heard, lies;                        /* it rests and the room hears it: how loud, 1 .. 100; and the fader in the hand is down all the same */
    uint8_t  usb, snap;                          /* the stick it is from: 1, 2, 0 = not known; what QUANTIZE does on its side, eighths of a beat (dc_room_snap) */
    uint8_t  right, at;                          /* deck 3: the crossfader is silent on the right; it has the fader of side 1, 2 and not the crossfader */
    uint8_t  cue;                                /* the headphones get it: 0 no, 1 yes, 2 not known */
    uint8_t  way;                                /* deck 3: 1 = only in the headphones, 2 = it may go into the mix; */
    uint8_t  knob;                               /* its fader is a knob of the MIC EQ (dc_own.h): 1 = and LOW is its bass, 2 = and it has no knob for that */
    uint8_t  one, mine;                          /* deck 3: its fader is FADER 1; the left side's fader and knobs are its now */
    int16_t  kept;                               /* the small disk before its title: xrr_keep_sign (../keep/keep.h), 0 = none */
    int16_t  level;                              /* what the room gets of it, 0 .. 1000 */
    struct desk_ctl eq[3], fader, trim;          /* trim: deck 3's */
    char title[72], artist[56], time[8], tenth, bpm[8], key[9], pitch[10];
    uint8_t left, last;                          /* TIME MODE: the time is what is left, with a minus before it; it is in its last 30 seconds, whichever of the two is shown */
};
struct desk { struct desk_deck d[DESK_MOST]; uint8_t decks, right, side; struct desk_ctl back[5], back_2[5]; char next[72]; uint8_t care, mic, left, act, row; struct { uint8_t deck, pct, lies; } rest;
    int16_t trims[2]; struct desk_ctl tempo; uint8_t stir, jog; struct desk_moves set; };
/* side: 4 decks only, the side whose words and moves these are, the one that was touched last: 1 left, 2 right, 0 = not said */
/* tempo: the player's own deck on that side, % x 100, pick: its
 * slider does nothing until it is there; trims: what decks 1 and 2 have, -1 = not known; jog: how the left wheel works, 0 = not known, 1 VINYL, 2 CDJ: the light of the VINYL button says whose the side is meanwhile; stir: 1 + DM_* of the control that was moved and does nothing */
/* rest: the deck that is not in the hands and sounds in the room all the same, 0 = none (dc_heard.h) */
/* decks: 2 .. 4, set by board_rest() if nobody did. right: the deck that the right side's buttons work, 2 or 4; 0 = 2, there is no other */
static inline struct desk_ctl *desk_back(struct desk *k, int side) { return side ? k->back_2 : k->back; }
static inline int desk_of_side(const struct desk *k, int side) { return side ? k->right : k->left; }          /* the deck that side's buttons work */
static inline int desk_decks(const struct desk *k) { return k->decks > 1 && k->decks <= DESK_MOST ? k->decks : 3; }
/* left: the deck that the left side's buttons work, 1 or 3; 0 = deck 3 is off. act: the player's own deck in hand, 1 or 2. row: DECK 1/2 was
 * tapped a moment ago: the row of boxes shows, with the chosen deck light */
/* back: deck 1's TRIM, HI, MID, LOW and fader that still wait for the hand, which was on deck 3: pick 1. back_2: deck 2's after deck 4. next: the next useful step; care: it is a warning; mic: why MIC EQ LOW and HI are
 * not deck 3's: 0 they are, 1 MIC is on, 2 the riser has them, or nobody follows them */

const char *desk_word(const struct desk_deck *d, char t[16]);               /* EMPTY, READY, CUED, STARTS IN 3, HEADPHONES, ON AIR: how loud, its red bar says */
const char *desk_knob(const struct desk_deck *d, int e);                     /* what turns it, as printed on the unit; "" = nothing now */
const char *desk_fader(const struct desk_deck *d);
int desk_in_hand(const struct desk *k);                                      /* the one deck that is light: 1 .. 4 */
const struct desk_deck *desk_ours(const struct desk *k);                     /* the one of ours (3, 4) that is in the hands, else deck 3 */
#endif
