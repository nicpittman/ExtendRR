/* splash_cost.c -- the start animation's cost: a part of one of its films as splash.c runs it, and nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   splash_cost <from> <next> <kind> <a> <b> [pictures a second, 30]
 *                                                 from, next: 800 x 480 pixels of 16 bits, what the screen showed and what comes; kind: of
 *                                                 splash_draw.h, SPD_KINDS = the small card; the pictures from a to b, ms. b = -1: only what comes before the first one
 * How many pictures there were and how many KB each of them sends to the plane goes to stderr. tools/splash_cost.sh counts the instructions. Nothing here is part of the library.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/splash/splash.h"
#include "../src/mods/splash/splash_draw.h"

static spd g_s;
static uint16_t g_next[SPD_W * SPD_H], g_strip[SPD_W * SPD_STRIP], g_plane[SPD_W * SPD_H], g_card[CARD_W * CARD_H];
static long g_bytes, g_pictures;

static int file(const char *path, uint16_t *px)
{
    FILE *f = fopen(path, "rb");
    if (!f || fread(px, 2, SPD_W * SPD_H, f) != SPD_W * SPD_H) { perror(path); return 1; }
    return fclose(f) != 0;
}
static void marked(uint16_t *to, const uint16_t *of, const uint32_t *m)      /* as in platform/display.c */
{
    for (int w = 0; w < SPD_MARKS; w++, to += 128, of += 128) {
        uint32_t b = m[w];
        if (b == ~0u) { memcpy(to, of, 256); g_bytes += 256; continue; }
        while (b) {
            const int i = __builtin_ctz(b), at = i * 4;
            if ((b >> i & 3) == 3) { *(sp_eight *)(void *)(to + at) = *(const sp_eight *)(const void *)(of + at); b &= ~(3u << i); g_bytes += 16; }
            else { *(sp_four *)(void *)(to + at) = *(const sp_four *)(const void *)(of + at); b &= b - 1; g_bytes += 8; }
        }
    }
}
static int beat(int t) { t %= 428; const int up = t < 40 ? t * 255 / 40 : 255 * (428 - t) / 388; return up * up / 255; }      /* 140 a minute */
int main(int argc, char **argv)
{
    if (argc < 6) { fprintf(stderr, "see the head of splash_cost.c\n"); return 2; }
    const int kind = atoi(argv[3]), a = atoi(argv[4]), b = atoi(argv[5]), fps = argc > 6 ? atoi(argv[6]) : 30; int y, h;
    if (kind == SPD_KINDS) { if (b >= a) splash_card(g_card, 0, 3000, 40, 0); fprintf(stderr, "1 %d\n", CARD_W * CARD_H * 2 / 1000); return g_card[99] == 0x1234; }      /* once, then it stands */
    if (file(argv[1], g_s.from) || file(argv[2], g_next)) return 1;
    spd_begin(&g_s, kind);
    for (int i = 0; b >= 0; i++) {
        int t = i * 1000 / fps; const int end = spd_end_at(kind);
        if (t > end) t = end;
        if (t < a) continue;
        if (t > b) break;
        spd_frame(&g_s, t, beat(t), beat(t / SPD_LIGHT * SPD_LIGHT), t >= spd_open_at(kind) ? g_next : NULL, &y, &h); g_pictures++;
        for (int j = y; j < y + h; j += SPD_STRIP) {
            const int k = y + h - j < SPD_STRIP ? y + h - j : SPD_STRIP; uint32_t m[SPD_STRIP][SPD_MARKS] = { { 0 } };
            spd_rows(&g_s, j, k, g_strip, m);
            for (int r = 0; r < k; r++) marked(g_plane + (j + r) * SPD_W, g_strip + r * SPD_W, m[r]);
        }
        if (t == end) break;
    }
    fprintf(stderr, "%ld %ld\n", g_pictures, g_pictures ? g_bytes / g_pictures / 1000 : 0);
    return g_plane[1234] == 0x1234 && g_plane[77] == 0x4321;       /* it is used */
}
