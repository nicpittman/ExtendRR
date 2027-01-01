/* gro_play.c -- ExtendRR: the groovebox: one block of it. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound thread: no lock, no memory request, no log, no call outside of here, gro_clock.c and gro_rhythm.c. It costs the same in
 * every block, give or take the sounds that are there: at most GRO_VOICES drums, GRO_STABS chords, the echo and the way out.
 */
#include <string.h>
#include "gro_int.h"

#define OFTEN 12                          /* repeats of the echo until it counts as gone: -72 dB */
#define QUICK (4 * GRO_FADE)              /* a chord makes room for the next one: 12 ms */
#define SLOW  (GRO_RATE * 9 / 20)         /* HOLD: the pad was let go */
#define LEAST (GRO_RATE / 2 / GRO_BLOCK)  /* HOLD: a tap sounds for half a second, or nobody would hear it come */
#define BEGIN 8                           /* LINE: a new one begins with its filter at the third place of eight */

void gro_start(struct gro *g, float *echo)
{
    memset(g, 0, sizeof *g);
    if (echo) memset(echo, 0, 2 * GRO_ECHO * sizeof *echo);
    g->echo = echo; g->beat = 21000; g->len = 15750; g->step = -1; g->song = (struct gro_bar){ .most = 4, .parts = (1 << GRO_PARTS) - 1 }; g->on = -1; g->age = BEGIN;
}
static int64_t fl(int64_t a, int64_t b) { int64_t d = a / b; return a % b < 0 ? d - 1 : d; }

/* ---- along with the song ---- */
/* The plan is for the bar that the song is in and the next one. A song that just jumped is in another bar than our clock for a
 * moment: then this bar goes on as the last one */
static void bar_begins(struct gro *g, const struct gro_plan *p, int64_t bar)
{
    g->count++; g->hand = 0;
    if (!p->b[0].on) g->song = (struct gro_bar){ .most = 4, .parts = (1 << GRO_PARTS) - 1 };
    else if (bar == p->bar || bar == (int64_t)p->bar + 1) g->song = p->b[bar != p->bar];
    else g->song.fill = 0;                                            /* in a loop: not a fill in every bar */
    g->bars = (unsigned)(g->song.on ? g->song.nth : bar & 7);
}
/* With the clap, else with what plays; how loud on this 16th, 0 = not */
static float fill(const struct gro *g, int in, int *snd)
{
    int full = g->a.parts, how = g->song.fill ? g->song.fill : g->a.energy == 4 && g->bars == 7;
    *snd = full & 1 << GRO_P_CLAP ? GRO_CLAP : full & 1 << GRO_P_PERC ? GRO_TICK : GRO_HAT;
    if (!how || (!g->song.fill && !(g->live & 1 << GRO_P_CLAP)) || !(full & ~(1 << GRO_P_KICK))) return 0;
    if (how == 2) return in >= 12 ? 0.25f * (float)(in - 11) : in >= 8 && in % 2 == 0 ? 0.03f * (float)in : 0;
    return in >= 13 ? 0.25f * (float)(in - 12) : 0;
}

