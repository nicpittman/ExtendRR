/* headroom_box.h -- ExtendRR: the headroom test's box on the screen (headroom_box.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Poll thread only. Without the drawing in the source, or with menu = off, there is no box: the test
 * then starts without asking and has the small readout alone.
 */
#ifndef HR_BOX_H
#define HR_BOX_H
#include <stdint.h>

enum { HR_ASK, HR_RUN, HR_RESULT };
struct hr_box {                       /* compared as bytes: clear it first */
    int32_t state, minutes, at, of, done_s, all_s, left_s;      /* RUN: test at of of; seconds done, of all; so many to go, with what the songs still need */
    int32_t small;                    /* RUN: one line at the top instead of the box */
    int32_t cpu, idle[2];             /* RUN: % free in the last second, RESULT: the least; cpu 0 = no reading */
    int32_t mb;
    int32_t drops;                    /* RESULT: so many times the sound broke off: then it is not a good one */
    char what[24], tight[2][24];      /* RUN: the screen that is measured. RESULT: the screen that left the least */
    int32_t play[2];                  /* ASK, RUN: the decks that play now: 1, 0, -1 = not known */
    int32_t stopped;                  /* RESULT: it was stopped halfway; 2 = because nobody brought two songs */
    int32_t loud;                             /* something begins to sound with that PUSH */
    char head[48], line[72], push[24];        /* ASK, RUN: what the two songs need, and what PUSH does about it (tests/songs.h); "" = nothing */
    char saved[48], deck3[48];        /* RESULT: SAVED TO USB, or why not; what became of the song on Deck 3 (ask/deck3.h) */
};
int  hr_box(const struct hr_box *b);  /* every poll: 1 = the box is there (or waits for the menu to close). NULL = away */
#endif
