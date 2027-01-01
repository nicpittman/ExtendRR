/* fc_keys.h -- ExtendRR: Full check, every key, knob, fader and wheel of the player, and which of them answered.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What a key may still do while it is asked for (the guided half, on = 1):
 *
 *   buttons, pads, SHIFT       KEPT. Neither the player nor another mod sees them: the music goes on as it is
 *   the wheels, turn and touch KEPT, and the player's count goes on without a gap afterwards (arcade/arc_keys.h)
 *   knobs, faders, TEMPO       go THROUGH. The player and the mods only know where they stand from these events, so a kept one would
 *                              leave the sound at another place than the knob. Moving one is heard, as always
 *   switches                   go THROUGH, for the same reason
 *   USB STOP                   goes THROUGH and is never asked for: the DJ wants the stick out. It ends the check (fullcheck.c)
 *   a number nobody knows      a button is kept, all else goes through; it is written down for input.h
 *
 * A press belongs to whoever saw it go down, until it is let go, also when the guided half begins or ends in between.
 */
#ifndef XRR_FC_KEYS_H
#define XRR_FC_KEYS_H
#include <stddef.h>
#include <stdint.h>

enum { FK_BUTTON, FK_KNOB, FK_FADER, FK_SWITCH, FK_TOUCH, FK_WHEEL, FK_TURN };
enum { FKP_DECK1, FKP_DECK2, FKP_MIXER, FKP_MIDDLE, FKP_N };
/* ch 0 = whatever channel it comes with. sure: this number was seen on a player; else it is only read from the player's code */
struct fk_item { uint16_t id; uint8_t ch, page, how, sure; const char *name; };
enum { FK_WAITS, FK_ANSWERED, FK_SKIPPED };

int  fk_count(void);
const struct fk_item *fk_at(int i);
const char *fk_page(int page);
int  fk_state(int i);

/* Key thread, every event of the player from the moment Full check begins. on: the guided half. 1 = kept from everybody */
int  fk_event(int on, unsigned id, unsigned ch, unsigned op, const uint8_t *key);
int  fk_clean(void);                     /* nothing of ours is held, and no wheel's count has to be put right any more */

/* Poll thread */
void fk_begin(void);                     /* all of them wait again */
int  fk_asked(int from);                 /* the first one from there on (round the end) that waits; -1 = none. BACK comes last */
void fk_skip(int i);
void fk_skip_page(int page);
struct fk_sum { int all, answered, skipped, waits; };
struct fk_sum fk_sum(int page);          /* -1 = all pages */
void fk_missing(char *out, size_t n);    /* "DECK 1: SYNC, MASTER. MIXER: TRIM 2", "" = all answered */
void fk_log(void);                       /* what the numbers of input.h that nobody has seen yet turned out to be, and new ones */

#endif
