/* cdjview_smooth.h -- ExtendRR: part of cdjview_test.c. Smooth waveform: a lane that goes on by parts of a column.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *  1. mixing a box with the column, or row, beside it: the numbers, point by point, and nothing outside
 *  2. bit by bit it is the same picture as at once: all that test_incremental() does, with it
 *  3. in the middle of a column, standing, or with the whole song it is the picture without it, to the pixel
 *  4. between two columns a lane is the mix of the two pictures without it: waveform, beats, loop, slip, cues, sections, Automix's mark
 *  5. from picture to picture a red line goes on by the same; without it by a column more or less
 *  6. decks in time: their lines are together, to a sixteenth of a column, and out of time they are apart by what it is
 */
static void sm_set(void) { for (int d = 0; d < 2; d++) { struct cdjv_deck *k = &g_s.deck[d]; k->smooth = 1; k->pos_fine = k->pos_smp < 200 ? k->pos_smp : k->pos_smp + (double)(k->pos_smp * 7919u % 2640) / 10 - 132; } }

static unsigned sm_part(unsigned a, unsigned b, unsigned f) { return (a * (32 - f) + b * f + 16) / 32; }
static uint16_t sm_mix(uint16_t a, uint16_t b, unsigned f) { return (uint16_t)(sm_part(a >> 11, b >> 11, f) << 11 | sm_part(a >> 5 & 63, b >> 5 & 63, f) << 5 | sm_part(a & 31, b & 31, f)); }
static void test_smooth_mix(void)
{
    static uint16_t was[CDJV_W * CDJV_H]; int ok = 1, out = 1; g_rng = 99;
    for (int n = 0; n < 400; n++) {
        for (int i = 0; i < CDJV_W * CDJV_H; i++) was[i] = (uint16_t)(n % 3 ? rnd() : i % 7 ? T_LANE : 0xffff);
        memcpy(g_full.px, was, sizeof was);
        const int by = n % 33 - 16, up = n / 33 & 1, x = (int)below(700), y = (int)below(400), w = 1 + (int)below((uint32_t)(CDJV_W - x)), h = 1 + (int)below((uint32_t)(CDJV_H - y)); const unsigned f = (unsigned)abs(by);
        struct cv v = { g_full.px, x, y, x + w, y + h, 0 }; cv_slide(&v, x - 3, y - 3, w + 9, h + 9, by, up);
        for (int j = 0; j < CDJV_H; j++) for (int i = 0; i < CDJV_W; i++) {
            const int in = i >= x && i < x + w && j >= y && j < y + h, to = up ? j + (by > 0 ? -1 : 1) : i + (by > 0 ? 1 : -1), there = in && by && (up ? to >= y && to < y + h : to >= x && to < x + w);
            const uint16_t a = was[j * CDJV_W + i], want = there ? sm_mix(a, was[up ? to * CDJV_W + i : j * CDJV_W + to], f) : a;
            if (g_full.px[j * CDJV_W + i] != want) { if (in) ok = 0; else out = 0; }
        }
    }
    check(ok, "Smooth: a box mixed with the column or row beside it, by -16 to 16 / 32: every point is the sum it should be");
    check(out, "Smooth: and nothing outside of the box is touched");
}

