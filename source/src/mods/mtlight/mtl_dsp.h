/* mtl_dsp.h -- the dear loops of the player's Master Tempo, four numbers at a time. mtl_dsp.c says how.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MTL_DSP_H
#define MTL_DSP_H
typedef float mtl_pair[2];                       /* left, right */

/* Each does what the player's function of that name does, on the player's own object, and returns 1. 0 = this call is not one it knows
 * (another length, a number out of its range): nothing was touched, ask the player's function. */
int mtl_ds(void *self, int n, const mtl_pair *in, unsigned long *count, mtl_pair *out);
int mtl_hi(void *self, int m, const mtl_pair *in, int fresh, mtl_pair *song, int *count);
int mtl_os(void *self, int n, mtl_pair *out);
int mtl_fft_lr(void *self, float *re, float *im_l, float *im, float *im_r);
int mtl_fft(void *self, int n, float *re, float *im);

/* The turning factors, once, before the first transform: table = 320 sines of the player's (MTL_FFT and a quarter), rev = its 256 swaps. 0 = ready */
#define MTL_FFT 256
int mtl_fft_table(const float *table, const int *rev);
#endif
