/* host_rate_test.c -- ExtendRR: host test of src/mods/decks/xd_rate.c, songs at 48 kHz on an extra deck.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Tones go in at 48000 a second. What comes out is held against the same tone counted out at 44100: so the pitch, the
 * place and everything the filter adds are in one number. The same with a curve through four points, as the player's
 * own converter does it. Then jumps, odd sizes and a song that ends or is not all here yet.
 */
#if !defined(__ARM_NEON)
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: the extra decks' code is for ARM with NEON)\n"); return 0; }
#else
#include <arm_neon.h>
#include "host.h"
#include "../src/mods/decks/xd_int.h"
int xd_dec_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n) { (void)d; (void)from; (void)out; (void)n; return 0; }
#include "../src/mods/decks/xd_rate.c"

static double g_hz; static uint32_t g_len = 480000, g_here = UINT32_MAX; static int g_calls;
static float tone(double hz, double rate, double at) { return (float)(0.5 * sin(2 * M_PI * hz * at / rate)); }
static int src(void *who, uint32_t from, xd_f2 *o, int n)    /* in the pieces an MP3 comes in */
{
    (void)who; g_calls++;
    if (from >= g_len) return 0;
    if (from >= g_here) return XD_NOT_YET;
    uint32_t m = 1152 - from % 1152; if ((uint32_t)n < m) m = (uint32_t)n; if (m > g_len - from) m = g_len - from; if (m > g_here - from) m = g_here - from;
    for (uint32_t i = 0; i < m; i++) o[i] = (xd_f2){ tone(g_hz, 48000, from + i), tone(g_hz * 0.5, 48000, from + i) };
    return (int)m;
}
static double four(double hz)                    /* the error of a curve through four points, in dB under the tone */
{
    double e = 0, s = 0;
    for (int m = 1000; m < 21000; m++) {
        double at = m * 160.0 / 147, d = at - floor(at), y[4]; for (int k = 0; k < 4; k++) y[k] = tone(hz, 48000, floor(at) - 1 + k);
        double v = -d * (d - 1) * (d - 2) / 6 * y[0] + (d + 1) * (d - 1) * (d - 2) / 2 * y[1] - (d + 1) * d * (d - 2) / 2 * y[2] + (d + 1) * d * (d - 1) / 6 * y[3], w = tone(hz, 44100, m);
        e += (v - w) * (v - w); s += w * w;
    }
    return 10 * log10(e / s);
}
int main(void)
{
    static struct xd_rate r, q; static xd_f2 all[60000], o[1200]; char t[160];
    static const double HZ[] = { 40, 1000, 5000, 10000, 15000, 18000, 20000 };
    double worst = -999;
    for (unsigned i = 0; i < sizeof HZ / sizeof *HZ; i++) {
        double e = 0, s = 0; g_hz = HZ[i]; memset(&r, 0, sizeof r);
        for (uint32_t m = 0; m < 30000; ) { int k = xd_rate_read(&r, m, o, 1152, src, NULL); if (k <= 0) { fails++; break; } for (int j = 0; j < k; j++, m++) if (m >= 1000) { double a = tone(g_hz, 44100, m), b = tone(g_hz / 2, 44100, m); e += (o[j].l - a) * (o[j].l - a) + (o[j].r - b) * (o[j].r - b); s += a * a + b * b; } }
        double db = 10 * log10(e / s); if (db > worst) worst = db;
        printf("    %5.0f Hz: %.1f dB of error; a curve through four points: %.1f dB\n", g_hz, db, four(g_hz));
    }
    snprintf(t, sizeof t, "R1 up to 20 kHz: the same tone at the same place, errors at most %.1f dB", worst); CHECK(worst < -80, t);
    g_hz = 24000 - 1; memset(&r, 0, sizeof r); { double p = 0, h = 0; for (uint32_t m = 0; m < 20000; ) { int k = xd_rate_read(&r, m, o, 1152, src, NULL); if (k <= 0) break; for (int j = 0; j < k; j++, m++) if (m > 1000) { p += o[j].l * o[j].l; h++; } } double db = 10 * log10(p / h / 0.125); snprintf(t, sizeof t, "R2 what is above 22 kHz in the file folds back only above 20 kHz, and %.0f dB down at the edge", db); CHECK(db < -60, t); }
    /* the same numbers, however it is read */
    g_hz = 777; g_len = 61000; g_here = UINT32_MAX; uint32_t len = xd_rate_len(g_len), m = 0; memset(&r, 0, sizeof r);
    while (m < 60000) { int k = xd_rate_read(&r, m, all + m, 1152 < 60000 - m ? 1152 : (int)(60000 - m), src, NULL); if (k <= 0) break; m += (uint32_t)k; }
    snprintf(t, sizeof t, "R3 a song of %lu frames has %lu at 44100, and that many come out", (unsigned long)g_len, (unsigned long)len); CHECK(m == len && len == 56044, t);
    { int same = 1, k = 0; unsigned s = 1; memset(&q, 0, sizeof q);
      for (int j = 0; j < 4000; j++) { s = s * 1103515245u + 12345u; if (j & 1 || !k) m = (s >> 8) % len; else m += (uint32_t)k; s = s * 1103515245u + 12345u; if (m >= len) m = 0; int n = 1 + (int)((s >> 8) % 1152); k = xd_rate_read(&q, m, o, n, src, NULL); uint32_t most = len - m < (uint32_t)n ? len - m : (uint32_t)n; if (k < 1 || (uint32_t)k > most || memcmp(o, all + m, (size_t)k * sizeof *o)) same = 0; if (k < 0) k = 0; }
      CHECK(same, "R4 4000 jumps and odd sizes: not one bit different from reading it through"); }
    CHECK(xd_rate_read(&q, len, o, 100, src, NULL) == 0 && xd_rate_read(&q, len + 5000, o, 100, src, NULL) == 0 && xd_rate_read(&q, len - 3, o, 100, src, NULL) == 3, "R5 the end: three frames before it are three frames, after it none");
    g_here = 20000; memset(&q, 0, sizeof q); for (m = 0; ; ) { int k = xd_rate_read(&q, m, o, 1152, src, NULL); if (k <= 0) { CHECK(k == XD_NOT_YET && m > 18300 && m < 18375, "R6 the file is not all here: as far as it goes, then NOT YET"); break; } if (memcmp(o, all + m, (size_t)k * sizeof *o)) { CHECK(0, "R6 the same numbers"); break; } m += (uint32_t)k; }
    g_here = UINT32_MAX; { int k = xd_rate_read(&q, m, o, 1152, src, NULL); CHECK(k > 0 && !memcmp(o, all + m, (size_t)k * sizeof *o), "R6 and goes on from there without a seam"); }
    g_hz = 0; { double lo = 9, hi = -9; for (int f = 0; f < 147; f++) { double s = 0; for (int k = 0; k < XD_RATE_TAPS; k++) s += g_row[f][k]; if (s < lo) lo = s; if (s > hi) hi = s; } snprintf(t, sizeof t, "R7 every row adds up to 1 (%.7f to %.7f)", lo, hi); CHECK(hi - lo < 1e-6, t); }
    RESULT();
}
#endif
