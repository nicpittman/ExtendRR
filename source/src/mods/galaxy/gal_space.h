/* gal_space.h -- ExtendRR: GALAXY, dark space with a nebula for each group, as a picture (gal_space.c). Pure code.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GAL_SPACE_H
#define XRR_GAL_SPACE_H
#include "gal_land.h"

#define SPACE_W 200                              /* the light is kept with one point for 32 of the map: 4 pixels when all of it is seen */
#define SPACE_H 86
typedef struct { uint8_t c[SPACE_H + 1][SPACE_W + 1][3]; } gal_space;

/* from where the songs are; rgb: a colour for each song, 0xRRGGBB, that its nebula has around it. 0 = no memory */
int  gal_space_make(gal_space *s, const gal *g, const uint32_t *rgb);
/* px: 800 wide, GV_H rows of it. fast: every fourth row, for a picture that moves */
void gal_space_draw(uint16_t *px, const gal_space *s, const gal_cam *c, int fast);
#endif
