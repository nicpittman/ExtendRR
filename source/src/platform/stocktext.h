/* stocktext.h -- ExtendRR platform: the player's own words for its messages, and the blues of its waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * None of them is in these files. They are read once, at start, from the player that runs (addresses and checksums: STX_LIST and
 * WV_BLUE_TABLES in rr108.h), and stand ready from then on: asking for one reads nothing and waits for nobody. What is not as expected
 * there, or is no player at all (Studio), is ours instead, one by one: words and blues of our own.
 */
#ifndef RRP_STOCKTEXT_H
#define RRP_STOCKTEXT_H
#include <stdint.h>

enum { STX_LINE, STX_BOX, STX_DECK };              /* the bar along the top, the box in the middle, over a deck: as WT_ in warn_int.h */
const char *rrp_stock_words(int what, int number); /* NULL = not read, or no text of ours to read: take your own words. Any thread */

enum { STX_BLUE_LANE, STX_BLUE_OUTER, STX_BLUE_INNER };      /* the scrolling waveform; the whole song: its outer part, its inner one */
extern uint16_t rrp_stock_blue[3][8];              /* the lighter the more highs, RGB565. Ours until the player's are read */

void rrp_stocktext_read(void);                     /* once, before the modules start (stocktext_read.c) */

/* ---- between the two files ---- */
#define STX_CHARS 128                              /* no text is longer */
struct stx { uint8_t what, how; uint16_t number, chars; unsigned at, sum; };
extern const struct stx stx_list[]; extern const int stx_n;
extern char stx_pool[]; extern const unsigned stx_room;
extern uint16_t stx_where[];                       /* in stx_pool; 0 = not read */
#endif
