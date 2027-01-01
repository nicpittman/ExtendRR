/* eqprof.h -- ExtendRR: the channel EQ's profiles as coefficient tables (WIDE, PRECISE, SUB, CUSTOM).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Pure math, no rbp access, no libm. A table is the player's: 256 knob steps of 5 floats {b0 b1 b2 a1 a2} at 44.1 kHz,
 * as in eq600.h. How the player made its own (CALC 2026-12-23, all 768 steps within 0.004 dB): turned left, a band's
 * poles stay where they are and only its zeros move; turned right it is the mirror image. So a band is a corner (or a
 * centre) and a Q, the same for every step, and a knob that turns never moves the poles while it cuts. The profiles
 * keep that law and the player's own gain at each step, with other corners and Qs.
 */
#ifndef XRR_EQPROF_H
#define XRR_EQPROF_H
#include <stddef.h>
#include <stdint.h>
#include "eq600.h"

#define EQP_FLOATS (EQ600_ROWS * 5)
#define EQP_ALL    (3 * EQP_FLOATS)              /* HIGH, MID, LOW: the order of EQ600_HI .. EQ600_LOW */

typedef struct { float f, q; } eqp_band;         /* LOW: up to f, HIGH: from f (3 dB down there with Q 0.7), MID: around f */
typedef struct { eqp_band band[3]; } eqp_shape;
extern const eqp_shape EQP_PLAYER, EQP_WIDE, EQP_PRECISE, EQP_SUB;

/* CUSTOM: another profile with its three frequencies moved. Each is a place in a list; FROM: 0 PLAYER, 1 WIDE, 2 PRECISE, 3 SUB */
enum { EQC_LOW, EQC_MID, EQC_HIGH, EQC_FROM, EQC_N };
extern const uint8_t EQC_BAND[];                 /* LOW, MID, HIGH: EQ600_LOW .. */
int  eqc_count(int what);
int  eqc_value(int what, int k);                 /* Hz; EQC_FROM: k itself */
int  eqc_nearest(int what, int v);               /* the place in the list nearest to v */
void eqc_start(int from, int k[EQC_N]);          /* the places at which CUSTOM is that profile, to the bit */
void eqc_shape(const int k[EQC_N], eqp_shape *s);
void eqc_middle(int k[EQC_N]);                   /* MID to the middle between the two borders, as every profile but SUB has it */

/* One step of a band: db below 0 cuts, above 0 boosts, 0 = exactly flat (b = a). */
void eqp_row(int band, float f, float q, double db, float out[5]);
/* The gain the player gives a band at step r of its own table t: at 0 Hz, the centre, or half the sampling rate. */
double eqp_player_db(int band, const float *t, int r);

/* All three tables of a shape. stock: the player's HIGH, MID and LOW tables. The knobs keep the player's gains, full left
 * included. *top: what full right gives, +6 dB or less: with all three knobs right no shape may be louder than the player
 * with all three right (+8.6 dB). 0 = done; -1 = refused, why says it (out is then undefined). */
double eqp_cap(const eqp_shape *s, const float *const stock[3]);          /* *top / 6; 0 = no such shape */
void eqp_step(const eqp_shape *s, double cap, int band, const float *stock, int r, float out[5]);
int  eqp_build(const eqp_shape *s, const float *const stock[3], float *out, double *top, char *why, size_t n);

/* |H| of rows in dB, for drawing and for the checks above: v[i] = 1 - cos w of point i. */
void eqp_points(int n, float from, float to, float *v);      /* n frequencies, evenly spaced in octaves */
float eqp_db(const float *const *row, int rows, float v);

#endif
