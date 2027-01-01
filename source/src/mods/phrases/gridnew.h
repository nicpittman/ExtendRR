/* gridnew.h -- ExtendRR: a beat grid for a song that has none, from the kicks in its waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How it decides stands in gridnew.c. No player, no file, no thread; 400 KB while it works. What it finds may be shown. Nothing may follow it: no SYNC,
 * quantise, loop or Automix, until it has been measured on real music.
 */
#ifndef XRR_GRIDNEW_H
#define XRR_GRIDNEW_H
#include <stdint.h>

#define GN_VERSION 2                     /* of the method: a grid that an older one made is made again */
#define GN_LOW     100                   /* BPM: a song's tempo is kept as 100.00 to 199.99, whatever the setting is */
enum { GN_NONE,                          /* too few hits, they do not agree, or the tempo changes: no grid */
       GN_MAYBE,                         /* a tempo, and the best place for its lines. To look at */
       GN_SURE };                        /* never wrong among our made-up songs. On real music: not known yet */
struct grid_new {
    int sure;                            /* GN_. With NONE nothing else is set but next */
    double first, beat;                  /* ms: a beat, the first with a hit (number 0), and from beat to beat */
    double next;                         /* the best other tempo as ms of a beat, 0 = none: for the log and for later */
    int one, of;                         /* beat number `one` is the 1 of a bar, and every of-th (4 or 8) after it. of 0 = not known */
    int strong;                          /* the louder kicks are on the beats with an even (0) or odd (1) number; -1 = no difference */
};
int grid_new(const uint8_t *bands, uint32_t count, struct grid_new *o);        /* low, mid, high for each of count entries, 150 a second. -1 = no memory */

/* The same grid for a range from low up to twice low BPM (low is in it, twice low is not): each tempo has one place there. Nothing is measured again.
 * Twice as fast: a new beat half way between two. Half as fast: every other beat stays, those with the 1 if it is known, else those with the louder
 * kicks, else the first one that was heard and every other after it. one: the 1 is beat number one and every 4th after it, -1 = not known */
struct grid_fold { double first, beat; int one; };
void grid_fold(const struct grid_new *g, int low, struct grid_fold *o);
#endif
