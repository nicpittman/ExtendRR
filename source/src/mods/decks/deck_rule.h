/* deck_rule.h -- ExtendRR: which song is on which fader, with one or two extra decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rule: THE NEXT SONG GOES TO WHICHEVER DECK YOU FADE OUT.
 *   - A fader that has been down for more than a bar has the next song on it. Up again sooner: the old song.
 *   - Its old song has stopped, or there is none: at once.
 *   - VINYL of a side whose fader is down changes the song on it at once, there and back.
 * A song only ever changes while its fader is down, so nothing is heard of it. The old song runs on unheard until
 * the new one has been up for a bar; only then is it given up (DR_TAKE) and the new one moves to that deck.
 *
 * Nothing of the player in here: numbers in, numbers out, no clock of its own, no memory. One thread.
 */
#ifndef XRR_DECK_RULE_H
#define XRR_DECK_RULE_H
#include <stdint.h>

#define DR_OWN      (-1)         /* on[]: the player's own deck of that side. 0, 1: the extra deck 3, 4 */
#define DR_NONE     (-1)
#define DR_FULL     1000         /* a fader at the top */
#define DR_ZERO     5            /* down at or below this ... */
#define DR_UP       15           /* ... and up above this: a fader that trembles at the bottom stays down */
#define DR_BEATS    5            /* a bar and one beat, so that a cut of a bar that is let go late is still a cut */
#define DR_WAIT_MIN 2500         /* ms, never less than this: a fast song may be counted at half its tempo */
#define DR_TAKE_BEATS 4

enum dr_x { DR_X_NONE, DR_X_READY, DR_X_RUNS, DR_X_MOVING };       /* an extra deck: no song, stands, plays, moves to a real deck */

struct dr_in {
    uint32_t ms;                 /* now; may wrap */
    uint32_t beat_ms;            /* a beat of the music in the room, 0 = not known */
    int      fader[2];           /* 0 .. DR_FULL */
    uint8_t  loaded[2], plays[2];       /* the player's own decks */
    uint32_t song[2];            /* another number for every song on them */
    uint8_t  x[2];               /* enum dr_x */
};
/* What dr_tick and dr_other say has happened, for side s = 0, 1: */
#define DR_SWAP(s) (1u << (s))   /* on[s] is another song now: put it on that channel */
#define DR_TAKE(s) (4u << (s))   /* the song on[s] stays: stop the old one, move this one to the real deck */

struct dr {
    int8_t   on[2];              /* the song on this fader: DR_OWN or an extra deck */
    int8_t   next;               /* the extra deck that goes in next, DR_NONE = none is waiting */
    int8_t   touched;            /* the extra deck the DJ used last */
    uint8_t  down[2];
    uint8_t  heard[2];           /* its own song has been up since it was loaded or taken back: only such a song is ever replaced */
    uint8_t  taken[2];
    uint8_t  back[2];            /* this deck was loaded: back to it as soon as nothing is heard */
    uint8_t  no[2];              /* the engine could not do it: not again by itself before this fader has been up */
    uint8_t  begun;
    uint32_t since[2];           /* when the fader came down, or went up */
    uint32_t song[2];
};

void     dr_init(struct dr *r);
/* At every fader event, and at least every 20 ms: a short stab between two calls would not be seen. */
unsigned dr_tick(struct dr *r, const struct dr_in *in);
/* The DJ wants the other song on this side: x, or its own one back if an extra deck is on it. DR_SWAP(s), or 0 = the
 * fader is up, or there is no other song. */
unsigned dr_other(struct dr *r, const struct dr_in *in, int s, int x);
/* DR_SWAP(s) to an extra deck could not be done: its own song is on this side as before. */
void     dr_undo(struct dr *r, const struct dr_in *in, int s);
/* The DJ loaded or used this extra deck: it goes in next, if it runs or no other does. */
void     dr_touch(struct dr *r, int x);
/* The song of this side is on the real deck now (the extra deck is empty). */
void     dr_moved(struct dr *r, const struct dr_in *in, int s);
/* How far the bar has run until the next song is on this fader: 0 = nothing will change, 1 .. 1000. */
int      dr_wait(const struct dr *r, const struct dr_in *in, int s);
uint32_t dr_wait_ms(uint32_t beat_ms);

#endif
