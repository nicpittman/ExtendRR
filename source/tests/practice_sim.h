/* practice_sim.h -- ExtendRR: two decks and a DJ on paper, for host_practice_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The decks run exactly; what the game reads goes through a noise model. NOISE_UNIT is the one the
 * jump tests use (harness_jump.c: positions move once per 128-sample audio block, 3 % of the readings
 * come from a block 3 to 12 ms old). Uniform and wandering errors of any size are added on top to
 * find out how much the lock test stands. The DJ hears offset and drift with an error of their own
 * and answers with the slider (steps of 0.02 %) and the jog.
 */
#include "../src/mods/practice/bm_core.h"

enum { NOISE_NONE, NOISE_UNIT };
struct sim {
    struct bm_game g;
    double t, beat[2], bpm[2], tempo[2], bend_ms;       /* t in ms; bpm of the track; tempo 1.0 = as recorded */
    int play[2], sync[2], bar0[2]; unsigned track[2], flags[2];
    int noise; double uni, wander, old, step, w[2];     /* uni: each reading +- ms; wander: slow error, +- ms; old: share of late blocks */
    unsigned ev; int n[10];                             /* events: all so far, and how often each */
    unsigned long long rng; long feeds;
};
static double rnd(struct sim *s) { s->rng = s->rng * 6364136223846793005ULL + 1442695040888963407ULL; return (double)(s->rng >> 40) / 16777216.0; }
static double pm(struct sim *s, double a) { return a * (2 * rnd(s) - 1); }
static double beat_ms(const struct sim *s, int d) { return 60000.0 / (s->bpm[d] * s->tempo[d]); }
/* how far deck 2 is ahead of deck 1, to the nearest beat of the faster one, ms */
static double true_off(const struct sim *s)
{
    double a = s->beat[0], b = s->beat[1], r = s->bpm[1] / s->bpm[0];
    if (r > 1.414) a *= 2; else if (r < 1 / 1.414) b *= 2;
    double o = b - a, ms = fmin(beat_ms(s, 0), beat_ms(s, 1));
    return (o - floor(o + 0.5)) * ms;
}
static void sim_new(struct sim *s, int level, double bpm1, double bpm2, unsigned long long seed)
{
    memset(s, 0, sizeof *s);
    bm_init(&s->g, level);
    s->bpm[0] = bpm1; s->bpm[1] = bpm2; s->tempo[0] = s->tempo[1] = 1; s->step = 20; s->t = 1000;
    s->track[0] = 1; s->track[1] = 2; s->beat[0] = 16; s->beat[1] = 0; s->play[0] = 1;
    s->flags[0] = s->flags[1] = BM_LOADED | BM_GRID | BM_POS;
    s->rng = seed * 7919 + 12345;
}
static struct bm_sample sim_sample(struct sim *s)
{
    struct bm_sample q;
    memset(&q, 0, sizeof q);
    q.t_ms = (unsigned)(long long)s->t;
    for (int d = 0; d < 2; d++) {
        double late = 0, ms = beat_ms(s, d);
        if (s->play[d] && s->noise == NOISE_UNIT) {
            double at = s->t + 0.3 * d;                                     /* deck 2 is read 0.3 ms later: now and then a block further */
            late = s->t - floor(at / 2.9025) * 2.9025;                      /* the block the engine last finished */
            if (rnd(s) < (s->old ? s->old : 0.03)) late += 3 + rnd(s) * 9;
        }
        s->w[d] += pm(s, s->wander / 8); s->w[d] *= 0.995;                  /* wanders over about 4 s */
        if (s->w[d] > s->wander) s->w[d] = s->wander; else if (s->w[d] < -s->wander) s->w[d] = -s->wander;
        double b = s->beat[d] + (pm(s, s->uni) + s->w[d] - late) / ms;
        long long i = (long long)floor(b);
        q.d[d].flags = s->flags[d] | (s->play[d] ? BM_PLAYING : 0) | (s->sync[d] ? BM_SYNC : 0);
        q.d[d].track = s->track[d]; q.d[d].bpm_x100 = (unsigned)(s->bpm[d] * s->tempo[d] * 100 + 0.5);
        q.d[d].beat_q16 = (long long)floor(b * 65536);
        q.d[d].bar = (unsigned)((i + s->bar0[d]) % 4 + 4) % 4 + 1;
    }
    return q;
}
static unsigned sim_step(struct sim *s)
{
    double dt = s->step * (1 + pm(s, 0.05));
    if (rnd(s) < 0.01) dt += 2;                                             /* a slow reading */
    s->t += dt;
    for (int d = 0; d < 2; d++) if (s->play[d]) s->beat[d] += dt / beat_ms(s, d);
    double b = s->bend_ms > 6 ? 6 : s->bend_ms < -6 ? -6 : s->bend_ms;       /* a nudge: up to 6 ms per 20 ms, like a push on the jog */
    if (s->play[1]) { s->beat[1] += b / beat_ms(s, 1); s->bend_ms -= b; }
    struct bm_sample q = sim_sample(s);
    unsigned ev = bm_feed(&s->g, &q);
    s->feeds++; s->ev |= ev;
    for (int i = 0; i < 10; i++) if (ev >> i & 1) s->n[i]++;
    return ev;
}
/* runs until one of the events, or ms have passed; the events of the last step */
static unsigned sim_until(struct sim *s, unsigned stop, double ms)
{
    for (double end = s->t + ms; s->t < end;) { unsigned e = sim_step(s); if (e & stop) return e; }
    return 0;
}
/* READY, then the DJ's deck starts `off` ms away from the reference's beat */
static unsigned sim_start(struct sim *s, double off)
{
    sim_until(s, BM_E_READY, 6000);
    if (s->g.state != BM_READY) return 0;
    double r = s->beat[0] * (s->bpm[1] / s->bpm[0] > 1.414 ? 2 : 1), m = s->bpm[1] / s->bpm[0] < 1 / 1.414 ? 2 : 1;
    s->beat[1] = (floor(r) - 8 * m) / m;                                    /* whole beats away: on the grid of the faster deck */
    s->beat[1] += (r - floor(r)) / m + off / beat_ms(s, 1);
    s->play[1] = 1;
    return sim_step(s);
}
/* match the tempo exactly or `err` (fraction) away from it */
static void match_tempo(struct sim *s, double err)
{
    double r = s->bpm[1] / s->bpm[0], f = r > 1.414 ? 2 : r < 1 / 1.414 ? 0.5 : 1;
    s->tempo[1] = s->bpm[0] * s->tempo[0] * f / s->bpm[1] * (1 + err);
}
/* the DJ: every `think` beats, hears the offset (+- hear ms), moves the slider by gain x the drift heard
 * and the jog by gain x the offset. Counts own moves in *moves. Stops at an end event. */
struct dj { double wait_ms, think, hear, gain, dead_ms; };
static unsigned sim_dj(struct sim *s, struct dj j, int *moves)
{
    double last = 0, ref = s->beat[0]; int have = 0;
    unsigned end = BM_E_DONE | BM_E_TIMEOUT | BM_E_VOID, e = sim_until(s, end, j.wait_ms);
    while (!e && s->t < 1e6) {
        e = sim_until(s, end, j.think * beat_ms(s, 0));
        double o = true_off(s) + pm(s, j.hear), n = s->beat[0] - ref, ms = beat_ms(s, 0);
        ref = s->beat[0];
        int act = 0;
        if (have) {
            double drift = o - last; if (drift > ms / 2) drift -= ms; if (drift < -ms / 2) drift += ms;
            double d = drift / (n * ms);                                    /* fraction the deck is too fast */
            double q = floor(-d * j.gain / 0.0002 + 0.5) * 0.0002;
            if (fabs(drift) > j.dead_ms) { s->tempo[1] *= 1 + q; act = 1; }
        }
        if (fabs(o) > j.dead_ms) { s->bend_ms -= o * j.gain; o -= o * j.gain; act = 1; }
        last = o; have = 1; *moves += act;
    }
    return e;
}
