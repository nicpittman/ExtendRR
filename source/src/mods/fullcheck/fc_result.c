/* fc_result.c -- ExtendRR: Full check, its answers in plain words (see fullcheck.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The page on the screen, the lines in the log and the file on the stick all say the same words, from here.
 */
#include "../../core/xrr.h"
#include "fullcheck.h"
#include "../../core/features.h"

XRR_MAY_LACK(xrr_test_head);           /* core/features.h */

const char *const fc_name[FR_N] = { "Mods", "Memory", "Stick", "Sound", "3 decks", "4 decks", "Keys" };
const char *const fc_word[3] = { "NOT TESTED", "GOOD", "LOOK AT THIS" };

void fc_grade(struct fc_answer *a, int grade, const char *fmt, ...)
{
    va_list ap;
    memset(a, 0, sizeof *a);                     /* the box compares it as bytes */
    a->grade = grade;
    va_start(ap, fmt); vsnprintf(a->text, sizeof a->text, fmt, ap); va_end(ap);
}

static void add(char *out, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void add(char *out, size_t n, const char *fmt, ...)
{
    size_t at = strlen(out);
    va_list ap;
    if (at + 1 >= n) return;
    va_start(ap, fmt); vsnprintf(out + at, n - at, fmt, ap); va_end(ap);
}
int fc_text(char *out, size_t n, const struct fc_answer a[FR_N], const char *end, const char *missing, const char *notes)
{
    out[0] = 0;
    add(out, n, XRR_PRODUCT " %s: Full check, %s\n", XRR_BUILD, end);
    if (xrr_test_head) add(out, n, "Test mode %s\n", xrr_test_head());
    add(out, n, "\n");
    for (int i = 0; i < FR_N; i++) add(out, n, "%-8s  %-12s  %s\n", fc_name[i], fc_word[a[i].grade], a[i].text);
    if (missing[0]) add(out, n, "\nNot answered or skipped:\n%s\n", missing);
    if (notes[0]) add(out, n, "\n%s", notes);
    add(out, n, "\nThe numbers are in the log: FULLCHECK, HEADROOM and DECKTEST. No song names are in this file.\n");
    return (int)strlen(out);
}
