/* visual_terrain.c -- ExtendRR: the visualiser, scene TERRAIN: the track as a landscape.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The viewer drives along a road at the play position; the 6.6 s of waveform ahead are the land in
 * front. Beside the road lie the lows, then mids, then highs, so a drop is a mountain range that can
 * be seen coming over the horizon. Bars across the road are the grid's beats. In a mix the left side is
 * deck 1 and the right side deck 2: with matched beats their bars meet in the middle.
 *
 * Drawn from far to near, one strip of ground per 10 waveform entries.
 */
#include "visual_int.h"

#define STEP   10                         /* waveform entries a strip */
#define ROWS   98
#define NODES  44                         /* from the road outwards, 0.6 apart */
#define NODE_W 0.6f
#define F      200.0f                     /* pixels per unit at distance 1 */
#define SPEED  4.2f                       /* distance a second */
#define NEAR   1.25f

struct side { float mix; int a, b; px_t deep, main, hot, pale; };        /* deck a, and "mix" of deck b */

static float band_row(const struct sig *g, int c, int from)  /* the loudest of a strip's entries */
{
    int v = 0;
    for (int i = from; i < from + STEP; i += 2) if (i >= 0 && i < NWIN && g->win[c][i] > v) v = g->win[c][i];
    return (float)v * (1.0f / 255) * g->w;
}

/* a strip's heights and colours on one side, from the road out */
static void strip(const struct vis_priv *p, const struct side *s, int right, int from, uint32_t row, float *h, px_t *line, px_t *fill)
{
    const struct mus *m = &p->m; float b[3], full = 0;
    for (int c = 0; c < 3; c++) {
        b[c] = band_row(&m->d[s->a], c, from) * (1 - s->mix);
        if (s->mix > 0) b[c] += band_row(&m->d[s->b], c, from) * s->mix;
        full += b[c];
    }
    for (int i = 0; i < NODES; i++) {
        float u = (float)(i - 1) * NODE_W, v;                 /* from the road's edge */
        uint32_t r = vis_hash(row * 97u + (uint32_t)i * 7919u + (uint32_t)right * 131u); int k = (i + 9) % 12, c;
        if (i < 3) { h[i] = i == 2 ? 0.05f + 0.10f * b[0] : 0; line[i] = px_mul(s->deep, 150); fill[i] = px_mul(s->deep, 30); continue; }
        c = k < 5 ? 0 : k < 9 ? 1 : 2;                        /* lows 5 nodes wide, mids 4, highs 3, and again */
        float arch = c == 0 ? 1 - (float)((k - 2) * (k - 2)) * 0.13f : c == 1 ? 1 - ((float)k - 6.5f) * ((float)k - 6.5f) * 0.22f : 1 - (float)((k - 10) * (k - 10)) * 0.4f;
        v = b[c] * arch;
        h[i] = (v * (c == 0 ? 1.15f : c == 1 ? 1.20f : 1.5f) * (0.9f + u * 0.10f) + 0.03f * u) * (0.62f + (float)(r & 255) * (0.76f / 255)) + full * 0.03f * u;
        /* by height, like a map: deep, main, hot, and pale on the peaks */
        int t = iclamp((int)(h[i] * 260), 0, 767); unsigned f = (unsigned)(t & 255);
        line[i] = t < 256 ? px_mix(px_mix(s->deep, s->main, 90), s->main, f) : t < 512 ? px_mix(s->main, s->hot, f) : px_mix(s->hot, s->pale, f);
        fill[i] = px_mul(t < 256 ? px_mix(s->deep, s->main, f / 2) : t < 512 ? px_mix(s->deep, s->main, 128 + f / 2) : s->main, (unsigned)(38 + t / 9));
    }
}

