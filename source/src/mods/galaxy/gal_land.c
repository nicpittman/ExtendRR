/* gal_land.c -- ExtendRR: GALAXY, sea, coast and land as a picture (gal_land.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Land is where songs are: each adds a soft round dot, as wide as the songs of its island are apart, and where the sum is high enough it is
 * dry. A little fixed noise makes coasts of circles. The picture reads that between its points, so a coast is sharp at every size.
 */
#include <stdlib.h>
#include <string.h>
#include "gal_land.h"

#define DRY 130u                                 /* of the sum: a dot alone has 255 in its middle */

static uint32_t reach(const gal *g, const gal_song *s)       /* how wide the dot of a song is, on the map */
{
    const uint32_t r = g->isle[s->isle].gap * 19 / 10;
    return r < 56 ? 56 : r > 330 ? 330 : r;
}
int gal_land_shape(gal_land *l, const gal *g)
{
    uint16_t *sum = calloc((LAND_H + 1) * (LAND_W + 1), sizeof *sum);
    if (!sum) return 0;
    for (uint32_t i = 0; i < g->n; i++) {
        const gal_song *s = &g->song[i]; const int r = (int)reach(g, s), rr = r * r / 256, per = 65536 / (rr ? rr : 1);
        int x0 = (s->x - r) / 16, x1 = (s->x + r) / 16 + 1, y0 = (s->y - r) / 16, y1 = (s->y + r) / 16 + 1;
        x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > LAND_W ? LAND_W : x1; y1 = y1 > LAND_H ? LAND_H : y1;
        for (int y = y0; y <= y1; y++) {
            const int dy = y * 16 - s->y; uint16_t *o = sum + y * (LAND_W + 1);
            for (int x = x0; x <= x1; x++) {
                const int dx = x * 16 - s->x, d = (dx * dx + dy * dy) / 256;
                if (d >= rr) continue;
                const uint32_t v = 256u - (uint32_t)(d * per >> 8), w = v * v >> 8;
                if (o[x] < 65000) o[x] = (uint16_t)(o[x] + (w > 255 ? 255 : w));
            }
        }
    }
    for (int y = 0; y <= LAND_H; y++) for (int x = 0; x <= LAND_W; x++) {
        const uint32_t v = sum[y * (LAND_W + 1) + x]; int h = v < DRY ? (int)(v * COAST / DRY) : COAST + (int)((v - DRY) * 150 / (v - DRY + 420));
        if (h > 14) h += ((int)gal_noise(x * 22, y * 22) - 128) * 30 / 128 + ((int)gal_noise(x * 60 + 5000, y * 60) - 128) * 12 / 128;        /* coasts, bays, hills */
        l->h[y][x] = (uint8_t)(h < 0 ? 0 : h > 255 ? 255 : h);
    }
    for (int y = 0; y <= LAND_H; y++) for (int x = 0; x <= LAND_W; x++) {
        const int a = l->h[y][x], b = l->h[y ? y - 1 : 0][x ? x - 1 : 0]; int v = 92 + (a - COAST) / 3 + (a - b) * 5;
        l->l[y][x] = (uint8_t)(v < 40 ? 40 : v > 235 ? 235 : v);
    }
    free(sum);
    return 1;
}
#define T_AT(y, x) (((y) * (TINT_W + 1) + (x)) * 4)
int gal_land_tint(gal_land *l, const gal *g, const uint32_t *rgb, int glow)
{
    static const uint8_t BASE[3] = { 68, 82, 102 };
    uint32_t *sum = calloc((TINT_H + 1) * (TINT_W + 1), 4 * sizeof *sum);
    if (!sum) return 0;
    for (uint32_t i = 0; i < g->n; i++) {
        const gal_song *s = &g->song[i]; const uint32_t c = rgb[i]; if (glow && !c) continue;
        const int r = (int)reach(g, s) + 90, rr = r * r / 256, per = 65536 / rr;
        int x0 = (s->x - r) / 64, x1 = (s->x + r) / 64 + 1, y0 = (s->y - r) / 64, y1 = (s->y + r) / 64 + 1;
        x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > TINT_W ? TINT_W : x1; y1 = y1 > TINT_H ? TINT_H : y1;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            const int dx = x * 64 - s->x, dy = y * 64 - s->y, d = (dx * dx + dy * dy) / 256;
            if (d >= rr) continue;
            const uint32_t w = 256u - (uint32_t)(d * per >> 8); uint32_t *o = sum + T_AT(y, x);
            o[0] += (c >> 16) * w; o[1] += (c >> 8 & 255) * w; o[2] += (c & 255) * w; o[3] += w;
        }
    }
    for (int y = 0; y <= TINT_H; y++) for (int x = 0; x <= TINT_W; x++) {
        const uint32_t *o = sum + T_AT(y, x);
        for (int k = 0; k < 3; k++) {
            uint32_t v = BASE[k];
            if (glow) v += (o[k] >> 8) * 130 / ((o[k] >> 8) + 260); else if (o[3]) v = (v + 2 * (o[k] / o[3])) / 3;
            l->tint[y][x][k] = (uint8_t)(v > 255 ? 255 : v);
        }
    }
    free(sum);
    return 1;
}

