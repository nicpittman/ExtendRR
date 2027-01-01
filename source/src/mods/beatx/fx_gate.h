/* fx_gate.h -- ExtendRR: TRANS GATE, the song chopped in a pattern.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own TRANS in other patterns: LEVEL and the edges do what they do there, as measured on the player's own code.
 * LEVEL up to the middle: the gaps go down to silence. From there on they stay silent and the parts get shorter, down to an eighth.
 * All of the song is chopped, the bass too, in edges of 3 ms. BEAT: the pattern. It hangs on the song's beat grid, wherever ON is
 * pressed; without a grid the first step is at ON. A part opens before its step comes, so a hit on the step keeps its punch.
 *
 * MANUAL, the last BEAT: even chops, their speed is set by hand (x->speed, fx_play.c takes it from the jog wheel). Every speed
 * hangs on the grid too, and the next one takes over where a chop of both begins, so no turn ever cuts a chop short.
 */
#ifndef XRR_FX_GATE_H
#define XRR_FX_GATE_H
#include "fx_filter.h"

#define GATE_PARTS 3
#define GATE_EDGE  4.f                   /* ms, an S; as steep as TRANS's straight line of 3.3 ms, without its two corners */
#define GATE_TURN  0.006f                /* seconds from one pattern, or one place in the song, to another */
#define GATE_MANUAL 5
#define GATE_FAST   150.f                /* BPM; above it 1/32 comes more than 20 times a second, a buzz: 1/16 is the last speed there */
static const char *const FX_GATE_PICK[GATE_MANUAL + 1] = { "STEADY", "OFFBEAT", "GALLOP", "3-3-2", "TRIPLET", "MANUAL" };
static const uint8_t FX_GATE_STEP[FX_SPEEDS] = { 48, 24, 12, 8, 6, 3 };                                  /* from chop to chop, in 1/24 beat */
/* in 1/16 notes: length of the pattern, then where each part begins and how long it is open; 0 = no more parts */
struct fx_gate_pattern { float len; struct { float at, open; } part[GATE_PARTS]; };
static const struct fx_gate_pattern FX_GATE[GATE_MANUAL + FX_SPEEDS] = {
    { 1.f, { { 0.f, 0.5f } } },
    { 4.f, { { 2.f, 2.f } } },
    { 4.f, { { 0.f, 1.75f }, { 2.f, 0.35f }, { 3.f, 0.35f } } },
    { 8.f, { { 0.f, 2.f }, { 3.f, 2.f }, { 6.f, 1.2f } } },
    { 4.f, { { 0.f, 0.7f }, { 4.f / 3.f, 0.7f }, { 8.f / 3.f, 0.7f } } },
    /* MANUAL */
    { 8.f, { { 0.f, 4.f } } }, { 4.f, { { 0.f, 2.f } } }, { 2.f, { { 0.f, 1.f } } }, { 4.f / 3.f, { { 0.f, 2.f / 3.f } } }, { 1.f, { { 0.f, 0.5f } } }, { 0.5f, { { 0.f, 0.25f } } },
};
struct fx_st_gate {
    struct fx_ramp g;
    double from, next;                   /* where the pattern begins: 0 = on the grid; where the song should be now */
    float is, was, turn;                 /* how far open: now, when it last had to turn; 0 .. 1: that is over */
    int plays;                           /* the pattern in FX_GATE */
};

/* the fastest speed there is at this tempo; plays: the one that runs may stay a little longer */
static inline int fx_gate_top(float bpm, int plays) { return FX_SPEEDS - 1 - (bpm > GATE_FAST + (plays == GATE_MANUAL + FX_SPEEDS - 1 ? 3.f : 0.f)); }
static inline int fx_gate_plays(int pick, int speed, float bpm, int plays)
{
    int top = fx_gate_top(bpm, plays);
    return pick == GATE_MANUAL ? pick + (speed < top ? speed : top) : pick;
}
/* two patterns: after how many 1/24 beats a chop of both begins */
static int fx_gate_both(int a, int b)
{
    if (a < GATE_MANUAL || b < GATE_MANUAL) return 24;
    int one = FX_GATE_STEP[a - GATE_MANUAL], two = FX_GATE_STEP[b - GATE_MANUAL], m = one;
    while (m % two) m += one;
    return m;
}

