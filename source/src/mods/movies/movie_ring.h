/* movie_ring.h -- ExtendRR: the next seconds of a film, read ahead from the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A few places in memory, each for one piece (movie_file.h): the one that plays and those behind it, 3 to 8 of them, 6 MB at the most.
 * A clip is one piece: one place as large as its file, up to 24 MB, only if the player has that much left. It plays once all of it is there.
 * One thread fills them (ring_step, 64 KB at a time, so it can wait between two of them); the sound thread and the view's thread take a
 * piece, use it and give it back. No lock: who takes one counts itself in and looks again whether it is still that piece; who fills one
 * first takes its number away and then waits until nobody is in it. So the sound thread never waits.
 *
 * A hand on the film (movie_hand.h) turns it faster than a stick can bring whole pieces: 64 KB take about 13 ms, a piece of 0.4 MB takes 90. So
 * what is under the hand is always read first, a piece that is no longer under it is left half read, and the first picture of a piece can
 * be shown as soon as its first 64 KB are here (ring_take_first). Pieces on both sides of the hand are kept, for it turns back as well.
 *
 * What is read goes out of the system's cache again: a film of 1 GB must not push out what the player needs.
 */
#ifndef XRR_MOVIE_RING_H
#define XRR_MOVIE_RING_H
#include "movie_file.h"

#define RING_PLACES 8
#define RING_LEAST  3
#define RING_BYTES  (6u << 20)
#define RING_READ   65536u
enum { RING_REST, RING_READS, RING_GONE };                   /* nothing to read; it read some; the stick does not answer */

struct ring_place { int piece, users, bad; uint8_t *p; struct clip_file f;      /* piece: -1 = none; bad: it is there, and broken */
                    int begun; struct clip_file one; };                          /* the piece whose first picture is there, -1 = none; that picture */
struct movie_ring {
    struct movie_file f;
    struct ring_place place[RING_PLACES]; int places;
    int fd; uint8_t *mem, *list; size_t bytes;
    int fills; uint32_t piece, got;        /* the reader's own: the place that is being filled (-1 none), with what, how much of it */
    uint32_t read_ms, worst_ms, pieces, broken, tries; long since;      /* for the log. worst_ms: of a piece; tries: reads that failed, in a row */
    uint32_t sum;                          /* bytes read so far. By __atomic_: who waits for a clip sees that it comes */
    uint32_t firsts, first_ms, first_most; /* for the log: first pictures that came under a hand, and how long each took */
};
/* NULL = good; else in words why not. left_mb: what the player has left, -1 = not known. The reader's thread: it reads the head and the list */
const char *ring_open(struct movie_ring *r, const char *path, int left_mb, int keep_mb);
void ring_close(struct movie_ring *r);                       /* nobody may be in it any more */
/* The film is at piece `now`: read a little of what is missing from there on; hand: on both sides of it, the piece itself first */
int  ring_step(struct movie_ring *r, uint32_t now, int hand);
struct ring_place *ring_take(struct movie_ring *r, uint32_t piece);      /* NULL = not there (yet), and then no ring_give */
struct ring_place *ring_take_first(struct movie_ring *r, uint32_t piece);      /* the same for its first picture alone: that is s->one */
void ring_give(struct ring_place *s);
int  ring_has(struct movie_ring *r, uint32_t piece);         /* it was there a moment ago */
#endif
