/* gfx_dots.c -- ExtendRR: pictures for the graphics test, the same work done by the processor, and comparing (see gfx.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Plain C as our own views are written, so that "the processor alone" is what we would do today. Copies are compared dot by dot. Where the
 * chip rounds in its own way (another size) the pictures are squares of one colour, and only the inside of each square counts.
 */
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "gfx.h"
#if defined(__arm__)
static uint32_t clock_us(int which) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263 /* clock_gettime, as in core/xrr_core.c */, which, &t); return (uint32_t)t.s * 1000000u + (uint32_t)t.ns / 1000; }
uint32_t gfx_us(void) { return clock_us(1); }
uint32_t gfx_own_us(void) { return clock_us(3); }
#else
#include <time.h>
static uint32_t clock_us(clockid_t which) { struct timespec t = { 0, 0 }; clock_gettime(which, &t); return (uint32_t)t.tv_sec * 1000000u + (uint32_t)(t.tv_nsec / 1000); }
uint32_t gfx_us(void) { return clock_us(CLOCK_MONOTONIC); }
uint32_t gfx_own_us(void) { return clock_us(CLOCK_THREAD_CPUTIME_ID); }
#endif

uint32_t gd_noise(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
void gd_flat(uint16_t *px, int stride, int w, int h, int side, uint32_t seed)
{
    uint16_t row[64];
    for (int y = 0; y < h; y++) {
        if (y % side == 0) for (int i = 0; i < 64; i++) row[i] = (uint16_t)gd_noise(&seed);
        for (int x = 0; x < w; x++) px[y * stride + x] = row[x / side & 63];
    }
}
void gd_dots(uint16_t *px, int n, uint32_t seed) { for (int i = 0; i < n; i++) px[i] = (uint16_t)gd_noise(&seed); }
void gd_larger(uint16_t *to, const uint16_t *from, int w, int h)
{
    for (int y = 0; y < h; y++) {
        uint32_t *o = (uint32_t *)(void *)(to + y * 2 * w * 2);
        for (int x = 0; x < w; x++) o[x] = from[y * w + x] * 0x10001u;
        memcpy(o + w, o, (size_t)w * 4);
    }
}
int gd_differ(uint16_t a, uint16_t b)
{
    int r = (a >> 11) - (b >> 11), g = (a >> 5 & 63) - (b >> 5 & 63), l = (a & 31) - (b & 31);
    r = r < 0 ? -r : r; g = ((g < 0 ? -g : g) + 1) / 2; l = l < 0 ? -l : l;
    return r > g ? r > l ? r : l : g > l ? g : l;
}
int gd_compare(const uint16_t *a, int as, const uint16_t *b, int bs, int w, int h, int side, int rim)
{
    int most = 0;
    for (int y = 0; y < h; y++) {
        if (side && (y % side < rim || y % side >= side - rim)) continue;
        if (!side && !memcmp(a + y * as, b + y * bs, (size_t)w * 2)) continue;
        for (int x = 0; x < w; x++) {
            if (side && (x % side < rim || x % side >= side - rim)) continue;
            const int d = gd_differ(a[y * as + x], b[y * bs + x]);
            if (d > most) most = d;
        }
    }
    return most;
}
int gd_blocks(const uint16_t *a, const uint16_t *b, uint8_t *map)
{
    int dots = 0;
    memset(map, 0, GD_BW * GD_BH);
    for (int y = 0; y < GX_H; y++, a += GX_W, b += GX_W) {
        if (!memcmp(a, b, GX_W * 2)) continue;
        for (int i = 0; i < GD_BW; i++) {
            int n = 0;
            for (int x = i * 16; x < i * 16 + 16; x++) n += a[x] != b[x];
            if (n) { dots += n; map[y / 16 * GD_BW + i] = 1; }
        }
    }
    return dots;
}
int gd_in_blocks(const struct gw_rect *r, int n, const uint8_t *map)
{
    int dots = 0;
    for (; n > 0; n--, r++)
        for (int j = r->y / 16; j <= (r->y + r->h - 1) / 16 && j < GD_BH; j++)
            for (int i = r->x / 16; i <= (r->x + r->w - 1) / 16 && i < GD_BW; i++) {
                if (!map[j * GD_BW + i]) continue;
                const int x0 = r->x > i * 16 ? r->x : i * 16, x1 = r->x + r->w < i * 16 + 16 ? r->x + r->w : i * 16 + 16;
                const int y0 = r->y > j * 16 ? r->y : j * 16, y1 = r->y + r->h < j * 16 + 16 ? r->y + r->h : j * 16 + 16;
                dots += (x1 - x0) * (y1 - y0);
            }
    return dots;
}
