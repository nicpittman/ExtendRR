/* clip_dec.c -- ExtendRR: a short film for VJ View, reading the file (clip_file.h says what is in it).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Safe with any bytes: a block takes at most 18 bytes, so with 20 left nothing has to be asked in between; the last ones are
 * read from a copy with zeros behind it. Where a part of the picture comes from is kept inside the picture.
 */
#include "clip_file.h"
#include <string.h>

/* ---------------------------------- the file --------------------------------- */
uint32_t clip_crc(uint32_t crc, const uint8_t *p, uint32_t n)
{
    static const uint32_t T[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };
    crc = ~crc;
    while (n--) { crc ^= *p++; crc = crc >> 4 ^ T[crc & 15]; crc = crc >> 4 ^ T[crc & 15]; }
    return ~crc;
}
static uint32_t place(const struct clip_file *f, uint32_t i) { return clip_u32(f->at + 4 * i); }

const char *clip_open(struct clip_file *f, const uint8_t *p, uint32_t n)
{
    memset(f, 0, sizeof *f);
    if (n < CLIP_HEAD || memcmp(p, "RRCLIP", 6)) return "it is no clip for the player: make one with tools/clip or in ExtendRR Studio";
    if (p[6] != '1' || p[7] != '\n') return "it was made for another version";
    if (clip_u32(p + 8) != n) return clip_u32(p + 8) > n ? "it is incomplete: copy it again" : "it is larger than it should be";
    if (clip_u16(p + 16) != CLIP_W || clip_u16(p + 18) != CLIP_H) return "its pictures are not 400 x 240";
    uint32_t pictures = clip_u32(p + 20), rate = clip_u16(p + 24), ch = clip_u16(p + 26), frames = clip_u32(p + 28), sound = clip_u32(p + 32), end = sound ? sound : n;
    if (!pictures || pictures > CLIP_PICTURES || rate < 500 || rate > 2500) return "it has no pictures, too many, or too many per second";
    if (ch > 2 || (sound && (sound > n || sound < CLIP_HEAD)) || !sound != !ch || !ch != !frames) return "its sound data is in the wrong place";
    if (sound && (frames > CLIP_MOST || clip_sound_bytes(frames, (int)ch) != n - sound)) return "its sound is incomplete";
    uint32_t first = CLIP_HEAD + 4 * (pictures + 1);
    if (first > end) return "its pictures are incomplete";
    if (clip_crc(0, p + 16, n - 16) != clip_u32(p + 12)) return "it is damaged: copy it again";
    f->p = p; f->size = n; f->pictures = pictures; f->rate_x100 = rate; f->at = p + CLIP_HEAD;
    if (sound) { f->sound = p + sound; f->frames = frames; f->ch = (int)ch; }
    memcpy(f->name, p + 40, sizeof f->name - 1);
    if ((place(f, 0) & 0x7fffffffu) != first || !(place(f, 0) >> 31) || place(f, pictures) != end) return "its list of pictures is damaged";
    for (uint32_t i = 0; i < pictures; i++) if ((place(f, i) & 0x7fffffffu) >= (place(f, i + 1) & 0x7fffffffu)) return "its list of pictures is damaged";
    return NULL;
}

