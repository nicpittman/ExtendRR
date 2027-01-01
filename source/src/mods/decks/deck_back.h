/* deck_back.h -- ExtendRR: the old song of a fader that has the next one on it, where it cannot run on unheard.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * deck_rule.h wants the old song to run on, so that VINYL brings it back in time. If the engine cannot put a song
 * into the channel of a deck that runs, that deck is stopped at the change and its place is counted here, with its own
 * tempo and loop. Wanted back, it starts where it would be by now. A deck starts a moment after it is told to: that is
 * measured once it runs and put right, but only while nobody hears it, and the next start is early by as much.
 *
 * Nothing of the player in here: numbers in, numbers out, no clock of its own. One struct for each deck, one thread.
 */
#ifndef XRR_DECK_BACK_H
#define XRR_DECK_BACK_H
#include <stdint.h>

#define DB_NEAR_US   5000        /* in time: nearer than this */
#define DB_LOOK_MS   60          /* its place is believed once two looks in a row, this far apart, agree: a platter may take a while to spin up */
#define DB_GIVE_UP_MS 1500       /* after a start or a jump */
#define DB_STOP_MS   300         /* so long a deck may take to stop */
#define DB_JUMP_MS   400         /* so long a jump may take: until then an unchanged place means it has not come yet */
#define DB_TRIES     3
#define DB_LATE_US   800000      /* further away is no late start: somebody moved it */

struct db_in {
    uint32_t ms, song;           /* now, may wrap; another number for every song on this deck */
    uint8_t  loaded, plays, heard;       /* heard: its fader is up */
    int32_t  pos, len;           /* where it is, how long it is, ms; len 0 = not known */
    int32_t  tempo;              /* % x 1000 */
    int32_t  loop_in, loop_out;  /* ms; out <= in: no loop */
};
enum db_state { DB_FREE, DB_HELD, DB_OVER, DB_STARTED };        /* OVER: it would have ended by now */
#define DB_ONE 100000           /* place counts in 1/100000 ms, so that nothing is lost however often it is counted */
struct db { uint8_t state, tries, jumped, looked; uint32_t at, look, ms, song; int32_t off, before; int64_t place; int32_t late[2]; };       /* late: how long a start and a jump take, us; kept */

int  db_hold(struct db *b, const struct db_in *in);                /* the next song comes: 1 = this one runs, stop it now */
int  db_back(struct db *b, const struct db_in *in, int32_t *pos);  /* it is wanted back: 1 = start it at pos */
int  db_tick(struct db *b, const struct db_in *in, int32_t *pos);  /* at least every 20 ms: 1 = it runs beside its place, jump to pos */
void db_free(struct db *b);                                        /* the deck is given up */
#endif
