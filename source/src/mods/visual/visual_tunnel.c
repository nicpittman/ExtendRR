/* visual_tunnel.c -- ExtendRR: the visualiser, scene TUNNEL: a feedback tunnel.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The last picture, a little larger, turned and bent, is the ground for the next one; new light is
 * drawn in the middle and flows outwards. Lows push the zoom, every hit sends out a polygon, the
 * waveform of the last 0.8 s bends each deck's ring. Green fades a little faster than red and
 * blue, so cyan light ages to blue and gold ages to pink. With two decks two sources circle each other.
 * Kicks and drops move it gently on purpose: whatever the ring does flows over the whole screen, and more would be flashes (tests/host_vjlong_test.c, S9).
 */
#include "visual_int.h"

enum { TWIST, PETALS, WAVES, MIRROR };

static void motion(struct vis_priv *p, float (*node)[2])
{
    const struct mus *m = &p->m; float t = m->t, dt = m->dt;
    float zoom = (0.72f + 1.10f * m->low + 0.40f * m->level + 0.4f * m->drop - 0.30f * m->build) * dt;
    float turn = (0.035f * fsin(p, t / 23) + 0.05f * m->mid * fsin(p, t / 9.7f) + 0.12f * m->build) * dt;
    float cx = LW / 2 + 14 * fsin(p, t / 17), cy = LH / 2 + 9 * fsin(p, t / 13);
    for (int j = 0; j < MESH_H; j++)
        for (int i = 0; i < MESH_W; i++, node++) {
            float x = (float)(i * 16) - cx, y = (float)(j * 16) - cy, z = zoom, a = turn;
            float r = vis_sqrt(x * x + y * y) * (1.0f / 200);
            switch (p->variant & 3) {
            case TWIST:  a += 0.20f * dt * (1.1f - r) * fsin(p, t / 11 + 0.2f); z *= 0.75f + 0.5f * r; break;
            case PETALS: z *= 1 + 0.55f * fsin(p, vis_atan2(y, x) * 5 + t / 7); break;
            case WAVES:  a += 0.06f * dt * fsin(p, r * 1.6f - t / 3); z *= 1 + 0.5f * fsin(p, r * 2 - t / 2.3f); break;
            case MIRROR: z *= 0.8f + 0.7f * r; break;
            }
            float s = fsin(p, a), c = fcos(p, a), k = 1 / (1 + z), u = (x * c + y * s) * k, v = (y * c - x * s) * k;
            if ((p->variant & 3) == WAVES) { u += 22 * dt * fsin(p, y / 90 + t / 5); v += 22 * dt * fsin(p, x / 110 - t / 6); }
            if ((p->variant & 3) == MIRROR && u > 0) u = -u;   /* the right half is the left one's image */
            node[0][0] = cx + u; node[0][1] = cy + v;
        }
}

static void polygon(struct vis_priv *p, px_t *to, float cx, float cy, float r, float a, int n, float width, px_t c)
{
    float x = cx + r * fcos(p, a), y = cy + r * fsin(p, a);
    for (int k = 1; k <= n; k++) {
        float b = a + (float)k / (float)n, u = cx + r * fcos(p, b), v = cy + r * fsin(p, b);
        vis_line(to, x, y, u, v, width, c); x = u; y = v;
    }
}

