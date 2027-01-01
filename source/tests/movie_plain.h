/* movie_plain.h -- ExtendRR tests: the plainest long film, written without the encoder: pieces of clip_plain.h's clips, 40 pictures a
 * piece, 20 a second. Picture n of the film is one grey, plain_grey(n), so a picture says where in the film it is. Its sound is a buzz.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MOVIE_PLAIN_H
#define MOVIE_PLAIN_H
#include <stdio.h>
#include "clip_plain.h"
#ifndef CLIP_MOST
#define CLIP_MOST (24u << 20)              /* clip_file.h */
#endif
#ifdef __APPLE__                             /* a Mac's own ones have 64 bits by themselves, and no other names */
#define open64  open
#define lseek64 lseek
#define pread64 pread
#define pwrite64 pwrite
#define off64_t off_t
#endif
#define MP_PER 40
#define MP_PIECE_MOST 220000
static uint32_t mp_piece(uint8_t *f, int first, int pictures, int ch)      /* f: MP_PIECE_MOST bytes; -> its bytes */
{
    uint32_t n = plain_film(f, pictures, 2000, ch);
    for (int i = 0; i < pictures; i++) { uint32_t at = (f[64 + 4 * i] | f[65 + 4 * i] << 8 | f[66 + 4 * i] << 16); memset(f + at + 2, plain_grey(first + i), 4); }
    plain_u32(f + 12, plain_crc(f + 16, n - 16));
    return n;
}
static void mp_head(uint8_t h[96], uint32_t size, int pictures, int ch, uint32_t list, uint32_t most, const char *name, const uint8_t *at, uint32_t bytes)
{
    int pieces = (pictures - 1) / MP_PER + 1;
    memset(h, 0, 96); memcpy(h, "RRMOVIE1", 8); plain_u32(h + 8, size); plain_u32(h + 16, (uint32_t)pictures); plain_u32(h + 20, 2000 | (uint32_t)ch << 16);
    plain_u32(h + 24, (uint32_t)pieces); plain_u32(h + 28, MP_PER); plain_u32(h + 32, list); plain_u32(h + 36, most); strncpy((char *)h + 40, name, 23);
    uint8_t *all = malloc(80 + bytes); memcpy(all, h + 16, 80); memcpy(all + 80, at, bytes); plain_u32(h + 12, plain_crc(all, 80 + bytes)); free(all);
}
/* harm: 0 = whole; 1 = piece 2 is broken; 2 = it ends too early; 3 = the list is damaged */
static int mp_film(const char *path, const char *name, int pictures, int ch, int harm)
{
    int pieces = (pictures - 1) / MP_PER + 1; uint32_t at = 96, most = 0, bytes = 4 * ((uint32_t)pieces + 1); uint8_t h[96] = { 0 }, *list = calloc(1, bytes), *f = malloc(MP_PIECE_MOST);
    FILE *o = fopen(path, "wb");
    if (!o) return -1;
    fwrite(h, 1, 96, o);
    for (int i = 0; i < pieces; i++) {
        uint32_t n = mp_piece(f, i * MP_PER, i + 1 < pieces ? MP_PER : pictures - i * MP_PER, ch);
        if (harm == 1 && i == 2) f[n / 2] ^= 1;
        plain_u32(list + 4 * i, at); fwrite(f, 1, n, o); at += n; if (n > most) most = n;
    }
    plain_u32(list + 4 * pieces, at); mp_head(h, at + bytes, pictures, ch, at, most, name, list, bytes);
    if (harm == 3) list[4] ^= 1;
    if (harm != 2) fwrite(list, 1, bytes, o);
    fseek(o, 0, SEEK_SET); fwrite(h, 1, 96, o); fclose(o); free(list); free(f);
    return 0;
}
/* A clip, 20 pictures a second, picture n plain_grey(n) as in a film. harm: 0 = whole; 1 = a byte in its middle is wrong; 2 = its end is
 * missing; 3 = its sound is a second shorter than its pictures; 4 = it says more than 24 MB, and the file (a hole) has as many */
static uint32_t mp_clip(const char *path, int pictures, int ch, int harm)
{
    uint8_t *f = malloc(plain_size(pictures, (uint32_t)pictures * 2205, ch)); uint32_t n = plain_film(f, pictures, 2000, ch); FILE *o = fopen(path, "wb");
    for (int i = 0; i < pictures; i++) memset(f + 64 + 4 * (pictures + 1) + i * PLAIN_PICTURE + 8, plain_grey(i), 4);      /* no white bar: after 10 s it would reach where the grey is looked at */
    plain_u32(f + 12, plain_crc(f + 16, n - 16));
    if (harm == 1) f[n / 2] ^= 1;
    if (harm == 3) { n -= 44032 / 256 * 132 * (uint32_t)ch; plain_u32(f + 8, n); plain_u32(f + 28, (uint32_t)pictures * 2205 / 256 * 256 + (pictures * 2205 % 256 ? 256 : 0) - 44032); plain_u32(f + 12, plain_crc(f + 16, n - 16)); }
    if (harm == 4) plain_u32(f + 8, CLIP_MOST + 1);
    if (o) { fwrite(f, 1, harm == 2 ? n - 1000 : n, o); if (harm == 4) { fseek(o, CLIP_MOST, SEEK_SET); fputc(0, o); } fclose(o); }
    free(f); return n;
}
#endif
