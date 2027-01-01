/* deck3_hop_host.c -- ExtendRR Studio: hot cues, loops and beat jumps of Deck 3 (source/src/mods/decks/xd_hop.h), as places in the made-up
 * song of deck3_host.c. The rules are the header's: a jump keeps the place in the beat, a hot cue waits for its beat with QUANTIZE.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "deck3_host.h"

#define SHORTEST 300                             /* frames of a loop, as xd_hop_ask.c */
static struct {
    double first, one;                           /* its beats: Studio's songs have one tempo. one = 0: not known */
    struct xd_cue c[XD_CUES];
    double in, out, last_in, last_out, set_in; int set;      /* the loop, the one to go back to, LOOP IN */
    int waits, cue; double when, to, to_in, to_out;          /* a jump on its beat: at the place `when` it goes on at `to` */
} H_[2];
#define H H_[x]
#define P sim_deck3[x].pos
static int loops(int x) { return H.out > H.in; }
static double beat_of(int x, double frame) { return (frame - H.first) / H.one; }
static double frame_of(int x, double beat) { return H.first + beat * H.one; }
static long whole(double v) { return (long)(v < 0 ? v - 0.5 : v + 0.5); }
static double up(double v) { long n = (long)v; return n < v ? n + 1 : n; }
static int outside(int x, double f) { return f < 0 || (sim_deck3[x].i.len && f >= sim_deck3[x].i.len); }

double sim_hop_move(int x, double from, double to)
{
    if (H.waits && to >= H.when) {
        to = H.to + (to - H.when); H.in = H.to_in; H.out = H.to_out; H.waits = 0; H.cue = -1;
        if (loops(x)) { H.last_in = H.in; H.last_out = H.out; }
    } else if (loops(x) && from < H.out + 1 && to >= H.out) {
        double len = H.out - H.in, went = to;
        while (to >= H.out) to -= len;
        if (H.waits) H.when -= went - to;        /* the beat it waits for comes in the next round */
    }
    return to;
}
double sim_hop_beat(int x) { return H.one; }
void sim_hop_place(int x) { H.in = H.out = 0; H.waits = H.set = 0; H.cue = -1; }
void sim_hop_song(int x) { memset(&H, 0, sizeof H); H.cue = -1; }

static int begin(int x) { if ((unsigned)x > 1 || !sim_deck3[x].on) return XD_W_OFF; sim_deck3_run(x); return sim_deck3[x].i.state == XD_PLAYING && !sim_deck3[x].hold ? XD_OK : XD_W_BUSY; }
#define PLAYS(x) do { int rc = begin(x); if (rc) return rc; } while (0)
#define BEATS()  do { if (!(H.one > 0)) return XD_W_NOT_YET; } while (0)
static double nearest(int x, double f, int snap) { return snap > 0 && H.one > 0 ? frame_of(x, whole(beat_of(x, f) * 8 / snap) * snap / 8.) : f; }
static int loop(int x, double in, double out)
{
    if (outside(x, in) || outside(x, out - 1) || out - in < SHORTEST) return XD_W_RANGE;
    H.in = H.last_in = in; H.out = H.last_out = out; H.waits = H.set = 0; H.cue = -1;
    while (P >= out) P -= out - in;
    return XD_OK;
}
static int go_to(int x, double to, double in, double out, int cue, int snap)
{
    if (outside(x, to)) return XD_W_RANGE;
    H.to = to; H.to_in = in; H.to_out = out > in ? out : in; H.waits = 1; H.cue = cue; H.when = P;
    if (snap > 0 && H.one > 0) { double unit = snap / 8., b = beat_of(x, to) + up((beat_of(x, P) - beat_of(x, to)) / unit) * unit; H.when = frame_of(x, b); }
    P = sim_hop_move(x, P, P);
    return XD_OK;
}
int xd_hop_cue(int x, int i, int snap)
{
    PLAYS(x);
    return i < 0 || i >= XD_CUES || !H.c[i].set ? XD_W_RANGE : go_to(x, H.c[i].at, H.c[i].at, H.c[i].end, i, snap);
}
int xd_hop_beats(int x, int n)
{
    PLAYS(x); BEATS();
    double by = n * H.one;
    if (!n || n > XD_MOST_BEATS || n < -XD_MOST_BEATS || outside(x, P + by) || (loops(x) && (outside(x, H.in + by) || outside(x, H.out + by)))) return XD_W_RANGE;
    P += by; H.waits = 0; H.cue = -1;
    if (loops(x)) { H.in += by; H.out += by; H.last_in = H.in; H.last_out = H.out; }
    return XD_OK;
}
/* SYNC goes to its beat in one step; in a loop it stays in it */
int xd_hop_slip(int x, int32_t frames)
{
    PLAYS(x);
    double to = P + frames, len = H.out - H.in;
    if (loops(x) && P >= H.in) { while (to >= H.out) to -= len; while (to < H.in) to += len; }
    if (outside(x, to)) return XD_W_RANGE;
    P = to; return XD_OK;
}
static double size(int x) { return (H.out - H.in) / H.one * 32; }
int xd_loop_auto(int x, int n32, int snap)
{
    PLAYS(x); BEATS();
    if (n32 < 1 || n32 > XD_MOST_BEATS * 32) return XD_W_RANGE;
    if (loops(x)) { double by = size(x) - n32; if (by < 0.1 && by > -0.1) { H.in = H.out = 0; return XD_OK; } return loop(x, H.in, H.in + n32 * H.one / 32); }
    double in = nearest(x, P, snap);
    if (in < 0) in = P;
    return loop(x, in, in + n32 * H.one / 32);
}
int xd_loop_size(int x, int twice)
{
    PLAYS(x);
    if (!loops(x)) return XD_W_BUSY;
    BEATS();
    double n = size(x) * (twice ? 2 : 0.5);
    return n < 0.99 || n > XD_MOST_BEATS * 32 + 0.5 ? XD_W_RANGE : loop(x, H.in, H.in + n * H.one / 32);
}
int xd_loop_in(int x, int snap) { PLAYS(x); if (loops(x)) return XD_W_BUSY; double in = nearest(x, P, snap); H.set_in = in < 0 ? P : in; H.set = 1; return XD_OK; }
int xd_loop_out(int x, int snap)
{
    PLAYS(x);
    if (loops(x) || !H.set) return XD_W_BUSY;
    double out = nearest(x, P, snap);
    if (P < H.set_in - XD_RATE) return XD_W_RANGE;
    if (snap > 0 && H.one > 0 && out < H.set_in + SHORTEST) out = H.set_in + H.one * snap / 8;
    return loop(x, H.set_in, out);
}
int xd_loop_exit(int x, int snap)
{
    PLAYS(x);
    if (loops(x)) { H.in = H.out = 0; return XD_OK; }
    return H.last_out > H.last_in ? go_to(x, H.last_in, H.last_in, H.last_out, -1, snap) : XD_W_BUSY;
}

