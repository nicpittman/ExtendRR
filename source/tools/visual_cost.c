/* visual_cost.c -- the visualiser's cost: one scene, a number of pictures, nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   visual_cost save <folder> <scene ...>     (any computer) made-up tracks and a warm canvas for each of these scenes
 *   visual_cost run <folder> <scene> <n>      (built for ARM) n more pictures; scene: the numbers of visual_draw.h, + 100 = two
 *                                             decks, + 200 = one deck, in the middle of the change from TUNNEL (or TERRAIN) to it
 *   visual_cost name <scene>                  what that is
 *   visual_cost time <folder> <scene> <n>     the same, and says the milliseconds per picture
 *   visual_cost load <folder> 0 <n>           the look at a whole new track, n times
 *   visual_cost columns <folder> 0 <n>        for comparison: n x 1072 columns of the 3-band waveform (wave.c)
 * COST_BAR=<bar>: from there in the first song, not from its drop at bar 44; for save and run alike. COST_STRIP=1: with both tracks along the bottom. COST_FX=<VIS_FX_ bits>: with those pads held.
 * tools/visual_cost.sh counts the instructions of "run". Nothing here is part of the library.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "visual_demo.h"
#include "../src/mods/visual/visual_int.h"
#include "ui/layered_wave.h"

static struct demo g_t[2];
static struct vis_canvas g_c;
static struct vis_state g_s;
static uint16_t g_lane[536 * 268];

static void state(int scene, int mix, int i)                   /* from the drop at bar 44 on */
{
    double at = ((getenv("COST_BAR") ? atof(getenv("COST_BAR")) : 44.0) * 240 / 124 + 1 + i * 0.045) * DEMO_HZ, other = at - 32.0 * 240 / 124 * DEMO_HZ;
    memset(&g_s, 0, sizeof g_s);
    dm_deck(&g_s.deck[0], &g_t[0], at, scene != VIS_IDLE, 1, 1); dm_deck(&g_s.deck[1], &g_t[1], other, mix, 2, 1);
    g_s.now_ms = 1000u + (uint32_t)i * 45u; g_s.scene = (uint8_t)(scene == VIS_IDLE ? 0 : scene); g_s.seed = 5;
}
static int file(const char *dir, const char *name, void *p, size_t n, int save)
{
    char path[1024]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, save ? "wb" : "rb");
    if (!f || (save ? fwrite(p, 1, n, f) : fread(p, 1, n, f)) != n) { perror(path); return 1; }
    return fclose(f) != 0;
}
static int tracks(const char *dir, int save)
{
    int rc = 0; char name[16];
    for (int i = 0; i < 2; i++) {
        snprintf(name, sizeof name, "track%d", i); rc |= file(dir, name, g_t[i].bands, sizeof g_t[i] - offsetof(struct demo, bands) - 3 * sizeof(char *), save);
        g_t[i].title = "Night Ferry"; g_t[i].artist = "Salt Harbour"; g_t[i].key = "8A";
    }
    return rc;
}
int main(int argc, char **argv)
{
    char name[16];
    if (argc == 3 && !strcmp(argv[1], "name")) { int s = atoi(argv[2]); printf("%s%s%s\n", s >= 200 ? "change to " : "", vis_scene_name(s % 100), s >= 100 && s < 200 ? ", two decks" : ""); return 0; }
    if (argc > 3 && !strcmp(argv[1], "save")) {
        dm_both(g_t);
        int rc = tracks(argv[2], 1);
        for (int k = 3; k < argc; k++) {
            int s = atoi(argv[k]) % 100, more = atoi(argv[k]) / 100; vis_reset(&g_c);
            for (int i = 0; i <= 100; i++) { state(more == 2 && i < 94 ? s == VIS_TUNNEL ? VIS_TERRAIN : VIS_TUNNEL : s, more == 1, i); vis_draw(&g_s, &g_c); }
            snprintf(name, sizeof name, "canvas%d", s + more * 100); rc |= file(argv[2], name, &g_c, sizeof g_c, 1);
        }
        return rc;
    }
    if (argc < 5) { fprintf(stderr, "see the head of visual_cost.c\n"); return 2; }
    int asked = atoi(argv[3]), scene = asked % 100, more = asked / 100, mix = more == 1, n = atoi(argv[4]); struct timespec a, b;
    uint8_t strip = getenv("COST_STRIP") != NULL, fx = getenv("COST_FX") ? (uint8_t)atoi(getenv("COST_FX")) : 0;
    if (tracks(argv[2], 0)) return 1;
    snprintf(name, sizeof name, "canvas%d", scene ? asked : 1);
    if (file(argv[2], name, &g_c, sizeof g_c, 0)) return 1;
    clock_gettime(CLOCK_MONOTONIC, &a);
    if (!strcmp(argv[1], "columns")) {
        struct xz_layered_data d = { g_t[0].bands, g_t[0].nbands, 330, 0, { 0, 0, 0 } };
        for (int i = 0; i < n; i++)
            for (unsigned c = 0; c < 1072; c++) { struct xz_layered_col col; xz_layered_column(g_lane, 536, 536, 268, c % 536, c < 536 ? 65 : 201, 52, &d, 12000 + c % 536 + (unsigned)i, 12001 + c % 536 + (unsigned)i, 0, 0, &col); }
    } else if (!strcmp(argv[1], "load")) {
        for (int i = 0; i < n; i++) { state(VIS_RING, 0, 101); g_s.deck[0].load_gen = 100 + (uint32_t)i; vis_music(&g_s, vis_p(&g_c)); }
    } else for (int i = 0; i < n; i++) { state(scene, mix, 101 + i); g_s.strip = strip; g_s.fx = fx; vis_draw(&g_s, &g_c); }
    clock_gettime(CLOCK_MONOTONIC, &b);
    if (!strcmp(argv[1], "time") || !strcmp(argv[1], "columns")) printf("%.3f\n", ((double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6) / (n ? n : 1));
    return g_c.px[1234] == 0x1234 && g_lane[77] == 0x4321;      /* the results are used */
}
