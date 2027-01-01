/* cdjview_hands.h -- ExtendRR: which deck the DJ's hands are on, and what they moved last.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing of the player in here: numbers in, numbers out, no clock of its own.
 */
#ifndef CDJVIEW_HANDS_H
#define CDJVIEW_HANDS_H
#include <stdint.h>

enum { HANDS_VOLUME, HANDS_TRIM, HANDS_HIGH, HANDS_MID, HANDS_LOW, HANDS_KNOBS };
extern const char *const HANDS_NAME[HANDS_KNOBS];        /* "VOLUME" .. "LOW" */

/* Decks are 0 .. 3. A side's two can be different ones: the next song is started and set in time in the headphones while
 * the old one is still on the fader. With two decks both are the side itself. */
struct cdjv_hands {
    int8_t  hand[2];                     /* the deck PLAY, CUE, jog and tempo slider of side 1, 2 work: the deck in hand */
    int8_t  fader[2];                    /* the deck the fader, TRIM and EQ of side 1, 2 work: the one the room hears from there */
    uint8_t side[4];                     /* 0, 1: the side a deck belongs to: whose hand or fader has it, or had it last. Decks 3 and 4 can be on either, also both on one */
    int16_t level[4];                    /* how far a deck's fader is open, 0 .. 1000; -1 = it is on none, headphones at most */
    uint8_t fresh[2];                    /* hand[] has just changed: for HANDS_NEW_MS */
    struct { int8_t deck; uint8_t what; int16_t value; } moved[2];       /* what each side's hand moved last; deck -1 = nothing for HANDS_SHOW_MS. VOLUME: 0 .. 100, a knob: -100 .. 100, 0 = its middle */
};

#define HANDS_NEW_MS  400
#define HANDS_SHOW_MS 1000
#define HANDS_STAY_MS 300                /* another control takes over once the first has been still for so long: two hands on one channel do not flicker */
struct hands_watch { int16_t from[2][HANDS_KNOBS]; int8_t deck[2], hand[2]; uint8_t what[2], shows[2], begun, news[2]; uint32_t at[2], new_at[2]; };        /* all 0 = nothing seen yet */
/* Every 20 ms or so. h->hand and h->fader are set, h->fresh and h->moved come out. now: every control's place, 0 .. 1000, a knob's middle 500; -1 = not known */
void hands_look(struct hands_watch *w, struct cdjv_hands *h, const int16_t now[2][HANDS_KNOBS], uint32_t ms);
/* "72 %", "-40", "+15", "0" */
void hands_value(char out[8], int what, int value);
#endif
