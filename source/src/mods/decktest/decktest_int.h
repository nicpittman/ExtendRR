/* decktest_int.h -- ExtendRR, deck test: what its two halves share. decktest.c runs the parts, dt_after.c the steps after them:
 * the controls, the result with its choices, HEAR DECK 3, the log to the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECKTEST_INT_H
#define XRR_DECKTEST_INT_H
#include "../../core/xrr.h"
#include "../decks/xd_look.h"
#include "decktest_box.h"
#include "dt_log.h"

enum dt_stage { DS_IDLE, DS_ASK, DS_WAIT, DS_LOAD, DS_PLAY, DS_CONTROLS, DS_DONE, DS_HEAR };
struct dt_sum { int32_t v[DT_RULES], idle[2]; };             /* the worst of all parts with so many decks; idle: the least in all of a part */
struct dt_test {
    int stage, is_long, decks;                               /* is_long: this many decks for 20 minutes */
    long since;                                              /* of this stage */
    struct dt_plan plan;
    struct dt_sum sum[3];                                    /* 2, 3, 4 decks */
    int32_t idle0[2]; int have0;                             /* two decks alone, processor 1: the stock screen draws, it rests; bits */
    int passed[2];                                           /* 3, 4 decks: the word of QUICK in this session */
    int leads;                                               /* Full check runs it: nobody answers, and it keeps the log itself */
};
extern struct dt_test dt_t;
extern struct dt_show dt_s;
extern int dt_scale;                                         /* bench: thousandths of the real times */
static inline long dt_ms(long ms) { return ms * dt_scale / 1000; }
enum { DT_KEY_PUSH = 1, DT_KEY_BACK = 2 };
int  dt_key(void);                       /* PUSH or BACK since the last call; else 0 */
int  dt_knob(void);                      /* clicks since the last call, with their sign */
void dt_up(int keys);                    /* shows dt_s. keys: bits, 1 PUSH and 2 BACK are ours while it is up, 4 the knob too */
void dt_away(void);
void dt_start_long(int decks, long now);
void dt_ended(const char *how);          /* the log's one line: how it ended, and how far it was */

/* dt_steps.c: the parts for the DJ's hands. 1 = all done; *why = it was not done, and the part is left out */
struct dt_did { int turned, loads, on; };                    /* clicks in a list, songs loaded, the deck that got the last one */
void dt_steps_begin(long now);
int  dt_steps_list(long now, long played, const struct dt_did *g, const struct dt_side s[2], const char **why);
int  dt_steps_fx(long now, int fx, long left_ms, const char **why);
void dt_steps_strip(const char *head);

/* dt_after.c */
void dt_after(long now);                 /* the parts are over, the engine is out */
void dt_after_poll(long now);            /* DS_CONTROLS, DS_DONE, DS_HEAR */
void dt_after_stop(const char *why);     /* whatever of it runs: over */
void dt_save(void);                      /* the log to the stick, unless Full check does it */
void dt_saving(long now);                /* every poll: it goes on when the result was closed */
#endif
