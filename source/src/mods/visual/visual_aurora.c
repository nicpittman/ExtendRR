/* visual_aurora.c -- ExtendRR: the visualiser, scene AURORA: northern lights over a lake. Also what shows when nothing plays.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With no music it is slow and dark: easy on the eyes and the screen between two tracks. With music those lights
 * give way to three curtains for each deck, and the track's own waveform runs through them from right to left, now in the
 * middle: the lows are the tall front one, the mids the second, the highs the one far behind. A drop makes them reach
 * up, the lake moves with the lows and the stars with the highs.
 */
#include "visual_int.h"

#define SHORE 168

/* one column of light, two pixels wide: sharp below, fading upwards */
static void beam(px_t *to, int x, int foot_y, int tall, px_t c)
{
    int down = 65536 / tall, left = 65536;                    /* no division per row: this CPU has none */
    for (int j = 0; j < tall + 5; j++) {
        int y = foot_y + 5 - j, l = j < 5 ? j * 50 : left >> 8;
        if (j >= 5) left -= down;
        if (y >= SHORE) continue;
        if (y < 0) break;
        l = l * l >> 8;
        px_t *o = to + y * LW + x, a = px_mul(c, (unsigned)l); o[0] = px_add(o[0], a); o[1] = px_add(o[1], a);
    }
}
static void calm(struct vis_priv *p, px_t *to, float light)
{
    static const px_t CURTAIN[3] = { RGB(30, 200, 150), RGB(50, 130, 220), RGB(130, 60, 200) }; float t = p->m.t;
    for (int k = 0; k < 3; k++) {
        float f = (float)k;
        for (int x = 0; x < LW; x += 2) {                     /* soft: every other column will do */
            float u = (float)x / LW + 0.13f * fsin(p, t * 0.011f + f * 0.31f + (float)x * 0.0011f);
            float foot = 104 - 17 * f + 20 * fsin(p, u * 1.3f + t * 0.017f + f * 0.4f) + 8 * fsin(p, u * 3.1f - t * 0.023f);
            float glow = 0.5f + 0.5f * fsin(p, u * 1.9f + t * 0.013f * (f + 1) + f * 0.27f), ray = 0.72f + 0.28f * fsin(p, u * 23 + 0.6f * fsin(p, t * 0.05f + u * 4));
            beam(to, x, (int)foot, (int)(56 + 34 * ray), px_mul(CURTAIN[k], (unsigned)(150 * glow * glow * ray * light)));
        }
    }
}
/* one deck's three curtains; deck 2's hang the other way round, so two decks cross */
static void curtains(struct vis_priv *p, px_t *to, int d)
{
    const struct mus *m = &p->m; const struct sig *g = &m->d[d]; float t = m->t * 1.6f + p->dance, w = fsmooth(g->w) * (0.55f + 0.45f * m->share[d]), side = (float)d * 0.43f;
    const px_t tone[3] = { g->main, d ? g->hot : px_mix(g->hot, RGB(40, 230, 140), 150), px_mix(g->deep, g->accent, 90) };      /* deck 1 keeps the green of the quiet sky */
    if (w <= 0.01f) return;
    for (int k = 2; k >= 0; k--) {                            /* the far one first */
        float f = (float)k; const uint8_t *band = g->win[k];
        for (int x = 0; x < LW; x += 2) {
            int e = BACK + (x - LW / 2) * 2, far = x < LW / 2 ? LW / 2 - x : x - LW / 2;
            float v = (float)(band[e - 5] + 2 * band[e - 2] + 2 * band[e + 1] + 2 * band[e + 4] + band[e + 7]) / 2040.0f;      /* soft: single entries would show as grain */
            float u = (float)(d ? LW - x : x) / LW + 0.13f * fsin(p, t * 0.011f + f * 0.31f + side + (float)x * 0.0011f), now = far < 48 ? 1 - (float)far / 48 : 0;
            float foot = 106 - 19 * f + 18 * fsin(p, u * 1.3f + t * 0.017f + f * 0.4f + side) + 8 * fsin(p, u * 3.1f - t * 0.023f) - 6 * g->build;
            float glow = 0.5f + 0.5f * fsin(p, u * 1.9f + t * 0.013f * (f + 1) + f * 0.27f + side), ray = 0.8f + 0.2f * fsin(p, u * 23 + 0.6f * fsin(p, t * 0.05f + u * 4));
            float light = (34 + 40 * glow + (150 + 40 * now) * v * (0.55f + 0.45f * glow)) * ray * w;
            beam(to, x, (int)foot, (int)(44 + 16 * ray + (62 - 12 * f) * v + 34 * g->drop), px_mul(tone[k], (unsigned)fclamp(light, 0, 256)));
        }
    }
}

static void sky(struct vis_priv *p, px_t *to, int live)
{
    const struct mus *m = &p->m; float t = m->t, w = live ? fsmooth(m->w) : 0;
    int16_t hill[LW]; int stars = (int)(150 * m->high * w), swell = 256 + (int)(420 * m->low * w);
    p->dance += m->dt * 14 * m->level * w; if (p->dance > 36000) p->dance -= 36000;           /* the fuller the track, the faster they move */
    for (int y = 0; y < SHORE; y++) {
        px_t c = px_mix(RGB(2, 4, 14), RGB(8, 22, 44), (unsigned)(y * 256 / SHORE));
        for (int x = 0; x < LW; x++) to[y * LW + x] = c;
    }
    for (uint32_t i = 0; i < 130; i++) {
        uint32_t h = vis_hash(i + 501); int x = (int)(h % LW), y = (int)((h >> 10) % (SHORE - 20)), l = 70 + (int)(h >> 26) + (isin(p, (h >> 3 & 0xffffu) + (unsigned)(t * 9000)) >> 9);
        to[y * LW + x] = px_add(to[y * LW + x], px_mul(RGB(200, 220, 255), (unsigned)iclamp(l + (i & 1 ? stars : 0), 0, 256)));
    }
    if (w < 0.99f) calm(p, to, 1 - w);
    if (live) { curtains(p, to, 0); curtains(p, to, 1); }
    for (int x = 0; x < LW; x++) {
        float u = (float)x / LW;
        hill[x] = (int16_t)(SHORE - 12 - 13 * fsin(p, u * 0.9f + 0.1f) - 8 * fsin(p, u * 2.3f + 0.6f) - 3 * fsin(p, u * 7.1f) - 1.5f * fsin(p, u * 19));
        for (int y = imax(hill[x], 0); y < SHORE; y++) to[y * LW + x] = px_mul(RGB(6, 12, 22), (unsigned)(200 - (y - hill[x]) * 3));
    }
    for (int y = SHORE; y < LH; y++) {                        /* the lake: the sky upside down, darker, with slow waves */
        int d = y - SHORE, wave = isin(p, (unsigned)(d * d * 9 + d * 1900) - (unsigned)(t * 11000)) * (1 + d / 12) * swell >> 22, from = SHORE - 1 - d * 2 + wave * 2;
        const px_t *q = to + iclamp(from, 0, SHORE - 1) * LW; px_t *o = to + y * LW; unsigned keep = (unsigned)(150 - d);
        for (int x = 0; x < LW; x++) o[x] = px_mul(q[iclamp(x + wave, 0, LW - 1)], keep);
    }
}

void vis_aurora(struct vis_priv *p, px_t *to) { sky(p, to, 1); }
void vis_idle(struct vis_priv *p, px_t *to) { sky(p, to, 0); }
