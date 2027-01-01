/* host_fade_test.c -- ExtendRR: host test of src/mods/automix/fade.c and fade_dsp.h, a mixer channel's
 * volume and bass in software.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in for MixerChannel::update writes a block of samples; fade.c then works on them as it does
 * in the player. Everything about the sound is checked sample by sample. See tests/host.h.
 */
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif
#include "host.h"
#include "../src/abi/rr108.h"
static uintptr_t t_word = 5, t_slot;
static void t_update(void *ch, int n);
#undef FADE_CODE
#undef MIXCH_SLOT_UPDATE
#undef A_MIXCH_UPDATE
#undef IC_NUMBER
#undef IC_OUT
#define FADE_CODE { (uintptr_t)&t_word, 5 }
#define MIXCH_SLOT_UPDATE ((uintptr_t)&t_slot)
#define A_MIXCH_UPDATE ((uintptr_t)t_update)
#define IC_NUMBER 0x10
#define IC_OUT 0x20
#include "../src/mods/automix/fade.c"
static int t_tick; void xrr_hold_tick(void *ch, unsigned nr, int n) { (void)ch; (void)nr; if (n > 0) __atomic_add_fetch(&t_tick, 1, __ATOMIC_RELAXED); }

static int t_mods = 1;
int xrr_cfg_on(const char *key, int def) { return !strcmp(key, "mods") ? __atomic_load_n(&t_mods, __ATOMIC_RELAXED) : def; }
int xrr_patch_all(const xrr_patch *p, int n) { for (int i = 0; i < n; i++) if (*(uintptr_t *)p[i].slot != p[i].expect) return -1; for (int i = 0; i < n; i++) *(uintptr_t *)p[i].slot = (uintptr_t)p[i].fn; return 0; }

enum { BIG = 4096 };
static float t_in[2][2 * BIG], t_out[2][2 * BIG]; static uintptr_t t_ch[2][8];
static void t_update(void *ch, int n) { if (n < 1) return; int d = (int)((uintptr_t *)ch)[2]; memcpy(t_out[d], t_in[d], 8 * (size_t)n); }
static void play(int d, int n) { ((fn_chupdate)t_slot)(t_ch[d], n); }
static unsigned rs = 12345; static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float rf(void) { return (float)(rnd() & 0xffffff) / 16777216.0f; }
static void fill(int d, int n, float v) { for (int i = 0; i < 2 * n; i++) t_in[d][i] = v; }
static void noise(int d, int n) { for (int i = 0; i < 2 * n; i++) t_in[d][i] = 2 * rf() - 1; }
static int same(int d, int n) { return !memcmp(t_in[d], t_out[d], 8 * (size_t)n); }
static void reset(void) { memset(g_ch, 0, sizeof g_ch); }
/* gain of a tone after the filter has settled */
static double tone(double hz, float bass)
{
    double re = 0, im = 0, a = 0; reset(); xrr_fade_set(0, 1, bass, 20);
    for (int b = 0; b < 170; b++) {
        if (b % 40 == 0) xrr_fade_set(0, 1, bass, 20);
        for (int i = 0; i < 256; i++) t_in[0][2 * i] = t_in[0][2 * i + 1] = (float)sin(6.283185307179586 * hz * (b * 256 + i) / FADE_RATE);
        play(0, 256);
        if (b >= 86) for (int i = 0; i < 256; i++) { double p = 6.283185307179586 * hz * (b * 256 + i) / FADE_RATE; re += t_out[0][2 * i] * sin(p); im += t_out[0][2 * i] * cos(p); a += sin(p) * sin(p); }
    }
    return 20 * log10(sqrt(re * re + im * im) / a);
}

static volatile int t_stop;
static int t_orders;                             /* a busy machine: the other thread gets its turn */
static void *t_audio(void *arg) { (void)arg; for (int i = 0; i < 4000 || __atomic_load_n(&t_orders, __ATOMIC_RELAXED) < 200; i++) { play(0, 256); play(1, 256); } __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); return 0; }

