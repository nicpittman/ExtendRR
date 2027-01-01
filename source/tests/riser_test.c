/* riser_test.c -- ExtendRR: unit tests for the noise riser DSP
 * (src/mods/riser/riser_dsp.h). Run by build.sh under qemu with
 * the library's CPU flags; also builds and runs on the host.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/mods/riser/riser_dsp.h"

static int fails, checks;
#define CHECK(cond, ...) do { checks++; int ok_ = (cond); printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); if (!ok_) fails++; } while (0)
#define FS 44100.0f
#define BLK 512

static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static float g_mem[60000];
static void test_riser(void)
{
    static float buf[2 * BLK];
    CHECK(riser_floats(48000.0f) <= (int)(sizeof g_mem / sizeof *g_mem), "R0 hall memory fits up to 48 kHz (%d floats)", riser_floats(48000.0f));
    CHECK(riser_amount(0.0f) == 0 && riser_amount(0.03f) == 0 && riser_amount(1.0f) == 1.0f && riser_amount(0.5f) > 0.45f, "R1 knob map: dead zone at the bottom, full = 1");
    riser_t x; riser_init(&x, FS, -6.0f, g_mem, sizeof g_mem / sizeof *g_mem);
    CHECK(x.ok, "R2 init ok");
    /* idle: untouched */
    for (int i = 0; i < 2 * BLK; i++) buf[i] = 0.25f;
    int ch = riser_process(&x, buf, BLK);
    int same = 1; for (int i = 0; i < 2 * BLK; i++) if (buf[i] != 0.25f) same = 0;
    CHECK(!ch && same && !x.active, "R3 knob at 0: music untouched, riser idle");

    /* full: level, ceiling, spectrum (no lows), stereo */
    riser_set(&x, 1.0f);
    double e = 0, pk = 0, el = 0, eh = 0, lr = 0; long cnt = 0;
    cfx_bq lo; cfx_bq_set(&lo, 0, 150.0f, 0.707f, FS); cfx_bq_clear(&lo);
    cfx_bq hi; cfx_bq_set(&hi, 1, 6000.0f, 0.707f, FS); cfx_bq_clear(&hi);
    for (int b = 0; b < 400; b++) {                     /* 4.6 s */
        memset(buf, 0, sizeof buf);
        riser_process(&x, buf, BLK);
        if (b < 200) continue;
        for (int i = 0; i < BLK; i++) {
            double l = buf[2*i], r = buf[2*i+1];
            e += l * l; lr += l * r; cnt++;
            if (fabs(l) > pk) pk = fabs(l);
            float a = cfx_bq_l(&lo, (float)l), h = cfx_bq_l(&hi, (float)l);
            el += (double)a * a; eh += (double)h * h;
        }
    }
    double rms = 10 * log10(e / cnt), ceil = -6.0;
    printf("INFO riser full: RMS %.1f dBFS, peak %.1f dBFS, below 150 Hz %.1f dB, above 6 kHz %.1f dB, L/R correlation %.2f\n",
           rms, 20 * log10(pk), 10 * log10(el / e), 10 * log10(eh / e), lr / e);
    CHECK(20 * log10(pk) <= ceil + 0.01, "R4 full: peak %.2f dBFS within the ceiling (%.0f)", 20 * log10(pk), ceil);
    CHECK(rms > ceil - 16 && rms < ceil - 4, "R5 full: RMS %.1f dBFS, 4..16 dB under the ceiling", rms);
    CHECK(10 * log10(el / e) < -40, "R6 full: almost nothing below 150 Hz (%.1f dB)", 10 * log10(el / e));
    CHECK(10 * log10(eh / e) > -8, "R7 full: bright (above 6 kHz %.1f dB of the total)", 10 * log10(eh / e));
    CHECK(fabs(lr / e) < 0.5, "R8 full: wide stereo (L/R correlation %.2f)", lr / e);

    /* half: quieter and darker than full */
    { riser_t y; static float m2[60000]; riser_init(&y, FS, -6.0f, m2, 60000); riser_set(&y, 0.5f);
      double e2 = 0, eh2 = 0; cfx_bq h2; cfx_bq_set(&h2, 1, 6000.0f, 0.707f, FS); cfx_bq_clear(&h2);
      for (int b = 0; b < 300; b++) { memset(buf, 0, sizeof buf); riser_process(&y, buf, BLK); if (b < 150) continue;
        for (int i = 0; i < BLK; i++) { double l = buf[2*i]; e2 += l * l; float h = cfx_bq_l(&h2, (float)l); eh2 += (double)h * h; } }
      double r2 = 10 * log10(e2 / (150.0 * BLK));
      CHECK(r2 < rms - 4, "R9 half: RMS %.1f dBFS, quieter than full (%.1f)", r2, rms);
      CHECK(fabs(10 * log10(eh2 / e2) - 10 * log10(eh / e)) < 0.5, "R10 half: the same colour as full, only quieter (above 6 kHz %.1f vs %.1f dB)", 10 * log10(eh2 / e2), 10 * log10(eh / e));
      CHECK(r2 < rms - 10 && r2 > rms - 14, "R10b half: about -12 dB (%.1f dB under full)", rms - r2); }

    /* release: the noise stops, the hall rings out, then idle */
    riser_set(&x, 0.0f);
    double first = -1, at60 = -1; int idle_at = -1;
    for (int b = 0; b < 1200; b++) {                    /* up to 14 s */
        memset(buf, 0, sizeof buf);
        riser_process(&x, buf, BLK);
        double eb = 0; for (int i = 0; i < 2 * BLK; i++) eb += (double)buf[i] * buf[i];
        double db = 10 * log10(eb / (2 * BLK) + 1e-30);
        if (b == 8) first = db;                          /* 93 ms after */
        if (at60 < 0 && first > -200 && db < first - 60) at60 = b * BLK / FS;
        if (!x.active) { idle_at = b; break; }
    }
    printf("INFO riser release: %.1f dBFS 93 ms after, -60 dB after %.2f s, idle after %.2f s\n", first, at60, idle_at * BLK / FS);
    CHECK(first > rms - 20, "R11 release: the hall still sounds 93 ms after (%.1f dBFS)", first);
    CHECK(at60 > 1.2 && at60 < 10.0, "R12 release: the full hall falls 60 dB in %.2f s (1.2..10 s)", at60);
    { riser_t y; static float m5[60000]; riser_init_fc(&y, FS, -6.0f, 8000.0f, m5, 60000); riser_set(&y, 1.0f);
      double e5 = 0, eh5 = 0; cfx_bq h5; cfx_bq_set(&h5, 1, 6000.0f, 0.707f, FS); cfx_bq_clear(&h5);
      for (int b = 0; b < 300; b++) { memset(buf, 0, sizeof buf); riser_process(&y, buf, BLK); if (b < 150) continue;
        for (int i = 0; i < BLK; i++) { double l = buf[2*i]; e5 += l * l; float h = cfx_bq_l(&h5, (float)l); eh5 += (double)h * h; } }
      CHECK(10 * log10(eh5 / e5) > 10 * log10(eh / e) + 1, "R12b riser_hz 8000: a thinner, brighter wash than the default (above 6 kHz %.1f vs %.1f dB)", 10 * log10(eh5 / e5), 10 * log10(eh / e)); }
    CHECK(idle_at > 0, "R13 release: riser idle again after %.2f s", idle_at * BLK / FS);
    for (int i = 0; i < 2 * BLK; i++) buf[i] = 0.25f;
    ch = riser_process(&x, buf, BLK);
    same = 1; for (int i = 0; i < 2 * BLK; i++) if (buf[i] != 0.25f) same = 0;
    CHECK(!ch && same, "R14 idle: music untouched again");

    /* loud music under a full riser: never past full scale */
    { riser_t y; static float m3[60000]; riser_init(&y, FS, -3.0f, m3, 60000); riser_set(&y, 1.0f);
      double mx = 0;
      for (int b = 0; b < 300; b++) { for (int i = 0; i < BLK; i++) { float s = 0.98f * (float)sin(i * 0.05); buf[2*i] = s; buf[2*i+1] = -s; }
        riser_process(&y, buf, BLK); for (int i = 0; i < 2 * BLK; i++) if (fabs(buf[i]) > mx) mx = fabs(buf[i]); }
      CHECK(mx <= 1.0, "R15 loud music + full riser at -3 dB: sum never past full scale (max %.4f, %u samples softened)", mx, y.clipped); }

    /* cost */
    { riser_t y; static float m4[60000]; riser_init(&y, FS, -6.0f, m4, 60000); riser_set(&y, 1.0f);
      double t0 = now_s();
      for (int b = 0; b < (int)(FS / BLK); b++) { memset(buf, 0, sizeof buf); riser_process(&y, buf, BLK); }
      printf("INFO riser cost: %.1f ms per second of audio, full (this CPU)\n", (now_s() - t0) * 1000); }
}

int main(void)
{
    test_riser();
    printf("\nRESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
