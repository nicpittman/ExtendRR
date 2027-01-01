/* cdjview_sync.h -- ExtendRR: part of cdjview_test.c. Two decks beside each other, and the letters of the hot cues.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two songs of different tempo, matched by their sliders. Which beat is heard when is worked out here from the tempo alone; the lanes get what
 * the player's getters say: BPM and tempo in two decimals, beats in whole milliseconds, a place in samples.
 *  1. in time, the lines of both are on the same columns: 60 to 174 BPM, -16 to +16 %, every step of the knob, every layout with two decks
 *  2. the same while the tempo moves, and nothing gets nearer or further apart then
 *  3. out of time they are apart by just that much: nothing is pulled together
 *  4. a grid that changes its tempo is as true as one that does not
 *  5. painted bit by bit it is the same picture as painted at once
 *  6. a hot cue's letter is there once, at its own line, for as long as that is in the window; close ones do not cover each other
 */
#include <math.h>

static struct cdjv_beat g_two[2][3000]; static double g_own[2], g_from[2]; static uint8_t g_flat[60000 * 3];
static const int WITH_TWO[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_VERTICAL, CDJV_SINGLE, CDJV_DJ };
static void two_song(int d, double bpm, double from)
{
    struct cdjv_deck *k = &g_s.deck[d]; memset(k, 0, sizeof *k); g_own[d] = bpm; g_from[d] = from;
    uint32_t n = 0; for (; n < 3000 && from + n * 60000 / bpm < 389000; n++) { memset(&g_two[d][n], 0, sizeof g_two[d][n]); g_two[d][n].ms = (uint32_t)(from + n * 60000 / bpm + 0.5); g_two[d][n].in_bar = (uint8_t)(n % 4 + 1); }
    k->loaded = k->playing = 1; k->load_gen = ++g_gen; k->have = CDJV_POS | CDJV_BPM | CDJV_BPM_OWN | CDJV_PITCH | CDJV_GRID | CDJV_PLAY | CDJV_WAVE | CDJV_MASTER;
    k->beats = g_two[d]; k->nbeats = n; k->bands = g_flat; k->band_count = 58500; k->band_norm = 300; k->master = !d; k->bpm_own_x100 = (uint32_t)(bpm * 100 + 0.5);
}
static void two_play(int d, double bpm, double beat)            /* .. as it is heard; beat: of its own grid */
{
    struct cdjv_deck *k = &g_s.deck[d]; k->bpm_x100 = (uint32_t)(bpm * 100 + 0.5); k->pitch_x100 = (int32_t)floor((bpm / g_own[d] - 1) * 10000 + 0.5);
    k->pos_smp = (uint32_t)((g_from[d] + beat * 60000 / g_own[d]) * 44.1);
}
static struct lane_geom two_lane(int layout)
{
    struct lane_geom g; int w = cdjv_lane_length(layout); struct cdjv_rect r = { 0, 0, (int16_t)w, 116 }, up = { 0, 0, 300, (int16_t)w };
    if (layout == CDJV_VERTICAL) upright_geometry(&g, &up, g_s.playhead_q8, -1, 36); else lane_geometry(&g, &r, g_s.playhead_q8, 0);
    return g;
}
static int two_lines(int layout, int d, int *at, struct lane_view *v)
{
    struct lane_geom g = two_lane(layout); int n = 0; lane_resolve(&g_s, d, &g, v);
    for (int i = 0; i < g.w; i++) if (v->beat[i]) at[n++] = i;
    return n;
}
static void two_new(int layout) { memset(&g_s, 0, sizeof g_s); g_s.layout = (uint8_t)layout; g_s.playhead_q8 = 84; g_s.have = 15; memset(g_flat, 40, sizeof g_flat); }

