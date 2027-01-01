/* dt_plan.h -- ExtendRR, deck test: the parts of a run, one after the other. Numbers in, numbers out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * QUICK, about 6 minutes: every number of decks through the cases of a real evening. All parts are run, also after a NO.
 *                2 decks    3 decks    4 decks
 *   DRAW         15 s       18 s       18 s       CDJ View STACKED, the player goes on drawing its own screen under it
 *   REST         15 s       18 s       18 s       the same, and the hidden screen rests
 *   VJ           (alone)    18 s       18 s       the heaviest picture of VJ View
 *   FX           (alone)    15 s       15 s       with the DJ: a Beat FX on, a Color FX turned up
 *   LIST         (alone)    15 to 70 s            with the DJ: the song list opened and scrolled, a song loaded and started
 * (alone): only if 3 or 4 decks did not pass there. Without it nobody could say whose fault it was.
 * LONG, 20 minutes: one number of decks that passed QUICK; the DJ plays as always.
 */
#ifndef XRR_DT_PLAN_H
#define XRR_DT_PLAN_H
#include "dt_rules.h"

enum dt_case { DT_DRAW, DT_REST, DT_VJ, DT_FX, DT_LIST, DT_CASES, DT_LONG = DT_CASES };
extern const char *const DT_CASE_NAME[DT_CASES + 1];         /* "CDJ VIEW, STOCK DRAWS" ..., for the log */
extern const char *const DT_CASE_SAY[DT_CASES + 1];          /* the same for the screen */
static inline int dt_guided(int c) { return c == DT_FX || c == DT_LIST; }

struct dt_part {
    uint8_t decks, what, done, tries;    /* decks: 2 .. 4; what: enum dt_case; done: it has an answer */
    int32_t v[DT_RULES];
    struct dt_answer a;
    char why[56];                        /* a.word OPEN: the condition that was not met, "" = a.rule says it */
};
#define DT_PARTS 20
struct dt_plan { struct dt_part p[DT_PARTS]; int n, at; };   /* at: the part that runs; n when all are done */

#define DT_SETTLE_MS 3000                /* a change of screen or of decks; an extra deck was ready after 1.2 s on the player */
int  dt_part_ms(const struct dt_part *p);
/* guided 0: without FX and LIST, nobody is at the player; rest 0: without REST, this build cannot do it */
void dt_quick(struct dt_plan *q, int guided, int rest);
void dt_long(struct dt_plan *q, int decks);
/* The part that ran has its answer (v; or why, then the word is NOT KNOWN). Goes on to the next, adds the parts with two decks alone that
 * are wanted now, and judges again what they are for. 1 = there is another part */
int  dt_next(struct dt_plan *q, const int32_t *v, const char *why);
#define DT_LOADS_MS 3000                 /* what the extra decks take to load, as measured on the player */
int32_t dt_left_ms(const struct dt_plan *q, int32_t in_part);          /* of the whole run */
const struct dt_part *dt_find(const struct dt_plan *q, int decks, int what);          /* the answer of that part, NULL = it has none (yet) */
/* what a number of decks gets: enum dt_word, and the part that decided */
int  dt_result(const struct dt_plan *q, int decks, const struct dt_part **by);
/* why, in words: the condition, or the rule and "with two decks alone too" */
void dt_why(char *out, unsigned cap, const struct dt_part *p);

#endif
