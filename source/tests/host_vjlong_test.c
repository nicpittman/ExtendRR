/* host_vjlong_test.c -- ExtendRR: host test of VJ View (src/mods/visual) with the sizes of a real evening: two songs of seven
 * minutes (63,000 waveform entries, over 860 beats), every picture after the other without leaving, then AUTO over a whole song
 * with loads, jumps and tempo changes. The songs are made up (tools/visual_demo.h), repeated until they are long enough.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include <stdio.h>
#include "../tools/visual_demo.h"
#include "visual_flash.h"

#define SECS 420
#define BANDS (SECS * 150)
static int g_bad;
#define CHECK(ok, ...) do { int k = !!(ok); g_bad += !k; printf(k ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
static struct demo g_t[2];
static struct vis_canvas g_c;
static struct flashes g_f;
static struct { uint8_t *bands; struct vis_beat *beats; uint32_t nbeats; } g_long[2];

static void make_long(int d)
{
    const struct demo *t = &g_t[d]; double one = 80 * 240.0 / (t->bpm_x100 / 100.0), beat = 60000.0 / (t->bpm_x100 / 100.0); uint32_t n = 0;      /* 80 bars: the made-up song once */
    g_long[d].bands = malloc(BANDS * 3); g_long[d].beats = malloc((size_t)(SECS * 1000 / beat) * sizeof(struct vis_beat)); if (!g_long[d].bands || !g_long[d].beats) exit(2);
    for (int i = 0; i < BANDS; i++) { double s = i / 150.0; s -= (int)(s / one) * one; uint32_t e = (uint32_t)(s * 150); if (e >= t->nbands) e = t->nbands - 1; memcpy(g_long[d].bands + i * 3, (const uint8_t *)t->bands + e * 3, 3); }
    for (; n < (uint32_t)(SECS * 1000 / beat); n++) { g_long[d].beats[n] = t->beats[n % 4]; g_long[d].beats[n].ms = (uint32_t)(n * beat + 0.5); }
    g_long[d].nbeats = n;
}
static void deck(struct vis_deck *k, int d, double secs, int plays, uint32_t gen, float tempo)
{
    dm_deck(k, &g_t[d], secs * DEMO_HZ, plays, gen, tempo);
    k->bands = g_long[d].bands; k->band_count = BANDS; k->beats = g_long[d].beats; k->nbeats = g_long[d].nbeats;
    k->have |= VIS_LEVEL | VIS_EQ | VIS_LEFT; k->level = 256; k->low = k->mid = k->high = 128; k->left_ms = secs < SECS ? (uint32_t)((SECS - secs) * 1000) : 0;
}
static uint32_t sum_of(void) { uint32_t h = 2166136261u; for (int i = 0; i < VIS_W * VIS_H; i += 7) h = (h ^ g_c.px[i]) * 16777619u; return h; }

