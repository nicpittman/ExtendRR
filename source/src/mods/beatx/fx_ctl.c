/* fx_ctl.c -- ExtendRR: see fx_ctl.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "fx_chain.h"

const char *const FX_TILE_ROW[FXT_ROWS] = { "ECHO, TONE", "RHYTHM", "MORE" };
const struct fx_tile FX_TILE[FXT_N] = {
    { "DELAY", 6, -1 }, { "ECHO", 5, -1 }, { "SPIRAL", 7, -1 }, { "REVERB", 1, -1 }, { "PITCH", 8, -1 }, { "CRUSH", 0, FXL_CRUSH },
    { "TRANS", 2, -1 }, { "TRANS GATE", 0, FXL_TRANS_GATE }, { "ROLL", 3, -1 }, { "REV ROLL", 0, -1 }, { "FILTER", 0, FXL_SWEEP }, { "FLANGER", 4, -1 },
    { "SPACE", 0, FXL_SPACE }, { "NOISE UP", 0, FXL_NOISE_UP }, { "TREMOLO", 0, FXL_TREMOLO }, { "JET", 0, FXL_JET }, { "VOWEL", 0, FXL_VOWEL }, { "PHONE", 0, FXL_PHONE }, { "NOISE RISER", 0, FXL_RISER },
};
const char *const FX_WAY_NAME[FXW_N] = { "CUT", "ECHO OUT", "BACKSPIN" };

void fx_ctl_init(struct fx_ctl *c, float *mem)
{
    memset(c, 0, sizeof *c);
    c->tile = c->own = c->was = c->was_own = -1; c->speed = FX_SPEED_FIRST; c->beats = 1.f; c->bpm = 120.f; c->ch = FXC_NONE; c->hold = 1.f;
    for (int i = 0; i < FXL_N; i++) { c->pick[i] = FX_LIST[i].first; c->part[i] = 100; }
    for (int i = 0; i < FX_CHAINS - 1; i++) { struct fx_parts p = fx_parts(FXT_N + i, -1); c->chain_pick[i] = p.beat >= 0 ? FX_CHAIN[i].pick[(int)p.beat] : 0; }
    fx_rack_init(&c->rack, mem, FXP_N);
}

static struct fx_parts parts(const struct fx_ctl *c) { return fx_parts(FX_GET(&c->tile), FX_GET(&c->own)); }
/* where BEAT stands for one of the two, where that is a choice. Set by hand is only what BEAT is on: MANUAL left on TRANS GATE is STEADY in a chain */
static int pick_of(const struct fx_ctl *c, int tile, const struct fx_parts *p, int i)
{
    int k = tile - FXT_N, f = p->f[i], v;
    const struct fx_def *d = &FX_LIST[f];
    if (k < 0) v = FX_GET(&c->pick[f]);
    else if (i == p->beat) v = FX_GET(&c->chain_pick[k]);
    else {
        v = k == FX_OWN ? FX_GET(&c->pick[f]) : FX_CHAIN[k].pick[p->f[1] < 0 ? 1 : i];
        if (d->manual && v == d->manual) v = 0;
    }
    return v >= 0 && (v < d->picks || !d->picks) ? v : 0;                /* OWN was put together anew this moment: never a choice the effect does not have */
}