int main(void)
{
    char m[300];
    for (int d = 0; d < 2; d++) { t_ch[d][2] = (uintptr_t)d; t_ch[d][4] = (uintptr_t)t_out[d]; }
    t_slot = A_MIXCH_UPDATE;
    xrr_fade_set(0, 0, 0, 100); t_word = 6; int r1 = xrr_fade_init(); t_word = 5; t_slot = 77; int r2 = xrr_fade_init();
    CHECK(r1 == -1 && r2 == -1 && t_slot == 77 && !g_ch[0].order && log_has("FADE_REFUSED") == 2, "A1 a changed word or a foreign slot: refused, nothing written, orders before that go nowhere");
    t_slot = A_MIXCH_UPDATE;
    CHECK(xrr_fade_init() == 0 && t_slot == (uintptr_t)ch_update && xrr_fade_init() == 0, "A2 ready");

    int ok = 1;
    for (int b = 0; b < 500; b++) { int n = 1 + rnd() % 1024; for (int i = 0; i < 2 * n; i++) { unsigned w = rnd(); memcpy(&t_in[0][i], &w, 4); } play(0, n); ok &= same(0, n); }
    CHECK(ok && xrr_fade_heard(0, 0, 0), "B1 never used: 500 blocks of random bits (also not-a-number and denormals) come out bit for bit");

    ok = 1; double worst = 0, end = 0;
    for (int k = 0; k < 400; k++) {              /* any way from anywhere to anywhere, on a constant 1: the output is the line itself */
        float from = k % 5 ? rf() : 1, to = k % 7 ? rf() : 0; int ms = 20 + (int)(rnd() % 1500);
        reset(); xrr_fade_set(0, from, 1, 20); fill(0, 1024, 1); play(0, 1024);
        float last = t_out[0][2 * 1023]; if (fabsf(last - from) > 2e-5f) ok = 0;
        xrr_fade_set(0, to, 1, ms); int left = ms * 44100 / 1000 + 8; double lim = fabs(to - last) / (ms * 44100 / 1000) + 3e-7;
        while (left > 0) { int n = 1 + rnd() % 700; if (rnd() % 3 == 0) xrr_fade_set(0, to, 1, ms); play(0, n); for (int i = 0; i < n; i++) { double st = fabs((double)t_out[0][2 * i] - last); if (st > lim) ok = 0; if (st - lim > worst) worst = st - lim; last = t_out[0][2 * i]; if (t_out[0][2 * i + 1] != last) ok = 0; } left -= n; }
        end = fmax(end, fabs(last - (float)(unsigned)(to * 65535 + .5f) / 65535));
    }
    snprintf(m, sizeof m, "B2 400 ways between any two volumes, 20 to 1520 ms, the order repeated on the way: a straight line, never a step over its own slope, arrives on time (%.1e off)", end);
    CHECK(ok && end == 0, m);

    reset(); xrr_fade_set(0, 0, 1, 20); fill(0, 1024, 1); play(0, 1024); ok = 1;
    for (int b = 0; b < 50; b++) { for (int i = 0; i < 512; i++) { unsigned w = rnd(); memcpy(&t_in[0][i], &w, 4); } play(0, 256); for (int i = 0; i < 512; i++) if (t_out[0][i] != 0) ok = 0; }
    CHECK(ok, "B3 volume 0: exactly 0, also when the song's samples are not numbers");

    ok = 1; reset();
    for (int k = 0; k < 60; k++) { xrr_fade_set(1, rf(), k % 3 ? rf() : 0, 20 + rnd() % 200); for (int b = 0; b < 20; b++) { noise(1, 256); play(1, 256); } xrr_fade_free(1, 20 + rnd() % 300); for (int b = 0; b < 60; b++) { noise(1, 256); play(1, 256); } if (!same(1, 256) || !xrr_fade_heard(1, 0, 0)) ok = 0; }
    CHECK(ok, "B4 60 times turned down with less bass and given back: bit for bit the song again each time");

    double f50 = tone(50, 0), f100 = tone(100, 0), f200 = tone(200, 0), f400 = tone(400, 0), f2k = tone(2000, 0), h50 = tone(50, .5f);
    snprintf(m, sizeof m, "B5 bass out: 50 Hz %.1f, 100 Hz %.1f, 200 Hz %.1f, 400 Hz %.2f, 2000 Hz %+.3f dB; bass at a half: 50 Hz %.1f dB", f50, f100, f200, f400, f2k, h50);
    CHECK(f50 < -45 && f100 < -22 && f200 > -7 && f200 < -5 && f400 > -1 && fabs(f2k) < .02 && h50 > -7 && h50 < -5, m);
    /* the bass goes and comes with a steady tone: what is taken away never moves faster than when it is simply out */
    double way = 0, out = 0, p0 = 0; reset();
    for (int b = 0; b < 500; b++) {
        if (b == 60) xrr_fade_set(0, 1, 0, 60); if (b > 60 && b < 300 && b % 40 == 0) xrr_fade_set(0, 1, 0, 60); if (b == 300) xrr_fade_free(0, 60);
        for (int i = 0; i < 256; i++) t_in[0][2 * i] = t_in[0][2 * i + 1] = (float)sin(6.283185307179586 * 60 * (b * 256 + i) / FADE_RATE);
        play(0, 256);
        for (int i = 0; i < 256; i++) { double p = (double)t_out[0][2 * i] - t_in[0][2 * i], st = fabs(p - p0); if (b > 150 && b < 290) out = fmax(out, st); else way = fmax(way, st); p0 = p; }
    }
    snprintf(m, sizeof m, "B6 bass out and back in 60 ms on a 60 Hz tone: largest step of what is taken away %.5f on the way, %.5f while it is out", way, out);
    CHECK(way < out * 1.15, m);
    reset(); xrr_fade_set(0, 1, 0, 20); noise(0, 1024); play(0, 1024); t_in[0][300] = NAN; t_in[0][301] = INFINITY; play(0, 1024); noise(0, 1024); play(0, 1024); ok = 1; for (int i = 0; i < 2048; i++) if (!(fabsf(t_out[0][i]) < 3)) ok = 0;
    CHECK(ok, "B7 samples that are not numbers do not stay in the filter: the next block is sound again");

    reset(); xrr_fade_set(0, 0, 0, 100); fill(0, 256, 1); long t = 0, back = -1, first = -1; float last = 1, mx = 0; unsigned l0 = xrr_fade_lost();
    for (int b = 0; b < 1000; b++) { play(0, 256); for (int i = 0; i < 256; i++, t++) { float v = t_out[0][2 * i]; if (t > 6000) mx = fmaxf(mx, fabsf(v - last)); last = v; if (t > 6000 && v != 0 && first < 0) first = t; if (v != 1) back = -1; else if (back < 0) back = t; } }
    snprintf(m, sizeof m, "C1 no order for two seconds: starts back at %.2f s, the song's own samples from %.2f s, largest step %.6f", first / 44100., back / 44100., mx);
    CHECK(first > 1.99 * 44100 && first < 2.02 * 44100 && back < 3.05 * 44100 && mx < 1.2 / 44100 + 1e-3 && xrr_fade_lost() == l0 + 1 && same(0, 256), m);
    xrr_fade_set(0, 0, 0, 100); for (int b = 0; b < 30; b++) play(0, 256);
    CHECK(t_out[0][0] == 0, "C2 the same order after that is a new one: down again");
    __atomic_store_n(&t_mods, 0, __ATOMIC_RELAXED); xrr_fade_set(0, 0, 0, 5000); for (int b = 0; b < 53; b++) play(0, 256);
    CHECK(same(0, 256), "C3 All mods off: 0.3 s later the song's own samples, whatever is ordered");
    __atomic_store_n(&t_mods, 1, __ATOMIC_RELAXED);

    reset(); xrr_fade_set(0, NAN, NAN, 50); xrr_fade_set(2, 0, 0, 50); xrr_fade_set(-1, 0, 0, 50); noise(0, 1024); for (int b = 0; b < 5; b++) play(0, 1024);
    int c1 = same(0, 1024); xrr_fade_set(0, -3, 7, -5); for (int b = 0; b < 5; b++) play(0, 1024); float v = 9, bs = 9; int own = xrr_fade_heard(0, &v, &bs);
    CHECK(c1 && t_out[0][5] == 0 && !own && v == 0 && bs == 1, "D1 wrong numbers: not-a-number is \"leave it\", others are cut to 0 .. 1, no other deck, no time is 20 ms");
    play(0, 0); play(0, -4); t_ch[0][4] = 0; play(0, 64); t_ch[0][4] = (uintptr_t)t_out[0]; uintptr_t k2 = t_ch[0][2]; reset();
    CHECK(k2 == 0, "D2 an empty block and a channel without a buffer");

    ok = 1; reset(); fill(0, 1024, 1); last = 1; double big = 0;
    for (int k = 0; k < 60000; k++) { if (rnd() % 3 == 0) xrr_fade_set(0, rf() * 1.2f - .1f, 1, (int)(rnd() % 400)); int n = 1 + rnd() % 300; play(0, n); for (int i = 0; i < n; i++) { big = fmax(big, fabs(t_out[0][2 * i] - last)); last = t_out[0][2 * i]; if (!(last >= 0 && last <= 1)) ok = 0; } }
    snprintf(m, sizeof m, "E1 60000 blocks with orders at random: never outside 0 .. 1, largest step %.6f (the 20 ms line: %.6f)", big, 1 / 882.);
    CHECK(ok && big <= 1 / 882. * 1.001, m);
    ok = 1; reset();
    for (int k = 0; k < 20000; k++) { if (rnd() % 3 == 0) xrr_fade_set(0, rf(), rf(), (int)(rnd() % 400)); int n = 1 + rnd() % 300; noise(0, n); play(0, n); for (int i = 0; i < 2 * n; i++) if (!(fabsf(t_out[0][i]) < 3)) ok = 0; }
    CHECK(ok, "E2 20000 blocks of noise with volume and bass at random: always sound, never runs away");

    reset(); pthread_t a; fill(0, 256, 1); fill(1, 256, 1); pthread_create(&a, 0, t_audio, 0); int n = 0; ok = 1;
    while (!__atomic_load_n(&t_stop, __ATOMIC_RELAXED)) { int d = n & 1; __atomic_store_n(&t_orders, n, __ATOMIC_RELAXED); xrr_fade_set(d, (float)(n % 11) / 10, (float)(n % 3) / 2, 20 + n % 50); float q, w; xrr_fade_heard(d, &q, &w); if (!(q >= 0 && q <= 1 && w >= 0 && w <= 1)) ok = 0; xrr_fade_lost(); n++; usleep(50); }
    pthread_join(a, 0); xrr_fade_free(0, 20); xrr_fade_free(1, 20); for (int b = 0; b < 6; b++) { play(0, 256); play(1, 256); }
    CHECK(ok && n > 50 && same(0, 256) && same(1, 256), "F1 orders from one thread while another plays");
    RESULT();
}
