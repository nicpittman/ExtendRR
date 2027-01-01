/* host_catch_test.c -- ExtendRR: CATCH (src/mods/samples/ctc_*.c, catch.c): what is caught, how it goes on, and that it stays in time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in is two decks that make sound: a click on every beat, a louder one on a bar's first, on a tone of their own. A block at a time
 * they play, the pads' small thread has its turn every 17 blocks, and what CATCH adds to a silent master is looked at. ctc_room.c is
 * not in here (it reads the player): the test says itself where the decks are.
 */
#ifdef __ARM_NEON
#include <arm_neon.h>                                               /* before host.h, which makes the words of the player as wide as here */
#endif
#include "host.h"
#include "../src/platform/peek.h"
#include "../src/platform/input.h"

static uintptr_t t_word = 7;
#undef MIXCH_CODE
#define MIXCH_CODE { (uintptr_t)&t_word, 7 }
#undef MIXCH_ROUTE
#undef ROUTE_SOUND
#undef A_PE_GETPOS
#undef A_PE_ISPLAY
static uintptr_t t_route[2]; static struct { uintptr_t none, sound; } t_way[2];
#define MIXCH_ROUTE ((uintptr_t)t_route)
#define ROUTE_SOUND sizeof(uintptr_t)
static long t_getpos(void *e, int ch); static long t_isplay(void *e, int ch);
#define A_PE_GETPOS ((uintptr_t)t_getpos)
#define A_PE_ISPLAY ((uintptr_t)t_isplay)
int rrp_peek(uint32_t a, void *to, size_t n) { memcpy(to, (const void *)a, n); return 0; }
static int t_run; void xrr_master_run(int slot, int on) { (void)slot; t_run = on; }
static const char *t_lows = "full"; int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "catch_lows")) return 0; snprintf(o, n, "%s", t_lows); return 1; }
int xrr_cfg_on(const char *k, int def) { (void)k; return def; }
#include "../src/mods/samples/smp_int.h"
struct smp_pad smp_pad[SMP_PADS]; int smp_folder(void) { return SMP_NO_FILE; }
#include "../src/mods/samples/ctc_cut.c"
#undef JUMP
#undef NEAR
#include "../src/core/xrr_span.h"
static void (*t_between)(void);                                     /* once: another thread's turn, while the sound thread is in the middle of its block */
static long t_span_clock(void) { void (*f)(void) = t_between; t_between = NULL; if (f) f(); return xrr_span_clock(); }
#define xrr_span_clock t_span_clock
#include "../src/mods/samples/ctc_sound.c"
#undef xrr_span_clock
#undef GET
#undef SET
#undef CEIL
#include "../src/mods/samples/catch.c"

