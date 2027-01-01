/* gal_land.h -- ExtendRR: GALAXY, sea, coast and land as a picture (gal_land.c). Pure code.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GAL_LAND_H
#define XRR_GAL_LAND_H
#include "gal.h"

#define LAND_W 400                               /* the land is kept with one number for 16 of the map: 2 pixels when all of it is seen */
#define LAND_H 172
#define TINT_W 100                               /* and its colour with one for 64 */
#define TINT_H 43
typedef struct {
    uint8_t h[LAND_H + 1][LAND_W + 1];           /* below COAST: sea */
    uint8_t l[LAND_H + 1][LAND_W + 1];           /* how light the land is there: hills, lit from the upper left */
    uint8_t tint[TINT_H + 1][TINT_W + 1][3];
} gal_land;
#define COAST 64

int  gal_land_shape(gal_land *l, const gal *g);  /* from where the songs are; 0 = no memory */
/* rgb: a colour for each song, 0xRRGGBB. glow 1: they are light on dark land; 0: the land takes the colour of its songs */
int  gal_land_tint(gal_land *l, const gal *g, const uint32_t *rgb, int glow);
/* px: 800 wide, GV_H rows of it. fast: every second pixel, for a picture that moves */
void gal_land_draw(uint16_t *px, const gal_land *l, const gal_cam *c, int fast);
#endif
