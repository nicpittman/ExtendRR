/* lizard_voice.h -- ExtendRR: one short recording, played once for each press, on top of the music.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound thread only, and plain arithmetic: no lock, no memory request, no call. While it is silent a block is not touched, so the
 * music is what it was, bit for bit. There is one place in the recording, never two: a press while it sounds fades it out in 3 ms
 * and starts it again. The music is never turned down: where the two together would be too much, the recording gives way.
 */
#ifndef XRR_LIZARD_VOICE_H
#define XRR_LIZARD_VOICE_H
#include <stdint.h>

#define LIZ_RATE  44100
#define LIZ_FADE  132                     /* frames, 3 ms */
/* Measured in the player's own mixer (CODE, run on the bench): where this goes in, a song that is at full scale, TRIM at 12 o'clock and
 * the fader up, stands at 0.25, and the MASTER knob fully up is x 1.78. So a recording with its peak at -3 dB comes out at 0.21, a voice
 * in a song; and both together stay below full scale behind the knob too, wherever it is. */
#define LIZ_LEVEL 0.3f
#define LIZ_TOP   0.56f                   /* recording and music together, where the music alone is below that */

struct liz_voice {
    const int16_t *pcm; uint32_t frames; int ch;            /* 1 or 2 channels; set before the first block and never again */
    uint32_t at;                          /* the next frame; frames = silent */
    uint32_t seen;                        /* presses it has answered */
    int out, again;                       /* frames left of a fade out, and whether it starts again after it */
};
static inline void liz_begin(struct liz_voice *v, const int16_t *pcm, uint32_t frames, int ch) { *v = (struct liz_voice){ .pcm = pcm, .frames = frames, .ch = ch, .at = frames }; }

/* What of w has room beside the music m: half of the room is left as it is, the rest is pressed together, so the room is never quite used up */
static inline float liz_fit(float m, float w)
{
    float a = w < 0 ? -w : w, half = (LIZ_TOP - (w < 0 ? -m : m)) * 0.5f;
    if (a <= half) return w;
    if (!(half > 0)) return 0;                              /* the music is there already; so for a sample that is no number */
    a = half * (2 - half / a);
    return w < 0 ? -a : a;
}

/* n frames, left and right in turn. on 0: it may not sound, and what sounds ends in 3 ms. Returns 1 while there is more to come */
static inline int liz_run(struct liz_voice *v, float *lr, int n, uint32_t presses, int on)
{
    if (presses != v->seen) {
        v->seen = presses;
        if (on && v->at >= v->frames) v->at = 0;
        else if (on) { v->again = 1; if (!v->out) v->out = LIZ_FADE; }
    }
    if (v->at >= v->frames) return 0;
    if (!on) { v->again = 0; if (!v->out) v->out = LIZ_FADE; }
    for (int i = 0; i < n && v->at < v->frames; i++) {
        const int16_t *s = v->pcm + v->at * (uint32_t)v->ch;
        uint32_t left = v->frames - v->at++;                /* a recording that is cut off at its end does not click either */
        float g = LIZ_LEVEL / 32768 * (left < LIZ_FADE ? (float)left / LIZ_FADE : 1);
        int fades = v->out > 0;
        if (fades) g *= (float)v->out-- / LIZ_FADE;
        lr[2 * i] += liz_fit(lr[2 * i], g * s[0]); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g * s[v->ch - 1]);
        if (!fades || (v->out && v->at < v->frames)) continue;
        v->at = v->again ? 0 : v->frames; v->out = v->again = 0;      /* faded out, or it ended by itself on the way */
    }
    return v->at < v->frames;
}
#endif