/* ---- two decks ---- */
static struct { double pos, bpm, speed, tone; int plays, grid; double level, late, loop_from, loop_to; } D[2];      /* pos: the frame of the song that is heard at the next block's beginning; loop_from/to: a deck loop, 0 = none */
static int t_ref = -1, t_no_lows, t_n; static float t_snd[2][128], lr[128];
static double beat_of(int d) { return 60 * 44100 / D[d].bpm; }
static double at_beat(int d) { return D[d].pos / beat_of(d); }
static long t_getpos(void *e, int d) { (void)e; return (long)(D[d].pos + D[d].late); }                      /* asked after the block was made: already the next one's */
static long t_isplay(void *e, int d) { (void)e; return D[d].plays; }
static float sound(int d, double pos)
{
    double b = beat_of(d), k = floor(pos / b), in = pos - k * b;
    float click = in < 200 ? (float)(((long)k & 3 ? 0.4 : 0.8) * exp(-in / 40)) : 0;
    return (float)D[d].level * (click + (D[d].tone > 0 ? 0.15f * (float)sin(pos * D[d].tone) : 0));
}
int ctc_room_known(void) { return 1; } int ctc_room_cut(void) { return t_no_lows; }
int ctc_room_deck(int d) { return !D[d].plays ? CTC_D_STANDS : D[d].grid ? CTC_D_PLAYS : CTC_D_NO_GRID; }
float ctc_room_level(int d) { (void)d; return STRIP_GAIN; }
void ctc_room_look(void)
{
    struct ctc_room r = { .ref = t_ref, .lows = !t_no_lows };
    for (int d = 0; d < 2; d++) r.l[d] = (struct ctc_line){ .pos = floor(D[d].pos / beat_of(d)) * beat_of(d), .beat = floor(D[d].pos / beat_of(d)), .each = 1 / beat_of(d), .rate = D[d].speed / beat_of(d), .speed = D[d].speed, .late = D[d].late, .engine = 1, .ok = D[d].grid };
    ctc_sound_room(&r);
}
static float *g_rec; static long g_got, g_room;                         /* what came out, if somebody wants it */
static void play(int blocks)
{
    while (blocks--) {
        for (int d = 0; d < 2; d++) {
            if (D[d].loop_to > D[d].loop_from && D[d].pos >= D[d].loop_to) {
                double n = D[d].loop_to - D[d].loop_from;
                D[d].pos = D[d].loop_from + fmod(D[d].pos - D[d].loop_from, n);
            }
            for (int i = 0; i < 64; i++) t_snd[d][2 * i] = t_snd[d][2 * i + 1] = D[d].plays ? sound(d, D[d].pos + i * D[d].speed) : 0;
            if (D[d].plays) D[d].pos += 64 * D[d].speed;
        }
        memset(lr, 0, sizeof lr); ctc_mix(lr, 64, 1);
        for (int i = 0; g_rec && i < 64 && g_got < g_room; i++) g_rec[g_got++] = lr[2 * i];
        if (++t_n % 17 == 0) ctc_turn(1);
    }
}
static void bars_of(int d, double bars) { play((int)(bars * 4 * beat_of(d) / D[d].speed / 64)); }
static void to_beat(int d, double in) { while (fmod(at_beat(d), 4) > in) play(1); while (fmod(at_beat(d), 4) < in) play(1); }       /* on until this place in the bar */
static void tap(int p, int shift) { ctc_press(p, shift); ctc_let_go(p); }
static const struct ctc_loop *loop(int p) { return ctc_loops[p]; }
static void fresh(void) { for (int p = 0; p < 8; p++) { ctc_sound_want(p, 0, 1); } play(40); for (int p = 0; p < 8; p++) if (loop(p)) tap(p, 1); later(20000); play(40); later(2000); play(40); D[0] = D[1] = (typeof(D[0])){ .bpm = 120, .speed = 1, .grid = 1, .level = 0.5, .tone = 0.05 }; t_ref = -1; g_rec = NULL; g_bars = 4; }
static void record(long n) { static float buf[9000000]; g_rec = buf; g_got = 0; g_room = n < 9000000 ? n : 9000000; }
/* the loudest frame near `want`: a click's first; -1 = nothing there */
static long click(double want) { long a = (long)want - 1500, m = -1; float top = 0.03f; for (long i = a < 0 ? 0 : a; i < a + 3000 && i < g_got; i++) if (fabsf(g_rec[i]) > top) { top = fabsf(g_rec[i]); m = i; } return m; }
/* the frame of the first click after frame a, or -1 */
static long onset(long a) { for (long i = a + 1; i < g_got; i++) if (fabsf(g_rec[i]) > 0.03f && fabsf(g_rec[i]) > 3 * fabsf(g_rec[i - 1]) + 0.01f) return i; return -1; }