/* ---- what the analysis says, and the screen ---- */
int xd_hop_song(int x, const struct bm_beat *b, uint32_t n)
{
    if ((unsigned)x > 1 || !sim_deck3[x].on) return XD_W_OFF;
    if (n < 2) return XD_W_FORMAT;
    H.one = ((double)b[n - 1].ms - b[0].ms) / (n - 1) * (XD_RATE / 1000.); H.first = b[0].ms * (XD_RATE / 1000.);
    return XD_OK;
}
int xd_hop_cues(int x, const struct xd_cue c[XD_CUES]) { if ((unsigned)x > 1 || !sim_deck3[x].on) return XD_W_OFF; memcpy(H.c, c, sizeof H.c); return XD_OK; }
/* Studio's own answer; the real reader (mods/decks/xd_cues.c) takes its place once it is there */
__attribute__((weak)) int xd_cues_read(const uint8_t *f, uint32_t n, struct xd_cue c[XD_CUES]) { (void)f; (void)n; return sim_third_cues(c); }
int xd_hop_get(int x, struct xd_hop_info *o)
{
    memset(o, 0, sizeof *o); o->cue = -1; o->wait_ms = -1;
    if ((unsigned)x > 1 || !sim_deck3[x].on) return -1;
    sim_deck3_run(x);
    o->loop = loops(x) ? 2 : H.last_out > H.last_in ? 1 : 0;
    if (o->loop) { o->in = (int32_t)(o->loop == 2 ? H.in : H.last_in); o->out = (int32_t)(o->loop == 2 ? H.out : H.last_out); }
    if (H.set) { o->in_set = 1; if (o->loop != 2) { o->in = (int32_t)H.set_in; o->out = 0; } }
    if (o->out > o->in && H.one > 0) { double n = (o->out - o->in) / H.one * 32, by = n - whole(n); if (by < 0.1 && by > -0.1) o->n32 = (int32_t)whole(n); }
    if (H.waits) { o->waits = 1; o->cue = (int8_t)H.cue; o->wait_ms = (int32_t)((H.when - P) / (XD_RATE / 1000.)); }
    o->beats = H.one > 0; memcpy(o->c, H.c, sizeof o->c);
    for (int i = 0; i < XD_CUES; i++) if (H.c[i].set) o->ready |= (uint8_t)(1u << i);
    return 0;
}
