/* dc_sign.h -- ExtendRR, deck 3: whose buttons the left side's are, as a sign for the song list and the menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The decks' own screens have it from dc_face.c. Light = extra deck 3 or 4 on its side, a frame = the player's own deck. While
 * the extra decks are off there is none.
 */
#ifndef XRR_DC_SIGN_H
#define XRR_DC_SIGN_H
#include "../ui/ui.h"
int xrr_deckc_sign(void) __attribute__((weak));  /* deckc.c: 1 or 3; 0 = deck 3 is off. Any thread, no lock */
int xrr_deckc_hand(void) __attribute__((weak));  /* the one deck in hand, 1 .. 4, that is light on every screen; 0 = deck 3 is off */
int xrr_deckc_side(int s) __attribute__((weak));         /* the deck that side s works: 1 or 3, 2 or 4 */
int xrr_deckc_shows(void) __attribute__((weak));        /* visible decks: 2, 3 or 4, not the ready/capable count */
int xrr_deckc_ready(void) __attribute__((weak));        /* SHIFT + LOAD may start the engine now, without showing a deck */
int xrr_deckc_offers(void) __attribute__((weak));       /* decks that a song in the list can go to: 2, 3 or 4 */
int xrr_deckc_used(void) __attribute__((weak));         /* 1 = Deck 3 or 4 has had a song since power-on */
const char *xrr_deckc_four_why(void) __attribute__((weak));      /* with 3 of them: why Deck 4 is not there, in capitals, or NULL */
int xrr_deckc_show(int n) __attribute__((weak));        /* explicit menu reveal: 3 or 4; 2 must use the OFF setting instead */
static inline int deck_lent(int d) { return xrr_deckc_side ? xrr_deckc_side(d) > 2 : !d && xrr_deckc_sign && xrr_deckc_sign() == 3; }          /* the buttons of deck 1 or 2 (0, 1) work one of ours just now */
int xrr_deckc_cue(int x, int32_t *frame) __attribute__((weak)); /* actual extra-deck CUE, 1; 0 none */
int xrr_deckc_covers(void) __attribute__((weak));        /* its mixer or its lesson lies over the whole screen now */
int xrr_deckc_padmode(int x) __attribute__((weak));      /* actual DC_PADS_*; -1 without deckc */
int xrr_deckc_slipping(int x) __attribute__((weak));     /* held SLIP LOOP, 1; ordinary loops are not slip */
/* 0: the extra decks are off, or were not used yet */
static inline int deck_side_logical(int side) { const int n = xrr_deckc_side ? xrr_deckc_side(side) : 0; return n > 0 ? n - 1 : side; }
static inline int deck_hand_now(void) { return xrr_deckc_hand ? xrr_deckc_hand() : 0; }
static inline int deck_sign_now(void) { return xrr_deckc_sign ? xrr_deckc_sign() : 0; }
/* s NULL: only how wide it is. few: only the deck, where there is no room for the rest */
static inline int deck_sign_as(const ui_surface *s, int x, int y, int h, int is, int few)
{
    static const char *const T[2][4] = { { "LEFT SIDE = DECK 1", "RIGHT SIDE = DECK 2", "LEFT SIDE = DECK 3", "RIGHT SIDE = DECK 4" }, { "DECK 1", "DECK 2", "DECK 3", "DECK 4" } };
    const char *t = T[few != 0][(is - 1) & 3]; const int w = is ? ui_text_w(&UI_S, t) + 14 : 0, ours = is > 2;
    if (!s || !w) return w;
    if (ours) ui_fill(s, x, y, w, h, UI_WHITE); else ui_ring(s, x, y, w, h, UI_GREY, UI_BLACK);
    ui_text(s, x + 7, y + (h - UI_S.cap) / 2, &UI_S, t, ours ? UI_BLACK : UI_WHITE, ours ? UI_WHITE : UI_BLACK);
    return w;
}
static inline int deck_sign(const ui_surface *s, int x, int y, int h, int is) { return deck_sign_as(s, x, y, h, is, 0); }
#endif
