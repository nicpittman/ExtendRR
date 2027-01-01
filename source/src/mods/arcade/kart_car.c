/* kart_car.c -- ExtendRR: RR Arcade, RACERR: the race cars, and what comes out of them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The car is three layers of pixels (kart_car_px.c): the body in front, the cabin behind it, the wing. In a bend they
 * move against each other and the car turns. s: units a metre, so the same car does for the player and for the horizon.
 * JOIN: blit() is the one thing the drawing kit has no call for (a picture with a colour table, turned a little, any
 * size, read where it lies: six cars as sprites would need 150 K pixels, the kit has room for 50 K). It draws through
 * arc_int.h and keeps to its rules; it can move to arc_sprite.c as it is.
 */
#include "kart.h"
#include "arc_gfx.h"
#include "arc_int.h"
#include "kart_look.h"

#define F(v) ((float)(v))
#define M (2.35f / 296)                   /* metres to a unit of the drawing: a car is 2.35 m wide */
#define DARK 0x0a0c16
const uint32_t ka_colour[KA_PAINTS] = { ARC_DECK1, ARC_DECK2, 0x5ce6a8, 0xffa53a, 0xff4a4a, 0x8c9cff, 0xfff03c, 0xb43cff, 0xf2f5ff, 0xa6ff2e };
_Static_assert(KA_PAINTS == KA_WHO - 2 + KA_COATS, "a colour for each choice");

/* Some pixels of one row, all of them inside the picture. flat: v stays the same along the row */
static inline __attribute__((always_inline)) void run(uint16_t *o, const uint16_t *end, const uint8_t *px, int w, const uint32_t *pal, int32_t u, int32_t v, int32_t du, int32_t dv, int flat)
{
    const uint8_t *line = px + (v >> 16) * w; unsigned fy = (unsigned)v >> 13 & 7;
    for (int k = 0; o < end; o++, u += du) {
        if (!flat && !(k++ & 3)) { line = px + (v >> 16) * w; fy = (unsigned)v >> 13 & 7; v += 4 * dv; }         /* a tilt is small: four pixels at a time will do */
        const uint8_t *p = line + (u >> 16); uint16_t m, n; memcpy(&m, p, 2); memcpy(&n, p + w, 2);         /* two above, two below */
        if (!(m | n)) continue;
        uint32_t ca = pal[m & 63], cd;
        if ((m & n & 0xc0c0) == 0xc0c0) {                                 /* all four solid: mix only what is different */
            unsigned fx = (unsigned)u >> 13 & 7;
            if ((m & 255) != m >> 8) ca = ((ca * (8 - fx) + pal[m >> 8 & 63] * fx) >> 3) & SPREAD;
            if (m != n) { cd = pal[n & 63]; if ((n & 255) != n >> 8) cd = ((cd * (8 - fx) + pal[n >> 8 & 63] * fx) >> 3) & SPREAD; ca = ((ca * (8 - fy) + cd * fy) >> 3) & SPREAD; }
            *o = pack(ca); continue;
        }
        unsigned fx = (unsigned)u >> 13 & 7, fa = (8 - fx) * (8 - fy) * (m >> 6 & 3), fb = fx * (8 - fy) * (m >> 14), fd = (8 - fx) * fy * (n >> 6 & 3), fe = fx * fy * (n >> 14), rest = 192 - fa - fb - fd - fe;      /* 64 parts, each solid by thirds: colour already weighed, so no division */
        uint32_t cb = pal[m >> 8 & 63], ce = pal[n >> 8 & 63], u5 = spread(*o); cd = pal[n & 63];
        unsigned red = (ca >> 11 & 31) * fa + (cb >> 11 & 31) * fb + (cd >> 11 & 31) * fd + (ce >> 11 & 31) * fe + (u5 >> 11 & 31) * rest, blue = (ca & 31) * fa + (cb & 31) * fb + (cd & 31) * fd + (ce & 31) * fe + (u5 & 31) * rest, green = (ca >> 21) * fa + (cb >> 21) * fb + (cd >> 21) * fd + (ce >> 21) * fe + (u5 >> 21) * rest;
        *o = (uint16_t)(((red * 341 + 32768) >> 16) << 11 | ((green * 341 + 32768) >> 16) << 5 | ((blue * 341 + 32768) >> 16));      /* / 192 */
    }
}
/* The same with the nearest pixel, for a quarter of the time: the picture's edges are soft already, only what lies behind them is mixed in */
static __attribute__((noinline)) void run_near(uint16_t *o, const uint16_t *end, const uint8_t *px, int w, const uint32_t *pal, const uint16_t *plain, int32_t u, int32_t v, int32_t du, int32_t dv)
{
    u += 32768; v += 32768;
    while (o < end) {
        const uint8_t *line = px + (v >> 16) * w; const uint16_t *stop = dv && end - o > 4 ? o + 4 : end; v += 4 * dv;
        for (; o < stop; o++, u += du) {
            unsigned m = line[u >> 16]; if (m < 64) continue;
            if (m >= 192) *o = plain[m & 63]; else *o = pack(((pal[m & 63] * (m >> 6) * 11 + spread(*o) * (32 - (m >> 6) * 11)) >> 5) & SPREAD);
        }
    }
}
static __attribute__((noinline)) void run_flat(uint16_t *o, const uint16_t *end, const uint8_t *px, int w, const uint32_t *pal, int32_t u, int32_t v, int32_t du) { run(o, end, px, w, pal, u, v, du, 0, 1); }
static __attribute__((noinline)) void run_tilt(uint16_t *o, const uint16_t *end, const uint8_t *px, int w, const uint32_t *pal, int32_t u, int32_t v, int32_t du, int32_t dv) { run(o, end, px, w, pal, u, v, du, dv, 0); }

