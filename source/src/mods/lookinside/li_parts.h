/* li_parts.h -- ExtendRR: Look inside, which parts a file has: where each begins, how long it is, and a name.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef LI_PARTS_H
#define LI_PARTS_H
#include <stdint.h>
#define LI_PARTS 48                              /* of one file; what comes after them has no name */
struct li_part { uint32_t at, len; char name[40]; };      /* "PQTZ: beat grid" */
typedef int (*li_get)(void *who, uint32_t at, void *to, int n);      /* n bytes from at on. -> how many it got, 0 = none or nobody wants them */
/* WAV, AIFF, FLAC, MP3, rekordbox's analysis files; another file has none (0). Reads the few bytes at the head of each part, at most
 * max + 4 times. The parts come in the order of the file. No byte is believed: a wrong length ends the list */
int li_parts(li_get get, void *who, int64_t size, struct li_part *out, int max) __attribute__((weak));
#endif
