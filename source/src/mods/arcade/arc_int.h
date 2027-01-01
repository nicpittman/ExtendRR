/* arc_int.h -- ExtendRR: RR Arcade, shared by the files that draw (arc_gfx.c, arc_shape.c, arc_sprite.c, arc_text.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE). Games do not include this.
 */
#ifndef XRR_ARC_INT_H
#define XRR_ARC_INT_H
#include <string.h>
#include "arc_gfx.h"
#include "../../ui/ui.h"
#if defined(__ARM_NEON) && defined(__arm__) && !defined(ARC_PLAIN)
#define ARC_NEON                          /* the same pixels as plain C, only sooner: tests/arcade_test.sh arm compares them */
#include <arm_neon.h>
#endif

struct arc_sprite { uint32_t key; int w, h; uint16_t *px; uint8_t *al; };
struct arc_said { float x, y; arc_rgb col; uint8_t size, align, alpha; char t[93]; };      /* full = 0: text waits until the picture is doubled */
#define ARC_SAID 24
#define ARC_ACC 4096
struct arc_canvas {
    uint16_t px[ARC_PX_W * ARC_PX_H];
    /* where the drawing goes: the screen, its small version at the end of px, or a sprite */
    uint16_t *to; uint8_t *al;            /* al: how solid each pixel is, sprites only, else NULL */
    int w, h, x0, y0, x1, y1;             /* its size; the part that may be drawn, x1 and y1 outside */
    float k;                              /* pixels to a unit: 2 or 1 */
    uint8_t full, nsaid, went;            /* went: the picture is in far, not in px */
    uint16_t *far; struct { const uint8_t *px; const uint16_t *pal; int x, y, w, h, high; } film;      /* arc_canvas_far; film.px: a film that waits for arc_film_out */
    int nsprites; uint32_t used;
    struct arc_sprite sprite[ARC_SPRITES];
    struct arc_said said[ARC_SAID];
    float acc[ARC_ACC];                   /* arc_polygon: change of cover, some rows at a time, all 0 in between */
    uint16_t spx[ARC_SPRITE_ROOM]; uint8_t sal[ARC_SPRITE_ROOM];
};

/* ---------------------------------- pixels ----------------------------------
 * RGB565 spread over 32 bits, room above each channel: green 21..26, red 11..15, blue 0..4 */
#define SPREAD 0x07e0f81fu
static inline uint32_t spread(uint16_t c) { return (c | (uint32_t)c << 16) & SPREAD; }
static inline uint16_t pack(uint32_t s) { return (uint16_t)(s | s >> 16); }
static inline uint16_t to565(arc_rgb c) { return (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu)); }
static inline uint16_t mix565(uint16_t under, uint32_t over, unsigned a)      /* over: spread; a 0 .. 32 */
{
    return pack(((spread(under) * (32 - a) + over * a + 0x02008010u) >> 5) & SPREAD);
}
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int sane(float v) { return v > -4000.0f && v < 4000.0f; }        /* NaN: no */
static inline unsigned alpha32(int alpha) { return alpha <= 0 ? 0 : alpha >= 255 ? 32 : (unsigned)(alpha * 33) >> 8; }
static inline int up(float v) { int i = (int)v; return (float)i < v ? i + 1 : i; }           /* the next whole number, |v| < 2^31 */
static inline int down(float v) { int i = (int)v; return (float)i > v ? i - 1 : i; }

void arc_pixel(struct arc_canvas *c, uint16_t *q, uint32_t ink, unsigned a);  /* one pixel of the target, on a sprite with its solidity */
static inline void dab(struct arc_canvas *c, uint16_t *q, uint32_t ink, unsigned a) { if (c->al) arc_pixel(c, q, ink, a); else *q = mix565(*q, ink, a); }
void arc_span(struct arc_canvas *c, int y, int x0, int x1, uint32_t ink, unsigned a);         /* x1 outside; clipped */
void arc_whole(struct arc_canvas *c, uint16_t *to, uint8_t *al, int w, int h, float k);       /* draw there from now on */
void arc_polygon(struct arc_canvas *c, const float *p, int n, arc_rgb col, unsigned a);         /* p in pixels, a 0 .. 32 */
void arc_stroke(struct arc_canvas *c, const float *p, int n, float width, arc_rgb col, unsigned a);      /* a line of n points (2 .. 30) with square ends, or closed when the last is the first; pixels */
void arc_say(struct arc_canvas *c, const struct arc_said *s);
#endif
