/* mixer.h -- ExtendRR: public interface of the mixer module (src/mods/mixer, d40).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Channel EQ profiles (DJM-600 style boost to +12 dB, WIDE, PRECISE, SUB, CUSTOM), Beat FX on MIC / AUX, mic peak log.
 */
#ifndef XRR_MIXER_H
#define XRR_MIXER_H

enum { EQP_STOCK, EQP_DJM600, EQP_WIDE_, EQP_PRECISE_, EQP_SUB_, EQP_CUSTOM, EQP_N };      /* the EQ styles, for xrr_mixer_set_eq: 0 and 1 as they always were */
enum { MIX_FX_SWITCH = 0, MIX_FX_MIC = 1, MIX_FX_AUX = 2 };

/* -1: module not running. *eq: 1 DJM600, 0 stock, 2 only the EQ is DJM600 and the ISOLATOR
 * stock, 3 only the ISOLATOR is, 4 another profile, or the decks have two, -1 both parts refused (stock).
 * *fx: MIX_FX_* as the engine stands (SWITCH = whatever the panel switch chose). */
int xrr_mixer_info(int *eq, int *fx);
/* 0 = done. Any thread except the audio thread (the Beat FX choice runs on the message thread). */
int xrr_mixer_set_eq(int profile);               /* both decks. 0 stock, 1 DJM600, the others: EQP_ of eqset.h. The sound is there after 1.8 s, without a click */
int xrr_mixer_eq(int deck);                      /* deck 0/1: the one asked for last; refused: 0, or DJM600 when its isolator alone has it */
int xrr_mixer_set_eq_deck(int who, int profile, const int *custom);      /* one deck, or EQ_BOTH; custom: CUSTOM's places (eqprof.h), NULL = as they were */
const int *xrr_mixer_eq_custom(int deck);        /* CUSTOM's places on that deck, whether it counts or not */
int xrr_mixer_eq_styles(int profile[EQP_N]);     /* what the page EQ style offers, in its order; without the EQ part STOCK and DJM600; -> how many */
const char *xrr_eq_word(int style);              /* what the menu calls it: "STOCK", "+12 DB", "WIDE", "PRECISE", "SUB", "OWN" (eq_style.c) */
float xrr_mixer_iso_gain(int louder, int step);   /* ISOLATOR: a band's gain at knob step 0..255; louder: with DJM600's +12 dB. -1 = not known */
int xrr_mixer_eq_centred(int *isolator);         /* 1 = all six EQ knobs are where every style is flat; isolator: EQ CURVE is on it. 0 = no, or not known */
const char *xrr_mixer_eq_name(void);             /* what counts now: "STOCK", "DJM600", "WIDE", "PRECISE", "SUB", "CUSTOM", or "DJM600 EQ" / "DJM600 ISO" when only half of it is switched. Two styles: "WIDE / SUB". For the menu's thread */
int xrr_mixer_set_fx(int which);
const char *xrr_mixer_fx_name(int which);

#endif
