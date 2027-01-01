/* fx_unit.c -- ExtendRR: see fx_unit.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song is split between three ways that always add up to 1: past the effects, through the one
 * that plays, through the one that leaves. An effect without a tail is faded at its output; one with
 * a tail is faded at its input, so it rings out by itself; if it has to leave at once, at its output too. LEVEL 0 counts as OFF.
 *
 * Way out, Echo: for one beat the sound goes on into an echo of 3/4 beat while it fades; then only
 * the echo is heard, as long as the button is held; let go, and the dry song is back in 20 ms.
 *
 * Peaks: an effect may be louder than the song, as the player's own are, up to full scale; or up to the song's own peak of the last
 * seconds where that is above it. Only there it is turned down. A song at full scale is 12 dB under it with TRIM at 12 o'clock, so
 * this is a safety and nothing that is heard: turned down by the song's own peak, as it was once, every kick moved the gain.
 *
 * Sound thread: no locks, no allocation, no files, no log.
 */
#include "fx_unit.h"
#include "fx_echo.h"
#include "fx_guard.h"

#define ON_MS     6.f                    /* fade when it comes in, .. */
#define OFF_MS    10.f                   /* .. when it goes, .. */
#define OVER_MS   25.f                   /* .. from one effect to another */
#define SILENT    2e-5f                  /* -94 dB */
#define TIGHT     0.97f                  /* turned down from here on, -0.26 dB under what it may reach; what comes too fast for that bends */
#define FLOOR     0.03f                  /* the song's peak counts as -30 dB at least: after silence the first note must not be held down */

struct way { struct fx_echo e; };
_Static_assert(sizeof(struct way) <= sizeof ((struct fx_unit *)0)->way_st, "way out");

void fx_unit_init(struct fx_unit *u, float *mem)
{
    memset(u, 0, sizeof *u);
    for (int i = 0; i < 2; i++, mem += FX_LINE) u->s[i].line = mem;
    u->way_line = mem;
    u->guard = 1.f;
}
void fx_unit_clear(struct fx_unit *u)
{
    for (int i = 0; i < 2; i++) { u->s[i].fx = NULL; u->s[i].share = 0.f; }
    u->way = u->way_press = u->way_over = 0; u->level = 0.f; u->peak = 0.f; u->guard = 1.f;
}
float fx_unit_far(const struct fx_unit *u, const struct fx_def *f)
{
    for (int i = 0; f && f->far && i < 2; i++) if (u->s[i].fx == f && !u->s[i].leave) return f->far(u->s[i].st);
    return 0.f;
}
int fx_unit_busy(const struct fx_unit *u) { return fx_unit_plays(u) || u->way; }
void fx_unit_way(struct fx_unit *u, int press, int held) { u->way_press |= press; u->way_held = held; }

/* one step of g towards to; a whole way takes ms */
static float walk(float g, float to, float ms, float sr, int n)
{
    float d = (float)n * 1000.f / (ms * sr);
    return g < to ? (g + d > to ? to : g + d) : (g - d < to ? to : g - d);
}

static void way_begin(struct fx_unit *u, const struct fx_in *x)
{
    struct way *w = (struct way *)u->way_st;
    if (!u->way) { fx_echo_start(&w->e, u->way_line, FX_WAY, fx_echo_len(0.75f, x, FX_WAY), x->sr, 220.f, 5500.f); u->way_send.v = u->way_fb.v = u->way_in = 0.f; u->way_song = 1.f; }
    u->way = u->way_over = 1; u->way_t = 0.f; u->way_quiet = 0;
}
/* p: a piece of what is heard now, effects and all */
static void way_run(struct fx_unit *u, const struct fx_in *x, float *p, int n)
{
    struct way *w = (struct way *)u->way_st;
    float wl[FX_PIECE], wr[FX_PIECE], g0 = u->way_song, g1, top = 0.f;
    int into = u->way == 1, held = u->way_held;
    u->way_t += (float)n * x->bpm / (60.f * x->sr);                      /* beats since the press, added up: another tempo changes no step that is past */
    if (into) {
        float t = u->way_t;
        g1 = t < 1.f ? 1.f - cfx_smoothstep(t) : 0.f;
        if (g1 > g0) g1 = g0;                                            /* pressed again while the song was away */
        if (t >= 1.f || !held) { u->way = 2; u->s[0].leave = u->s[1].leave = 1; }
    } else g1 = walk(g0, held ? 0.f : 1.f, 20.f, x->sr, n);
    u->way_in = walk(u->way_in, into ? 1.f : 0.f, ON_MS, x->sr, n);
    fx_to(&u->way_send, u->way_in * g0, n); fx_to(&u->way_fb, into || held ? 0.68f : 0.4f, n);        /* let go: three more repeats under the song */
    fx_echo_to(&w->e, fx_echo_len(0.75f, x, FX_WAY));
    fx_echo_get(&w->e, wl, wr, n);
    fx_echo_put(&w->e, p, wl, wr, &u->way_send, &u->way_fb, x->ref, n);
    for (int i = 0; i < n; i++) {
        float g = fx_mix(g0, g1, (float)(i + 1) / (float)n), wet = 0.85f - 0.35f * g;
        float a = wet * wl[i], b = wet * wr[i], m = cfx_absf(a) + cfx_absf(b);
        if (m > top) top = m;
        p[2 * i] = p[2 * i] * g + a; p[2 * i + 1] = p[2 * i + 1] * g + b;
    }
    u->way_song = g1;
    u->way_quiet = top < SILENT ? u->way_quiet + (uint32_t)n : 0;
    if (u->way == 2 && g1 >= 1.f && u->way_quiet > FX_WAY) u->way = 0;
}

