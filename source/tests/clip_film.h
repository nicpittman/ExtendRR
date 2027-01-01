/* clip_film.h -- ExtendRR tests: a film made here, for the tests of src/mods/clip. Its pictures are drawn, its sound is a tone.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CLIP_FILM_H
#define CLIP_FILM_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../tools/clip/clip_enc.h"

static void film_rgb(uint8_t *o, int n)       /* picture n: a slope that moves, a ball, a bar, and a cut after every 25 */
{
    int cut = n / 25;
    for (int y = 0; y < CLIP_H; y++) for (int x = 0; x < CLIP_W; x++, o += 3) {
        int bx = x - (40 + n * 7 % 320), by = y - (120 + (n * 11 % 100) - 50);
        o[0] = (uint8_t)((x + 3 * n) / 2 + 60 * cut); o[1] = (uint8_t)(y + 40 * cut); o[2] = (uint8_t)((x ^ y) & 64 ? 200 : 40);
        if (bx * bx + by * by < 900) o[0] = 255, o[1] = o[2] = 240;
        if (y > 220 && x < n * 8 % 400) o[0] = o[1] = 0, o[2] = 255;
    }
}
static void film_u32(uint8_t *p, uint32_t v) { for (int b = 0; b < 4; b++) p[b] = (uint8_t)(v >> 8 * b); }
static void film_seal(uint8_t *f, uint32_t n) { film_u32(f + 8, n); film_u32(f + 12, clip_crc(0, f + 16, n - 16)); }      /* after a change on purpose: only what is behind the check can refuse it */
static double film_tone(uint32_t i, int c) { return (18000 + 6000 * sin(i * 6.283185307 / CLIP_RATE)) * sin(i * (c ? 0.05 : 0.0627)); }      /* it swells once a second */
/* the file, in memory of exactly its size */
static uint8_t *film_make(int pictures, int rate_x100, int ch, uint32_t *size)
{
    static uint8_t rgb[CLIP_W * CLIP_H * 3], one[CLIP_ENC_MOST];
    struct clip_enc *e = clip_enc_new(6000);
    uint32_t base = CLIP_HEAD + 4 * ((uint32_t)pictures + 1), frames = ch ? (uint32_t)((uint64_t)pictures * 100 * CLIP_RATE / (uint32_t)rate_x100) : 0, at = base;
    uint8_t *f = malloc(base + (size_t)pictures * CLIP_ENC_MOST + clip_sound_bytes(frames, ch));
    for (int i = 0; i < pictures; i++) {
        int key; film_rgb(rgb, i);
        uint32_t k = clip_enc_picture(e, rgb, CLIP_W * 3, 3, one, &key);
        memcpy(f + at, one, k); film_u32(f + CLIP_HEAD + 4 * i, at | (uint32_t)key << 31); at += k;
    }
    film_u32(f + CLIP_HEAD + 4 * pictures, at);
    clip_enc_free(e);
    if (ch) {
        int16_t *s = malloc((size_t)frames * 2 * (size_t)ch);
        for (uint32_t i = 0; i < frames; i++) for (int c = 0; c < ch; c++) s[i * (uint32_t)ch + (uint32_t)c] = (int16_t)film_tone(i, c);
        clip_enc_sound(s, frames, ch, f + at); free(s);
    }
    *size = at + clip_sound_bytes(frames, ch);
    clip_enc_head(f, *size, (uint32_t)pictures, (uint32_t)rate_x100, ch, frames, ch ? at : 0, "TEST FILM");
    film_seal(f, *size);
    uint8_t *exact = malloc(*size); memcpy(exact, f, *size); free(f);      /* the memory checker sees a byte too far */
    return exact;
}
#endif