/* From which step on, and up to which, a + n * d is 0 .. most - 1 */
static void within(int32_t a, int32_t d, int32_t most, int *from, int *to)
{
    int lo, hi;
    if (d == 0) { if (a < 0 || a >= most) *to = 0; return; }
    if (d > 0) { lo = a >= 0 ? 0 : (-a + d - 1) / d; hi = a >= most ? 0 : (most - 1 - a) / d + 1; }
    else { lo = a < most ? 0 : (a - most) / -d + 1; hi = a < 0 ? 0 : a / -d + 1; }
    *from = imax(*from, lo); *to = imin(*to, hi);
}

/* cx, by: the screen pixel where the middle of the car touches the road; z: screen pixels to a pixel of the picture; wide: squeezed (spinning);
 * tilt: how far a pixel to the right goes down; dx: moved to the right, in units of the drawing */
static void blit(struct arc_canvas *c, const struct ka_shot *t, const uint32_t *pal, const uint16_t *plain, float cx, float by, float z, float wide, float tilt, float dx, float scale)
{
    float left = (F(t->x) / 16 - 160 + dx) * scale, top = (F(t->y) / 16 - 190) * scale, zx = z * wide, x0 = cx + left * zx, x1 = x0 + F(t->w) * zx, sag = (x0 - cx < 0 ? cx - x0 : x0 - cx) + F(t->w) * zx; sag *= tilt < 0 ? -tilt : tilt;
    if (!(z > .05f && z < 8 && wide > .1f) || !sane(cx) || !sane(by) || !sane(x0) || !sane(x1) || !sane(top * z)) return;
    int i0 = imax(down(x0), c->x0), i1 = imin(up(x1), c->x1), j0 = imax(down(by + top * z - sag), c->y0), j1 = imin(up(by + (top + F(t->h)) * z + sag), c->y1); const uint8_t *px = ka_car_px + t->at;
    int32_t du = (int32_t)(65536 / zx), dv = (int32_t)(-tilt * 65536 / z), u0 = (int32_t)(((F(i0) + .5f - x0) / zx - .5f) * 65536); float at = by + (F(i0) + .5f - cx) * tilt;
    for (int j = j0; j < j1; j++) {
        int32_t v = (int32_t)(((F(j) + .5f - at) / z - top - .5f) * 65536); int from = 0, to = i1 - i0; uint16_t *o = c->to + j * c->w + i0;
        within(u0, du, (t->w - 1) << 16, &from, &to); within(v, dv, (t->h - 1) << 16, &from, &to);
        if (from >= to) continue;
        if (plain) run_near(o + from, o + to, px, t->w, pal, plain, u0 + from * du, v + from * dv, du, dv); else if (dv == 0) run_flat(o + from, o + to, px, t->w, pal, u0 + from * du, v, du); else run_tilt(o + from, o + to, px, t->w, pal, u0 + from * du, v + from * dv, du, dv);
    }
}

