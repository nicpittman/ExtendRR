/* fx_list.h -- ExtendRR: the effects there are (see fx_core.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_LIST_H
#define XRR_FX_LIST_H
#include "fx_core.h"

enum { FXL_SPACE, FXL_NOISE_UP, FXL_SWEEP, FXL_PHONE, FXL_TRANS_GATE, FXL_TREMOLO, FXL_JET, FXL_CRUSH, FXL_VOWEL, FXL_RISER, FXL_N };
extern const struct fx_def FX_LIST[];
extern const int FX_LIST_N;
int fx_speed_top(float bpm);              /* the speed set by hand (fx_def.manual): the fastest at this tempo, */
const char *fx_speed_name(int speed, float bpm);        /* and what a speed is called there */
#define FX_SPEED_FIRST 2                 /* 1/8 */
float fx_gate_open(int pick, int speed, float beats, float level, float bpm);        /* TRANS GATE, to draw it: how far open it is there, 0 .. 1 */
#endif
