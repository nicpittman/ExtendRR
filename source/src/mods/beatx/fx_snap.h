/* fx_snap.h -- ExtendRR: SNAPSHOTS, a bank of the FX page WITH DECKS: what is on now, kept on a pad, and one push back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No player in here. fx_play.c says what is on (fx_snap_look), gets back what is to be on, and does it. All on the page's thread.
 * A snapshot has the effects with their BEAT, the Color FX with its bank, and the loop, on the deck of CH SELECT; one that was on the other deck goes
 * back to that one. It has no EQ, no fader and no knob: those are
 * where the DJ's hands left them. Kept until power off.
 */
#ifndef XRR_FX_SNAP_H
#define XRR_FX_SNAP_H
#include "fx_page.h"

#define FXP_NO_PERCENT (-1000)
struct fx_snap {
    int8_t   a, b;                       /* the Beat FX by their tiles, b plays after a; -1 = none */
    int8_t   stand; uint8_t part[2];     /* the stock effect b plays for (fx_taps.h), -1 = none; how much of each, percent */
    int8_t   pick[2];                    /* the choice each stands at (a pattern), -1 = it has none */
    uint8_t  speed;                      /* TRANS GATE on MANUAL */
    int8_t   beat;                       /* the player's BEAT, by its own number; -1 = a time set by hand, or not known: it stays as it is */
    int16_t  percent;                    /* REVERB and PITCH: BEAT is this; else FXP_NO_PERCENT */
    int8_t   color, cbank;               /* the Color FX, 1 .. 4, 0 = none; the bank in the buttons, -1 = it does not count */
    char     cname[12];                  /* and what it is called in that bank */
    uint16_t loop[2];                    /* the loop in beats: { 4, 1 }, { 1, 2 }; { 0, 0 } = none */
    int8_t   loop_deck;                  /* the deck that loop is on: 0 = deck 1, 1 = deck 2; -1 = no loop, or on the deck of CH SELECT */
    uint8_t  loop_ch;                    /* 1 = that was the deck of CH SELECT: called back, it goes to the one CH SELECT is at then */
};
#define FX_SNAP_NONE ((struct fx_snap){ .a = -1, .b = -1, .stand = -1, .part = { 100, 100 }, .pick = { -1, -1 }, .beat = -1, .percent = FXP_NO_PERCENT, .cbank = -1, .loop = { 0, 0 }, .loop_deck = -1 })
int  fx_snap_any(const struct fx_snap *s);                               /* 1 = something is on */
void fx_snap_name(const struct fx_snap *s, char *o, size_t cap);         /* for the tile: two lines at most, cut at the first space */
void fx_snap_words(const struct fx_snap *s, char *o, size_t cap);        /* all of it: "ECHO 1/2 + COLOR NOISE + LOOP 1/2" */

void fx_snap_look(const struct fx_snap *is, long t);                     /* with every picture: what is on now */
/* A tile: pressed (down 1), let go (down 0, held for ms). 1 = *to is to be on from now on. says: a line for the page, "" = none */
int  fx_snap_press(int tile, int down, int ms, long t, struct fx_snap *to, char *says, size_t cap);
int  fx_snap_empty(int tile, char *says, size_t cap);                    /* SHIFT + PUSH: 1 = it was full, and is empty now. What sounds goes on */
void fx_snap_bank(struct fx_guest_bank *o, int cur);                     /* the 8 tiles; cur: the one the cursor is on, -1 = none: help is the line at the foot, knob what PUSH does */
#endif