static void sky(struct vis_priv *p, px_t *to, int horizon, px_t left, px_t right)
{
    const struct mus *m = &p->m; const struct sig *a = &m->d[0], *b = &m->d[1];
    unsigned lift = (unsigned)(110 + 90 * m->level + 50 * m->build);
    for (int y = 0; y <= horizon + 8 && y < LH; y++) {
        unsigned f = (unsigned)(y * 256 / (horizon + 8)); f = f * f >> 8;
        px_t l = px_mul(left, f * lift >> 8), r = px_mul(right, f * lift >> 8);
        for (int x = 0; x < LW; x += 16) { px_t c = px_mix(l, r, (unsigned)(x * 256 / LW)); for (int k = 0; k < 16; k++) to[y * LW + x + k] = c; }
    }
    for (uint32_t i = 0; i < 90; i++) {
        uint32_t h = vis_hash(i + 77); int x = (int)(h % LW), y = (int)((h >> 10) % (unsigned)imax(horizon - 6, 1)), tw = 110 + (isin(p, (h & 0xffffu) + (unsigned)(m->t * 21000)) >> 8);
        to[y * LW + x] = px_add(to[y * LW + x], (px_t)tw * 0x010101u);
    }
    /* the sun: it swells with the lows, climbs before a drop, and is cut by bars like an old screen */
    float r = 47 + 7 * m->kick + 5 * m->low, cy = (float)horizon - 22 - 16 * m->build; int top = (int)(cy - r), end = imin((int)(cy + r), horizon + 6);
    /* deck 1's colours on its left, deck 2's on its right; with one deck playing, that one's */
    float lean = 2 * m->share[1] - 1; px_t col[2][3];
    for (int i = 0; i < 2; i++) {
        unsigned f = (unsigned)(256 * f01(i ? lean + 1 : lean));
        col[i][0] = px_mix(px_mix(a->pale, b->pale, f), px_mix(a->hot, b->hot, f), 110); col[i][1] = px_mix(a->hot, b->hot, f); col[i][2] = px_mix(a->main, b->main, f);
    }
    for (int y = imax(top, 0); y < end && y < LH; y++) {
        float dy = (float)y - cy, half = vis_sqrt(r * r - dy * dy); int f = (int)(((float)y - cy + r) * 256 / (2 * r)), gap = (f - 90) / 34;
        if (gap > 0 && (y + (int)(m->t * 5)) % 9 < gap) continue;
        px_t c[2];
        for (int i = 0; i < 2; i++) c[i] = px_mul(f < 128 ? px_mix(col[i][0], col[i][1], (unsigned)f * 2) : px_mix(col[i][1], col[i][2], (unsigned)imin(f * 2 - 256, 256)), (unsigned)(170 + 70 * m->level));
        int x0 = imax((int)(LW / 2 - half), 1), x1 = imin((int)(LW / 2 + half), LW - 2); unsigned edge = (unsigned)((half - (float)(int)half) * 256); px_t *q = to + y * LW;
        q[x0 - 1] = px_mix(q[x0 - 1], c[0], edge); q[x1 + 1] = px_mix(q[x1 + 1], c[1], edge);
        for (int x = x0; x <= x1; x++) q[x] = c[0] == c[1] ? c[0] : px_mix(c[0], c[1], (unsigned)iclamp((x - LW / 2) * 2 + 128, 0, 256));
    }
}

static void bars(struct vis_priv *p, px_t *to, int horizon, float cam, float road)
{
    const struct mus *m = &p->m;
    for (int s = 0; s < 2; s++) {
        int d = m->share[s] > 0.02f ? s : s ^ 1; const struct sig *g = &m->d[d];
        float shine = fsmooth(g->w); int dir = s ? 1 : -1;
        for (int i = 0; i < g->nbeat; i++) {
            float z = NEAR + ((float)g->beat_at[i].at - g->frac) / EPS * SPEED;
            if (z < NEAR * 0.8f || z > 27) continue;
            float y = (float)horizon + cam * F / z, x = road * F / z, fog = 1 - z / 27, thick = fclamp(20 / (z * z), 0.8f, 7);
            vis_line(to, LW / 2 + (float)dir * 1.0f, y, LW / 2 + (float)dir * x, y, thick, px_mul(px_mix(g->hot, g->pale, 100), (unsigned)(shine * 230 * fog * fog)));
        }
        vis_line(to, LW / 2 + (float)dir * 2, (float)horizon + 1, LW / 2 + (float)dir * road * F / NEAR, (float)horizon + cam * F / NEAR, 1.4f, px_mul(g->main, (unsigned)(150 * shine)));
    }
}

