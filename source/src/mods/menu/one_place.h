/* one_place.h -- ExtendRR: two mods want the same place on the screen: whose it is (menu.c: xrr_box, xrr_note). No player here.
 *
 * Each says its box or line again at every look. When the last word counted, two of them took the plane from each other with each picture: on
 * 25 December the strip of deck 3 and the groovebox's line, a hundred times in two seconds, and the whole screen flashed. So one of them waits.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef ONE_PLACE_H
#define ONE_PLACE_H
#include <string.h>
#include "../../platform/display.h"
#define PLACE_ALIVE 1500                          /* who has not said it again for that long has let go */

/* The same mod's: it may have several pictures, for each screen one. They have one memory, or the first word of the name */
static inline int place_same(const rrp_view *a, const rrp_view *b)
{
    if (a == b || (a->px && a->px == b->px)) return 1;
    if (!a->name || !b->name) return 0;
    size_t n = strcspn(a->name, " ,");
    return n == strcspn(b->name, " ,") && !strncmp(a->name, b->name, n);
}
/* Lines: a warning goes first, then what the DJ works with, then what is only told (radio, processor, live log) */
static inline int place_rank(const rrp_view *v)
{
    static const char *const WORK[] = { "deck 3", "groovebox", "automix", "FX", "practice" };
    if (!v->name) return 0;
    if (!strncmp(v->name, "warning", 7)) return 2;
    for (unsigned i = 0; i < sizeof WORK / sizeof *WORK; i++) if (!strncmp(v->name, WORK[i], strlen(WORK[i]))) return 1;
    return 0;
}
/* A line: the one there keeps the place until it goes, but for one that goes first. is: the one there, said ago ms ago */
static inline int place_line(const rrp_view *v, const rrp_view *is, long ago)
{
    return !is || ago >= PLACE_ALIVE || place_same(v, is) || place_rank(v) > place_rank(is);
}
/* A box: a new one takes the place, for a key has opened it. The one that was there waits for as long as it goes on asking (out, out_at) */
static inline int place_box(const rrp_view *v, const rrp_view *is, long ago, const rrp_view *volatile *out, volatile long *out_at, long now)
{
    if (!is || ago >= PLACE_ALIVE || place_same(v, is)) return 1;
    int waits = *out && place_same(v, *out) && now - *out_at < PLACE_ALIVE;
    if (!waits) *out = is;
    *out_at = now;
    return !waits;
}
#endif
