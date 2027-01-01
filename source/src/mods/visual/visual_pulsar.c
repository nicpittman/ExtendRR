/* visual_pulsar.c -- ExtendRR: the visualiser, scenes PULSAR and HYPER: thin light on black.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   PULSAR  the song as a mountain range of lines, one for every quarter of a beat: it is written at the front and moves
 *           back. Lows make the peak in the middle, mids the shoulders, highs the outer hills, so a beat is a ridge and a
 *           breakdown a plain. The plot of a pulsar's signals made this look famous; the shapes here come from the song.
 *   HYPER   flight through the stars. How fast is how loud; every kick is a push, and a drop is the jump: all stars
 *           become lines.
 */
#include "visual_int.h"

/* ----------------------------------- PULSAR --------------------------------- */
void vis_pulsar_start(struct vis_priv *p) { for (int i = 0; i < PULSES; i++) p->l.s.pulsar.power[i] = 60; }
static void pulse(struct vis_priv *p, const struct feel *f)    /* the newest line */
{
    struct lite *l = &p->l; int k = l->s.pulsar.head = (l->s.pulsar.head + 1) % PULSES; int d = f->both > 0.1f ? k & 1 : p->m.lead; const struct sig *g = &p->m.d[d]; uint8_t *h = l->s.pulsar.h[k];
    float low = f->d[d].low, mid = f->d[d].mid, high = f->d[d].high, r = 0; uint32_t s = vis_hash((uint32_t)(f->no * 4 + (int)(f->beat * 4)) * 2 + (uint32_t)d);
    l->s.pulsar.deck[k] = (uint8_t)d; l->s.pulsar.power[k] = (uint8_t)(255 * f01(0.25f + 0.55f * f->level + 0.5f * f->kick) * f->d[d].w);
    for (int x = 0; x < QW * 2; x++) {                        /* a line of 200 places: jagged, but each point leans on the last one */
        float c = (float)(x - QW) / QW, a = c < 0 ? -c : c, e = f01(1 - a / 0.86f), side = (float)(int)(s >> (x & 15) & 1), w = (float)g->win[x % 3][BACK - (x * 5 >> 5)] / 255;
        if (!(x % 3)) s = vis_hash(s + (uint32_t)x);
        float n = (float)(s >> 20 & 255) / 255, peak = low * fsmooth(1 - a / 0.34f) * (0.55f + 0.45f * n), arm = mid * fsmooth(1 - (a > 0.36f ? a - 0.36f : 0.36f - a) / 0.22f) * (0.25f + 0.75f * n), out = high * fsmooth(1 - (a > 0.62f ? a - 0.62f : 0.62f - a) / 0.2f) * n * 0.55f;
        r += (peak + arm * 0.62f + out + 0.10f * w * e + 0.02f * side * e - r) * 0.55f;
        h[x] = (uint8_t)(255 * f01(r * (1 + 0.3f * f->drop)));
    }
}
void vis_pulsar_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 60, T_DEEP, 160 }, { 130, T_MAIN, 235 }, { 200, T_HOT, 255 }, { 255, T_WHITE, 255 } };
    struct lite *l = &p->l; uint8_t top[LW], last[LW]; uint8_t *v = l->b.full[0]; const int floor = LH - 6 - p->lift / 2;
    vis_ramps(p, RAMP, 5, f->both > 0.1f);
    l->s.pulsar.at += f->dt * f->bps * 4;                     /* one line every quarter beat, on the grid: the way between is how far they have moved */
    float at = ffrac(f->beat * 4); int due = (int)(f->beat * 4) + f->no * 4;
    if (due != (int)l->a[0]) { l->a[0] = (float)due; pulse(p, f); }
    memset(v, 0, LW * LH); memset(top, 255, sizeof top);
    for (int i = 0; i < PULSES; i++) {                        /* from the front to the back; what is behind a hill is hidden */
        int k = (l->s.pulsar.head + PULSES - i) % PULSES; const uint8_t *h = l->s.pulsar.h[k]; float age = (float)i + at, far = age / PULSES, z = 1 / (1 + 1.15f * far);
        float base = (float)floor - (float)(floor - 46) * (1 - (1 - far) * (1 - far * 0.35f)), high = 92 * z * (0.8f + 0.3f * f->level), half = 194 * z; int light = (int)((float)l->s.pulsar.power[k] * f01((1.03f - far) * 3) * (i ? 1 : at)), x0 = (int)(LW / 2 - half), x1 = (int)(LW / 2 + half), step = (int)((QW * 2 - 2) * 65536 / (2 * half)), u = 0;
        int lit = imin(70 + light * 5 / 8, 255), y0 = 0;
        if (light < 6) continue;
        for (int x = x0; x < x1; x++, u += step) {
            if (x < 0 || x >= LW) continue;
            int a = u >> 16, fr = u >> 8 & 255, hh = (h[a] * (256 - fr) + h[a + 1] * fr) >> 8, y = (int)(base * 16) - (int)(high * (float)hh * (16.0f / 255)), row = y >> 4, bright = imin((lit * (110 + hh) >> 7) * (256 - (int)(far * 120)) >> 8, 255);
            if (x == x0 || x == 0) y0 = row;
            int from = imin(row, y0), to = imax(row, y0);      /* down to where the last column was, so a steep slope has no gaps */
            for (int yy = from; yy <= to + 1; yy++) {
                if (yy < 0 || yy >= top[x] || yy >= LH) continue;
                int c = yy == from ? bright * (16 - (y & 15)) >> 4 : yy == to + 1 ? bright * (y & 15) >> 4 : bright; uint8_t *q = v + yy * LW + x;
                if (*q < c) *q = (uint8_t)c;
            }
            last[x] = (uint8_t)iclamp(from, 0, 255); y0 = row;
        }
        for (int x = imax(x0, 0); x < imin(x1, LW); x++) if (last[x] < top[x]) top[x] = last[x];
    }
    for (int y = 0; y < LH; y++) l->line[1][y] = (uint8_t)(y * 200 / LH);
}
void vis_pulsar_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    memcpy(v, p->l.b.full[0] + y * LW, LW);
    if (p->l.f.both > 0.1f) for (int x = 0; x < LW; x++) h[x] = (uint8_t)(x * 163 >> 8); else memset(h, p->l.line[1][y], LW);
}

