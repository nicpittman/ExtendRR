/* host_hop_test.c -- ExtendRR: host test of src/mods/decks/xd_hop*.c, xd_cues.c: an extra deck's hot cues, beat jumps and loops.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every sample that is heard says which frame of the song it is (host_hop_rig.h), so each joint is measured: where it is on the beat,
 * whether the new place begins with its own first frame, how long the fade is, whether anything in between was silent, late or wrong.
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
/* as in host_decks_test.c: the words that threads share on purpose are volatile, everything else is checked */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../src/mods/decks/xd_int.h"
#include "../src/platform/decks.h"
#include "host_hop_rig.h"

enum { SONG = 60 * 44100 };
#define ONE (60. * 44100 / 128)                      /* a beat */
#define FIRST (100 * 44.1)                           /* the first beat: 100 ms */
static double beat(double frame) { return xd_grid_beat(&xd_deck[0].h.g, frame); }
static struct bm_beat g_beats[140];
static struct xd_cue g_cue[8] = { { .at = 0, .set = 1 }, { .set = 1 }, { .set = 1 }, { .set = 0 }, { .set = 1 }, { .set = 1 } };
static char t[400]; static int g_few = 10;           /* blocks late that a busy test machine may cost */
static void song_data(void)
{
    for (int i = 0; i < 128; i++) g_beats[i] = (struct bm_beat){ .bar = (uint16_t)(i % 4 + 1), .bpm_x100 = 12800, .ms = (uint32_t)lrint(100 + i * 468.75) };
    g_cue[0].at = (int32_t)lrint(FIRST + 80 * ONE); g_cue[1].at = (int32_t)lrint(FIRST + 20.25 * ONE); g_cue[2].at = 777;
    g_cue[4].at = (int32_t)lrint(FIRST + 64 * ONE); g_cue[4].end = (int32_t)lrint(FIRST + 68 * ONE); g_cue[5].at = (int32_t)lrint(FIRST + 100 * ONE);
}
static int until(int st, int ms) { struct xd_info i; for (; ms > 0; ms -= 5) { xd_get(0, &i); if (i.state == st) return 1; one_round(); usleep(3500); } return 0; }
static int load(void)
{
    if (xd_load_song(0, g_path, NULL)) return 0;
    if (xd_hop_song(0, g_beats, 128) || xd_hop_cues(0, g_cue)) return 0;
    if (!until(XD_READY, 20000)) return 0;
    struct xd_hop_info i; for (int k = 0; k < 2000 && (xd_hop_get(0, &i), i.ready != 0x37); k++) usleep(5000);
    return i.ready == 0x37;
}
static void play(int32_t from) { xd_play(0, 0); rounds(30); xd_seek(0, from); xd_play(0, 1); rounds(900); struct xd_info i; for (int k = 0; k < 50 && (xd_get(0, &i), i.ahead < 4 * XD_RATE && xd_deck[0].to < xd_deck[0].len); k++) rounds(20); }      /* a busy test machine decodes slowly */
static int g_from, g_asked;                          /* rounds */
static void fresh(void) { g_from = g_n - 200 > 0 ? g_n - 200 : 0; g_asked = g_n; g_late = 0; }
static double ms_to(int s) { return (g_s[s].block - g_asked) * 1.451; }
static int clean(void) { return !g_holes && g_late <= g_few && g_odd_most <= 310; }

/* How far a jump may lie beside n beats, in frames: a place is a whole frame (0.5; a loop has two ends: 1). The file has whole ms, the line through its
 * first and last beat (59631.25 ms, written 59631) is 0.25 ms short after 127 beats: BESIDE a beat. And a place is read out of the sound to 0.2
 * (stretches), at another speed than its own; a jump is two of them */