static uint32_t mix3(const uint8_t a[3], const uint8_t b[3], int f) { uint32_t v = 0; for (int k = 0; k < 3; k++) v = v << 8 | (uint32_t)(a[k] + (b[k] - a[k]) * f / 64); return v; }
static void seas(uint32_t sea[COAST + 8])        /* deep to shallow, two depth lines, the coast */
{
    static const uint8_t DEEP[3] = { 6, 9, 15 }, SHALLOW[3] = { 20, 31, 46 }, LINE[3] = { 34, 47, 66 }, SHORE[3] = { 150, 168, 190 };
    for (int h = 0; h < COAST; h++) sea[h] = mix3(DEEP, SHALLOW, h);
    sea[24] = sea[25] = mix3(DEEP, LINE, 40); sea[44] = sea[45] = mix3(DEEP, LINE, 60);
    for (int k = 0; k < 8; k++) sea[COAST + k] = mix3(LINE, SHORE, k < 2 ? 34 : k < 5 ? 48 : 30);
}
static const uint8_t DITHER[4][4] = { { 0, 4, 1, 5 }, { 6, 2, 7, 3 }, { 1, 5, 0, 4 }, { 7, 3, 6, 2 } };
/* No colour here is above 235 before the dither's 7: nothing to cut off */
static inline uint16_t pack(uint32_t r, uint32_t g, uint32_t b, uint32_t d) { return (uint16_t)((r + d) >> 3 << 11 | (g + (d >> 1)) >> 2 << 5 | (b + d) >> 3); }
/* The whole map: 800 x 344 points, so what happens for each of them counts. The sea is ready made for each height and dither; the
 * colour of the land changes slowly and is worked out for every fourth point only, its light and its coast for every one. */
void gal_land_draw(uint16_t *px, const gal_land *l, const gal_cam *c, int fast)
{
    uint32_t sea[COAST + 8]; uint16_t wet[COAST + 8][8], h[LAND_W + 2], v[LAND_W + 2], t[3][TINT_W + 2];
    const int step = fast ? 2 : 1; const int32_t per = (int32_t)(65536 * 128 / c->z) * step;         /* one pixel, in 65536ths of a place of the land */
    const int32_t x0 = (c->x - GV_W * 1024 / c->z) * 4096, y0 = (c->y - GV_H * 1024 / c->z) * 4096;
    seas(sea);
    for (int k = 0; k < COAST + 8; k++) for (uint32_t d = 0; d < 8; d++) wet[k][d] = pack(sea[k] >> 16, sea[k] >> 8 & 255, sea[k] & 255, d);
    for (int y = 0; y < GV_H; y += step) {
        int32_t at = y0 + y / step * per; if (at < 0) at = 0;
        int k = at >> 16; uint32_t f = (uint32_t)at >> 8 & 255; if (k > LAND_H - 1) { k = LAND_H - 1; f = 255; }
        for (int x = 0; x <= LAND_W; x++) { h[x] = (uint16_t)(l->h[k][x] * (256 - f) + l->h[k + 1][x] * f); v[x] = (uint16_t)(l->l[k][x] * (256 - f) + l->l[k + 1][x] * f); }
        k = at >> 18; f = (uint32_t)at >> 10 & 255; if (k > TINT_H - 1) { k = TINT_H - 1; f = 255; }
        for (int x = 0; x <= TINT_W; x++) for (int j = 0; j < 3; j++) t[j][x] = (uint16_t)(l->tint[k][x][j] * (256 - f) + l->tint[k + 1][x][j] * f);
        uint16_t *o = px + y * GV_W; const uint8_t *di = DITHER[y / step & 3]; uint32_t r = 0, g = 0, b = 0; at = x0 < 0 ? 0 : x0;
        for (int n = 0; n < GV_W / step; n++, at += per) {
            int i = at >> 16; uint32_t e = (uint32_t)at >> 8 & 255; if (i > LAND_W - 1) { i = LAND_W - 1; e = 255; }
            if (!(n & 3)) {
                int q = at >> 18; uint32_t u = (uint32_t)at >> 10 & 255; if (q > TINT_W - 1) { q = TINT_W - 1; u = 255; }
                r = (t[0][q] * (256 - u) + t[0][q + 1] * u) >> 16; g = (t[1][q] * (256 - u) + t[1][q + 1] * u) >> 16; b = (t[2][q] * (256 - u) + t[2][q + 1] * u) >> 16;
            }
            const uint32_t a = (h[i] * (256 - e) + h[i + 1] * e) >> 16, d = di[n & 3]; uint16_t p;
            if (a < COAST + 8) p = wet[a][d];
            else { const uint32_t w = (v[i] * (256 - e) + v[i + 1] * e) >> 16; p = pack(r * w >> 8, g * w >> 8, b * w >> 8, d); }
            if (fast) o[2 * n] = o[2 * n + 1] = p; else o[n] = p;
        }
        if (fast) memcpy(o + GV_W, o, GV_W * 2);
    }
}
