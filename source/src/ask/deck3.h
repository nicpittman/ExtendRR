/* deck3.h -- ExtendRR: a test needs the engine that Deck 3 plays with.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The silent decks 3 and 4 of a test are the same engine as the real Deck 3 (src/mods/decks), so there is only one of them at a time. A song
 * that somebody may hear is never ended without a question: whoever is about to begin calls t3_gate() with every look until it says
 * T3_GO. While Deck 3 plays, that puts ONE question on the screen, the same in every test. A Deck 3 that stands still is taken without one.
 * After the test Deck 3 comes back by itself with its song, paused where it was (deckc/dc_back.c), and t3_says() has the line for the end.
 */
#ifndef XRR_TS_DECK3_H
#define XRR_TS_DECK3_H

enum { T3_FULL, T3_ALL, T3_ROOM, T3_DECKS, T3_DEMO, T3_SAVINGS, T3_CHIP, T3_N };      /* who: they may hold it at the same time, one inside the other */
enum { T3_WAIT, T3_GO, T3_NOT };         /* ask again with the next look; it is this test's now; the DJ said no, or it did not go off */
/* Poll thread. The test has no box of its own up while this says T3_WAIT */
int  t3_gate(int who);
/* Poll thread, with every look, after the gate: what this test still needs. T3_NONE also takes a question away that is still up */
enum { T3_NONE, T3_QUIET, T3_ENGINE };   /* nothing; Deck 3 may be on, but no song comes back yet, for something is measured; all of the engine */
void t3_keep(int who, int what);
int  t3_asks(void);                      /* the question is up: PUSH and BACK are its own. Any thread */
/* For the end of a test: what became of the song on Deck 3, "" = it had none. Any thread */
const char *t3_says(void);

/* deckc.c asks: enum T3_NONE .. T3_ENGINE, the most that any of them needs. Any thread */
int  xrr_tests_deck3(void) __attribute__((weak));
/* and answers (deckc.h). Weak: a build without Deck 3 has none of it */
int  xrr_deckc_plays(void) __attribute__((weak));
int  xrr_deckc_there(void) __attribute__((weak));
int  xrr_deckc_kept(void) __attribute__((weak));

#endif
