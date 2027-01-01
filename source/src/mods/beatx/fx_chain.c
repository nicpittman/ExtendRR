/* fx_chain.c -- ExtendRR: see fx_chain.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "fx_chain.h"
#include "fx_guard.h"

enum { T_ECHO = 1, T_REVERB = 3, T_CRUSH = 5, T_TRANS = 6, T_GATE = 7, T_ROLL = 8, T_FILTER = 10, T_FLANGER = 11, T_SPACE = 12, T_JET = 15 };           /* tiles */
const char *const FX_SHORT[FXT_N] = {
    "DELAY", "ECHO", "SPIRAL", "REVERB", "PITCH", "CRUSH",
    "TRANS", "GATE", "ROLL", "REVROLL", "FILTER", "FLANGER",
    "SPACE", "NOISE", "TREMOLO", "JET", "VOWEL", "PHONE", "RISER",
};
const struct fx_chain FX_CHAIN[FX_CHAINS - 1] = {
    { T_ECHO,   T_GATE,   0, { -1, 0 } },     /* the tension before a drop: the repeats go on, chopped to the beat */
    { T_REVERB, T_GATE,   0, { -1, 0 } },     /* trance gate over a pad or a held chord: the hall fills it up, the gate cuts it */
    { T_ECHO,   T_FILTER, 0, { -1, -1 } },    /* a vocal or a break leaves as an echo that opens and closes with the beat */
    { T_ECHO,   T_CRUSH,  0, { -1, 0 } },     /* the same, dirty: an old sampler's echo */
    { T_ROLL,   T_CRUSH,  0, { -1, 0 } },     /* a fill: the roll gets rougher as LEVEL goes up, then the drop is clean */
};

struct fx_parts fx_parts(int tile, int own)
{
    struct fx_parts p = { { -1, -1 }, 0, { -1, -1 }, -1 };
    int beat = 0, k = tile - FXT_N;
    if (tile < 0 || k >= FX_CHAINS || (k == FX_OWN && own < 0)) return p;
    if (k < 0) p.tile[0] = (int8_t)tile;
    else if (k == FX_OWN) { p.tile[0] = (int8_t)(own & 255); p.tile[1] = (int8_t)(own >> 8); }
    else { p.tile[0] = FX_CHAIN[k].first; p.tile[1] = FX_CHAIN[k].second; beat = FX_CHAIN[k].beat; }
    const struct fx_tile *a = &FX_TILE[p.tile[0]];
    if (k >= 0 && (p.tile[1] < 0 || p.tile[1] >= FXT_N || FX_TILE[p.tile[1]].ours < 0)) { p.tile[0] = p.tile[1] = -1; return p; }      /* cannot be */
    p.stock = a->stock;
    p.f[0] = a->ours;
    if (k < 0) { p.beat = a->ours >= 0 ? 0 : -1; return p; }
    int second = FX_TILE[p.tile[1]].ours;
    if (a->ours < 0) { p.f[0] = (int8_t)second; return p; }              /* the player's own BEAT works on its own effect */
    p.f[1] = (int8_t)second;
    if (FX_LIST[a->ours].picks == 1 && FX_LIST[second].picks > 1) beat = 1;                      /* the first has no use for it */
    if (FX_LIST[p.f[beat]].picks > 1) p.beat = (int8_t)beat;
    return p;
}
int fx_chain_can(int first, int second)
{
    if (first < 0 || first >= FXT_N || second >= FXT_N) return 0;
    return second < 0 || (second != first && FX_TILE[second].ours >= 0);
}
void fx_chain_name(char *o, size_t cap, int first, int second)
{
    snprintf(o, cap, "%s+%s", first >= 0 && first < FXT_N ? FX_SHORT[first] : "?", second >= 0 && second < FXT_N ? FX_SHORT[second] : "?");
}

