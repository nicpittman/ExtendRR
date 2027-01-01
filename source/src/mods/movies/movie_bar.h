/* movie_bar.h -- ExtendRR: the bar along the bottom of a film: the time, where in the film it is, and which keys work it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_MOVIE_BAR_H
#define XRR_MOVIE_BAR_H
#include <stddef.h>
#include <stdint.h>

#define MB_H 84                            /* its rows, at the bottom of 800 x 480 */
enum { MB_LOADS, MB_PLAYS, MB_STANDS, MB_FORWARD, MB_BACK };      /* it is being read; plays; PAUSE; a hand takes it on, or back */
struct movie_bar {
    uint32_t at, whole, cue;               /* frames of the film (movie_file.h); whole 0 = not known yet */
    int state, light;                      /* light 0 .. 256: how much of the bar; 0 = nothing is drawn */
    uint8_t song[2];                       /* side 1, 2 has a song: PLAY, CUE and the wheel there are the song's, and the film's with SHIFT */
    uint8_t stands, set;                   /* PAUSE, also while a hand moves it; the cue point was set a moment ago */
};
void movie_bar_draw(uint16_t *px, const struct movie_bar *b);
/* its last line, for the tests too: whose the decks' controls are, and the keys around the knob. n: room in each */
void movie_bar_words(const struct movie_bar *b, char *decks, char *keys, size_t n);
void movie_clock(char *o, size_t n, uint32_t seconds, int hours);      /* hours: 0:12:34 also below an hour */
#endif
