/* xd_hop_ask.c -- ExtendRR, extra decks: hot cues, beat jumps and loops as they are asked for. What they mean: xd_hop.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every call becomes one plan, which xd_hop.c puts into the line as soon as it can. It takes the place of the plan before it.
 * Two kinds. A beat jump and everything about loops keep the place in the beat: they say where the song would be now if it had been
 * done at once, and the line goes on from there, however much later the joint is. So SYNC holds, and two presses add up. A hot
 * cue, and going back into a loop, begin at an exact frame. With QUANTIZE they wait until the beat that plays stands as that frame
 * stands in its own beat, as the player does it (LoopQuantize::playHotCue 0xa9f1c). The player takes a press up to 1/32 beat late at
 * once; here the sound of the next moments is made already, so what cannot be reached waits for the next beat.
 */
#include "xd_int.h"
#include <math.h>

#define SHORTEST 300                             /* frames of a loop: 1/32 beat at 200 BPM is 413 */

struct now { struct xd_deck *k; struct xd_hop *h; int32_t v; double r; int32_t in, out; };        /* the line's frame that is heard; the song's there, and the loop, if all that was asked for were done */
static int stands(const struct xd_deck *k) { return !k->song || !k->play || !k->runs || k->ended || k->went != k->go_n || k->heard_turn != k->turn || __atomic_load_n(&k->hold.on, __ATOMIC_ACQUIRE); }
static int begin(struct now *w, int x)           /* XD_OK: the lock is held */
{
    struct xd_deck *k = w->k = xd_hop_deck(x);
    if (!k) return XD_W_OFF;
    xd_hop_lock(k);
    if (stands(k)) { xd_hop_unlock(k); return XD_W_BUSY; }
    const struct xd_hop *h = w->h = &k->h; const struct xd_plan *p = &h->plan; const struct xd_piece *q = &h->p[h->np - 1];
    int32_t v = w->v = k->heard_v;
    if (p->on && !p->jump) { w->in = p->in; w->out = p->out; w->r = xd_hop_wrap(p->r + (v - p->v), p->in, p->out); }
    else { w->in = q->in; w->out = q->out; w->r = v >= q->v ? xd_hop_was(h, v) : q->r + (v - q->v); }         /* a joint that is made and not heard yet: as if it had been already */
    return XD_OK;
}
static int end(struct now *w, int why) { xd_hop_unlock(w->k); return why; }
static int loops(const struct now *w) { return w->out > w->in; }
static int32_t whole(double f) { return (int32_t)lrint(f < -1e9 ? -1e9 : f > 1e9 ? 1e9 : f); }
static int outside(const struct now *w, int32_t r) { uint32_t len = w->k->len; return r < 0 || (len && r >= (int32_t)len); }
/* The line goes on so that it is at r now, in a loop from in to out, if out > in */
static void slips(struct now *w) { if (!loops(w)) { w->h->slip_v = w->v; w->h->slip_r = whole(w->r); } }          /* a loop begins: the song would go on from here */
static int go_on(struct now *w, int32_t r, int32_t in, int32_t out)
{
    struct xd_hop *h = w->h;
    if (out > in) {
        if (outside(w, in) || outside(w, out - 1) || out - in < SHORTEST) return end(w, XD_W_RANGE);
        h->last_in = in; h->last_out = out; slips(w);
    }
    h->plan = (struct xd_plan){ .on = 1, .v = w->v, .r = r, .in = in, .out = out, .to = -1, .back = -1, .cue = -1 };
    return end(w, XD_OK);
}
/* It begins at the frame r, on its beat */
static int go_to(struct now *w, int32_t r, int32_t in, int32_t out, int cue, int snap)
{
    struct xd_hop *h = w->h; const struct xd_grid *g = &h->g;
    if (outside(w, r) || (out > in && (outside(w, out - 1) || out - in < SHORTEST))) return end(w, XD_W_RANGE);
    if (out > in) { h->last_in = in; h->last_out = out; slips(w); } else in = out = 0;
    struct xd_plan p = { .on = 1, .jump = 1, .r = r, .in = in, .out = out, .to = -1, .back = -1, .cue = (int8_t)cue };
    if (snap > 0 && g->n >= 2) {
        double unit = snap / 8., here = xd_grid_beat(g, w->r), there = xd_grid_beat(g, r), b = there + ceil((here - there) / unit) * unit;
        p.first = w->v + (xd_grid_frame(g, b) - w->r); p.every = xd_grid_frame(g, b + unit) - xd_grid_frame(g, b);
    }
    h->plan = p;
    return end(w, XD_OK);
}
static double nearest(const struct now *w, double r, int snap)          /* the place on the beat, as a frame */
{
    const struct xd_grid *g = &w->h->g;
    return snap > 0 && g->n >= 2 ? xd_grid_frame(g, round(xd_grid_beat(g, r) * 8 / snap) * snap / 8) : r;
}
static int no_beats(const struct now *w) { return w->h->g.n < 2 && !(w->h->g.one > 0); }

