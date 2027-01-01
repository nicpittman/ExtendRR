/* decktest_box.h -- ExtendRR: what the deck test shows: the question, what the decks still need, a line or a box while it runs, what the
 * DJ is to do, the controls one after the other, and the result on one screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECKTEST_BOX_H
#define XRR_DECKTEST_BOX_H
#include "dt_plan.h"
#include "dt_player.h"
#include <stdio.h>

enum { DT_ASK, DT_RUN, DT_RESULT, DT_GUIDE, DT_HEAR };
#define DT_TODO 3
#define DT_NUMS 7
#define DT_LINES 6
struct dt_show {
    int32_t state, decks;                                    /* decks: 3 or 4, of the part that runs */
    int32_t real[2];                                         /* ASK: DT_READY .. (dt_player.h) */
    int32_t left_s, waits; char text[80];                    /* RUN: what it is; s to go, with what the songs still need. waits = 1: so long it waits for this move */
    char head[48], count[16]; int32_t good;                  /* GUIDE: the one thing to do, large; how much of it, "9 of 15"; good = 1: it is done. text: how */
    int32_t step, steps, ticks, thin;                        /* GUIDE: which step of how many, 0 = no steps; bits of those that are done; thin = 1: a list is up, only a line */
    char note[72];                                           /* RUN, GUIDE: why the last part was left out, for a moment */
    char need[72], push[24];                                 /* ASK, GUIDE: what PUSH does for the songs, or why it cannot (tests/songs.h); "" = nothing */
    struct { int32_t word; char numbers[64], why[96]; } extra[2];                    /* RESULT: 3 decks, 4 decks (dt_rules.h, enum dt_word) */
    int32_t big, is_long, part, parts;                       /* RUN: the box with the numbers instead of the line */
    char side[2][56];                                        /* what decks 1 and 2 still need */
    char todo[DT_TODO][64], push3[32];                       /* HEAR: what it is, what goes with it; what PUSH does. GUIDE: todo[0] = how the last move went */
    char num_name[DT_NUMS][40], num[DT_NUMS][3][16]; int32_t num_word[DT_NUMS][3];   /* RUN: num[][0], now; RESULT: with 2, 3, 4 decks */
    int32_t cell[DT_CASES][3];                               /* RESULT: enum dt_word of every part, or DT_LEFT; -1 = it was not planned */
    char line[DT_LINES][96], deck3[48];                      /* RESULT: the controls, what REST gains, where the log is; what became of the song on Deck 3 */
    char choice[4][32]; int32_t choices, at;                 /* RESULT: what PUSH does */
};
#define DT_LEFT 5                                             /* a cell: that part was left out, a condition was not met. (DT_OPEN: it ran, but its answer is not known) */
/* What passed is said to have passed: "yes", "only just", "no", "4 of 5 parts passed". x: 0 = 3 decks, 1 = 4 decks. Returns how many passed;
 * left: the part without an answer, -1 = none, -2 = more than one */
static inline int dt_fair(const struct dt_show *d, int x, char *o, unsigned cap, int *left)
{
    static const char *const SAY[] = { "not tested", "yes", "only just", "no", "not tested" };
    int of = 0, passed = 0, w = d->extra[x].word; *left = -1;
    for (int c = 0; c < DT_CASES; c++) {
        int k = d->cell[c][x + 1];
        if (k <= 0) continue;
        of++; passed += k == DT_YES || k == DT_JUST;
        if (k == DT_OPEN || k == DT_LEFT) *left = *left == -1 ? c : -2;
    }
    if (w == DT_OPEN && passed) snprintf(o, cap, "%d of %d parts passed", passed, of); else snprintf(o, cap, "%s", SAY[w >= 0 && w <= DT_OPEN ? w : 0]);
    return passed;
}
/* and which part it was, for ", effects not tested" */
static inline const char *dt_left_say(int left) { static const char *const PART[DT_CASES] = { "CDJ View", "paused stock screen", "VJ View", "effects", "song list" }; return left >= 0 ? PART[left] : "the rest"; }
/* Says what is shown, NULL = away. Call it at least once a second. 1 = it is up */
int dt_show(const struct dt_show *s);

#endif
