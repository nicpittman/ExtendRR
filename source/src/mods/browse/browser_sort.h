/* browser_sort.h -- ExtendRR: the orders and the filters of the MODS browser's song lists (browser_sort.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSER_SORT_H
#define BROWSER_SORT_H
#include "browse_int.h"

/* what a list can go by. BY_LIST: as the stick has it, a playlist's own order */
enum { BY_LIST, BY_TITLE, BY_ARTIST, BY_BPM, BY_KEY, BY_TIME, BY_RATING, BY_GENRE, BY_DATE, BY_ALBUM, BY_LABEL, BY_YEAR, BY_COLOR, BY_PLAYS, BY_N,
       COL_COMMENT = BY_N };                     /* only a column: no list goes by it */

/* the knob goes through these; what has a big and a small end stands here twice */
struct brw_step { uint8_t by, down; };
#define BRW_STEPS 20
extern const struct brw_step brw_step[BRW_STEPS];

/* song ti's value: a number that sorts, equal for what counts as the same; 0 = it has none */
uint32_t brw_value(const struct lib *l, uint32_t ti, int by);
unsigned brw_has(const struct lib *l, const uint32_t *t, uint32_t n);        /* bit BY_x: at least one of these songs has it */

/* did somebody put these songs in this order? Not if they stand by title, artist, date .. or were just added at the end. By BPM
 * does not count: that is how a set climbs */
int  brw_by_hand(const struct lib *l, const uint32_t *t, uint32_t n);

struct brw_only { uint8_t by, all; uint32_t lo, hi; };       /* by 0: no filter; all: from the whole stick */
int  brw_only_like(const struct lib *l, uint32_t ti, int by, struct brw_only *o);       /* by, lo, hi: like song ti; 0 = there is nothing to go by */

/* by v, smallest first; equal ones stay as they were. Ends in a; b: as much room */
struct brw_pick { uint32_t ti, at; };
struct brw_one { uint32_t v; struct brw_pick p; };
void brw_radix(struct brw_one *a, struct brw_one *b, uint32_t n);

/* The songs t[0..n) of l in the order asked for, and of those only what o lets through. Songs without a value
 * come last, up and down; equal ones stay as they were. With a filter equal ones go by key and BPM, and with o->all the
 * others of the stick follow after *cut. The result is malloced (m of them; at: the place in t, BRW_ELSEWHERE for the
 * others), NULL = no memory. */
#define BRW_ELSEWHERE 0xffffffffu
struct brw_pick *brw_pick(const struct lib *l, const uint32_t *t, uint32_t n, struct brw_step s, const struct brw_only *o, uint32_t *m, uint32_t *cut);

#endif
