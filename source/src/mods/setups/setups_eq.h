/* setups_eq.h -- ExtendRR: the channel EQ in a profile, where one word is not enough (setups_eq.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For setups.c: menu thread only. The row EQ style has a choice for each style. From SU_EQ on they are two styles, or OWN with its
 * borders: each such state gets a number the first time it is met, and keeps it until power off.
 */
#ifndef XRR_SETUPS_EQ_H
#define XRR_SETUPS_EQ_H
#include <stddef.h>

#define SU_EQ      100                           /* more than there are styles; below SU_RAW */
#define SU_EQ_MOST 150
#define SU_EQ_TEXT 64                            /* the longest text, "own 180 800 2500 precise / ...", has 53 */

int  su_eq_now(int k);                           /* how the EQ is: k (what the menu's row says) when that is all of it */
int  su_eq_read(const char *v);                  /* the value of a line "eq_style = ", in small letters; -1 = no such state: the row's words decide */
int  su_eq_text(int k, char *o, size_t n);       /* as it stands in the file; 0 = no such state */
void su_eq_say(int k, char *o, size_t n);        /* as the page names it: "OWN 180-2500 / PRECISE" */
int  su_eq_may(int k);                           /* 1 = it can be set now, and nothing else has to change for it */
int  su_eq_put(int k);                           /* 0 = the player has it, both decks */

/* The state itself, for the tests: ten letters and an end */
#define SU_EQ_RAW 11
int  su_eq_raw(char raw[SU_EQ_RAW]);             /* 1 = two styles, or OWN; 0 = the row's own word says it, or it is not known */
int  su_eq_parse(const char *v, char raw[SU_EQ_RAW]);
void su_eq_words(const char *raw, char *o, size_t n);

#endif
