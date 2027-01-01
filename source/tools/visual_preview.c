/* visual_preview.c -- pictures of the visualiser (src/mods/visual) with made-up tracks, as PNG files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For judging the look on a computer. Needs a C compiler and nothing else. From source/:
 *   cc -O2 -Ithird_party/xz/upstream -o /tmp/visual_preview tools/visual_preview.c src/mods/visual/visual_*.c
 *   (on a Mac with -Wl,-U,_xrr_keep_sign too: Song rescue is not in it)
 *   /tmp/visual_preview <folder>                  every still, and contact.png with all of them
 *   /tmp/visual_preview <folder> <name>           only the stills whose name starts with that
 *   /tmp/visual_preview <folder> film <scene> <from s> <pictures> <ms apart> [mix]     a run, as one sheet
 * Every still is the last of 6 s of pictures at 25 a second: the feedback scenes need the run-up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "visual_demo.h"

/* ---------------------------------- PNG ----------------------------------- */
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

/* --------------------------------- stills ---------------------------------- */
static struct demo g_t[2];
static struct vis_canvas g_c;
static struct vis_state g_s;

/* the state "s" seconds into track 1 (at0) and track 2 (at1); < 0 = that deck is stopped */
static void state(double at0, double at1, int scene, uint32_t now)
{
    memset(&g_s, 0, sizeof g_s);
    dm_deck(&g_s.deck[0], &g_t[0], at0 * DEMO_HZ, at0 >= 0, 1, 1); dm_deck(&g_s.deck[1], &g_t[1], at1 * DEMO_HZ, at1 >= 0, 2, 1);
    g_s.now_ms = now; g_s.scene = (uint8_t)scene; g_s.seed = 5;
}
#define BAR (240.0 / 124)
static const struct { const char *name; int scene; double a, b; } STILL[] = {      /* a, b: place in track 1 and 2, bars; -99 = stopped */
    { "tunnel_groove", VIS_TUNNEL, 20.05, -99 }, { "tunnel_drop", VIS_TUNNEL, 46.03, -99 }, { "tunnel_mix", VIS_TUNNEL, 54.3, 22.3 },
    { "terrain_groove", VIS_TERRAIN, 20.3, -99 }, { "terrain_before_drop", VIS_TERRAIN, 42.4, -99 }, { "terrain_drop", VIS_TERRAIN, 46.3, -99 }, { "terrain_mix", VIS_TERRAIN, 54.3, 22.3 },
    { "swarm_groove", VIS_SWARM, 12.1, -99 }, { "swarm_build", VIS_SWARM, 43.2, -99 }, { "swarm_drop", VIS_SWARM, 44.25, -99 }, { "swarm_mix", VIS_SWARM, 54.3, 22.3 },
    { "ring_groove", VIS_RING, 20.6, -99 }, { "ring_drop", VIS_RING, 46.6, -99 }, { "ring_mix", VIS_RING, 54.6, 22.6 },
    { "aurora_groove", VIS_AURORA, 20.3, -99 }, { "aurora_mix", VIS_AURORA, 54.3, 22.3 },
    { "lasers_groove", VIS_LASERS, 20.05, -99 }, { "lasers_break", VIS_LASERS, 30.2, -99 }, { "lasers_drop", VIS_LASERS, 44.3, -99 }, { "lasers_mix", VIS_LASERS, 54.3, 22.3 }, { "lasers_deck2", VIS_LASERS, -99, 36.2 },
    #define FIVE(name, scene) { name "_groove", scene, 20.05, -99 }, { name "_break", scene, 30.2, -99 }, { name "_drop", scene, 44.3, -99 }, { name "_mix", scene, 54.3, 22.3 }, { name "_deck2", scene, -99, 36.2 }
    FIVE("pulsar", VIS_PULSAR), FIVE("wormhole", VIS_WORMHOLE), FIVE("vortex", VIS_VORTEX), FIVE("prism", VIS_PRISM), FIVE("nebula", VIS_NEBULA),
    FIVE("ripple", VIS_RIPPLE), FIVE("hyper", VIS_HYPER), FIVE("hive", VIS_HIVE), FIVE("julia", VIS_JULIA), FIVE("crystal", VIS_CRYSTAL),
    { "kaleido_groove", VIS_KALEIDO, 20.05, -99 }, { "kaleido_break", VIS_KALEIDO, 30.2, -99 }, { "kaleido_drop", VIS_KALEIDO, 44.3, -99 }, { "kaleido_mix", VIS_KALEIDO, 54.3, 22.3 }, { "kaleido_deck2", VIS_KALEIDO, -99, 36.2 },
    { "lizard_groove", VIS_LIZARD, 20.02, -99 }, { "lizard_up", VIS_LIZARD, 20.2, -99 }, { "lizard_break", VIS_LIZARD, 30.2, -99 }, { "lizard_build", VIS_LIZARD, 43.2, -99 }, { "lizard_drop", VIS_LIZARD, 44.3, -99 }, { "lizard_after", VIS_LIZARD, 48.03, -99 }, { "lizard_mix", VIS_LIZARD, 54.02, 22.02 }, { "lizard_deck2", VIS_LIZARD, -99, 36.02 }, { "lizard_place4", VIS_LIZARD, 58.03, -99 }, { "lizard_night", VIS_LIZARD, 36.02, -99 },
    { "idle", VIS_AUTO, -99, -99 },
};
#define NSTILL ((int)(sizeof STILL / sizeof *STILL))