int xd_hop_cue(int x, int i, int snap)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (i < 0 || i >= XD_CUES || !w.h->c[i].set) return end(&w, XD_W_RANGE);
    return go_to(&w, w.h->c[i].at, w.h->c[i].at, w.h->c[i].end, i, snap);
}
int xd_hop_beats(int x, int n)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    const struct xd_grid *g = &w.h->g;
    if (no_beats(&w)) return end(&w, XD_W_NOT_YET);
    if (!n || n > XD_MOST_BEATS || n < -XD_ALL_BEATS) return end(&w, XD_W_RANGE);
    int32_t r = whole(xd_grid_frame(g, xd_grid_beat(g, w.r) + n)), in = 0, out = 0;
    if (loops(&w)) { in = whole(xd_grid_frame(g, xd_grid_beat(g, w.in) + n)); out = whole(xd_grid_frame(g, xd_grid_beat(g, w.out) + n)); }
    if (outside(&w, r)) return end(&w, XD_W_RANGE);
    return go_on(&w, r, in, out);
}
int xd_hop_slip(int x, int32_t frames)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    int32_t r = whole(w.r) + frames, one = w.out - w.in;
    if (loops(&w)) { if (r < w.in && w.r >= w.in) r += (w.in - r + one - 1) / one * one; w.h->slip_r += frames; }
    if (outside(&w, r)) return end(&w, XD_W_RANGE);
    return go_on(&w, r, w.in, w.out);
}
static int sized(struct now *w, double n32)      /* the loop keeps its beginning */
{
    const struct xd_grid *g = &w->h->g;
    if (n32 < 0.99 || n32 > XD_MOST_BEATS * 32 + 0.5) return end(w, XD_W_RANGE);
    return go_on(w, whole(w->r), w->in, whole(xd_grid_frame(g, xd_grid_beat(g, w->in) + n32 / 32)));
}
static double size(const struct xd_grid *g, int32_t in, int32_t out) { return (xd_grid_beat(g, out) - xd_grid_beat(g, in)) * 32; }
int xd_loop_auto(int x, int n32, int snap)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (no_beats(&w)) return end(&w, XD_W_NOT_YET);
    if (n32 < 1 || n32 > XD_MOST_BEATS * 32) return end(&w, XD_W_RANGE);
    double n = n32 == XD_THIRD ? 32 / 3. : n32;
    if (loops(&w)) return fabs(size(&w.h->g, w.in, w.out) - n) < 0.1 ? go_on(&w, whole(w.r), 0, 0) : sized(&w, n);
    const struct xd_grid *g = &w.h->g; double in = nearest(&w, w.r, snap);
    if (in < 0) in = w.r;
    w.h->set = 0;
    return go_on(&w, whole(w.r), whole(in), whole(xd_grid_frame(g, xd_grid_beat(g, in) + n / 32)));
}
int xd_loop_size(int x, int up)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (!loops(&w)) return end(&w, XD_W_BUSY);
    if (no_beats(&w)) return end(&w, XD_W_NOT_YET);
    return sized(&w, size(&w.h->g, w.in, w.out) * (up ? 2 : 0.5));
}
int xd_loop_in(int x, int snap)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (loops(&w)) return end(&w, XD_W_BUSY);
    double in = nearest(&w, w.r, snap);
    w.h->set_in = whole(in < 0 ? w.r : in); w.h->set = 1;
    return end(&w, outside(&w, w.h->set_in) ? (w.h->set = 0, XD_W_RANGE) : XD_OK);
}
int xd_loop_out(int x, int snap)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (loops(&w) || !w.h->set) return end(&w, XD_W_BUSY);
    int32_t in = w.h->set_in; double out = nearest(&w, w.r, snap);
    const struct xd_grid *g = &w.h->g;
    if (w.r < in - XD_RATE) return end(&w, XD_W_RANGE);          /* it jumped back since */
    if (snap > 0 && g->n >= 2 && out < in + SHORTEST) out = xd_grid_frame(g, xd_grid_beat(g, in) + snap / 8.);
    if (out < in + SHORTEST) return end(&w, XD_W_RANGE);
    w.h->set = 0;
    return go_on(&w, whole(w.r), in, whole(out));
}
int xd_loop_exit(int x, int snap)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (loops(&w)) return go_on(&w, whole(w.r), 0, 0);
    if (w.h->last_out <= w.h->last_in) return end(&w, XD_W_BUSY);
    return go_to(&w, w.h->last_in, w.h->last_in, w.h->last_out, -1, snap);
}
void xd_loop_keep(int x, int32_t in, int32_t out)
{
    struct xd_deck *k = xd_hop_deck(x);
    if (!k || out - in < SHORTEST) return;
    xd_hop_lock(k); k->h.last_in = in; k->h.last_out = out; xd_hop_unlock(k);
}
/* The line never jumps: what it has gone on since is what the song would have played, whatever the loop did meanwhile */
int xd_loop_slip_out(int x)
{
    struct now w; int why = begin(&w, x);
    if (why) return why;
    if (!loops(&w)) return end(&w, XD_W_BUSY);
    int64_t r = (int64_t)w.h->slip_r + (w.v - w.h->slip_v); uint32_t len = w.k->len;
    if (r < 0 || r > INT32_MAX / 2 || (len && r >= (int64_t)len - XD_RATE)) { go_on(&w, whole(w.r), 0, 0); return XD_W_RANGE; }
    w.h->plan = (struct xd_plan){ .on = 1, .v = w.v, .r = (int32_t)r, .to = -1, .back = -1, .cue = -1, .slip = 1 };
    return end(&w, XD_OK);
}