/* starts and stops: who gets how much of the song at the end of this piece */
static void choose(struct fx_unit *u, const struct fx_want *w, const struct fx_in *x, int n)
{
    int me = -1;
    if (u->way == 1) return;                                             /* all stays as it is until it has gone into the echo */
    if (!w->on) u->way_over = 0;
    const struct fx_def *f = w->on && w->level > 0.f && !u->way_over ? w->fx : NULL;
    for (int i = 0; i < 2; i++) if (f && u->s[i].fx == f && !u->s[i].leave) me = i;
    if (f && me < 0) {
        int i = !u->s[0].fx ? 0 : !u->s[1].fx ? 1 : -1;
        if (i >= 0) {
            struct fx_slot *s = &u->s[me = i];
            s->fx = f; s->share = s->share0 = 0.f; s->out = s->out0 = 1.f; s->leave = 0; s->quiet = 0;
            s->lv = x->lv; s->beats = x->beats; s->pick = x->pick; s->speed = x->speed;
            f->start(s->st, x, s->line);
        } else u->s[u->s[0].share > u->s[1].share].leave = 1;            /* both taken: the one with less of the song makes room */
    }
    float ms = me < 0 ? OFF_MS : u->s[1 - me].fx && u->s[1 - me].share > 0.f ? OVER_MS : ON_MS;
    for (int i = 0; i < 2; i++) {
        struct fx_slot *s = &u->s[i];
        if (!s->fx) continue;
        s->share = walk(s->share, i == me ? 1.f : 0.f, ms, x->sr, n);
        if (s->fx->far && !w->on) s->leave = 1;                          /* ON again: from the start */
        if (s->leave && s->fx->tail) s->out = walk(s->out, 0.f, OVER_MS, x->sr, n);          /* without a tail its share does it */
        s->stays = s->fx->far && w->on && w->fx == s->fx && !s->leave && !u->way_over;
    }
}

/* an effect without a tail is faded in and out itself: with an S, a straight line has a corner at each end */
static float bend(const struct fx_slot *s, float share) { return s->fx && !s->fx->tail ? cfx_smoothstep(share) : share; }

static void slot_run(struct fx_slot *s, const struct fx_in *now, int mine, const float *in, float *sum, int n)
{
    float a[2 * FX_PIECE], o[2 * FX_PIECE], e;
    int tail = s->fx->tail;
    struct fx_in own = *now, *x = &own;
    x->share = s->share;
    if (mine) { s->lv = x->lv; s->beats = x->beats; s->pick = x->pick; s->speed = x->speed; }
    else { x->lv = s->lv; x->beats = s->beats; x->pick = s->pick; x->speed = s->speed; }
    if (tail) fx_blend(a, FX_NIL, in, s->share0, s->share, n);
    if (n < FX_PIECE) memset(o, 0, sizeof o);
    s->fx->run(s->st, x, tail ? a : in, o, n);
    e = fx_energy(o);
    if (!(e < 1e6f)) { memset(o, 0, sizeof o); e = 0.f; s->fx->start(s->st, x, s->line); }       /* it lost its way: silence, and from the start */
    fx_blend(sum, sum, o, tail ? s->out0 : bend(s, s->share0) * s->out0, tail ? s->out : bend(s, s->share) * s->out, n);
    if (s->share > 0.f || e > SILENT * SILENT) s->quiet = 0; else s->quiet += (uint32_t)n;
    float gap = 1.5f * x->sr;                                            /* LEVEL may touch 0 for a moment without losing the tail */
    if (s->share <= 0.f && !s->stays && (!tail || s->out <= 0.f || (float)s->quiet > gap)) s->fx = NULL;
}

