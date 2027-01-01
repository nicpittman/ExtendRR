/* bm_core.c -- ExtendRR: beatmatch practice, the game itself. See bm_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How a lock is found. About 3 % of position readings come from an audio block that is a few ms old,
 * so one reading says little: the readings of one beat are collected and their median is that beat's
 * offset. Eight beats in a row within the level's tolerance are a lock if the tempo is right too:
 * close enough to score, and to keep the beats within twice the tolerance for 32 more. Without that
 * a deck that only drifts through the right place would count.
 */
#include <string.h>
#include "bm_core.h"

const struct bm_level bm_levels[BM_LEVELS] = {
    /* tol    tempo 0   par     limit   hold  help */
    { 35000,  4000,   45000, 180000,  16, 1, 1 },
    { 25000,  3000,   40000, 150000,  16, 0, 1 },
    { 18000,  2500,   30000, 120000,  32, 0, 0 },
    { 12000,  1500,   25000,  90000,  32, 0, 0 },
    { 10000,  1000,   20000,  60000,  64, 0, 0 },
};

#define BPM_MIN      2000u          /* 20 BPM and 400 BPM x100: outside, the reading is not used */
#define BPM_MAX      40000u
#define START_MIN    5000           /* ppm: a round starts at least 0.5 % apart */
#define START_MAX    250000         /* 25 %: more than a fader can bridge in the normal ranges */
#define TEMPO_STEP   500            /* ppm: a tempo change that counts as a correction */
#define NUDGE_US     8000           /* two beats this far from where the tempo puts them = a nudge */
#define CORR_GAP_MS  2000u          /* events closer than this are one correction */
#define AHEAD        32             /* beats the lock must be good for, from the tempo difference */
#define GAP_MS       500u           /* no sample for this long: the beat is not judged */
#define LOST_DATA_MS 3000u
#define NO_POS_MS    15000u         /* before a lock: a track may start ahead of its first beat */
#define REF_STOP_MS  2000u
#define LEFT_MS      20000u
#define END_MS       4000u          /* a result stays at least this long */
#define FREE_CORR    4u

static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
static int32_t wrap(int64_t v, int32_t period)              /* to -period/2 .. period/2 */
{
    v %= period;
    if (v > period / 2) v -= period; else if (v < -(period / 2)) v += period;
    return (int32_t)v;
}
static int usable(const struct bm_deck *d)
{
    return (d->flags & BM_POS) && d->bpm_x100 >= BPM_MIN && d->bpm_x100 <= BPM_MAX && d->beat_q16 < (1LL << 40) && d->beat_q16 > -(1LL << 40);
}
static int32_t tempo_ppm(const struct bm_game *g, const struct bm_sample *s)
{
    uint32_t r = s->d[g->ref].bpm_x100 * g->mul[g->ref], m = s->d[!g->ref].bpm_x100 * g->mul[!g->ref];
    return (int32_t)((int64_t)m * 1000000 / r - 1000000);
}

/* ---- score ---- */
static uint8_t ramp(int64_t v, int64_t full, int64_t zero, int pts)
{
    if (v <= full) return (uint8_t)pts;
    return v >= zero ? 0 : (uint8_t)((pts * (zero - v) + (zero - full) / 2) / (zero - full));
}
struct bm_score bm_score_of(const struct bm_level *l, const struct bm_result *r)
{
    struct bm_score s;
    uint32_t minus = (r->corr > FREE_CORR ? r->corr - FREE_CORR : 0) + 3 * r->corr_hold + 5 * r->lost;
    s.time = ramp(r->lock_ms, l->par_ms, l->limit_ms, 25);
    s.tempo = ramp(iabs(r->tempo_ppm), 300, l->tempo_zero_ppm, 25);
    s.hold = ramp(r->worst_us, 5000, l->tol_us * 3 / 2, 25);
    s.corr = minus < 15 ? (uint8_t)(15 - minus) : 0;
    s.one = r->bar_off == 0 ? 10 : 0;
    s.total = (uint8_t)(s.time + s.tempo + s.hold + s.corr + s.one);
    if (r->bar_off < 0) s.total = (uint8_t)((s.total * 100 + 45) / 90);       /* the bar cannot be judged: out of the other 90 */
    return s;
}

