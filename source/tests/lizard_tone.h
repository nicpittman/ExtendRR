/* lizard_tone.h -- ExtendRR tests: a WAV for the Lizard button. A tone made here; no recording is part of the tests.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef LIZARD_TONE_H
#define LIZARD_TONE_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define TONE_PEAK 23197                                     /* -3 dB */
static int16_t tone_at(int i, int c) { return (int16_t)(TONE_PEAK * sin(i * (c ? 0.09 : 0.0627) + 1.2)); }      /* 440 Hz left, 632 Hz right; not 0 at either end */
/* the file as bytes in to[]; returns how many. extra: bytes of a chunk before the sound */
static int tone_wav(uint8_t *to, int frames, int ch, int bits, int rate, int extra)
{
    uint8_t *p = to; int one = ch * bits / 8, data = frames * one;
    #define U4(v) do { uint32_t u_ = (uint32_t)(v); for (int k_ = 0; k_ < 4; k_++) *p++ = (uint8_t)(u_ >> (8 * k_)); } while (0)
    #define U2(v) do { *p++ = (uint8_t)(v); *p++ = (uint8_t)((v) >> 8); } while (0)
    memcpy(p, "RIFF", 4); p += 4; U4(4 + 24 + (extra ? 8 + extra + (extra & 1) : 0) + 8 + data); memcpy(p, "WAVEfmt ", 8); p += 8;
    U4(16); U2(1); U2(ch); U4(rate); U4(rate * one); U2(one); U2(bits);
    if (extra) { memcpy(p, "LIST", 4); p += 4; U4(extra); memset(p, 'x', (size_t)(extra + (extra & 1))); p += extra + (extra & 1); }
    memcpy(p, "data", 4); p += 4; U4(data);
    for (int i = 0; i < frames; i++) for (int c = 0; c < ch; c++) { int v = tone_at(i, c); for (int k = bits - 16; k > 0; k -= 8) *p++ = 0; U2(v); }
    #undef U4
    #undef U2
    return (int)(p - to);
}
#endif
