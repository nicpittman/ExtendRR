/* dc_line.h -- ExtendRR: how many decks there are, and what an extra one does, for every screen that has a line or a number for each deck.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Decks 1 and 2 are the player's (platform/decks.h). A screen draws decks_now() of them and asks here for the ones after the second. So a
 * fourth deck needs an answer in dc_line.c and no new drawing. Without the module, or while it is off, there are two.
 * Reads only, any thread but the sound's; the lock is held for one small copy.
 */
#ifndef XRR_DC_LINE_H
#define XRR_DC_LINE_H
#include <stdint.h>
#include <string.h>
#include "dc_sign.h"

enum { DECKS_MOST = 4 };                         /* so many a screen has room for */
struct xdeck {
    uint8_t  loads, loaded, playing, reads;      /* loads: its song is on the way, the title is known; reads: from the stick, also while it plays already */
    uint8_t  phones;                             /* its headphones CUE is on */
    uint8_t  file_type;                          /* platform/songfile.h */
    int      kind, level;                        /* the stick, 2 USB1, 3 USB2; how far its fader is up, 0 .. 256, as rrp_mix.level: also while it stands */
    uint32_t id, bpm_x100;                       /* the song's number there, 0 = no song; as it is heard, 0 = not known */
    int      elapsed_ms, total_ms;               /* total 0 = not known yet */
    char     title[96], key[8];
};
int xrr_decks(void) __attribute__((weak));                       /* 2 .. DECKS_MOST */
int xrr_xdeck(int d, struct xdeck *o) __attribute__((weak));     /* d: 2 = deck 3. 1 = that deck is there, with or without a song */

static inline int decks_now(void) { int n = xrr_deckc_shows ? xrr_deckc_shows() : xrr_decks ? xrr_decks() : 2; return n < 2 ? 2 : n > DECKS_MOST ? DECKS_MOST : n; }
static inline int xdeck_now(int d, struct xdeck *o) { if (xrr_xdeck && xrr_xdeck(d, o)) return 1; memset(o, 0, sizeof *o); return 0; }
#endif
