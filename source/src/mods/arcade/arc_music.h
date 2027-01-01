/* arc_music.h -- ExtendRR: RR Arcade, the look at a whole song and what of it is playing now.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Pure C, reads only. arcade.c, the preview and the tests fill a game's struct arc_music with it.
 */
#ifndef XRR_ARC_MUSIC_H
#define XRR_ARC_MUSIC_H
#include "arcade.h"

struct arc_beat { uint32_t ms; uint8_t in_bar, pad[3]; };     /* the player's beat grid as CDJ View hands it on */
#define ARC_NOTES 4000                    /* a song has 1100 beats in 8 minutes at 140; the rest are hits between them */
#define ARC_DROPS 16
struct arc_song {
    uint32_t count, nbeats, ndrops; uint8_t loud[3], ready;    /* loud: what counts as full in each band */
    uint32_t bpm_x100, end_smp;
    uint32_t drop[ARC_DROPS];             /* samples */
    struct arc_note note[ARC_NOTES];      /* every beat of the grid (in_bar 1 .. 4, power 0 when nothing is heard on it), and every hit in between (in_bar 0) */
};
/* once per song: 150 three-byte entries a second and the grid. No grid: hits only. About 5 ms on a computer */
void arc_song_read(struct arc_song *s, const uint8_t *bands, uint32_t nbands, const struct arc_beat *beats, uint32_t nbeats);
/* what plays at pos_smp. s may be NULL or not ready: then nothing but what the caller already knows */
void arc_music_at(struct arc_music *m, const struct arc_song *s, const uint8_t *bands, uint32_t nbands, uint32_t pos_smp);
/* nothing plays: a steady 120 BPM from ms */
void arc_music_none(struct arc_music *m, uint32_t ms);
#endif
