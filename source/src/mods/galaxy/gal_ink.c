/* gal_ink.c -- ExtendRR: GALAXY, what its pictures are drawn with (gal_ink.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "gal_ink.h"

uint32_t gi_mix(uint32_t a, uint32_t b, unsigned f)
{
    return ((((a & 0xff00ff) * (256 - f) + (b & 0xff00ff) * f) >> 8) & 0xff00ff) | ((((a & 0xff00) * (256 - f) + (b & 0xff00) * f) >> 8) & 0xff00);
}
void gi_glow(uint16_t *px, int x, int y, int r, uint32_t c, unsigned a)
{
    const int rr = r * r; const unsigned per = (32u << 16) / (unsigned)rr + 1;
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const int d = i * i + j * j; if (d < rr) { const unsigned q = (unsigned)(rr - d) * per >> 16; gi_dot(px, x + i, y + j, c, q * q * a >> 10); } }
}
void gi_ring(uint16_t *px, int x, int y, int r, uint32_t c)
{
    for (int j = -r - 1; j <= r + 1; j++) for (int i = -r - 1; i <= r + 1; i++) {
        const int d = (int)gal_root((uint32_t)(i * i + j * j) * 256) - r * 16 + 8, e = d < 0 ? -d : d;
        if (e < 24) gi_dot(px, x + i, y + j, c, e < 10 ? 32 : (unsigned)(24 - e) * 32 / 14);
    }
}
#define MASK_W 100
static uint8_t g_mask[GV_H / 8 + 1][MASK_W + 1];
void gi_keep_none(void) { memset(g_mask, 0, sizeof g_mask); }
void gi_keep(int x, int y, int w, int h) { for (int j = y / 8; j <= (y + h) / 8; j++) for (int i = x / 8; i <= (x + w) / 8; i++) if (i >= 0 && i <= MASK_W && j >= 0 && j <= GV_H / 8) g_mask[j][i] = 1; }
int gi_kept(int x, int y) { x = x < 0 ? 0 : x / 8; y = y < 0 ? 0 : y / 8; return g_mask[y > GV_H / 8 ? GV_H / 8 : y][x > MASK_W ? MASK_W : x]; }
void gi_line(uint16_t *px, int x0, int y0, int x1, int y1, uint32_t c, unsigned a, int wide)
{
    const int dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
    for (int k = 0; k <= n; k++) {
        const int u = n ? x0 * 256 + dx * 256 / n * k : x0 * 256, w = n ? y0 * 256 + dy * 256 / n * k : y0 * 256;
        if (gi_kept(u >> 8, w >> 8)) continue;
        const int flat = ax >= ay, m = flat ? w : u, i = m >> 8; const unsigned f = (unsigned)m & 255;
        for (int s = 0; s < 2 + 2 * wide; s++) {
            const int o = i - wide + s; const unsigned b = !wide ? s ? f : 256 - f : s == 0 ? (256 - f) / 3 : s == 3 ? f / 3 : s == 1 ? 256 - f + f / 3 : f + (256 - f) / 3;
            if (flat) gi_dot(px, u >> 8, o, c, b * a >> 8); else gi_dot(px, o, w >> 8, c, b * a >> 8);
        }
    }
}
#define TEXT_W 300
#define TEXT_H 27
void gi_words(uint16_t *px, int x, int y, const ui_font *f, const char *t, uint32_t c)
{
    static uint16_t b[TEXT_H][TEXT_W]; const ui_surface s = { b[0], TEXT_W, TEXT_H }; int w = ui_text_w(f, t) + 6; const int h = f->h + 6 > TEXT_H ? TEXT_H : f->h + 6;
    if (w > TEXT_W) w = TEXT_W;
    for (int j = 0; j < h; j++) memset(b[j], 0, (size_t)w * 2);
#ifdef UI_SEEN                                    /* Studio's tests: the last word is not there any more */
    void ui_seen_fill(const ui_surface *, int, int, int, int);
    ui_seen_fill(&s, 0, 0, TEXT_W, TEXT_H);
#endif
    ui_text(&s, 3, 3, f, t, 0xffff, 0);
    const uint32_t ink = gi_565(c), irb = ink & 0xf81f, ig = ink & 0x07e0; static const uint32_t DARK = 0x03040a;
    const uint32_t drb = gi_565(DARK) & 0xf81f, dg = gi_565(DARK) & 0x07e0; const int x0 = x - 3, i0 = x0 < 0 ? -x0 : 0, i1 = x0 + w > GV_W ? GV_W - x0 : w;
    for (int j = 0; j < h; j++) {
        const int yy = y - 3 + j; if (yy < 0 || yy >= GV_H) continue;
        const uint16_t *u = b[j ? j - 1 : 0], *m = b[j], *o = b[j + 1 < h ? j + 1 : j]; uint16_t *p = px + (yy + GV_Y) * GV_W + x0;
        unsigned l = 0, q = (u[0] & 31u) + (m[0] & 31u) + (o[0] & 31u);          /* l, q, n: three columns side by side, each three high */
        for (int i = 0; i < w; i++) {
            const unsigned n = i + 1 < w ? (u[i + 1] & 31u) + (m[i + 1] & 31u) + (o[i + 1] & 31u) : 0, a = l + q + n, me = m[i] & 31u; l = q; q = n;
            if (a < 4 || i < i0 || i >= i1) continue;          /* with ink of its own a is at least that, but for the faintest */
            uint32_t d = p[i];
            if (me < 31) { const unsigned k = a / 4 > 25 ? 25 : a / 4; d = (((d & 0xf81f) * (32 - k) + drb * k) >> 5 & 0xf81f) | (((d & 0x07e0) * (32 - k) + dg * k) >> 5 & 0x07e0); }
            if (me) { const unsigned k = me + (me > 15); d = (((d & 0xf81f) * (32 - k) + irb * k) >> 5 & 0xf81f) | (((d & 0x07e0) * (32 - k) + ig * k) >> 5 & 0x07e0); }
            p[i] = (uint16_t)d;
        }
    }
}
