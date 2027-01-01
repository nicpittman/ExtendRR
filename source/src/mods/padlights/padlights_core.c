/* padlights_core.c -- ExtendRR: the pad light show, which pads are lit. See padlights_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "padlights_core.h"
#define ONE_FLASH (65536 / 8)                    /* of a beat */
#define WHITE 0xffffffu

static unsigned figure(unsigned turn, unsigned bar_no, unsigned half)      /* half: half beats since the "one", 0..7 */
{
    static const uint8_t BOUNCE[8] = { 1, 2, 4, 8, 4, 2, 1, 2 }, PAIRS[2] = { 9, 6 }, SPARK[16] = { 1, 4, 2, 8, 5, 2, 8, 1, 4, 10, 1, 8, 2, 4, 9, 2 };
    switch (turn) {
    case 0:  return 1u << (half & 3);                                      /* runs, twice a bar */
    case 1:  return BOUNCE[half];                                          /* there and back */
    case 2:  return PAIRS[half & 1];                                       /* outside, inside */
    case 3:  return SPARK[(half + 5 * bar_no) & 15];                       /* here and there */
    default: return half < 6 ? (2u << half / 2) - 1 : half == 6 ? 15 : 0;  /* fills up to the next bar */
    }
}
unsigned padl_pattern(int mode, int64_t beat_q16, unsigned bar, int mirror, uint32_t *colour)
{
    static const uint32_t COLOUR[4] = { 0xff2000, 0xffb000, 0x00ff40, 0x2060ff };
    if (mode == PADL_OFF || bar < 1 || bar > 4) return 0;
    uint32_t frac = (uint32_t)(beat_q16 & 65535), beat = bar - 1, half = beat * 2 + (frac >> 15);
    int64_t first = (beat_q16 >> 16) - beat;                               /* the "one" of this bar; before the first beat it is below 0 */
    unsigned bar_no = (unsigned)((first + 4096) / 4), m;
    int flash = mode >= PADL_SHOW && !(bar_no & 3) && !beat && frac < ONE_FLASH;        /* where the bar that fills up ends */
    if (mode == PADL_BEAT) m = frac < 49152 ? 1u << beat : 0;           /* pad 1 to 4, a gap between two beats */
    else {
        m = mode == PADL_CHASE ? figure(0, 0, half) : figure((bar_no & 3) == 3 ? 4 : bar_no / 4 % 4, bar_no, half);      /* every fourth bar fills up; then the next figure */
        if (flash) m = 15;
        if (mirror) m = (m & 1) << 3 | (m & 2) << 1 | (m & 4) >> 1 | (m & 8) >> 3;
    }
    for (int p = 0; colour && p < 4; p++) colour[p] = mode == PADL_COLOUR && !flash ? COLOUR[(p + bar_no / 4) & 3] : WHITE;
    return m;
}
