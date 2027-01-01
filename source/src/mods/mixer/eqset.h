/* eqset.h -- ExtendRR: which coefficient tables the player's channel EQ reads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_EQSET_H
#define XRR_EQSET_H
#include "eqprof.h"

#include "mixer.h"                               /* EQP_STOCK .. */
extern const char *const EQP_NAME[EQP_N];        /* "STOCK" .. "CUSTOM" */
int  eqset_profile(const char *word);            /* eqcurve = <word>; -1 = none of them */

int  eqset_init(void);                           /* checks the player's code and tables, builds DJM600: 0 = ready, -1 = refused, logged */
/* These decks to this profile, custom: the places for EQP_CUSTOM. The sound gets there in EQSET_STEPS small steps (1.8 s),
 * the same way when a new one is asked for on the way. 0 = on its way, -1 = refused and logged. Any thread but the audio thread. */
#define EQ_BOTH 3                                /* who: bit 0 deck 1, bit 1 deck 2 */
int  eqset_go(int who, int profile, const int custom[EQC_N]);
int  eqset_now(int deck);                        /* deck 0/1: the profile asked for last */
int  eqset_from(int profile);                    /* CUSTOM begun at this profile: its EQC_FROM. STOCK's for DJM600 */
int  eqset_two(void);                            /* 1 = each deck can have its own; 0 = eqset_go refuses one deck alone */
int  eqset_apart(void);                          /* 1 = deck 2 has its own now */
int  eqset_ok(void);                             /* 0 = refused: the player's EQ stays its own */
int  eqset_moving(void);
#define EQSET_STEPS   130                        /* on the player a step takes 14 ms: 250 of them took 3.6 s, nobody waited for that (log of test 9) */
#define EQSET_STEP_MS 6                          /* one block of sound is 256 samples, 5.8 ms. A buffer is written again after three steps */

/* For drawing: the step r (0..255) of a band as a profile has it, *top (may be NULL): what full right gives in dB */
int  eqset_row(int profile, const int custom[EQC_N], int band, int r, float out[5], double *top);
float eqset_centre(int profile, const int custom[EQC_N]);     /* Hz: the middle of its MID */
/* Deck 0/1: the knobs as steps 0..255 of HIGH, MID, LOW; *isolator: UTILITY's EQ CURVE is ISOLATOR. 0 = read */
int  eqset_knobs(int deck, int knob[3], int *isolator);

int  eqset_step(void);                           /* the worker's one step (the bench calls it too): 1 = more to come */
#endif