void fx_ctl_run(struct fx_ctl *c, const struct fx_look *k, float sr, float *lr, int n)
{
    int tile = FX_GET(&c->tile), own = FX_GET(&c->own); struct fx_parts p = fx_parts(tile, own);
    int held = FX_GET(&c->held), here = p.stock ? k->type == p.stock : k->trans, chain = p.tile[1] >= 0, ch;
    unsigned echo = FX_GET(&c->echo), drop = FX_GET(&c->drop);
    if (drop != c->dropped) { c->dropped = drop; c->gone = drop != 0; }      /* 0: another one was chosen meanwhile */
    if (!k->on) c->gone = 0;
    /* The page took another one and the player's own effect follows a moment later: ours goes on until it is there, so that one of the
     * two can come and go without a hole in the other */
    if (tile != c->was || own != c->was_own) { c->coming = k->on && tile >= 0 && c->was >= 0 ? (int)(0.3f * sr) : 0; c->was = tile; c->was_own = own; }
    if (here || !k->on) c->coming = 0;
    else if (c->coming > 0) { c->coming = c->coming > n ? c->coming - n : 0; here = 1; }
    c->since = held == 2 ? c->since + n : 0;
    if (held == 2 && (!k->on || (float)c->since > 0.3f * sr)) held = 0;  /* the song comes back when the effect is off, not before */
    int makes = 0;
    for (int i = 0; i < FXP_N; i++) makes |= p.f[i] >= 0 && FX_LIST[(int)p.f[i]].zero;
    c->low = makes && (c->low || k->level <= FX_ZERO);
    struct fx_want w[FXP_N];
    for (int i = 0; i < FXP_N; i++) {
        w[i] = (struct fx_want){ .fx = p.f[i] >= 0 && here ? &FX_LIST[(int)p.f[i]] : NULL, .on = k->on, .level = fx_part_level(&p, i, k->level), .beats = k->beats, .speed = FX_GET(&c->speed) };
        if (p.f[i] >= 0) { w[i].pick = pick_of(c, tile, &p, i); w[i].level *= (float)FX_GET(&c->part[(int)p.f[i]]) / 100.f; }
        if (p.f[i] >= 0 && FX_LIST[(int)p.f[i]].zero && !c->low) w[i].level = 0.f;      /* a knob left up: no noise out of nowhere */
    }
    ch = k->leaves || c->gone || FX_GET(&c->quiet) ? FXC_NONE : k->ch;
    fx_rack_set(&c->rack, FXP_KEYS, ch, &w[0]);
    fx_rack_set(&c->rack, FXP_KEPT, w[1].fx || fx_rack_busy(&c->rack, FXP_KEPT) ? ch : FXC_NONE, &w[1]);      /* one effect: the second place does nothing */
    fx_rack_way(&c->rack, echo, held != 0, k->on);
    fx_rack_run(&c->rack, k->ch, &k->at, sr, lr, n);
    if (chain) { c->song = k->song > c->song ? k->song : c->song * (1.f - 0.25f * (float)n / sr); }
    if (chain || c->hold < 1.f) fx_chain_hold(&c->hold, lr, n, c->song, k->song, chain, sr);
    else c->song = 0.f;
    float far = 0.f;
    for (int i = 0; i < FXP_N; i++) if (p.f[i] >= 0 && FX_LIST[(int)p.f[i]].far) far = fx_unit_far(&c->rack.p[i].u, &FX_LIST[(int)p.f[i]]);
    FX_SET(&c->on, k->on); FX_SET(&c->ch, k->ch); FX_SET(&c->level, (int)(k->level * 1000.f + 0.5f));
    FX_SET(&c->far, (int)(far * 1000.f)); FX_SET(&c->waits, makes && !c->low);
    float beats = k->beats, bpm = k->at.bpm;
    __atomic_store(&c->beats, &beats, __ATOMIC_RELAXED); __atomic_store(&c->bpm, &bpm, __ATOMIC_RELAXED); FX_SET(&c->grid, k->at.grid);
}

/* the effect BEAT goes through choices for, and where its choice is kept */
static int beat_on(const struct fx_ctl *c) { struct fx_parts p = parts(c); return p.beat >= 0 ? p.f[(int)p.beat] : -1; }
static int *kept(const struct fx_ctl *c, int f) { int k = FX_GET(&c->tile) - FXT_N; return (int *)(k >= 0 && k < FX_CHAINS ? &c->chain_pick[k] : &c->pick[f]); }