/* never above full scale, or the song where that is louder; k = seconds of this piece, back = how soon the gain returns */
static void guard(struct fx_unit *u, float *p, float ref, float k, float back, int n)
{
    float cap = ref > 1.f ? ref : 1.f;
    fx_guard(&u->guard, p, TIGHT * cap, cap, k, back, n);
}

static void piece(struct fx_unit *u, const struct fx_want *w, struct fx_in *x, float *lr, int n)
{
    float in[2 * FX_PIECE], sum[2 * FX_PIECE], top, e, k = (float)n / x->sr;             /* k: seconds of this piece */
    fx_take(in, lr, n);
    e = fx_energy(in); top = fx_peak(in);
    if (!(e < 1e6f)) {                                                   /* a bad number is silence */
        for (int i = 0; i < 2 * n; i++) if (!(cfx_absf(in[i]) < CFX_IN_MAX)) in[i] = 0.f;
        top = fx_peak(in);
    }
    u->peak = top > u->peak ? top : u->peak * (1.f - 0.25f * k);
    x->ref = u->peak > FLOOR ? u->peak : FLOOR;

    if (!fx_unit_busy(u)) u->level = w->level;                           /* LEVEL glides in about 25 ms, but starts where the knob is */
    else { float d = w->level - u->level; u->level = cfx_absf(d) < 1e-4f ? w->level : u->level + d * (k > 0.025f ? 1.f : k / 0.025f); }
    x->lv = u->level;
    for (int j = 0; j < 2; j++) { u->s[j].share0 = u->s[j].share; u->s[j].out0 = u->s[j].out; }
    if (u->way_press) { u->way_press = 0; way_begin(u, x); }
    choose(u, w, x, n);
    if (!fx_unit_busy(u) && u->guard >= 1.f) return;                     /* the gain comes back first: an effect without a tail ends at once */

    int makes = u->way;                                                  /* 0: only a course goes on, at LEVEL 0; or it is just over */
    for (int j = 0; j < 2; j++) if (u->s[j].fx && (u->s[j].fx->tail || u->s[j].share0 > 0.f || u->s[j].share > 0.f)) makes = 1;
    fx_blend(sum, FX_NIL, in, 1.f - bend(&u->s[0], u->s[0].share0) - bend(&u->s[1], u->s[1].share0),
             1.f - bend(&u->s[0], u->s[0].share) - bend(&u->s[1], u->s[1].share), n);            /* a free place has a share of 0 */
    for (int j = 0; j < 2; j++) if (u->s[j].fx) slot_run(&u->s[j], x, u->s[j].fx == w->fx, in, sum, n);
    if (u->way) way_run(u, x, sum, n);
    if (!makes && u->guard >= 1.f) return;                               /* not one bit changes */
    guard(u, sum, makes ? x->ref : 2.f * CFX_IN_MAX, k, makes ? 0.08f : 0.004f, n);       /* the plain song again: at once, the first kick of a drop counts, and with no limit, or one that never gets quiet stays turned down */
    fx_give(lr, sum, n);
}

/* the beat as the unit counts it: runs on by itself, is drawn to the deck's place gently, jumps when the deck jumps */
static void follow(struct fx_unit *u, const struct fx_beat *b, float sr)
{
    float bpm = b->bpm > 30.f && b->bpm < 400.f ? b->bpm : 128.f;
    u->step = bpm / 60.f / sr;
    if (!b->grid) return;
    double d = b->beats - u->pos;
    if (d > 0.08 || d < -0.08) u->pos = b->beats; else u->pos += 0.05 * d;
}

void fx_unit_run(struct fx_unit *u, const struct fx_want *w, const struct fx_beat *b, float sr, float *lr, int n)
{
    struct fx_in x = { .sr = sr, .beats = w->beats > 0.f ? w->beats : 1.f, 
        .pick = w->fx && w->pick >= 0 && w->pick < w->fx->picks ? w->pick : 0, .speed = w->speed < 0 ? 0 : w->speed < FX_SPEEDS ? w->speed : FX_SPEEDS - 1, .grid = b->grid };
    if (n <= 0 || n > 1024 || !(sr > 8000.f && sr < 48500.f)) return;
    follow(u, b, sr);
    x.step = u->step; x.bpm = u->step * 60.f * sr;
    for (int i = 0; i < n; i += FX_PIECE) {
        int m = n - i < FX_PIECE ? n - i : FX_PIECE;
        x.pos = u->pos;
        piece(u, w, &x, lr + 2 * i, m);
        u->pos += (double)u->step * m;
    }
}
