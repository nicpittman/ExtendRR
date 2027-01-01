/* gal_space.c -- ExtendRR: GALAXY, dark space with a nebula for each group (gal_space.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each song adds a soft round light in the colour of its group, so a nebula is bright where songs stand close and thin where there are few.
 * Fixed noise makes wisps and dark lanes of it. The picture is worked out once, on a coarse grid; drawing reads that between its points.
 */
#include <stdlib.h>
#include <string.h>
#include "gal_space.h"

static uint32_t reach(const gal *g, const gal_song *s) { const uint32_t r = g->isle[s->isle].gap * 2; return r < 110 ? 110 : r <= 360 ? r : r > 1380 ? 700 : 360 + (r - 360) / 3; }
static int cloud(int x, int y) { return ((int)gal_noise(x, y) * 4 + (int)gal_noise(2 * x + 3100, 2 * y) * 3 + (int)gal_noise(4 * x, 4 * y + 7700) * 2) / 9; }     /* 0 .. 255, mostly near 128 */
static int thread_of(int x, int y) { const int v = 2 * cloud(x, y) - 255; return 255 - (v < 0 ? -v : v); }      /* bright along lines, dark between them */
static uint32_t shine(uint32_t v) { return v * 256 / (v + 256); }            /* never above 255, however many songs there are */

/* the light around the middle of a group: 0 .. 256, at its edge and beyond 0 */
static uint32_t bulge(const gal_isle *o, int x, int y, int part)
{
    const int dx = (x - o->x) * 217 / 256, dy = (y - o->y) * 302 / 256, r = o->r * part / 256, d = (dx * dx + dy * dy) / 64, rr = r * r / 64;
    if (d >= rr || !rr) return 0;
    const uint32_t v = 256u - (uint32_t)((uint32_t)d * 256u / (uint32_t)rr);
    return v * v >> 8;
}
#define P_AT(y, x) (((y) * (SPACE_W + 1) + (x)) * 5)
int gal_space_make(gal_space *s, const gal *g, const uint32_t *rgb)
{
    uint32_t *sum = calloc((SPACE_H + 1) * (SPACE_W + 1), 5 * sizeof *sum);
    if (!sum) return 0;
    for (uint32_t i = 0; i < g->n; i++) {
        const gal_song *q = &g->song[i]; const uint32_t c = rgb[i]; const int r = (int)reach(g, q), rr = r * r / 64, per = 65536 / rr, gap = (int)g->isle[q->isle].gap;
        const uint32_t all = (uint32_t)(gap * gap) * 256 / (uint32_t)(r * r) + 1, much = all > 300 ? 300 : all;        /* the same light for the same share of songs, close or far apart. One alone is a mist, not a ball */
        int x0 = (q->x - r) / 32, x1 = (q->x + r) / 32 + 1, y0 = (q->y - r) / 32, y1 = (q->y + r) / 32 + 1;
        x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > SPACE_W ? SPACE_W : x1; y1 = y1 > SPACE_H ? SPACE_H : y1;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            const int dx = x * 32 - q->x, dy = y * 32 - q->y, d = (dx * dx + dy * dy) / 64;
            if (d >= rr) continue;
            const uint32_t v = 256u - (uint32_t)(d * per >> 8), w = ((v * v >> 8) * much >> 8) + 1; uint32_t *o = sum + P_AT(y, x);
            o[0] += (c >> 16) * w; o[1] += (c >> 8 & 255) * w; o[2] += (c & 255) * w; o[3] += w;
        }
    }
    for (int k = 0; k < g->isles; k++) if (g->isle[k].kind == GI_KNOWN && g->by != GAL_HARMONIC) {
        const gal_isle *o = &g->isle[k]; const int r = o->r * 3 / 2;
        for (int y = (o->y - r) / 32; y <= (o->y + r) / 32; y++) for (int x = (o->x - r) / 32; x <= (o->x + r) / 32; x++) if (x >= 0 && x <= SPACE_W && y >= 0 && y <= SPACE_H) sum[P_AT(y, x) + 4] += bulge(o, x * 32, y * 32, 150);
    }
    if (g->by == GAL_HARMONIC) { const gal_isle o = { .x = GAL_W / 2, .y = GAL_H / 2, .r = 900 }; for (int y = 0; y <= SPACE_H; y++) for (int x = 0; x <= SPACE_W; x++) sum[P_AT(y, x) + 4] = bulge(&o, x * 32, y * 32, 256) * 3 / 2; }
    for (int y = 0; y <= SPACE_H; y++) for (int x = 0; x <= SPACE_W; x++) {
        const uint32_t *o = sum + P_AT(y, x); const int mx = x * 32, my = y * 32;
        const int bx = mx * 3 / 8 + (cloud(mx / 3 + 900, my / 3) - 128) * 2, by = my * 3 / 8 + (cloud(mx / 3, my / 3 + 4100) - 128) * 2;        /* pushed about, so that the wisps curl */
        const int wisp = thread_of(bx * 2, by * 2 + 5000), far = cloud(mx / 5 + 2000, my / 5 + 800) - 118;
        const uint32_t body = 40 + (uint32_t)(wisp * wisp / 255) * 5 / 4, light = shine(o[3] * body >> 8), core = o[4];
        for (int k = 0; k < 3; k++) {
            static const uint8_t DEEP[3] = { 4, 5, 12 }, FAR[3] = { 20, 14, 44 }, HOT[3] = { 255, 226, 190 };
            const uint32_t c = o[3] ? o[k] / o[3] : 0;
            uint32_t v = DEEP[k] + (far > 0 ? (uint32_t)far * FAR[k] / 128 : 0) + c * light * 200 / 65536 + (HOT[k] + c * (o[3] > 63 ? 64 : o[3]) / 64) * core * (90 + (uint32_t)wisp / 3) / (2 * 65536);
            s->c[y][x][k] = (uint8_t)(v > 240 ? 240 : v);
        }
    }
    free(sum);
    return 1;
}