const struct fx_def *fx_ctl_def(const struct fx_ctl *c) { int f = beat_on(c); return f >= 0 ? &FX_LIST[f] : NULL; }
void fx_ctl_take(struct fx_ctl *c, int tile) { FX_SET(&c->tile, tile); }
void fx_ctl_own(struct fx_ctl *c, int first, int second)
{
    struct fx_parts p = fx_parts(FXT_N + FX_OWN, first | second << 8);
    if (p.beat >= 0) FX_SET(&c->chain_pick[FX_OWN], FX_GET(&c->pick[(int)p.f[(int)p.beat]]));      /* as it stands on the effect alone */
    FX_SET(&c->own, first | second << 8);
}
int  fx_ctl_choice(const struct fx_ctl *c) { int f = beat_on(c); return f >= 0 && FX_LIST[f].picks ? FX_GET(kept(c, f)) : -1; }
int  fx_ctl_stays(const struct fx_ctl *c)
{
    int tile = FX_GET(&c->tile); struct fx_parts p = fx_parts(tile, FX_GET(&c->own)); int i = p.f[1] < 0 ? 0 : p.beat == 1 ? 0 : 1;
    return p.tile[1] >= 0 && FX_LIST[(int)p.f[i]].picks > 1 ? pick_of(c, tile, &p, i) : -1;
}
void fx_ctl_beat(struct fx_ctl *c, int step)
{
    int f = beat_on(c), p;
    if (f < 0 || !FX_LIST[f].picks) return;
    p = FX_GET(kept(c, f)) + step;
    if (p >= 0 && p < FX_LIST[f].picks) FX_SET(kept(c, f), p);
}
int  fx_ctl_row(const struct fx_ctl *c, int *n)
{
    struct fx_parts p = parts(c); int f = beat_on(c);
    *n = f >= 0 ? FX_LIST[f].picks : 0;
    if (*n > 1) return f;
    *n = 0;
    if (FX_GET(&c->tile) != FXT_N + FX_OWN) return -1;
    for (int i = 0; i < 2; i++) if (i != p.beat && p.f[i] >= 0 && FX_LIST[(int)p.f[i]].picks > 1) { f = p.f[i]; *n = FX_LIST[f].picks - (FX_LIST[f].manual != 0); return f; }      /* by hand only where BEAT is its own */
    return -1;
}
int  fx_ctl_row_at(const struct fx_ctl *c)
{
    int n, f = fx_ctl_row(c, &n), v;
    if (f < 0) return -1;
    v = FX_GET(beat_on(c) == f ? kept(c, f) : (int *)&c->pick[f]);
    return v < n ? v : 0;
}
void fx_ctl_row_set(struct fx_ctl *c, int to)
{
    int n, f = fx_ctl_row(c, &n);
    if (f >= 0 && to >= 0 && to < n) FX_SET(beat_on(c) == f ? kept(c, f) : &c->pick[f], to);
}
void fx_ctl_keep(struct fx_ctl *c) { int f = beat_on(c); if (FX_GET(&c->tile) == FXT_N + FX_OWN && f >= 0 && FX_LIST[f].picks) FX_SET(&c->pick[f], FX_GET(&c->chain_pick[FX_OWN])); }
void fx_ctl_pick(struct fx_ctl *c, int f, int to)
{
    if (f < 0 || f >= FXL_N || to < 0 || to >= FX_LIST[f].picks) return;
    FX_SET(&c->pick[f], to);
    if (FX_GET(&c->tile) == FXT_N + FX_OWN && beat_on(c) == f) FX_SET(&c->chain_pick[FX_OWN], to);      /* else fx_ctl_keep brings the old one back */
}
int  fx_ctl_step(struct fx_ctl *c, int f, int step)
{
    int tile = FX_GET(&c->tile), first = beat_on(c) == f, n, v;
    if (f < 0 || f >= FXL_N || FX_LIST[f].picks < 2 || (tile >= FXT_N && tile != FXT_N + FX_OWN)) return 0;       /* a pair made up here keeps its choices */
    n = FX_LIST[f].picks - (!first && FX_LIST[f].manual);                /* by hand only where BEAT is its own (pick_of) */
    v = FX_GET(first ? kept(c, f) : &c->pick[f]);
    if (v >= n) v = 0;
    v += step;
    if (v >= 0 && v < n) fx_ctl_pick(c, f, v);
    return 1;
}
int  fx_ctl_manual(const struct fx_ctl *c) { int f = beat_on(c); return f >= 0 && FX_LIST[f].manual && FX_GET(kept(c, f)) == FX_LIST[f].manual; }
void fx_ctl_speed(struct fx_ctl *c, int step)
{
    float bpm; __atomic_load(&c->bpm, &bpm, __ATOMIC_RELAXED);
    int top = fx_speed_top(bpm), s = FX_GET(&c->speed);
    s = (s > top ? top : s) + step;
    FX_SET(&c->speed, s < 0 ? 0 : s > top ? top : s);
}
