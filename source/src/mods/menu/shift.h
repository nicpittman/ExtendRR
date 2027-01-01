/* shift.h -- ExtendRR: what a held SHIFT shows (shift.c). menu.c has the screen plane and calls it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SHIFT_H
#define XRR_SHIFT_H
#include <stdint.h>
#include "../../platform/display.h"
#include "../../ui/ui.h"
#include "../../ask/keys.h"          /* xrr_shift_switching, shift_row */

/* Key thread, every key, also those a view keeps for itself (xrr_onkey_claim). Keeps none: returns 0 */
int  shift_watch(unsigned id, unsigned ch, unsigned op, const uint8_t *b);
/* Key thread, after that. menu: the menu or the song list is open or opening; answers: the menu's thread is alive and the mods
 * are on. 1 = kept from the player: SHIFT + turn switches the screen */
int  shift_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b, int menu, int answers);
int  shift_free(void);                   /* key thread. 0 = the player works for a computer: SHIFT is the computer's */

/* Menu thread, every tick. */
enum { SHIFT_NONE, SHIFT_SHEET, SHIFT_SCREENS };
enum { SHIFT_BUSY, SHIFT_FREE, SHIFT_LIST };                   /* the plane: another's; free; the song list has it, the sheet goes into its picture */
int  shift_tick(long now, int plane, int readout, int *changed);     /* what to show; readout: one is up or asked for, it goes first */
void shift_hidden(void);                 /* it had to go: not again before SHIFT is let go */
const rrp_view *shift_view(int what, uint16_t *px);            /* px: room for 800 x 310 */
void shift_over_list(uint16_t *px, int w, int h);              /* the sheet, into the song list's picture */
#endif
