/* arc_keys.h -- ExtendRR: RR Arcade, which keys a game borrows and how it gives them back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Borrowed on both decks while a game is open: PLAY, CUE, the four pads, the wheel and its touch. A press
 * belongs to whoever saw it go down, until it is let go, also when the game closes in between. All else
 * is the player's, untouched.
 *
 * The wheel. The player gets a running count (16 bit) with every turn and moves the music by the
 * difference to the last count it saw (JogPulse::update 0xa2a2c; the PC control mode keeps a last count of
 * its own, PcControlJogData::updateValue 0x2f6e68). Steps it never saw would come as one big jump after a game. So
 * the steps a game took are left out of every count that goes on to the player from then on: it sees one
 * count without a gap. That is written into the event: one key object whose every field the player fills in
 * anew, on the key thread, before each onKey (IKeyManager::sendKey 0x2ee6c0). Nothing else of the player's is written.
 *
 * Taken and given back only when it stands still, as the player last heard it: a wheel at rest sends one
 * event with speed 0 (EupRxDataCheck::checkDeckData 0x2cb970). A wheel still turning, or held, when a game
 * opens is the player's until it rests; one still turning when the game closes stays ours until it rests or
 * is touched anew.
 *
 * All of it runs on the key thread. Pure C: tests/arcade_keys_test.c.
 */
#ifndef XRR_ARC_KEYS_H
#define XRR_ARC_KEYS_H
#include <stdint.h>
#include "arcade.h"

struct arc_deck_keys {
    volatile int own[6], touch;           /* ARC_PLAY .. ARC_PAD4 and the wheel's top: pressed, and ours */
    int player_touch;                     /* pressed, and the player's */
    int wheel;                            /* 1 = turns are ours */
    int seen; uint16_t last;              /* the wheel's own count at its last event */
    uint16_t taken;                       /* steps the player never saw */
    int moving;                           /* its last event had a speed */
};
struct arc_keys { struct arc_deck_keys deck[2]; };
/* What an event was for the game: bit: an ARC_ bit, or 0; how: 1 down, 0 up; jog: steps of the wheel */
struct arc_took { uint8_t player, bit, how; int16_t jog; };

/* on: a game is open and wants the keys. key: the player's event; only its count (byte 20) is ever changed, and only
 * for a turn that goes on to the player. 1 = kept from the player (*t says what it was), 0 = the player's. */
int arc_keys_event(struct arc_keys *k, int on, unsigned id, unsigned ch, unsigned op, uint8_t *key, struct arc_took *t);
/* nothing of ours is held or turning any more. With taken steps the count still needs arc_keys_event, until power off */
int arc_keys_idle(const struct arc_keys *k);
#endif
