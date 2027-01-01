/* visual_swarm.c -- ExtendRR: the visualiser, scene SWARM: thousands of points that make one body.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A ball, a ring, a galaxy or a double helix, one turning into the next every 32 beats. The music
 * runs through it: a point is pushed out by the lows as they were a moment ago, later the further
 * down it lies, so every kick travels through the body as a wave. Before a drop the swarm draws
 * together and spins up; at the drop it bursts and gathers again. Each deck has its own swarm, and
 * two swarms circle each other. Nothing is stored per point: its place follows from its number.
 */
#include "visual_int.h"

#define POINTS 4600
#define RAMP   32

struct body { float cx, cy, size, turn, tilt, burst, pull; int from, to, step; float morph; };

static void shape(const struct vis_priv *p, int kind, int i, int n, uint32_t r, float v[3])
{
    float f = ((float)i + 0.5f) / (float)n, a, b, k;
    switch (kind) {
    case 0:                                                   /* ball */
        v[1] = 1 - 2 * f; k = vis_sqrt(1 - v[1] * v[1]); a = (float)i * 0.61803399f;
        v[0] = k * fcos(p, a); v[2] = k * fsin(p, a); break;
    case 1:                                                   /* ring */
        a = (float)i * 0.61803399f; b = (float)(r & 1023) / 1024; k = 0.92f + 0.34f * fcos(p, b);
        v[0] = k * fcos(p, a); v[2] = k * fsin(p, a); v[1] = 0.34f * fsin(p, b); break;
    case 2:                                                   /* galaxy: three arms */
        k = vis_sqrt(f) * 1.45f; a = (float)(i % 3) / 3 + k * 0.62f + (float)((int)(r & 255) - 128) * (0.00042f / (0.25f + k));
        v[0] = k * fcos(p, a); v[2] = k * fsin(p, a); v[1] = (float)((int)(r >> 8 & 255) - 128) * 0.0016f * (1.5f - k); break;
    default:                                                  /* helix, with rungs */
        v[1] = 2.6f * f - 1.3f; a = f * 2.2f + (i & 1 ? 0.5f : 0); k = i % 5 ? 0.62f : 0.62f * (float)(r & 255) / 255;
        k += (float)((int)(r >> 8 & 255) - 128) * 0.0006f;
        v[0] = k * fcos(p, a); v[2] = k * fsin(p, a); break;
    }
}

static void put(px_t *to, float x, float y, px_t c, int big)   /* light shared by four pixels; big = twice as wide */
{
    if (!(x >= 1 && y >= 1 && x < LW - 3 && y < LH - 3)) return;
    int xi = (int)x, yi = (int)y; unsigned fx = (unsigned)((x - (float)xi) * 16), fy = (unsigned)((y - (float)yi) * 16), w = fx * fy;
    px_t *q = to + yi * LW + xi;
    if (big) {                                                /* a small round light */
        px_t h = px_mul(c, 120);
        q[0] = px_add(q[0], c); q[1] = px_add(q[1], h); q[-1] = px_add(q[-1], h); q[LW] = px_add(q[LW], h); q[-LW] = px_add(q[-LW], h);
        return;
    }
    q[0] = px_add(q[0], px_mul(c, 256 - 16 * fx - 16 * fy + w)); q[1] = px_add(q[1], px_mul(c, 16 * fx - w));
    q[LW] = px_add(q[LW], px_mul(c, 16 * fy - w)); q[LW + 1] = px_add(q[LW + 1], px_mul(c, w));
}

