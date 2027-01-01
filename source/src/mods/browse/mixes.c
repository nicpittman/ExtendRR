/* mixes.c -- ExtendRR: which tracks mix well with the one that plays (mixes.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "mixes.h"

/* 10 points = 1 % of tempo. So a relative key at the same tempo equals the same key 1 % away. Unknown
 * is dearer than anything known, so those tracks stand last: no key first, then no BPM. */
const mix_weights MIX_WEIGHTS = {
    .key = { [MIX_SAME] = 0, [MIX_RELATIVE] = 10, [MIX_UP] = 15, [MIX_DOWN] = 15, [MIX_BOOST] = 40, [MIX_NOKEY] = 10000 },
    .percent = 10, .octave = 20, .off = 30, .nobpm = 20000,
};

int mix_relation(int a, int b, int semis)
{
    if (a < 0 || a > 23 || b < 0 || b > 23) return MIX_NOKEY;
    /* the number on the wheel goes up 7 for each semitone; -84 .. 84 keeps the sum above 0 */
    int step = (b / 2 - a / 2 + 7 * (semis % 12) + 96) % 12;
    if ((a ^ b) & 1) return step == 0 ? MIX_RELATIVE : -1;
    switch (step) {
    case 0:  return MIX_SAME;
    case 1:  return MIX_UP;
    case 11: return MIX_DOWN;
    case 2:                                  /* two semitones up */
    case 7:  return MIX_BOOST;               /* one semitone up */
    default: return -1;
    }
}

int mix_cents(uint32_t to, uint32_t from)
{
    if (!to || !from) return 0;
    if (to / 4 >= from) return 2400;         /* two octaves is far beyond any slider */
    if (from / 4 >= to) return -2400;
    /* ln(to / from) = 2 atanh(z); for z up to 3/5 nine terms are good to 0.02 cent */
    float z = ((float)to - (float)from) / ((float)to + (float)from), p = z, sum = 0;
    for (int k = 1; k < 19; k += 2, p *= z * z) sum += p / (float)k;
    float c = sum * 2.0f * 1731.2340f;
    return (int)(c < 0 ? c - 0.5f : c + 0.5f);
}

/* 1 = the slider can bring bpm to want: *c, in 0.01 %, rounded to the nearest */
static int reaches(uint32_t want, uint32_t bpm, int reach, int *c)
{
    if (want * 4 < bpm * 3 || want * 3 > bpm * 4) return 0;      /* far off: no division (slow on this CPU) */
    *c = (int)((want * 10000u + bpm / 2) / bpm) - 10000;
    return *c <= reach && -*c <= reach;
}

#define BPM_MAX 100000u                      /* 1000 BPM: anything above is not a BPM (and would overflow) */
int mix_judge(const mix_ask *a, int key, uint32_t bpm, mix_fit *f)
{
    const mix_weights *w = &MIX_WEIGHTS;
    int nokey = key < 0 || key > 23, cents = -a->shift;
    *f = (mix_fit){ .beat = MIX_X1 };
    if (bpm > BPM_MAX) bpm = 0;
    if (nokey && !bpm) return 0;
    if (!bpm || !a->bpm || a->bpm > BPM_MAX) { f->nobpm = 1; f->cost = w->nobpm; }
    else {                                   /* reach is below 25 %, so only one of the three can be in it */
        static const struct { uint8_t beat, ask, own; } T[] = { { MIX_X1, 1, 1 }, { MIX_HALF, 1, 2 }, { MIX_DOUBLE, 2, 1 } };
        int k = 0, c = 0;
        while (k < 3 && !reaches(a->bpm * T[k].ask, bpm * T[k].own, a->reach, &c)) k++;
        if (k == 3) return 0;
        f->beat = T[k].beat; f->tempo = (int16_t)c;
        f->cost = ((uint32_t)(c < 0 ? -c : c) * w->percent + 50) / 100 + (k ? w->octave : 0);
        if (a->follows) cents += mix_cents((uint32_t)(10000 + c), 10000);
    }
    int semis = (cents + (cents < 0 ? -50 : 50)) / 100, rel = mix_relation(a->key, nokey ? -1 : key, semis);
    if (rel < 0 || (rel == MIX_NOKEY && f->nobpm)) return 0;
    f->rel = (uint8_t)rel; f->cost += w->key[rel];
    if (rel != MIX_NOKEY) {
        int off = cents - 100 * semis;
        f->semis = (int8_t)semis;
        if (off > MIX_OFF_CENTS || off < -MIX_OFF_CENTS) { f->off = (int8_t)off; f->cost += w->off; }
    }
    return 1;
}

/* ------------------------------- the best ones ----------------------------- */
/* out[] is a heap with the worst track on top while tracks come in: a better one takes its place. */
static int worse(const mix_fit *a, const mix_fit *b) { return a->cost != b->cost ? a->cost > b->cost : a->at > b->at; }
static void sink(mix_fit *h, int n, int i)
{
    mix_fit v = h[i];
    for (int k; (k = 2 * i + 1) < n; i = k) {
        if (k + 1 < n && worse(&h[k + 1], &h[k])) k++;
        if (!worse(&h[k], &v)) break;
        h[i] = h[k];
    }
    h[i] = v;
}

void mix_begin(mix_rank *r, mix_fit *out, int cap) { *r = (mix_rank){ .out = out, .cap = cap }; }
void mix_put(mix_rank *r, const mix_fit *f)
{
    if (r->n < r->cap) {
        r->out[r->n++] = *f;
        if (r->n == r->cap) for (int i = r->cap / 2 - 1; i >= 0; i--) sink(r->out, r->cap, i);
    } else if (r->cap > 0 && worse(&r->out[0], f)) { r->out[0] = *f; sink(r->out, r->cap, 0); }
}

int mix_end(mix_rank *r)
{
    if (r->n < r->cap) for (int i = r->n / 2 - 1; i >= 0; i--) sink(r->out, r->n, i);
    for (int n = r->n; n > 1; ) {            /* the worst to the end, again and again */
        mix_fit v = r->out[--n];
        r->out[n] = r->out[0]; r->out[0] = v;
        sink(r->out, n, 0);
    }
    return r->n;
}

/* ------------------------------- which deck -------------------------------- */
int mix_deck(const int has[2], const int plays[2], int newer, int now, int held)
{
    int p0 = has[0] && plays[0], p1 = has[1] && plays[1];
    if (now >= 0 && has[now] && (held || (now ? p1 : p0))) return now;
    if (p0 != p1) return p1;
    if (!p0 && now >= 0 && has[now]) return now;
    if (has[0] && has[1]) return newer == 1;
    return has[0] ? 0 : has[1] ? 1 : -1;
}