/* ---- rounds ---- */
void bm_init(struct bm_game *g, int level)
{
    memset(g, 0, sizeof *g);
    g->level = (uint8_t)(level < 0 ? 0 : level >= BM_LEVELS ? BM_LEVELS - 1 : level);
}
int bm_hides(const struct bm_game *g)
{
    return g->state == BM_READY || g->state == BM_MATCH || g->state == BM_HOLD || (g->state == BM_WAIT && g->why == BM_W_SHUFFLE);
}
static void end_round(struct bm_game *g, int state, int why)
{
    g->state = (uint8_t)state; g->why = (uint8_t)why; g->hint = BM_H_NONE;
    g->t_end = g->t_last; g->played_level = g->level;
}
static unsigned ladder(struct bm_game *g, int good, int bad)
{
    g->good = good ? g->good + 1 : 0; g->bad = bad ? g->bad + 1 : 0;
    if (g->good < 2 && g->bad < 2) return 0;
    int up = g->good >= 2;
    g->good = g->bad = 0;
    if (up ? g->level == BM_LEVELS - 1 : g->level == 0) return 0;
    if (up) g->level++; else g->level--;
    return up ? BM_E_LEVEL_UP : BM_E_LEVEL_DOWN;
}
static unsigned finish(struct bm_game *g)
{
    struct bm_result *r = &g->res;
    uint32_t top = 0, all = 0;
    r->tempo_ppm = (int32_t)(g->tempo_sum / (int64_t)g->hold_n);
    r->spread_us = (int32_t)(g->spread_sum / (int64_t)g->hold_n);
    r->drift_us = (g->tail_us[0] + g->tail_us[1] + g->tail_us[2] + g->tail_us[3] - g->head_us[0] - g->head_us[1] - g->head_us[2] - g->head_us[3]) / 4;
    for (uint32_t i = 0; i < 4; i++) { all += g->bar_votes[i]; if (g->bar_votes[i] > g->bar_votes[top]) top = i; }
    r->bar_off = all && g->bar_votes[top] * 4 > all * 3 ? (int8_t)top : -1;    /* three quarters must agree */
    end_round(g, BM_DONE, BM_W_NONE);
    g->score = bm_score_of(&bm_levels[g->level], r);
    g->points += g->score.total * (g->level + 1u);
    g->rounds++;
    if (g->score.total > g->best) g->best = g->score.total;
    return BM_E_DONE | ladder(g, g->score.total >= 80, g->score.total < 40);
}
static void fresh_beats(struct bm_game *g) { g->bin_n = 0; g->win_n = 0; g->have_pred = 0; g->out_n = 0; g->side = 0; }
static unsigned correction(struct bm_game *g)
{
    int same = g->warm && g->t_last - g->t_corr < CORR_GAP_MS;
    g->t_corr = g->t_last; g->warm = 1;
    if (same) return 0;
    if (g->state == BM_HOLD) g->res.corr_hold++; else g->res.corr++;
    return BM_E_CORRECTION;
}
static unsigned lose(struct bm_game *g)
{
    g->state = BM_MATCH; g->res.lost++; g->win_n = 0; g->out_n = 0;
    return BM_E_LOST;
}

