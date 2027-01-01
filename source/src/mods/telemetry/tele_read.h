/* tele_read.h -- ExtendRR: what the telemetry recorder asks the player. Everything here only reads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TELE_READ_H
#define XRR_TELE_READ_H
#include "tele_core.h"

enum { KN_FADER, KN_TRIM, KN_HI, KN_MID, KN_LOW, KN_COLOR, KN_DECK };          /* a deck's knobs; the file counts them from 1 */

struct tele_pos { int ms[2]; uint8_t play[2], ok; };                            /* both decks, read back to back; ok 0 = not this time */
struct tele_deck { int there, kind; unsigned id, file, state, bpm_x100, loop_in, loop_out; int rate_x100; };      /* state: TB_*, without TB_PLAY */
struct tele_mix { uint16_t knob[2][KN_DECK], cross; unsigned curves, cfx[2]; };                                 /* in 1/1000; curves, cfx: as in the file */

int  tele_known(void);                                 /* the player's code is the known one: 1. Says what is not */
void tele_pos(struct tele_pos *o);
int  tele_deck(int d, struct tele_deck *o);            /* 0 = read */
int  tele_mix(struct tele_mix *o);                     /* 0 = read */
unsigned tele_bfx(void);                               /* which | on << 8 */
int  tele_ahead(const struct tele_pos *p, int *ahead); /* 0 = *ahead: how far deck 2 is before deck 1, in 1/1000 beat, -500..499 */
void tele_song(int d, const struct tele_deck *k, struct tc_song *s);           /* all but nr: what is known by now */

#endif