/* ---- what starts ---- */
static void hit(struct gro *g, int snd, float vel, int at)
{
    static const float PAN[GRO_SOUNDS] = { 0.12f, -0.12f, 0, -0.3f, 0.3f, 0 };
    struct gro_voice *to = NULL;
    if (!g->kit) return;
    for (int i = 0; i < GRO_VOICES; i++) {
        struct gro_voice *v = &g->v[i];
        if (v->at >= v->n) { if (!to) to = v; continue; }
        if ((v->snd == snd || (v->snd <= GRO_OPEN && snd <= GRO_OPEN)) && !v->fade) v->fade = GRO_FADE;       /* a hat closes the open one */
    }
    if (!to) { to = &g->v[g->nextv]; g->nextv = (g->nextv + 1) % GRO_VOICES; }
    *to = (struct gro_voice){ g->kit->s[snd].pcm, g->kit->s[snd].n, 0, (uint32_t)at, vel * (1 - PAN[snd]) / 32768, vel * (1 + PAN[snd]) / 32768, 0, snd };
}
/* it goes, within so many frames, from as loud as it is now */
static void goes(struct gro_stab *s, int in)
{
    if (s->at >= s->n || (s->fade && s->fade <= in)) return;
    if (s->fade) s->g *= (float)s->fade / s->of;
    s->fade = in; s->of = (float)in;
}
static void all_go(struct gro *g, int in) { for (int i = 0; i < GRO_STABS; i++) goes(&g->s[i], in); }
/* HOLD: the next one comes slowly while the last one goes slowly. Whatever went before that one goes quickly: three places are enough */
static void over_into(struct gro *g)
{
    int last = -1;
    for (int i = 0; i < GRO_STABS; i++) if (g->s[i].at < g->s[i].n && (last < 0 || !g->s[i].fade || (g->s[last].fade && g->s[i].fade > g->s[last].fade))) last = i;
    for (int i = 0; i < GRO_STABS; i++) goes(&g->s[i], i == last ? SLOW : QUICK);
}
static void start(struct gro *g, int c, int32_t rate, float vel, int at)
{
    const struct gro_snd *x = &g->set->c[c]; struct gro_stab *s = NULL;
    for (int i = 0; i < GRO_STABS; i++) if (g->s[i].at >= g->s[i].n) { s = &g->s[i]; break; }
    if (!s) { s = &g->s[g->nexts]; g->nexts = (g->nexts + 1) % GRO_STABS; }
    *s = (struct gro_stab){ .pcm = x->pcm, .n = x->n, .wait = (uint32_t)at, .g = vel * (g->a.even && x->even > 0 ? x->even : 1) / 32768, .of = 1, .send = g->set->send, .loop = x->loop, .rate = rate };
}
static void stabs(struct gro *g, unsigned which, float vel, int at)
{
    if (!which) return;
    all_go(g, QUICK);
    for (int c = 0; c < 2 * GRO_CHORDS; c++) if (which >> c & 1) start(g, c, g->set->rate, vel, at);
}
/* HOLD: it begins with a 16th and stays until the pad is let go (gate), another one comes, or the song has no chord for this bar */
static void stays(struct gro *g, unsigned now, int pad, int self, int at)
{
    int same = g->on >= 0 && g->with == g->set;
    if (!now && same && (pad == g->on || (pad < 0 && !g->self))) return;
    over_into(g); g->on = -1;
    if (pad < 0) return;
    start(g, pad, g->set->rate, self ? 0.75f : 0.9f, at); g->on = pad; g->with = g->set; g->self = self; g->age = 0;
}
static void gate(struct gro *g)
{
    if (g->on < 0) return;
    if (g->a.leave || (!g->self && ++g->age >= LEAST && !(g->a.held >> g->on & 1))) { all_go(g, SLOW); g->on = -1; }
}
/* LINE: a tap is its root once. Held it is the line, and its filter opens a place with every beat, all the way, then closes again */
static void line(struct gro *g, int in, unsigned now, int pad, int self, int at)
{
    int by, open = (int)(g->age / 4 % (2 * GRO_OPENS)), runs = !self || g->song.again;
    if (pad < 0) { g->age = BEGIN; return; }
    if (now) { g->age = BEGIN; open = BEGIN / 4; }
    by = now || (self && in % 16 == 0) ? 32768 : runs ? g->set->line[pad % GRO_CHORDS][in % 16] : 0;       /* made an octave above the root */
    if (by) { all_go(g, QUICK); start(g, pad % GRO_CHORDS * GRO_OPENS + (open < GRO_OPENS ? open : 2 * GRO_OPENS - 1 - open), by << (pad / GRO_CHORDS), (now || g->set->loud >> in % 16 & 1 ? 0.9f : 0.7f) * (self ? 0.83f : 1), at); }
    g->age++;
}
/* the chords of this 16th: pressed since the last one, held, or by themselves along with the song */
static void chord(struct gro *g, int in, unsigned now, int at)
{
    unsigned held = g->a.held; int self = !g->hand && g->open && g->song.chord, dub = gro_dub(in), pad;
    if (!g->set) return;
    if (g->set->plays == GRO_ONCE) {
        if (dub) now |= held;
        stabs(g, now, 0.9f, at);
        if (self && (in % 16 == 0 || (g->song.again && dub))) stabs(g, 1u << (g->song.chord - 1), 0.75f, at);
        return;
    }
    if (now) g->pad = __builtin_ctz(now); else if (held && !(held >> g->pad & 1)) g->pad = __builtin_ctz(held);        /* one at a time: the last one pressed */
    pad = now | held ? g->pad : self ? g->song.chord - 1 : -1; self = !(now | held);
    if (g->set->plays == GRO_HOLD) stays(g, now, pad, self, at);
    else if (g->set->plays == GRO_LINE) line(g, in, now, pad, self, at);
    else if (pad >= 0 && (now || (self ? in % 16 == 0 || (g->song.again && dub) : dub))) stabs(g, 1u << pad, self ? 0.75f : 0.9f, at);
}
static void step(struct gro *g, const struct gro_plan *p, int64_t s, int at)
{
    static const float VEL[5] = { 0, 1, 0.72f, 0.5f, 0.4f };
    static const uint8_t PART[GRO_SOUNDS] = { GRO_P_HATS, GRO_P_HATS, GRO_P_CLAP, GRO_P_PERC, GRO_P_PERC, GRO_P_KICK }, BY_HAND[GRO_PARTS] = { GRO_HAT, GRO_CLAP, GRO_TICK, GRO_KICK };
    const struct gro_ask *a = &g->a; int in = (int)(s & 31), leave = a->leave; unsigned hand = g->hits, now = g->stabs;
    if (!g->kit || in % 16 == 0) g->kit = a->kit;
    if (g->set != a->set) {                                           /* another key or other chords: what sounds may end. Another sound: it goes now */
        if (g->set && a->set && g->set->sound != a->set->sound) { all_go(g, QUICK); g->on = -1; g->age = BEGIN; }
        else if (!a->set && g->on >= 0) { all_go(g, SLOW); g->on = -1; }
        g->set = a->set;
    }
    if (in % 16 == 0) { g->open = 1; g->rhythm = a->rhythm; bar_begins(g, p, s >> 4); if (!leave) g->live = a->parts & g->song.parts; }
    if (leave && in % 4 == 0) g->live = 0;
    if (now | a->held) g->hand = 1;
    g->step = in; g->hits = g->stabs = 0;
    for (int p = 0; p < GRO_PARTS; p++) if (hand >> p & 1) hit(g, BY_HAND[p], 1, at);
    if (g->open) {
        int opened = 0, most = a->energy < g->song.most ? a->energy : g->song.most, by; float vel = fill(g, in % 16, &by);
        for (int k = GRO_SOUNDS - 1; k >= 0; k--) {                   /* the open hat before the closed one */
            int rank = gro_rhythm_rank(g->rhythm, k, in);
            if (!rank || rank > most || !(g->live >> PART[k] & 1) || hand >> PART[k] & 1 || (k == GRO_HAT && opened)) continue;
            if (g->song.fill && ((k == by && vel > 0) || (k == GRO_KICK && g->song.fill == 2 && in % 16 >= 12))) continue;
            if (k == GRO_OPEN) opened = 1;
            hit(g, k, VEL[rank], at);
        }
        if (vel > 0 && !leave) hit(g, by, vel, at);
    }
    if (leave) return;
    chord(g, in, now, at);
}

