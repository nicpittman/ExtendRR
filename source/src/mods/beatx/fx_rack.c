/* fx_rack.c -- ExtendRR: see fx_rack.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound thread: no locks, no allocation, no files, no log.
 */
#include "fx_rack.h"

#define LEAVE_MS 3.f
#define MISSED   8                       /* the old channel is not played any more (its deck is gone): move without a fade */

void fx_rack_init(struct fx_rack *r, float *mem, int places)
{
    memset(r, 0, sizeof *r);
    for (int i = 0; i < FXP_N; i++) {
        struct fx_place *p = &r->p[i];
        fx_unit_init(&p->u, mem + (i < places ? (size_t)i * FX_MEM : 0));
        p->ch = p->to = FXC_NONE; p->leave = 1.f;
    }
}
static int echoes(const struct fx_rack *r)                                /* the sound is still on its way into the echo */
{
    for (int i = 0; i < FXP_N; i++) if (r->p[i].ends == 2 && r->p[i].u.way == 1) return 1;
    return 0;
}
void fx_rack_set(struct fx_rack *r, int role, int ch, const struct fx_want *w)
{
    struct fx_place *p = &r->p[role ^ r->turned];
    p->want = *w;
    if (p->ends && !w->on && !echoes(r)) p->ends = 0;
    if (ch != p->to) { p->to = ch; p->missed = 0; }
}
void fx_rack_swap(struct fx_rack *r) { r->turned ^= 1; }
int  fx_rack_busy(const struct fx_rack *r, int role) { return fx_unit_busy(&r->p[role ^ r->turned].u); }

int fx_rack_way(struct fx_rack *r, unsigned presses, int held, int bare)
{
    int press = presses != r->presses, any = 0;
    r->presses = presses;
    for (int i = 0; press && i < FXP_N; i++) {
        struct fx_place *p = &r->p[i];
        if (!fx_unit_plays(&p->u) && !(bare && i == (FXP_KEYS ^ r->turned))) continue;
        any = 1; p->ends = 2; p->then = p->want;
        for (int j = 0; j < FXP_N; j++) {
            const struct fx_place *q = &r->p[j];
            if (j != i && fx_unit_plays(&q->u) && (q->ch == p->ch ? j > i : q->ch == FXC_MASTER)) p->ends = 1;
        }
    }
    for (int i = 0; i < FXP_N; i++) fx_unit_way(&r->p[i].u, any && r->p[i].ends == 2, held);
    return !press || any;
}
static void move(struct fx_place *p)
{
    fx_unit_clear(&p->u);
    p->ch = p->to; p->leave = 1.f; p->missed = 0;
}
static void place_run(struct fx_place *p, int into, int ch, const struct fx_beat *b, float sr, float *lr, int n)
{
    if (p->ch != p->to && (p->ch == FXC_NONE || (ch == p->to && ++p->missed > MISSED))) move(p);
    if (ch != p->ch) return;
    p->missed = 0;
    struct fx_want w = p->ends && into ? p->then : p->want;              /* as it was until the echo has it, then off */
    if (p->ends && !into) w.on = 0;
    if (p->ch == p->to && p->leave >= 1.f) { fx_unit_run(&p->u, &w, b, sr, lr, n); return; }
    float dry[2 * FX_PIECE], d = 1000.f / (LEAVE_MS * sr);
    struct fx_beat at = *b;
    for (int i = 0; i < n; i += FX_PIECE) {                              /* it goes: from what is heard to the plain song; called back on the way: up again */
        int m = n - i < FX_PIECE ? n - i : FX_PIECE;
        float *q = lr + 2 * i;
        memcpy(dry, q, (size_t)m * 8);
        fx_unit_run(&p->u, &w, &at, sr, q, m);
        at.beats += (double)at.bpm / 60.0 / (double)sr * m;
        for (int k = 0; k < m; k++) {
            p->leave = cfx_clamp(p->leave + (p->ch == p->to ? d : -d), 0.f, 1.f);
            float g = cfx_smoothstep(p->leave);
            q[2 * k] = fx_mix(dry[2 * k], q[2 * k], g); q[2 * k + 1] = fx_mix(dry[2 * k + 1], q[2 * k + 1], g);
        }
        if (p->leave <= 0.f) { memcpy(q, dry, (size_t)m * 8); move(p); return; }
    }
}
void fx_rack_run(struct fx_rack *r, int ch, const struct fx_beat *b, float sr, float *lr, int n)
{
    if (n <= 0 || n > 1024) return;
    int into = echoes(r);
    for (int i = 0; i < FXP_N; i++) place_run(&r->p[i], into, ch, b, sr, lr, n);
}
