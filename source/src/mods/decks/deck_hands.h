/* deck_hands.h -- ExtendRR: the player's own keys on decks 3 and 4: keys and faders in, commands and words out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The whole use, on every screen the same:
 *   SHIFT + LOAD 1, 2   the next song, on deck 3, 4, in the headphones (one extra deck: both load deck 3)
 *   PLAY                it starts in time
 *   fade a deck out     a bar later the next song is on that fader (deck_rule.h)
 *   fader up            there it is
 *   SHIFT + DECK 1/2    both sides: decks 1 and 2, or 3 and 4. With one extra deck: deck 3 on the side with the lower
 *                       fader, as that hand is free; both the same: the side DECK 1/2 stands on
 *   VINYL               that side alone, there and back; SHIFT + VINYL is the player's vinyl mode
 * Without SHIFT every other key is the player's own, but for a side that shows an extra deck.
 * Two rules: fader, TRIM and EQ belong to the song the room hears. PLAY, CUE, jog and tempo slider of a side
 * belong to the song it shows, view[]. A new song of a side never changes what the room hears.
 *
 * Nothing of the player in here, as in deck_rule.c. Whoever calls it does the commands, in order.
 */
#ifndef XRR_DECK_HANDS_H
#define XRR_DECK_HANDS_H
#include "deck_back.h"
#include "deck_rule.h"

#define DH_TIP_MS   4000         /* a hint that says what could be done next */
#define DH_WHY_MS   2000         /* why a key did nothing */
#define DH_RETRY_MS 5000         /* a move that failed is tried again */

struct dh_in {
    struct dr_in r;
    uint8_t active;              /* the side DECK 1/2 stands on */
    uint8_t room;                /* extra decks there are: 0 = everything is off, 1, 2 */
    struct { int32_t pos, len, tempo, loop_in, loop_out; } own[2];       /* the player's decks, as in deck_back.h */
};
enum dh_key { DH_SHIFT, DH_LOAD, DH_PLAY, DH_CUE, DH_VINYL, DH_DECK, DH_TOUCH, DH_JOG, DH_TEMPO,        /* of side 0, 1; DH_DECK: 0 */
              DH_OTHER };        /* pads, loops, SYNC ...: only DOWN; the caller keeps that key until it is up */
enum dh_op { DH_DOWN, DH_UP, DH_TURN };      /* TURN: v = jog steps; the slider's place, -1000 .. 1000 */
enum dh_do {
    DH_NOTHING,
    DH_C_LOAD,                   /* x: the song the DJ points at */
    DH_C_START, DH_C_STOP,       /* x: with the next bar of the music in the room, at its tempo */
    DH_C_CUE,                    /* x: stop, back to its start */
    DH_C_BEND, DH_C_SEEK,        /* x: v jog steps, running or standing */
    DH_C_TEMPO,                  /* x: v thousandths of the slider's way more (or less) */
    DH_C_PUT,                    /* x: into the channel of side s, in place of its own song. The fader is down. Cannot be done: dh_not_put */
    DH_C_PARK,                   /* x: out of every channel, headphones only. Down as well */
    DH_C_OWN_STOP,               /* s: the player's own deck; nobody hears it */
    DH_C_OWN_START,              /* s: from v ms on; nobody hears it yet */
    DH_C_OWN_SEEK,               /* s: it runs, go on at v ms; as well */
    DH_C_GIVE                    /* x: to the player's deck s, while it plays on */
};
struct dh_cmd { uint8_t op, x, s; int32_t v; };

struct dh {
    struct dr r;
    struct db back[2];           /* old songs that stand because the engine could not take their channel while they ran */
    uint8_t  stop_first;         /* it has said so once */
    uint8_t  side[2];            /* the side whose hand or fader has this extra deck, or had it last */
    int8_t   view[2];            /* the song this side's buttons work: DR_OWN or an extra deck */
    uint8_t  shift[2], own_key[2][DH_OTHER];
    uint32_t load_at[2], start_at[2], give_at[2], why_at[2], unseen_at[2];
    uint8_t  tipped[2], seen[2], why[2], why_x[2];
    int32_t  slider[2]; uint8_t slider_known[2];
    struct dh_cmd cmd[24]; int n;
};

void dh_init(struct dh *h);
/* 1 = kept from the player. A key that went down here is kept until it is up. */
int  dh_press(struct dh *h, const struct dh_in *in, int key, int side, int op, int32_t v);
/* At every fader event, and at least every 20 ms */
void dh_tick(struct dh *h, const struct dh_in *in);
void dh_refused(struct dh *h, const struct dh_in *in, int x);          /* LOAD could not be done */
void dh_not_put(struct dh *h, const struct dh_in *in, int x, int s);   /* DH_C_PUT could not be done: once more with the old song stopped, else all as before */
int  dh_take(struct dh *h, struct dh_cmd *out);                        /* the next command, 0 = none */

/* What the box of side s tells. At most five words, at the place of the hand, gone when done. */
struct dh_box {
    int8_t  song;                /* DR_OWN: nothing to tell, the player's own picture stays. Else the extra deck it is about */
    uint8_t solid;               /* its number is filled: the hands of this side are on it */
    uint8_t strong;              /* do this now */
    int16_t bar;                 /* how far the bar has run, 0 .. 1000; -1 = none runs */
    char    say[24], sub[24];
};
void dh_box(const struct dh *h, const struct dh_in *in, int s, struct dh_box *b);
/* Deck 3 + x waits and no side shows it any more: 1 = say for a moment which key brings it back */
int  dh_tip(const struct dh *h, const struct dh_in *in, int x);

#endif
