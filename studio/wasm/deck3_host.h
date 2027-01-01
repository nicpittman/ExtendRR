/* deck3_host.h -- ExtendRR Studio: what stands under Deck 3 (source/src/mods/deckc) in place of the engine for more decks (mods/decks/xd_*:
 * ARM code that decodes and mixes sound). Deck 3's keys, state and pictures are ExtendRR' own files, unchanged. A new call of the engine
 * goes into deck3_host.c (song, clock, ways out) or deck3_hop_host.c (hot cues, loops, jumps); this is what the two and the sticks share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#ifndef STUDIO_DECK3_HOST_H
#define STUDIO_DECK3_HOST_H
#include "player.h"
#include "../../source/src/mods/decks/xd_int.h"
#include "../../source/src/mods/decks/xd_hop.h"

/* The made-up songs on Deck 3 and Deck 4: x = 0 and 1, as the engine counts. A place that moves with the clock */
struct sim_deck3 {
    struct xd_info i; int on, want;              /* xd_start; xd_out */
    double pos; long at, load_at; int32_t bend;  /* pos: frames of the song at the time `at` */
    float fader;
    int hand; float wheel;                       /* xd_wheel: the hand holds the record, and turns it so fast */
    double heard, hold_at, hold_len; int hold, hold_want; long hold_by;      /* the emergency loop (xd_hold): frames played since it was put here; where the loop ends, how long it is; which round, 0 = none; enum xd_hold_way, until when */
};
extern struct sim_deck3 sim_deck3[2];
void sim_deck3_run(int x);                       /* up to now: every call begins with it */

/* deck3_hop_host.c */
double sim_hop_move(int x, double from, double to);    /* the song went from .. to: where it is with the loop and the jump that waits */
double sim_hop_beat(int x);                      /* frames of one beat, 0 = not known */
void sim_hop_place(int x), sim_hop_song(int x);  /* it was put somewhere else; another song */

/* library_host.c: the analysis of a song that is on neither deck of the player, from JavaScript */
const uint8_t *sim_third_wave(int kind, uint32_t id, uint32_t *count, uint32_t *most);      /* its waveform; most: the largest low + mid + high */
int sim_third_cues(struct xd_cue c[XD_CUES]);    /* its hot cues: how many */
/* deckdemo_host.c: the demo has decks 3 and 4 */
int sim_deckdemo_on(void);
#endif
