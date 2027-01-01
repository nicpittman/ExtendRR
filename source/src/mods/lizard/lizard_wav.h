/* lizard_wav.h -- ExtendRR: is this a recording the Lizard button can play, and where in the file is it?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The file comes from a stick and may hold anything: nothing in it is believed before it is compared with what was read.
 */
#ifndef XRR_LIZARD_WAV_H
#define XRR_LIZARD_WAV_H
#include "lizard_voice.h"
#include <string.h>

#define LIZ_MOST   (10 * LIZ_RATE)        /* frames, 10 s: 1.7 MB in stereo */
#define LIZ_LEAST  (4 * LIZ_FADE)
#define LIZ_HEAD   8192                   /* what may stand before the sound: names, dates */
#define LIZ_BYTES  (LIZ_MOST * 4 + LIZ_HEAD)
#define LIZ_FILE   (4 << 20)              /* so much of a file is read: 10 s with 32 bit and a cover fit */

static inline uint32_t liz_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint32_t liz_u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }

struct liz_at { uint32_t from, frames; int ch; };           /* where the sound begins, in bytes, and how much there is */
/* f: the first n bytes of the file, at most LIZ_BYTES. NULL = good; else what is wrong, for the log */
static inline const char *liz_wav(const uint8_t *f, uint32_t n, struct liz_at *o)
{
    uint32_t one = 0;                                       /* bytes a frame, 0 = its format is not known yet */
    if (n < 12 || memcmp(f, "RIFF", 4) || memcmp(f + 8, "WAVE", 4)) return "it is not a WAV file";
    for (uint32_t at = 12; n - at >= 8;) {
        const uint8_t *p = f + at + 8; uint32_t size = liz_u32(f + at + 4), rest = n - at - 8;
        if (!memcmp(f + at, "fmt ", 4)) {
            if (size < 16 || rest < 16) return "its format is cut off";
            if (liz_u16(p) != 1 || liz_u16(p + 14) != 16) return "it is not plain 16 bit";
            if (liz_u32(p + 4) != LIZ_RATE) return "it is not 44.1 kHz";
            o->ch = (int)liz_u16(p + 2); one = 2 * liz_u16(p + 2);
            if (o->ch != 1 && o->ch != 2) return "it is neither mono nor stereo";
        } else if (!memcmp(f + at, "data", 4)) {
            if (!one) return "its sound comes before its format";
            o->from = at + 8; o->frames = (size < rest ? size : rest) / one;      /* a writer that did not know the length says too much */
            if (o->frames > LIZ_MOST) o->frames = LIZ_MOST;       /* the first 10 s of a longer one; liz_run fades its end out */
            return o->frames < LIZ_LEAST ? "there is no sound in it" : NULL;
        }
        if (rest < 2 || size > rest - (size & 1)) break;
        at += 8 + size + (size & 1);
    }
    return "there is no sound in it";
}
#endif
