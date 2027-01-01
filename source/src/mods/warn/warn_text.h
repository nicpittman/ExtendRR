/* warn_text.h -- ExtendRR: the player's own messages in our words.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_WARN_TEXT_H
#define XRR_WARN_TEXT_H
#include <stdint.h>

/* ---- warn_text.c: the player's messages ---- */
enum { WT_LINE, WT_BOX, WT_DECK };       /* the bar along the top, the box in the middle, over a deck */
struct warn_text {
    uint8_t what; short number;
    uint8_t ours;                        /* THE column: 1 = told in our strip, 0 = the player's own picture comes to the front */
    uint8_t grade;                       /* XRR_WARN_ */
    uint8_t stays;                       /* shown for as long as it stands; 0 = for as long as warn.c gives it */
    const char *words;                   /* ours, in place of the player's own (platform/stocktext.h); NULL for a deck: those are CDJ View's (cdjfeed.c) */
    const char *plain;                   /* in plain words; %d = the deck, %o = the other one */
};
const struct warn_text *warn_text(int what, int number);         /* NULL = unknown to us */
const struct warn_text *warn_text_at(int i);                     /* for the tests: NULL = the end */
void warn_text_fill(char *o, unsigned n, const char *plain, int deck);      /* deck 1 or 2 */
int  warn_text_now(int what, int number);                        /* 1 = the DJ needs it at once: also over our song list */

#endif
