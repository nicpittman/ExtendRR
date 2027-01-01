/* full.h -- ExtendRR: the MODS menu over the whole screen (menu_size = full screen).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The same pages, rows and keys as the small menu: menu.c has them. full.c turns a page into the plain words below, full_draw.c turns
 * those into the picture and asks nobody anything. So whoever has the words may draw it, on any thread: RR Demo does.
 */
#ifndef XRR_FULL_H
#define XRR_FULL_H
#include "look.h"

#define FM_W 800
#define FM_H 480
#define FM_ROWS 10
#define FM_CHIPS 28
#define FM_ROW_Y 62                              /* the rows */
#define FM_ROW_H 34
#define FM_ROW_W 392
#define FM_X 12                                  /* the ground of a page another file fills */
#define FM_Y 64
#define FM_GW (FM_W - 2 * FM_X)
#define FM_GH 336

typedef struct { const char *label; char v[24], btn[28]; uint8_t st, kind, cur, ok; } fm_row;      /* btn: its button (buttons.h); label NULL: no row there; st: UI_ON ..; kind: ROW_, or FM_HEAD: a sub-heading, only its label */
#define FM_HEAD 99
enum { FM_PLAIN, FM_USED, FM_USED_STOCK, FM_NAME };       /* a choice; the one in use; and it is the player's own; a row of the page behind the door */
typedef struct { char t[24]; uint8_t is, offer; } fm_chip;
typedef struct {                                 /* one line per deck, always there */
    uint8_t loaded, playing, air, bad, soon, flac; /* bad: msg is an error; soon: under 30 seconds left */
    char title[80], left[10], bpm[8], msg[32];
} fm_deck;
#define FM_DECKS 4                               /* so many it has room for */
enum { FM_LIST, FM_INFO, FM_FILLED };
typedef struct {
    int page, kind;                              /* page: 1 .., another number = another picture; kind: FM_ */
    struct { const char *parent; char name[28]; int first, at, n, guide, state, version; } title;       /* first: the page is the first one; n: 0 = all rows are in view; guide: INFO opens it for this row; state: set_page_state; version: show XRR_VERSION */
    fm_row row[FM_ROWS]; int top, n;
    struct {
        const char *head, *push; char help[128], def[32], more[48]; int no;      /* no: PUSH does nothing here, the help says why */
        fm_chip chip[FM_CHIPS]; int chips;
        int part, whole;                         /* a number of 1 .. whole; 0 = it is none */
        /* def: the choice we ship, "" = none to name */
        char key[4][10], fx[4][16]; uint8_t ours[4]; int keys;    /* Beat FX and Color FX: what is in the bank */
    } pane;
    char info[N_INFO][2][40]; menu_mod mod[XRR_MAX_MODULES]; int nmod, info_at;
    int busy;                                    /* Info: a bar beside the player's CPU, 1 + its %; 0 = none */
    struct { const char *turn, *part, *push, *back; int edit; } foot;       /* part: SHIFT + TURN, on a page with sub-headings */
    fm_deck deck[FM_DECKS]; int decks;           /* so many of them there are; 0: no such line */
    int left;                                    /* the deck that the left side works, ask/dc_sign.h */
} fm_page;                                       /* cleared before it is filled: parts are compared as bytes */

void full_draw(uint16_t *px, const fm_page *now, fm_page *was);      /* only what is not as in `was`, which is then `now`; NULL: all of it */
int  full_info_last(int nmod);                   /* so many turns until the last module is in view */

/* full.c, menu thread */
int  full_on(void);                              /* the menu is to be over the whole screen */
void full_reset(void);
void full_menu(uint16_t *px, const menu_now *m); /* a look's `menu`, FM_W x FM_H */
int  full_tick(long now);                        /* the line with the decks: 1 = draw again */

/* deckline.c, menu thread */
void deckline_read(fm_deck d[2], long now);      /* the player's two */
int  deckline_all(fm_deck d[FM_DECKS], long now);       /* and the extra ones; -> how many decks there are now, 2 or more */
#endif