int main(void)
{
    static struct vis_state s; uint32_t now = 5000, was = 0, seen = 0; int same = 0, dark = 0, longest = 0, where = 0, n = 0, still = 0;
    dm_both(g_t); make_long(0); make_long(1);
    CHECK(g_long[0].nbeats > 860, "S1 two songs of %d s: %d waveform entries and %u beats each", SECS, BANDS, g_long[0].nbeats);
    vis_reset(&g_c); fl_start(&g_f);
    for (double all = 0; all < SECS + 25; all += 0.05, now += 50, n++) {                    /* over the end of the song too; then PARTY, in the middle of it: so the others keep their moments */
        const int last = all >= SECS + 4; const double at = last ? all - SECS + 116 : all;
        memset(&s, 0, sizeof s); s.now_ms = now; s.seed = 9; s.strip = 1; s.scene = (uint8_t)(1 + (int)(at * (VIS_PARTY - 1) / SECS)); if (s.scene >= VIS_PARTY) s.scene = VIS_PARTY - 1;
        if (last) s.scene = VIS_PARTY;
        deck(&s.deck[0], 0, at, at < SECS, 1, 1); deck(&s.deck[1], 1, at > 200 ? at - 200 : 0, at > 200, 2, 1);
        vis_draw(&s, &g_c); seen |= 1u << g_c.scene; fl_picture(&g_f, g_c.px, (float)n * 0.05f);
        uint32_t h = sum_of(); same = h == was ? same + 1 : 0; if (same > still) still = same; was = h;
        dark = g_c.light_q16 < 65536 / 1000 ? dark + 1 : 0; if (dark > longest) { longest = dark; where = s.scene; }
    }
    CHECK((seen & ((1u << VIS_SCENES) - 2)) == (1u << VIS_SCENES) - 2, "S2 %d pictures a second for the whole song, all %d scenes after each other without leaving (0x%x)", 20, VIS_SCENES - 1, seen);
    CHECK(still < 3, "S3 it never stands still (at most %d the same)", still);
    CHECK(longest < 60, "S4 never darker than 0.1 %% for longer than 3 s (%.1f s, %s)", longest * 0.05, vis_scene_name(where));
    CHECK(g_f.most <= 3 && g_f.most_red <= 3 && g_f.most_area < 0.25f, "S5 flashes in a second: %d, in red %d; %.1f %% of the screen in blocks that flash more often", g_f.most, g_f.most_red, g_f.most_area * 100);
    /* Each picture in the drops of both songs: turned to in the middle of one, and begun shortly before. Found on 26 December 2026: TUNNEL had 63 % (its ring pulsed with the kick and the zoom threw it over the screen) */
    float worst = 0; int which = 0;
    for (int sc = 1; sc < VIS_SCENES; sc++) for (int way = 0; way < 2; way++) for (int d = 0; d < 2; d++) for (double in = 80.5; in < 90; in += 3.4) {
        vis_reset(&g_c); fl_start(&g_f); n = 0;
        for (double at = in - 4; at < in + 3; at += 0.05, now += 50, n++) { memset(&s, 0, sizeof s); s.now_ms = now; s.seed = 9; s.strip = 1; s.scene = (uint8_t)(way || at >= in ? sc : VIS_KALEIDO); deck(&s.deck[0], d, at, 1, 1, 1); vis_draw(&s, &g_c); fl_picture(&g_f, g_c.px, (float)n * 0.05f); }
        if (g_f.most_area > worst) { worst = g_f.most_area; which = sc; }
    }
    CHECK(worst < 0.25f, "S9 every picture in a drop: at most %.1f %% of the screen in blocks that flash more often than three times a second (%s; limit 25 %%)", worst * 100, vis_scene_name(which));

    /* AUTO, 10 a second as with stems; every 25 s something happens: a load, a jump, a new tempo, a deck stops, no grid, no waveform */
    double at[2] = { 0, 60 }; float tempo[2] = { 1, 1 }; int plays[2] = { 1, 1 }, bare = 0; uint32_t gen[2] = { 3, 4 }; int changes = 0, last = -1, light = 0; seen = 0; n = 0; srand(7); fl_start(&g_f);
    for (double t = 0; t < SECS; t += 0.1, now += 100, n++) {
        if (n % 250 == 249) { int d = rand() % 2; switch (n / 250 % 7) { case 0: gen[d]++; at[d] = 0; break; case 1: at[d] = rand() % SECS; break; case 2: tempo[d] = 0.84f + (float)(rand() % 33) / 100; break; case 3: plays[d] ^= 1; break; case 4: bare = 1 + rand() % 3; break; case 5: bare = 0; plays[0] = plays[1] = 1; break; default: at[d] = SECS - 5; } }
        memset(&s, 0, sizeof s); s.now_ms = now; s.seed = 9; s.scene = VIS_AUTO; s.strip = 1; s.tight = t > 200 && t < 300;
        for (int d = 0; d < 2; d++) { if (plays[d]) at[d] += 0.1 * tempo[d]; deck(&s.deck[d], d, at[d], plays[d], gen[d], tempo[d]); if (bare & 1) s.deck[d].have &= ~(uint32_t)VIS_GRID; if (bare & 2) s.deck[d].have &= ~(uint32_t)VIS_WAVE; }
        vis_draw(&s, &g_c); seen |= 1u << g_c.scene; changes += g_c.scene != last; last = g_c.scene; fl_picture(&g_f, g_c.px, (float)n * 0.1f); light += g_c.light_q16 >= 65536 / 1000;
    }
    int kinds = 0; for (int i = 1; i < VIS_SCENES; i++) kinds += seen >> i & 1;
    CHECK(kinds >= 6 && changes < 60, "S6 AUTO over a song with loads, jumps, tempo changes, missing data: %d different pictures, %d changes", kinds, changes);
    CHECK(light * 10 > n * 9, "S7 and something is on the screen (%d of %d pictures)", light, n);
    CHECK(g_f.most <= 3 && g_f.most_red <= 3, "S8 flashes in a second: %d, in red %d", g_f.most, g_f.most_red);
    for (int d = 0; d < 2; d++) { free(g_long[d].bands); free(g_long[d].beats); }
    printf(g_bad ? "RESULT %d FAILED\n" : "RESULT ALL_PASS\n", g_bad); return g_bad != 0;
}
