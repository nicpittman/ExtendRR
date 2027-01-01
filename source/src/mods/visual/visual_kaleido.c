/* visual_kaleido.c -- ExtendRR: the visualiser, scene KALEIDO: a flower in a kaleidoscope.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One wedge, mirrored all the way round. Each deck has two sets of petals: the lows push the long ones out, the mids
 * the short ones between them. Deck 2's stand in the gaps of deck 1's. Behind them the last seconds of the waveform
 * run outwards, bent into the same flower. A drop opens it, and it turns with the beat.
 */
#include "visual_int.h"

#define V    256                          /* steps across half a wedge: 0 = the middle of deck 1's long petals */
#define EDGE 256                          /* where a petal's rim is in its colours; below it is outside */

struct leaf { int16_t reach[V]; px_t tone[EDGE * 2]; };      /* reach: pixels from the middle x 1; tone: by how far inside the rim */

static void leaf_of(struct vis_priv *p, struct leaf *l, int gap, float reach, float sharp, px_t rim, px_t body, float light)
{
    for (int v = 0; v < V; v++) {
        float s = fcos(p, (float)(gap ? V - 1 - v : v) / (V * 4)); s = flerp(s, s * s * s, sharp);       /* 1 in the petal's middle, 0 at its side */
        l->reach[v] = (int16_t)(reach * (0.18f + 0.82f * s));
    }
    for (int i = 0; i < EDGE * 2; i++) {
        float in = (float)(i - EDGE), on = in < 0 ? f01(1 + in / 3) : 1, line = in < 0 ? on : f01(1 - in / 4), fill = in < 0 ? 0 : 0.10f + 0.34f * f01(1 - in / 46);
        l->tone[i] = px_add(px_mul(rim, (unsigned)(256 * light * line * line)), px_mul(body, (unsigned)(256 * light * fill)));
    }
}

void vis_kaleido(struct vis_priv *p, px_t *to)
{
    const struct mus *m = &p->m; struct leaf leaf[4]; px_t wave[512]; int16_t bend[V], out[V]; int n = 0, wedges = 5 + p->variant % 4;
    p->spin = ffrac(p->spin + m->dt * (0.010f + 0.030f * m->level + 0.05f * m->build));
    memset(wave, 0, sizeof wave);
    for (int d = 0; d < 2; d++) {
        const struct sig *g = &m->d[d]; float w = fsmooth(g->w) * (0.45f + 0.55f * m->share[d]), open = 1 + 0.35f * g->drop - 0.25f * g->build;
        if (w <= 0.01f) continue;
        leaf_of(p, &leaf[n++], d, (58 + 74 * g->low) * open, 0.25f, g->pale, g->main, w * (0.55f + 0.45f * g->low));
        leaf_of(p, &leaf[n++], !d, (34 + 62 * g->mid) * open, 0.6f, g->hot, px_mix(g->deep, g->accent, 120), w * (0.5f + 0.5f * g->mid));
        for (int i = 0; i < 512; i++) {
            const uint8_t *lo = g->win[0] + BACK - 4 - i * 4 / 5, *hi = g->win[2] + BACK - 4 - i * 4 / 5;
            float a = (float)(lo[0] + lo[1] + lo[2] + lo[3]) / 1020, b = (float)(hi[0] + hi[1] + hi[2] + hi[3]) / 1020, old = 1 - (float)i / 512;
            wave[i] = px_add(wave[i], px_mul(px_add(px_mul(g->deep, (unsigned)(50 + 150 * a)), px_mul(g->hot, (unsigned)(110 * b * b))), (unsigned)(256 * w * old * (0.35f + 0.65f * f01((float)i / 160)))));
        }
    }
    for (int v = 0; v < V; v++) bend[v] = (int16_t)(46 * fcos(p, (float)v / (V * 2)) * (0.5f + 0.5f * m->mid));
    for (int v = 0; v < V; v++) { out[v] = 0; for (int k = 0; k < n; k++) out[v] = (int16_t)imax(out[v], leaf[k].reach[v] + 4); }      /* no petal from here on: most of the picture */
    unsigned turn = (unsigned)(p->spin * 65536);
    for (int y = 0; y < LH; y++) {
        int down = y >= RING_Y; const uint16_t (*q)[2] = (const uint16_t (*)[2])p->polar[down ? y - RING_Y : RING_Y - 1 - y]; px_t *o = to + y * LW;
        for (int x = 0; x < LW; x++) {
            int right = x >= LW / 2; const uint16_t *r = q[right ? x - LW / 2 : LW / 2 - 1 - x]; unsigned a = r[1];
            a = right ? down ? a : 65536 - a : down ? 32768 - a : 32768 + a;
            a = ((a + turn) & 0xffff) * (unsigned)wedges * 2; unsigned v = a >> 8 & 255; if (a & 0x10000) v = 255 - v;
            int far = r[0] >> 6, i = (r[0] >> 5) + bend[v]; px_t c = wave[i < 0 ? 0 : i > 511 ? 511 : i];
            if (far < out[v]) for (int k = 0; k < n; k++) { int in = leaf[k].reach[v] - far + EDGE; if (in > EDGE - 4) c = px_add(c, leaf[k].tone[in < EDGE * 2 ? in : EDGE * 2 - 1]); }
            o[x] = c;
        }
    }
    vis_blob(to, LW / 2, RING_Y, 12 + 16 * m->kick, px_mul(m->d[m->lead].pale, (unsigned)(150 * f01(m->w) * (0.4f + 0.6f * m->kick))));
}
