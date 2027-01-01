/* visual_gfx.c -- ExtendRR: the visualiser, tables, lines and light.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Everything here draws into the scenes' 400 x 240 picture and keeps inside it whatever the
 * arguments are. No C library mathematics: the tables are worked out here, so the pictures do not
 * depend on the player's libm.
 */
#include "visual_int.h"

/* ---------------------------------- tables ---------------------------------- */
float vis_sqrt(float v)
{
    union { float f; uint32_t u; } x = { v };
    if (!(v > 1e-12f)) return 0;
    x.u = (x.u >> 1) + 0x1fbb67aeu;                            /* half the exponent: within 4 % */
    x.f = 0.5f * (x.f + v / x.f); x.f = 0.5f * (x.f + v / x.f);
    return x.f;
}
float vis_atan2(float y, float x)
{
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, big = ax > ay ? ax : ay, q, a;
    if (!(big > 1e-9f)) return 0;
    q = (ax > ay ? ay : ax) / big;
    a = q * (0.1591546f + q * q * (-0.0527330f + q * q * (0.0281600f - q * q * 0.0095950f)));      /* turns, 0 .. 1/8 */
    if (ay > ax) a = 0.25f - a;
    if (x < 0) a = 0.5f - a;
    return y < 0 ? 1.0f - a : a;
}
px_t vis_hsv(float h, float s, float v)
{
    float c[3];
    for (int i = 0; i < 3; i++) {
        float x = ffrac(h + (i == 0 ? 0.0f : i == 1 ? 2.0f / 3 : 1.0f / 3)) * 6.0f;
        x = x > 3 ? x - 3 : 3 - x;                             /* 3 at the channel's own hue */
        c[i] = v * (1 - s + s * f01(x - 1)) * 255.0f;
    }
    return RGB((int)c[0], (int)c[1], (int)c[2]);
}
void vis_tables(struct vis_priv *p)
{
    for (int i = 0; i <= SIN_N; i++) {
        float a = (float)(i % (SIN_N / 2)) * 3.14159265f / (float)(SIN_N / 2), x = a > 1.57079633f ? 3.14159265f - a : a, x2 = x * x;
        float s = x * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72 * (1 - x2 / 110)))));
        p->sin_q14[i] = (int16_t)((i / (SIN_N / 2)) & 1 ? -(int)(s * 16384 + 0.5f) : (int)(s * 16384 + 0.5f));
    }
    for (int y = 0; y < POLAR_H; y++)
        for (int x = 0; x < LW / 2; x++) {                     /* x, y: away from the middle */
            float fx = (float)x + 0.5f, fy = (float)y + 0.5f;
            p->polar[y][x][0] = (uint16_t)(vis_sqrt(fx * fx + fy * fy) * 64.0f);
            p->polar[y][x][1] = (uint16_t)(vis_atan2(fy, fx) * 65536.0f);                          /* a quarter turn = 16384 */
        }
}

/* ----------------------------------- light ---------------------------------- */
void vis_line(px_t *fb, float x0, float y0, float x1, float y1, float width, px_t c)
{
    float dx = x1 - x0, dy = y1 - y0, half = width * 0.5f + 0.5f;
    if (!(x0 > -400 && x0 < 800 && x1 > -400 && x1 < 800 && y0 > -400 && y0 < 640 && y1 > -400 && y1 < 640)) return;
    int steep = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx);
    if (steep) { float s = x0; x0 = y0; y0 = s; s = x1; x1 = y1; y1 = s; s = dx; dx = dy; dy = s; }
    if (dx < 0) { float s = x0; x0 = x1; x1 = s; s = y0; y0 = y1; y1 = s; dx = -dx; dy = -dy; }
    float k = dx > 0.001f ? dy / dx : 0; int along = steep ? LH : LW, across = steep ? LW : LH;
    half *= vis_sqrt(1 + k * k);                               /* as thick on a slope as along an axis */
    int a = imax((int)(x0 + 0.5f), 0), b = imin((int)(x1 + 0.5f), along - 1);
    float y = y0 + ((float)a - x0) * k;
    if (dx <= 0.001f) y = y0;
    for (; a <= b; a++, y += k) {
        int from = (int)(y - half + 1), to = (int)(y + half);
        if (from < 0) from = 0;
        for (int j = from; j <= to && j < across; j++) {
            float d = (float)j - y, w = half - (d < 0 ? -d : d);
            if (w <= 0) continue;
            px_t *q = steep ? fb + a * LW + j : fb + j * LW + a;
            *q = px_max(*q, w >= 1 ? c : px_mul(c, (unsigned)(w * 256)));      /* not the sum: joints and crossings keep their colour */
        }
    }
}
static int box(float x, float y, float r, int *b)              /* the pixels a circle can touch; 0 = none */
{
    if (!(x > -2000 && x < 2000 && y > -2000 && y < 2000 && r > 0.1f)) return 0;
    if (r > 400) r = 400;
    b[0] = imax((int)(x - r), 0); b[1] = imin((int)(x + r + 1), LW - 1); b[2] = imax((int)(y - r), 0); b[3] = imin((int)(y + r + 1), LH - 1);
    return b[0] <= b[1] && b[2] <= b[3];
}
void vis_blob(px_t *fb, float x, float y, float r, px_t c)
{
    int b[4];
    if (!box(x, y, r, b)) return;
    float k = 256.0f / (r * r);
    for (int j = b[2]; j <= b[3]; j++) {
        float dy = (float)j - y; int i = b[0];
        int32_t base = (int32_t)(256.0f - dy * dy * k);
        if (base <= 0) continue;
        for (px_t *q = fb + j * LW + i; i <= b[1]; i++, q++) {
            float dx = (float)i - x; int32_t w = base - (int32_t)(dx * dx * k);
            if (w > 0) *q = px_add(*q, px_mul(c, (unsigned)(w * w) >> 8));
        }
    }
}
void vis_disc(px_t *fb, float x, float y, float r, px_t c, unsigned cover)
{
    int b[4];
    if (!box(x, y, r + 1, b)) return;
    float in = (r - 1) * (r - 1), k = 256.0f / ((r + 1) * (r + 1) - (r > 1 ? in : 0));
    for (int j = b[2]; j <= b[3]; j++)
        for (int i = b[0]; i <= b[1]; i++) {
            float dx = (float)i - x, dy = (float)j - y; int w = 256 - (int)((dx * dx + dy * dy - (r > 1 ? in : 0)) * k);
            if (w > 0) fb[j * LW + i] = px_mix(fb[j * LW + i], c, (unsigned)imin(w, 256) * cover >> 8);
        }
}
