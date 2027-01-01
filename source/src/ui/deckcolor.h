/* deckcolor.h -- ExtendRR: the colours of decks 1 to 4, the one place for every screen that shows them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * NEUTRAL is the look of the stock screen: no deck has a colour of its own. Slate tiles with a white number, a light one for the deck
 * that plays; where two decks share a picture 1 is near white and 2 steel, 3 and 4 are greys between them, always with their number.
 * Another set is a pair for decks 1 and 2, and what decks 3 and 4 have beside it. A pair keeps clear of red (beat lines, on air), amber
 * (MASTER, warnings, the mids of the waveform), the blue of its bass, and white. How far apart decks 1 and 2 are (OKLab x 100), for
 * all eyes / without the red cones / without the green ones: mint + magenta 48 / 44 / 27, lemon + violet 51 / 48 / 46,
 * cyan + pink 30 / 18 / 8: those two are nearly one colour for one man in twenty.
 *
 * OWN (deck_colors = custom) is one of eight colours for each deck, deck_color_1 to deck_color_4. All eight keep to the same rule, so there is
 * no red, amber or deep blue; a deck without a word of its own has that of mint + magenta.
 *
 * Which set: the setting deck_colors, looked at four times a second by the menu's thread (cdjview_quick.c) and whenever the menu is
 * drawn. A header only, so that no test and no tool needs another file: the weak variable is one and the same in all of them.
 */
#ifndef XRR_UI_DECKCOLOR_H
#define XRR_UI_DECKCOLOR_H
#include <stddef.h>
#include <stdint.h>

enum { DECK_NEUTRAL, DECK_MINT, DECK_LEMON, DECK_CYAN, DECK_OWN, DECK_SETS };
__attribute__((weak)) volatile uint8_t xrr_deck_set;           /* DECK_* */
__attribute__((weak)) volatile uint16_t xrr_deck_own;          /* OWN: 4 bits for each deck, 1 .. 8 as in DECK_OWN_WORDS, 0 = none chosen */
#define DECK_OWN_WORDS "mint|lemon|cyan|blue|pink|magenta|violet|white"
#define DC(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
static inline uint16_t xrr_deck_color(int d)                   /* d: 0 .. 3 */
{
    static const uint16_t C[DECK_SETS][4] = {
        [DECK_NEUTRAL] = { DC(230, 235, 243), DC(143, 164, 200), DC(208, 212, 216), DC(176, 180, 184) },
        [DECK_MINT]  = { DC(112, 255, 208), DC(232, 32, 184), DC(144, 160, 255), DC(244, 244, 136) },
        [DECK_LEMON] = { DC(244, 248, 128), DC(184, 72, 255), DC(64, 208, 255), DC(255, 128, 176) },
        [DECK_CYAN]  = { DC(64, 208, 255), DC(255, 112, 200), DC(178, 132, 255), DC(206, 232, 84) } };
    static const uint16_t P[8] = { DC(112, 255, 208), DC(244, 248, 128), DC(64, 208, 255), DC(144, 160, 255), DC(255, 128, 176), DC(232, 32, 184), DC(184, 72, 255), DC(230, 235, 243) };
    int set = xrr_deck_set, own = xrr_deck_own >> 4 * (d & 3) & 15;
    if (set == DECK_OWN) return own >= 1 && own <= 8 ? P[own - 1] : C[DECK_MINT][d & 3];
    return C[set < DECK_SETS ? set : 0][d & 3];
}
/* the tile with its number: -> its ground, *ink what is written on it */
enum { TILE_OTHER, TILE_USE, TILE_PLAYS, DECK_TILES };              /* it stands; DECK 1/2 has chosen it; it plays */
static inline uint16_t xrr_deck_tile(int d, int how, uint16_t *ink)
{
    static const uint16_t N[DECK_TILES] = { DC(27, 35, 51), DC(44, 61, 92), DC(223, 229, 238) };
    int set = xrr_deck_set; uint16_t c = xrr_deck_color(d);
    if (set == DECK_NEUTRAL || set >= DECK_SETS) { *ink = how == TILE_PLAYS ? 0 : 0xffff; return N[how]; }
    if (how != TILE_OTHER) { *ink = 0; return c; }
    *ink = 0xffff;                                             /* a quarter of its colour */
    return (uint16_t)(c >> 2 & 0x39e7);
}
static inline int xrr_deck_set_read(const char *t) { return t[0] == 'm' ? DECK_MINT : t[0] == 'l' ? DECK_LEMON : t[0] == 'c' ? t[1] == 'u' ? DECK_OWN : DECK_CYAN : DECK_NEUTRAL; }          /* the setting's word; anything else: the first */
static inline int xrr_deck_own_read(const char *t)             /* one of the eight words -> 1 .. 8, else 0 */
{
    const char *w = DECK_OWN_WORDS;
    for (int i = 1; t[0]; i++) { int k = 0; while (w[k] && w[k] != '|' && w[k] == t[k]) k++; if (!t[k] && (!w[k] || w[k] == '|')) return i; while (*w && *w != '|') w++; if (!*w++) break; }
    return 0;
}
static inline unsigned xrr_deck_look(void) { unsigned s = xrr_deck_set; return s == DECK_OWN ? s | (unsigned)xrr_deck_own << 8 : s; }      /* another number = other colours: draw again */
int xrr_cfg(const char *key, char *out, size_t n);
static inline void xrr_deck_set_follow(void)
{
    char v[24], key[] = "deck_color_1"; if (!xrr_cfg("deck_colors", v, sizeof v)) v[0] = 0;
    int s = xrr_deck_set_read(v); unsigned own = 0;
    if (s == DECK_OWN) { for (int d = 0; d < 4; d++) { key[11] = (char)('1' + d); if (xrr_cfg(key, v, sizeof v)) own |= (unsigned)xrr_deck_own_read(v) << 4 * d; } if (own != xrr_deck_own) xrr_deck_own = (uint16_t)own; }
    if (s != xrr_deck_set) xrr_deck_set = (uint8_t)s;
}
#undef DC
#endif
