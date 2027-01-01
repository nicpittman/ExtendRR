/* theme.h -- ExtendRR: how everything we draw on the screen looks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Colours, spacing and states for every view on our plane. Nothing in here is about one
 * view; a view keeps its own layout numbers and takes its looks from here. Read at arm's
 * length in a dark booth on a panel with few real colours, so: black ground, white text,
 * and each colour has one job. A colour never says something alone; the shape does too:
 *
 *   selected      a solid light bar, black text
 *   editing       an amber outline round the row, the value black on solid amber between arrows
 *   on            its word on a solid block (in a list without words: a solid square)
 *   off           its word in an outline (a hollow square)
 *   stock         the plain word, grey: the player's own
 *   not available dimmed (a short dash); selected: a thin grey outline, no bar
 *   refused       a cross
 */
#ifndef XRR_UI_THEME_H
#define XRR_UI_THEME_H
#include <stdint.h>
#include "deckcolor.h"

#define UI_RGB(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))

/* ------------------------------- colours --------------------------------- */
#define UI_BLACK   UI_RGB(0, 0, 0)            /* the ground, and text on a solid bar */
#define UI_WHITE   UI_RGB(255, 255, 255)      /* what you read */
#define UI_GREY    UI_RGB(176, 184, 192)      /* what goes with it: hints, headings, units */
#define UI_DIM     UI_RGB(116, 124, 136)      /* not available */
#define UI_LINE    UI_RGB(44, 48, 56)         /* lines between rows */
#define UI_USED_STOCK UI_RGB(110, 120, 132)   /* in a bar of what is in use: the stock player ... */
#define UI_USED_OURS  UI_WHITE                  /* ... and ExtendRR. The same on every page */
#define UI_SELECT  UI_RGB(232, 236, 240)      /* the bar under the cursor */
#define UI_AMBER   UI_RGB(255, 190, 0)        /* you are changing this */
#define UI_GREEN   UI_RGB(72, 236, 112)       /* it sounds or runs now, done. Not for what is only chosen: that is light */
#define UI_RED     UI_RGB(255, 84, 72)        /* refused, failed */
#define UI_CYAN    UI_RGB(143, 164, 200)      /* ExtendRR itself: the frame and the title line. Steel now, cyan up to test10: as neutral as the stock screen */
#define UI_STEMS   UI_RGB(63, 208, 176)       /* stems */
#define UI_BAR     UI_RGB(32, 58, 134)        /* the ground of a title bar: the stock screen's navy */
#define UI_DECK1   xrr_deck_color(0)          /* deckcolor.h; the same as in the views. No constants: the setting changes them */
#define UI_DECK2   xrr_deck_color(1)

/* ------------------------------- spacing --------------------------------- */
#define UI_FRAME   2                          /* outline of a plane */
#define UI_PAD     12                         /* plane edge to text */
#define UI_GAP     8                          /* between things in a row */
#define UI_LAMP    12                         /* the state square */
#define UI_OUTLINE 3                          /* outline of a row being edited */
#define UI_SCROLL  3                          /* width of a scroll bar */

/* -------------------------------- states --------------------------------- */
typedef enum { UI_PLAIN, UI_ON, UI_OFF, UI_STOCK, UI_NA, UI_REFUSED, UI_RUNS } ui_state;   /* of a setting. ON: chosen, light; RUNS: it does something at this moment, green */
typedef enum { UI_IDLE, UI_SELECTED, UI_EDITING } ui_cursor;            /* of a row */

#endif
