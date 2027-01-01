/* clip_show.h -- ExtendRR: which moment of a film is now.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The view's thread, once for each picture it draws; it comes about 20 times a second and may be late. The answer is a frame of the
 * film's sound (44100 a second, also in a silent one), so a late picture leaves some of the film out and nothing ever runs behind.
 *   with sound    the sound is the clock: where it is, and a little ahead, as the picture is seen a moment after it was asked for
 *   to the beat   the whole film takes 1, 2, 4 ... 128 beats of the deck that leads, whatever is nearest to its own length, and begins on
 *                 a first beat. No sound then
 *   else          its own speed. Hidden meanwhile: it goes on where it was
 * Pure: no player, no clock of its own.
 */
#ifndef XRR_CLIP_SHOW_H
#define XRR_CLIP_SHOW_H
#include "../cdjview/cdjview_draw.h"
#include "clip_voice.h"

#define SHOW_GAP   400                     /* ms without a picture: it was hidden */
#define SHOW_LEAD  (CLIP_RATE * 45 / 1000) /* 45 ms: half of what a picture stays, and the drawing */
#define SHOW_STUCK 500                     /* ms the sound has not moved: not its clock then */

struct clip_show {
    long last; int on, sounds;
    uint32_t pos10;                        /* its own clock, tenths of a frame */
    uint32_t place; int stuck;             /* where the sound was, and for how long already */
    int lead, beats; uint32_t gen;         /* to the beat: whose, how many, of which load */
};

/* The deck the film goes with: the louder one of those that play and have a beat grid. -1 = none */
static inline int show_lead(const struct cdjv_state *s, int now)
{
    int best = -1, level[2] = { -1, -1 };
    for (int d = 0; d < 2; d++) {
        const struct cdjv_deck *k = &s->deck[d]; const uint32_t need = CDJV_PLAY | CDJV_POS | CDJV_BPM | CDJV_GRID;
        if ((k->have & need) != need || !k->playing || k->nbeats < 2 || !k->bpm_x100) continue;
        level[d] = (k->have & CDJV_MIX ? k->level : 256) + (d == now ? 48 : 0);      /* the one that has it keeps it, near the middle */
        if (best < 0 || level[d] > level[best]) best = d;
    }
    return best;
}
/* where in the film that deck is, 0 .. 1; < 0 = it cannot be said */
static inline float show_beat(struct clip_show *k, const struct clip_file *f, const struct cdjv_state *s)
{
    int d = show_lead(s, k->lead);
    if (d < 0) return -1;
    const struct cdjv_deck *q = &s->deck[d];
    uint32_t ms = (uint32_t)((uint64_t)q->pos_smp * 10 / 441), lo = 0, hi = q->nbeats - 1, first = 0;
    if (!k->beats || d != k->lead || q->load_gen != k->gen) {       /* once for a song: a hand on the tempo slider does not change it */
        float n = (float)f->pictures * 100 / (float)f->rate_x100 * (float)q->bpm_x100 / 6000;
        for (k->beats = 1; k->beats < 128 && n > (float)k->beats * 1.4142f;) k->beats *= 2;
    }
    k->lead = d; k->gen = q->load_gen;
    if (ms < q->beats[0].ms || ms >= q->beats[hi].ms) return -1;
    while (hi - lo > 1) { uint32_t m = (lo + hi) / 2; if (q->beats[m].ms <= ms) lo = m; else hi = m; }
    while (first < 4 && first < q->nbeats && q->beats[first].in_bar != 1) first++;
    if (first == 4 || first >= q->nbeats) first = 0;
    uint32_t span = q->beats[lo + 1].ms - q->beats[lo].ms, n = (uint32_t)k->beats;
    float part = span ? (float)(ms - q->beats[lo].ms) / (float)span : 0;
    return ((float)((lo + 128 - first) % n) + part) / (float)n;
}
/* v: its voice; loud 0 = it stays silent. s: the decks when it is to follow the beat, else NULL. *start: 1 = the voice was started just now */
static inline uint32_t clip_show_now(struct clip_show *k, const struct clip_file *f, struct clip_voice *v, int loud, const struct cdjv_state *s, long now, int *start)
{
    uint32_t whole = clip_frames(f); long gap = k->on ? now - k->last : SHOW_GAP + 1; float at;
    int away = gap > SHOW_GAP || gap < 0;
    *start = 0;
    if (!k->on) { *k = (struct clip_show){ .on = 1, .lead = -1 }; }
    k->last = now;
    if (!away) k->pos10 = (uint32_t)((k->pos10 + (uint64_t)gap * 441) % ((uint64_t)whole * 10));
    if (s && (at = show_beat(k, f, s)) >= 0) {
        uint32_t p = (uint32_t)(at * (float)whole);
        if (p >= whole) p = whole - 1;
        k->pos10 = p * 10;                 /* the beats end: on from here at its own speed */
        if (k->sounds) { cv_stop(v); k->sounds = 0; }
        return p;
    }
    if (!loud || !f->ch || s) { if (k->sounds) cv_stop(v); k->sounds = 0; return k->pos10 / 10; }
    if (!k->sounds || away) { cv_start(v, f, k->pos10 / 10, 0); k->sounds = 1; k->stuck = 0; k->place = k->pos10 / 10; *start = 1; }
    else {
        uint32_t p = cv_place(v);
        cv_alive(v);
        k->stuck = p == k->place ? k->stuck + (int)gap : 0; k->place = p;
        if (k->stuck < SHOW_STUCK) k->pos10 = p * 10;
    }
    return (k->pos10 / 10 + SHOW_LEAD) % whole;
}
#endif
