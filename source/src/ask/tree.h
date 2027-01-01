/* tree.h -- ExtendRR: the menu as the DJ sees it: which row stands where, in what order, under which name.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * settings.c's table says what a row IS; its group and label there are for the code: logs, tests, the guide's {Group/Label}, the
 * buttons, profiles. tree_order.h says where it STANDS and what is written there. A new row needs no line in tree_order.h: it stands
 * at the end of the page that its group belongs to (REST), and host_tree_test names it.
 * The page numbers below come after those of look.h, so a page added there moves them and nothing else.
 */
#ifndef XRR_TREE_H
#define XRR_TREE_H
#include <stdint.h>
#include "look.h"

enum { PG_SONGS = PG_N, PG_PADS, PG_FUN, PG_SAFE, PG_HELP, PG_SCREENS, PG_SPEED, PG_START, PG_RESCUE, PG_LOADING, PG_XDECKS, PG_FXPAGE, PG_THIS, PG_OFF, PG_COLS, PG_WAVES, PG_ALL };

int  set_rows(int page, uint16_t *out, int max);  /* the rows that are on that page now, in order */
const char *set_name(int i);                     /* what is written on row i; the menu's thread, or whoever may ask settings.h */
int  tree_all(int page, uint16_t *out, int max);  /* every row that has its place there, also those that are not shown now. Any thread */
int  tree_on(int i, int page);                   /* row i has a place on that page. Any thread */
int  tree_home(int i);                           /* the page it belongs to; one it stands on ALSO only if it has no other; -1 = none */
int  tree_page(int page);                        /* the page that has the rows of a page that is no more; else the same */
int  tree_up(int page);                          /* the page with its door */
int  tree_up_always(int page);                   /* ... with the door that is there on every screen: for a way in a text */
int  tree_above(int page, int i);                /* row i, or the nearest shown one above it; -1 = none */
const char *tree_title(int page);                /* its name in the title, without "locked" */
int  tree_ways(int k, char *out, size_t n);      /* bench: line k of "group|label|door|door": the doors to row k from the first page; 0 = no more */

/* The lines of a page as they are drawn: rows, and the sub-headings between them. */
typedef struct { const char *head; uint16_t item; } tree_line;      /* head NULL: the row `item` */
#define TREE_LINES 80
int  tree_lines(const menu_now *m, tree_line *out, int *at);       /* how many; *at: the line the cursor is on */

#endif
