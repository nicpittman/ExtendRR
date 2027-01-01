/* fx_list.c -- ExtendRR: the effects there are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "fx_list.h"
#include "fx_space.h"
#include "fx_tone.h"
#include "fx_gate.h"
#include "fx_color.h"
#include "fx_riser.h"

#define FITS(t) _Static_assert(sizeof(struct t) <= FX_STATE, "FX_STATE")
FITS(fx_st_space); FITS(fx_st_noise); FITS(fx_st_sweep); FITS(fx_st_phone); FITS(fx_st_gate);
FITS(fx_st_trem); FITS(fx_st_jet); FITS(fx_st_crush); FITS(fx_st_vowel); FITS(fx_st_riser);
_Static_assert(HALL_N * HALL_ROOM + 2 * HALL_PRE + 2 * HALL_APS * HALL_AP == FX_LINE, "FX_LINE is what the hall needs");

const struct fx_def FX_LIST[] = {
    { "SPACE", fx_space_begin, fx_space_run, 1, 3, 1, 0, FX_SPACE_PICK, 0, NULL },
    { "NOISE UP", fx_noise_begin, fx_noise_run, 0, 4, 2, 0, FX_NOISE_PICK, 0, fx_noise_far },
    { "FILTER", fx_sweep_begin, fx_sweep_run, 0, 0, 0, 0, NULL, 0, NULL },
    { "PHONE", fx_phone_begin, fx_phone_run, 0, 3, 2, 0, FX_PHONE_PICK, 0, NULL },
    { "TRANS GATE", fx_gate_begin, fx_gate_run, 0, 6, 0, GATE_MANUAL, FX_GATE_PICK, 0, NULL },
    { "TREMOLO", fx_trem_begin, fx_trem_run, 0, 0, 0, 0, NULL, 0, NULL },
    { "JET", fx_jet_begin, fx_jet_run, 0, 2, 0, 0, FX_JET_PICK, 0, NULL },
    { "CRUSH", fx_crush_begin, fx_crush_run, 0, 1, 0, 0, FX_CRUSH_PICK, 0, NULL },
    { "VOWEL", fx_vowel_begin, fx_vowel_run, 0, 2, 0, 0, FX_VOWEL_PICK, 0, NULL },
    { "NOISE RISER", fx_riser_begin, fx_riser_run, 1, 5, 0, 0, FX_RISER_PICK, 1, NULL },
};
const int FX_LIST_N = (int)(sizeof FX_LIST / sizeof *FX_LIST);
_Static_assert(sizeof FX_LIST / sizeof *FX_LIST == FXL_N, "one name for each, in this order");

/* the speed set by hand: what it is at this tempo, and its name */
int fx_speed_top(float bpm) { return fx_gate_top(bpm, 0); }
const char *fx_speed_name(int speed, float bpm)
{
    static const char *const NAME[FX_SPEEDS] = { "1/2", "1/4", "1/8", "1/8 TRIPLET", "1/16", "1/32" };
    int top = fx_speed_top(bpm);
    return NAME[speed < 0 ? 0 : speed < top ? speed : top];
}
float fx_gate_open(int pick, int speed, float beats, float level, float bpm)
{
    return fx_gate_gain(fx_gate_plays(pick, speed, bpm, 0), beats, level, bpm);
}
