/* taptap_draw.h -- ExtendRR: RR Arcade, TAPRR: between its two drawing files. GPL-3.0-or-later. */
#ifndef XRR_TAPTAP_DRAW_H
#define XRR_TAPTAP_DRAW_H
#include "arc_gfx.h"
/* all that lies around the track of the player at cx: heat 0 .. 5, as tap_side has it */
void taptap_world(struct arc_canvas *c, const float *track, float cx, int two, arc_rgb ac, float heat, const struct arc_music *m, uint32_t ms);
#endif
