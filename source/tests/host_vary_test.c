/* host_vary_test.c -- ExtendRR: host test of src/mods/decks/xd_vary.c, an extra deck's tempo without Master Tempo.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Tones go in; what comes out is held against the same tone counted out at each new place, so pitch, place and everything the
 * filter adds are in one number. Without host.h: the place is a frame and 32 bits of a frame, those have to be 32 bits here too.
 */
#if !defined(__ARM_NEON)
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: the extra decks' code is for ARM with NEON)\n"); return 0; }
#else
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/mods/decks/xd_int.h"
#include "../src/mods/decks/xd_vary.c"
static int fails, checks;
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } } while (0)
static double g_hz;
static float tone(double hz, double rate, double at) { return (float)(0.5 * sin(2 * M_PI * hz * at / rate)); }
/* ---- xd_vary.c: another tempo, the pitch goes with it ---- */
static int vsrc(void *who, int32_t from, xd_f2 *o, int n) { (void)who; for (int i = 0; i < n; i++) o[i] = (xd_f2){ tone(g_hz, 44100, (double)from + i), tone(g_hz * 0.5, 44100, (double)from + i) }; return n; }
static double vary_db(double hz, float v, int blocks)          /* against the same tone counted out at each new place */
{
    struct xd_tempo t; xd_f2 o[XD_BLOCK]; double e = 0, s = 0, at; memset(&t, 0, sizeof t); t.read = vsrc; t.speed = v; g_hz = hz;
    for (int b = 0; b < blocks; b++) {
        at = (double)t.pos + 1 + t.frac / 4294967296.0; xd_vary_run(&t, o);
        for (int i = 0; i < XD_BLOCK; i++) { double w = tone(hz, 44100, at + i * (double)v), a = o[i].l - w, c = o[i].r - tone(hz * 0.5, 44100, at + i * (double)v); e += a * a + c * c; s += 2 * w * w; }
    }
    return 10 * log10(e / s);
}
int main(void)
{
    static const float V[] = { 0.84f, 0.97f, 0.9973f, 1.0004f, 1.03f, 1.16f }; static const double HZ[] = { 40, 1000, 5000, 10000, 15000, 17000 }; double worst = -999; char t[160];
    xd_vary_make();
    for (unsigned i = 0; i < 6; i++) for (unsigned k = 0; k < 6; k++) { double d = vary_db(HZ[k], V[i], 300); if (d > worst) worst = d; }
    snprintf(t, sizeof t, "V1 up to 17 kHz at 6 speeds: the same tone at the new speed, errors at most %.1f dB", worst); CHECK(worst < -65, t);
    struct xd_tempo k; xd_f2 o[XD_BLOCK], w[XD_BLOCK]; memset(&k, 0, sizeof k); k.read = vsrc; k.speed = 1; g_hz = 777; int same = 1;
    for (int b = 0; b < 200; b++) { vsrc(NULL, k.pos + 1, w, XD_BLOCK); xd_vary_run(&k, o); same &= !memcmp(o, w, sizeof o); } CHECK(same && k.pos == 200 * XD_BLOCK, "V2 at 0 % the song's own samples, bit for bit");
    memset(&k, 0, sizeof k); k.read = vsrc; k.speed = 1.03f; for (int b = 0; b < 41344; b++) xd_vary_run(&k, o);       /* a minute */
    double far = (double)k.pos + k.frac / 4294967296.0 - 41344.0 * XD_BLOCK * (double)k.speed; snprintf(t, sizeof t, "V3 a minute at +3 %%: %.6f frames from where it belongs", far); CHECK(fabs(far) < 0.01, t);
    k.speed = 1; double last = 0, step = 0; g_hz = 100; for (int b = 0; b < 4; b++) { xd_vary_run(&k, o); for (int i = 0; i < XD_BLOCK; i++) { if (b || i) { double d = fabs(o[i].l - last); if (d > step) step = d; } last = o[i].l; } }
    same = !k.frac; vsrc(NULL, k.pos + 1, w, XD_BLOCK); xd_vary_run(&k, o); same &= !memcmp(o, w, sizeof o);
    snprintf(t, sizeof t, "V4 back to 0 %%: within one block on the song's own samples, no step (%.4f, the tone itself has %.4f)", step, M_PI * 100 / 44100); CHECK(same && step < 1.05 * M_PI * 100 / 44100, t);
    memset(&k, 0, sizeof k); k.read = vsrc; k.speed = 0; xd_vary_run(&k, o); CHECK(!k.pos && !k.frac, "V5 speed 0 stands still"); k.speed = 2; xd_vary_run(&k, o); CHECK(k.pos == 2 * XD_BLOCK, "V5 and 2 is the most it takes");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
#endif
