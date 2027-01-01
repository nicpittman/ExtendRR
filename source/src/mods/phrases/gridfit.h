/* gridfit.h -- ExtendRR: do the lines of a song's beat grid stand where its kicks are?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How it decides stands in gridfit.c. No player, no file, no thread, no memory of its own but the stack.
 */
#ifndef XRR_GRIDFIT_H
#define XRR_GRIDFIT_H
#include <stdint.h>

#define GRID_LIMIT_MS 25                 /* less is not said: the waveform has one value every 6.7 ms, and a flam is heard from about here */
enum { GRID_UNKNOWN,                     /* too few beats with a kick on each: nothing is said */
       GRID_FITS,
       GRID_SHIFTED,                     /* all of it by the same: off_ms */
       GRID_BETWEEN,                     /* the kicks are half way between the lines, in the whole song */
       GRID_PART };                      /* from from_ms on it does not fit (another tempo, a live drummer), elsewhere it does */
struct grid_fit {
    int what, off_ms;                    /* + = the lines are too late, - = too early */
    uint32_t from_ms;
    uint16_t parts, heard, fits;         /* parts of 32 beats; those with a kick on each beat; those where the lines fit. For the log */
};
/* ms: where each beat is; bands: low, mid, high for each of count entries, 150 a second */
void grid_fit(const uint32_t *ms, uint32_t beats, const uint8_t *bands, uint32_t count, struct grid_fit *o);
#endif
