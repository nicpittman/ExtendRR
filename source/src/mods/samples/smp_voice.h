/* smp_voice.h -- ExtendRR: the sample pad's eight sounds over the music, one voice for each pad.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound thread only, and plain arithmetic: no lock, no memory request, no call. A part of a block in which nothing sounds is not
 * touched, so the music is what it was, bit for bit.
 *
 * A pad has one voice. Its orders come as one word (a number that changes with each order, what to do, in how many frames), so the
 * two threads never wait for each other; of two orders inside one block the later one counts. A press while the sound is still there
 * fades it out in 3 ms and starts it again; for a start on the beat the fade is over exactly on the beat.
 *
 * The voices are added up. Is the sum too loud, it is turned down as a whole and comes back in a quarter of a second, so several
 * sounds at once do not crackle. After that each sample goes through Instant Sample's liz_fit: music and sounds together stay
 * below full scale, or below the peak the music already had, whatever comes. The music is never turned down.
 */
#ifndef XRR_SMP_VOICE_H
#define XRR_SMP_VOICE_H
#include "../lizard/lizard_voice.h"

#define SMP_PADS  8
#define SMP_PART  64                      /* frames worked on at a time: the player's own block */
#define SMP_CEIL  0.45f                   /* the sum of the voices; one sound at full volume has 0.30 */
#define SMP_BACK  11025                   /* frames from silence to full again */

enum { SMP_START = 1, SMP_STOP, SMP_CANCEL };      /* CANCEL: only what waits for its beat */
#define SMP_LATEST 0x3fffffu              /* frames, 95 s */
#define SMP_WAITS(p)  (256u << (p))       /* in what smp_run returns: it waits for its beat. 1 << p: it sounds */

/* the order after was */
static inline uint32_t smp_order(uint32_t was, int what, uint32_t frames)
{
    return ((was >> 24) + 1) << 24 | (uint32_t)what << 22 | (frames > SMP_LATEST ? SMP_LATEST : frames);
}

struct smp_voice {
    const int16_t *pcm; uint32_t frames; int ch;            /* set before the first order and never again */
    uint32_t at;                          /* the next frame; frames = silent */
    uint32_t seen;                        /* the order it has answered */
    int32_t wait;                         /* frames until it starts; 0 = nothing waits, 1 = with the next frame */
    int out;                              /* frames left of a fade out */
};
struct smp_mix { struct smp_voice v[SMP_PADS]; float vol, ride; };      /* ride: the limiter's gain, 0 = nothing sounded before */

static inline void smp_take(struct smp_voice *v, uint32_t order)
{
    int what = (int)(order >> 22 & 3), sounds = v->at < v->frames;
    if (order == v->seen) return;
    v->seen = order;
    if (what != SMP_START) {
        v->wait = 0;
        if (what == SMP_STOP && sounds && !v->out) v->out = LIZ_FADE;
        return;
    }
    v->wait = (int32_t)(order & SMP_LATEST) + 1;
    if (sounds && v->wait <= (v->out ? v->out : LIZ_FADE)) v->wait = (v->out ? v->out : LIZ_FADE) + 1;
}

/* n frames of one voice on top of s. Returns 1 if there was anything */
static inline int smp_add(struct smp_voice *v, float *s, int n)
{
    int any = 0;
    if (!v->wait && v->at >= v->frames) return 0;
    for (int i = 0; i < n; i++) {
        if (v->wait) {
            if (!--v->wait) { v->at = 0; v->out = 0; }
            else if (v->wait <= LIZ_FADE && !v->out && v->at < v->frames) v->out = v->wait;
        }
        if (v->at >= v->frames) continue;
        const int16_t *p = v->pcm + v->at * (uint32_t)v->ch;
        uint32_t left = v->frames - v->at++;                /* one that is cut off at its end does not click either */
        float g = LIZ_LEVEL / 32768;
        if (left < LIZ_FADE) g *= (float)left / LIZ_FADE;
        if (v->out) { g *= (float)v->out / LIZ_FADE; if (!--v->out) v->at = v->frames; }
        s[2 * i] += g * p[0]; s[2 * i + 1] += g * p[v->ch - 1];
        any = 1;
    }
    return any;
}

/* n frames, left and right in turn. vol: 1 = as it is. on 0: nothing may sound, and what sounds ends in 3 ms.
 * Returns what is left to do: see SMP_WAITS */
static inline unsigned smp_run(struct smp_mix *m, float *lr, int n, const uint32_t *order, float vol, int on)
{
    unsigned left = 0; int sounds = 0;
    for (int p = 0; p < SMP_PADS; p++) {
        struct smp_voice *v = &m->v[p];
        smp_take(v, order[p]); sounds |= v->at < v->frames;
        if (!on) { v->wait = 0; if (v->at < v->frames && !v->out) v->out = LIZ_FADE; }
    }
    if (!sounds) { m->vol = vol; m->ride = 0; }
    for (int k; n > 0; n -= k, lr += 2 * k) {
        float s[2 * SMP_PART] = { 0 }, top = 0, from = m->vol * m->ride, to; int any = 0;
        k = n < SMP_PART ? n : SMP_PART;
        for (int p = 0; p < SMP_PADS; p++) any |= smp_add(&m->v[p], s, k);
        if (!any) { m->vol = vol; m->ride = 0; continue; }
        for (int i = 0; i < 2 * k; i++) { float a = s[i] < 0 ? -s[i] : s[i]; if (a > top) top = a; }
        top *= vol; to = m->ride > 0 ? m->ride + (float)k / SMP_BACK : 1; if (to > 1) to = 1;
        if (top * to > SMP_CEIL) to = SMP_CEIL / top;
        if (!(m->ride > 0)) from = to * vol;
        m->vol = vol; m->ride = to; to *= vol;
        for (int i = 0; i < k; i++) {
            float g = from + (to - from) * (float)(i + 1) / (float)k;      /* no step when the volume or the number of voices changes */
            lr[2 * i] += liz_fit(lr[2 * i], g * s[2 * i]); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g * s[2 * i + 1]);
        }
    }
    for (int p = 0; p < SMP_PADS; p++) left |= (m->v[p].at < m->v[p].frames ? 1u << p : 0) | (m->v[p].wait ? SMP_WAITS(p) : 0);
    return left;
}
#endif