void ka_look(struct arc_canvas *c, int who, int coat, float x, float y, float s, float lean, float turn, int how)
{
    static const char *const NO[KA_WHO] = { "1", "2", "88", "33", "7", "0" };
    static const uint8_t SHOT[4][3] = { { 1, 0, 2 }, { 4, 3, 5 }, { 6, 6, 6 }, { 7, 7, 7 } };        /* cabin, body, wing; far away all in one */
    static const float SCALE[4] = { .66f, .33f, .165f, .0825f }, GO[3] = { 11, 0, 5 };
    float px = s * M * c->k, spin = arc_cos(turn), yaw = arc_clamp(lean, -1, 1) + arc_sin(turn) * 1.4f, wide = .45f + .55f * (spin < 0 ? -spin : spin), tilt = lean < .12f && lean > -.12f ? 0 : arc_clamp(lean, -1.3f, 1.3f) * -.045f, u = s * M; uint32_t pal[64]; uint16_t plain[64];
    int far = px > .33f ? 0 : px > .165f ? 1 : px > .0825f ? 2 : 3; float z = px / SCALE[far], mist = arc_clamp(.55f - s / 16, 0, .4f); const uint16_t *paint = ka_paint[how & KL_BRAKE ? 1 : 0][coat]; uint32_t night = spread(to565(0x10142a));
    if (c->al || !(s > 0)) return;
    for (int i = 0; i < 64; i++) { unsigned m = (unsigned)(mist * 32); pal[i] = ((spread(paint[i]) * (32 - m) + night * m) >> 5) & SPREAD; plain[i] = pack(pal[i]); }            /* far ones sink into the night */
    arc_oval(c, x, y - 1 * u, 150 * u * wide, 11 * u, 0x000000, 170);
    if (s > 4) arc_glow(c, x, y + 1 * u, 176 * u * wide, 24 * u, ka_colour[coat], how & KL_BOOST ? 190 : 110);
    for (int i = 0; i < (far < 2 ? 3 : 1); i++) blit(c, &ka_shots[SHOT[far][i]], pal, how & KL_SMOOTH ? 0 : plain, x * c->k, y * c->k, z, wide, tilt, far < 2 ? yaw * GO[i] : 0, SCALE[far]);
    if (px > .12f && spin > .5f) arc_word(c, x, y - 62.5f * u, 15 * u, ARC_MID, NO[who], DARK, 255, 0);
    if (how & KL_BRAKE && s > 6) for (int i = -1; i < 2; i += 2) arc_glow(c, x + F(i) * 71 * u * wide, y - 63 * u + F(i) * 71 * u * tilt, 46 * u, 20 * u, 0xff2840, 150);
}

/* From the exhausts, f: 0 .. 1. A soft flame around a white one */
void ka_flame(struct arc_canvas *c, float x, float y, float s, float f, float beat)
{
    float u = s * M;
    for (int i = -1; i < 2; i += 2) {
        float at = x + F(i) * 31.5f * u, l = (30 + 30 * f + 9 * arc_sin(beat * 6 + F(i) * .2f)) * u, y0 = y - 27 * u; static const arc_rgb COL[3] = { 0xff6a1e, 0xffbe3c, 0xfffae0 }; static const float W[3] = { 9, 6, 3 }, L[3] = { 1, .72f, .42f };
        if (s > 6) arc_glow(c, at, y0 + l * .4f, 24 * u, l * .7f, 0xff7a20, 120);
        for (int j = 0; j < 3; j++) { float w = W[j] * u, e = y0 + l * L[j]; const float q[] = { at - w * .7f, y0, at - w, y0 + l * L[j] * .25f, at, e, at + w, y0 + l * L[j] * .25f, at + w * .7f, y0 }; arc_poly(c, q, 5, COL[j], 170 + j * 40); }
    }
}
/* From the outer rear wheel, side -1 or 1: grey, and wider the older it is */
void ka_smoke(struct arc_canvas *c, float x, float y, float s, int side, float beat)
{
    for (int i = 0; i < 3; i++) { float t = beat * 3 + F(i) / 3, l = t - F((int)t), r = (.12f + .24f * l) * s; arc_shadow(c, x + F(side) * (1.05f + .7f * l) * s, y - (.12f + .3f * l) * s, r * 1.3f, r, 0x9aa6c8, (int)(170 * (1 - l) * (l < .15f ? l / .15f : 1))); }
}
