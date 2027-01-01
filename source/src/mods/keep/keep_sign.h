/* keep_sign.h -- ExtendRR: the small disk beside a song (src/mods/keep), for whoever draws one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef KEEP_SIGN_H
#define KEEP_SIGN_H
#include "../../ui/disk.h"
#include "keep.h"
void ks_poll(void);                              /* keep.c, every 250 ms: the setting, the titles, the sticks of Deck 3 and 4 */
/* sign: as xrr_keep_sign says it, not 0. White fills it as the copy grows, amber = its stick is out, a red line through it = nothing protects it.
 * That one is white below the line, so that it is seen beside a title; on a red bar the line is white and the disk stays dark */
static inline void ks_disk(void *to, ui_disk_fill fill, int x, int y, int sign, uint16_t white, uint16_t grey, uint16_t amber, uint16_t red)
{
    int out = sign >= KEEP_SIGN_OUT;
    ui_disk(to, fill, x, y, sign == KEEP_SIGN_BARE ? (red == white ? 0 : 100) : sign == KEEP_SIGN_LEFT ? 50 : out ? 100 : sign, out ? amber : white, grey, sign == KEEP_SIGN_BARE ? red : 0);
}
#endif