/* one lane alone, on black: way 0 lying, 1 thin, 2 above the other deck's, 3 below it, 4 and 5 upright, left and right */
enum { SM_WAYS = 6 };
static struct cdjv_rect sm_lane(int way, uint16_t *px, struct lane_view *lv)
{
    static uint16_t ring[CDJV_WIDE_W * CDJV_EXT_MAX]; static struct cdjv_peaks small; struct ring_key key; struct lane_geom g; uint32_t n = 0;
    const int up = way > 3; const struct cdjv_rect r = up ? (struct cdjv_rect){ 100, 40, 200, 320 } : (struct cdjv_rect){ 4, 60, CDJV_LANE_W, (int16_t)(way == 1 ? 70 : 150) };
    if (up) upright_geometry(&g, &r, g_s.playhead_q8, way == 4 ? -1 : 1, 36); else lane_geometry(&g, &r, g_s.playhead_q8, way == 1);
    if (way == 2) g.meet = 1; else if (way == 3) g.meet = -1;
    memset(&key, 0, sizeof key); memset(px, 0, CDJV_W * CDJV_H * 2); wave_peaks(&g_s.deck[0], &small);
    lane_resolve(&g_s, 0, &g, lv); lane_ring(&g_s, 0, &g, lv->first, &small, &key, ring, &n);
    struct cv v = { px, r.x, r.y, r.x + r.w, r.y + r.h, 0 }; (up ? upright_lane : lane_draw)(&v, &g, lv, ring);
    if (up) return (struct cdjv_rect){ (int16_t)g.x, (int16_t)g.y, (int16_t)(2 * g.ext), (int16_t)g.w };
    return (struct cdjv_rect){ (int16_t)g.x, (int16_t)lane_top(&g), (int16_t)g.w, (int16_t)(g.h - LANE_RAIL) };
}
static void test_smooth_between(void)
{
    static uint16_t at[3][CDJV_W * CDJV_H], got[CDJV_W * CDJV_H]; static struct lane_view v[3], lv; static uint8_t loud[60000 * 3]; int bad = 0, seen = 0, phases = 0, sharp = 1, marks = 0, was = g_fine;
    for (int i = 0; i < 60000 * 3; i++) loud[i] = (uint8_t)(i * 7919 % 101);
    for (int way = 0; way < SM_WAYS; way++) for (int f = -15; f < 16; f += 3) {
        two_new(way > 3 ? CDJV_VERTICAL : CDJV_DOUBLE); two_song(0, 120, 100); two_play(0, 120, 97.3); struct cdjv_deck *k = &g_s.deck[0]; k->bands = loud;
        g_s.zoom_q8 = 3 * 256; g_s.extra = CDJV_X_SECTIONS; const double col = 3 * 294;            /* samples of a column: the grid begins at 100 ms and 0.5 columns before that is an edge */
        const double from = 100 * 44.1 - col / 2; k->pos_smp = (uint32_t)(from + (floor((k->pos_smp - from) / col) + 0.5) * col + 0.5);
        static struct cdjv_cue q[3]; memset(q, 0, sizeof q); for (int i = 0; i < 3; i++) { q[i].kind = (uint8_t)i; q[i].index = 9; q[i].smp = k->pos_smp + (uint32_t)((30 + 41 * i) * col); }
        q[0].index = 2; k->cues = q; k->ncues = 3; k->have |= CDJV_HOT | CDJV_CUE | CDJV_MEM | CDJV_LOOP | CDJV_LOOP_PTS | CDJV_SLIP | CDJV_PHRASES;
        k->loop_active = (uint8_t)(f & 1); k->loop_in_smp = k->pos_smp - (uint32_t)(20 * col); k->loop_out_smp = k->pos_smp + (uint32_t)(90 * col); k->slipping = 1; k->slip_smp = k->pos_smp + (uint32_t)(63 * col);
        static struct cdjv_phrase ph[3] = { { 0, CDJV_PHR_INTRO }, { 96, CDJV_PHR_UP }, { 100, CDJV_PHR_BREAK } }; k->phrases = ph; k->nphrases = 3; k->phrase_end = 400; g_s.layout = CDJV_SINGLE;       /* in SINGLE no names stand in it */
        const uint32_t here = k->pos_smp; struct cdjv_rect r = { 0, 0, 0, 0 };
        for (int i = 0; i < 3; i++) { k->pos_smp = (uint32_t)(here + (i - 1) * col + 0.5); sm_lane(way, at[i], &v[i]); }
        if (v[0].first != v[1].first - 1 || v[2].first != v[1].first + 1) { bad++; continue; }
        k->pos_smp = here; k->smooth = 1; k->pos_fine = here + f * col / 32; r = sm_lane(way, got, &lv); marks += lv.nmarks == 3 && lv.slip >= 0 && lv.loop_a < lv.loop_b && (lv.nparts > 1 || way == 1);          /* the thin one has no sections */
        if (lv.first != v[1].first || lv.phase != f) { printf("INFO way %d: first %d, phase %d, asked for %d and %d\n", way, lv.first, lv.phase, v[1].first, f); bad++; continue; }
        const int up = way > 3, len = up ? r.h : r.w; phases++;
        for (int y = r.y; y < r.y + r.h; y++) for (int x = r.x; x < r.x + r.w; x++) {
            const int a = up ? r.y + r.h - 1 - y : x - r.x, o = y * CDJV_W + x; if (a < 2 || a > len - 3) continue;          /* the last one has none beside it, and a section that goes on past the edge ends there with a dark column, with Smooth waveform or without */
            if (a >= lv.head - 11 && a <= lv.head + 11) { if (got[o] != at[1][o] && a >= lv.head - (up ? 2 : 2) && a <= lv.head + 2) sharp = 0; continue; }        /* the playhead and its triangle: as without it */
            seen++; const uint16_t want = sm_mix(at[1][o], at[f > 0 ? 2 : 0][o], (unsigned)abs(f)); if (got[o] != want && !bad++) printf("INFO way %d, phase %d: at x %d y %d, column %d: %04x, it should be %04x\n", way, f, x, y, a, got[o], want);
        }
    }
    g_fine = was; printf("INFO between two columns: %d points compared, %d other\n", seen, bad);
    check(phases == SM_WAYS * 11 && marks == phases && !bad, "Smooth: a part of a column on, a lane is the mix of the pictures at the two columns: waveform, beats, loop, slip, CUE, memory and hot cue, sections, in six kinds of lane");
    check(sharp, "Smooth: the playhead stands where it stood, as sharp as it was");
}

