/* computer.h -- ExtendRR platform: is the player a controller for a computer now (rekordbox or MIDI)?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Then every key goes to the computer, with SHIFT as its own layer, and the mods keep off SHIFT.
 */
#ifndef RRP_COMPUTER_H
#define RRP_COMPUTER_H

/* 1 = yes, 0 = no, -1 = ExtendRR cannot tell. Reads the player's own word, a few small reads: not on every key. Any thread but the audio thread. */
int rrp_computer_mode(void);

#endif