static void source(struct vis_priv *p, px_t *to, int d, float cx, float cy, float size)
{
    const struct sig *g = &p->m.d[d]; const uint8_t *lo = g->win[0], *mi = g->win[1];
    float w = fsmooth(g->w * 1.5f), kick = 0.35f * g->kick, base = (17 + 9 * g->level + 11 * kick) * size, last_x = 0, last_y = 0, spin = d ? -p->turn : p->turn;
    int sides = 3 + (int)((vis_hash((uint32_t)(p->variant * 8 + d) + p->seed) >> 4) % 4), beat = imax(g->beat_no, 0);
    if (w <= 0.02f) return;
    vis_disc(to, cx, cy, base * 0.9f, 0, (unsigned)(110 * w));                                    /* the mouth stays dark */
    px_t c = px_mul(px_mix(g->main, g->hot, (unsigned)(180 * kick)), (unsigned)(w * (130 + 90 * g->mid + 36 * g->build)));
    for (int i = 0; i <= 96; i++) {
        int k = (i < 48 ? i : 96 - i) * 5 / 2, v = 0;         /* there and back: the ring closes */
        for (int j = 0; j < 6; j++) v += lo[BACK - k - j] + mi[BACK - k - j];
        float r = base + 24 * size * (float)v / 3060, a = (float)i / 96 + spin, x = cx + r * fcos(p, a), y = cy + r * fsin(p, a);
        if (i) vis_line(to, last_x, last_y, x, y, 1.5f + 1.5f * kick, c);
        last_x = x; last_y = y;
    }
    for (int i = 0; i < g->nhit; i++) {                       /* a hit since the last picture: a polygon */
        if (g->hit[i].at > 0 || g->hit[i].at <= -g->moved) continue;
        /* The strongest within 0.15 s, and at most every 0.35 s, in the brightest colour; the notes between them
         * thin and dark. So no spot of the screen sees more than three bright ones pass in a second. */
        int first = p->m.t - p->ring_at[d] >= 0.35f || p->m.t < p->ring_at[d];
        for (int j = 0; j < g->nhit && first; j++) if (j != i && g->hit[j].power > g->hit[i].power && g->hit[j].at < g->hit[i].at + 22 && g->hit[j].at > g->hit[i].at - 22) first = 0;
        if (first) p->ring_at[d] = p->m.t;
        px_t h = first ? px_mul(px_mix(g->hot, g->main, beat & 1 ? 200 : 0), (unsigned)(w * (150 + (float)g->hit[i].power * 0.41f))) : px_mul(g->main, (unsigned)(w * 90));
        polygon(p, to, cx, cy, base + 24 * size, spin + (float)beat * 0.0417f, sides, (first ? 6 : 3) * size, h);
    }
    /* between the beats a thin one in violet. Dark: with the one above, four a second pass any spot, and only
     * every second may be bright enough to count as a flash there (tests/visual_flash.h, area) */
    if (g->beat > 0.5f && g->beat - g->bps * p->m.dt * 1.01f <= 0.5f && g->w > 0.5f)
        polygon(p, to, cx, cy, base + 13 * size, spin - (float)beat * 0.0417f, sides, 4 * size, px_mul(g->accent, 120));
    for (int i = (int)(g->snap * 7 + g->high * 2); i > 0; i--) {   /* highs: sparks */
        float a = (float)(vis_rnd(p) & 1023) / 1024, r = base + (float)(vis_rnd(p) & 63) * size;
        vis_blob(to, cx + r * fcos(p, a), cy + r * fsin(p, a), 2.4f, px_mul(g->pale, (unsigned)(w * 230)));
    }
}

void vis_tunnel(struct vis_priv *p, const px_t *from, px_t *to)
{
    float node[MESH_W * MESH_H][2]; const struct mus *m = &p->m;
    float both = 2 * (m->share[0] < m->share[1] ? m->share[0] : m->share[1]) * m->w, apart = 92 * fsmooth(both);
    motion(p, node);
    vis_warp(from, to, node, 251, 246);
    p->turn = ffrac(p->turn + m->dt * (0.04f + 0.08f * m->mid + 0.25f * m->build));
    p->sway = ffrac(p->sway + m->dt * m->bps / 16);           /* once round in 16 beats */
    float ox = apart * fcos(p, p->sway), oy = apart * 0.55f * fsin(p, p->sway), size = 1 - 0.3f * both;
    source(p, to, 0, LW / 2 - ox, LH / 2 - oy, size);
    source(p, to, 1, LW / 2 + ox, LH / 2 + oy, size);
}
