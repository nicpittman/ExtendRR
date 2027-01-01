/* host_hand_test.c -- ExtendRR: host test of src/mods/decks/xd_hand.c: the hand on the record of an extra deck.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every sample says which frame of the song it is (host_hop_rig.h): left through right gives the place, however quiet it is made. So what is
 * heard is measured: when it stands, how fast and which way it runs, whether anything is missing or jumps.
 */
#if !defined(__ARM_NEON)
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: the extra decks' code is for ARM with NEON)\n"); return 0; }
#else
#include <arm_neon.h>
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../third_party/dr_libs/dr_flac.h"
#include "host.h"
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../src/mods/decks/xd_int.h"
#include "../src/platform/decks.h"
#include "host_hop_rig.h"

enum { SONG = 60 * 44100 };
static char t[400]; static int g_few = 10;       /* blocks a busy test machine may cost */
static struct xd_deck *const K = &xd_deck[0];
static int until(int st, int ms) { struct xd_info i; for (; ms > 0; ms -= 5) { xd_get(0, &i); if (i.state == st) return 1; one_round(); usleep(3500); } return 0; }
static void play(int32_t from) { struct xd_info i; xd_play(0, 0); rounds(30); xd_seek(0, from); xd_play(0, 1); rounds(700); for (int k = 0; k < 50 && (xd_get(0, &i), i.ahead < 4 * XD_RATE && K->to < K->len); k++) rounds(20); }
/* The place of sample s, counted from round `from`; -1 = silent there, or at a joint of the numbers */
static double spot(int s)
{
    const struct rec *r = &g_r[(s / XD_BLOCK) % REC]; xd_f2 x = r->s[s % XD_BLOCK]; int32_t near = r->v;
    if (!r->some || (fabsf(x.l) < 1e-7f && fabsf(x.r) < 1e-7f)) return -1;
    int q = near / 32000, m = near % 32000;
    if (m < 700 || m > 31300) return -2;
    return q * 32000. + (double)x.l / x.r * (q + 1) - 1;
}
/* what was heard in the rounds a .. b: silent blocks, the largest step between two samples, how far it went, both ways */
static struct { int quiet, seen; double step, first, last, least, most; } W;
static void heard(int a, int b)
{
    double was = -1; memset(&W, 0, sizeof W); W.least = 1e9; W.most = -1;
    for (int r = a; r < b; r++) W.quiet += !g_r[r % REC].some;
    for (int s = a * XD_BLOCK; s < b * XD_BLOCK; s++) {
        double p = spot(s);
        if (p >= 0 && was >= 0 && fabs(p - was) > W.step) W.step = fabs(p - was);
        if (p >= 0) { if (!W.seen) W.first = p; W.last = p; W.seen++; if (p < W.least) W.least = p; if (p > W.most) W.most = p; }
        was = p;
    }
}
static double speed(int r) { double a = spot(r * XD_BLOCK), b = spot(r * XD_BLOCK + 63); return a < 0 || b < 0 ? 0 : (b - a) / 63; }
/* turned at this speed for so long, an order every 3 ms as the wheel gives them */
static void turn(float v, int ms) { for (int i = 0; i < ms * 1000 / 2902; i++) { xd_wheel(0, 1, v, 0); one_round(); one_round(); } }
static void way(int mt, int tempo)
{
    char n[40]; snprintf(n, sizeof n, "%+d %%%s", tempo / 1000, mt ? " MT" : ""); double song = 1 + tempo / 100000.;
    xd_tempo(0, tempo); xd_master_tempo(0, mt); play(20 * 44100 + 1000); g_late = 0;
    int a = g_n; xd_wheel(0, 1, 0, 0); rounds(200); int still = g_n; for (int r = a; r < g_n; r++) if (g_r[r].v == g_r[g_n - 1].v) { still = r; break; }
    heard(a, still); snprintf(t, sizeof t, "W1 %s: a hand on it: it stands after %.0f ms, no step on the way there (%.1f frames)", n, (still - a) * 1.451, W.step); CHECK((still - a) * 1.451 < 40 && W.step < 1.6 * song + (mt ? 200 : 0), t);
    int32_t at = g_r[g_n - 1].v; a = g_n; turn(-1, 1000); int b = g_n; rounds(1); heard(a + 30, b);
    snprintf(t, sizeof t, "W2 %s: back for a second: %d frames, evenly (%.2f a sample), %d blocks missing", n, g_r[b - 1].v - at, W.step, W.quiet);
    CHECK(abs(g_r[b - 1].v - at + 44100) < 2500 && W.step < 1.3 && W.quiet <= g_few, t);
    a = g_n; turn(2, 600); b = g_n; heard(a + 30, b); double sp = speed(b - 1);
    snprintf(t, sizeof t, "W3 %s: on, twice as fast: %.2f, %.2f a sample at most, %d blocks missing", n, sp, W.step, W.quiet); CHECK((sp == 0 || fabs(sp - 2) < 0.05) && W.step < 2.3 && W.quiet <= g_few, t);
    xd_wheel(0, 1, 0, 0); rounds(60); a = g_n; xd_wheel(0, 0, 0, 330); rounds(500); b = g_n; int full = 0; for (int r = a; r < b && !full; r++) if (g_r[r].v && speed(r) >= 0.98 * song) full = r;
    snprintf(t, sizeof t, "W4 %s: let go: at the song's speed after %.0f ms (330 asked for)", n, (full - a) * 1.451); CHECK(full && fabs((full - a) * 1.451 - 330) < 50, t);
    a = g_n; rounds(1500); heard(a, g_n); const struct xd_block *e = &K->ring[(__atomic_load_n(&K->in, __ATOMIC_ACQUIRE) - 1) % XD_AHEAD];      /* the last one that is finished */
    snprintf(t, sizeof t, "W5 %s: and on: ring full again (%u), %s, %d blocks missing, %d late, leads %d", n, K->in - K->out, e->plain ? "plain" : "Master Tempo", W.quiet, g_late, xd_wheel_leads(0));
    CHECK(K->in - K->out > 80 && e->plain == !(mt && tempo) && W.quiet <= g_few && g_late <= g_few && !xd_wheel_leads(0) && K->w.on == 0, t);
}
static void far(void)
{
    xd_tempo(0, 0); xd_master_tempo(0, 0); play(30 * 44100); int a = g_n; turn(-2, 6000); int quiet = 0; for (int r = a + 30; r < g_n; r++) { int s = r * XD_BLOCK; quiet += spot(s) == -1; }
    int32_t went = g_r[a].v - g_r[g_n - 1].v; snprintf(t, sizeof t, "W6 back at twice the speed for 6 s: %.1f s of the song, %.0f ms of it silent", went / 44100., quiet * 1.451); CHECK(went > 11.2 * 44100 && quiet * 1.451 < 150, t);
    a = g_n; turn(1, 2000); heard(a + 30, g_n); snprintf(t, sizeof t, "W6 and on again: %.1f s, %.2f a sample, %d missing", (g_r[g_n - 1].v - g_r[a].v) / 44100., W.step, W.quiet); CHECK(g_r[g_n - 1].v - g_r[a].v > 1.8 * 44100 && /* on a slow machine 40 blocks wait: they still run back */ W.step < 1.4 && W.quiet <= g_few, t);
    xd_wheel(0, 0, 0, 0); rounds(1200); a = g_n - 300; heard(a, g_n); CHECK(!W.quiet && K->in - K->out > 80 && !xd_wheel_leads(0), "W6 let go: it plays on, nothing missing");
    play(44100); turn(-4, 700); int32_t v = g_r[g_n - 1].v; snprintf(t, sizeof t, "W7 into the song's beginning: it stands at frame %d", v); CHECK(v >= 0 && v < 700, t);
    xd_wheel(0, 0, 0, 100); rounds(800); xd_play(0, 0); rounds(20); CHECK(K->heard > 15000, "W7 let go: it plays from there");
    play(SONG - 3 * 44100); turn(8, 1000); int st = K->play; xd_wheel(0, 0, 0, 0); rounds(500); struct xd_info i; xd_get(0, &i); snprintf(t, sizeof t, "W8 over its end: it stands there with the hand on (%d), and has ended once it is let go (%d)", st, i.state); CHECK(st && i.state == XD_ENDED, t);
    CHECK(xd_wheel(0, 1, 1, 0) == XD_W_BUSY && !xd_wheel_leads(0), "W9 it stands: the wheel does not lead");
    play(10 * 44100); xd_wheel(0, 1, 0, 0); rounds(100); xd_play(0, 0); rounds(100); int off = !xd_wheel_leads(0); xd_play(0, 1); rounds(400); a = g_n - 100; heard(a, g_n); CHECK(off && !W.quiet && fabs(speed(g_n - 1) - 1) < 0.05, "W9 PLAY with the hand on: it stops, and starts as ever");
    play(10 * 44100); xd_wheel(0, 1, 0, 0); rounds(100); xd_seek(0, 25 * 44100); rounds(300); v = g_r[g_n - 1].v; CHECK(abs(v - 25 * 44100) < 200 && xd_wheel_leads(0), "W10 a hot cue under the hand: it stands there"); xd_wheel(0, 0, 0, 0); rounds(900); a = g_n - 100; heard(a, g_n); CHECK(!W.quiet && fabs(speed(g_n - 1) - 1) < 0.05, "W10 let go: it plays from there");
}
static unsigned g_seed = 7; static unsigned rnd(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 16 & 0x7fff; }
static void wild(int n)                          /* whatever a hand can do, on every machine check there is */
{
    int bad = 0; struct xd_info i;
    for (int k = 0; k < n; k++) {
        switch (rnd() % 10) {
        case 0: case 1: case 2: case 3: xd_wheel(0, 1, (float)(int)(rnd() % 1600 - 800) / 100.f, (int)(rnd() % 3) * 100); break;
        case 4: case 5: xd_wheel(0, 0, 0, (int)(rnd() % 3) * 150); break;
        case 6: xd_seek(0, (int32_t)(rnd() * 80u)); break;
        case 7: xd_play(0, rnd() % 3 != 0); break;
        case 8: xd_tempo(0, (int32_t)(rnd() % 20000) - 10000); xd_master_tempo(0, rnd() % 2); break;
        default: if (rnd() % 2) xd_loop_auto(0, 32 << rnd() % 4, 0); else xd_loop_exit(0, 0);
        }
        rounds((int)(rnd() % 120));
        if (K->from > K->to || K->to - K->from > XD_WIN || K->in - K->out > XD_AHEAD) bad++;
    }
    xd_tempo(0, 0); xd_master_tempo(0, 0); xd_loop_exit(0, 0); xd_wheel(0, 0, 0, 0); xd_seek(0, 15 * 44100); xd_play(0, 1); rounds(1500); xd_get(0, &i); int a = g_n - 100; heard(a, g_n);
    snprintf(t, sizeof t, "W11 %d things at random: the window and the ring hold (%d not), and afterwards it plays as ever", n, bad); CHECK(!bad && i.state == XD_PLAYING && !W.quiet && fabs(speed(g_n - 1) - 1) < 0.05, t);
}
int main(int argc, char **argv)
{
    snprintf(g_path, sizeof g_path, "/tmp/xrr_hand_%d.song", (int)getpid());
    if (getenv("SLOW_TEST")) g_few = 60;
    make_mp3(SONG);
    int ok = xd_start(1) == XD_OK && xd_load_song(0, g_path, NULL) == XD_OK && until(XD_READY, 20000); CHECK(ok, "W0 the song is there");
    if (ok) { way(0, 0); way(0, 6000); way(1, 6000); far(); wild(argc > 1 ? atoi(argv[1]) : 120); }
    xd_start(0); usleep(100000); unlink(g_path);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
#endif