static void test_smooth_same(void)
{
    static const int L[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_VERTICAL, CDJV_SINGLE, CDJV_DJ, CDJV_TOP }; int mid = 1, stands = 1, song = 1, other = 1, n = 0, at;
    for (int l = 0; l < 6; l++) for (int z = 0; z <= ZOOM_SONG; z++) {
        g_rng = (uint32_t)(l * 9 + z + 1); state_init(); g_s.layout = (uint8_t)L[l]; g_s.playhead_q8 = 84; g_s.extra = l & 1 ? CDJV_X_OTHER | CDJV_X_SECTIONS : 0; at = -1;
        struct cdjv_deck *k = &g_s.deck[0]; for (int d = 0; d < 2; d++) { g_s.deck[d].have = FIELDS & ~(uint32_t)CDJV_MSG; g_s.deck[d].playing = !d; g_s.deck[d].pos_smp = 1500000; g_s.deck[d].hide = 0; }
        cdjv_zoom_fill(&g_s, z, &at); full(&g_s, &g_inc, 0);
        for (int d = 0; d < 2; d++) { g_s.deck[d].smooth = 1; g_s.deck[d].pos_fine = g_s.deck[d].pos_smp; }
        if (z == ZOOM_SONG) { k->pos_fine += 60; full(&g_s, &g_full, 0); song &= differ_own(g_inc.px, g_full.px) < 0; continue; }
        struct lane_geom g = two_lane(L[l] == CDJV_TOP ? CDJV_DJ : L[l]); static struct lane_view v; k->smooth = 0; lane_resolve(&g_s, 0, &g, &v); const int first = v.first; k->smooth = 1;
        for (int by = -60000; by < 60000; by++) { k->pos_fine = k->pos_smp + by; lane_resolve(&g_s, 0, &g, &v); if (v.first == first && !v.phase) break; }
        full(&g_s, &g_full, 0); mid &= differ_own(g_inc.px, g_full.px) < 0; n++;
        k->pos_fine += 3600000.0 * 294 / 150 / 256 / 1000 * 0; { double was = k->pos_fine; for (int by = 0; by < 60000 && v.phase < 9; by++) { k->pos_fine = was + by; lane_resolve(&g_s, 0, &g, &v); } full(&g_s, &g_full, 0); other &= v.phase == 9 && differ_own(g_inc.px, g_full.px) >= 0; }
        k->playing = 0; full(&g_s, &g_full, 0); k->smooth = 0; full(&g_s, &g_inc, 0); stands &= differ_own(g_inc.px, g_full.px) < 0;
    }
    check(mid, "Smooth: in the middle of a column it is the picture without it, to the pixel (%d pictures, every layout and step)", n);
    check(other, "Smooth: 9 / 32 of a column further on it is another one"); check(stands, "Smooth: a deck that stands: the picture without it"); check(song, "Smooth: the whole song: the picture without it");
}

/* The red lines of a lane, from what is on the screen: where the red of each stands, to a part of a column. In the row (upright: column) outside the waveform */
static int sm_reds(const uint16_t *px, const struct cdjv_rect *r, int up, double *at)
{
    const int len = up ? r->h : r->w; int n = 0, in = 0; double sum = 0, by = 0;
    for (int a = 0; a <= len; a++) {
        const uint16_t p = a == len ? T_LANE : up ? px[(r->y + r->h - 1 - a) * CDJV_W + r->x + 12] : px[r->y * CDJV_W + r->x + a]; const int red = (p >> 11) - (T_LANE >> 11);      /* 12: a bar's line is 14 long there, a beat's 7 */
        if (red > 0) { sum += red; by += (double)red * a; in = 1; } else if (in) { if (sum > 70) at[n++] = by / sum; in = 0; sum = by = 0; }
    }
    return n;
}
static void test_smooth_even(void)
{
    static uint16_t px[CDJV_W * CDJV_H]; static struct lane_view v; double worst[2] = { 0, 0 }, least_off = 99; int steps = 0;
    for (int way = 0; way < SM_WAYS; way += 4) for (int z = 0; z < 5; z++) for (int fine = 0; fine < 2; fine++) {
        two_new(way > 3 ? CDJV_VERTICAL : CDJV_DOUBLE); two_song(0, 120, 100); two_play(0, 120, 96); struct cdjv_deck *k = &g_s.deck[0]; memset(g_flat, 0, sizeof g_flat);
        int at = -1; cdjv_zoom_fill(&g_s, z, &at); const double col = g_s.deck[0].bar_px / 40.0, go = 2205;            /* 50 ms are a tenth of a beat */
        double was[40], p = k->pos_smp, mine = 0; int nw = 0;
        for (int f = 0; f < 60; f++, p += go) {
            k->pos_smp = (uint32_t)p; k->smooth = (uint8_t)fine; k->pos_fine = p; cdjv_zoom_fill(&g_s, z, &at); double now[40]; const struct cdjv_rect r = sm_lane(way, px, &v); const int n = sm_reds(px, &r, way > 3, now), len = way > 3 ? r.h : r.w;
            for (int i = 0; i < n && f; i++) { if (now[i] < 3 || now[i] > len - 4 || fabs(now[i] - v.head) < 14) continue; for (int j = 0; j < nw; j++) { const double d = fabs(was[j] - now[i] - col); if (d < 1.6 && was[j] < len - 4 && fabs(was[j] - v.head) >= 14) { if (d > mine) mine = d; steps++; } } }
            memcpy(was, now, sizeof was); nw = n;
        }
        if (mine > worst[fine]) worst[fine] = mine;
        if (!fine && mine < least_off) least_off = mine;
    }
    printf("INFO a red line from picture to picture, %d steps: off by up to %.2f columns without Smooth waveform, by up to %.3f with it\n", steps, worst[0], worst[1]);
    check(steps > 1500 && worst[0] > 0.5 && least_off > 0.15 && worst[1] < 0.1, "Smooth: at 20 pictures a second a red line goes on by the same from one to the next, to a tenth of a column, lying and upright, 1 to 16 bars");
    memset(g_flat, 40, sizeof g_flat);
}

