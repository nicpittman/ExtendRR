/* chip_screen.c -- ExtendRR platform: where on the screen the graphics chip may write (see chip.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The chip knows no processes: it writes to the address it is given, whoever has the memory there. So an address on the screen is looked at here and
 * nowhere else, out of what the kernel says of our own plane (fb1) at that moment, and only for the one plane we use: 800 x 480, 16 bit,
 * one picture, not moved. Anything else is refused, also if it might be right.
 *
 * Why what the kernel says is enough, and for how long: the plane's memory belongs to the driver, not to a program. It is made anew only when a mode
 * needs more than there is (mxcfb_set_par of the public 3.0.35 source; on the player it stays 768,000 bytes after the first full screen, MEASURED),
 * and nobody of ours asks for more than 800 x 480. So also an order that comes late still lands in the plane.
 */
#include "chip.h"

#define MEMORY_FROM 0x10000000u              /* i.MX6: where its memory begins; below are the registers of the whole chip */
#define MEMORY_TO   0x90000000u              /* the library takes the first away, and an address with the highest bit would then mean something else */
#define RGBP        0x50424752u              /* "RGBP", the driver's word for RGB565 */
#define LINE        (CHIP_W * 2u)

const char *rrp_chip_screen_no(const struct rrp_chip_screen *s)
{
    const int says = s->red || s->green || s->blue, as_ours = s->red == 0x0b05 && s->green == 0x0506 && s->blue == 0x0005;
    if (s->bits != 16 || (s->nonstd && s->nonstd != RGBP) || (says && !as_ours)) return "the plane has other colours";
    if (s->w != CHIP_W || s->h != CHIP_H) return "the plane is not 800 x 480";
    if (s->all_w != CHIP_W || s->all_h < CHIP_H || s->x || s->y) return "the plane shows another part of its memory";
    if (s->line != LINE) return "the plane's rows are of another length";
    if (s->bytes < LINE * CHIP_H || s->bytes > 0x01000000u) return "the plane's memory has another size";
    if (s->at < MEMORY_FROM || s->at & 4095 || (uint64_t)s->at + s->bytes > MEMORY_TO) return "the plane's memory is at another place";
    return NULL;
}
int rrp_chip_screen_same(const struct rrp_chip_screen *a, const struct rrp_chip_screen *b)
{
    return a->at == b->at && a->bytes == b->bytes && a->line == b->line && a->w == b->w && a->h == b->h && a->all_w == b->all_w && a->all_h == b->all_h &&
        a->x == b->x && a->y == b->y && a->bits == b->bits && a->nonstd == b->nonstd && a->red == b->red && a->green == b->green && a->blue == b->blue;
}
struct g2d_surface rrp_chip_rows(uint32_t at, int from, int to)
{
    return (struct g2d_surface){ .format = G2D_565, .planes = { (int32_t)at }, .top = from, .right = CHIP_W, .bottom = to, .stride = CHIP_W, .width = CHIP_W, .height = CHIP_H };
}
/* The library's rows are in dots, the memory is in bytes: `dot` is what an earlier helper left out, and half of what it wrote was not looked at */
int rrp_chip_inside(const struct g2d_surface *o, uint32_t at, uint32_t bytes)
{
    const uint32_t dot = o->format == G2D_565 ? 2 : o->format == G2D_RGBA ? 4 : 0;
    if (!dot || !o->planes[0] || o->planes[1] || o->planes[2] || o->turn || o->blend) return 0;
    if (o->left < 0 || o->top < 0 || o->right <= o->left || o->bottom <= o->top) return 0;
    if (o->right > o->width || o->bottom > o->height || o->width > o->stride || o->stride > 8192 || o->height > 4096) return 0;
    const uint64_t from = (uint32_t)o->planes[0], row = (uint64_t)(uint32_t)o->stride * dot;       /* 64 bits: nothing here can go round */
    const uint64_t end = from + row * (uint32_t)(o->bottom - 1) + (uint32_t)o->right * dot;
    return !(from & 15) && !(row & 15) && from >= at && end <= (uint64_t)at + bytes;
}
