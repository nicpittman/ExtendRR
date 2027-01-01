/* bars_draw.h -- ExtendRR: bar numbers and bar lines in the player's waveform window (bars_draw.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BARS_DRAW_H
#define BARS_DRAW_H
#include <stdint.h>

#define BARS_W 536                        /* the window: both decks, RGB565 */
#define BARS_H 268

struct bars_deck {
    const uint8_t *beat;                  /* per waveform entry: the beat of the bar that starts there, 1..4, or 0 */
    uint32_t n;                           /* entries */
    float zoom;                           /* entries per column */
    int32_t from;                         /* column 0 shows column "from" of the whole track; < 0 = before its start */
    int32_t head;                         /* the playhead's column */
};
struct bars_count {                       /* bars before an entry, kept from frame to frame; one for each deck, zeroed */
    const uint8_t *beat; uint32_t n, at, bars, total, span; int age;
};
/* deck 0 / 1. Returns how many numbers it wrote. */
int bars_draw(uint16_t *px, int deck, const struct bars_deck *b, struct bars_count *c);
#endif
