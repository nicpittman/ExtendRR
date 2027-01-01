/* best.h -- ExtendRR: BEST MATCHES, the songs of a stick that go best with one song. Pure code: it knows no player,
 * no stick, no thread and no clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Key and tempo are judged by mixes.h and come first. Beside them the best thing that two songs have in common counts,
 * never the sum. A shared playlist is one only if all of it is of one kind; in a DJ's set just the songs next to each
 * other were put together on purpose. All numbers are in the table at the top of best.c.
 */
#ifndef XRR_BEST_H
#define XRR_BEST_H
#include "../radio/radio_pick.h"
#include "mixes.h"

/* what a playlist says about its songs. If in doubt it is a set */
enum { LIST_NOTHING, LIST_SET, LIST_VIBE };
int best_kind(const pick_lib *l, const pick_list *p);        /* once every song has the genre of its own tag */

/* mix_fit.same */
enum { BEST_NOTHING, BEST_GENRE, BEST_ARTIST, BEST_SET, BEST_LIST };

typedef struct {                         /* the song they have to go with */
    uint32_t id;                         /* its number on this stick, 0 = it is not from there */
    uint32_t what;                       /* pick_what(), 0 = not known: finds it here too */
    char genre[PICK_NAME];               /* pick_genre() of its tag, "" = none; filled in if its playlists tell */
} best_song;

/* The best `cap` songs of l, best first; returns how many. at: their places in l->song[]. The song itself is not among
 * them, nor another copy of it. Songs with pick_song.used come after all others. Uses l->place. */
int best_rank(pick_lib *l, best_song *about, const mix_ask *ask, mix_fit *out, int cap);

/* What each song has in common with song me by the playlists alone: l->place, points << 8 | BEST_. Cleared by the caller. ../galaxy asks this too */
void best_ties(pick_lib *l, uint32_t me);

#endif
