/* clip_voice.h -- ExtendRR: the sound of a film, on top of the music.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * cv_run is the sound thread's: plain arithmetic, no lock, no memory request, no log. As Instant Sample (lizard_voice.h): where
 * both together would be too much the film gives way. While it is silent a block is not touched. It starts and stops in 3 ms, and so
 * do the two ends of the film. The picture follows the place it says (cv_place).
 *
 * It ends by itself: who shows the picture says so at least twice a second (cv_alive), else it fades out. So a view that is gone, or
 * a thread that hangs, never leaves its sound behind. One that ends after a while (most) fades out before that.
 *
 * alone (Rickroll): the music goes silent in 50 ms and comes back in 50 ms. That is only a factor on the block that is just made, worked
 * out anew for each one from whether this voice sounds: no fader, no deck and no setting knows of it. So whatever ends the voice brings
 * the music back too, and so does a thread that says nothing for 0.4 s. A film without sound has no voice and mutes nothing.
 *
 * The film's memory: cv_let_go(), then wait until cv_free(): the sound thread cannot be in it any more. It never waits itself.
 */
#ifndef XRR_CLIP_VOICE_H
#define XRR_CLIP_VOICE_H
#include "../lizard/lizard_voice.h"
#include "clip_file.h"

#define CV_FADE  132                      /* frames, 3 ms */
#define CV_ALIVE (CLIP_RATE / 2)
#define CV_ALIVE_ALONE (CLIP_RATE * 4 / 10)      /* with CV_DOWN the music is back within half a second */
#define CV_DOWN  (CLIP_RATE / 20)         /* the music goes and comes in 50 ms */
#define CV_TAIL  CLIP_RATE                /* the end of one that is cut: 1 s, or an eighth of it all */
#define CV_LEVEL LIZ_LEVEL                /* a film at full scale comes out as loud as a song: lizard_voice.h has the measured numbers */

struct clip_voice {
    /* set by the others, each at once */
    const struct clip_file *film; uint32_t whole;            /* whole: frames of one round, pictures and all; set before film */
    uint32_t ask, from, most;             /* ask: counts the starts, each from frame `from`; most: it ends after so many frames, 0 = round and round */
    int want, alone; uint32_t alive;      /* alone: the music is silent meanwhile; set before a start */
    /* said by the sound thread */
    uint32_t in, place, placed, ends;     /* it is in cv_run; frame at the end of the last block, and of which start; how often `most` was reached */
    int muted;                            /* 0 = the music is all there */
    /* the sound thread's own */
    uint32_t seen, at, done, beat, since; int gain, most_told, down; struct clip_snd s;
};
#define CV_GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define CV_SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

