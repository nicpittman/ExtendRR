/* cdjview_more.h -- ExtendRR, part of cdjview_test.c: the count while a loop runs, the slip position, 4 8 16 32, the minutes, the track's own BPM.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static const char *const LAYN[] = { "DOUBLE", "SINGLE", "STACKED", "VERTICAL" };
enum { RAIL_W = 36 };                                            /* VERTICAL: the strip beside the waveform */
/* deck 1's places without any extra, as make_layout() (cdjview_draw.c) has them */
static const struct { struct cdjv_rect head, lane, over; } AT[] = {
    { { 45, 2, 347, 40 }, { 4, 46, 388, 254 }, { 4, 366, 320, 88 } }, { { 45, 2, 751, 40 }, { 4, 46, 792, 254 }, { 4, 370, 704, 84 } },
    { { 52, 2, 278, 40 }, { 52, 112, 744, 116 }, { 52, 44, 744, 65 } }, { { 45, 2, 285, 40 }, { 100, 46, 300, 340 }, { 4, 46, 92, 340 } } };
static void quiet(int layout, uint32_t entries)                  /* two songs with a grid and no cues, nothing on */
{
    sample(); g_s.layout = (uint8_t)layout; g_s.extra = 0; g_s.ahead = 0; g_s.show = 0; g_s.zoom_q8 = 256;
    for (int d = 0; d < 2; d++) {
        load(d, entries); struct cdjv_deck *k = &g_s.deck[d]; k->pos_smp = 22050 * 20; k->elapsed_ms = 10000; k->pitch_x100 = 0; k->bpm_x100 = k->bpm_own_x100 = 12000; k->loop_active = k->slipping = 0; k->loop_in_smp = k->loop_out_smp = 0;
        k->have &= ~(uint32_t)(CDJV_PHRASES | CDJV_MSG); grid_set(d, 12000, 0, 1); cues_set(d, 0); text_set(&g_a[d].title, "Title"); text_set(&g_a[d].artist, "Artist"); relink(d);
    }
}
static void cue_at(int d, uint32_t smp) { cues_set(d, 1); struct cdjv_cue *q = g_a[d].cues.p; memset(q, 0, sizeof *q); q->kind = CDJV_CUE_HOT; q->index = 1; q->smp = smp; q->rgb[0] = 200; relink(d); }
static int purple(const uint16_t *p, const struct cdjv_rect *r) { int n = 0; for (int y = r->y; y < r->y + r->h; y++) for (int x = r->x; x < r->x + r->w; x++) n += p[y * CDJV_W + x] == T_SLIP; return n; }
static int steps_same(void) { cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); return differ(g_inc.px, g_full.px) < 0; }      /* the picture that is kept, and a new one */
static void test_more(void)
{
    static uint16_t a[CDJV_W * CDJV_H];
    for (int l = 0; l < 4; l++) {
        const int font = l == CDJV_VERTICAL ? T_CHIP : T_S; int ok = 1, same = 1;
        /* a cue behind the loop's end: no count while the loop runs, and there again when it is over. One inside the loop keeps it */
        quiet(l, 40000); struct cdjv_deck *k = &g_s.deck[0]; cue_at(0, k->pos_smp + 22050 * 40); memset(&g_inc, 0, sizeof g_inc); same &= steps_same(); ok &= texts("TO", font, 0, 0, CDJV_W, CDJV_H) == 1;
        k->loop_active = 1; k->loop_in_smp = k->pos_smp - 22050; k->loop_out_smp = k->pos_smp + 22050 * 3; same &= steps_same(); ok &= texts("TO", font, 0, 0, CDJV_W, CDJV_H) == 0;
        k->loop_out_smp = k->pos_smp + 22050 * 44; same &= steps_same(); ok &= texts("TO", font, 0, 0, CDJV_W, CDJV_H) == 1;
        k->loop_out_smp = k->pos_smp + 22050 * 3; k->loop_active = 0; same &= steps_same(); ok &= texts("TO", font, 0, 0, CDJV_W, CDJV_H) == 1;
        check(ok && same, "%s: no count to a cue that the running loop never gets to", LAYN[l]);

        /* the slip position: in the whole song wherever it is, and an arrow at the edge it went over */
        const struct cdjv_rect over = AT[l].over, lane = AT[l].lane, h = AT[l].head; quiet(l, 40000); k = &g_s.deck[0]; ok = 1; same = 1;
        memset(&g_inc, 0, sizeof g_inc); same &= steps_same(); ok &= !purple(g_full.px, &over) && !purple(g_full.px, &lane);
        for (int way = -1; way <= 1; way += 2) {
            k->slipping = 1; k->slip_smp = (uint32_t)((int64_t)k->pos_smp * (way < 0 ? 0 : 1) + 22050 * (way < 0 ? 2 : 90)); if (way < 0) { k->pos_smp = 22050 * 200; k->elapsed_ms = 100000; } same &= steps_same();
            struct cdjv_rect side = lane; if (l == CDJV_VERTICAL) { side.h /= 3; if (way < 0) side.y = (int16_t)(lane.y + lane.h - side.h); } else { side.w /= 4; if (way > 0) side.x = (int16_t)(lane.x + lane.w - side.w); }
            int in = purple(g_full.px, &over), at = purple(g_full.px, &side), all = purple(g_full.px, &lane); ok &= in > 20 && at > 40 && at == all; if (!(in > 20 && at > 40 && at == all)) printf("     %s %d: %d px in the whole song, %d of %d at the edge\n", LAYN[l], way, in, at, all);
            memcpy(a, g_full.px, sizeof a); k->slip_smp += 22050 * 20; same &= steps_same(); ok &= !inside(a, g_full.px, lane.x, lane.y, lane.x + lane.w, lane.y + lane.h) && differ(a, g_full.px) >= 0;        /* it goes on: in the whole song */
            k->slipping = 0; same &= steps_same(); k->pos_smp = 22050 * 20; k->elapsed_ms = 10000;
        }
        check(ok && same, "%s: while it slips the whole song shows where it goes on, and an arrow says on which side that left the waveform", LAYN[l]);

        /* 4 8 16 32: from the playhead, still while the song goes by, right for its tempo, and nothing without them */
        quiet(l, 40000); g_s.zoom_q8 = 1024; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a); g_s.ahead = 1; ok = 1; same = 1; memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc);
        const struct cdjv_rect ln = lane; struct lane_geom g; struct lane_view v, was;
        if (l == CDJV_VERTICAL) upright_geometry(&g, &ln, g_s.playhead_q8, -1, RAIL_W); else lane_geometry(&g, &ln, g_s.playhead_q8, 0);
        lane_resolve(&g_s, 0, &g, &was); int seen = 0;
        for (int i = 0; i < 40; i++) {
            g_s.deck[0].pos_smp += 1764 + (uint32_t)i; same &= steps_same(); lane_resolve(&g_s, 0, &g, &v); ok &= !memcmp(v.ahead, was.ahead, sizeof v.ahead);
        }
        for (int n = 0; n < LANE_AHEAD; n++) if (was.ahead[n]) { double x = (was.ahead[n] - g.head) * (g_s.zoom_q8 / 256.0) / 150 * 2; seen++; ok &= x > (4 << n) - 0.03 && x < (4 << n) + 0.03; }      /* columns -> entries -> seconds -> beats at 120 BPM */
        for (uint32_t bpm = 11800; bpm < 13400; bpm += 37) {      /* the grid has whole milliseconds, these beats have not */
            grid_set(0, bpm, 0, 1); g_s.deck[0].bpm_x100 = bpm;
            for (int i = 0; i < 40; i++) { g_s.deck[0].pos_smp = 22050 * 20 + (uint32_t)i * 22050; lane_resolve(&g_s, 0, &g, i ? &v : &was); if (i) ok &= !memcmp(v.ahead, was.ahead, sizeof v.ahead); }
        }
        quiet(l, 40000); g_s.zoom_q8 = 1024; g_s.ahead = 1; ok &= seen >= 2; full(&g_s, &g_full, 0); ok &= texts("4", T_S, ln.x, ln.y, ln.x + ln.w, ln.y + ln.h) >= 1 && differ(a, g_full.px) >= 0;
        check(ok && same, "%s: 4 8 16 32 stand still at so many beats from the playhead (%d of them)", LAYN[l], seen);
        cue_at(0, g_s.deck[0].pos_smp + 22050 * 4); full(&g_s, &g_full, 0); check(texts("4", T_S, ln.x, ln.y, ln.x + ln.w, ln.y + ln.h) == 0 && texts("B", T_S, ln.x, ln.y, ln.x + ln.w, ln.y + ln.h) >= 1, "%s: a cue's letter that comes by goes before them", LAYN[l]);
        quiet(l, 40000); g_s.zoom_q8 = 1024; g_s.ahead = 1; for (int d = 0; d < 2; d++) { struct cdjv_beat *b = g_a[d].beats.p; for (uint32_t i = 100; i < g_s.deck[d].nbeats; i++) b[i].ms = b[99].ms + (i - 99) * 400; g_s.deck[d].pos_smp = b[120].ms * 441 / 10; }
        lane_resolve(&g_s, 0, &g, &v); double x = (v.ahead[0] - g.head) * (g_s.zoom_q8 / 256.0) / 150 / 0.4; check(v.ahead[0] && x > 3.96 && x < 4.04, "%s: where the song has another tempo they are measured there (4 = %.2f)", LAYN[l], x);

        /* the minutes: words along the whole song, not over a letter; far apart enough in a long mix */
        quiet(l, 9000 * 6); full(&g_s, &g_full, 0); const struct cdjv_rect o = over; const char *const W = l == CDJV_VERTICAL ? "4'" : l == CDJV_DOUBLE ? "4:00" : "3:00"; int words = texts(W, T_CHIP, o.x, o.y, o.x + o.w, o.y + o.h);
        cue_at(0, (uint32_t)(W[0] - '0') * 60 * 44100); full(&g_s, &g_full, 0); int gone = texts(W, T_CHIP, o.x, o.y, o.x + o.w, o.y + o.h);
        for (int d = 0; d < 2; d++) g_s.deck[d].total_ms = 7200000; cues_set(0, 0); full(&g_s, &g_full, 0); int all = 0; for (int m = 1; m < 120; m++) { char t[12]; snprintf(t, sizeof t, m < 10 || l != CDJV_VERTICAL ? l == CDJV_VERTICAL ? "%d'" : "%d:00" : "%d", m); all += texts(t, T_CHIP, o.x, o.y, o.x + o.w, o.y + o.h) >= 1; }

        if (l == CDJV_VERTICAL) all = all && texts("40", T_CHIP, 704, 46, 796, 386) == 1 ? all : 0;          /* deck 2's stand at the edge of the screen: all of them, too */
        check(words == 1 && !gone && all >= 2 && all <= 14, "%s: the whole song has its minutes in words (%d), where no letter stands (%d); two hours: %d", LAYN[l], words, gone, all);

        /* the track's own BPM has its word, as long as that leaves the artist his place */
        quiet(l, 40000); g_s.deck[0].bpm_own_x100 = 12500; full(&g_s, &g_full, 0); ok = texts("BPM", T_CHIP, h.x, h.y, h.x + h.w, h.y + h.h) == 1 && texts("125.0", T_S, h.x, h.y, h.x + h.w, h.y + h.h) == 1;
        g_s.deck[0].bpm_own_x100 = 12000; full(&g_s, &g_full, 0); ok &= texts("BPM", T_CHIP, h.x, h.y, h.x + h.w, h.y + h.h) == 0; check(ok, "%s: the track's own BPM says that it is one", LAYN[l]);
    }
}