/* ------------------------------------ HYPER --------------------------------- */
static void star(struct vis_priv *p, int i, float z)
{
    uint32_t k = vis_rnd(p) << 8 ^ vis_rnd(p); float r = 26 + (float)(k & 1023) * 0.62f, a = (float)(k >> 10 & 1023) / 1024;
    p->l.s.spot[i].x = r * fcos(p, a); p->l.s.spot[i].y = r * fsin(p, a) * 0.8f; p->l.s.spot[i].z = z; p->l.s.spot[i].light = (uint8_t)(120 + (k >> 20 & 127)); p->l.s.spot[i].deck = (uint8_t)(k >> 27 & 1);
}
void vis_hyper_start(struct vis_priv *p) { for (int i = 0; i < SPOTS; i++) star(p, i, 0.3f + 7.7f * (float)i / SPOTS); }
void vis_hyper_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 60, T_DEEP, 170 }, { 130, T_MAIN, 255 }, { 200, T_HOT, 255 }, { 255, T_WHITE, 255 } };
    struct lite *l = &p->l; uint8_t *v = l->b.full[0]; float jump = f->drop_s < 5 ? f01(1.2f - f->drop_s / 5) : 0, speed = 0.45f + 1.1f * f->level + 1.6f * f->kick + 7 * jump * jump - 0.35f * f->build;
    vis_ramps(p, RAMP, 5, f->both > 0.1f);
    l->a[0] += (speed - l->a[0]) * f01(f->dt * 7); l->a[1] = ffrac(l->a[1] + f->dt * (0.012f * vis_drift(p, 1) + 0.05f * jump + 0.02f * f->build));
    float cx = LW / 2 + 46 * fsin(p, f->t / 21), cy = LH / 2 + 22 * fsin(p, f->t / 16), s = fsin(p, l->a[1]), c = fcos(p, l->a[1]), go = l->a[0] * f->dt;
    vis_fade8(v, LW * LH, 150, 2);
    for (int i = 0; i < SPOTS; i++) {
        float z = l->s.spot[i].z, tail = z + go * 1.3f + 0.02f + 0.05f * l->a[0]; z -= go; l->s.spot[i].z = z;
        if (z < 0.16f) { star(p, i, 7 + (float)(vis_rnd(p) & 255) / 256); continue; }
        float x = l->s.spot[i].x * c - l->s.spot[i].y * s, y = l->s.spot[i].x * s + l->s.spot[i].y * c, k = 1 / z, q = 1 / tail, near = f01((8 - z) / 5), x0 = cx + x * k, y0 = cy + y * k;
        if (x0 < -40 || x0 > LW + 40 || y0 < -40 || y0 > LH + 40) { if (cx + x * q < 0 || cx + x * q > LW || cy + y * q < 0 || cy + y * q > LH) { star(p, i, 7 + (float)(vis_rnd(p) & 255) / 256); continue; } }
        float light = near * ((float)l->s.spot[i].light * (0.45f + 0.35f * f->mid) + (i & 1 ? 150 * f->high : 90 * f->low)) * (0.5f + 0.5f * f01(1.4f - z / 6));
        vis_line8(v, LW, LH, x0, y0, cx + x * q, cy + y * q, fclamp(2.4f / z, 0.7f, 3.4f), (unsigned)light);
        if (z < 1.6f) vis_blob8(v, LW, LH, x0, y0, 3.5f / z, (unsigned)(light * 0.4f));
    }
    vis_blob8(v, LW, LH, cx, cy, 34 + 60 * jump + 30 * f->low, (unsigned)(10 + 26 * f->low + 60 * jump));                      /* where it all comes from */
    for (int i = 0; i < 3; i++) vis_blob8(v, LW, LH, LW / 2 + 170 * fsin(p, l->a[1] + (float)i * 0.37f), LH / 2 + 90 * fsin(p, l->a[1] * 2 + (float)i * 0.29f), 70 + 40 * f->mid, (unsigned)(3 + 9 * f->mid));      /* far clouds */
    l->a[2] = cx;
}
void vis_hyper_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    memcpy(v, p->l.b.full[0] + y * LW, LW);
    for (int x = 0; x < LW; x++) { int d = (x - (int)p->l.a[2]) * 255 / LW + 128 + (y - LH / 2) / 3; h[x] = (uint8_t)iclamp(d, 0, 255); }
}