/* ---- what sounds ---- */
static void drums(struct gro *g, float *o)
{
    for (int k = 0; k < GRO_VOICES; k++) {
        struct gro_voice *v = &g->v[k]; uint32_t i = v->wait, at = v->at, n = at + GRO_BLOCK - i; const int16_t *p = v->pcm;
        if (at >= v->n) continue;
        if (n > v->n) n = v->n;
        v->wait = 0;
        if (!v->fade) for (; at < n; at++, i++) { o[2 * i] += (float)p[2 * at] * v->l; o[2 * i + 1] += (float)p[2 * at + 1] * v->r; }
        else {
            for (; at < n && v->fade; at++, i++) { float g = (float)v->fade-- / GRO_FADE; o[2 * i] += (float)p[2 * at] * g * v->l; o[2 * i + 1] += (float)p[2 * at + 1] * g * v->r; }
            if (!v->fade) { v->at = v->n = 0; continue; }
        }
        v->at = at;
    }
}
static int chords(struct gro *g, float *o, float *send)               /* 1 = there was something */
{
    int any = 0; int32_t pitch = g->a.pitch > 0 ? g->a.pitch : 65536;
    for (int k = 0; k < GRO_STABS; k++) {
        struct gro_stab *s = &g->s[k]; uint32_t at = s->at, fr = s->fr, by = (uint32_t)((int64_t)pitch * s->rate >> 16), i = s->wait; int over = 0;
        if (at >= s->n) continue;
        any = 1;
        for (;;) {
            for (const float g = s->g, much = s->send; !s->fade && i < GRO_BLOCK && at + 1 < s->n; i++) {
                const int16_t *p = s->pcm + 2 * at; float b = (float)fr * (1.f / 65536), x = p[0], y = p[1];
                x = (x + (p[2] - x) * b) * g; y = (y + (p[3] - y) * b) * g;
                o[2 * i] += x; o[2 * i + 1] += y; send[i] += much * (x + y);
                fr += by; at += fr >> 16; fr &= 65535;
            }
            for (; s->fade && i < GRO_BLOCK && at + 1 < s->n; i++) {
                const int16_t *p = s->pcm + 2 * at; float b = (float)fr * (1.f / 65536), g = s->g * ((float)s->fade / s->of), x = p[0], y = p[1];
                if (!--s->fade) { over = 1; break; }
                x = (x + (p[2] - x) * b) * g; y = (y + (p[3] - y) * b) * g;
                o[2 * i] += x; o[2 * i + 1] += y; send[i] += s->send * (x + y);
                fr += by; at += fr >> 16; fr &= 65535;
            }
            if (over || at + 1 < s->n || !s->loop) break;
            at -= s->n - 1 - s->loop;                                 /* its last frame is the one it goes on at */
        }
        s->at = !over && at + 1 < s->n ? at : s->n; s->fr = fr; s->wait = 0;
    }
    return any;
}
/* two lines, each one's end into the other, darker each time: three 16ths of the song */
static void echo(struct gro *g, const float *in, float *o)
{
    float *a = g->echo, *b = a + GRO_ECHO, l = g->lo[0], r = g->lo[1], want = 0.75f * g->beat, by; uint32_t w = g->at;
    while (want > GRO_ECHO - 4) want *= 0.5f;
    if (want < 64) want = 64;
    if (g->fresh) { g->fresh = 0; g->len = want; }            /* just opened, the echo is empty: at once */
    by = (want - g->len) * 0.05f;       /* a tempo that moves bends what is in it a little, without a click */
    if (by > 0.6f) by = 0.6f; else if (by < -0.6f) by = -0.6f;
    uint32_t back = (uint32_t)(int32_t)(g->len * 65536), slow = (uint32_t)(int32_t)(by * (65536.f / GRO_BLOCK));
    for (uint32_t i = 0; i < GRO_BLOCK; i++, w = (w + 1) & (GRO_ECHO - 1)) {
        uint32_t p = (w << 16) - back, k = p >> 16 & (GRO_ECHO - 1), n = (k + 1) & (GRO_ECHO - 1); float f = (float)(p & 65535) * (1.f / 65536);
        float x = a[k] + (a[n] - a[k]) * f, y = b[k] + (b[n] - b[k]) * f;
        back += slow;
        l += 0.35f * (x - l); r += 0.35f * (y - r);
        a[w] = in[i] + g->back * r; b[w] = g->back * l;
        o[2 * i] += x * 0.45f; o[2 * i + 1] += y * 0.45f;
    }
    if (l < 1e-9f && l > -1e-9f) l = 0;
    if (r < 1e-9f && r > -1e-9f) r = 0;
    g->lo[0] = l; g->lo[1] = r; g->at = w; g->len += by;
}
static int quiet(const struct gro *g)
{
    for (int i = 0; i < GRO_VOICES; i++) if (g->v[i].at < g->v[i].n) return 0;
    for (int i = 0; i < GRO_STABS; i++) if (g->s[i].at < g->s[i].n) return 0;
    return !g->ring;
}
void gro_block(struct gro *g, const struct gro_ask *a, const struct gro_line *l, int32_t pos, int plays, float *out)
{
    float send[GRO_BLOCK]; int64_t q = 0, dq = 0;
    g->a = *a; g->hits |= a->hits; g->stabs |= a->stabs;
    g->runs = gro_clock_block(&g->clk, l, pos, plays, &q, &dq);
    if (!g->runs) {
        if (g->ring && !g->wipes) { g->ring = GRO_ECHO / GRO_BLOCK; g->wipes = 1; }          /* the echo of before is not there again later */
        for (int i = 0; i < GRO_STABS; i++) if (!g->s[i].fade || g->s[i].loop) goes(&g->s[i], GRO_FADE);
        g->on = -1; g->age = BEGIN; g->open = 0; g->hits = g->stabs = 0; g->step = -1;
        if (a->leave) g->live = 0;                                        /* OUT asked for while the song is gone: the line must not wait for another deck */
    }
    else {
        g->q = q; g->wipes = 0; g->beat = (float)GRO_BLOCK * ((float)GRO_BEAT / (float)dq);
        for (int64_t s = fl(q, GRO_STEP) - 1; s <= fl(q + dq, GRO_STEP); s++) {
            int64_t t = s * GRO_STEP + (s & 1 ? gro_rhythm_swing(g->rhythm) : 0);
            if (t >= q && t < q + dq) step(g, &l->plan, s, (int)((t - q) * GRO_BLOCK / dq));
        }
        gate(g);
    }
    memset(out, 0, 2 * GRO_BLOCK * sizeof *out); memset(send, 0, sizeof send);
    drums(g, out);
    if (g->echo) {
        if (chords(g, out, send) && g->runs) { if (!g->ring) g->fresh = 1; g->ring = (int)(OFTEN * 0.75f * g->beat / GRO_BLOCK) + 1; }
        else if (g->ring) g->ring--;
        g->back = !g->runs ? 0 : a->leave ? 0.25f : 0.5f;
        if (g->ring) echo(g, send, out);
    }
    /* stopped: silent in 3 ms. No sound of ours is ever above full scale, and what is below half of it is not touched */
    float gain = g->gain, to = g->runs ? (float)a->volume * 0.01f : 0, by = (to - gain) / GRO_BLOCK, most = 1.f / GRO_FADE, top = 0; int there = 0;
    if (by > most) by = most; else if (by < -most) by = -most; else there = 1;
    for (int i = 0; i < 2 * GRO_BLOCK; i++) {
        float x = out[i], y = x < 0 ? -x : x;
        if (y > 0.5f) { y = 0.5f * (2 - 0.5f / y); x = x < 0 ? -y : y; }
        if (i % 2 == 0) gain += by;
        x *= gain; out[i] = x; if (x > top) top = x;
    }
    g->gain = there ? to : gain; g->peak = top;
    g->over = a->leave && !g->live && (quiet(g) || (!g->runs && g->gain <= 0));
}