static void test_sync(void)
{
    static const double BPM[] = { 60, 70, 90, 128, 174 }, SLIDER[] = { -16, -10, -6, -3, 0, 1.5, 4, 8, 16 };
    static struct lane_view v[2]; static int c[2][CDJV_WIDE_W], was[CDJV_WIDE_W]; int most = 0, off = 0, lines = 0, at, n[2];
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int b = 0; b < 5; b++) for (int p = 0; p < 9; p++) {
        double bpm = BPM[b] * (1 + SLIDER[p] / 100); two_new(WITH_TWO[l]); at = -1;
        two_song(0, BPM[b], 137); two_song(1, floor(BPM[b] * (97 + (p * 7 + b) % 7) + 0.5) / 100, 311);
        for (int f = 0; f < 12; f++) {
            double beat = 96.3 + f * 0.0517 * bpm / 60; for (int d = 0; d < 2; d++) two_play(d, bpm, beat + 64 * d);
            cdjv_zoom_fill(&g_s, z, &at); for (int d = 0; d < 2; d++) n[d] = two_lines(WITH_TWO[l], d, c[d], &v[d]);
            for (int i = 0; i < n[0]; i++) { int near = 999; for (int j = 0; j < n[1]; j++) if (abs(c[0][i] - c[1][j]) < near) near = abs(c[0][i] - c[1][j]); lines++; off += near > 0; if (near > most) most = near; }
        }
    }
    printf("INFO in time: %d lines, %d beside the other deck's, by up to %d columns\n", lines, off, most);
    check(lines > 100000 && !off, "two decks in time: every line on the column of the other deck's, 60 to 174 BPM, -16 to +16 %%, every zoom and layout");

    int moved = 0, pictures = 0; off = 0;
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int b = 0; b < 5; b++) for (int way = -1; way < 2; way += 2) {
        int had = 0; double beat = 96.3; two_new(WITH_TWO[l]); at = -1; two_song(0, BPM[b], 137); two_song(1, floor(BPM[b] * 103.3) / 100, 311);
        for (int f = 0; f < 80; f++) {
            double bpm = BPM[b] * (1 + way * 0.16 * f / 79); beat += 0.05 * bpm / 60; for (int d = 0; d < 2; d++) two_play(d, bpm, beat + 64 * d);
            cdjv_zoom_fill(&g_s, z, &at); for (int d = 0; d < 2; d++) n[d] = two_lines(WITH_TWO[l], d, c[d], &v[d]);
            for (int i = 0; i < n[0]; i++) { int near = 999; for (int j = 0; j < n[1]; j++) if (abs(c[0][i] - c[1][j]) < near) near = abs(c[0][i] - c[1][j]); off += near > 0; }
            int gap = n[0] > 1 ? c[0][1] - c[0][0] : 0, other = 0; for (int i = 2; i < n[0]; i++) other |= c[0][i] - c[0][i - 1] != gap;
            if (had && gap && (other || gap != had)) moved++;
            if (gap) had = gap;
            pictures++;
        }
    }
    printf("INFO the tempo moves: %d pictures, %d with another distance between two lines, %d lines beside the other deck's\n", pictures, moved, off);
    check(!off && !moved, "while the tempo moves by 16 %% they stay on the same columns, and as far apart as they were");

    double worst = 0; int seen = 0;                             /* deck 2 is late: by how many columns is worked out from the distance of deck 1's lines */
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_16; z++) for (int late = -60; late <= 60; late += 7) {
        two_new(WITH_TWO[l]); at = -1; two_song(0, 126, 137); two_song(1, 122.4, 311); two_play(0, 124, 96.3); two_play(1, 124, 160.3 - late * 124 / 60000.0);
        cdjv_zoom_fill(&g_s, z, &at); for (int d = 0; d < 2; d++) n[d] = two_lines(WITH_TWO[l], d, c[d], &v[d]);
        if (n[0] < 2) continue;
        double beat = (double)(c[0][n[0] - 1] - c[0][0]) / (n[0] - 1), by = beat * late * 124 / 60000.0; if (fabs(by) > beat / 2 - 2) continue;
        for (int i = 0; i < n[0]; i++) { int near = 9999; for (int j = 0; j < n[1]; j++) if (fabs(c[1][j] - c[0][i] - by) < fabs(near - by)) near = c[1][j] - c[0][i]; if (c[0][i] + by < 1 || c[0][i] + by > two_lane(WITH_TWO[l]).w - 2) continue; seen++; if (fabs(near - by) > worst) worst = fabs(near - by); }
    }
    printf("INFO out of time by up to 60 ms: %d lines, at most %.2f columns from where they belong\n", seen, worst);
    check(seen > 1000 && worst <= 1.05, "out of time they are apart by as much as it is, to a column: nothing is pulled together");

    /* deck 1's grid goes from 118 to 130 BPM and says each beat's own; deck 2 has one tempo. Both lines at the true time from now */
    worst = 0; seen = 0; two_new(CDJV_STACKED); two_song(0, 124, 200); two_song(1, 124, 311);
    { double ms = 200; for (uint32_t i = 0; i < g_s.deck[0].nbeats; i++) { g_two[0][i].ms = (uint32_t)(ms + 0.5); ms += 60000 / (118 + 12.0 * i / g_s.deck[0].nbeats); } }
    for (int lead = 0; lead < 2; lead++) for (int z = 0; z < ZOOM_16; z++) for (int f = 0; f < 40; f++) {
        int i = 60 + f * 17; double here = 60000.0 / (g_two[0][i + 1].ms - g_two[0][i].ms); at = -1; g_s.deck[0].master = !lead; g_s.deck[1].master = lead;
        two_play(1, 126.48, 160.2 + f); g_s.deck[0].bpm_x100 = (uint32_t)(here * 102 + 0.5); g_s.deck[0].pitch_x100 = 200; g_s.deck[0].pos_smp = (uint32_t)(g_two[0][i].ms * 44.1 + 4000);
        cdjv_zoom_fill(&g_s, z, &at); for (int d = 0; d < 2; d++) n[d] = two_lines(CDJV_STACKED, d, c[d], &v[d]);
        if (n[1] < 2) continue;
        double ms = (double)(c[1][n[1] - 1] - c[1][0]) / (n[1] - 1) / (60000 / 126.48); struct lane_geom g = two_lane(CDJV_STACKED);      /* columns for each ms heard */
        for (int j = 0; j < n[0]; j++) { double least = 99; for (int q = i - 40; q < i + 80; q++) { if (q < 0) continue; double x = g.head + (g_two[0][q].ms - g_s.deck[0].pos_smp / 44.1) / 1.02 * ms; if (fabs(x - c[0][j]) < least) least = fabs(x - c[0][j]); } seen++; if (least > worst) worst = least; }
    }
    printf("INFO a grid from 118 to 130 BPM: %d lines, at most %.2f columns from where they belong\n", seen, worst);
    check(seen > 1000 && worst <= 1.6, "a grid that changes its tempo is as true beside one that does not, whichever leads");

    int bad = -1, frames = 0;
    for (int l = 0; l < 5 && bad < 0; l++) for (int z = 0; z <= ZOOM_SONG && bad < 0; z++) {
        two_new(WITH_TWO[l]); at = -1; two_song(0, 128, 137); two_song(1, 121.5, 311); memset(&g_inc, 0, sizeof g_inc); double beat = 60; (void)was;
        for (int i = 0; i < 60000 * 3; i++) g_flat[i] = (uint8_t)(i * 37 % 100);
        for (int f = 0; f < 60 && bad < 0; f++) {
            double bpm = 125 * (1 + (f < 20 ? 0 : f < 40 ? (f - 20) * 0.004 : 0.08)); beat += f == 50 ? 70.4 : f % 3 * 0.1; for (int d = 0; d < 2; d++) two_play(d, d && f > 30 ? 125 : bpm, beat + 64 * d);
            cdjv_zoom_fill(&g_s, z, &at); cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5); bad = differ_own(g_inc.px, g_full.px); frames++; if (bad >= 0) printf("INFO layout %d, %s, picture %d: x %d y %d\n", WITH_TWO[l], cdjv_zoom_word(z), f, bad % CDJV_W, bad / CDJV_W);
        }
    }
    check(bad < 0, "%d pictures with the knob's zoom, a tempo that moves, a jump, past the places where the columns are counted anew: bit by bit = at once", frames);
}

