/* fullcheck.h -- ExtendRR: one button that tests the player. What its files share, and what it asks of the two tests it starts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FULLCHECK_H
#define XRR_FULLCHECK_H
#include <stddef.h>
#include <stdint.h>

/* ---- the headroom test and the deck test ask this, if the build has it ----
 * 1 = Full check started you: do not ask first, and leave nothing on the screen when you are done. */
int  xrr_fullcheck_leads(void) __attribute__((weak));
/* What they would show goes to Full check instead, which has the one box: 0 = it does not lead, show it yourself; else what your
 * own box would have answered (1 = it is up, -1 = there is none: a question then means yes). Poll thread. */
struct hr_box; struct dt_show;
int  xrr_fullcheck_headroom(const struct hr_box *b) __attribute__((weak));
int  xrr_fullcheck_decktest(const struct dt_show *d) __attribute__((weak));

/* ---- the answers ---- */
enum { FC_OPEN, FC_GOOD, FC_LOOK };                      /* not tested, good, look at this */
enum { FR_MODS, FR_MEMORY, FR_STICK, FR_SOUND, FR_DECK3, FR_DECK4, FR_KEYS, FR_N };
struct fc_answer { int32_t grade; char text[72]; };      /* in plain words, with the number */
extern const char *const fc_name[FR_N], *const fc_word[3];
void fc_grade(struct fc_answer *a, int grade, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
/* The page as a text for the stick. missing: the keys that did not answer, notes: more lines, each may be "". Returns its length */
int  fc_text(char *out, size_t n, const struct fc_answer a[FR_N], const char *end, const char *missing, const char *notes);

/* ---- how fast the sticks are (fc_stick.c): reads a little of a file that is there anyway, on a thread of its own ---- */
int  fc_stick_start(void);                               /* 0 = begun */
void fc_stick_stop(void);                                /* at the next 64 KB */
int  fc_stick_done(struct fc_answer *a);                 /* 1 = it is finished, *a filled */
int  fc_stick_found(int k, int *usb, int *mb10, int *longest_ms, int *kb);        /* after that, for k = 0, 1: its numbers; 0 = no such stick */

#endif
