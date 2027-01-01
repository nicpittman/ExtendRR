/* stempage.h -- ExtendRR: the STEMS page: the parts of both songs as tiles, on the pads of each deck.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * stemctl.c has the parts, the pads and their lights. This is what lies over the decks meanwhile, and the knob and BACK. stempage.c says what is
 * to be seen and when, stemdraw.c draws it. All of it is asked weakly: stemctl.c works without it.
 */
#ifndef XRR_STEMPAGE_H
#define XRR_STEMPAGE_H
#include <stdint.h>
#include "../../ask/busy.h"          /* xrr_stems_pads, _docks, _back: for the others */
#include "stemctl.h"

void stp_start(void) __attribute__((weak));               /* once, when the stems are in */
int  stp_opens(int d, int pads) __attribute__((weak));    /* BEAT LOOP was pressed on deck d. pads: they are the stems' now; 0: that song has none. 1 = the page has it */
void stp_pads_gone(void) __attribute__((weak));           /* key thread: a pad mode key gave a deck its pads back */
int  stp_tick(long now) __attribute__((weak));            /* the control thread: so many us until it wants to look again, 0 = it is not there */


/* ---- what is on it, stempage.c for stemdraw.c ---- */
#define STP_SONG 48
enum { STP_NO_VOICE, STP_VOICE, STP_DRUMS, STP_SWAP, STP_FIND, STP_MOVES = 8 };      /* the row below the tiles: three of deck 1, SWAP DRUMS, SONGS, three of deck 2 */
#define STP_SIDE(i) ((i) > STP_FIND)                     /* the deck of a move, and which of the three it is */
#define STP_KIND(i) ((i) > STP_FIND ? (i) - STP_FIND - 1 : (i))
enum { STP_CAN, STP_NEEDS_STEMS, STP_NEEDS_SYNC, STP_NEEDS_ONE, STP_NO_BARS };      /* SWAP DRUMS: why not */
struct stp_deck {
    uint8_t why, heard, plays;            /* SCW_; the timing is checked; the deck plays */
    uint8_t pads, other;                  /* its pads are stems; 3/4: they are Deck 3/4's now */
    uint8_t number;                       /* the logical deck shown in this two-slot page, 1..4 */
    uint8_t bypass, all, held, only;      /* the full mix is on; nothing is off or turned down; 1 + the pad that is held; a bit for each part that plays while others are off */
    struct { uint8_t off, level; } part[SCP_PARTS];
    uint16_t colour;
    char song[STP_SONG];
};
struct stp_face {
    struct stp_deck d[2];
    int8_t cur;                           /* the move TURN has chosen, -1 = none */
    uint8_t swap, waits;                  /* STP_CAN ..; it comes with the next bar */
    int32_t songs;                        /* with stems, on the sticks; -1 = our song list is not there */
    char say[72], hide[32];               /* for a moment, in place of the last line; which key hides the page or shows it */
};
void stp_draw_page(uint16_t *px, const struct stp_face *f);        /* DOCK_W x DOCK_H */
#define STP_LINE_H 22
void stp_draw_line(uint16_t *px, const struct stp_face *f);        /* DOCK_W x STP_LINE_H */
extern const char *const STP_MOVE[STP_FIND + 1];
extern const char *const STP_PART[SCP_PARTS];
#endif
