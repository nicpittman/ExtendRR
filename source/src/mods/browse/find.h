/* find.h -- ExtendRR: the search of the song list, letters in and songs out (find.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSER_FIND_H
#define BROWSER_FIND_H
#include "browse_int.h"

#define FIND_MOST 24                     /* letters in one search */
#define FIND_KEEP 1000                   /* songs on its list, the best ones: whoever has more types one letter more */
#define FIND_SYMS 37                     /* A .. Z, 0 .. 9, and the space between two words */
char brw_find_char(int sym);             /* 0 .. 36 as a letter */

struct brw_find {
    uint32_t n, found;                   /* songs on the list, and how many there are */
    const uint32_t *ti;                  /* the list, places in l->t */
    uint64_t can;                        /* bit sym: there are songs left if this letter follows */
    int likely;                          /* the letter most of them have next, -1 = none can follow */
};
/* The songs of l that have every word of q somewhere in title, artist, album, label, comment or, where that says more than the
 * title, file name. q: brw_find_char's letters. An empty one finds nothing, but says what a search can begin with. Best first: a
 * title that begins with it, an artist, a later word, then inside a word; among equals by title. Valid until the next call. Menu
 * thread, under g_lib_mx. -1 = no memory */
int brw_find(const struct lib *l, unsigned gen, const char *q, struct brw_find *o);
/* The same, but only in the songs in[0..n), of either stick: o->ti are places in there, and equal ones stay in its order. nr: another
 * list has another number, never 0 */
struct brw_in { uint8_t kind; uint32_t id; };
int brw_find_in(const struct brw_in *in, uint32_t n, unsigned nr, unsigned gen, const char *q, struct brw_find *o);
void brw_find_drop(void);                /* gives its memory back */

#endif
