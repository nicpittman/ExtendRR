/* tips_int.h -- ExtendRR: tips, for its own files (tips.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TIPS_INT_H
#define XRR_TIPS_INT_H
#include "tips.h"
#include "tips_line.h"

/* the screens */
enum { TS_STOCK, TS_STACKED, TS_SINGLE, TS_DOUBLE, TS_VERTICAL, TS_VJ, TS_PLAYERS_LIST,
       TS_PLACES, TS_SONGS, TS_BEST, TS_HISTORY, TS_UPNEXT, TS_SEARCH, TS_FXPAGE, TS_PRACTICE, TS_QUICK, TS_N };
/* where a row stands */
enum { TK_HERE, TK_SHIFT, TK_LINE };     /* on the sheet, pressed alone; on the sheet, with SHIFT; only in the line */
/* when a row is right. A key that this version does not have, or that is switched off, is never named */
enum { TW_ALWAYS, TW_FILLED, TW_EXTRA, TW_SET, TW_ROW, TW_NO_ROW,      /* there is something in the list; an extra deck is on the screen; the setting is ON; the menu has that row; it has it not */
       TW_VIEWS, TW_OUR_LIST, TW_NEW_LIST, TW_OLD_LIST, TW_MENU_KEY, TW_NO_MENU_KEY, TW_VJ_PADS, TW_VJ_PICS, TW_VJ_DECKS, TW_AUTOMIX, TW_NO_AUTOMIX,
       TW_HOT, TW_SLIPLOOP, TW_JUMP, TW_SAMPLING, TW_STEMMING, TW_QUEUE,
       TW_RULE, TW_NO_RULE, TW_RULE_LIST, TW_STRIP, TW_WAVES, TW_TAGS, TW_NO_TAGS, TW_FILTERS, TW_HAND3, TW_MIC3, TW_GALAXY, TW_FILTERS_HELD };      /* the key rule holds (menu/keyrule.c), or not; and our song list runs; and CDJ View has its small line; and it shows waveforms */

struct tips_screen { const char *name, *more; };
struct tips_key {
    uint32_t on;                         /* the screens, a bit each */
    uint8_t part;                        /* TK_ */
    uint8_t line;                        /* its place in the line, from 1; 0 = not in it */
    const char *key, *what;              /* what is printed on the key, or "=" and what the table of buttons says it does; what it does */
    uint8_t when; const char *set;       /* TW_; the setting it asks about */
};
struct tips_moment { const char *key, *what; uint8_t each; };      /* each: every time, it answers a key */

extern const struct tips_screen tips_screens[TS_N];
extern const struct tips_key tips_keys[];
extern const int tips_nkeys;
extern const struct tips_moment tips_moments[TM_N];
extern const char *const tips_empty[TE_N];
extern const char tips_with_shift[], tips_close[], tips_both_off[];

/* ---- tips.c ---- */
int  tips_stands(const struct tips_key *k, int screen);
const char *tips_key_name(const char *key);              /* shift.c says KNOB and KNOB PUSH */
const char *tips_key_is(const char *key);                /* "=Search": the button that does it now. Any other key: itself. One thread; good for four calls */
void tips_word(char *o, size_t n, const char *what, int line);       /* "Zoom" on the sheet, "zoom" in the line */

/* ---- tips_draw.c ---- */
#define TL_H     18                      /* the line, on every screen */
#define TL_MOST  380                     /* so wide at most, where a waveform or a time is near */
#define TL_VJ    560                     /* over a picture of VJ View */
#define TL_TOP   460                     /* over the player's own list, at the top right */

#define TT_W     784                     /* the sheet. A multiple of 8, as every box (platform/display.c): else its right edge gets thicker */
#define TT_COL   3
#define TT_ROWS  11                      /* of both parts together, with everything switched on, deck 3 too */
#define TT_H     300                     /* so high at most: below it are the times */
#define TT_MOST  (TT_COL * TT_ROWS)
struct tips_cell { char key[24], what[28]; };      /* HOLD CUE/LOOP CALL > is 20 long */
struct tips_sheet { const char *name, *more, *close; int here, with; struct tips_cell c[TT_MOST]; };      /* here of them, then with */
int  tips_sheet_rows(int here, int with);
int  tips_sheet_h(const struct tips_sheet *t);
int  tips_sheet_cols(const struct tips_sheet *t, int w[TT_COL]);      /* how wide its columns are; returns the room that is left, less than 0 = words are cut */
void tips_sheet_draw(const ui_surface *s, int x0, int y0, const struct tips_sheet *t);
#endif