#define BESIDE (0.25 / 127 * 44.1)
static void matrix(int flac, int tempo, int mt)
{
    char n[60]; snprintf(n, sizeof n, "%s %+d %%%s", flac ? "FLAC" : "MP3", tempo / 1000, mt ? " MT" : ""); double sp = 1 + tempo / 100000., read = tempo ? 0.4 : 0.01, tol = 1 + BESIDE + read;
    xd_tempo(0, tempo); xd_master_tempo(0, mt); play((int32_t)(FIRST + 8.3 * ONE));
    /* a beat jump on, and one back, soon after each other */
    fresh(); int rc = xd_hop_beats(0, 4); rounds(1000); int rc2 = xd_hop_beats(0, -8); rounds(1000); stretches(g_from);
    double j1 = g_ns == 3 ? g_s[1].d - g_s[0].d : 0, j2 = g_ns == 3 ? g_s[2].d - g_s[1].d : 0;
    snprintf(t, sizeof t, "H1 %s: +4 beats after %.0f ms is %+.2f frames, should be %+.2f; -8 beats %+.2f, should be %+.2f; fade %d, %d late, %d holes", n, g_ns > 1 ? ms_to(1) : -1, j1, 4 * ONE, j2, -8 * ONE, g_odd_most, g_late, g_holes);
    CHECK(!rc && !rc2 && g_ns == 3 && fabs(j1 - 4 * ONE) < 0.5 + 4 * BESIDE + read && fabs(j2 + 8 * ONE) < 0.5 + 8 * BESIDE + read && clean(), t);
    /* a loop of a beat with QUANTIZE, half of it, and out */
    fresh(); rc = xd_loop_auto(0, 32, 8); rounds((int)(1600 / sp)); struct xd_hop_info i; xd_hop_get(0, &i); stretches(g_from);
    int ok = !rc && i.loop == 2 && i.n32 == 32 && g_ns >= 3 && clean(); double worst = 0, sum = 0;
    for (int k = 1; k < g_ns; k++) { double e = fabs(g_s[k].d - g_s[k - 1].d + ONE); if (e > worst) worst = e; sum += g_s[k].d - g_s[k - 1].d + ONE; }
    double on = beat(i.in); on = fabs(on - round(on)) * ONE;
    snprintf(t, sizeof t, "H2 %s: a loop of 1 beat: %d times round, first after %.0f ms, each to %.2f frames, its beginning %.2f beside the beat; fade %d, %d late, %d holes", n, g_ns - 1, g_ns > 1 ? ms_to(1) : -1, worst, on, g_odd_most, g_late, g_holes);
    CHECK(ok && worst < tol && on < 2, t);
    for (int k = 1; k < g_ns && ok; k++) if (g_s[k].first > i.in + 1.5 && k > 1) ok = 0;
    fresh(); rc = xd_loop_size(0, 0); rounds((int)(2200 / sp)); xd_hop_get(0, &i); stretches(g_from); worst = 0;
    for (int k = g_ns - 3; k > 0 && k < g_ns; k++) { double e = fabs(g_s[k].d - g_s[k - 1].d + ONE / 2); if (e > worst) worst = e; }
    snprintf(t, sizeof t, "H2 %s: half of it: %d joints, each to %.2f frames; fade %d, %d late, %d holes", n, g_ns - 1, worst, g_odd_most, g_late, g_holes); CHECK(!rc && i.n32 == 16 && g_ns >= 5 && worst < tol && !g_holes && g_late <= g_few && g_odd_most <= 560, t);         /* two joints may follow each other at once */
    int32_t out = i.out; fresh(); rc = xd_loop_exit(0, 8); rounds((int)(1500 / sp)); xd_hop_get(0, &i); stretches(g_from);
    double d = g_ns ? (g_s[g_ns - 1].d - g_s[0].d) / (ONE / 2) : 9;
    snprintf(t, sizeof t, "H2 %s: out of it: on past its end, %.4f loops beside; fade %d, %d late, %d holes", n, d - round(d), g_odd_most, g_late, g_holes); CHECK(!rc && i.loop == 1 && fabs(d - round(d)) * ONE / 2 < 3 && g_s[g_ns - 1].last > out + 10000 && clean(), t);
    /* hot cues: on the beat, and at once */
    static const int CUE[] = { 0, 1, 5, 2 }; static const int SNAP[] = { 8, 8, 1, 0 };
    for (int k = 0; k < 4; k++) {
        int c = CUE[k], q = SNAP[k];
        fresh(); rc = xd_hop_cue(0, c, q); rounds(1700); stretches(g_from); int at = g_cue[c].at;
        double here = g_ns == 2 ? beat(at - g_s[1].d + g_s[0].d) : 0, off = q ? (here - beat(at)) * 8 / q : 0; off = q ? fabs(off - round(off)) * ONE * q / 8 : 0;
        snprintf(t, sizeof t, "H3 %s: hot cue %c, QUANTIZE %d/8: after %.0f ms, %.2f frames beside its beat; the first frame of the new place is the cue%+.1f; fade %d, %d late, %d holes", n, 'A' + c, q, g_ns == 2 ? ms_to(1) : -1, off, g_ns == 2 ? g_s[1].first - at : 99, g_odd_most, g_late, g_holes);
        CHECK(!rc && g_ns == 2 && off < 2 && g_s[1].first - at < (mt ? 65 : 18 * sp + 1) && g_s[1].first - at > -0.5 && clean(), t);
    }
    /* SYNC: so many frames on, or back, in one step (xd_hop_slip); two that follow at once add up */
    fresh(); rc = xd_hop_slip(0, 5678); rounds(900); rc2 = xd_hop_slip(0, -9876); rounds(900); stretches(g_from); j1 = g_ns == 3 ? g_s[1].d - g_s[0].d : 0; j2 = g_ns == 3 ? g_s[2].d - g_s[1].d : 0;
    snprintf(t, sizeof t, "H5 %s: a step of +5678 frames after %.0f ms is %+.2f, one of -9876 is %+.2f; fade %d, %d late, %d holes", n, g_ns > 1 ? ms_to(1) : -1, j1, j2, g_odd_most, g_late, g_holes);
    CHECK(!rc && !rc2 && g_ns == 3 && fabs(j1 - 5678) < 1 + read && fabs(j2 + 9876) < 1 + read && (mt || ms_to(1) < 110) && clean(), t);
    fresh(); rc = xd_hop_slip(0, 4000) | xd_hop_slip(0, 3000); rounds(900); stretches(g_from); j1 = g_ns > 1 ? g_s[g_ns - 1].d - g_s[0].d : 0; snprintf(t, sizeof t, "H5 %s: two at once: %+.2f; fade %d, %d late, %d holes", n, j1, g_odd_most, g_late, g_holes); CHECK(!rc && fabs(j1 - 7000) < 1 + 2 * read && !g_holes && g_late <= g_few, t);
    fresh(); rc = xd_loop_auto(0, 128, 8); rounds(700); int32_t in4; xd_hop_get(0, &i); in4 = i.in; int32_t out4 = i.out; rc2 = xd_hop_slip(0, -15000); rounds((int)(1500 / sp)); xd_hop_get(0, &i); stretches(g_from); d = g_ns ? (g_s[g_ns - 1].d - g_s[0].d + 15000) / (4 * ONE) : 9;
    snprintf(t, sizeof t, "H5 %s: in a loop of 4 beats: it stays in it, and is %.2f frames beside the step; fade %d, %d late, %d holes", n, (d - round(d)) * 4 * ONE, g_odd_most, g_late, g_holes); CHECK(!rc && !rc2 && i.loop == 2 && i.in == in4 && i.out == out4 && fabs(d - round(d)) * 4 * ONE < 4 && !g_holes && g_late <= g_few && g_s[g_ns - 1].last < out4 + 1.5, t); xd_loop_exit(0, 0); rounds(300);
    /* a saved loop, one beat on with the loop, and a hot cue out of it */
    fresh(); rc = xd_hop_cue(0, 4, 8); rounds((int)(4700 / sp)); xd_hop_get(0, &i); stretches(g_from); double e = g_ns >= 4 ? g_s[g_ns - 1].d - g_s[g_ns - 2].d + 4 * ONE : 99;
    if (g_ns < 3) e = 99; else e = g_s[2].d - g_s[1].d + 4 * ONE;
    snprintf(t, sizeof t, "H4 %s: a saved loop of 4 beats: goes round to %.2f frames; fade %d, %d late, %d holes", n, e, g_odd_most, g_late, g_holes); CHECK(!rc && i.loop == 2 && i.n32 == 128 && fabs(e) < tol && clean(), t);
    fresh(); rc = xd_hop_beats(0, 1); rounds((int)(2600 / sp)); xd_hop_get(0, &i); stretches(g_from);
    snprintf(t, sizeof t, "H4 %s: the loop one beat on: from beat %.3f to %.3f; %d joints, fade %d, %d late, %d holes", n, beat(i.in), beat(i.out), g_ns - 1, g_odd_most, g_late, g_holes); CHECK(!rc && fabs(beat(i.in) - 65) < 0.001 && fabs(beat(i.out) - 69) < 0.001 && clean(), t);
    xd_hop_cue(0, 2, 8); rounds(1700); xd_hop_get(0, &i); CHECK(i.loop == 1 && !i.waits, "H4 a hot cue leaves the loop");
}
static void whole_run(int flac)
{
    if (flac) make_flac(SONG); else make_mp3(SONG);
    xd_start(1); int ok = load(); CHECK(ok, flac ? "H0 a FLAC is there, with its beats and hot cues" : "H0 an MP3 is there, with its beats and hot cues");
    static const int V[] = { 0, 3000, 10000, -10000 }; const char *few = getenv("HOP_ALL") ? "0234567" : flac ? "6" : "05", *w = getenv("HOP_WHICH") ? getenv("HOP_WHICH") : few;          /* 2 minutes, not 6 */
    for (int k = 0; ok && k < 4; k++) for (int mt = 0; mt < (V[k] ? 2 : 1); mt++) if (strchr(w, '0' + k * 2 + mt)) matrix(flac, V[k], mt);
    xd_start(0); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
    CHECK(!__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE), "H0 off again");
}
#include "host_hop_more.h"
#include "host_hop_hold.h"
int main(void)
{
    snprintf(g_path, sizeof g_path, "/tmp/xd_hop_%d", (int)getpid()); song_data();
    grids(); cue_files();
    if (getenv("HOP_HOLD")) { holds(); unlink(g_path); RESULT(); }          /* that part alone */
    if (!getenv("HOP_MORE")) { whole_run(0); whole_run(1); }
    if (!getenv("HOP_WHICH")) { more(); holds(); }
    unlink(g_path);
    RESULT();
}
#endif