static void fx_gate_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_gate *s = st;
    (void)line;
    memset(s, 0, sizeof *s);
    s->g.v = s->is = s->was = 1.f;
    s->from = x->grid ? 0. : x->pos; s->next = x->pos; s->turn = 1.f;
    s->plays = fx_gate_plays(x->pick, x->speed, x->bpm, 0);
}
/* how far open, 0 .. 1, at a place in the song. part: how much of each part is left; edge: in 1/16 notes, at most half of the part or of the gap */
static inline float fx_gate_at(const struct fx_gate_pattern *g, double beats, float part, float edge)
{
    double turns = beats * 4. / (double)g->len;
    float p = (float)(turns - (double)(int)turns) * g->len, best = 0.f;
    if (p < 0.f) p += g->len;
    for (int i = 0; i < GATE_PARTS && g->part[i].open > 0.f; i++) {
        float t = p - g->part[i].at, open = part * g->part[i].open, e = edge < 0.5f * open ? edge : 0.5f * open, a, b;
        if (t > open) t -= g->len;                                       /* the next time round: it may be opening already */
        a = cfx_smoothstep(cfx_clamp(1.f + t / e, 0.f, 1.f)); b = cfx_smoothstep(cfx_clamp((open - t) / e, 0.f, 1.f));
        if (b < a) a = b;
        if (a > best) best = a;
    }
    return best;
}
/* TRANS's LEVEL: what is heard in the gaps, and how much of a part is left. How far open it is at a place in the song (0 .. 1). Also for drawing it */
static inline float fx_gate_rest(float L) { float g = 1.f - 2.f * L; return g > 0.f ? g * g : 0.f; }
static inline float fx_gate_part(float L) { return L > 0.5f ? 1.f - 1.75f * (L - 0.5f) : 1.f; }
static inline float fx_gate_gain(int plays, double beats, float L, float bpm)
{
    float rest = fx_gate_rest(L);
    return rest + (1.f - rest) * fx_gate_at(&FX_GATE[plays], beats, fx_gate_part(L), GATE_EDGE * bpm / 15000.f);
}
/* towards `to`, never steeper than an edge of 2 ms: a jump may land on an edge */
static inline float fx_gate_step(float is, float to, const struct fx_in *x, int n)
{
    float most = (float)n / (0.00133f * x->sr);
    return is + cfx_clamp(to - is, -most, most);
}
static void fx_gate_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_gate *s = st;
    const float lead = GATE_TURN * x->bpm / 60.f;
    double end = x->pos + (double)x->step * n;
    float jump = (float)(x->pos - s->next), k;
    int plays = fx_gate_plays(x->pick, x->speed, x->bpm, s->plays);
    int turns = jump > 0.01f || jump < -0.01f || (x->grid && s->from != 0.);                             /* cue, loop, another song: at once */
    if (x->grid) s->from = 0.;
    s->next = end; end -= s->from;
    if (plays != s->plays) {                                             /* another pattern: on the beat; another speed: where both begin */
        double per = 24. / fx_gate_both(plays, s->plays), at = end * per;
        at -= (double)(int)at;
        if ((float)(at < 0. ? at + 1. : at) + lead * (float)per >= 1.f) { s->plays = plays; turns = 1; }
    }
    if (turns) { s->was = s->is; s->turn = 0.f; }
    s->turn = s->turn + (float)n / (GATE_TURN * x->sr) > 1.f ? 1.f : s->turn + (float)n / (GATE_TURN * x->sr);
    k = cfx_smoothstep(s->turn);
    s->is = fx_gate_step(s->is, fx_mix(s->was, fx_gate_gain(s->plays, end, x->lv, x->bpm), k), x, n);
    fx_to(&s->g, s->is, n);
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mul(v2_all(fx_next(&s->g)), v2_get(in + 2 * i)));
}
#endif
