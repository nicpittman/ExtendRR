/* mix_hand.h -- ExtendRR: AUTOMIX, a hand takes over in the middle of a mix, and nothing jumps.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * At that moment each song sounds at our own volume and bass (0..1) times what its fader and knobs give. Both stay as they
 * are, and from there on only the hand changes something:
 *   - a fader (or the crossfader) goes down: that song follows it, and the other one comes up to its own fader's level by the
 *     same share. When the fader is down, the first song is silent, so its volume can be the fader's again unheard;
 *   - the LOW knob goes up: the bass we took away comes back with it, all of it after a quarter of the knob's way;
 *   - a song that stops is silent: the same as its fader down.
 * When all our values are 1 again, everything is the player's. No player addresses and no clock.
 */
#ifndef MIX_HAND_H
#define MIX_HAND_H
struct mx_hand {
    float vol[2], bass[2];               /* what we give now */
    float v0[2], b0[2];                  /* at the takeover */
    int level0[2], low0[2]; float out[2];        /* the hands then; out: how far each song was taken away at most, 0..1 */
};
/* level: fader and crossfader together, 0..256; low: the LOW knob, 0..255 */
void mx_hand_take(struct mx_hand *h, const float vol[2], const float bass[2], const int level[2], const int low[2]);
int  mx_hand_step(struct mx_hand *h, const int level[2], const int low[2], const int plays[2], int ms);          /* ms since the last one; 1 = all is the hand's */
int  mx_hand_home(struct mx_hand *h, int ms, int whole_ms);          /* the same without a hand: slowly back to the faders */
#endif
