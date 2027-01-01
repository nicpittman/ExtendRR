/* gro_tour.c -- ExtendRR: the groovebox: the bars of its DEMO: what is heard in each of them, and the line that says so. Pure C, no
 * player: tests/host_groovedemo_test.c. The demo itself is gro_demo.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stddef.h>
#include "gro_int.h"

#define H (1 << GRO_P_HATS)
#define C (1 << GRO_P_CLAP)
#define P (1 << GRO_P_PERC)
#define K (1 << GRO_P_KICK)
/* bars, parts, energy, rhythm, kit, chords, marked field, which chords, along with the song, the line, 1 + the synth */
static const struct gro_tour T[] = {
    { 4, 0,             2, 0, 0, GRO_T_NONE, 0, 0, 0, "LISTEN IN THE HEADPHONES. MIXING TO CUE" },
    { 4, H,             2, 0, 0, GRO_T_NONE, 0, 0, 0, "HATS: DECK 1, PAD 1. STARTS AND STOPS ON THE BAR" },
    { 4, H | P,         2, 0, 0, GRO_T_NONE, 0, 0, 0, "PERCUSSION: DECK 1, PAD 3" },
    { 4, H | P | C,     2, 0, 0, GRO_T_NONE, 0, 0, 0, "CLAP: DECK 1, PAD 2" },
    { 4, H | P | C,     2, 0, 0, GRO_T_TAP,  0, 0, 0, "CHORDS IN THE KEY OF THE SONG: PADS OF DECK 2" },
    { 4, H | P | C,     2, 0, 0, GRO_T_HOLD, 0, 0, 0, "HOLD A CHORD PAD: THE CHORD REPEATS" },
    { 4, H | P | C,     2, 0, 0, GRO_T_HOLD, 5, GRO_C_DARK, 0, "OTHER CHORDS: PUSH TO CHORDS, THEN TURN" },
    { 4, H | P | C,     2, 0, 0, GRO_T_HOLD, 4, GRO_C_DARK, 0, "ANOTHER SOUND, ACID: PUSH TO SYNTH, THEN TURN", 1 + GRO_Y_ACID },
    { 4, H | P | C,     1, 0, 0, GRO_T_NONE, 1, 0, 0, "ENERGY 1: PUSH TO ENERGY, THEN TURN" },
    { 2, H | P | C,     2, 0, 0, GRO_T_NONE, 1, 0, 0, "ENERGY 2: MORE HITS" },
    { 2, H | P | C,     3, 0, 0, GRO_T_NONE, 1, 0, 0, "ENERGY 3: EVEN MORE HITS" },
    { 4, H | P | C,     4, 0, 0, GRO_T_NONE, 1, 0, 0, "ENERGY 4: ALL HITS, A FILL EVERY 8 BARS" },
    { 4, H | P | C,     3, 1, 0, GRO_T_NONE, 2, 0, 0, "RHYTHM MINIMAL: PUSH TO RHYTHM, THEN TURN" },
    { 4, H | P | C,     3, 2, 0, GRO_T_NONE, 2, 0, 0, "RHYTHM SHUFFLE" },
    { 4, H | P | C,     3, 3, 0, GRO_T_NONE, 2, 0, 0, "RHYTHM TECHNO" },
    { 4, H | P | C,     3, 0, 1, GRO_T_NONE, 3, 0, 0, "KIT 808: PUSH TO KIT, THEN TURN" },
    { 4, H | P | C | K, 3, 0, 1, GRO_T_NONE, 3, 0, 0, "KICK: DECK 1, PAD 4" },
    { 8, H | P | C | K, 3, 0, 1, GRO_T_NONE, 7, 0, GRO_FOLLOW_ALL, "FOLLOW: THE DRUMS FOLLOW THE PARTS OF THE SONG" },
    { 2, 0,             2, 0, 0, GRO_T_NONE, 0, 0, GRO_FOLLOW_DRUMS, "ALL OFF: PRESS THE SAME PADS AGAIN" },
    { 2, 0,             2, 0, 0, GRO_T_NONE, 0, 0, GRO_FOLLOW_DRUMS, "NOW TRY THE PADS" },
};
const struct gro_tour *gro_tour_at(int bar)
{
    for (unsigned i = 0; bar >= 0 && i < sizeof T / sizeof *T; bar -= T[i++].bars) if (bar < T[i].bars) return &T[i];
    return NULL;
}
