/* cdjfeed.h -- ExtendRR: CDJ View, what it shows read from the player. CDJ View's thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CDJFEED_H
#define CDJFEED_H
#include "cdjview_draw.h"
#include "../../ask/rows.h"          /* cdjv_feed_says */

const char *cdjv_feed_check(void);                        /* NULL = the player's code is the code we know; else what is not */
const char *cdjv_feed_text(int msg);                      /* those words, NULL = none */
int cdjv_feed_knows(int msg);                             /* has words for the player's text over a deck (0 = no text: yes) */
void cdjv_feed(struct cdjv_state *s, long now);           /* everything but the layout; the pointers in s hold until the end (cdjv_feed_done). s->extra, on the way in: with CDJV_X_CLASSIC no waveform is read. The FLAC fact is gathered regardless of the display switch, which the caller applies afterwards */
/* cdjfeed_more.c, for cdjfeed.c: memory cues behind those that are in cue (hot cues first), names for the hot cues; the rest of the state */
enum { CDJV_MEMS = 10 };
void cdjv_more_cues(int d, struct cdjv_deck *k, struct cdjv_cue *cue, long now);
void cdjv_more(struct cdjv_state *s, long now);
void cdjv_places(void *engine, struct cdjv_state *s);     /* where both decks are, at one moment */
uint32_t cdjv_us(void);                                   /* cdjv_state.pos_us: that moment. Microseconds, starting anew every 71 minutes */
void cdjv_feed_done(void);                                /* after every cdjv_feed() */
/* The sign of the song's stick, under its title. alone: the stick has gone and the deck plays from what is here; left: seconds until it loops, -1 = to the
 * song's end, -2 = nobody knows; loops: it does now; sign: xrr_keep_sign (../keep/keep.h), whose small disk stands before these words. While it is 0
 * the words say no more than which stick it is. -> 1 = o has something, 0 = o is empty */
struct cdjv_stick { int kind, alone, loops, left, sign; };
int cdjv_stick_sign(char *o, size_t n, const struct cdjv_stick *s);
struct cdjv_beat;
uint32_t cdjv_feed_grid(int d, struct cdjv_beat **to, uint32_t *room);      /* the deck's grid as the player has it now, copied into *to (grown with realloc, for the caller to free) -> how many beats, 0 = none. After cdjv_feed_check(); any one thread */
void cdjv_feed_forget(void);                              /* frees what it kept */

#endif