static void swarm(struct vis_priv *p, px_t *to, int d, const struct body *o)
{
    const struct sig *g = &p->m.d[d]; const uint8_t *lo = g->win[0], *hi = g->win[2]; px_t ramp[RAMP];
    int n = POINTS / o->step; float cy = fcos(p, o->turn), sy = fsin(p, o->turn), cx = fcos(p, o->tilt), sx = fsin(p, o->tilt), w = fsmooth(g->w * 1.4f);
    if (w <= 0.02f) return;
    vis_blob(to, o->cx, o->cy, (70 + 60 * g->low) * o->size * (1 - 0.6f * o->pull), px_mul(g->deep, (unsigned)(w * (14 + 28 * g->low + 40 * g->build))));      /* a light inside */
    for (int i = 0; i < RAMP; i++) {
        px_t c = i < 10 ? px_mix(g->deep, g->main, (unsigned)(i * 256 / 10)) : i < 22 ? px_mix(g->main, g->hot, (unsigned)((i - 10) * 256 / 12)) : px_mix(g->hot, g->pale, (unsigned)((i - 22) * 256 / 9));
        ramp[i] = px_mul(c, (unsigned)(w * (float)(110 + i * 4) * (0.78f + 0.45f * g->mid) * (1 - 0.95f * o->pull)));      /* drawn together they are brighter anyway */
    }
    for (int i = 0; i < n; i++) {
        uint32_t r = vis_hash((uint32_t)i + 5); float v[3], u[3];
        shape(p, o->from, i, n, r, v);
        if (o->morph > 0) { shape(p, o->to, i, n, r, u); for (int k = 0; k < 3; k++) v[k] += (u[k] - v[k]) * o->morph; }
        int ago = (int)((v[1] + 1.3f) * 26); ago = iclamp(ago, 0, 90);
        float push = (float)lo[BACK - ago] * (1.0f / 255), own = (float)(r >> 16 & 255) * (1.0f / 255);
        float k = o->size * (1 + 0.42f * push * (0.4f + own) + o->burst * (0.25f + 2.6f * own * own)) * (1 - o->pull);
        float x = v[0] * k, y = v[1] * k, z = v[2] * k, t = x * cy + z * sy; z = z * cy - x * sy; x = t;
        t = y * cx - z * sx; z = z * cx + y * sx; y = t;
        if (z < -2.6f) continue;                              /* behind the eye */
        float s = 330 / (z + 3.2f); int light = (int)((1.5f - z) * 9 + push * 13 * own) + (hi[BACK - (int)(own * 20)] >> 5);
        put(to, o->cx + x * s, o->cy + y * s, ramp[iclamp(light, 0, RAMP - 1)], z < -0.1f && own > 0.45f);
    }
}

static void stars(struct vis_priv *p, px_t *to)
{
    const struct mus *m = &p->m;
    px_t c = px_mix(px_mix(m->d[0].main, m->d[1].main, (unsigned)(256 * m->share[1])), 0xffffff, 120); float far = 60 + 260 * m->mid;      /* the mids light the stars */
    for (uint32_t i = 0; i < NSTAR; i++) {
        uint32_t h = vis_hash(i * 31 + 9); float z = 1 - ffrac((float)(h & 1023) / 1024 + p->travel), k = 24 / (z * 8 + 0.35f);
        float x = (float)((int)(h >> 10 & 1023) - 512) * 0.026f, y = (float)((int)(h >> 21) - 1024) * 0.008f;
        put(to, LW / 2 + x * k, LH / 2 + y * k, px_mul(c, (unsigned)(far * (1 - z) * (1 - z))), 0);
    }
}

void vis_swarm(struct vis_priv *p, const px_t *from, px_t *to)
{
    const struct mus *m = &p->m; float dt = m->dt;
    memcpy(to, from, sizeof p->fb[0]);
    vis_fade(to, m->drop > 0.3f ? 214 : 176, 2);
    p->travel = ffrac(p->travel + dt * (0.05f + 0.13f * m->level + 0.5f * m->build * m->build + 0.6f * m->drop));
    p->spin = ffrac(p->spin + dt * (0.045f + 0.05f * m->level + 0.42f * m->build * m->build));
    p->sway = ffrac(p->sway + dt * m->bps / 32);
    p->flow += dt * m->bps / 32;                              /* one shape every 32 beats */
    if (p->flow > 4096) p->flow -= 4096;
    stars(p, to);
    float both = 2 * (m->share[0] < m->share[1] ? m->share[0] : m->share[1]), apart = 84 * fsmooth(both);
    for (int d = 0; d < 2; d++) {
        const struct sig *g = &m->d[d]; struct body o;
        float s = g->drop_s < 6 ? g->drop_s : 6, side = d ? 1 : -1, place = (float)p->variant + p->flow + (float)d;
        o.cx = LW / 2 + side * apart * fcos(p, p->sway); o.cy = LH / 2 + side * apart * 0.35f * fsin(p, p->sway);
        o.size = (0.92f - 0.26f * both) * (0.92f + 0.16f * g->level);
        o.turn = p->spin * side + (float)d * 0.3f; o.tilt = 0.055f * side + 0.045f * fsin(p, m->t / 19);
        o.burst = g->drop > 0.01f ? fsmooth(s / 0.28f) * (1 - fsmooth((s - 0.3f) / 3.2f)) * 1.15f : 0;
        o.pull = 0.55f * g->build * g->build + 0.02f * g->build * fsin(p, m->t * 9);
        o.step = both > 0.5f ? 2 : 1;
        o.from = (int)place & 3; o.to = (o.from + 1) & 3; o.morph = fsmooth((ffrac(place) - 0.82f) / 0.18f);
        swarm(p, to, d, &o);
    }
}