static void test_cut(void)
{
    fresh(); D[0].plays = 1; t_ref = 0; bars_of(0, 6); to_beat(0, 1.3);
    double end = floor(at_beat(0) / 4) * 4; tap(0, 0); play(20);
    const struct ctc_loop *l = loop(0);
    CHECK(l && l->bars == 4 && l->deck == 0 && abs(l->len - (int)(16 * beat_of(0))) <= 1, "K1 one press: the last four whole bars");
    if (!l) return;
    int first = 0; while (first < 400 && l->pcm[2 * first] < 6000) first++;
    printf("  a loop of %d frames for %.1f, its first click at frame %d\n", l->len, 16 * beat_of(0), first);
    CHECK(first <= 2 && ctc_fresh(0), "K2 cut on the bar's first beat");
    (void)end;
    float most = 0; for (int i = 0; i < 400; i++) { play(1); for (int k = 0; k < 128; k++) most = fmaxf(most, fabsf(lr[k])); }
    CHECK(most == 0, "K3 caught and not started: nothing is added to the music, not one bit");
    to_beat(0, 3.7); double line = floor(at_beat(0) / 4) * 4 + 4; tap(1, 0); play(20);
    CHECK(!loop(1) && ctc_pad(1, NULL) == CTC_P_WORKS, "K4 pressed just before a bar's end: it waits for it");
    play(200); CHECK(loop(1) && loop(1)->bars == 4 && at_beat(0) > line, "K5 and that bar is in it");
    fresh(); D[0].plays = 1; bars_of(0, 2.5); tap(0, 0); play(20); CHECK(loop(0) && loop(0)->bars == 2, "K6 only two and a half bars were played: it takes two");
    fresh(); D[0].plays = 1; bars_of(0, 0.4); tap(0, 0); play(20); CHECK(!loop(0) && ctc_pad_says(0) && !strcmp(ctc_pad_says(0), "PLAY ONE BAR FIRST"), "K7 not one whole bar: nothing, and it says so");
    fresh(); tap(4, 0); play(20); CHECK(!loop(4) && ctc_pad_says(4) && !strcmp(ctc_pad_says(4), "DECK NOT PLAYING"), "K8 the deck stands: the same");
    fresh(); D[0].plays = 1; D[0].grid = 0; bars_of(0, 6); tap(0, 0); play(20); CHECK(!loop(0) && ctc_pad_says(0) && !strcmp(ctc_pad_says(0), "NO BEAT GRID"), "K9 a song without beats: the same");
    fresh(); D[0].plays = 1; bars_of(0, 3); D[0].pos -= 8 * beat_of(0); bars_of(0, 3.5); tap(0, 0); play(20); CHECK(loop(0) && loop(0)->bars == 4, "K10 a jump of whole bars is in time and may be in it");
    fresh(); D[0].plays = 1; bars_of(0, 4); D[0].pos += 0.4 * beat_of(0); play(10); bars_of(0, 2.7); tap(0, 0); play(20); CHECK(loop(0) && loop(0)->bars == 1, "K11 a jump out of time is not: one whole bar since then");
    fresh(); D[0].plays = 1; D[0].speed = 1.06; D[0].late = 70; bars_of(0, 6); tap(0, 0); play(20); CHECK(loop(0) && fabs(loop(0)->beat - beat_of(0) / 1.06) < 0.5, "K12 6 % faster: a beat as it was heard");
}
static void test_live(void)                     /* another length while it plays */
{
    fresh(); D[0].plays = 1; D[0].tone = 0; t_ref = 0; bars_of(0, 5.3); tap(0, 0); play(20); to_beat(0, 1.6); ctc_press(0, 0); play(400);
    record(200000); double was = D[0].pos; play(300); ctc_beat_key(0, RRP_OP_DOWN); ctc_beat_key(0, RRP_OP_UP); play(700); ctc_beat_key(0, RRP_OP_DOWN); ctc_beat_key(0, RRP_OP_UP); play(2000); ctc_let_go(0);
    int bad = 0, n = 0; for (double b = ceil(was / beat_of(0)); b * beat_of(0) - was < g_got - 2000; b++, n++) { double want = b * beat_of(0) - was; long i = click(want); if (i < 0 || fabs(i - want) > 4) bad++; }
    printf("  %d beats while its length changed twice, %d of them missing or off\n", n, bad); CHECK(loop(0) && loop(0)->bars == 1 && !bad && n > 6 && ctc_bars() == 1, "L7 BEAT < while it plays: 4, 2, 1 bars, and every beat is there");
    later(60000); play(3000); ctc_press(0, 0); ctc_let_go(0); play(40);
}
static void test_length(void)
{
    fresh(); D[0].plays = 1; bars_of(0, 11); to_beat(0, 1);
    CHECK(!ctc_beat_key(1, RRP_OP_DOWN) && !ctc_beat_key(1, RRP_OP_UP) && ctc_bars() == 4, "L1 no pad held: BEAT < > are not ours");
    ctc_press(2, 0); play(20); int is = ctc_beat_key(1, RRP_OP_DOWN) && ctc_beat_key(1, RRP_OP_UP); play(20);
    CHECK(is && loop(2) && loop(2)->bars == 8, "L2 the pad held and BEAT >: eight bars");
    int16_t a = loop(2) ? loop(2)->pcm[2 * (loop(2)->len / 2) + 1] : 0;
    for (int i = 0; i < 2; i++) { ctc_beat_key(0, RRP_OP_DOWN); ctc_beat_key(0, RRP_OP_UP); } play(20); ctc_let_go(2);
    CHECK(loop(2) && loop(2)->bars == 2 && ctc_bars() == 2 && abs(a) < 32767, "L3 BEAT < twice: two, and the next pad too");
    tap(3, 0); play(20); CHECK(loop(3) && loop(3)->bars == 2, "L4 the next pad");
    tap(3, 1); play(20); int gone = !loop(3) && ctc_undo(3); tap(3, 1); play(20); CHECK(gone && loop(3), "L5 SHIFT and the pad: empty; again: back");
    tap(3, 1); play(20); later(11000); play(20); tap(3, 1); play(20); CHECK(!loop(3) && !ctc_undo(3), "L6 after ten seconds it is gone");
}
/* a loop caught from a song of `from` BPM, over 64 bars of another one at `to` BPM */
static void test_time(double from, double to, double speed, const char *say)
{
    fresh(); D[0].bpm = from; D[0].plays = 1; D[0].tone = 0; t_ref = 0; bars_of(0, 5.3); tap(0, 0); play(20);
    D[0].plays = 0; D[1].plays = 1; D[1].bpm = to; D[1].speed = speed; D[1].level = 0; D[1].pos = 777; t_ref = 1; play(700);
    double every = beat_of(1) / speed; to_beat(1, 0.1); double was = D[1].pos; tap(0, 0); record((long)(64 * 4 * every) + 40000); bars_of(1, 65);
    long bad = 0, n = 0, silent = 0; double worst = 0, lo = 0, hi = 0;
    for (double b = floor(was / beat_of(1)) + 4; b < was / beat_of(1) + 256; b++) {
        double want = (b * beat_of(1) - was) / speed; long i = click(want);
        if (i < 0) { bad++; continue; }
        double off = i - want; n++; if (fabs(off) > fabs(worst)) worst = off;
        if (b < was / beat_of(1) + 20) lo += off / 16; if (b >= was / beat_of(1) + 240) hi += off / 16;
    }
    for (long i = 0; i < 2000; i++) silent += g_rec[i] == 0;
    printf("  %s: %ld beats, worst %.1f frames, at the beginning %.1f, at the end %.1f, %ld missing\n", say, n, worst, lo, hi, bad);
    CHECK(!bad && n > 245 && fabs(worst) < 45 && fabs(hi - lo) < 15, say);
}
/* A deck loop: catching just before it begins again still knows the speed on both sides of the jump */
static void test_loop_catch(void)
{
    fresh(); D[0].plays = 1; D[0].tone = 0; t_ref = 0;
    D[0].loop_from = 0; D[0].loop_to = 4 * beat_of(0);
    bars_of(0, 5.3); to_beat(0, 3.7); tap(0, 0); play(200);
    const struct ctc_loop *l = loop(0);
    printf("  a press at %.2f beats of a 4 beat deck loop: %s\n", fmod(at_beat(0), 4), l ? "caught" : ctc_pad_says(0));
    CHECK(l && l->bars > 0 && l->deck == 0, "K13 a deck loop's last bars are caught across its jump");
}
/* A roll of the last half, quarter or three quarters of a beat: the clock of a sounding loop must not jump after it.
 * At 100 BPM one such piece lasts 103 to 310 blocks, longer than CLK_STAYS (96), so the old clock snapped to the rolled-back
 * place once every piece and the voice lost or moved beats. One whole beat of a steady difference is what a real jump gets. */