static int in_players(int t) { return FX_TILE[t].ours < 0; }             /* it plays in the player's own place */
static const int8_t STAND[][2] = { { T_TRANS, T_GATE }, { T_FLANGER, T_JET }, { T_REVERB, T_SPACE } };      /* a stock effect, and the one of ours that does the same; the best one first */
struct fx_join fx_join(int a, int b, int x, int two)
{
    struct fx_join j = { (int8_t)x, -1, -1, FXJ_JOINS, -1 };
    if (a < 0 || x == a) return j;
    if (two > 1 && b < 0 && in_players(a) && in_players(x)) for (unsigned i = 0; i < sizeof STAND / sizeof *STAND; i++) {
        if (STAND[i][0] != a && STAND[i][0] != x) continue;
        return (struct fx_join){ (int8_t)(STAND[i][0] == x ? a : x), STAND[i][1], -1, FXJ_JOINS, STAND[i][0] };
    }
    j.gone = (int8_t)a;                                                  /* the older one, but for the cases below */
    if (in_players(a) && in_players(x)) { j.b = (int8_t)b; j.why = FXJ_STOCK; }
    else if (!two) j.why = FXJ_MEMORY;
    else if (b >= 0) {
        j.why = FXJ_MOST;
        if (in_players(x)) j.b = (int8_t)b;
        else if (in_players(a)) { j.a = (int8_t)a; j.b = (int8_t)x; j.gone = (int8_t)b; }
        else { j.a = (int8_t)b; j.b = (int8_t)x; }
    } else {
        j.gone = -1;
        if (in_players(x)) j.b = (int8_t)a; else { j.a = (int8_t)a; j.b = (int8_t)x; }
    }
    return j;
}
void fx_join_says(char *o, size_t cap, const struct fx_join *j, int x)
{
    const char *gone = j->gone >= 0 ? FX_TILE[(int)j->gone].name : "";
    if (j->gone < 0 && j->stand >= 0) snprintf(o, cap, "Both on. %s plays as %s: the player can run one stock effect at a time", FX_TILE[(int)j->stand].name, FX_TILE[(int)j->b].name);
    else if (j->gone < 0) o[0] = 0;
    else if (j->why == FXJ_STOCK) snprintf(o, cap, "%s is off: only one stock effect at a time. A + can be added to %s", gone, FX_TILE[x].name);
    else if (j->why == FXJ_MOST) snprintf(o, cap, "%s is off: two BEAT FX and one COLOR FX at a time", gone);
    else snprintf(o, cap, "%s is off: not enough memory for two effects", gone);
}

float fx_loudest(const float *lr, int n)
{
    fx_v4 m = v4_all(0.f); float top; int i = 0;
    for (; i + 4 <= 2 * n; i += 4) m = v4_max(m, v4_abs(v4_get(lr + i)));
    top = v4_top(m);
    for (; i < 2 * n; i++) if (cfx_absf(lr[i]) > top) top = cfx_absf(lr[i]);
    return top < CFX_IN_MAX ? top : 1.f;                                 /* a bad number: full scale */
}

#define TIGHT 0.97f                      /* as in fx_unit.c: turned down from here on, -0.26 dB under what it may reach */
void fx_chain_hold(float *gain, float *lr, int n, float song, float song_now, int act, float sr)
{
    float most = song > 1.f ? song : 1.f, lim;
    lim = TIGHT * most > song_now ? TIGHT * most : song_now;             /* the plain song is never touched */
    if (lim > 0.9998f * most) lim = 0.9998f * most;
    for (int i = 0; i < n; i += FX_PIECE) {
        float p[2 * FX_PIECE], top; int m = n - i < FX_PIECE ? n - i : FX_PIECE;
        fx_take(p, lr + 2 * i, m);
        top = fx_peak(p);
        if (*gain >= 1.f && (!act || top <= song_now)) continue;
        fx_guard(gain, p, act ? lim : 1e9f, act ? most : 2e9f, (float)m / sr, top > song_now ? 0.08f : 0.004f, m);
        fx_give(lr + 2 * i, p, m);
    }
}
