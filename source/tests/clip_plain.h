/* clip_plain.h -- ExtendRR tests: the plainest film there is, written without the encoder, so an emulated player can make it too.
 * Picture n is one colour, plain_rgb(n), with a white bar along the top as long as n in 8 x 8 blocks, 50 to a row. Its sound is a buzz.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CLIP_PLAIN_H
#define CLIP_PLAIN_H
#include <stdint.h>
#include <string.h>
#define PLAIN_PICTURE (1 + 1 + 12 + 1 + 8 + 2 + 188 * 2 + 1500)
static uint32_t plain_size(int pictures, uint32_t frames, int ch) { return 64 + 4 * ((uint32_t)pictures + 1) + (uint32_t)pictures * PLAIN_PICTURE + (frames + 255) / 256 * (uint32_t)(ch * 132); }
static void plain_u32(uint8_t *p, uint32_t v) { for (int b = 0; b < 4; b++) p[b] = (uint8_t)(v >> 8 * b); }
static uint32_t plain_crc(const uint8_t *p, uint32_t n) { uint32_t c = 0xffffffffu; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); } return ~c; }
static int plain_grey(int n) { return 40 + n * 5 % 120; }      /* both colours at the middle: grey */
/* f has plain_size() bytes */
static uint32_t plain_film(uint8_t *f, int pictures, int rate_x100, int ch)
{
    uint32_t frames = ch ? (uint32_t)((uint64_t)pictures * 4410000 / (uint32_t)rate_x100) : 0, size = plain_size(pictures, frames, ch), at = 64 + 4 * ((uint32_t)pictures + 1);
    memset(f, 0, 64); memcpy(f, "RRCLIP1\n", 8); plain_u32(f + 8, size); plain_u32(f + 16, 400 | 240 << 16);
    plain_u32(f + 20, (uint32_t)pictures); plain_u32(f + 24, (uint32_t)rate_x100 | (uint32_t)ch << 16); plain_u32(f + 28, frames);
    for (int n = 0; n < pictures; n++) {
        uint8_t *o = f + at;
        plain_u32(f + 64 + 4 * n, at | 1u << 31); at += PLAIN_PICTURE;
        *o++ = 1 | 2 | 4; *o++ = 1; memset(o, plain_grey(n), 4); o[4] = o[5] = 128; memset(o + 6, 255, 4); o[10] = o[11] = 128; o += 12;
        *o++ = 1; memset(o, 0, 4); memset(o + 4, 1, 4); o += 8; *o++ = 0; *o++ = 0;
        for (int b = 0; b < 1500; b++) { if (b % 8 == 0) { *o++ = 0xaa; *o++ = 0xaa; } *o++ = b < n; }      /* 1500 = 187 words and a half */
    }
    plain_u32(f + 64 + 4 * pictures, at);
    if (ch) {
        plain_u32(f + 32, at);
        for (uint32_t b = 0; b < (frames + 255) / 256; b++) {
            for (int c = 0; c < ch; c++, at += 4) { memset(f + at, 0, 4); f[at + 2] = 70; }
            for (int k = 0; k < ch * 128; k++) f[at++] = k / (4 * ch) & 1 ? 0xcc : 0x44;
        }
    }
    memcpy(f + 40, "PLAIN", 6);
    plain_u32(f + 12, plain_crc(f + 16, size - 16));
    return size;
}
#endif