static void test_smooth_together(void)
{
    static const double BPM[] = { 70, 128, 174 }, SLIDER[] = { -10, 0, 1.5, 8 }; static struct lane_view v[2]; static int c[2][CDJV_WIDE_W]; double most = 0, worst = 0; int lines = 0, seen = 0, apart_ = 0, at, n[2];
    for (int l = 0; l < 5; l++) for (int z = 0; z < ZOOM_SONG; z++) for (int b = 0; b < 3; b++) for (int p = 0; p < 4; p++) for (int late = 0; late < 40; late += 13) {
        const double bpm = BPM[b] * (1 + SLIDER[p] / 100); two_new(WITH_TWO[l]); at = -1; two_song(0, BPM[b], 137); two_song(1, floor(BPM[b] * (97 + (p * 7 + b) % 7) + 0.5) / 100, 311);
        for (int f = 0; f < 12; f++) {
            const double beat = 96.3 + f * 0.0517 * bpm / 60, lag = late * bpm / 60000; two_play(0, bpm, beat); two_play(1, bpm, beat + 64 - lag);
            for (int d = 0; d < 2; d++) { g_s.deck[d].smooth = 1; g_s.deck[d].pos_fine = (g_from[d] + (d ? beat + 64 - lag : beat) * 60000 / g_own[d]) * 44.1; }
            cdjv_zoom_fill(&g_s, z, &at); for (int d = 0; d < 2; d++) n[d] = two_lines(WITH_TWO[l], d, c[d], &v[d]);
            if (n[0] < 2 || n[1] < 2) continue;
            const double part = (v[0].phase - v[1].phase) / 32.0, gap = (double)(c[0][n[0] - 1] - c[0][0]) / (n[0] - 1), cols = g_s.deck[0].bar_px / 4.0 * lag, ms = g_s.deck[0].bar_px / 4.0 * bpm / 60000;       /* so many columns late; columns of a millisecond, for a grid has whole ones only */
            if (cols > gap / 2 - 1) continue;
            for (int i = 0; i < n[0]; i++) { double near = 9999; for (int j = 0; j < n[1]; j++) { const double x = c[1][j] - c[0][i] + part; if (fabs(x - cols) < fabs(near - cols)) near = x; } if (c[0][i] + cols > two_lane(WITH_TWO[l]).w - 3) continue; if (late) { seen++; if (fabs(near - cols) > worst) worst = fabs(near - cols); } else { lines++; if (fabs(near) > most) most = fabs(near); if (fabs(near) > 1 / 16.0 + ms) apart_++; } }
        }
    }
    printf("INFO Smooth, in time: %d lines, at most %.3f columns beside the other deck's; out of time: %d, at most %.2f from where they belong\n", lines, most, seen, worst);
    check(lines > 10000 && !apart_ && most < 0.25, "Smooth: two decks in time: every line at the other deck's, to a sixteenth of a column and the millisecond that a beat grid is made of");
    check(seen > 10000 && worst < 0.6, "Smooth: out of time by 13 to 39 ms: apart by as much as it is, nearer than whole columns can say it");
}
static void test_smooth(int frames)
{
    test_smooth_mix(); test_smooth_same(); test_smooth_between(); test_smooth_even(); test_smooth_together();
    g_fine = 1; for (uint32_t seed = 21; seed <= 23; seed++) test_incremental(seed, frames); g_fine = 0;
}
