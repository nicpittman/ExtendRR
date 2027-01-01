/* visual_fx.c -- ExtendRR: the visualiser, the effects a held pad puts on the picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * They work on the finished small picture, before the glow and the flash limit, so that limit holds for them too.
 * The scene's own picture stays as it is: a scene that feeds on its last picture never sees an effect. The result goes
 * into the other of the two buffers, which every scene paints completely next time.
 */
#include "visual_int.h"

/* Everything bright flies outwards from the middle and leaves a trail. */
static void burst(struct vis_priv *p, const px_t *pic, px_t *out)
{
    float node[MESH_W * MESH_H][2];
    if (!p->bursting) { memcpy(p->burst, pic, sizeof p->burst); p->bursting = 1; }
    for (int y = 0; y < MESH_H; y++)
        for (int x = 0; x < MESH_W; x++) {
            float *n = node[y * MESH_W + x], dx = (float)(x * 16 - LW / 2), dy = (float)(y * 16 - LH / 2);
            n[0] = LW / 2 + dx * 0.93f - dy * 0.012f; n[1] = LH / 2 + dy * 0.93f + dx * 0.012f;
        }
    vis_warp(p->burst, out, node, 240, 240);
    for (int i = 0; i < LW * LH; i++) out[i] = px_max(out[i], pic[i]);
    memcpy(p->burst, out, sizeof p->burst);
}
/* The top left quarter, four times. */
static void mirror(const px_t *pic, px_t *out)                /* pic may be out */
{
    for (int y = 0; y < LH / 2; y++) {
        px_t *o = out + y * LW; const px_t *q = pic + y * LW;
        for (int x = 0; x < LW / 2; x++) o[x] = o[LW - 1 - x] = q[x];
        memcpy(out + (LH - 1 - y) * LW, o, LW * sizeof *o);
    }
}
static void colour(const px_t *pic, px_t *out)                 /* red, green, blue -> green, blue, red */
{
    for (int i = 0; i < LW * LH; i++) out[i] = (pic[i] << 8 & 0xffff00u) | pic[i] >> 16;
}

/* Pads can be hammered, so effects change at most six times a second: no more than three flashes, whatever their colour
 * (the limit in visual_post.c only knows brightness). A tap in between is not lost, it comes when its turn is. */
unsigned vis_fx_now(struct vis_priv *p, unsigned asked)
{
    float since = p->m.t - p->fx_t;
    p->fx_seen |= asked & 15;
    if (since >= 0 && since < 0.17f && p->fx_t > 0) return p->fx;
    if (p->fx_seen != p->fx) { p->fx = p->fx_seen; p->fx_t = p->m.t; }
    p->fx_seen = 0;
    return p->fx;
}

void vis_effects(struct vis_priv *p, unsigned fx)
{
    const px_t *pic = p->fb[p->cur]; px_t *out = p->fb[p->cur ^ 1];
    if (fx & VIS_FX_BURST) { burst(p, pic, out); pic = out; } else p->bursting = 0;
    if (fx & VIS_FX_MIRROR) { mirror(pic, out); pic = out; }
    if (fx & VIS_FX_COLOUR) { colour(pic, out); pic = out; }
    p->pic = pic;
}
