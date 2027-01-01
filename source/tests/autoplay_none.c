/* autoplay_none.c -- ExtendRR host tests: the song list without the autoplay module (host_autoplay_test.c has that one).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/autoplay/autoplay.h"
void xrr_autoplay_from(int deck, int kind, uint32_t id) { (void)deck; (void)kind; (void)id; }
void xrr_autoplay_here(int deck) { (void)deck; }
int  xrr_autoplay_then(int deck, int kind, uint32_t id) { (void)deck; (void)kind; (void)id; return 0; }
