/* vis_text.h -- ExtendRR: VJ View's lettering over a picture, for the movies too. Colours are 0x00RRGGBB.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_VIS_TEXT_H
#define XRR_VIS_TEXT_H
#include <stdint.h>

typedef uint32_t px_t;
#define RGB(r, g, b) ((px_t)(r) << 16 | (px_t)(g) << 8 | (px_t)(b))

static inline int   imin(int a, int b) { return a < b ? a : b; }
static inline int   imax(int a, int b) { return a > b ? a : b; }
static inline int   iclamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void vis_write(uint16_t *px, int x, int y, const char *t, int cell, px_t c, unsigned light);      /* cell: pixels from dot to dot; light 0 .. 256 */
int  vis_text_w(const char *t, int cell);

#endif
