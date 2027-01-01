/* disk.h -- ExtendRR: a tiny floppy disk, 13 x 13: the sign that a song is in memory (src/mods/keep). It fills from below.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Drawn with whatever each screen has to fill a rectangle with. No state, no player here.
 */
#ifndef UI_DISK_H
#define UI_DISK_H
#include <stdint.h>
#define UI_DISK 13
typedef void (*ui_disk_fill)(void *to, int x, int y, int w, int h, uint16_t c);
/* percent: so much of it in ink, from below; the rest in dim. crossed: a line through it in that colour, 0 = none */
static inline void ui_disk(void *to, ui_disk_fill fill, int x, int y, int percent, uint16_t ink, uint16_t dim, uint16_t crossed)
{
    static const uint16_t ROW[UI_DISK] = {       /* bit 0 = left. The shutter with its slot, the label, a corner that is cut off */
        0x0707, 0x0f47, 0x1f47, 0x1f07, 0x1fff, 0x1fff, 0x1803, 0x1803, 0x1803, 0x1803, 0x1803, 0x1803, 0x1fff };
    int full = percent <= 0 ? 0 : percent >= 100 ? UI_DISK : 1 + percent * (UI_DISK - 1) / 100;
    for (int r = 0; r < UI_DISK; r++) for (int a = 0, b; a < UI_DISK; a = b) {
        int on = ROW[r] >> a & 1;
        for (b = a + 1; b < UI_DISK && (ROW[r] >> b & 1) == on; b++) { }
        if (on) fill(to, x + a, y + r, b - a, 1, r >= UI_DISK - full ? ink : dim);
    }
    for (int i = 0; crossed && i < UI_DISK; i++) fill(to, x + i, y + UI_DISK - 1 - i, 2 - (i == UI_DISK - 1), 1, crossed);
}
#endif
