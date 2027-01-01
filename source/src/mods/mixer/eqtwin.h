/* eqtwin.h -- ExtendRR: EQ tables of its own for deck 2, so that each deck can have its own style.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_EQTWIN_H
#define XRR_EQTWIN_H
#include <stdint.h>

/* Checks the player's EQ routine, its filters and both tables of functions: 0 = ready, -1 = refused and logged (both decks
 * then share the player's tables). from: every set of tables deck 1 can be on, HIGH, MID and LOW one behind the other */
enum { EQT_TABLES = 5 };
int eqtwin_init(const float *const from[EQT_TABLES]);
int eqtwin_ok(void);
volatile uint32_t *eqtwin_words(void);           /* deck 2's own two words: MID + LOW, HIGH; read once a block, at its start */
/* Deck 2's EQ is on its own tables (1), or on the player's words again (0). It changes from one block of sound to the next.
 * 0 = done; -1 = its object is not as we left it: nothing is changed. Not from the audio thread */
int eqtwin_use(int on);
uint32_t eqtwin_vptr(void);                      /* what deck 2's object then has instead of EQ_VPTR */
int eqtwin_channel(int deck, uint32_t *ch);      /* deck 0/1: its MixerChannel. 0 = found */
void eqtwin_poll(void);                          /* poll thread: says what the audio thread counted */
#endif
