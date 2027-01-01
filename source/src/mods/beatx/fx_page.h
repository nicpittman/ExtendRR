/* fx_page.h -- ExtendRR: the FX page, what stands on it. fx_play.c fills it, fx_draw.c draws it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_PAGE_H
#define XRR_FX_PAGE_H
#include <stddef.h>
#include <stdint.h>
#include "fx_bank.h"
#include "fx_ctl.h"
#include "../../platform/display.h"

enum { FXS_OK, FXS_NO_MEMORY, FXS_NO_EXTRA, FXS_NO_TYPES, FXS_STOCK };     /* why: this mod's effects play, or why they do not; the last two: nothing can be chosen */
#define FXT_WAY (FXT_N + FX_CHAINS)      /* the cursor: 0 .. an effect, FXT_N .. a chain where that row is, FXT_WAY .. a way out */
#define FXT_SET (FXT_WAY + FXW_N)        /* and FXT_SET .. a setting of the effect on the controls, below: its patterns */
#define FXT_SETS 6                       /* so many at most */
#define FXT_COLOR (FXT_SET + FXT_SETS)   /* the full page only (fx_full.c): the four COLOR FX buttons, and ALL OFF */
#define FXT_OFF  (FXT_COLOR + 4)
#define FXT_CFX  (FXT_OFF + 1)          /* the pages with both decks: every COLOR FX there is, 4 banks of 4, each bank as its buttons lie */
#define FX_COLORS 16
#define FXT_END  (FXT_CFX + FX_COLORS)
struct fx_swap {                         /* SHIFT is held: the banks of the four COLOR FX buttons, and of the three places of the BEAT FX switch */
    uint8_t on, colors, beats;           /* it shows; there are banks for these, for those */
    uint8_t color, beat;                 /* which one is chosen: 0 .. 3, 4 = MY BANK */
    uint8_t mine;                        /* bit 0: MY BANK of the buttons is there, bit 1: that of the switch */
    char name[8][4][16];                 /* what they play: four banks of four, then four of three */
};
struct fx_show {
    uint8_t cur;                         /* the cursor */
    int8_t  tile;                        /* what is on the controls, FXT_N + n = a chain, -1 = nothing the page has */
    uint8_t way, why, on, grid;
    int8_t  ch, beat, picks;             /* FXC_; which of the BEAT values, -1 = not one of them; how many choices, 0 = a length */
    uint8_t speed, manual;               /* TRANS GATE set by hand */
    uint8_t level, waits;                /* percent; NOISE RISER waits until LEVEL was at 0 once */
    uint8_t far;                         /* NOISE UP: how far it has come, percent */
    uint16_t bpm_x10; uint8_t hide;      /* hide: beatmatch practice by ear, no tempo to be read */
    char value[14];                      /* one of the player's effects: BEAT as the player says it */
    uint8_t more;                        /* the row of the effects a Pioneer mixer has another one for, or none (fx_more) */
    int8_t chains, stays;                /* the row of chains: 1 it is there, -1 there, but no memory for it, 0 not there. The choice a chain keeps, -1 = none */
    uint8_t step, first;                 /* OWN is put together: 1 the first effect is asked for, 2 the second one, after `first` */
    int16_t own;                         /* OWN: first | second << 8, -1 = none yet */
    char color[16];                      /* the Color FX that is on beside it, "" = none */
    uint8_t cmine;                       /* and the page switched it on: FX ON/OFF ends it too */
    uint8_t pair;                        /* a second one can join the first: there is memory for it, or nobody has asked yet */
    int8_t row, rows, row_at;            /* the row of choices: whose (FXL_), how many (0 = there is none), which one is set */
    char track[28];                      /* the key that hides the page and brings it back, with its word for now; "" = this build has none */
    char said[96];                       /* for a moment: which one had to go, and why */
    uint8_t cfx, cbank; char cname[4][16];       /* the full page: which of the four is on, 1 .. 4, 0 = none; the bank in the buttons, 0 = the player's own; their names */
    uint8_t all;                         /* and it is the one with ALL EFFECTS in sight (fx_all.c) */
    uint8_t colors, con; char col[FX_COLORS][14];         /* so many COLOR FX can be chosen; 1 + the one that is on, 0 = none; their names */
    uint8_t deck, bank, banks, who[2];   /* the page WITH DECKS (fx_deck.c): it is this one; which bank shows, of how many; who has the pads of each side, FXP_ */
    char mode[2][13];                    /* and what the player's own pads are there */
    struct fx_guest_bank guest, snap, btn;         /* the last bank, where it is somebody else's; before it SNAPSHOTS and BUTTONS; name "" = there is none */
    struct fx_swap swap;
    uint8_t knob;                        /* the knob chose last, not a pad: the foot says what PUSH does */
    uint8_t ends, hand;                  /* 1 + the way out that is played now; TURN sets the speed of MANUAL, the page open */
    char aux[16];                        /* the AUX knob is being turned: what it does to the Color FX; "" = it rests */
    int8_t ck[2]; uint8_t ckon;          /* where the COLOR knobs stand, -100 .. 100, 0 = in the middle; ckon: they can be read */
    struct { uint8_t is; int8_t a, b; } gone;             /* is: the held pad has switched its own off, a and b: what was on until then */
    uint8_t held, flash;                 /* the pads that are down, a bit each; TURN A COLOR KNOB flashes: white now */
    uint8_t stand, hold, one, part[2];   /* 1 + the stock effect the second one plays for; 1 + the one whose pad is held; a tap plays just that one (fx_tap); 1 + how much of each of the two, percent, 0 = not said */
};
#define FX_LENGTHS 10                    /* 1/16 .. 16 beats: what TRANS has, under every effect of ours */
extern const float FX_LENGTH[FX_LENGTHS];

enum { FXV_PAGE, FXV_TOP, FXV_FULL, FXV_PANEL, FXV_LOW };     /* the page, small at the bottom or at the top, and over the whole screen; over the player's Beat FX column; MANUAL in CDJ View: its last line */
extern const rrp_view FX_VIEW[];
#define FX_PAGE_W 796
#define FX_PAGE_H 190
void fx_draw_page(const struct fx_show *v, uint16_t *px);       /* the page alone, FX_PAGE_W x FX_PAGE_H */
struct fx_full_row { const char *head; uint8_t n, cell[FXT_SETS]; };                      /* the full page: a row, and what the cursor stands on there. head NULL: it goes on */
#define FX_FULL_ROWS 10
int fx_full_rows(struct fx_full_row *r, int more, int chains);                          /* how many there are now */
int fx_draw_put(const struct fx_show *s);            /* 1 = it changed */
/* for CDJ View, any thread: 1 = BEAT is a choice of an effect of ours: its name, or "" where BEAT is not used; 0 = the player's length counts */
int xrr_fxpage_says(char *o, size_t cap);
int xrr_fxpage_chain(char *o, size_t cap);           /* the same: 1 = a chain is on the controls, and this is its name */
int xrr_fxpage_ours(void);                          /* for rrfx: its own effects can play */
int xrr_fxpage_lend(int t);                         /* message thread, right before the player's type is TRANS: rrfx's effect t (XRR_RRFX_GATE ..) plays there from now on. 0 = it cannot */
void xrr_fxpage_moved(void);                        /* a place of the switch brought something: look at once */
int xrr_fxpage_may(void);                            /* for rrfx: 1 = both BEAT keys held are this page's */
#endif
