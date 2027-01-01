/* songs.h -- ExtendRR: a test on the player looks after its songs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A test that needs two songs that play says so with every look (so_hold) and asks before each of its steps (so_need). What is in between
 * is done here:
 *   it plays, but would end during the step    it jumps back in itself, by whole phrases of 32 beats, between two steps
 *   the deck is empty, or its song is over     PUSH: it gets one from the stick, and starts. Once somebody pushed, also by itself
 *   somebody stopped it                        it stays stopped. PUSH: it plays on
 *   it plays, and the test needs it stopped    PUSH: it is stopped. If that PUSH also said that songs start later, they do, by themselves
 * Nothing starts to sound, and nothing is stopped, without a PUSH in this test whose words say so (need.h). A deck that plays is never loaded, but when its
 * song is too short and PUSH says so.
 * When no test holds the songs any more, Master Tempo and the tempo are as they were; the decks go on as they are.
 */
#ifndef XRR_TS_SONGS_H
#define XRR_TS_SONGS_H
#include <stdint.h>

enum { SO_FULL, SO_ALL, SO_ROOM, SO_DECKS, SO_PROFILE, SO_GFX, SO_SAVINGS, SO_INJECT, SO_N };   /* who: they may hold at the same time, one inside the other */
/* wants: two songs that play; Master Tempo on; the tempo changed by 6 %; decks 3 and 4 are this test's own; both decks stopped (with SO_TWO it does not count);
 * and later two songs, which the same PUSH allows; and then they are loaded anew, for a test that has to see a load */
enum { SO_TWO = 1, SO_MASTER = 2, SO_TEMPO = 4, SO_EXTRA = 8, SO_STILL = 16, SO_LATER = 32, SO_ANEW = 64 };
#define SO_NOBODY_MS 300000                      /* so long a test waits for songs, then nobody is there */

/* Poll thread, with every look, also when the test is off: wants = 0. It does the work too */
void so_hold(int who, int wants);
/* Any thread, between two steps: 1 = both play and have so long to go, and nothing is being done to a deck; 0 = not yet, ask again (at
 * least once a second, else nothing is repaired); -1 = this player does not say what its decks do */
int  so_need(int32_t ms);
void so_least(int32_t ms);                       /* a question: so long the first step takes. Nothing is done for it */
int  so_keeps(int deck, int32_t ms);             /* 1 = it plays, and can be kept going for so long. Changes nothing */
int  so_left_s(int wants);                       /* so many seconds until both play and are set, for a test's clock: a load counts 5, 0 = they are ready. Any thread */
/* PUSH came (poll thread): it loads, starts and sets what is missing. 1 = it was for the songs; 0 = they need nothing, or nothing can be done */
int  so_push(void);
int  so_still(void);                             /* how many decks play, for a test that needs none: one that cannot be read this moment counts as one that plays. Any thread */
/* To compare two steps at the same place of the same songs: SO_NOTE keeps where both decks are, SO_BACK jumps back there, both decks at the same
 * moment. Any thread, asked again until it is not 0: 1 = done; -1 = not possible (another song, SLIP, one that does not play, another part has the decks) */
enum { SO_NOTE = 1, SO_BACK };
int  so_place(int what);
void so_page(void);                              /* the Tests page has said it, and PUSH there counts for the test that begins now. Any thread */

/* What the songs need, for a box. wants: as above. 0 = nothing. Any thread */
struct so_say {                                  /* clear words (need.c); compared as bytes in the boxes */
    char head[48], line[72];                     /* the one thing to do now, or that there is none; how the decks are */
    char push[24];                               /* what PUSH does, "" = nothing here */
    int32_t loud;                                /* 1 = something begins to sound with that PUSH */
};
int  so_say(struct so_say *o, int wants);

#endif