/* ---------------------------- the letters of the hot cues ---------------------------- */
static int solid(const uint16_t *px, int x, int y, uint16_t c)              /* a letter's box begins here: its frame of 16 x 16 is of this colour, but for the line for "now", and where a round letter touches it */
{
    int n = 0, odd = 0; if (x + 16 > CDJV_W || y + 16 > CDJV_H) return 0;
    for (int i = 0; i < 16; i++) { const uint16_t p[] = { px[y * CDJV_W + x + i], px[(y + 15) * CDJV_W + x + i], px[(y + i) * CDJV_W + x], px[(y + i) * CDJV_W + x + 15] }; for (int j = 0; j < 4; j++) { if (p[j] == c) n++; else if (p[j] != T_HEAD && ++odd > 4) return 0; } }
    return n > 40;
}
static int boxes(uint16_t c, int layout, int *bx, int *by)          /* those in the strip beside deck 1's waveform: the whole song has letters of its own */
{
    static const struct { int x0, x1, y0, y1; } AT[] = { [CDJV_STACKED] = { 52, 780, 108, 116 }, [CDJV_DOUBLE] = { 4, 376, 44, 50 }, [CDJV_VERTICAL] = { 100, 136, 46, 370 }, [CDJV_SINGLE] = { 4, 780, 44, 50 } };
    int n = 0; for (int y = AT[layout].y0; y < AT[layout].y1; y++) for (int x = AT[layout].x0; x < AT[layout].x1; x++) if (solid(g_full.px, x, y, c)) { if (n < 8) { bx[n] = x; by[n] = y; } n++; x += 15; }
    return n;
}
static int line_of(uint16_t c, int up)                          /* the cue's line through the large waveform: its first column, or row. The whole song, above row 110 or below 304, has one too */
{
    const int y0 = g_s.layout == CDJV_STACKED ? 110 : 0, y1 = g_s.layout == CDJV_STACKED ? 346 : 304;
    for (int a = 0; a < (up ? CDJV_H : CDJV_W); a++) { int n = 0; for (int b = up ? 0 : y0; b < (up ? 400 : y1); b++) n += g_full.px[up ? a * CDJV_W + b : b * CDJV_W + a] == c; if (n >= (up ? 150 : 40)) return a; }
    return -1;
}
static void hot_cues(const double *beat, int n)                 /* on deck 1: A, B, C .. in colours nothing else has */
{
    static const uint8_t RGB[4][3] = { { 255, 0, 255 }, { 0, 255, 160 }, { 160, 255, 0 }, { 120, 0, 255 } }; static struct cdjv_cue q[4]; struct cdjv_deck *k = &g_s.deck[0];
    memset(q, 0, sizeof q); for (int i = 0; i < n; i++) { q[i].smp = (uint32_t)((g_from[0] + beat[i] * 60000 / g_own[0]) * 44.1 + 0.5); q[i].kind = CDJV_CUE_HOT; q[i].index = (uint8_t)i; memcpy(q[i].rgb, RGB[i], 3); }
    k->cues = q; k->ncues = (uint32_t)n; k->have |= CDJV_HOT | CDJV_HOT_COLOR;
}
#define HOT_C(i) ((const uint16_t[]){ CDJV_RGB(255, 0, 255), CDJV_RGB(0, 255, 160), CDJV_RGB(160, 255, 0), CDJV_RGB(120, 0, 255) }[i])
static void test_letters(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "VERTICAL", "SINGLE" }; int bx[8], by[8];
    for (int l = 0; l < 4; l++) {
        int once = 1, there = 1, up = WITH_TWO[l] == CDJV_VERTICAL, at = -1, in = 0, out = 0, last = -1; double far[] = { 200, 600 };
        two_new(WITH_TWO[l]); two_song(0, 128, 137); two_song(1, 121.5, 311); hot_cues(far, 2);
        for (double b = 160; b < 230; b += 0.21) {
            two_play(0, 125, b); two_play(1, 125, b + 64); cdjv_zoom_fill(&g_s, ZOOM_8, &at); full(&g_s, &g_full, 0);
            int line = line_of(HOT_C(0), up), n = boxes(HOT_C(0), WITH_TWO[l], bx, by), near = 0;
            for (int i = 0; i < n && i < 8; i++) near += up ? abs(by[i] + 8 - line) <= 9 : bx[i] == line;
            if (fabs(b - 200) < 0.6 && n == 1 && (line < 0 || !near)) { in++; continue; }           /* the line for "now" stands on the cue's own */
            if (line < 0) { if (n) once = 0; out++; continue; }
            int from = up ? 46 : WITH_TWO[l] == CDJV_STACKED ? 52 : 4, to = from + cdjv_lane_length(WITH_TWO[l]), edge = line < from + 9 || line > to - 18;            /* half of the box is outside there */
            if (!edge) { in++; if (n != 1) once = 0; if (near != 1) there = 0; if (last >= 0 && (up ? line < last : line > last)) there = 0; last = line; }
        }
        if (in < 60 || out < 20) there = 0;
        check(once, "%s: a hot cue's letter stands on the waveform once while its place is in the window, and not at all before and after (%d, %d pictures)", NAME[l], in, out);
        check(there, "%s: it is at its own line in every one of them, also where \"now\" and the count to the next cue are", NAME[l]);
    }
    int all = 1, apart = 1; double close[] = { 200, 200.5, 201, 201.5 };
    for (int l = 0; l < 4; l++) {
        int up = WITH_TWO[l] == CDJV_VERTICAL, at = -1; two_new(WITH_TWO[l]); two_song(0, 128, 137); two_song(1, 121.5, 311); hot_cues(close, 4);
        for (double b = 192; b < 206; b += 0.4) {
            two_play(0, 125, b); two_play(1, 125, b + 64); cdjv_zoom_fill(&g_s, ZOOM_8, &at); full(&g_s, &g_full, 0); int px[4] = { 0 }, py[4] = { 0 };
            for (int i = 0; i < 4; i++) { int n = boxes(HOT_C(i), WITH_TWO[l], bx, by); if (getenv("LETTERS") && n != 1) printf("INFO %s beat %.2f: %c has %d letters\n", NAME[l], b, 'A' + i, n); if (n != 1) all = 0; else { px[i] = bx[0]; py[i] = by[0]; } }
            for (int i = 1; i < 4; i++) if (up ? py[i] + 16 > py[i - 1] : px[i] < px[i - 1] + 16) apart = 0;
        }
    }
    check(all && apart, "four hot cues half a beat apart: four letters, in their order, none on another, also as they pass \"now\"");
}
