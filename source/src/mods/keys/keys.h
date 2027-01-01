/* keys.h -- ExtendRR: public interface of the key notation module (src/mods/keys).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_KEYS_H
#define XRR_KEYS_H
#include <stddef.h>
#include <stdint.h>

/* 0 as exported, 1 Camelot, 2 classic, 3 Open Key. <0 = n/a. */
int   xrr_keys_info(int *k);
int   xrr_keys_set(int k);
const char *xrr_keys_name(int k);
/* key text from the export in the notation chosen in the MODS menu */
void  xrr_keys_text(const char *in, char *out, size_t cap);
/* the key the player shows for deck 0/1 now (in our notation once keys.c has changed it);
 * also with the module off. 0 = out is set, -1 = none. Any thread. */
int   xrr_keys_deck(int deck, char *out, size_t cap);
/* the key as a number: 0..23 = Camelot 1A, 1B, 2A, 2B ... 12A, 12B, whichever way it is written; -1 = not a key */
int   xrr_keys_index(const char *in);
/* xrr_keys_text of the key semis semitones above in ("as exported": in the notation of in) */
void  xrr_keys_shifted(const char *in, int semis, char *out, size_t cap);

#endif