/* ---- what the analysis file says, and the screen ---- */
int xd_hop_song(int x, const struct bm_beat *b, uint32_t n)
{
    struct xd_deck *k = xd_hop_deck(x); struct xd_grid g; double *was;
    if (!k) return XD_W_OFF;
    if (xd_grid_make(&g, b, n)) return XD_W_FORMAT;
    xd_hop_lock(k);
    was = k->h.g.at; g.one = k->h.g.one; k->h.g = g;
    xd_hop_unlock(k);
    free(was);
    return XD_OK;
}
int xd_hop_cues(int x, const struct xd_cue c[XD_CUES])
{
    struct xd_deck *k = xd_hop_deck(x);
    if (!k) return XD_W_OFF;
    xd_hop_lock(k);
    if (!k->h.cues_new && !memcmp(k->h.c, c, sizeof k->h.c)) { xd_hop_unlock(k); return XD_OK; }
    memcpy(k->h.c, c, sizeof k->h.c); k->h.cues_new = 1;
    for (int i = 0; i < XD_CUES; i++) if (k->h.c[i].at < 0) k->h.c[i].set = 0;
    xd_hop_unlock(k);
    return XD_OK;
}
int xd_hop_get(int x, struct xd_hop_info *o)
{
    struct xd_deck *k = xd_hop_deck(x);
    memset(o, 0, sizeof *o); o->cue = -1; o->wait_ms = -1;
    if (!k) return -1;
    xd_hop_lock(k);
    const struct xd_hop *h = &k->h; const struct xd_plan *p = &h->plan; const struct xd_piece *q = &h->p[h->np - 1]; int32_t v = k->heard_v;
    double per_ms = XD_RATE / 1000. * (1 + (k->tempo + k->bend) / 100000.);
    int mine = p->on && (!p->jump || p->out > p->in); int32_t in = mine ? p->in : q->in, out = mine ? p->out : q->out;
    o->loop = out > in ? 2 : h->last_out > h->last_in ? 1 : 0;
    if (o->loop == 1) { in = h->last_in; out = h->last_out; }
    if (o->loop) { o->in = in; o->out = out; }
    if (h->set) { o->in_set = 1; if (o->loop != 2) { o->in = h->set_in; o->out = 0; } }
    if (o->out > o->in && !(h->g.n < 2 && !(h->g.one > 0))) { double n = size(&h->g, o->in, o->out); o->n32 = fabs(n - 32 / 3.) < 0.1 ? XD_THIRD : fabs(n - lrint(n)) < 0.1 ? (int32_t)lrint(n) : 0; }
    double at = -1;
    if (p->on) { o->waits = 1; o->cue = p->cue; if (p->jump && p->every > 0) at = p->first; }
    else if (q->v > v && h->hopped) { o->waits = 1; o->cue = q->cue; at = q->v; }
    if (at > v && per_ms > 0.1) o->wait_ms = (int32_t)((at - v) / per_ms);
    o->beats = h->g.n >= 2; memcpy(o->c, h->c, sizeof o->c);
    for (int i = 0; i < XD_CUES; i++) if (h->c[i].set && __atomic_load_n(&h->land[i].st, __ATOMIC_ACQUIRE) == XD_LAND_READY && k->t_song) o->ready |= (uint8_t)(1u << i);
    xd_hop_unlock(k);
    return 0;
}
