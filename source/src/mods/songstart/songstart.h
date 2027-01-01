/* songstart.h -- ExtendRR: where a song stands after LOAD: at its first beat or bar, not at its first sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef SONGSTART_H
#define SONGSTART_H
#include <stdint.h>
#include "../../ask/beatgrid.h"

enum { SS_STOCK, SS_BEAT, SS_BAR };
int xrr_songstart(void);                         /* the setting song_start, for Deck 3 too; SS_STOCK also with all mods off */

/* The first beat (SS_BAR: beat 1 of a bar) at or after the first sound. sound, len: frames of the song. -> its frame, or -1 = the first sound it is:
 * no beats, or the next one is too far on, or behind the end. A beat up to SS_EARLY before the sound is that sound's beat */
#define SS_EARLY    2205                         /* 50 ms: a line of the grid, a kick and the place AUTO CUE gives lie so far apart at most */
#define SS_FAR_BEAT 88200                        /* 2 s: longer is no beat of the grid any more, the grid begins late */
#define SS_FAR_BAR  176400                       /* 4 s: a bar at 60 BPM */
int32_t ss_pick(const struct bm_grid *g, int32_t sound, int32_t len, int how);
#endif
