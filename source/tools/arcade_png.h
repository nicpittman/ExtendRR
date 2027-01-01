/* arcade_png.h -- a picture as a PNG file, not compressed. Shared by the preview and the tests of RR Arcade; the writer of tools/visual_preview.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef ARCADE_PNG_H
#define ARCADE_PNG_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t g_crc;
static void put(FILE *f, const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) { g_crc ^= b[i]; for (int k = 0; k < 8; k++) g_crc = g_crc >> 1 ^ (0xedb88320u & (0u - (g_crc & 1))); }
    fwrite(p, 1, n, f);
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void chunk(FILE *f, const char *type, const uint8_t *d, uint32_t n)
{
    uint8_t b[4];
    be32(b, n); fwrite(b, 1, 4, f);
    g_crc = 0xffffffffu; put(f, type, 4); put(f, d, n);
    be32(b, ~g_crc); fwrite(b, 1, 4, f);
}
static int png(const char *path, const uint16_t *px, int w, int h)          /* RGB, stored (not compressed) */
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    size_t row = (size_t)w * 3 + 1, raw = row * (size_t)h, o = 2;
    uint8_t *z = malloc(raw + raw / 60000 * 5 + 64), *r = malloc(raw), hd[13] = { 0 };
    if (!z || !r) { fclose(f); free(z); free(r); return 1; }
    for (int y = 0; y < h; y++) {
        uint8_t *q = r + (size_t)y * row; *q++ = 0;
        for (int x = 0; x < w; x++) {
            uint16_t c = px[y * w + x];
            *q++ = (uint8_t)((c >> 11) * 255 / 31); *q++ = (uint8_t)((c >> 5 & 63) * 255 / 63); *q++ = (uint8_t)((c & 31) * 255 / 31);
        }
    }
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
    z[0] = 0x78; z[1] = 1;
    for (size_t i = 0; i < raw;) {
        size_t n = raw - i > 60000 ? 60000 : raw - i;
        z[o++] = i + n == raw; z[o++] = (uint8_t)n; z[o++] = (uint8_t)(n >> 8); z[o++] = (uint8_t)~n; z[o++] = (uint8_t)(~n >> 8);
        memcpy(z + o, r + i, n); o += n; i += n;
    }
    be32(z + o, b << 16 | a); o += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(hd, (uint32_t)w); be32(hd + 4, (uint32_t)h); hd[8] = 8; hd[9] = 2;
    chunk(f, "IHDR", hd, 13); chunk(f, "IDAT", z, (uint32_t)o); chunk(f, "IEND", hd, 0);
    free(z); free(r);
    return fclose(f) != 0;
}
#endif
