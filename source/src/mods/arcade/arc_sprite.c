/* arc_sprite.c -- ExtendRR: RR Arcade, small pictures that are painted once and copied after that.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_int.h"

const struct arc_sprite *arc_sprite(struct arc_canvas *c, uint32_t key, float w, float h, arc_paint_fn paint, int arg)
{
    for (int i = 0; i < c->nsprites; i++) if (c->sprite[i].key == key) return &c->sprite[i];
    if (c->al || c->nsprites == ARC_SPRITES || !(w > 0 && w <= ARC_W && h > 0 && h <= ARC_H)) return NULL;      /* al: not from inside a paint() */
    int pw = up(w * c->k), ph = up(h * c->k); uint32_t n = (uint32_t)(pw * ph);
    if (n > ARC_SPRITE_ROOM - c->used) return NULL;
    struct arc_sprite *s = &c->sprite[c->nsprites++];
    *s = (struct arc_sprite){ key, pw, ph, c->spx + c->used, c->sal + c->used };
    c->used += n;
    memset(s->px, 0, n * 2); memset(s->al, 0, n);
    uint16_t *to = c->to; int cw = c->w, ch = c->h, x0 = c->x0, y0 = c->y0, x1 = c->x1, y1 = c->y1;
    arc_whole(c, s->px, s->al, pw, ph, c->k);
    paint(c, arg);
    arc_whole(c, to, NULL, cw, ch, c->k);
    c->x0 = x0; c->y0 = y0; c->x1 = x1; c->y1 = y1;
    return s;
}
void arc_put(struct arc_canvas *c, const struct arc_sprite *s, float x, float y, int alpha, int how)
{
    x *= c->k; y *= c->k;
    unsigned a = alpha32(alpha);
    if (!s || !sane(x) || !sane(y) || !a || c->al) return;
    int left = down(x - (float)s->w / 2 + 0.5f), top = down(y - (float)s->h / 2 + 0.5f), i0 = imax(c->x0 - left, 0), i1 = imin(c->x1 - left, s->w), step = how & ARC_FLIP ? -1 : 1, white = how & ARC_WHITE;
    if (i0 >= i1) return;
    int plain = step > 0 && a == 32 && !white;
    for (int j = imax(c->y0 - top, 0), e = imin(c->y1 - top, s->h); j < e; j++) {
        int from = j * s->w + (step > 0 ? i0 : s->w - 1 - i0); uint16_t *o = c->to + (top + j) * c->w + left + i0;
        int i = i0;
#ifdef ARC_NEON
        if (step > 0 && !white) for (; i + 8 <= i1; i += 8, from += 8, o += 8) {      /* eight at a time: none, a copy, or each by its own solidity */
            uint32_t two[2]; memcpy(two, s->al + from, 8);
            if (!(two[0] | two[1])) continue;
            uint16x8_t p = vld1q_u16(s->px + from);
            if ((two[0] & two[1]) != 0xffffffffu || a != 32) {
                const uint16x8_t low = vdupq_n_u16(31), mid = vdupq_n_u16(63); uint16x8_t u = vld1q_u16(o), f = vrshrq_n_u16(vmull_u8(vld1_u8(s->al + from), vdup_n_u8((uint8_t)a)), 8), n = vsubq_u16(vdupq_n_u16(32), f);
                uint16x8_t r = vrshrq_n_u16(vmlaq_u16(vmulq_u16(vshrq_n_u16(p, 11), f), vshrq_n_u16(u, 11), n), 5), g = vrshrq_n_u16(vmlaq_u16(vmulq_u16(vandq_u16(vshrq_n_u16(p, 5), mid), f), vandq_u16(vshrq_n_u16(u, 5), mid), n), 5);
                p = vsliq_n_u16(vsliq_n_u16(vrshrq_n_u16(vmlaq_u16(vmulq_u16(vandq_u16(p, low), f), vandq_u16(u, low), n), 5), g, 5), r, 11);
            }
            vst1q_u16(o, p);
        }
#endif
        for (; i < i1; i++, from += step, o++) {
            unsigned v = s->al[from]; uint32_t four;
            if (plain && i + 4 <= i1 && (v == 0 || v == 255)) {     /* four alike: nothing, or a copy */
                memcpy(&four, s->al + from, 4);
                if (four == 0 || four == 0xffffffffu) { if (four) memcpy(o, s->px + from, 8); i += 3; from += 3; o += 3; continue; }
            }
            if (!v) continue;
            if (v == 255 && a == 32) *o = white ? 0xffff : s->px[from];
            else *o = mix565(*o, white ? SPREAD : spread(s->px[from]), (v * a + 128) >> 8);
        }
    }
}
/* the colour of four pixels, each counted by its solidity */
void arc_put_zoom(struct arc_canvas *c, const struct arc_sprite *s, float x, float y, float zoom, int alpha, int how)
{
    x *= c->k; y *= c->k;
    unsigned a = alpha32(alpha);
    if (!s || !sane(x) || !sane(y) || !a || c->al || !(zoom >= 0.1f && zoom <= 8)) return;
    float w = (float)s->w * zoom, h = (float)s->h * zoom, left = x - w / 2, top = y - h / 2; int32_t step = (int32_t)(65536 / zoom);
    int i0 = imax(down(left), c->x0), i1 = imin(up(left + w), c->x1), j0 = imax(down(top), c->y0), j1 = imin(up(top + h), c->y1);
    for (int j = j0; j < j1; j++) {
        int32_t v = (int32_t)((((float)j + 0.5f - top) / zoom - 0.5f) * 65536), u = (int32_t)((((float)i0 + 0.5f - left) / zoom - 0.5f) * 65536);
        int vy = v >> 16; unsigned fy = (unsigned)v >> 13 & 7; uint16_t *o = c->to + j * c->w + i0;
        for (int i = i0; i < i1; i++, o++, u += step) {
            int ux = u >> 16; unsigned fx = (unsigned)u >> 13 & 7, sum = 0, rb = 0, g = 0;
            if (ux >= 0 && vy >= 0 && ux + 1 < s->w && vy + 1 < s->h) {      /* all four there: nothing to draw, or all solid */
                int at = vy * s->w + (how & ARC_FLIP ? s->w - 1 - ux : ux), to = how & ARC_FLIP ? -1 : 1; const uint8_t *l = s->al + at; const uint16_t *p = s->px + at;
                if (!(l[0] | l[to] | l[s->w] | l[s->w + to])) continue;
                if ((l[0] & l[to] & l[s->w] & l[s->w + to]) == 255 && !(how & ARC_WHITE)) {
                    uint32_t top = ((spread(p[0]) * (8 - fx) + spread(p[to]) * fx) >> 3) & SPREAD, bottom = ((spread(p[s->w]) * (8 - fx) + spread(p[s->w + to]) * fx) >> 3) & SPREAD;
                    top = ((top * (8 - fy) + bottom * fy) >> 3) & SPREAD;
                    *o = a == 32 ? pack(top) : mix565(*o, top, a);
                    continue;
                }
            }
            for (int k = 0; k < 4; k++) {
                int xx = ux + (k & 1), yy = vy + (k >> 1);
                if ((unsigned)xx >= (unsigned)s->w || (unsigned)yy >= (unsigned)s->h) continue;
                int at = yy * s->w + (how & ARC_FLIP ? s->w - 1 - xx : xx); unsigned p = s->px[at], f = ((k & 1 ? fx : 8 - fx) * (k >> 1 ? fy : 8 - fy) * s->al[at] + 127) / 255;
                sum += f; rb += (p & 0xf81fu) * f; g += (p >> 5 & 63u) * f;      /* sum: 64 when all four are solid */
            }
            if (!sum) continue;
            uint32_t ink = how & ARC_WHITE ? SPREAD : sum == 64 ? (rb >> 6 & 0xf81fu) | (g >> 6) << 21 : ((rb >> 11) / sum) << 11 | (rb & 0x7ffu) / sum | (g / sum) << 21;
            *o = mix565(*o, ink & SPREAD, (sum * a + 32) >> 6);
        }
    }
}