/* --------------------------------- a picture --------------------------------- */
static inline uint32_t c8(int v) { return (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
void clip_cell_rgb(const uint8_t *c, uint32_t *px)
{
    int b = c[4] - 128, r = c[5] - 128, dr = (359 * r + 128) >> 8, dg = (-88 * b - 183 * r + 128) >> 8, db = (454 * b + 128) >> 8;
    for (int i = 0; i < 4; i++) px[i] = c8(c[i] + dr) << 16 | c8(c[i] + dg) << 8 | c8(c[i] + db);
}
static inline void put2(uint32_t *o, const uint32_t *c) { memcpy(o, c, 8); memcpy(o + CLIP_W, c + 2, 8); }
static inline void copy(uint32_t *o, const uint32_t *q, int n) { for (int y = 0; y < n; y++, o += CLIP_W, q += CLIP_W) memcpy(o, q, (size_t)n * 4); }
static inline const uint32_t *from(const uint32_t *old, int x, int y, int n)      /* n x n pixels from there, or the nearest there are */
{
    x = x < 0 ? 0 : x > CLIP_W - n ? CLIP_W - n : x; y = y < 0 ? 0 : y > CLIP_H - n ? CLIP_H - n : y;
    return old + y * CLIP_W + x;
}
struct in { const uint8_t *p, *end; uint32_t word; int left; };
static inline unsigned code(struct in *s)
{
    if (!s->left) { s->word = clip_u16(s->p); s->p += 2; s->left = 8; }
    return s->word >> 2 * --s->left & 3;
}
static inline void block(struct clip_dec *d, struct in *s, uint32_t *o, const uint32_t *old, int x, int y, int mx, int my)
{
    switch (code(s)) {
    case CLIP_STAY: copy(o, old + y * CLIP_W + x, 8); return;
    case CLIP_MOVE: { int m = *s->p++; copy(o, from(old, x + mx + (m >> 4), y + my + (m & 15), 8), 8); return; }
    case CLIP_TILE: {
        const uint32_t *t = d->tile[*s->p++];
        for (int j = 0; j < 4; j++, t += 4, o += 2 * CLIP_W) {
            for (int i = 0; i < 4; i++) o[2 * i] = o[2 * i + 1] = t[i];
            memcpy(o + CLIP_W, o, 32);
        }
        return; }
    default: break;
    }
    for (int k = 0; k < 4; k++) {
        int i = k % 2 * 4, j = k / 2 * 4; uint32_t *q = o + j * CLIP_W + i;
        switch (code(s)) {
        case CLIP_STAY: copy(q, old + (y + j) * CLIP_W + x + i, 4); break;
        case CLIP_MOVE: { int m = *s->p++; copy(q, from(old, x + i + mx + (m >> 4), y + j + my + (m & 15), 4), 4); break; }
        case CLIP_TILE: { const uint32_t *t = d->tile[*s->p++]; for (int r = 0; r < 4; r++) memcpy(q + r * CLIP_W, t + 4 * r, 16); break; }
        default: put2(q, d->cell[s->p[0]]); put2(q + 2, d->cell[s->p[1]]); put2(q + 2 * CLIP_W, d->cell[s->p[2]]); put2(q + 2 * CLIP_W + 2, d->cell[s->p[3]]); s->p += 4; break;
        }
    }
}
int clip_decode_bytes(struct clip_dec *d, const uint8_t *p, uint32_t n)
{
    const uint8_t *end = p + n; uint8_t rest[64]; int tail = 0;
    if (!n) return -1;
    unsigned flags = *p++;
    if (flags & CLIP_SAME) return n == 1 ? 0 : -1;
    if (flags & CLIP_CELLS) {
        if (p >= end || end - p < 1 + 6 * (*p + 1)) return -1;
        int k = *p++ + 1;
        for (int i = 0; i < k; i++, p += 6) clip_cell_rgb(p, d->cell[i]);
    }
    if (flags & CLIP_TILES) {
        if (p >= end || end - p < 1 + 4 * (*p + 1)) return -1;
        int k = *p++ + 1;
        for (int i = 0; i < k; i++, p += 4) for (int c = 0; c < 4; c++) {
            uint32_t *t = d->tile[i] + c / 2 * 8 + c % 2 * 2; const uint32_t *q = d->cell[p[c]];
            t[0] = q[0]; t[1] = q[1]; t[4] = q[2]; t[5] = q[3];
        }
    }
    if (end - p < 2) return -1;
    int mx = (int8_t)p[0] - 8, my = (int8_t)p[1] - 8;
    struct in s = { p + 2, end, 0, 0 };
    const uint32_t *old = d->pic[d->cur]; uint32_t *to = d->pic[d->cur ^ 1];
    for (int y = 0; y < CLIP_H; y += 8) for (int x = 0; x < CLIP_W; x += 8) {
        if (s.end - s.p < 20 && !tail) {                      /* the last bytes, with room behind them */
            size_t left = (size_t)(s.end - s.p);
            memset(rest, 0, sizeof rest); memcpy(rest, s.p, left);
            s.p = rest; s.end = rest + left; tail = 1;
        }
        block(d, &s, to + y * CLIP_W + x, old, x, y, mx, my);
        if (s.p > s.end) return -1;                           /* it ended too early; at most 18 bytes too far, all in rest */
    }
    if (s.p != s.end) return -1;
    d->cur ^= 1;
    return 0;
}
void clip_dec_reset(struct clip_dec *d) { memset(d, 0, sizeof *d); d->shown = -1; }
int clip_next(const struct clip_dec *d, const struct clip_file *f, uint32_t n)
{
    int32_t want = (int32_t)n, i = want;
    if (n >= f->pictures || want == d->shown) return -1;
    if (want == d->shown + 1) return want;
    while (i > 0 && !(place(f, (uint32_t)i) >> 31) && i != d->shown + 1) i--;      /* back to a key, or to what comes next anyway */
    return i;
}
int clip_decode(struct clip_dec *d, const struct clip_file *f, uint32_t n)
{
    if (n >= f->pictures) return -1;
    uint32_t a = place(f, n) & 0x7fffffffu, b = place(f, n + 1) & 0x7fffffffu;
    int bad = clip_decode_bytes(d, f->p + a, b - a);
    d->shown = (int)n;                                        /* also when it is broken: the film goes on */
    return bad;
}

/* --------------------------------- the sound --------------------------------- */
static const int16_t STEP[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
    143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499,
    2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
static const int8_t GO[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
int clip_adpcm_step(int32_t *v, int *step, int code)
{
    int st = STEP[*step], d = (st >> 3) + (code & 4 ? st : 0) + (code & 2 ? st >> 1 : 0) + (code & 1 ? st >> 2 : 0);
    int32_t to = code & 8 ? *v - d : *v + d;
    *v = to < -32768 ? -32768 : to > 32767 ? 32767 : to;
    int s = *step + GO[code & 7]; *step = s < 0 ? 0 : s > 88 ? 88 : s;
    return *v;
}
int clip_adpcm_code(int32_t v, int step, int32_t want)
{
    int best = 0; int32_t least = INT32_MAX;
    for (int c = 0; c < 16; c++) { int32_t t = v; int s = step; clip_adpcm_step(&t, &s, c); t = t > want ? t - want : want - t; if (t < least) { least = t; best = c; } }
    return best;
}
void clip_sound(struct clip_snd *s, const struct clip_file *f, uint32_t at, int16_t *lr, int n)
{
    int ch = f->ch; uint32_t bytes = (uint32_t)ch * (4 + CLIP_BLOCK / 2), end = at + (uint32_t)n, i = at;
    if (ch < 1 || at >= f->frames || n <= 0) { if (n > 0) memset(lr, 0, (size_t)n * 4); return; }
    if (at != s->next || !(at % CLIP_BLOCK)) i = at - at % CLIP_BLOCK;           /* another place: from the start of its block, at most 255 frames for nothing */
    for (; i < end; i++) {
        if (i >= f->frames) { lr[2 * (i - at)] = lr[2 * (i - at) + 1] = 0; continue; }
        const uint8_t *b = f->sound + i / CLIP_BLOCK * bytes; uint32_t k = i % CLIP_BLOCK;
        if (!k) for (int c = 0; c < ch; c++) { s->v[c] = (int16_t)clip_u16(b + 4 * c); s->step[c] = b[4 * c + 2] > 88 ? 88 : b[4 * c + 2]; }
        b += 4 * ch;
        int32_t l, r;
        if (ch == 2) { l = clip_adpcm_step(&s->v[0], &s->step[0], b[k] & 15); r = clip_adpcm_step(&s->v[1], &s->step[1], b[k] >> 4); }
        else l = r = clip_adpcm_step(&s->v[0], &s->step[0], b[k / 2] >> (k & 1 ? 4 : 0) & 15);
        if (i >= at) { lr[2 * (i - at)] = (int16_t)l; lr[2 * (i - at) + 1] = (int16_t)r; }
    }
    s->next = end;
}
