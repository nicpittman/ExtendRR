/* movie_enc.c -- ExtendRR tools: makes long films. See movie_enc.h; the form of the file is told in src/mods/movies/movie_file.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "movie_enc.h"
#include <stdlib.h>
#include <string.h>

#define PER   MOVIE_PIECE
#define BASE  (CLIP_HEAD + 4 * (PER + 1))                     /* the first picture of a full piece */
#define FOUR_GB 0xffffffffull                                 /* the largest file on a stick with FAT32 */
static void u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }
static void seal(uint8_t *f, uint32_t n) { u32(f + 8, n); u32(f + 12, clip_crc(0, f + 16, n - 16)); }

/* ---- pictures ---- */
struct movie_pics { struct clip_enc *e; uint32_t rate, n, len, all, taken; double psnr; uint32_t at[PER + 1]; uint8_t out[BASE + PER * CLIP_ENC_MOST]; };
struct movie_pics *movie_pics_new(uint32_t target, uint32_t rate)
{
    struct movie_pics *m = calloc(1, sizeof *m);
    if (m && !(m->e = clip_enc_new(target))) { free(m); m = NULL; }
    if (m) m->rate = rate;
    return m;
}
void movie_pics_free(struct movie_pics *m) { if (m) clip_enc_free(m->e); free(m); }
double movie_pics_psnr(const struct movie_pics *m) { return m->all ? m->psnr / m->all : 0; }
const uint32_t *movie_pics_shown(const struct movie_pics *m) { const struct clip_dec *d = clip_enc_shown(m->e); return d->pic[d->cur]; }
int movie_pics_add(struct movie_pics *m, const uint8_t *rgb, int stride, int bytes)
{
    int key;
    if (m->taken || m->n >= PER) m->n = m->len = m->taken = 0;
    if (!m->n) clip_enc_key(m->e);
    uint32_t k = clip_enc_picture(m->e, rgb, stride, bytes, m->out + BASE + m->len, &key);
    m->at[m->n++] = m->len | (uint32_t)key << 31; m->len += k; m->all++; m->psnr += clip_enc_psnr(m->e);
    return m->n >= PER;
}
uint32_t movie_pics_piece(struct movie_pics *m, const uint8_t **p)
{
    uint32_t base = CLIP_HEAD + 4 * (m->n + 1), size = base + m->len;
    if (!m->n || m->taken) return 0;
    if (base != BASE) memmove(m->out + base, m->out + BASE, m->len);
    m->at[m->n] = m->len;
    for (uint32_t i = 0; i <= m->n; i++) u32(m->out + CLIP_HEAD + 4 * i, m->at[i] + base);
    clip_enc_head(m->out, size, m->n, m->rate, 0, 0, 0, "");
    seal(m->out, size);
    *p = m->out; m->taken = 1;                                /* the next picture begins a new one */
    return size;
}

/* ---- the film ---- */
struct movie_make { uint32_t rate, pictures, pieces, most; int ch, step[2], ended; uint64_t at; uint32_t room; uint8_t *list; uint8_t out[MOVIE_LARGE]; };
static uint32_t frame(uint32_t picture, uint32_t rate) { return (uint32_t)((uint64_t)picture * 100 * CLIP_RATE / rate); }
struct movie_make *movie_make_new(uint32_t rate, int ch)
{
    struct movie_make *m = rate >= 500 && rate <= 2500 && ch >= 0 && ch <= 2 ? calloc(1, sizeof *m) : NULL;
    if (m) { m->rate = rate; m->ch = ch; m->at = MOVIE_HEAD; }
    return m;
}
void movie_make_free(struct movie_make *m) { if (m) free(m->list); free(m); }
uint32_t movie_make_wants(const struct movie_make *m, const uint8_t *piece) { return m->ch ? frame(m->pictures + clip_u32(piece + 20), m->rate) - frame(m->pictures, m->rate) : 0; }
static int listed(struct movie_make *m)                       /* where the next piece begins */
{
    if (m->pieces >= m->room) {
        uint8_t *l = realloc(m->list, 4 * (size_t)(m->room + 1024));
        if (!l) return -1;
        m->list = l; m->room += 1024;
    }
    u32(m->list + 4 * m->pieces, (uint32_t)m->at);
    return 0;
}
uint32_t movie_make_piece(struct movie_make *m, const uint8_t *piece, uint32_t n, const int16_t *lr, const uint8_t **p)
{
    struct clip_file c;
    if (m->ended || clip_open(&c, piece, n) || c.ch || c.rate_x100 != m->rate || c.pictures > PER) return 0;
    uint32_t frames = movie_make_wants(m, piece), size = n + clip_sound_bytes(frames, m->ch);
    if (size > MOVIE_LARGE || m->pieces >= MOVIE_PIECES || frame(m->pictures, m->rate) > MOVIE_FRAMES - 100 * CLIP_RATE || m->at + size + 4 * (m->pieces + 2) > FOUR_GB || listed(m)) return 0;
    memcpy(m->out, piece, n);
    if (m->ch) {
        clip_enc_sound_on(lr, frames, m->ch, m->out + n, m->step);
        m->out[26] = (uint8_t)m->ch; u32(m->out + 28, frames); u32(m->out + 32, n);
        seal(m->out, size);
    }
    m->ended = c.pictures < PER;                              /* only the last one is shorter */
    m->pictures += c.pictures; m->pieces++; m->at += size; if (size > m->most) m->most = size;
    *p = m->out;
    return size;
}
uint32_t movie_make_end(struct movie_make *m, const char *name, uint8_t h[MOVIE_HEAD], const uint8_t **p)
{
    uint32_t n = 4 * (m->pieces + 1); uint8_t clip[CLIP_HEAD];
    if (!m->pieces || listed(m)) return 0;
    clip_enc_head(clip, 0, 0, 0, 0, 0, 0, name);              /* its name, cut to 23 bytes without cutting a letter */
    memset(h, 0, MOVIE_HEAD); memcpy(h, "RRMOVIE1", 8); memcpy(h + 40, clip + 40, 24);
    u32(h + 8, (uint32_t)m->at + n); u32(h + 16, m->pictures); u32(h + 20, m->rate | (uint32_t)m->ch << 16);
    u32(h + 24, m->pieces); u32(h + 28, PER); u32(h + 32, (uint32_t)m->at); u32(h + 36, m->most);
    u32(h + 12, clip_crc(clip_crc(0, h + 16, MOVIE_HEAD - 16), m->list, n));
    *p = m->list;
    return n;
}
