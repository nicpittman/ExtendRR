/* padlights.h -- ExtendRR: the pad light show, for the other user of the pads' LED hook.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef PADLIGHTS_H
#define PADLIGHTS_H
/* like sct_led_chain (stems/stemctl.h), for when that hook is not there: fn runs before the show; -1 = no show here */
int padl_led_chain(void (*fn)(void *player, void *ls));
/* A game that plays on the pads lights them itself, with the show switched off too: fn(deck 0 or 1, colour) gives which pads are lit, bit 0 =
 * pad 1, and may set their colours, 0xRRGGBB (0 = the player's); -1 = this deck's lights are not its own now, and stay the player's. Called in the
 * player's LED round, some 20 times a second: quick, and nothing that waits. NULL = over. -1 = no pad lights here */
#define PADL_NO_MODE 0x100                   /* with it: the four pad mode buttons of that deck are dark, for its pads are in none of these modes */
typedef int (*padl_lend_fn)(int deck, uint32_t colour[4]);
int padl_lend(padl_lend_fn fn);
#endif
