/* gridfix.h -- ExtendRR: what a song's beat grid should be, from the kicks in its waveform: one line through all of them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * gridfit.h asks whether the lines there are fit; this asks where they belong, and at which BPM. It moves nothing. How it decides, and how it
 * was measured, stands in gridfix.c. No player, no file, no thread; 320 KB while it works.
 */
#ifndef XRR_GRIDFIX_H
#define XRR_GRIDFIX_H
#include <stdint.h>

enum { GF_CANNOT,                        /* too few kicks, or they do not agree */
       GF_FITS,
       GF_MOVE,                          /* all lines by the same */
       GF_BPM,                           /* the BPM is another one: the lines run away */
       GF_CHANGES };                     /* no single tempo in this song */
struct grid_line {
    int what, move, worst, bpm_x100;     /* ms the lines have to move, + = later, in the middle of the song; the most a line is off; the song's own BPM */
    float peak, share, margin, near, bad, odd, spread; int own;       /* what it is sure from, see gridfix.c */
    double first, beat;                  /* the line itself, ms: its first beat with a hit, and from beat to beat */
};
/* ms: where each beat is; bands: low, mid, high for each of count entries, 150 a second. -1 = no memory */
int grid_line(const uint32_t *ms, uint32_t beats, const uint8_t *bands, uint32_t count, struct grid_line *o);
/* 1 = so sure that not one of the grids it wanted to move among our made-up songs was wrong afterwards. On real music: not known yet */
int grid_line_sure(const struct grid_line *o);
/* For a song without a grid (gridnew.c). The best tempo from low up to twice low BPM, and the best other one; beat in ms, 0 = none. peak as in grid_line */
struct grid_first { double beat; float peak; };
int grid_first(const uint8_t *bands, uint32_t count, double low, struct grid_first o[2]);
/* The same as grid_line for a tempo alone: where its lines belong. what and move say nothing here */
int grid_line_alone(double beat, const uint8_t *bands, uint32_t count, struct grid_line *o);
/* 1 = the grid has one BPM, and another one than the song: what the two are, x 100 */
int grid_line_bpm(const struct grid_line *o, const uint32_t *ms, uint32_t beats, int *song, int *grid);
#endif
