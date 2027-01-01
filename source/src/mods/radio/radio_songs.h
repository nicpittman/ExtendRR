/* radio_songs.h -- ExtendRR: how the next song is chosen, for who chooses as RR Radio does: Automix and BEST MATCHES. Not from the audio, the key or the player's threads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_RADIO_SONGS_H
#define XRR_RADIO_SONGS_H
#include "radio_pick.h"

void radio_want(pick_want *w);           /* the settings, as far as this stick can do them. Not reach */

void radio_offer(const pick_lib *l, const char *list);       /* what the page can offer: these songs, and the list the playing one came from, NULL = none */

/* ---- radio_lib.c: the browser's library. Not from the audio, the key or the player's threads ---- */
int  radio_lib_read(pick_lib *to, int kind, unsigned *gen);      /* a copy to choose from; *gen: the g_lib_gen it is of. 0 = no such stick, or no memory */
void radio_lib_names(int kind, uint32_t id, char *title, char *artist, size_t n);        /* in our letters */
void radio_lib_past(pick_lib *l, int kind, pick_past *a);        /* what was heard since power on, as HISTORY has it */

#endif
