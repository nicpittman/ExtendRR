/* movie_voice.h -- ExtendRR: the sound of a long film, and with it the clock of the whole film.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * mv_run is the sound thread's: plain arithmetic, no lock, no memory request, no log. It adds the film to a block of the master, as the
 * voice of a clip does (../clip/clip_voice.h: the same loudness, the same rule where both together would be too much), and starts and
 * stops in 3 ms. No deck plays meanwhile, so nothing has to be made quieter.
 *
 * It counts the frames, also those of a film without sound: the picture follows the place it says (mv_place). A piece that is not read
 * yet: silence, and the place stands still, so the picture waits with it. A broken piece: silence, and it goes on.
 *
 * It ends by itself: who runs the film says so at least twice a second (mv_alive), else it fades out.
 */
#ifndef XRR_MOVIE_VOICE_H
#define XRR_MOVIE_VOICE_H
#include "../clip/clip_voice.h"
#include "movie_ring.h"

struct movie_voice {
    /* set by the others, each at once */
    struct movie_ring *ring; uint32_t ask, from; int want; uint32_t alive;      /* ask: counts the jumps, each to frame `from` */
    /* said by the sound thread */
    uint32_t in, place, placed, dry;       /* it is in mv_run; the frame at the end of the last block, and after which jump; blocks that waited for a piece */
    /* its own */
    uint32_t seen, at, beat, since, piece; int gain; struct clip_snd s;
};
/* n frames, left and right in turn. 1 = there is more to come, 0 = it is silent */
static inline int mv_run(struct movie_voice *v, float *lr, int n)
{
    CV_SET(v->in, 1);
    struct movie_ring *r = CV_GET(v->ring); struct ring_place *p = NULL;
    uint32_t ask = CV_GET(v->ask), beat = CV_GET(v->alive), whole = r ? r->f.frames : 0;
    if (beat != v->beat) { v->beat = beat; v->since = 0; } else v->since += (uint32_t)n;
    int want = r && CV_GET(v->want) && v->since < CV_ALIVE;
    if (!r) v->gain = 0;                                      /* its owner waited for silence before it took the film away */
    for (int i = 0; r && i < n;) {
        int16_t b[2 * 64];
        if (!v->gain && ask != v->seen) { v->seen = ask; v->at = CV_GET(v->from); if (v->at > whole) v->at = whole; v->s.next = UINT32_MAX; }
        if (v->at >= whole) { v->gain = 0; break; }
        if (!v->gain && !want) break;
        uint32_t k = movie_piece_at(&r->f, v->at), first = movie_piece_frame(&r->f, k), end = movie_piece_frame(&r->f, k + 1);
        if (!p || k != v->piece) {
            if (p) ring_give(p);
            if (k != v->piece) v->s.next = UINT32_MAX;
            v->piece = k; p = ring_take(r, k);
            if (!p) { v->gain = 0; if (want) __atomic_fetch_add(&v->dry, 1, __ATOMIC_SEQ_CST); break; }
        }
        int last = k + 1 >= r->f.pieces || !ring_has(r, k + 1), m = n - i < 64 ? n - i : 64;       /* the sound ends with this piece: softly */
        if (end - v->at < (uint32_t)m) m = (int)(end - v->at);
        if (p->bad) { memset(b, 0, sizeof b); v->s.next = UINT32_MAX; } else clip_sound(&v->s, &p->f, v->at - first, b, m);
        for (int j = 0; j < m; j++, i++, v->at++) {
            if (want && ask == v->seen) v->gain += v->gain < CV_FADE; else v->gain -= v->gain > 0;
            float g = CV_LEVEL / 32768 * (float)v->gain / CV_FADE;
            if (last && end - v->at < CV_FADE) g *= (float)(end - v->at) / CV_FADE;
            lr[2 * i] += liz_fit(lr[2 * i], g * b[2 * j]); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g * b[2 * j + 1]);
        }
    }
    if (p) ring_give(p);
    int more = r && (v->gain || want || (ask != v->seen && CV_GET(v->want)));
    CV_SET(v->place, v->at); CV_SET(v->placed, v->seen);
    CV_SET(v->in, 0);
    return more;
}

/* ---- the others ---- */
static inline void mv_alive(struct movie_voice *v) { __atomic_fetch_add(&v->alive, 1, __ATOMIC_SEQ_CST); }
static inline void mv_go(struct movie_voice *v, int on) { mv_alive(v); CV_SET(v->want, on); }      /* 0 = it stands, 3 ms later */
static inline void mv_jump(struct movie_voice *v, uint32_t to) { CV_SET(v->from, to); __atomic_fetch_add(&v->ask, 1, __ATOMIC_SEQ_CST); }      /* one thread at a time */
static inline uint32_t mv_place(struct movie_voice *v) { return CV_GET(v->placed) == CV_GET(v->ask) ? CV_GET(v->place) : CV_GET(v->from); }
static inline void mv_let_go(struct movie_voice *v) { CV_SET(v->want, 0); CV_SET(v->ring, NULL); }      /* then wait for mv_free */
static inline int mv_free(struct movie_voice *v) { return !CV_GET(v->in); }
#endif
