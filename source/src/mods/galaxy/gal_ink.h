/* gal_ink.h -- ExtendRR: GALAXY, what its pictures are drawn with (gal_ink.c). Pure code; the menu's thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * x and y are points of the map on the screen, 800 x GV_H, which begins at row GV_Y. Colours are 0xRRGGBB. a: 0 .. 32, how much of it.
 */
#ifndef XRR_GAL_INK_H
#define XRR_GAL_INK_H
#include "../../ui/ui.h"
#include "gal_draw.h"

#define INK UI_RGB(8, 11, 17)                    /* under the card: the deep sea */
uint32_t gi_mix(uint32_t a, uint32_t b, unsigned f);         /* f 0 .. 256: share of b */
static inline uint16_t gi_565(uint32_t c) { return UI_RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }
static inline void gi_dot(uint16_t *px, int x, int y, uint32_t c, unsigned a)          /* c over what is there */
{
    if (x < 0 || x >= GV_W || y < 0 || y >= GV_H) return;
    uint16_t *p = px + (y + GV_Y) * GV_W + x;
    const uint32_t d = *p, s = gi_565(c), rb = ((d & 0xf81f) * (32 - a) + (s & 0xf81f) * a) >> 5 & 0xf81f, g = ((d & 0x07e0) * (32 - a) + (s & 0x07e0) * a) >> 5 & 0x07e0;
    *p = (uint16_t)(rb | g);
}
void gi_glow(uint16_t *px, int x, int y, int r, uint32_t c, unsigned a);               /* a soft round light */
void gi_ring(uint16_t *px, int x, int y, int r, uint32_t c);                           /* 2 wide, soft edges */
void gi_line(uint16_t *px, int x0, int y0, int x1, int y1, uint32_t c, unsigned a, int wide);        /* wide: a softer line at each side. Not where gi_keep says */
void gi_words(uint16_t *px, int x, int y, const ui_font *f, const char *t, uint32_t c);              /* over a picture: a soft shadow, then the letters. y: the top of its capitals */
void gi_keep_none(void);                         /* where words will be: no songs and no line there */
void gi_keep(int x, int y, int w, int h);
int  gi_kept(int x, int y);
#endif
