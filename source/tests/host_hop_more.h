/* host_hop_more.h -- ExtendRR: the rest of tests/host_hop_test.c: the beats, the files, the song's ends, long and short loops, and commands without rest.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void grids(void)
{
    struct xd_grid g; double worst = 0;
    CHECK(!xd_grid_make(&g, g_beats, 128), "G1 beats in whole ms");
    for (int i = 0; i < 128; i++) { double e = fabs(g.at[i] - (FIRST + i * ONE)); if (e > worst) worst = e; }
    double one = 0; for (int i = 1; i < 128; i++) { double e = fabs(g.at[i] - g.at[i - 1] - ONE); if (e > one) one = e; }
    snprintf(t, sizeof t, "G1 as a line: at most %.1f frames beside the true beat, and one beat's length to %.3f frames", worst, one); CHECK(worst < 23 && one < 0.2, t);
    CHECK(fabs(xd_grid_beat(&g, xd_grid_frame(&g, 33.25)) - 33.25) < 1e-9 && fabs(xd_grid_beat(&g, xd_grid_frame(&g, -3.5)) + 3.5) < 1e-9 && fabs(xd_grid_beat(&g, xd_grid_frame(&g, 140.75)) - 140.75) < 1e-9, "G1 there and back, also before the first and after the last beat"); free(g.at);
    static struct bm_beat b[400]; double at = 50; for (int i = 0; i < 400; i++) { double bpm = i < 100 ? 120 : i < 200 ? 174 : 90 + (i & 7); b[i] = (struct bm_beat){ .bar = 1, .bpm_x100 = (uint16_t)(bpm * 100), .ms = (uint32_t)lrint(at) }; at += 60000 / bpm; }
    int ok = !xd_grid_make(&g, b, 400); worst = 0; for (int i = 0; ok && i < 400; i++) { double e = fabs(g.at[i] / 44.1 - b[i].ms); if (e > worst) worst = e; if (i && g.at[i] <= g.at[i - 1]) ok = 0; }
    snprintf(t, sizeof t, "G2 a song with other tempos in it: at most %.2f ms beside what is written", worst); CHECK(ok && worst <= 1.51, t); free(g.at);
    b[7].ms = b[6].ms; CHECK(xd_grid_make(&g, b, 400) && xd_grid_make(&g, b, 1) && xd_grid_make(&g, NULL, 5), "G2 beats that do not go on: refused");
}
/* ---- analysis files ---- */
static uint8_t g_f[4000]; static uint32_t g_nf;
static void w32(uint32_t v) { for (int i = 24; i >= 0; i -= 8) g_f[g_nf++] = (uint8_t)(v >> i); }
static void set32(uint32_t at, uint32_t v) { for (int i = 0; i < 4; i++) g_f[at + (uint32_t)i] = (uint8_t)(v >> (24 - 8 * i)); }
static void name4(const char *s) { memcpy(g_f + g_nf, s, 4); g_nf += 4; }
static void zeros(uint32_t n) { memset(g_f + g_nf, 0, n); g_nf += n; }
static void pcp2(uint32_t hot, int loop, uint32_t ms, uint32_t end, int text, int r, int g, int b)
{
    uint32_t at = g_nf, size = 44 + (uint32_t)text + 4 + 20; name4("PCP2"); w32(16); w32(size); w32(hot); g_f[g_nf] = (uint8_t)(loop ? 2 : 1); g_nf++; zeros(3); w32(ms); w32(loop ? end : 0xffffffff); zeros(12); w32((uint32_t)text); memset(g_f + g_nf, 'x', (size_t)text); g_nf += (uint32_t)text;
    g_f[g_nf++] = 9; g_f[g_nf++] = (uint8_t)r; g_f[g_nf++] = (uint8_t)g; g_f[g_nf++] = (uint8_t)b; zeros(size - (g_nf - at));
}
static void ext_file(void)
{
    g_nf = 0; name4("PMAI"); w32(28); w32(0); zeros(16);
    name4("PPTH"); w32(16); w32(16 + 20); w32(20); zeros(20);
    uint32_t a = g_nf; name4("PCOB"); w32(24); w32(0); w32(1); zeros(8);
    { uint32_t e = g_nf; name4("PCPT"); w32(28); w32(56); w32(3); zeros(12); g_f[g_nf++] = 1; zeros(3); w32(7000); w32(0xffffffff); zeros(56 - (g_nf - e)); }
    set32(a + 8, g_nf - a);
    a = g_nf; name4("PCO2"); w32(20); w32(0); w32(0); w32(0); pcp2(0, 0, 500, 0, 4, 1, 1, 1); set32(a + 8, g_nf - a);       /* a memory cue */
    a = g_nf; name4("PCO2"); w32(20); w32(0); w32(1); w32(0); pcp2(1, 0, 1000, 0, 0, 0x28, 0xe2, 0x14); pcp2(8, 1, 20000, 22000, 6, 1, 2, 3); pcp2(2, 1, 5000, 4000, 0, 0, 0, 0); pcp2(9, 0, 1, 0, 0, 0, 0, 0); set32(a + 8, g_nf - a);
    set32(8, g_nf);
}
static void cue_files(void)
{
    struct xd_cue c[8]; ext_file(); int n = xd_cues_read(g_f, g_nf, c);
    CHECK(n == 4 && c[0].set && c[0].at == 44100 && !c[0].end && c[0].rgb[0] == 0x28 && c[0].rgb[1] == 0xe2 && c[0].rgb[2] == 0x14 && c[7].set && c[7].at == 882000 && c[7].end == 970200 && c[7].rgb[2] == 3, "F1 .EXT: hot cue A with its colour, H as a saved loop with a name before the colour");
    CHECK(c[1].set && c[1].at == 220500 && !c[1].end && c[2].set && c[2].at == 308700 && !c[3].set, "F1 a loop that ends before it begins is a cue; C comes from the older tag; a memory cue and a ninth one are left out");
    int some = 0; g_few = g_few; srand(5);
    for (int k = 0; k < 200000; k++) {
        uint32_t m = k & 1 ? g_nf : 1 + (uint32_t)rand() % g_nf; uint8_t *p = malloc(m); memcpy(p, g_f, m);
        for (int j = rand() % 6; j-- > 0; ) p[(uint32_t)rand() % m] = (uint8_t)(rand() & 3 ? rand() : 255);
        int r = xd_cues_read(p, m, c); some += r > 0; for (int i = 0; i < 8; i++) if (c[i].set && (c[i].at < 0 || (c[i].end && c[i].end <= c[i].at))) fails++;
        free(p);
    }
    snprintf(t, sizeof t, "F2 broken in 200000 ways: nothing outside of the file is read, %d still give a cue", some); CHECK(some > 1000, t);
}
/* ---- the song's ends, stop, seek ---- */
static struct xd_hop_info info(void) { struct xd_hop_info i; xd_hop_get(0, &i); return i; }
static void ends(void)
{
    xd_tempo(0, 0); xd_play(0, 0); rounds(30);
    CHECK(xd_hop_beats(0, 1) == XD_W_BUSY && xd_loop_auto(0, 32, 8) == XD_W_BUSY && xd_hop_cue(0, 0, 0) == XD_W_BUSY && xd_loop_exit(0, 0) == XD_W_BUSY, "E1 it stands: refused, all of them");
    play((int32_t)(FIRST + 2 * ONE)); CHECK(xd_hop_beats(0, -8) == XD_W_RANGE && xd_hop_beats(0, 300) == XD_W_RANGE && xd_hop_cue(0, 3, 0) == XD_W_RANGE && xd_hop_cue(0, 8, 0) == XD_W_RANGE && xd_loop_auto(0, 512 * 32, 8) == XD_W_RANGE && xd_loop_size(0, 1) == XD_W_BUSY && xd_loop_out(0, 8) == XD_W_BUSY && !info().waits, "E1 out of the song, a cue that is not there, a loop longer than the song: refused, nothing waits");
    fresh(); for (int k = 0; k < 6; k++) { xd_hop_beats(0, 1); rounds(12); } rounds(800); stretches(g_from); double d = g_s[g_ns - 1].d - g_s[0].d;
    snprintf(t, sizeof t, "E2 six times one beat on, 12 ms between: together %.2f beats; %d joints, fade %d, %d late", d / ONE, g_ns - 1, g_odd_most, g_late); CHECK(fabs(d - 6 * ONE) < 3 && !g_holes && g_late <= g_few, t);
    xd_loop_auto(0, 128, 8); rounds(300); int on = info().loop == 2; xd_seek(0, 900000); rounds(600); CHECK(on && info().loop == 1 && !info().waits, "E3 a seek ends the loop, and it is there to go back to");
    fresh(); int rc = xd_loop_exit(0, 8); rounds(1200); stretches(g_from); struct xd_hop_info i = info(); double b = beat(g_s[g_ns - 1].d - g_s[0].d); (void)b;
    CHECK(!rc && i.loop == 2 && g_ns >= 2 && fabs(g_s[1].first - i.in) < 1.01 && clean(), "E3 back into it: from its first frame, on the beat");
    /* out of a loop and back in when it is 1.5 to 2.1 s past its end: what is decoded after a loop's end must not run out before the joint */
    fresh(); int all = getenv("HOP_ALL") != NULL, most = 0, times = all ? 7 : 3; for (int k = 0; k < times; k++) { xd_loop_exit(0, 0); i = info(); int32_t at; for (int j = 0; j < 9000 && !(xd_where(0, &at) && at > i.out + 66000 + k * (all ? 4500 : 12000)); j++) one_round(); xd_loop_exit(0, 8); int n = g_late; rounds(700); if (g_late - n > most) most = g_late - n; }
    snprintf(t, sizeof t, "E3 out of it and back in, %d times 1.5 to 2.1 s past its end: at most %d late", times, most); CHECK(most <= g_few && !g_holes, t);
    xd_loop_exit(0, 8); rounds(300); xd_hop_cue(0, 0, 8); xd_play(0, 0); rounds(60); CHECK(!info().waits, "E4 stop: a cue that waits is forgotten"); xd_play(0, 1); rounds(300);
    fresh(); xd_loop_in(0, 8); int set = info().in_set; rounds(900); rc = xd_loop_out(0, 8); rounds(2300); stretches(g_from); i = info();
    snprintf(t, sizeof t, "E5 LOOP IN, 0.9 s later LOOP OUT: a loop of %d/32 beats from beat %.3f; %d joints, fade %d, %d late", (int)i.n32, beat(i.in), g_ns - 1, g_odd_most, g_late); CHECK(set && !rc && i.n32 == 64 && fabs(beat(i.in) - round(beat(i.in))) < 0.001 && g_ns >= 3 && clean(), t);
    fresh(); for (int k = 0; k < 6; k++) { rc = xd_loop_size(0, 0); rounds(250); } int least = info().n32, no = xd_loop_size(0, 0); rounds(1000); stretches(g_from);
    snprintf(t, sizeof t, "E6 halved down to %d/32 of a beat, and no further: %d joints, at most %d frames between two that are the song's own, %d late, %d holes", least, g_ns - 1, g_odd_most, g_late, g_holes); CHECK(least == 1 && no == XD_W_RANGE && g_ns > 40 && g_odd_most <= 560 && !g_holes && g_late <= g_few, t);
    xd_loop_exit(0, 0); rounds(300);
    /* the next press just when the window has moved to where the last one led: blocks made ahead are taken back, to before the new window's beginning if it is too near */
    play(200000); fresh(); int seen = 0; times = all ? 20 : 8; for (int k = 0; k < times; k++) {
        uint32_t was = jumps(); xd_hop_beats(0, k & 1 ? 25 : 30); for (int j = 0; j < 700 && jumps() == was; j++) one_round();
        rounds(250 + k * 120 / times); xd_hop_cue(0, 1, 0); rounds(550); seen += jumps() == was + 2;
    }
    stretches(g_from); snprintf(t, sizeof t, "E9 a hot cue 0.25 to 0.36 s after a beat jump: %d of %d both done, fade %d, %d late, %d holes", seen, times, g_odd_most, g_late, g_holes); CHECK(seen == times && clean(), t);
    /* a little back, to a place that is in the window while what the tempo engine looks back is not: after a jump far away, and 3 s back while it plays */
    int near = 0, tries = 0;
    for (int mt = 0; mt < 2; mt++) for (int k = 0; k < 6; k += all ? 1 : 3) {
        xd_tempo(0, mt * 6000); xd_master_tempo(0, mt); play(300000 + 250000 * k); if (k & 1) rounds(3500);
        int32_t low = (int32_t)xd_deck[0].from; xd_seek(0, low + 500 + 1400 * k); int j = 0, was; for (; j < 700; j++) { was = xd_deck[0].heard_turn; one_round(); if ((int)xd_deck[0].heard_turn == (int)xd_deck[0].turn && xd_deck[0].went == xd_deck[0].go_n && xd_deck[0].sounds) break; }
        (void)was; near += j < 700; tries++;
    }
    snprintf(t, sizeof t, "E11 a seek to just behind the window's beginning: %d of %d are heard within a second", near, tries); CHECK(near == tries, t);
    /* two presses that come to the same frame, the second one changes nothing in the sound: far away, and at once out of a loop that is not begun yet. With Master Tempo both joints lie where it has read to */
    int lost = 0, same = 0; g_late = g_holes = 0;
    for (int mt = 0; mt < 2; mt++) {
        xd_tempo(0, mt * 6000); xd_master_tempo(0, mt); play(200000);
        for (int k = 0; k < (all ? 12 : 5); k++) {
            int32_t v = 0; uint32_t was = jumps(); xd_hop_beats(0, k & 1 ? -40 : 41);
            for (int j = 0; j < 900 && jumps() == was; j++) one_round();
            xd_hop_lock(&xd_deck[0]); v = xd_deck[0].h.p[xd_deck[0].h.np - 1].v; xd_hop_unlock(&xd_deck[0]);
            xd_loop_auto(0, 128, 0); for (int j = 0; j < 40 && jumps() == was + 1; j++) one_round();
            xd_hop_lock(&xd_deck[0]); const struct xd_piece *q = &xd_deck[0].h.p[xd_deck[0].h.np - 1]; same += q->v == v; lost += q->v == v && q->to < 0; xd_hop_unlock(&xd_deck[0]);
            xd_loop_exit(0, 0); rounds(900);
        }
    }
    snprintf(t, sizeof t, "E10 a second press before the first joint: %d times on the same frame, %d of them without a landing; %d late, %d holes", same, lost, g_late, g_holes); CHECK(same > (all ? 5 : 1) && !lost && g_late <= g_few && !g_holes, t);
    xd_tempo(0, 0); xd_master_tempo(0, 0);
    int32_t len = (int32_t)xd_deck[0].len; play(len - 100000); fresh(); int r1 = xd_loop_auto(0, 32, 8); rounds(3000); struct xd_info s; xd_get(0, &s); int loops = s.state == XD_PLAYING; xd_loop_exit(0, 0); int end = 0; for (int k = 0; k < 40 && !end; k++) { rounds(100); xd_get(0, &s); end = s.state == XD_ENDED; } CHECK(!r1 && loops && end, "E7 a loop just before the song's end goes on; out of it the song ends");
}
/* A loop longer than the window: each time round it moves back, and what comes is a landing first */
static void long_loop(void)
{
    play(200000); xd_loop_in(0, 8); rounds(100); xd_seek(0, getenv("HOP_LONG") ? 1400000 : 800000); rounds(1500); fresh(); int rc = xd_loop_out(0, 8); struct xd_hop_info i = info(); double n = (i.out - i.in) / 44100.; rounds((int)(n * (getenv("HOP_ALL") ? 2050 : 1100))); stretches(g_from); double worst = 0;
    for (int k = 1; k < g_ns; k++) { double e = fabs(g_s[k].d - g_s[k - 1].d + (i.out - i.in)); if (e > worst) worst = e; }
    snprintf(t, sizeof t, "L1 a loop of %.1f s, longer than the window of 11.9: %d times round, to %.2f frames; fade %d, %d late, %d holes", n, g_ns - 1, worst, g_odd_most, g_late, g_holes); CHECK(!rc && n > 12 && g_ns >= (getenv("HOP_ALL") ? 3 : 2) && worst < 1.01 && clean(), t);
    xd_loop_exit(0, 0); rounds(200);
}
/* A tone: the largest step from one sample to the next, against the tone's own */
static void tone(void)
{
    g_sine = 1; make_mp3(SONG); int ok = load(); play((int32_t)(FIRST + 8.3 * ONE)); double most = 0, own = 16000 / 32768. * 2 * M_PI * 110 / 44100; fresh();
    for (int k = 0; k < 6; k++) { xd_hop_beats(0, 1 + k % 3); rounds(180); xd_hop_cue(0, k % 3, 0); rounds(180); }
    xd_loop_auto(0, 8, 8); rounds(1500); xd_loop_exit(0, 0); rounds(200);
    xd_f2 last = g_r[g_asked % REC].s[0]; for (int b = g_asked; b < g_n; b++) for (int i = 0; i < XD_BLOCK; i++) { double s = fabs(g_r[b % REC].s[i].l - last.l); if (s > most) most = s; last = g_r[b % REC].s[i]; }
    snprintf(t, sizeof t, "T1 a tone of 110 Hz at half of full scale, %d jumps and loops: the largest step is %.4f, the tone's own %.4f, a hard cut has up to 0.98; %d late", (int)jumps(), most, own, g_late); CHECK(ok && jumps() > 10 && most < own + 0.98 / 256 + 0.0005, t);
    g_sine = 0; make_mp3(SONG);
}
/* ---- commands without rest, by another thread ---- */
static volatile int g_stop; static unsigned g_seed = 7; static unsigned rnd(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 8; }
static volatile int g_places;                        /* also other places, PLAY, LOAD and tempo */
static void *hands(void *a)
{
    struct xd_info i; (void)a;
    while (!g_stop) {
        int snap = (int[]){ 0, 1, 2, 4, 8 }[rnd() % 5];
        switch (rnd() % (g_places ? 17 : 10)) {
        case 0: case 1: xd_hop_cue(0, (int)(rnd() % 8), snap); break; case 2: xd_hop_beats(0, (int)(rnd() % 33) - 16); break; case 3: xd_loop_auto(0, 1 << rnd() % 9, snap); break; case 4: xd_loop_size(0, (int)(rnd() & 1)); break;
        case 5: if (rnd() & 1) xd_loop_slip_out(0); else xd_loop_exit(0, snap); break; case 6: xd_loop_in(0, snap); break; case 7: xd_loop_out(0, snap); break; case 8: info(); break;
        case 9: { static struct xd_cue mine[8]; int c = (int)(rnd() % 8), way = (int)(rnd() % 4); if (!mine[0].set) memcpy(mine, g_cue, sizeof mine);          /* a hot cue is set where it plays, or somewhere, or deleted; at times while the jump to it is on its way */
            if (way == 3) xd_hop_cue(0, c, snap); xd_get(0, &i); mine[c] = (struct xd_cue){ .at = way ? i.pos > 0 ? i.pos : 0 : (int32_t)(rnd() % 2200000), .set = c == 0 || rnd() % 3 != 0 }; xd_hop_cues(0, mine); if (way == 1) xd_hop_cue(0, c, snap); break; }
        case 10: xd_seek(0, (int32_t)(rnd() % 2600000)); break; case 11: xd_play(0, (int)(rnd() & 1)); break; case 12: case 13: xd_play(0, 1); break; case 14: xd_tempo(0, (int32_t)(rnd() % 3) * 5000); xd_master_tempo(0, (int)(rnd() & 1)); break;
        case 15: if (rnd() % 8 == 0) { xd_load_song(0, g_path, NULL); xd_hop_song(0, g_beats, 128); xd_hop_cues(0, g_cue); } break; default: xd_get(0, &i); }
        if (!g_places) { xd_get(0, &i); if (i.state != XD_PLAYING || i.pos > 2300000) { xd_seek(0, 300000); xd_play(0, 1); } }
        usleep(rnd() % (g_places ? 20000 : 60000));
    }
    return NULL;
}
/* Hot cues that come while a small loop runs: the decoder has nothing else to do then, and they have to be made ready all the same */
static void late_cues(void)
{
    struct xd_info i; xd_tempo(0, 0); xd_load_song(0, g_path, NULL); xd_hop_song(0, g_beats, 128); until(XD_READY, 9000); xd_play(0, 1); rounds(300); xd_loop_auto(0, 32, 8); rounds(1500);
    int none = info().loop == 2 && !info().ready; xd_hop_cues(0, g_cue); fresh(); int rc = xd_hop_cue(0, 5, 8); rounds(1500); xd_get(0, &i); stretches(g_from); double e = g_ns ? g_s[g_ns - 1].d - g_s[0].d : 0; (void)e;
    int there = 0; for (int s = 1; s < g_ns; s++) if (fabs(g_s[s].first - g_cue[5].at) < 1.01) there = 1;
    CHECK(none && !rc && there && clean(), "E8 hot cues that are read while a loop of a beat runs: one is pressed at once, and it comes");
    int all = 0; xd_loop_auto(0, 32, 8); for (int k = 0; k < 60 && !all; k++) { rounds(50); all = info().ready == 0x37; } CHECK(all, "E8 in a loop the others are made ready too");
}
/* A hot cue while it stands: xd_seek and xd_play, as deckc does it. Its landing is there, so the start does not wait for the decoder */
static void from_standing(void)
{
    int most[2] = { 0, 0 }, ok = 0;
    for (int mt = 0; mt < 2; mt++) {
        xd_tempo(0, mt * 6000); xd_master_tempo(0, mt); xd_load_song(0, g_path, NULL); xd_hop_song(0, g_beats, 128); xd_hop_cues(0, g_cue); until(XD_READY, 9000); for (int k = 0; k < 90 && info().ready != 0x37; k++) rounds(100);
        for (int i = 0; i < 6; i++) if (g_cue[i].set) {
            xd_seek(0, 1000000 + 100000 * i); xd_play(0, 1); rounds(700); xd_play(0, 0); rounds(100);
            fresh(); xd_seek(0, g_cue[i].at); xd_play(0, 1); int j = 0; for (; j < 1400 && !xd_deck[0].sounds; j++) one_round();
            if (j > most[mt]) most[mt] = j;
            int f = g_n - 1; rounds(300); stretches(f); ok += g_ns == 1 && fabs(g_s[0].first - g_cue[i].at) < 70 && !g_late && !g_holes;       /* the first block comes up from silence: its numbers cannot be read */
        }
    }
    snprintf(t, sizeof t, "S1 a hot cue while it stands: heard after at most %d ms, with Master Tempo %d ms, from its own frame on, %d of 10", (int)(most[0] * 1.451), (int)(most[1] * 1.451), ok); CHECK(ok == 10, t);
    xd_tempo(0, 0); xd_master_tempo(0, 0);
}
static void without_rest(int ms)
{
    pthread_t th; xd_tempo(0, 0); play(100000); fresh(); g_stop = g_places = 0; uint32_t j = jumps(); g_where_bad = g_where_ok = 0; int from = g_n;
    pthread_create(&th, NULL, hands, NULL); rounds(ms); g_stop = 1; pthread_join(th, NULL); stretches(from);
    snprintf(t, sizeof t, "R1 %d jumps and loops at random in %d s: all sound is the song's own but fades of at most %d frames, %d late, %d holes; the place said %d times, %d wrong", (int)(jumps() - j), ms / 1000, g_odd_most, g_late, g_holes, g_where_ok, g_where_bad);
    CHECK(jumps() - j > (unsigned)ms / 500 && g_odd_most <= 800 && g_late <= g_few && g_holes <= 60 && g_where_bad <= 4 && g_where_ok > 100, t);
    xd_tempo(0, 6000); xd_master_tempo(0, 1); play(100000); fresh(); from = g_n; j = jumps(); g_stop = 0; pthread_create(&th, NULL, hands, NULL); rounds(ms); g_stop = 1; pthread_join(th, NULL); stretches(from);
    snprintf(t, sizeof t, "R1 the same at +6 %% with Master Tempo: %d jumps, fades of at most %d frames, %d late, %d holes", (int)(jumps() - j), g_odd_most, g_late, g_holes); CHECK(jumps() - j > (unsigned)ms / 1000 && g_odd_most <= 800 && g_late <= g_few && g_holes <= 400, t);
    g_places = 1; g_stop = 0; pthread_create(&th, NULL, hands, NULL); rounds(ms); g_stop = 1; pthread_join(th, NULL);
    xd_tempo(0, 0); int ok = load(); play(300000); fresh(); xd_hop_cue(0, 0, 0); rounds(500); stretches(g_from); CHECK(ok && g_ns == 2 && fabs(g_s[1].first - g_cue[0].at) < 1.01, "R2 and with places, PLAY, LOAD and tempo between: afterwards it is as it was");
}
/* SLIP LOOP: after it the song is where it would be without the loop, whatever became of the loop meanwhile. From 1/16 of a beat on */
static void slip(void)
{
    static const int V[][2] = { { 0, 0 }, { -10000, 0 }, { 0, 1 }, { -10000, 1 } };
    for (int k = 0; k < 4; k++) {
        double by[3]; int ok = 1, turns = 0; xd_tempo(0, V[k][0]); xd_master_tempo(0, V[k][1]);
        for (int how = 0; how < 3; how++) {
            play((int32_t)(FIRST + 12.3 * ONE)); fresh(); struct xd_hop_info i; int rc = xd_loop_auto(0, how == 1 ? 32 : 2, how == 1 ? 8 : 0); rounds(500); rc |= info().loop != 2;
            if (how == 1) { rc |= xd_loop_size(0, 0); rounds(400); rc |= xd_loop_size(0, 1) | xd_loop_size(0, 1); rounds(400); }
            rc |= xd_loop_slip_out(0); rounds(900); xd_hop_get(0, &i); stretches(g_from); by[how] = g_ns > 2 ? g_s[g_ns - 1].d - g_s[0].d : 9999; if (g_ns - 2 > turns) turns = g_ns - 2;
            ok &= !rc && i.loop == 1 && !g_holes && g_late <= g_few && fabs(by[how]) < (V[k][0] ? 0.41 : 0.01);
        }
        snprintf(t, sizeof t, "E14 SLIP LOOP at %+d %%%s: 1/16 beat (%d times round), 1 beat halved and doubled twice, 1/16 again: %.2f, %.2f, %.2f frames beside the song without a loop; fade %d, %d late", V[k][0] / 1000, V[k][1] ? " MT" : "", turns, by[0], by[1], by[2], g_odd_most, g_late); CHECK(ok, t);
    }
    xd_tempo(0, 0); xd_master_tempo(0, 0); play(xd_deck[0].len - 3 * XD_RATE); xd_loop_auto(0, 8, 0); rounds((int)(2.6 * XD_RATE / XD_BLOCK)); int rc = xd_loop_slip_out(0); rounds(200); CHECK(rc == XD_W_RANGE && info().loop == 1, "E14 the song would be over by now: only out of the loop");
    xd_play(0, 0); rounds(30); CHECK(xd_loop_slip_out(0) == XD_W_BUSY, "E14 it stands: no");
    play(1000000); fresh(); xd_loop_auto(0, XD_THIRD, 0); rounds(500); struct xd_hop_info h; xd_hop_get(0, &h); int third = h.n32 == XD_THIRD && abs(h.out - h.in - (int)lrint(ONE / 3)) <= 1; xd_loop_auto(0, 4, 0); rounds(400); xd_loop_auto(0, 24, 0); rounds(400); xd_hop_get(0, &h); third &= h.n32 == 24;
    xd_loop_slip_out(0); rounds(400); stretches(g_from); double by = g_s[g_ns - 1].d - g_s[0].d; snprintf(t, sizeof t, "E14 a third of a beat, then 1/8, then 3/4, other pads while one is held: %.2f frames beside the song after it", by); CHECK(third && fabs(by) < 0.01 && !g_holes, t); xd_play(0, 0); rounds(30);
    if (!getenv("HOP_ALL")) return;
    for (int cut = 0; cut < 2; cut++) {          /* the rest of the file never comes, or there is less of it than it said, and the place without the loop would lie there */
        load(); play(400000); xd_loop_auto(0, 32, 8); rounds(500); struct xd_deck *k = &xd_deck[0]; k->why = XD_W_SLOW; usleep(50000); if (cut) k->f.got = k->f.size / 3; k->d.whole = 0; k->d.nat = 950000 / k->d.spf; rounds(26 * XD_RATE / XD_BLOCK);
        int32_t to = k->h.slip_r + k->heard_v - k->h.slip_v; fresh(); rc = xd_loop_slip_out(0); rounds(900); struct xd_info x; xd_get(0, &x); stretches(g_from);
        snprintf(t, sizeof t, "E14 %s: %d, asked for frame %d; %s of the loop, it plays on at %d, %d holes", cut ? "the rest of the song never came" : "the song is shorter than it said", rc, (int)to, info().loop == 1 ? "out" : "NOT OUT", (int)x.pos, g_holes); CHECK(!rc && to > 1000000 && info().loop == 1 && x.state == XD_PLAYING && x.pos > 400000 && x.pos < 520000 && !g_holes, t);
    }
    load();
}
/* CUE is let go: it is silent at once, and it stands on the cue point to the frame, also when the new place was ready before the sound had stopped */
static void let_go(void)
{
    struct xd_info i; int at = 0, soft = 0, quiet = 0, none = 0; xd_tempo(0, 0); xd_master_tempo(0, 0); play(1300000);
    for (int n = 0; n < 8; n++) {
        xd_play(0, 1); rounds(200); for (int k = 0; k < 2000 && xd_deck[0].gain < 0.999f; k++) one_round(); int32_t was = xd_deck[0].heard; xd_play(0, 0); xd_seek(0, 777); if (n & 1) usleep(60000);
        one_round(); int k = 0; for (int j = 0; j < 40; j++) { double P = was + XD_BLOCK + j, l = xd_deck[0].now[j].l, q = xd_deck[0].now[j].r; k += q > 0 && fabs(l / q - (fmod(P, 32000) + 1) / (floor(P / 32000) + 1)) < 2; }
        soft += k == 40; if (!xd_deck[0].sounds) none++; one_round(); quiet += !xd_deck[0].sounds; usleep(30000); rounds(20); xd_get(0, &i); at += i.pos == 777 && i.state == XD_READY; xd_seek(0, 1300000); usleep(30000); rounds(20);
    }
    snprintf(t, sizeof t, "E13 stopped and put back, eight times: %d on the frame, %d times the old sound fades, %d times cut, silent after it %d times", at, soft, none, quiet); CHECK(at == 8 && soft == 8 && quiet == 8, t);
}
/* A hand that is quicker than the song: LOAD, and a hot cue or PLAY before the deck has even let go of the old one */
static void too_soon(void)
{
    struct xd_info i; int heard = 0, plays = 0, said = 0; xd_tempo(0, 0); xd_master_tempo(0, 0);
    for (int n = 0; n < 6; n++) {
        load(); play(300000); xd_load_song(0, g_path, NULL); said += xd_seek(0, 2000000) == XD_W_BUSY; said += xd_play(0, 1) == XD_W_BUSY;
        for (int k = 0; k < 700; k++) { one_round(); if (k > 8 && xd_deck[0].sounds) heard++; }
        xd_get(0, &i); plays += i.state == XD_PLAYING;
    }
    snprintf(t, sizeof t, "E12 LOAD and at once a place and PLAY, six times: %d of 12 refused, %d blocks of sound after it, the new song plays by itself %d times", said, heard, plays); CHECK(said == 12 && !heard && !plays, t);
}
/* All mods were off, the song is read again (deckc/dc_back.c): RELOOP finds the loop it had, and it is not in it by itself */
static void kept_loop(void)
{
    const int32_t in = (int32_t)(FIRST + 16 * ONE), out = (int32_t)(FIRST + 20 * ONE); load(); play(200000); int none = xd_loop_exit(0, 0) == XD_W_BUSY; xd_loop_keep(0, in, in + 10); none &= xd_loop_exit(0, 0) == XD_W_BUSY;
    xd_loop_keep(0, in, out); struct xd_hop_info i = info(); int not_in = i.loop == 1 && i.in == in && i.out == out; int rc = xd_loop_exit(0, 0); rounds(1500); i = info(); struct xd_info n; xd_get(0, &n);
    CHECK(none && not_in && rc == XD_OK && i.loop == 2 && i.in == in && i.out == out && n.pos >= in && n.pos < out, "E15 a song read again has the loop it had: RELOOP goes back into it, before that it plays on");
    xd_loop_exit(0, 0); rounds(100);
}
static void far_back(void)                       /* TRACK SEARCH back, late in a long and fast song: more beats than 8192. Here beats of 6 ms, for the song has a minute */
{
    static struct bm_beat b[9000]; for (int i = 0; i < 9000; i++) b[i] = (struct bm_beat){ .bar = (uint16_t)(i % 4 + 1), .bpm_x100 = 12800, .ms = (uint32_t)(100 + 6 * i) };
    struct xd_info i; int rc = xd_hop_song(0, b, 9000); play(52 * 44100); int far = xd_hop_beats(0, -70000), back = xd_hop_beats(0, -8500); rounds(1000); xd_get(0, &i);
    CHECK(!rc && far == XD_W_RANGE && back == XD_OK && i.pos < 6 * 44100, "M2 8500 beats back: it is there");
}
static void more(void)
{
    make_mp3(SONG); xd_start(1); CHECK(load(), "M0 an MP3 again");
    ends(); from_standing(); late_cues(); slip(); let_go(); too_soon(); kept_loop(); long_loop(); tone(); CHECK(load(), "M0 and again"); without_rest(getenv("HOP_LONG") ? 120000 : getenv("HOP_ALL") ? 15000 : 7000);
    far_back(); xd_eject(0); CHECK(until(XD_EMPTY, 3000) && !info().beats && !info().ready, "M1 EJECT: beats and cues are gone");
    xd_start(0); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000); CHECK(!__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE), "M1 off");
}
