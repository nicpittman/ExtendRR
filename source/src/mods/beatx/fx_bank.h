/* fx_bank.h -- ExtendRR: the banks of the FX page WITH DECKS, and the door for one whose tiles belong to somebody else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A bank is 8 tiles, arranged as the 8 pads of the unit: four for deck 1, four for deck 2. fx_deck.c draws them, fx_play.c plays them.
 *
 * SOMEBODY ELSE'S BANK. It is always the last one. A mod has it by defining the two functions below; nothing is registered, and without
 * them there is no such bank. Both are called on the FX page's own thread, never on the sound or the key thread: they may take a lock that
 * is free again soon, and set what the mod's own sound code reads. The page draws the tiles, takes the pads, measures how long they were
 * held, gives them back, and says who has them; the mod only says what its tiles are and does what a press means.
 */
#ifndef XRR_FX_BANK_H
#define XRR_FX_BANK_H
#include <stdint.h>

#define FXB_N 8
#define FXB_MAX 10
#define FXT_NONE 255                         /* a place without a tile */
#define FXT_GUEST 56                         /* FXT_GUEST .. + 7: the tiles of somebody else's bank; behind all numbers of fx_page.h */
#define FXT_SNAP (FXT_GUEST + FXB_N)         /* and those of SNAPSHOTS (fx_snap.h), drawn in the same way */
#define FXT_BTN (FXT_SNAP + FXB_N)           /* and those of BUTTONS (fx_btn.h) */
struct fx_bank { const char *name; uint8_t cell[FXB_N], grid; };      /* grid: it is a row of the page with ALL EFFECTS, COLOR FX left and BEAT FX right */
/* How many there are now. more: with the seven of fx_more; colors: so many COLOR FX can be chosen, 0, 4 or 16; pairs: with those of fx_chains; picks: so many patterns has what is on the
 * controls; snaps: SNAPSHOTS are there; btn: BUTTONS too; guest: somebody else's is there, as the last one (its name is "" here) */
int fx_banks(struct fx_bank *b, int more, int colors, int pairs, int picks, int snaps, int btn, int guest);
/* The same for ALL EFFECTS (fx_all.c): the first four of each row are COLOR FX, the last four BEAT FX, as the controls lie on the unit; then PAIRS, PATTERN and so on, as above */
int fx_banks_sides(struct fx_bank *b, int more, int colors, int pairs, int picks, int snaps, int btn, int guest);
int fx_bank_of(const struct fx_bank *b, int n, int cell, int *at);                          /* in which bank it is, and where; -1 = in none */
/* The knob: the next tile there is (rows 0), or the same place in the next bank (rows 1). can: this tile can be chosen now. -> the new one */
int fx_bank_go(const struct fx_bank *b, int n, int cur, int d, int rows, int (*can)(int cell));

/* ---- somebody else's bank ---- */
enum { FXG_IDLE, FXG_ON, FXG_ARMED, FXG_CANNOT };        /* a tile: grey, green (it sounds or runs now), amber (waits for its beat), dim (not possible now) */
struct fx_guest_bank {                       /* comes in all 0 */
    char name[16];                           /* of the bank, in capitals: "SNAPSHOTS" */
    char help[80];                           /* one line at the foot while this bank shows: what one gets, or why nothing can be done now */
    char knob[24];                           /* what LEVEL/DEPTH is for here: "how far". "" = as for the effects */
    char now[32];                            /* large, while one of them is ON or ARMED: "BASS SWAP". "" = the tile's own name */
    uint8_t warn;                            /* 1 = `now` is something to be done by hand, now: in amber. 2 = and `help` has the foot, whatever is chosen */
    struct { char name[19]; uint8_t is; } tile[FXB_N];   /* name "" = no tile there; a space in it is where it may be cut into two lines */
};
/* With every picture, some 30 times a second while the page is open. 1 = the bank is there. Must be quick */
int xrr_fxguest_bank(struct fx_guest_bank *o) __attribute__((weak));
/* A tile was pressed (down 1, ms 0) or let go (down 0, ms = held for so long), by its pad or by PUSH of the knob (that comes as both, ms 0).
 * What was pressed is always let go too, also when the page closed or the bank went meanwhile. LEVEL/DEPTH: xrr_beatfx_level(), 0 .. 1 */
void xrr_fxguest_press(int tile, int down, int ms) __attribute__((weak));
#endif
