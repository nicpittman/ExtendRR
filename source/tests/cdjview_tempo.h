/* cdjview_tempo.h -- ExtendRR: part of cdjview_test.c. A tempo slider moves: which waveform changes, and how.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The songs stand at their place, so that all that moves is the slider's doing. Every layout, every step of the knob.
 *  1. one deck's slider, MASTER or not: the other decks stand still. Its own lines stay evenly apart, change in the same picture, and never go back
 *     while the slider goes on; 0.02 % a picture, and up to 16 % and back
 *  2. two decks brought to the same tempo by hand, with the scale made for another one: lines under each other
 *  3. WIDE, from nothing to twice as fast, half and double tempo; a song without a grid
 *  4. deck 3: empty, loaded last, in time, gone. MASTER goes to another deck. A load
 */
static int32_t tp_px(int layout, int d) { static struct lane_view v; static int c[CDJV_WIDE_W]; int a = -1, n = two_lines(layout, d, c, &v); for (int i = 0; i < n; i++) if (v.beat[c[i]] == 2) { if (a >= 0) return c[i] - a; a = c[i]; } return 0; }
/* bars evenly apart, all else to a column. -> 0, or what is wrong */
static int tp_uneven(const struct lane_view *v, const int *c, int n)
{
    int gap = 0, bar = -1, least = 9999, most = 0;
    for (int i = 0; i < n; i++) {
        if (i) { int g = c[i] - c[i - 1]; if (g < least) least = g; if (g > most) most = g; }
        if (v->beat[c[i]] == 2) { if (bar >= 0) { if (gap && c[i] - bar != gap) return 1; gap = c[i] - bar; } bar = c[i]; }
    }
    return n > 2 && most - least > (least > 128 ? 2 : 1) ? 2 : 0;          /* a grid is in whole ms: a column at one bar from edge to edge */
}
static int tp_same(const int *a, int n, const int *b, int m)          /* the same lines, or all of them one column further: rounding */
{
    if (abs(n - m) > 1) return 0;
    for (int by = -1; by < 2; by++) { int ok = 1; for (int i = 0; i < n && ok; i++) { int hit = a[i] + by < 1 || a[i] + by > two_lane(g_s.layout).w - 2; for (int j = 0; j < m && !hit; j++) hit = b[j] == a[i] + by; ok = hit; } if (ok) return 1; }
    return 0;
}
static double tp_slow(int f) { return f * 0.02; }
static double tp_far(int f) { return f < 80 ? f * 0.2 : (160 - f) * 0.2; }
static void test_tempo(void)
{
    static const double BPM[] = { 60, 90, 128, 174 }; static struct lane_view v, w; static int c[CDJV_WIDE_W], first[CDJV_WIDE_W], was[CDJV_WIDE_W]; int at;
    int others = 0, uneven = 0, alone = 0, back = 0, off = 0, pictures = 0, steps = 0;
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int b = 0; b < 4; b++) for (int d = 0; d < 2; d++) for (int film = 0; film < 2; film++) {
        two_new(WITH_TWO[l]); at = -1; two_song(0, BPM[b], 137); two_song(1, BPM[b] * 1.013, 311); g_s.deck[b & 1].master = 1; g_s.deck[~b & 1].master = 0;
        int nf = 0, nw = 0, pw = 0; const int N = film ? 161 : 301; double px0 = 0;
        for (int f = 0; f < N; f++) {
            two_play(d, BPM[b] * (1 + (film ? tp_far(f) : tp_slow(f)) / 100), 96.3 + 64 * d); two_play(!d, BPM[b], 96.3 + 64 * !d);
            cdjv_zoom_fill(&g_s, z, &at); int n = two_lines(WITH_TWO[l], !d, c, &w); if (!f) { memcpy(first, c, sizeof c); nf = n; } others += !tp_same(first, nf, c, n);
            n = two_lines(WITH_TWO[l], d, c, &v); int px = g_s.deck[d].bar_px; { int q = tp_uneven(&v, c, n); if (q && uneven < 12) printf("    uneven %d: layout %d, %s, %.0f BPM, picture %d, bar %d\n", q, WITH_TWO[l], cdjv_zoom_word(z), BPM[b], f, px); uneven += q != 0; } pictures++;
            if (!f) px0 = px;
            else { if (px == pw) alone += !tp_same(was, nw, c, n); else steps++; if (px > pw && (!film || f < 80)) back++; if (film && f > 81 && px < pw) back++; }
            double is = px0 / (1 + (film ? tp_far(f) : tp_slow(f)) / 100); if (fabs(px - is) > (px0 >= 256 ? 4.7 : px0 >= 128 ? 2.4 : 1.2)) off++;
            memcpy(was, c, sizeof c); nw = n; pw = px;
        }
    }
    printf("INFO a slider moves: %d pictures, %d steps\n", pictures, steps);
    check(!others, "a tempo slider moves: the other deck's lines stand, MASTER or not, every zoom and layout");
    check(!uneven, "the moved deck's bars stay evenly apart, its beats to a column, at 0.02 %% a picture and up to 16 %% and back");
    check(!alone && steps, "they go on together, in the same picture, never one by one"); check(!back, "and never back while the slider goes on"); check(!off, "a bar is as long as it is true, to half a column and what keeps it from flickering");

    int beside = 0, lines = 0; static int o[CDJV_WIDE_W];       /* the scale was made at one tempo, then first deck 1 went away from it, then deck 2 followed by hand */
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int b = 0; b < 4; b++) for (int p = -8; p < 9; p++) for (int miss = -2; miss < 3; miss++) {
        two_new(WITH_TWO[l]); at = -1; two_song(0, BPM[b], 137); two_song(1, floor(BPM[b] * 98.7) / 100, 311); double bpm = floor(BPM[b] * (100 + p * 0.71)) / 100;
        two_play(0, BPM[b], 96.3); two_play(1, BPM[b] * 1.03, 160.3); cdjv_zoom_fill(&g_s, z, &at);
        for (int f = 0; f < 2; f++) { two_play(0, bpm, 96.3); if (f) two_play(1, bpm + miss * 0.01, 160.3); cdjv_zoom_fill(&g_s, z, &at); }
        int n = two_lines(WITH_TWO[l], 0, c, &v), m = two_lines(WITH_TWO[l], 1, o, &w);
        for (int i = 0; i < n; i++) { int near = 999; for (int j = 0; j < m; j++) if (abs(c[i] - o[j]) < near) near = abs(c[i] - o[j]); lines++; beside += near > 0; }
    }
    printf("INFO brought together by hand: %d lines, %d beside the other deck's\n", lines, beside);
    check(lines > 100000 && !beside, "two decks brought to the same tempo by hand, to 0.02 BPM, the scale made for another one: every line on the column of the other deck's");

    int empty = 0, odd = 0; others = 0;
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int d = 0; d < 2; d++) {
        two_new(WITH_TWO[l]); at = -1; two_song(0, 128, 137); two_song(1, 126, 311); int nf = 0;
        for (int f = 0; f <= 200; f++) {
            double pct = f < 100 ? f : 100 - 2 * (f - 100); two_play(d, (d ? 126 : 128) * (1 + pct / 100), 96.3); two_play(!d, 128, 96.3); if (pct <= -100) g_s.deck[d].bpm_x100 = 0;
            cdjv_zoom_fill(&g_s, z, &at); int n = two_lines(WITH_TWO[l], !d, c, &w); if (!f) { memcpy(first, c, sizeof c); nf = n; } others += !tp_same(first, nf, c, n);
            n = two_lines(WITH_TWO[l], d, c, &v); int gap = 0; for (int i = 1; i < n; i++) if (c[i] - c[i - 1] > gap) gap = c[i] - c[i - 1];
            if (n > 2 && two_lane(WITH_TWO[l]).w - 1 - c[n - 1] > gap + 1 && z < ZOOM_32) empty++;
            if (pct > -90 && tp_uneven(&v, c, n)) { if (odd < 8) printf("    odd: layout %d, %s, %.0f %%, bar %d, %d lines\n", WITH_TWO[l], cdjv_zoom_word(z), pct, g_s.deck[d].bar_px, n); odd++; }
        }
    }
    check(!others && !empty && !odd, "WIDE, from nothing to twice as fast: the other deck stands, no lane is empty at its end, its lines are even");
    two_new(CDJV_STACKED); at = -1; two_song(0, 128, 137); two_song(1, 64, 311); two_play(0, 128, 96.3); two_play(1, 64, 48.15); cdjv_zoom_fill(&g_s, ZOOM_8, &at);
    check(g_s.deck[1].bar_px == 2 * g_s.deck[0].bar_px, "half the tempo: twice as far from bar to bar");
    two_new(CDJV_STACKED); at = -1; two_song(0, 128, 137); two_song(1, 126, 311); g_s.deck[1].have &= ~(uint32_t)(CDJV_GRID | CDJV_BPM); g_s.deck[1].bpm_x100 = 0; int32_t f0 = 0; others = 0;
    for (int f = 0; f < 100; f++) { two_play(0, 128 * (1 + f * 0.0006), 96.3); g_s.deck[1].pos_smp = 4000000; cdjv_zoom_fill(&g_s, ZOOM_8, &at); two_lines(CDJV_STACKED, 1, c, &w); if (!f) f0 = w.first; others += abs(w.first - f0) > 1; }
    check(!others && !g_s.deck[1].bar_px, "a song without a grid and a BPM beside it stands too");

    struct cdjv_deck three; int px[3], ok = 1; two_new(CDJV_STACKED); at = -1; two_song(0, 128, 137); two_song(1, 126, 311); memset(&three, 0, sizeof three); three.third = 1;
    #define THREE() do { cdjv_zoom_fill(&g_s, ZOOM_8, &at); cdjv_zoom_third(&g_s, &three); } while (0)
    two_play(0, 128, 96.3); two_play(1, 130, 96.3); for (int f = 0; f < 3; f++) THREE();
    px[0] = g_s.deck[0].bar_px; px[1] = g_s.deck[1].bar_px; ok &= !three.bar_px && px[0] == g_s.bar_px; check(ok, "deck 3 empty: decks 1 and 2 as without it");
    two_play(0, 130.6, 96.3); THREE(); px[0] = g_s.deck[0].bar_px; three = g_s.deck[1]; three.third = 1; three.load_gen = ++g_gen; three.bpm_x100 = 13060; three.pitch_x100 = (int32_t)(130.6 / 126 * 10000 - 10000 + 0.5); three.master = 0;
    for (int f = 0; f < 5; f++) THREE();
    check(three.bar_px == g_s.deck[0].bar_px && px[0] == g_s.deck[0].bar_px && px[1] == g_s.deck[1].bar_px, "deck 3 loaded last, at deck 1's tempo: as long a bar as deck 1, and nothing else moves");
    ok = 1; for (int f = 0; f < 200; f++) { three.bpm_x100 = 13060 + (uint32_t)f * 3; three.pitch_x100 = (int32_t)(three.bpm_x100 / 126.0 * 100 - 10000 + 0.5); THREE(); ok &= px[0] == g_s.deck[0].bar_px && px[1] == g_s.deck[1].bar_px; }
    check(ok && three.bar_px < px[0], "deck 3's own tempo moves: only deck 3's lines"); ok = 1;
    g_s.deck[0].master = 0; g_s.deck[1].master = 1; for (int f = 0; f < 10; f++) { THREE(); ok &= px[0] == g_s.deck[0].bar_px && px[1] == g_s.deck[1].bar_px; } check(ok, "MASTER goes to deck 2: nothing moves");
    memset(&three, 0, sizeof three); ok = 1; for (int f = 0; f < 5; f++) { cdjv_zoom_fill(&g_s, ZOOM_8, &at); ok &= px[0] == g_s.deck[0].bar_px && px[1] == g_s.deck[1].bar_px; } check(ok, "deck 3 goes: nothing moves");
    two_song(0, 124, 137); two_play(0, 131, 60); for (int f = 0; f < 20; f++) cdjv_zoom_fill(&g_s, ZOOM_8, &at); check(px[1] == g_s.deck[1].bar_px, "a load within 6 %%: the deck that plays stays as it is");
    two_song(0, 174, 137); two_play(0, 174, 60); g_s.deck[0].master = 1; g_s.deck[1].playing = 0; for (int f = 0; f < 20; f++) cdjv_zoom_fill(&g_s, ZOOM_8, &at); check(g_s.deck[0].bar_px == g_s.bar_px, "far from it: made anew, 8 bars are 8 bars again (%d)", g_s.deck[0].bar_px);
    (void)tp_px;
}
