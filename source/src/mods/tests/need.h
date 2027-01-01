/* need.h -- ExtendRR: what each test needs of decks 1 and 2, moment by moment, and the words for it. The one place where they are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rule, the same in every test:
 *   the test does itself what it can, after a PUSH whose words say so: stop, load, start, MASTER TEMPO, the tempo
 *   the DJ is asked only for the rest, one thing at a time, and it is always the thing to do now: that is the big line
 *   the line under it says how the decks are. It never asks for anything
 *   if there is nothing to do, the big line says so: "Hands off."
 * nd_say() is this table: how the decks are, against what the test needs. Plain C that reads nothing: songs.c gives it what it found, and
 * tests/host_needs_test.c walks through every test, every state of both decks and every answer of the DJ.
 */
#ifndef XRR_TS_NEED_H
#define XRR_TS_NEED_H
#include <stdint.h>
#include "songs.h"

#define ND_HANDS "Hands off. The test does everything."

/* ---- one moment ---- */
enum { ND_UNKNOWN, ND_PLAYS, ND_LOADS, ND_EMPTY, ND_OVER, ND_STANDS, ND_STATES };       /* a deck: over = its song has ended; stands = stopped, with a song */
enum { ND_FINE, ND_SHORT, ND_NO_MASTER, ND_NO_TEMPO, ND_WRONGS };                      /* what is wrong with one that plays */
enum { ND_NOTHING, ND_LOADING, ND_STARTING, ND_STOPPING, ND_SOON, ND_FAILED, ND_WORKS };        /* what the test does to it this moment; soon: it will, by itself; failed: it tried */
enum { ND_CAN_START = 1, ND_CAN_LOAD = 2, ND_CAN_STOP = 4, ND_CAN_MASTER = 8, ND_CAN_TEMPO = 16, ND_CAN_ALL = 31 };        /* what a PUSH can do to it */
enum { ND_NOBODY, ND_AUTOMIX, ND_GAME, ND_PRACTICE, ND_GROOVE, ND_DECK3, ND_WHOS };    /* who else works the decks. DECK3: it plays on, so the test loads and starts nothing */
enum { ND_WHY_NOT_READ, ND_WHY_NO_PLAY, ND_WHY_NO_STICK, ND_WHY_NO_SONGS, ND_WHYS };   /* why nothing can be loaded: the list is not read yet; PLAY cannot be pressed; no stick; no rekordbox songs on it */
struct nd_deck { int8_t is, wrong, does, can; };
struct nd_in { int32_t wants; struct nd_deck d[2]; int8_t who, why; };                  /* wants: SO_ */
int nd_say(struct so_say *o, const struct nd_in *in);           /* 0 = nothing is missing, else the words */

/* ---- the tests ---- */
struct nd_part { uint8_t wants; const char *what; };            /* wants: SO_, 0 = the decks do not matter */
struct nd_test { const char *card; int8_t page; struct nd_part part[4]; };             /* card: what the Tests page says about the decks before the PUSH; page: 1 = that PUSH counts for the songs, 0 = the test asks once more; part: one after the other, what = NULL ends them */
const struct nd_test *nd_test(int test);                        /* TS_, TS_ALL; never NULL */
#endif