/* ---- one beat ---- */
static int32_t median(int32_t *v, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++) {
        int32_t x = v[i]; uint32_t k = i;
        for (; k && v[k - 1] > x; k--) v[k] = v[k - 1];
        v[k] = x;
    }
    return v[n / 2];
}
static unsigned beat_done(struct bm_game *g, int32_t beat_us)
{
    const struct bm_level *l = &bm_levels[g->level];
    unsigned ev = 0;
    uint32_t n = g->bin_n;
    g->bin_n = 0;
    if (n < 3) return 0;                                    /* too few readings to say anything */
    int32_t off = wrap(median(g->bin, n), beat_us), ppm = g->tempo_ppm;        /* bin is in order now */
    int32_t slope = (int32_t)((int64_t)beat_us * ppm / 1000000);            /* what one beat adds to the offset */
    if (!g->have_pred) { g->have_pred = 1; g->pred_us = off; g->corr_ppm = ppm; }
    else {
        int32_t e = wrap((int64_t)off - g->pred_us - slope, beat_us);
        int8_t side = e > NUDGE_US ? 1 : e < -NUDGE_US ? -1 : 0;
        if ((side && side == g->side) || iabs(ppm - g->corr_ppm) >= TEMPO_STEP) { ev |= correction(g); g->pred_us = off; g->corr_ppm = ppm; g->side = 0; }
        else {                                              /* one odd beat may be the readings: wait for the next */
            g->side = side;
            g->pred_us = wrap((int64_t)g->pred_us + slope + (side ? 0 : e / 8), beat_us);       /* e / 8: follow the grids' own rounding */
        }
    }
    g->off_us = off;
    int64_t later = (int64_t)off + (int64_t)slope * AHEAD;
    int steady = later <= 2 * l->tol_us && later >= -2 * l->tol_us && iabs(ppm) < l->tempo_zero_ppm;
    g->hint = !l->arrows ? BM_H_NONE : !steady && iabs(slope) * AHEAD > l->tol_us ? (ppm > 0 ? BM_H_SLOWER : BM_H_FASTER)
            : iabs(off) > l->tol_us / 2 ? (off < 0 ? BM_H_PUSH : BM_H_BACK) : BM_H_NONE;
    if (g->state == BM_MATCH) {
        if (iabs(off) > l->tol_us) { g->win_n = 0; return ev; }
        g->win_t[g->win_n++ % BM_WIN] = g->bin_t;
        if (g->win_n < BM_WIN || !steady) return ev;
        g->state = BM_HOLD;
        uint32_t from = g->win_t[g->win_n % BM_WIN];        /* the first of the eight, or the last correction if that came later */
        if (g->warm && (int32_t)(g->t_corr - from) > 0) from = g->t_corr;
        g->res.lock_ms = from - g->t_start;
        g->res.worst_us = 0; g->hold_n = 0; g->out_n = 0; g->tempo_sum = g->spread_sum = 0; g->res.range_us = 0;
        memset(g->bar_votes, 0, sizeof g->bar_votes);
        return ev | BM_E_LOCKED;
    }
    g->out_n = iabs(off) > l->tol_us * 3 / 2 ? g->out_n + 1 : 0;
    if (g->out_n >= 2) return ev | lose(g);
    if (iabs(off) > g->res.worst_us) g->res.worst_us = iabs(off);
    if (g->hold_n < 4) g->head_us[g->hold_n] = off;
    g->tail_us[g->hold_n++ % 4] = off;
    g->tempo_sum += ppm; g->spread_sum += g->bin[n * 3 / 4] - g->bin[n / 4];
    if (g->bin[n - 1] - g->bin[0] > g->res.range_us) g->res.range_us = g->bin[n - 1] - g->bin[0];
    return g->hold_n >= l->hold ? ev | finish(g) : ev;
}
static unsigned reading(struct bm_game *g, const struct bm_sample *s)
{
    const struct bm_deck *r = &s->d[g->ref], *m = &s->d[!g->ref];
    int64_t R = r->beat_q16 * g->mul[g->ref], M = m->beat_q16 * g->mul[!g->ref];
    int32_t beat_us = (int32_t)(6000000000LL / (r->bpm_x100 * g->mul[g->ref]));
    unsigned ev = 0;
    if (g->bin_n && ((R >> 16) != g->bin_i || R < g->bin_last - 32768 || (s->t_ms - g->bin_t) * 2000u > (uint32_t)beat_us * 3u)) {
        ev = beat_done(g, beat_us);
        if (g->state != BM_MATCH && g->state != BM_HOLD) return ev;
    }
    g->tempo_ppm = tempo_ppm(g, s);
    int32_t off = wrap(M - R, 65536);
    int32_t us = (int32_t)((int64_t)off * beat_us / 65536);
    if (!g->bin_n) { g->bin_i = R >> 16; g->bin_t = s->t_ms; }
    else us = g->bin[0] + wrap((int64_t)us - g->bin[0], beat_us);           /* half a beat off: do not flip sides within a beat */
    g->bin_last = R;
    if (g->bin_n < BM_BIN) g->bin[g->bin_n++] = us;
    if (g->state == BM_HOLD && g->mul[0] == g->mul[1] && r->bar - 1u < 4 && m->bar - 1u < 4) {
        int64_t whole = (M - R - off) / 65536;              /* the DJ's beat i belongs to the reference's beat i - whole */
        int64_t k = (int64_t)m->bar - r->bar - ((M >> 16) - whole - (R >> 16));
        g->bar_votes[(uint32_t)k & 3]++;
    }
    return ev;
}

