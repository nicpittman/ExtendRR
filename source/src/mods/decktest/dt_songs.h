/* dt_songs.h -- ExtendRR: songs from the stick's library for the extra decks of the deck test and of the deck demo.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DT_SONGS_H
#define XRR_DT_SONGS_H
#include <stdint.h>

struct dt_pick { int kind; uint32_t id, bpm_x100, secs; char title[96], artist[64], key[8], path[512], anlz[512]; };      /* kind: 2 USB1, 3 USB2; whole paths, anlz "" = none */
/* Up to `most` songs, the nearest to that tempo first (bpm_x100 0: any), none that a deck of the player has, 2 to 12 minutes long. Of each format
 * and each stick that is there at least one is among them, if there is room. Takes the library's lock for a moment. -> how many */
int  dt_songs(struct dt_pick *o, int most, uint32_t bpm_x100);
int  dt_is_flac(const char *path);
/* The one for this turn: other formats and other sticks take turns, so that all of them are played. n > 0 */
const struct dt_pick *dt_song_turn(const struct dt_pick *p, int n, int turn);
#endif
