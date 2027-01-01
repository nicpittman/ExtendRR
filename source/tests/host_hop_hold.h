/* host_hop_hold.h -- ExtendRR: the emergency loop of an extra deck (src/mods/decks/xd_hold.c), for tests/host_hop_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "an unexpected audio dropout during a set is not acceptable." So every sample from before the loop until after it is looked at: each says which frame
 * of the song it is, but for those of a joint, and how many of these there are is counted. With a tone the largest step between two samples is measured instead.
 */
static double g_step; static int g_silent, g_blind, g_blind_most, g_turns; static struct { long at; int32_t from, to; } g_turn[400];       /* at: samples since g_from; the last frame before, the first one after */
static int says(const xd_f2 *s, int32_t *p)
{
    const double l = s->l * 32768., r = s->r * 32768.;
    if (fabs(l - lrint(l)) > 1e-3 || fabs(r - lrint(r)) > 1e-3 || r < 1 || r > 90 || l < 1 || l > 32000) return 0;
    *p = (int32_t)((lrint(r) - 1) * 32000 + lrint(l) - 1); return 1;
}
/* everything heard since g_from: frames that follow each other are one stretch. A sample of a joint is no frame of the song, or one that does not go on */
static void look_at(void)
{
    int32_t was = -1, p, cand = -1; int blind = 0, same = 0; long n = 0; xd_f2 b = { 0, 0 }; int some = 0;
    g_step = 0; g_silent = g_blind = g_blind_most = g_turns = 0;
    for (int r = g_from; r < g_n; r++) {
        const struct rec *q = &g_r[r % REC];
        if (!q->some) { g_silent++; some = 0; n += XD_BLOCK; continue; }
        for (int i = 0; i < XD_BLOCK; i++, n++) {
            const xd_f2 *s = &q->s[i]; const double d = fabs(s->l - b.l);
            if (some && d > g_step) g_step = d;
            b = *s; some = 1;
            const int ok = says(s, &p);
            if (ok && (was < 0 || p == was + 1 + blind)) { was = p; blind = same = 0; continue; }
            blind++; g_blind++;
            if (ok && same && p == cand + 1) { same++; cand = p; } else { same = ok; cand = p; }
            if (same == 16) { if (g_turns < 400) { g_turn[g_turns].at = n - 15; g_turn[g_turns].from = was; g_turn[g_turns].to = p - 15; g_turns++; } blind -= 16; if (blind > g_blind_most) g_blind_most = blind; g_blind -= 16; was = p; blind = same = 0; }
        }
    }
}
static void hold_play(double beat, double beats)     /* from there, for so many beats */
{
    g_pace = 1451; play((int32_t)(FIRST + beat * ONE)); g_pace = 330; rounds((int)(beats * ONE / 44.1 / (1 + xd_deck[0].tempo / 100000.)));
}
static struct xd_hold_look held(void) { struct xd_hold_look o; xd_hold_on(0, &o); return o; }
static int out_of_it(int ms) { for (; ms > 0 && xd_hold_on(0, NULL); ms -= 15) rounds(15); return !xd_hold_on(0, NULL); }
/* one whole story: in, some rounds, out at the end of one */
static void story(const char *n, int beats, int rounds_, int tone)
{
    const double len = beats * ONE; const float slope = (float)(16000 / 32768. * 2 * M_PI * 110 / 44100);
    fresh(); rounds(60); int32_t r = 0; xd_where(0, &r); const int rc = xd_hold(0); rounds(30); struct xd_hold_look o = held();
    snprintf(t, sizeof t, "K1 %s: it loops, %d beats, %d ms a round", n, o.beats, o.ms); CHECK(!rc && o.beats == beats && fabs(o.ms - len / 44.1) < 8, t);
    rounds((int)(len / 44.1 * (rounds_ - .5))); const int full = (int)(xd_deck[0].in - xd_deck[0].out); CHECK(xd_hold_on(0, NULL) && full >= (int)XD_AHEAD - 2, "K1 the ring is full all the time: the song goes on from there");
    xd_hold_go(0, XD_AT_END); const int out = out_of_it((int)(len / 44.1) + 300); rounds(400); look_at();
    double worst = 0, all = 0; int joints = 0;
    /* a stretch begins after its joint: the way in has its joint behind the beginning of the round, every other one before it */
    for (int i = 0; i < g_turns; i++) { if (i) { const double e = fabs((double)(g_turn[i].at - g_turn[i - 1].at) + (i == 1 ? XD_FADE : 0) - len); if (e > worst) worst = e; } joints++; }
    all = g_turns > 1 ? (double)(g_turn[g_turns - 1].at - g_turn[0].at) + XD_FADE - (g_turns - 1) * len : 0;
    if (tone) { snprintf(t, sizeof t, "K2 %s: a tone: the largest step between two samples is %.2f times the tone's own; %d silent blocks, %d late", n, g_step / (double)slope, g_silent, g_late); CHECK(out && g_step < 2.1 * (double)slope && !g_silent && !g_late, t); return; }
    snprintf(t, sizeof t, "K2 %s: %d joints for %d rounds, none at the way out; each round to %.0f frames, all of them together to %.0f; a joint takes %d frames at most, %d silent blocks, %d late", n, joints, rounds_, worst, all, g_blind_most, g_silent, g_late);
    CHECK(out && joints == rounds_ && worst <= 66 && fabs(all) <= 34 && g_blind_most <= XD_FADE + 1 && !g_silent && !g_late, t);
    /* the last stretch runs over the loop's end into the song without a frame missing */
    const long last = g_turns ? g_turn[g_turns - 1].to + (g_n - g_from) * (long)XD_BLOCK - g_turn[g_turns - 1].at : 0; snprintf(t, sizeof t, "K3 %s: the way out: the last frame heard is %ld, the loop ended at %d; not one frame is left out or comes twice", n, last, (int)r); CHECK(last > r + 200 * 44, t); (void)r;
}
static void holds(void)
{
    g_dec_us = 200; make_mp3(SONG); xd_start(1); int ok = load(); CHECK(ok, "K0 a song is there"); if (!ok) return;
    const struct xd_hold *h = &xd_deck[0].hold;
    snprintf(t, sizeof t, "K0 kept for it: %u blocks, %.1f MB", (unsigned)h->room, (double)h->room * sizeof *h->s / 1048576); CHECK(h->room > 16 * 4 * ONE / XD_BLOCK, t);
    xd_tempo(0, 0); xd_master_tempo(0, 0);
    /* not enough yet, then as many bars as there are */
    CHECK(xd_hold(0) == XD_W_BUSY, "K4 it stands: refused");
    xd_seek(0, (int32_t)(FIRST + 4.3 * ONE)); xd_play(0, 1); rounds(500); CHECK(xd_hold(0) == XD_W_NOT_YET, "K4 right after PLAY there are no two beats yet: refused, and it says so");
    rounds(900); int rc = xd_hold(0); rounds(20); CHECK(!rc && held().beats == 2, "K4 1.4 s after PLAY: half a bar"); xd_hold_go(0, XD_AT_END); CHECK(out_of_it(1500), "K4 and out");
    hold_play(2.3, 18); story("4 bars", 16, 3, 0);
    hold_play(2.3, 34); story("8 bars", 32, 2, 0);
    hold_play(2.3, 67); story("16 bars", 64, 2, 0);
    /* its own loop stays */
    hold_play(8, 18); xd_loop_auto(0, 128, 8); rounds(3000); struct xd_hop_info a; xd_hop_get(0, &a); xd_hold(0); rounds(1000); xd_hold_go(0, XD_AT_END); ok = out_of_it(16000); rounds(300); struct xd_hop_info b; xd_hop_get(0, &b);
    CHECK(ok && a.loop == 2 && b.loop == 2 && a.in == b.in && a.out == b.out, "K5 the DJ's own loop goes on after it"); xd_loop_exit(0, 0); rounds(300);
    /* a jump before it, off the beat: it is counted all the same */
    hold_play(40, 12); xd_hop_slip(0, -30000); rounds(5000); fresh(); xd_hold(0); rounds(300); snprintf(t, sizeof t, "K5 a jump inside of it: %d beats, %d ms", held().beats, held().ms); CHECK(held().beats >= 16 && fabs(held().ms - held().beats * ONE / 44.1) < 12, t); xd_hold_go(0, XD_AT_END); CHECK(out_of_it(16000), "K5 and out");
    /* a hand wants something else: out at once, the same sound goes over into itself */
    hold_play(2.3, 34); fresh(); xd_hold(0); rounds(5000); g_from = g_n - 100; g_late = 0; CHECK(xd_hop_beats(0, 4) == XD_W_BUSY && xd_wheel(0, 1, 0, 0) == XD_W_BUSY && xd_loop_auto(0, 32, 8) == XD_W_BUSY, "K6 a jump, a loop and the wheel have to wait");
    g_pace = 1451; xd_hold_go(0, XD_NOW); xd_hold_go(0, XD_AT_END); int ms = 0; for (; ms < 2000 && xd_hold_on(0, NULL); ms += 10) rounds(10);
    rounds(300); look_at(); snprintf(t, sizeof t, "K6 out at once: after %d ms; %d places where the song does not go on frame by frame, %d silent blocks, %d late", ms, g_turns, g_silent, g_late); CHECK(ms < 400 && !g_turns && !g_silent && g_late <= 0, t);
    CHECK(!xd_hop_beats(0, 4), "K6 and now the jump is taken"); rounds(500);
    /* what ends it */
    hold_play(2.3, 18); xd_hold(0); rounds(1000); int32_t here; xd_where(0, &here); xd_play(0, 0); rounds(30); struct xd_info i; xd_get(0, &i); CHECK(!xd_hold_on(0, NULL) && i.state == XD_READY, "K7 PLAY again: it stands");
    hold_play(2.3, 18); xd_hold(0); rounds(1000); fresh(); xd_seek(0, 44100 * 20); rounds(300); xd_where(0, &here); CHECK(!xd_hold_on(0, NULL) && here > 44100 * 20 && here < 44100 * 21, "K7 another place: the loop is over, and it plays there");
    hold_play(2.3, 18); xd_hold(0); rounds(500); ok = load(); CHECK(ok && !xd_hold_on(0, NULL), "K7 another song: the loop is over");
    /* memory gets short */
    const uint32_t room = h->room; xd_hold_less(0); rounds(100); usleep(30000); CHECK(h->room == room / 2 && h->took == room / 2 && h->there == room / 2, "K8 memory is short: half of it is given back"); hold_play(2.3, 40); xd_hold(0); rounds(100); snprintf(t, sizeof t, "K8 and it loops %d beats then", held().beats); CHECK(held().beats == 32, t); xd_hold_less(0); CHECK(h->room == room / 2, "K8 not while it loops"); xd_hold_go(0, XD_NOW); out_of_it(3000);
    /* another tempo, and Master Tempo. The numbers cannot be read then: the place in the beat is asked for */
    for (int k = 0; k < 3; k++) {
        const int mt = k == 1, first = k == 2 ? 3000 : 2000, then = k == 2 ? 3000 : 5000; xd_master_tempo(0, mt); xd_tempo(0, first); hold_play(2.3, 20); fresh(); rounds(300);
        int32_t p0 = 0, p1 = 0; xd_where(0, &p0); const int n0 = g_n; xd_hold(0); rounds(1500); xd_tempo(0, then); const int n1 = g_n; rounds(4000); xd_where(0, &p1); double beats = beat(p1) - beat(p0), should = ((n1 - n0) * (1 + first / 100000.) + (g_n - n1) * (1 + then / 100000.)) * XD_BLOCK / ONE, off = beats - should; off -= round(off);
        xd_hold_go(0, XD_AT_END); ok = out_of_it(16000); rounds(300); xd_where(0, &p1); double end = beat(p1) - beat(p0) - ((n1 - n0) * (1 + first / 100000.) + (g_n - n1) * (1 + then / 100000.)) * XD_BLOCK / ONE; end -= round(end); int silent = 0; for (int r = g_from; r < g_n; r++) silent += !g_r[r % REC].some;
        snprintf(t, sizeof t, "K9 %+d %%, then %+d %%%s: in the loop %.1f ms beside the beat, after it %.1f ms; %d silent, %d late", first / 1000, then / 1000, mt ? ", Master Tempo" : "", off * 468.75, end * 468.75, silent, g_late);
        CHECK(ok && fabs(off * 468.75) < 1.6 && fabs(end * 468.75) < (then == first ? 1.6 : mt ? 14 : 8) && !silent && !g_late, t);
    }
    /* a tone: no step at any joint, not even when nothing is ready */
    g_sine = 1; make_mp3(SONG); xd_tempo(0, 0); xd_master_tempo(0, 0); ok = load(); CHECK(ok, "K10 a tone is there"); hold_play(2.3, 18); story("a tone", 16, 3, 1);
    hold_play(2.3, 18); fresh(); for (int k = 0; k < 400 && __atomic_load_n(&xd_deck[0].in, __ATOMIC_ACQUIRE) != xd_deck[0].out; k++) { xd_take_all(); struct rec *r = &g_r[g_n++ % REC]; r->some = xd_deck[0].sounds; memcpy(r->s, xd_deck[0].now, sizeof r->s); }
    rc = xd_hold(0); xd_take_all(); { struct rec *r = &g_r[g_n++ % REC]; r->some = xd_deck[0].sounds; memcpy(r->s, xd_deck[0].now, sizeof r->s); } rounds(500); look_at();
    snprintf(t, sizeof t, "K10 nothing was ready at that moment: the largest step is %.2f times the tone's own, %d silent blocks", g_step / (16000 / 32768. * 2 * M_PI * 110 / 44100), g_silent); CHECK(!rc && g_step < 2.1 * 16000 / 32768. * 2 * M_PI * 110 / 44100 && !g_silent, t);
    g_sine = 0; g_pace = 1451; g_dec_us = 1300;
    xd_start(0); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
}
