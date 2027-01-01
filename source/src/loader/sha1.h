/* sha1.h -- the SHA-1 of a file, for rbp_inject: is this really the player it was made for? Written after FIPS 180-4.
 * Part of RRFX. Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#ifndef RBP_INJECT_SHA1_H
#define RBP_INJECT_SHA1_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t sha1_rol(uint32_t v, int n) { return v << n | v >> (32 - n); }
static void sha1_block(uint32_t h[5], const unsigned char *p)
{
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = sha1_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999u : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1u : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdcu : (b ^ c ^ d) + 0xca62c1d6u;
        uint32_t t = sha1_rol(a, 5) + f + e + w[i];
        e = d; d = c; c = sha1_rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

/* 1 = the file is there, was read to its end, and its SHA-1 is want (40 small hex digits). Anything else: 0. */
static int sha1_is(const char *path, const char *want)
{
    static unsigned char buf[65536];           /* a multiple of 64 */
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u };
    uint64_t all = 0;
    unsigned char end[128];
    char is[41];
    size_t n, left = 0, i;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        all += n;
        for (i = 0; i + 64 <= n; i += 64) sha1_block(h, buf + i);
        left = n - i;
        if (left) { memcpy(end, buf + i, left); break; }      /* fread gives less only at the end */
    }
    int bad = ferror(f) || (left && fgetc(f) != EOF);
    fclose(f);
    if (bad) return 0;
    memset(end + left, 0, sizeof end - left);
    end[left] = 0x80;
    size_t len = left < 56 ? 64 : 128;
    for (i = 0; i < 8; i++) end[len - 1 - i] = (unsigned char)(all * 8 >> (8 * i));
    for (i = 0; i < len; i += 64) sha1_block(h, end + i);
    for (i = 0; i < 5; i++) snprintf(is + i * 8, 9, "%08x", (unsigned)h[i]);
    return !strcmp(is, want);
}
#endif