static void roll_clock(double part, const char *say)
{
    const double each = 100.0 / (60 * 44100);                   /* beats of one frame at 100 BPM */
    struct ctc_clock c = { 0 };
    double is = 0, worst = 0;
    for (int i = 0; i < 200; i++) { double dq; ctc_clock_run(&c, 64, is, each, 0, &dq); is += 64 * each; }
    double end = is, at = end - part;
    long blocks = (long)(8 / (64 * each));
    for (long i = 0; i < blocks; i++) {
        double was = c.q, dq; ctc_clock_run(&c, 64, at, each, 0, &dq);
        double off = fabs((c.q - was) - 64 * each);
        if (off > worst) worst = off;
        at += 64 * each; while (at >= end) at -= part;
    }
    printf("  a %.2f beat roll: the clock's worst step away from its own speed is %.3f frames\n",
           part, worst * 60 * 44100 / 100.0);
    CHECK(worst * 60 * 44100 / 100.0 < 20, say);
}
static void roll_heard(double part, const char *say);
static void test_rolls(void)
{
    roll_clock(0.5, "R1 a roll of the last 1/2 beat: the clock stays where it was");
    roll_clock(0.25, "R2 a roll of the last 1/4 beat: the clock stays where it was");
    roll_clock(0.75, "R3 a roll of the last 3/4 beat: the clock stays where it was");
    roll_heard(0.5, "R4 a sounding loop over a 1/2 beat roll: every beat in its place");
    roll_heard(0.25, "R5 a sounding loop over a 1/4 beat roll: every beat in its place");
    roll_heard(0.75, "R6 a sounding loop over a 3/4 beat roll: every beat in its place");
}
/* The same rolls with a caught loop sounding: every beat of the loop must be in the recording, in its old place */
static void roll_heard(double part, const char *say)
{
    fresh(); D[0].bpm = 100; D[0].plays = 1; D[0].tone = 0; D[0].level = 1; t_ref = 0;
    bars_of(0, 5.3); tap(0, 0); play(20);
    const struct ctc_loop *l = loop(0);
    if (!l) { CHECK(0, say); return; }
    to_beat(0, 0.1); tap(0, 0); play(10);
    double beat = beat_of(0), was = D[0].pos; long normal = 100, roll = (long)(8 * beat / 64) + 1;
    record(normal * 64 + roll * 64 + 40000); play(normal);
    long at0 = g_got; double end = D[0].pos;
    D[0].loop_from = end - part * beat; D[0].loop_to = end;                   /* the last part of a beat again and again */
    play(roll); D[0].loop_from = D[0].loop_to = 0;
    long bad = 0, n = 0; double worst = 0;
    for (double b = floor(was / beat) + 1; ; b++) {
        double want = b * beat - was;
        if (want < at0 + beat) continue;
        if (want > at0 + roll * 64 - 1500) break;
        long i = click(want); n++;
        if (i < 0) { bad++; continue; }
        double off = i - want; if (fabs(off) > fabs(worst)) worst = off;
        if (fabs(off) > 100) bad++;
    }
    printf("  a caught loop over a %.2f beat roll: %ld beats, %ld missing or off, worst %.1f frames\n", part, n, bad, worst);
    CHECK(n >= 6 && !bad, say);
}
static void test_eager_end(void)
{
    fresh(); D[0].plays = 1; bars_of(0, 5.3); tap(0, 0); tap(0, 0);
    CHECK(ctc_pad(0, NULL) == CTC_P_WORKS, "E1 pressed twice while it waits: the second is eager");
    ctc_end_all(); play(200);
    CHECK(loop(0) && !ctc_sound_wants(0) && ctc_sound_is(0, NULL) == CTC_SILENT,
          "E2 SHIFT and HOT CUE while it waits: the caught loop stays silent");
}
static float steepest(long a, long b) { float m = 0; for (long i = a + 1; i < b; i++) m = fmaxf(m, fabsf(g_rec[i] - g_rec[i - 1])); return m; }
static void test_sound(void)
{
    fresh(); D[0].plays = 1; D[0].level = 1; t_ref = 0; bars_of(0, 5.3); tap(0, 0); play(20); D[0].plays = 0; t_ref = -1;
    /* the tone alone, to look for a step: put the clicks out of the way by catching a song without them */
    fresh(); D[0].plays = 1; D[0].bpm = 121.3; D[0].tone = 0.0531; D[0].level = 0; bars_of(0, 1); D[0].level = 1;
    { double b = D[0].bpm; (void)b; }
    static int16_t *w; (void)w; bars_of(0, 5.2); tap(0, 0); play(20); D[0].plays = 0; tap(0, 0); play(30);
    record(3000000); play((int)(3.2 * 16 * beat_of(0) / 64));
    const float one = 0.15f * STRIP_GAIN * 0.0531f; long len = loop(0) ? loop(0)->len : 0; float most = 0; int tops = 0;
    for (long i = 1; i < g_got; i++) { float s = fabsf(g_rec[i] - g_rec[i - 1]); if (s > 0.02f) { tops++; i += 300; } else most = fmaxf(most, s); }
    printf("  %ld frames of loop, %d steps that are clicks for %ld beats, else at most %.5f (the tone %.5f)\n", len, tops, g_got / (long)beat_of(0), most, one);
    CHECK(len && tops <= g_got / (long)beat_of(0) + 1 && most < 0.021f, "S1 no step where its end meets its beginning");
    ctc_end_all(); record(4000); play(30); int k = 0; while (k < 1900 && g_rec[k] != 0) k++; long z = 0; for (long i = 700; i < 1900; i++) z += g_rec[i] == 0;
    CHECK(z == 1200 && steepest(0, 700) < 0.03f && !ctc_sounding(0), "S2 all end: silent after some ms, without a step");
    fresh(); D[0].plays = 1; D[0].level = 1.2; t_ref = 0; bars_of(0, 5.3); for (int p = 0; p < 4; p++) tap(p, 0); play(20); for (int p = 0; p < 4; p++) tap(p, 0);
    record(600000); bars_of(0, 4); float top = 0; for (long i = 0; i < g_got; i++) top = fmaxf(top, fabsf(g_rec[i]));
    printf("  four loud ones together: at most %.3f\n", top);
    CHECK(top <= 0.5f && top > 0.2f, "S3 four loud loops together stay under the ceiling");
    { float a[128]; int same = 1; fresh(); D[0].plays = 1; for (int i = 0; i < 200; i++) { play(1); for (int j = 0; j < 128; j++) lr[j] = a[j] = (float)sin(i * 91 + j) * 1.4f; ctc_mix(lr, 64, 1); same &= !memcmp(a, lr, sizeof a); } CHECK(same, "S4 no loop: the music bit for bit"); }
    /* the lows */
    fresh(); D[0].plays = 1; D[0].tone = 2 * M_PI * 60 / 44100; D[0].level = 1; t_ref = 0; bars_of(0, 5.3); tap(0, 0); play(20); tap(0, 0); bars_of(0, 1); t_no_lows = 0;
    double full = 0, cut = 0; for (int i = 0; i < 300; i++) { play(1); for (int j = 0; j < 128; j++) full += lr[j] * lr[j]; } t_no_lows = 1; play(100);
    to_beat(0, 0.3); for (int i = 0; i < 50; i++) { play(1); for (int j = 0; j < 128; j++) cut += lr[j] * lr[j]; } t_no_lows = 0; play(100);
    printf("  60 Hz: %.2e with its lows, %.2e without\n", full / 300, cut / 50); CHECK(cut / 50 < full / 300 / 100, "S5 the lows away: 60 Hz is 20 dB down and more");
}
static void test_start(void)
{
    fresh(); D[0].plays = 1; D[0].tone = 0; t_ref = 0; bars_of(0, 5.3); tap(0, 0); play(20);
    to_beat(0, 2.6); tap(0, 0); play(2); int waits = ctc_sound_is(0, NULL); double rest = (3 - fmod(at_beat(0), 4)) * beat_of(0); record(60000); play(200); long i = click(rest);
    printf("  the next beat in %.0f frames, its click after %ld\n", rest, i); CHECK(waits == CTC_COMES && labs(i - (long)rest) < 4, "B1 pressed late: it comes on the next beat");
    to_beat(0, 1.1); tap(0, 0); record(4000); play(10); long z = 0; for (long k = 400; k < g_got; k++) z += g_rec[k] == 0; CHECK(z == g_got - 400, "B2 pressed on the beat: it ends at once");
    to_beat(0, 0.1); tap(0, 0); play(4); CHECK(ctc_sound_is(0, NULL) == CTC_SOUNDS, "B3 and it is there at once");
    D[0].plays = 0; t_ref = -1; record(200000); play(3000); int n = 0; long a = 0; double sum = 0; for (long k = onset(0), l = -1; k >= 0; k = onset(k + 1000)) { if (l >= 0) { sum += k - l; n++; } l = k; a = k; } (void)a;
    printf("  the deck stopped: %d beats more, one every %.1f frames for %.1f\n", n, n ? sum / n : 0, beat_of(0)); CHECK(n > 6 && fabs(sum / n - beat_of(0)) < 2, "B4 the deck stops, the loop goes on as fast as it was");
    CHECK(ctc_sounding(0) == 1 && ctc_end_all() && (play(20), !ctc_sounding(0)) && !ctc_end_all() && loop(0), "B5 SHIFT and HOT CUE: they end and stay on their pads");
    smp_pad[1].st = SMP_GOOD; CHECK(!ctc_press(1, 0) && ctc_press(2, 0), "B6 a pad with a sound of the stick is not ours"); ctc_let_go(2); smp_pad[1].st = 0;
}
static void turn_on(void) { ctc_turn(1); }
/* samples.c mix(), its end as it is there: nothing sounds, so from the next block on the sound thread does not call us */
static void block(void) { memset(lr, 0, sizeof lr); ctc_mix(lr, 64, 1); if (ctc_idle()) xrr_master_run(0, 0); }
static void test_switch(void)
{
    fresh(); D[0].plays = 1; t_ref = 0; ctc_turn(0); block(); block(); CHECK(ctc_idle() && !t_run, "O1 off: silent, and out of the mix");
    ctc_turn(1); block(); int on = t_run && !ctc_idle(); ctc_turn(0); t_between = turn_on; block(); ctc_turn(1);
    CHECK(on && !ctc_idle() && t_run, "O2 switched on in the block in which the sound thread goes out of the mix: at the pads' next turn it listens again"); bars_of(0, 5.3); tap(0, 0); play(20); CHECK(loop(0), "O3 and it catches");
}
int main(void)
{
    for (int d = 0; d < 2; d++) { t_way[d].sound = (uintptr_t)t_snd[d]; t_route[d] = (uintptr_t)&t_way[d]; }
    ctc_options(); CHECK(ctc_known() && ctc_on(), "A1 the known player: it is there");
    ctc_turn(1); ctc_turn(1);
    test_cut(); test_length(); test_live(); test_start(); test_loop_catch(); test_rolls(); test_eager_end(); test_switch();
    test_time(120, 120, 1, "T1 64 bars, the same tempo"); test_time(124, 128, 1.031, "T2 64 bars, another song at another tempo"); test_time(140, 87, 1, "T3 64 bars over half the tempo");
    test_sound();
    CHECK(!log_has("FAULT"), "A2 the log has no word it must not have");
    RESULT();
}
