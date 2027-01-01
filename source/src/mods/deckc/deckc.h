/* deckc.h -- ExtendRR, deck C for another module: the last step of the deck test, HEAR DECK 3.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One call says what is wanted, one asks how it stands. Both from any thread but the audio thread, both return at once.
 * The setting `deckc` may be off and stays as it is. Let go of the engine first (xd_start(0) until it is not XD_W_BUSY):
 * deck C waits for it.
 *
 *   xrr_deckc_hear(XRR_DC_PHONES, stick, number)    this song comes, and starts by itself in time with the deck that plays,
 *                        only in the headphones. The hook on the channels is not there: not one sample of the master changes
 *   xrr_deckc_hear(XRR_DC_MASTER, 0, 0)             the second step: it may have the fader of a deck that is faded out and
 *                        stopped. Nothing is heard until then, and it always begins at fader zero. `say` tells what to do
 *   xrr_deckc_hear(XRR_DC_XFADER, 0, 0)             the second step the other way: the crossfader is its volume, with the switch at
 *                        THRU. Decks 1 and 2 play on. Nothing is heard until the crossfader was at its silent end once (left,
 *                        or right with deckc_fader = right); `say` tells what to do, `percent` how far it is open
 *   xrr_deckc_hear(XRR_DC_STOP, 0, 0)               it stops within two blocks, and everything is given back
 *
 * The guard is in force all the time: a gap in the sound, too little memory, a deck of the player that runs dry, and deck C is
 * stopped, never a real deck. Then `state` is XRR_DC_ENDED and `say` has the reason, until the next call.
 */
#ifndef XRR_DECKC_H
#define XRR_DECKC_H
#include <stdint.h>

enum { XRR_DC_STOP, XRR_DC_PHONES, XRR_DC_MASTER, XRR_DC_XFADER };
int xrr_deckc_hear(int how, int kind, uint32_t id);      /* the song as in the player's load record: 2 USB1, 3 USB2, and its rekordbox number.
                                                             0 = taken; -1 = not on this player, or All mods is off; -2 = not in the library; -3 = MASTER, XFADER before it plays */
enum { XRR_DC_NONE, XRR_DC_COMES, XRR_DC_STARTS, XRR_DC_PLAYS, XRR_DC_ENDED };
struct xrr_deckc_now {
    int  state;                          /* not there; it switches on, measures or loads (about 5 s); runs unheard to the bar; is heard; stopped, `say` = why */
    int  fader;                          /* 1, 2: the room hears it on this fader; 3: on the crossfader; 0 = the headphones alone */
    int  waits;                          /* MASTER: it has no fader yet. XFADER: the switch is not at THRU, or it was not at its silent end yet */
    int  in_time;                        /* 1 = on the beat of the deck it follows, 0 = not, -1 = cannot be said */
    int  silent;                         /* the headphones' own knobs keep it from being heard: MIXING at MASTER, or LEVEL at 0 */
    int  left, cost;                     /* thousandths of cpu1: what is left with deck C running, and what deck C takes */
    char say[52];                        /* what deck C would say on the screen */
    int  percent;                        /* XFADER: how far it is open, 0 .. 100 */
};
void xrr_deckc_now(struct xrr_deckc_now *o);

/* For the tests that need its engine (ask/deck3.h). Any thread */
/* xrr_deckc_plays(): its song plays now. In core/xrr.h, for the core asks it too */
int  xrr_deckc_apart(void);              /* it is on, and needs nothing of decks 1 and 2: Automix has them for itself. Any thread */
int  xrr_deckc_there(void);              /* it is on, or still going away: the engine is not free yet */
enum xrr_dc_kept { XRR_DC_KEPT_NONE, XRR_DC_KEPT_COMES, XRR_DC_KEPT_BACK, XRR_DC_KEPT_GONE };
int  xrr_deckc_kept(void);               /* the song it had before a test took the engine: it had none; it comes back; it is back, paused; it cannot come back */
int  xrr_deckc_hands_song(int *kind, uint32_t *id);      /* TAG TRACK: 1 = the hands are on an extra deck, and this is its song */
int  xrr_deckc_short(void);              /* an extra deck waits for work that nobody hears, or it was too much at once with 4 decks. Any thread */

/* For the menu, the song list and CDJ View */
int  xrr_deckc_back(void);      /* key thread, SHIFT + BACK: 1 = it takes the hands off deck C first */
void xrr_deckc_list_load(int side);      /* the menu's thread: the song under the cursor of our list goes to deck 3 (0) or 4 (1), and switches them on */
#endif