/* Red and blue go through the sums side by side in one word, eight bits and eight behind the point each; green alone. The two lowest bits of
 * a colour are always 0, so that a quarter of a step is whole. No colour is above 240, so the dither's 7.5 carries nothing over */
void gal_space_draw(uint16_t *px, const gal_space *s, const gal_cam *c, int fast)
{
    static const uint8_t D[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const int32_t per = (int32_t)(65536 * 64 / c->z), x0 = (c->x - GV_W * 1024 / c->z) * 2048, y0 = (c->y - GV_H * 1024 / c->z) * 2048;        /* one pixel, in 65536ths of a point of the grid */
    uint32_t rb[SPACE_W + 1], gr[SPACE_W + 1];
    for (int y = 0; y < GV_H; y += fast ? 4 : 1) {
        int32_t at = y0 + y * per; if (at < 0) at = 0;
        int k = at >> 16; uint32_t f = (uint32_t)at >> 8 & 255; if (k > SPACE_H - 1) { k = SPACE_H - 1; f = 255; }
        for (int x = 0; x <= SPACE_W; x++) {
            const uint8_t *a = s->c[k][x], *b = s->c[k + 1][x];
            rb[x] = ((uint32_t)a[0] << 16 | a[2]) * (256 - f) + ((uint32_t)b[0] << 16 | b[2]) * f; gr[x] = a[1] * (256 - f) + b[1] * f;
        }
        uint16_t *o = px + y * GV_W; uint32_t q = 0, g = 0; const uint8_t *d = D[(fast ? y >> 2 : y) & 3];
        const uint32_t e0 = d[0] * 0x800080u, e1 = d[1] * 0x800080u, e2 = d[2] * 0x800080u, e3 = d[3] * 0x800080u;
        at = x0 < 0 ? 0 : x0;
        for (int n = 0; n <= GV_W; n += 4, at += 4 * per) {
            int i = at >> 16; uint32_t e = (uint32_t)at >> 8 & 255; if (i > SPACE_W - 1) { i = SPACE_W - 1; e = 256; }
            const uint32_t nq = (((rb[i] >> 8 & 0xff00ff) * (256 - e) + (rb[i + 1] >> 8 & 0xff00ff) * e)) & 0xfffcfffc, ng = ((gr[i] * (256 - e) + gr[i + 1] * e) >> 8) & 0xfffc;
            if (n) {
                const uint32_t dq = (uint32_t)((int32_t)(nq - q) >> 2), dg = (uint32_t)((int32_t)(ng - g) >> 2);
#define PUT(j, e) do { const uint32_t v = q + (e), w = g + ((e) >> 1 & 0xffff); o[j] = (uint16_t)((v >> 16 & 0xf800) | (w >> 5 & 0x7e0) | (v >> 11 & 31)); q += dq; g += dg; } while (0)
                PUT(0, e0); PUT(1, e1); PUT(2, e2); PUT(3, e3); o += 4;
#undef PUT
            }
            q = nq; g = ng;
        }
        for (int more = 1; fast && more < 4 && y + more < GV_H; more++) memcpy(px + (y + more) * GV_W, px + y * GV_W, GV_W * 2);
    }
}
