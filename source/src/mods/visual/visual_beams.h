/* visual_beams.h -- ExtendRR: the visualiser, the parts of a laser show.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A beam, the head it comes from, a sheet of light in smoke, and the row that puts them together: each on its own, so another show
 * is only another step function (visual_lasers.c, visual_party.c). Places are in the 400 x 240 picture.
 *
 * Seven bits of a place in b.full[0] are the beams' cores, the eighth says whose. half[8], half[9]: each deck's glow, half[10]: the sheet;
 * after vis_beams_join() half[8] is all light and half[9] whose colour. b.full[1] is free. l->a[BM_SMOKE] is how far the smoke has drifted. All of it is added up: where beams cross it is brighter.
 */
#ifndef VISUAL_BEAMS_H
#define VISUAL_BEAMS_H
#include "visual_int.h"
enum { BM_SMOKE = 1, BM_CLOCK = 4 };      /* l->a[]: the smoke, and a slow clock (about 200 s for one time around) */
#define BM_D2 128                         /* own: deck 2's; 0 = deck 1's */

void vis_beams_start(struct vis_priv *p);
void vis_beams_clear(struct vis_priv *p, const struct feel *f);                       /* a new picture; the smoke drifts on */
void vis_beam(struct vis_priv *p, float x, float y, float turns, float len, float light, float w0, float w1, int own);       /* turns: from straight up, to the right; w0, w1: how wide at its head and at its end */
void vis_beam_head(struct vis_priv *p, float x, float y, float light, int own);       /* a point, the smoke lit around it, a long flat streak */
void vis_beam_rays(const struct vis_priv *p, const struct sig *g, uint8_t rays[256], float base, float amp);
void vis_beam_sky(struct vis_priv *p, float x, float y, const uint8_t rays[256], float light, float open, float lean, float height);      /* a sheet from there over our heads, rays[]: light by angle */
void vis_beam_colours(struct vis_priv *p, const px_t main[2], px_t sky);              /* deck 1's, deck 2's, the sheet's: one clean colour each, white in a core */
void vis_beams_join(struct vis_priv *p);                                               /* after the last beam of a picture, before its rows */
void vis_beams_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h, int floor);     /* below `floor` the ground shines a little */
float vis_heard(const struct sig *g, int band, int ago);                              /* a band so many entries ago, 0 .. 1 */
#endif