static inline uint32_t clip_frames(const struct clip_file *f) { return (uint32_t)((uint64_t)f->pictures * 100 * CLIP_RATE / f->rate_x100); }
static inline uint32_t clip_picture_at(const struct clip_file *f, uint32_t frame)
{
    uint32_t n = (uint32_t)((uint64_t)frame * f->rate_x100 / (100u * CLIP_RATE));
    return n < f->pictures ? n : f->pictures - 1;
}
/* the music by itself, before the film is added; down: it has to go. All there and not to go: not touched, bit for bit */
static inline void cv_music(struct clip_voice *v, float *lr, int n, int down)
{
    for (int i = 0; i < n && (down || v->down); i++) {
        if (!down) v->down--; else if (v->down < CV_DOWN) v->down++;
        float g = (float)(CV_DOWN - v->down) / CV_DOWN;
        if (v->down == CV_DOWN) lr[2 * i] = lr[2 * i + 1] = 0; else { lr[2 * i] *= g; lr[2 * i + 1] *= g; }
    }
}
/* n frames, left and right in turn. 1 = there is more to come, 0 = it is silent */
static inline int cv_run(struct clip_voice *v, float *lr, int n)
{
    int more = 0;
    CV_SET(v->in, 1);
    const struct clip_file *f = CV_GET(v->film);
    uint32_t ask = CV_GET(v->ask), beat = CV_GET(v->alive), most = CV_GET(v->most), whole = CV_GET(v->whole);
    if (beat != v->beat) { v->beat = beat; v->since = 0; } else v->since += (uint32_t)n;
    int alone = CV_GET(v->alone), want = f && whole && f->ch && CV_GET(v->want) && v->since < (alone ? CV_ALIVE_ALONE : CV_ALIVE);
    cv_music(v, lr, n, alone && want && !(most && ask == v->seen && v->done >= most));
    uint32_t tail = most / 8 < CV_TAIL ? most / 8 : CV_TAIL;
    if (!f) v->gain = 0;                                      /* its owner waited for silence before it took the film away */
    for (int i = 0; f && i < n;) {
        int16_t b[2 * 64];
        if (!v->gain && ask != v->seen) { v->seen = ask; v->at = CV_GET(v->from) % (whole ? whole : 1); v->done = 0; v->most_told = 0; v->s.next = UINT32_MAX; }
        if (most && v->done >= most) { if (!v->most_told) { v->most_told = 1; __atomic_fetch_add(&v->ends, 1, __ATOMIC_SEQ_CST); } want = 0; v->gain = 0; }
        if (!v->gain && !want) break;
        int k = n - i < 64 ? n - i : 64;
        if (whole - v->at < (uint32_t)k) k = (int)(whole - v->at);
        if (most && most - v->done < (uint32_t)k) k = (int)(most - v->done);
        clip_sound(&v->s, f, v->at, b, k);
        for (int j = 0; j < k; j++, i++, v->at++, v->done++) {
            uint32_t end = f->frames > v->at ? f->frames - v->at : 0, edge = v->at < end ? v->at : end;      /* its first and last 3 ms */
            int up = want && ask == v->seen;
            if (up) v->gain += v->gain < CV_FADE; else v->gain -= v->gain > 0;
            float g = CV_LEVEL / 32768 * (float)v->gain / CV_FADE;
            if (edge < CV_FADE) g *= (float)edge / CV_FADE;
            if (most && most - v->done < tail) g *= (float)(most - v->done) / (float)tail;
            lr[2 * i] += liz_fit(lr[2 * i], g * b[2 * j]); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g * b[2 * j + 1]);
        }
        if (v->at >= whole) v->at = 0;
    }
    more = v->down || (f && (v->gain || want || (ask != v->seen && CV_GET(v->want))));
    CV_SET(v->muted, v->down);
    CV_SET(v->place, v->at); CV_SET(v->placed, v->seen);
    CV_SET(v->in, 0);
    return more;
}

/* ---- the others. One thread at a time for start, stop and let_go of one voice ---- */
static inline void cv_alive(struct clip_voice *v) { __atomic_fetch_add(&v->alive, 1, __ATOMIC_SEQ_CST); }
static inline void cv_start(struct clip_voice *v, const struct clip_file *f, uint32_t from, uint32_t most)
{
    CV_SET(v->whole, clip_frames(f)); CV_SET(v->from, from); CV_SET(v->most, most); CV_SET(v->film, f);
    cv_alive(v); __atomic_fetch_add(&v->ask, 1, __ATOMIC_SEQ_CST); CV_SET(v->want, 1);
}
static inline void cv_stop(struct clip_voice *v) { CV_SET(v->want, 0); }
static inline uint32_t cv_place(struct clip_voice *v) { return CV_GET(v->placed) == CV_GET(v->ask) ? CV_GET(v->place) : CV_GET(v->from); }
static inline void cv_let_go(struct clip_voice *v) { CV_SET(v->want, 0); CV_SET(v->film, NULL); }      /* then wait for cv_free */
static inline int cv_free(struct clip_voice *v) { return !CV_GET(v->in); }
#endif
