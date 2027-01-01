/* loud.h -- ExtendRR: how loud a song is, worked out from the waveform that is in memory anyway. See gain.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rekordbox's 3-band waveform has a height for LOW, MID and HIGH, 150 times a second. The mean of their squares over the loud parts (windows
 * of 0.4 s; those 10 dB under the mean do not count, as in the loudness norm) goes with the loudness in LUFS. Measured against ffmpeg's
 * ebur128 on 77 songs: 0.4 dB off as a rule, nine of ten under 1.3 dB, one 5 dB. No player address, no clock, no memory.
 */
#ifndef LOUD_H
#define LOUD_H
#include <stdint.h>
#include "../colorfx/cfx_dsp.h"                  /* cfx_log2 */

#define LOUD_NONE (-100000)
#define LOUD_COMMON (-940)                       /* the middle of those songs: what AUTO brings a song to */
enum { LOUD_WIN = 60, LOUD_LEAST = 25 };         /* entries in a window; fewer windows than that, 10 s: no answer */
#define LOUD_DB 1.3059f                          /* the line through those songs: LUFS = LOUD_DB x (dB of the squares) + LOUD_AT */
#define LOUD_AT (-57.247f)

static inline uint32_t loud_win(const uint8_t *b) { uint32_t s = 0; for (int i = 0; i < 3 * LOUD_WIN; i++) s += (uint32_t)b[i] * b[i]; return s; }
/* b: low, mid, high for each of n entries. -> LUFS x 100, or LOUD_NONE */
static inline int loud_of(const uint8_t *b, uint32_t n)
{
    uint32_t w = n / LOUD_WIN, k = 0; uint64_t all = 0, loud = 0;
    if (!b || w < LOUD_LEAST) return LOUD_NONE;
    for (uint32_t i = 0; i < w; i++) all += loud_win(b + i * 3 * LOUD_WIN);
    if (!all) return LOUD_NONE;
    for (uint32_t i = 0; i < w; i++) { uint32_t s = loud_win(b + i * 3 * LOUD_WIN); if ((uint64_t)s * w * 10 > all) { loud += s; k++; } }
    float mean = (float)loud / ((float)k * LOUD_WIN), v = (LOUD_DB * 3.0103f * cfx_log2(mean + 1) + LOUD_AT) * 100;
    return (int)(v < 0 ? v - .5f : v + .5f);
}
static inline int loud_db(float gain) { return gain > 1e-4f ? (int)(602.06f * cfx_log2(gain) + (gain < 1 ? -.5f : .5f)) : LOUD_NONE; }       /* a factor in dB x 100 */

/* ---- which TRIM, and how far ---- */
struct loud_deck { int lufs, trim; uint8_t heard, silent; };      /* LUFS x 100; what TRIM gives, dB x 100; it is heard; nothing of it is */
#define LOUD_OK 70                               /* so near is the same */
/* one deck is heard and the other is not yet: *deck = that one, and how far its TRIM should go, dB x 100. LOUD_NONE = there is nothing to say */
static inline int loud_ask(const struct loud_deck d[2], int *deck)
{
    int n = d[0].heard && d[1].silent ? 1 : d[1].heard && d[0].silent ? 0 : -1;
    if (n < 0 || d[0].lufs == LOUD_NONE || d[1].lufs == LOUD_NONE || d[0].trim == LOUD_NONE || d[1].trim == LOUD_NONE) return LOUD_NONE;
    *deck = n;
    return d[!n].lufs + d[!n].trim - d[n].lufs - d[n].trim;
}
#endif
