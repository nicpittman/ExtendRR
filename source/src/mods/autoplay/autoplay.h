/* autoplay.h -- ExtendRR: the player's AUTO PLAY MODE in our menu and for songs of our own list
 * (src/mods/autoplay/autoplay.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_AUTOPLAY_H
#define XRR_AUTOPLAY_H
#include <stdint.h>
#include "../../ask/playerset.h"     /* xrr_autoplay_get, _set, xrr_player_setting, xrr_autoplay_words */


int  xrr_autoplay_use(void);            /* for Automix and Radio: the same, also with the setting autoplay off. 0 = it asks us */
int  xrr_autoplay_follows(void);        /* AUTO PLAY MODE is on, and a next song is known: Automix or Radio brings it, or the list has one more */

/* For the browser. After a LOAD the player took: the list as it is shown, in that order, _here() right after the loaded song (without
 * it that is the first). At most AP_PREV songs above it and AP_NEXT below are kept. A new xrr_autoplay_from() forgets the deck's old list. */
#define AP_NEXT 1000
#define AP_PREV 200
void xrr_autoplay_from(int deck, int kind, uint32_t id);
int  xrr_autoplay_then(int deck, int kind, uint32_t id);       /* 0 = full, or no module: stop adding */
void xrr_autoplay_here(int deck);
void xrr_autoplay_drop(int kind);       /* the stick of this device kind (2 USB1, 3 USB2) is gone: its songs too */

/* TRACK > and TRACK < (track_keys.c). _step, key thread: by +1 / -1 in the list the deck's song came from; 1 = kept, 0 = the key is the
 * player's (its own list, no song that way, or in the middle of a song, where TRACK < goes to its start). _go, menu or poll thread, often:
 * asks for the load. Presses while one is still on its way add up. */
int  xrr_autoplay_step(int deck, int by);
void xrr_autoplay_go(void);
void xrr_track_keys(void) __attribute__((weak));        /* once: listens to them. Not in every host test */

#endif
