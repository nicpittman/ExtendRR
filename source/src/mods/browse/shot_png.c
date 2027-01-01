/* shot_png.c -- ExtendRR: a PNG file out of the screen's pixels, without a library.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A screen is mostly the same colour again, or the same as the line above. So only these two are looked for (deflate, the codes that are
 * always the same, RFC 1951 3.2.6), which needs two lines of memory and makes about 1.1 MB into 50 to 200 KB: less for the stick, where
 * the songs may be too. A picture of pure noise gets 6 % larger than its pixels, never more.
 */
#include "shot.h"
#include <errno.h>
#include <string.h>
#include <unistd.h>

enum { LINE = 1 + 3 * SHOT_W, PIECE = 8192, LONGEST = 258 };       /* a line: how it is filtered (0, not at all), then R G B */
static struct {
    uint8_t b[8 + PIECE + 4]; int n;     /* one IDAT: length and name, data, its check */
    uint32_t bits; int nbits;
    uint32_t a, s;                       /* Adler-32 */
    int (*put)(void *, const void *, size_t); void *to; int said;
} Z;
static uint32_t g_crc[256];

static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t crc(const uint8_t *p, int n)
{
    uint32_t c = 0xffffffffu;
    if (!g_crc[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ v >> 1 : v >> 1; g_crc[i] = v; }
    while (n--) c = g_crc[(c ^ *p++) & 255] ^ c >> 8;
    return ~c;
}
static void chunk(uint8_t *b, const char *name, int n)              /* b: room for 8 bytes, n bytes of data, room for 4 */
{
    be32(b, (uint32_t)n); memcpy(b + 4, name, 4); be32(b + 8 + n, crc(b + 4, 4 + n));
    if (!Z.said) Z.said = Z.put(Z.to, b, (size_t)n + 12);
}
static void byte(unsigned v)
{
    Z.b[8 + Z.n++] = (uint8_t)v;
    if (Z.n == PIECE) { chunk(Z.b, "IDAT", Z.n); Z.n = 0; }
}
static void bits(uint32_t v, int n)      /* the lowest first */
{
    Z.bits |= v << Z.nbits; Z.nbits += n;
    while (Z.nbits >= 8) { byte(Z.bits & 255); Z.bits >>= 8; Z.nbits -= 8; }
}
static void code(uint32_t v, int n)      /* a code: the highest first */
{
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i);
    bits(r, n);
}
static void literal(unsigned v) { if (v < 144) code(0x30 + v, 8); else code(0x190 + v - 144, 9); }
static void again(int len, int up)       /* len bytes as those above (one line back), or as the pixel before (3 back) */
{
    static const uint8_t FROM[29] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 255 };      /* less 3 */
    static const uint8_t MORE[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    int k = 28;
    while (FROM[k] > len - 3) k--;
    if (k < 23) code((uint32_t)k + 1, 7); else code(0xc0 + (uint32_t)k - 23, 8);
    bits((uint32_t)(len - 3 - FROM[k]), MORE[k]);
    if (up) { code(22, 5); bits(LINE - 2049, 10); } else code(2, 5);
}
static int same(const uint8_t *a, const uint8_t *b, int most) { int n = 0; while (n < most && a[n] == b[n]) n++; return n; }
static void line(const uint8_t *c, const uint8_t *above)
{
    for (int i = 0; i < LINE; i++) { Z.a += c[i]; Z.s += Z.a; }
    Z.a %= 65521; Z.s %= 65521;          /* 2401 bytes stay far below 32 bits */
    for (int i = 0; i < LINE;) {
        const int most = LINE - i < LONGEST ? LINE - i : LONGEST;
        const int up = above ? same(c + i, above + i, most) : 0, left = i >= 3 && up < most ? same(c + i, c + i - 3, most) : 0;
        if (up < 3 && left < 3) { literal(c[i++]); continue; }
        again(up >= left ? up : left, up >= left); i += up >= left ? up : left;
    }
}
static int pixels(int from, uint8_t *o)  /* the next line of the screen */
{
    static uint16_t px[SHOT_W];
    for (size_t n = 0; n < sizeof px;) { ssize_t k = read(from, (char *)px + n, sizeof px - n); if (k > 0) n += (size_t)k; else if (!k || errno != EINTR) return -1; }
    *o++ = 0;
    for (int x = 0; x < SHOT_W; x++) {
        const unsigned r = px[x] >> 11, g = px[x] >> 5 & 63, b = px[x] & 31;
        *o++ = (uint8_t)(r << 3 | r >> 2); *o++ = (uint8_t)(g << 2 | g >> 4); *o++ = (uint8_t)(b << 3 | b >> 2);
    }
    return 0;
}
int shot_png(int from, int (*put)(void *to, const void *b, size_t n), void *to)
{
    static uint8_t l[2][LINE], h[8 + 13 + 4] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 2 /* 8 bits each, RGB */ };
    memset(&Z, 0, sizeof Z); Z.a = 1; Z.put = put; Z.to = to;
    if ((Z.said = put(to, "\x89PNG\r\n\x1a\n", 8))) return Z.said;
    be32(h + 8, SHOT_W); be32(h + 12, SHOT_H); chunk(h, "IHDR", 13);
    byte(0x78); byte(0x01); bits(1 | 1 << 1, 3);                    /* one block, the last, with the fixed codes */
    for (int y = 0; y < SHOT_H && !Z.said; y++) {
        if (pixels(from, l[y & 1])) return -1;
        line(l[y & 1], y ? l[~y & 1] : NULL);
    }
    code(0, 7); if (Z.nbits) bits(0, 8 - Z.nbits);
    const uint32_t ad = Z.s << 16 | Z.a; for (int i = 24; i >= 0; i -= 8) byte(ad >> i & 255);
    if (Z.n) chunk(Z.b, "IDAT", Z.n);
    chunk(h, "IEND", 0);
    return Z.said;
}
