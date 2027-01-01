/* host_decks_start.h -- ExtendRR: a start of an extra deck with a Master Tempo that is as slow to begin as the player's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the player (24 December 2026) deck 3 was stopped 0.2 to 0.3 s after PLAY, four times: "could not keep up". Included by
 * host_decks_test.c. No audio thread runs here: rounds() is it, one block each 1.45 ms, and it looks at every block.
 */
#define FEW 10                                     /* a test machine that has other work to do; the guard stops at more than 20, and it was 59 to 75 */
static int s_holes, s_heard, s_first, s_late, s_most;         /* silent blocks after the first one heard; heard; rounds until then; late; the most in a look of 250 ms */
static int64_t s_clock(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
static void rounds(int ms)
{
    static const xd_f2 none[XD_BLOCK]; int64_t t = s_clock(); struct xd_diag o;
    for (int i = 0, n = ms * 1000 / 1451; i < n; i++) {
        t_round(64); int sound = !is(xd_deck[0].now, none) && xd_deck[0].vol > 0;
        if (sound) s_heard++; else if (s_heard && xd_deck[0].play && xd_deck[0].vol > 0) s_holes++; else if (!s_heard) s_first++;
        if (i % 172 == 171 || i == n - 1) { xd_look(&o); s_late += (int)o.late; if ((int)o.late > s_most) s_most = (int)o.late; }
        t += 1451; int64_t w = t - s_clock(); if (w > 0) usleep((unsigned)w); else if (w < -20000) t = s_clock();       /* this machine stood still */
    }
}
static void fresh(void) { struct xd_diag o; xd_look(&o); s_holes = s_heard = s_first = s_late = s_most = 0; }
static void press_play(int32_t from, float vol) { xd_play(0, 0); rounds(30); fresh(); xd_volume(0, vol); xd_seek(0, from); xd_play(0, 1); }
static void readiness_frontier(void)
{
    static struct xd_deck fixture;
    struct xd_deck *k = &fixture;
    k->len = 200000; k->to = 0; k->in = XD_AHEAD; k->partial_flac = 1;
    look_ready(k); CHECK(!k->ready_ms, "L9 an advertised FLAC end is not decoded readiness while its source is incomplete");
    k->to = 4 * XD_RATE - 1;
    look_ready(k); CHECK(!k->ready_ms, "L9 one frame short of four seconds is still loading");
    k->to++;
    look_ready(k); CHECK(k->ready_ms > 0, "L9 four seconds of decoded audio make a partial FLAC ready");
    k->ready_ms = 0; k->partial_flac = 0; k->to = k->len = XD_RATE;
    look_ready(k); CHECK(k->ready_ms > 0, "L9 reaching the real end still marks a short complete FLAC ready");
    k->ready_ms = 0;
}
static void starts(void)
{
    static const int32_t V[] = { 10000, -10000, 3000, 0 }; char t[200];
    readiness_frontier();
    g_word = 1; CHECK(xd_start(1) == XD_OK && xd_ways(XD_PHONES) == XD_OK && xd_load_path(0, g_path[0]) == XD_OK, "D14 one deck, and a song"); xd_out(0, XD_PHONES);
    for (int k = 0; k < 600 && state(0) != XD_READY; k++) { t_round(64); usleep(5000); }
    g_mt_ms = 300;
    for (int k = 0; k < 4; k++) {
        xd_play(0, 0); rounds(30); xd_tempo(0, 0); xd_master_tempo(0, 0); rounds(200);
        xd_master_tempo(0, V[k] != 0); xd_tempo(0, V[k]); press_play(-30000, 0); rounds(1000); int silent = s_heard == 0; xd_volume(0, 1); rounds(1200);
        snprintf(t, sizeof t, "D14 PLAY at %+d %%, unheard until its bar: %d blocks late, at most %d in a look, %d holes", (int)V[k] / 1000, s_late, s_most, s_holes); CHECK(silent && s_heard > 500 && s_late <= FEW && s_holes <= FEW, t);
        press_play(1000, 1); rounds(1500);
        snprintf(t, sizeof t, "D14 PLAY at %+d %%, heard at once: after %d ms, %d late, %d holes in it", (int)V[k] / 1000, s_first * 1451 / 1000, s_late, s_holes); CHECK(s_heard > 300 && s_first * 1451 / 1000 < 900 && s_late <= FEW && s_holes <= FEW, t);
    }
    xd_tempo(0, 10000); xd_master_tempo(0, 1); int late = 0, tries = 0;         /* the worst of six starts, as above for one. The fault is there every time (59 to 75 late); a busy test machine is not: the best of three */
    do {
        late = 0; tries++;
        for (int k = 0; k < 6; k++) { press_play(k * 500, k & 1 ? 1 : 0); rounds(300); int l = s_late; xd_play(0, 0); rounds(30); if (s_late > l) l = s_late; if (l > late) late = l; }
    } while (late > FEW && tries < 3);
    snprintf(t, sizeof t, "D14 PLAY six times in two seconds: at most %d late in one start, try %d", late, tries); CHECK(late <= FEW, t);
    press_play(1000, 1); rounds(1200); fresh(); g_mt_stop = 1; rounds(500); g_mt_stop = 0;
    snprintf(t, sizeof t, "D14 Master Tempo stands still for 0.5 s while it plays: %d late, that counts as ever", s_late); CHECK(s_late > 100, t);
    rounds(500); g_mt_stop = 1; press_play(1000, 1); rounds(1700); g_mt_stop = 0;
    snprintf(t, sizeof t, "D14 a start that never comes: %d late, after a second it is a fault", s_late); CHECK(s_late > 100 && !s_heard, t);
    rounds(300); g_mt_ms = 0; xd_play(0, 0); rounds(30); xd_ways(0); for (int k = 0; k < 4; k++) t_round(64); CHECK(xd_start(0) == XD_OK && !g_in, "D14 off"); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
}
