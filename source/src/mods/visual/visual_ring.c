/* visual_ring.c -- ExtendRR: the visualiser, scene RING: four beats as a dial, sound waves behind it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Once round is four beats. Spokes show the waveform at that place: bright where it has just
 * played, dim where it is still to come, so a pattern that repeats stands still and the hand sweeps
 * over it. Deck 1's spokes point out, deck 2's in: with matched beats they stand on each other.
 * Behind it the last 3 s run outwards as waves. In the middle: BPM and key (visual_text.c).
 */
#include "visual_int.h"

#define SPOKES 96
#define R_IN   54.0f                      /* where the spokes stand */
#define WAVE   1024                       /* colours from the dial outwards */

/* Every pixel shows the moment (distance from the dial) ago, in both decks' colours added up. */
static void waves(struct vis_priv *p, px_t *to)
{
    const struct mus *m = &p->m; px_t tone[WAVE]; int16_t bend[256];
    memset(tone, 0, sizeof tone);
    for (int d = 0; d < 2; d++) {
        const struct sig *g = &m->d[d]; float w = fsmooth(g->w) * (0.5f + 0.5f * m->share[d]);
        if (w <= 0.01f) continue;
        for (int i = 0; i < WAVE; i++) {
            float at = (float)i * ((float)(BACK - 10) / WAVE) + g->frac; int k = (int)at, f = (int)((at - (float)k) * 256);
            /* four entries and the way to the next: single ones would show as grain */
            #define PAST(c) ((float)(g->win[c][BACK - k] * (256 - f) + (g->win[c][BACK - k - 1] + g->win[c][BACK - k - 2] + g->win[c][BACK - k - 3]) * 256 + g->win[c][BACK - k - 4] * f) / 261120)
            float old = 1 - (float)i / WAVE, lo = PAST(0), mi = PAST(1), hi = PAST(2);
            #undef PAST
            px_t c = px_mul(g->deep, (unsigned)(40 + 150 * lo));
            c = px_add(c, px_mul(g->main, (unsigned)(110 * lo * lo + 70 * mi))); c = px_add(c, px_mul(g->hot, (unsigned)(90 * hi * hi)));
            tone[i] = px_add(tone[i], px_mul(c, (unsigned)(256 * w * (0.2f + 0.8f * old) * (0.25f + 0.75f * fsmooth((float)(i - 60) / 330)))));     /* dark behind the spokes */
        }
    }
    for (int i = 0; i < 256; i++) bend[i] = (int16_t)(34 * fsin(p, (float)i * 6 / 256 + p->turn) * (0.4f + m->mid));       /* six soft petals */
    for (int y = 0; y < LH; y++) {
        int down = y >= RING_Y; const uint16_t (*q)[2] = (const uint16_t (*)[2])p->polar[down ? y - RING_Y : RING_Y - 1 - y]; px_t *o = to + y * LW;
        for (int x = 0; x < LW; x++) {
            int right = x >= LW / 2; const uint16_t *r = q[right ? x - LW / 2 : LW / 2 - 1 - x]; unsigned a = r[1];
            a = right ? down ? a : 65536 - a : down ? 32768 - a : 32768 + a;
            int i = ((int)r[0] - 50 * 64) * 21 / 256; i += bend[a >> 8 & 255] * i >> 9;
            *o++ = i < 0 ? 0 : tone[i < WAVE ? i : WAVE - 1];
        }
    }
}

static void dial(struct vis_priv *p, px_t *to, int d, float both)
{
    const struct sig *g = &p->m.d[d]; float w = fsmooth(g->w * 1.4f), len = fclamp(4 * EPS / g->bps, 120, 900);
    float reach = (42 - 6 * both) * (0.85f + 0.3f * g->level), base = R_IN + 4 * p->m.kick + 3 * p->m.build;
    int in = d && both > 0.02f;                               /* deck 2 points in, but only beside deck 1 */
    if (w <= 0.02f) return;
    for (int i = 0; i < SPOKES; i++) {
        float at = ((float)i + 0.5f) / SPOKES, ago = ffrac(g->bar - at); int k = (int)(ago * len), ahead = (int)((1 - ago) * len);
        int e = iclamp(ago > 0.75f || k > BACK - 6 ? BACK + ahead : BACK - k, 3, NWIN - 6);        /* the next beat shows before it plays */
        const uint8_t *lo = g->win[0] + e, *mi = g->win[1] + e, *hi = g->win[2] + e;
        float v = (float)(imax(lo[0], lo[3]) * 5 + imax(mi[0], mi[3]) * 3 + imax(hi[0], hi[3]) * 2) / 2550.0f, l = 2 + reach * v * (in ? 0.72f : 1.0f);
        float shine = ago > 0.75f ? 0.30f : 0.42f + 0.58f * (1 - ago / 0.75f) * (1 - ago / 0.75f), now = ago < 0.06f ? 1 - ago / 0.06f : 0;
        float x = fsin(p, at), y = -fcos(p, at), a = in ? base - 4 : base + 3, dir = in ? -1 : 1, b = a + dir * l * 0.55f, c = a + dir * l; unsigned light = (unsigned)(w * 256 * f01(shine + now * 0.4f));
        px_t foot = px_mix(g->main, g->pale, (unsigned)(200 * now)), tip = px_mix(px_mix(g->main, g->hot, (unsigned)(100 + 156 * v)), g->pale, (unsigned)(230 * now));
        vis_line(to, LW / 2 + x * a, RING_Y + y * a, LW / 2 + x * b, RING_Y + y * b, 2.1f, px_mul(foot, light));
        vis_line(to, LW / 2 + x * b, RING_Y + y * b, LW / 2 + x * c, RING_Y + y * c, 2.1f, px_mul(tip, light));
        if (now > 0) vis_blob(to, LW / 2 + x * c, RING_Y + y * c, 6 + 8 * now * (0.5f + g->kick), px_mul(g->hot, (unsigned)(w * 220 * now)));
    }
}

void vis_ring(struct vis_priv *p, px_t *to)
{
    const struct mus *m = &p->m; float both = 2 * (m->share[0] < m->share[1] ? m->share[0] : m->share[1]) * m->w, r = R_IN + 4 * m->kick + 3 * m->build;
    p->turn = ffrac(p->turn + m->dt * 0.03f);
    waves(p, to);
    vis_disc(to, LW / 2, RING_Y, r + 1, 0, 244);
    dial(p, to, 0, both); dial(p, to, 1, both);
}