/* ---- states ---- */
static int waiting_for(struct bm_game *g, const struct bm_sample *s)
{
    int why = BM_W_NONE;
    g->who = 0;
    for (int i = 0; i < 2 && !why; i++)
        for (int d = 0; d < 2; d++) {
            const struct bm_deck *k = &s->d[d];
            if (i == 0 ? !(k->flags & BM_LOADED) : !(k->flags & BM_GRID) || k->bpm_x100 < BPM_MIN || k->bpm_x100 > BPM_MAX) {
                g->who |= (uint8_t)(1 << d); why = i ? BM_W_NOGRID : BM_W_LOAD;
            }
        }
    if (why) return why;
    if ((s->d[0].flags | s->d[1].flags) & BM_SYNC) return BM_W_SYNC;
    int p0 = !!(s->d[0].flags & BM_PLAYING), p1 = !!(s->d[1].flags & BM_PLAYING);
    if (!p0 && !p1) return BM_W_PLAY_ONE;
    if (p0 && p1) { if (g->state != BM_READY) return BM_W_STOP_ONE; }       /* else the round starts now, ref stays */
    else g->ref = (uint8_t)p1;
    uint32_t r = s->d[g->ref].bpm_x100, m = s->d[!g->ref].bpm_x100;
    g->mul[0] = g->mul[1] = 1;                              /* 87 against 174: count the slower one double */
    if (m * 1000 > r * 1414) g->mul[g->ref] = 2; else if (r * 1000 > m * 1414) g->mul[!g->ref] = 2;
    int32_t ppm = iabs(tempo_ppm(g, s));
    return ppm > START_MAX ? BM_W_TOO_FAR : ppm < START_MIN ? BM_W_SHUFFLE : BM_W_NONE;
}
static unsigned idle(struct bm_game *g, const struct bm_sample *s)
{
    int why = waiting_for(g, s);
    if (why) { g->state = BM_WAIT; g->why = (uint8_t)why; return 0; }
    g->why = BM_W_NONE;
    if (!(s->d[0].flags & s->d[1].flags & BM_PLAYING)) {
        unsigned ev = g->state != BM_READY ? BM_E_READY : 0;
        g->state = BM_READY;
        return ev;
    }
    g->state = BM_MATCH; g->hint = BM_H_NONE; g->played_level = g->level;
    memset(&g->res, 0, sizeof g->res); memset(&g->score, 0, sizeof g->score);
    g->res.bar_off = -1; g->hold_n = 0; g->warm = 0; g->last_play = 1;
    g->t_start = g->t_ref = g->t_mine = g->t_pos = s->t_ms;
    g->track[0] = s->d[0].track; g->track[1] = s->d[1].track; g->tempo_ppm = tempo_ppm(g, s);
    fresh_beats(g);
    return BM_E_START;
}
static unsigned round_on(struct bm_game *g, const struct bm_sample *s, uint32_t dt)
{
    const struct bm_deck *r = &s->d[g->ref], *m = &s->d[!g->ref];
    unsigned ev = 0;
    int why = 0, rp = !!(r->flags & BM_PLAYING), mp = !!(m->flags & BM_PLAYING);
    if (rp) g->t_ref = s->t_ms;
    if (mp) g->t_mine = s->t_ms;
    if (!rp || !mp || (usable(r) && usable(m))) g->t_pos = s->t_ms;
    if ((r->flags | m->flags) & BM_SYNC) why = BM_V_SYNC;
    else if (!(r->flags & m->flags & BM_LOADED) || s->d[0].track != g->track[0] || s->d[1].track != g->track[1]) why = BM_V_LOADED;
    else if (s->t_ms - g->t_ref > REF_STOP_MS) why = BM_V_REF_STOP;
    else if (s->t_ms - g->t_mine > LEFT_MS) why = BM_V_LEFT;
    else if (dt > LOST_DATA_MS || s->t_ms - g->t_pos > (g->state == BM_HOLD ? LOST_DATA_MS : NO_POS_MS)) why = BM_V_NO_DATA;
    if (why) { end_round(g, BM_VOID, why); return BM_E_VOID; }
    if (dt > GAP_MS) g->bin_n = 0;
    if (mp != g->last_play) {                               /* dropping the track in again is one correction, and breaks a lock */
        if (g->state == BM_HOLD) ev |= lose(g);
        if (mp) ev |= correction(g);
        fresh_beats(g);
        g->last_play = (uint8_t)mp;
    }
    if (rp && mp && usable(r) && usable(m)) ev |= reading(g, s);
    if (g->state == BM_MATCH && s->t_ms - g->t_start > bm_levels[g->level].limit_ms) {
        end_round(g, BM_TIMEOUT, BM_W_NONE);
        ev |= BM_E_TIMEOUT | ladder(g, 0, 1);
    }
    return ev;
}
unsigned bm_feed(struct bm_game *g, const struct bm_sample *s)
{
    uint32_t dt = s->t_ms - g->t_last;
    if (g->any && (dt == 0 || dt > 0x7fffffffu)) {          /* the clock stands or goes back: not a sample */
        if (dt == 0 || ++g->back < 10) return 0;
        dt = LOST_DATA_MS + 1;                              /* ten in a row: it is another clock, and no round survives that */
    }
    g->back = 0;
    if (!g->any) dt = 0;
    g->any = 1; g->t_last = s->t_ms;
    if (g->state == BM_MATCH || g->state == BM_HOLD) return round_on(g, s, dt);
    if (g->state >= BM_DONE) {                              /* the result stays until one deck stops or gets another track */
        int both = (s->d[0].flags & s->d[1].flags & BM_PLAYING) && s->d[0].track == g->track[0] && s->d[1].track == g->track[1];
        if (s->t_ms - g->t_end < END_MS || both) return 0;
        g->state = BM_WAIT;
    }
    return idle(g, s);
}