static void run_up(double a, double b, int scene, double secs)
{
    vis_reset(&g_c);
    for (int i = (int)(secs * 25); i >= 0; i--) { state(a < 0 ? -1 : a - i * 0.04, b < 0 ? -1 : b - i * 0.04, scene, 100000u - (uint32_t)i * 40u); vis_draw(&g_s, &g_c); }
}

#define COLS 3
static uint16_t *g_sheet; static int g_n, g_rows;
static void to_sheet(int cols)                                /* half size: 2 x 2 pixels to one */
{
    int ox = g_n % cols * (VIS_W / 2 + 4), oy = g_n / cols * (VIS_H / 2 + 4), w = cols * (VIS_W / 2 + 4); g_n++;
    for (int y = 0; y < VIS_H / 2; y++)
        for (int x = 0; x < VIS_W / 2; x++) {
            uint32_t r = 0, g = 0, b = 0;
            for (int k = 0; k < 4; k++) { uint16_t c = g_c.px[(y * 2 + (k >> 1)) * VIS_W + x * 2 + (k & 1)]; r += c >> 11; g += c >> 5 & 63; b += c & 31; }
            g_sheet[(oy + y) * w + ox + x] = (uint16_t)((r >> 2) << 11 | (g >> 2) << 5 | b >> 2);
        }
}
static int sheet(const char *path, int cols) { int rc = png(path, g_sheet, cols * (VIS_W / 2 + 4), g_rows * (VIS_H / 2 + 4)); printf("%s\n", path); free(g_sheet); return rc; }
static void sheet_for(int n, int cols) { g_n = 0; g_rows = (n + cols - 1) / cols; g_sheet = calloc((size_t)(g_rows * (VIS_H / 2 + 4)) * (size_t)(cols * (VIS_W / 2 + 4)), 2); if (!g_sheet) exit(1); }

int main(int argc, char **argv)
{
    char path[1024]; int rc = 0, n = 0;
    if (argc < 2) { fprintf(stderr, "usage: %s <folder> [name | film <scene 1-8> <from s> <pictures> <ms apart> [mix]]\n", argv[0]); return 2; }
    dm_both(g_t);
    if (argc >= 7 && !strcmp(argv[2], "film")) {
        int scene = atoi(argv[3]), count = atoi(argv[5]), step = atoi(argv[6]), mix = argc > 7; double from = atof(argv[4]);
        sheet_for(count, 4);
        run_up(from, mix ? from - 32 * BAR : -1, scene, 6);
        for (int i = 1, ms = 0; i <= count; ms += 40) {
            state(from + ms / 1000.0, mix ? from - 32 * BAR + ms / 1000.0 : -1, scene, 100000u + (uint32_t)ms); vis_draw(&g_s, &g_c);
            if (ms >= i * step) { to_sheet(4); i++; }
        }
        snprintf(path, sizeof path, "%s/film_%s.png", argv[1], vis_scene_name(scene));
        return sheet(path, 4);
    }
    for (int i = 0; i < NSTILL; i++) n += argc < 3 || !strncmp(argv[2], STILL[i].name, strlen(argv[2]));
    if (!n) { fprintf(stderr, "no still named %s\n", argv[2]); return 2; }
    sheet_for(n, COLS);
    for (int i = 0; i < NSTILL; i++) {
        if (argc > 2 && strncmp(argv[2], STILL[i].name, strlen(argv[2]))) continue;
        run_up(STILL[i].a * BAR, STILL[i].b * BAR, STILL[i].scene, 6);
        snprintf(path, sizeof path, "%s/%s.png", argv[1], STILL[i].name);
        rc |= png(path, g_c.px, VIS_W, VIS_H); to_sheet(COLS);
        printf("%-52s light %4.1f %%, gain %u\n", path, g_c.light_q16 / 655.36, g_c.gain_q8);
    }
    snprintf(path, sizeof path, "%s/contact%s%s.png", argv[1], argc > 2 ? "_" : "", argc > 2 ? argv[2] : "");
    return rc | sheet(path, COLS);
}