void vis_terrain(struct vis_priv *p, px_t *to)
{
    struct mus *m = &p->m; static const float ROAD = 1.0f;
    float cam = 1.0f + 0.5f * fsmooth(m->build) + 0.05f * fsin(p, m->t / 7);
    int horizon = 96 + (int)(4 * fsin(p, m->t / 11) - 10 * m->build), lead = m->lead;
    struct side side[2];
    for (int s = 0; s < 2; s++) {
        struct side *q = &side[s];
        q->a = s; q->b = s ^ 1; q->mix = f01(2 * m->share[s ^ 1] - 1);
        if (q->mix >= 1) { q->a = s ^ 1; q->mix = 0; }
        const struct sig *a = &m->d[q->a], *b = &m->d[q->b]; unsigned f = (unsigned)(256 * q->mix);
        q->deep = px_mix(a->deep, b->deep, f); q->main = px_mix(a->main, b->main, f); q->hot = px_mix(a->hot, b->hot, f); q->pale = px_mix(a->pale, b->pale, f);
    }
    sky(p, to, horizon, side[0].deep, side[1].deep);
    px_t haze[2] = { px_mul(side[0].deep, (unsigned)(110 + 90 * m->level + 50 * m->build)), px_mul(side[1].deep, (unsigned)(110 + 90 * m->level + 50 * m->build)) };

    /* Strips keep their place in the lead deck's track, so the land stands still while the viewer moves.
     * far[]: the last strip's edge on the screen, 1/16 pixels. Between it and this one lies the ground
     * the viewer sees, if this one is lower; if it is higher, it hides what is behind it. */
    int32_t at = m->d[lead].at, first = at - (at % STEP); int16_t far[LW]; px_t line[2][NODES + 1], fill[2][NODES + 1]; int32_t edge[2][NODES + 1];
    for (int k = ROWS; k >= 0; k--) {
        int32_t e = first + k * STEP; float z = NEAR + ((float)(e - at) - m->d[lead].frac) / EPS * SPEED;
        if (z > 13 && (e / STEP) & 1 && k < ROWS) continue;       /* far away every other strip is less than a pixel */
        float fog = f01(1.12f - z / 27), scale = F / z; unsigned near = (unsigned)(256 * fog * fog);
        for (int s = 0; s < 2; s++) {
            float h[NODES]; px_t ln[NODES + 1], fl[NODES + 1]; int32_t yn[NODES + 1];
            strip(p, &side[s], s, BACK + (int)(e - at), (uint32_t)(e / STEP), h, ln, fl);
            for (int i = 0; i < NODES; i++) {
                yn[i] = (int32_t)(fclamp((float)horizon + (cam - h[i]) * scale, -400, 900) * 16);
                ln[i] = px_mix(haze[s], ln[i], near); fl[i] = px_mix(haze[s], fl[i], near);
            }
            yn[NODES] = yn[NODES - 1]; ln[NODES] = ln[NODES - 1]; fl[NODES] = fl[NODES - 1];
            uint32_t du = (uint32_t)(z / (F * NODE_W) * 65536), u = (uint32_t)((1 - ROAD) / NODE_W * 65536) + du / 2; px_t cl = 0, cf = 0;
            for (int i = 0; i < LW / 2; i++, u += du) {
                int n = imin((int)(u >> 16), NODES - 1), f = (int)(u >> 8 & 255), x = s ? LW / 2 + i : LW / 2 - 1 - i;
                int y = yn[n] + (((yn[n + 1] - yn[n]) * f) >> 8), a = far[x];
                if (!(i & 3) && k < ROWS) { cl = px_mix(line[s][n], line[s][n + 1], (unsigned)f); cf = px_mix(fill[s][n], fill[s][n + 1], (unsigned)f); }
                far[x] = (int16_t)y;
                if (k == ROWS || y <= a || a >= LH * 16) continue;
                int top = a < 0 ? 0 : a >> 4, end = imin(y >> 4, LH - 1); unsigned over = a < 0 ? 256 : (unsigned)(256 - (a & 15) * 16);
                px_t *q = to + top * LW + x;
                *q = px_mix(*q, cl, over);                    /* the edge: a line one pixel high, spread over two */
                for (int j = top + 1; j <= end; j++) { q += LW; *q = j == top + 1 ? px_mix(cl, cf, over) : cf; }
            }
            if (k < ROWS && z < 9)                               /* and lines away from the viewer, where the strip can be seen */
                for (int i = 1; i < NODES; i++) {
                    float x = ((float)i * NODE_W + ROAD - NODE_W) * scale, x0 = ((float)i * NODE_W + ROAD - NODE_W) * F / (z + (float)STEP / EPS * SPEED);
                    if (x0 > LW / 2) break;
                    if (yn[i] <= edge[s][i] || (yn[i] < 0 && edge[s][i] < 0)) continue;
                    vis_line(to, LW / 2 + (s ? x0 : -x0), (float)edge[s][i] / 16, LW / 2 + (s ? x : -x), (float)yn[i] / 16, 1, px_mul(line[s][i], 70));
                }
            memcpy(line[s], ln, sizeof ln); memcpy(fill[s], fl, sizeof fl); memcpy(edge[s], yn, sizeof yn);
        }
    }
    bars(p, to, horizon, cam, ROAD);
}
