/* host_glide_test.c -- tempo glide: the way down and back, against the player's own rounding, and the slider taking over.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include <stdio.h>
#include <string.h>
#include "../src/mods/glide/glide_core.c"
static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL "); printf(__VA_ARGS__); puts(""); } } while (0)
static const struct { int range, step; double inv; } T[] = { { 6, 2, .5 }, { 10, 5, .2 }, { 16, 5, .2 }, { 4, 2, .5 }, { 50, 5, .2 }, { 12, 5, .2 } };
static int player(float s, int i) { return (int)((double)((float)T[i].range * s) * T[i].inv * 100.0) * T[i].step; }      /* Tempo::setSliderPosition: % x 100 */
static unsigned g_seed = 7;
static float rnd(void) { g_seed = g_seed * 1664525u + 1013904223u; return (float)((g_seed >> 8) % 20001) / 10000.0f - 1.0f; }
int main(void)
{
    for (int i = 0; i < 6; i++) {
        int most = T[i].range * 100 / T[i].step, bad = 0, no;
        for (int k = -most; k <= most; k++) { float v = gl_value((float)(k * T[i].step) / (float)(T[i].range * 100), T[i].range, T[i].step, &no); bad += player(v, i) != k * T[i].step || no != k; }
        CHECK(!bad, "G1 range %d: %d of %d steps come out differently in the player", T[i].range, bad, 2 * most + 1);
        for (int n = 0; n < 200; n++) {
            struct glide g; memset(&g, 0, sizeof g); g.hand = rnd(); float s0 = g.hand; int at = player(s0, i), r = 0, worst = 0, back = 0; long t = 1000;
            gl_go(&g, t, s0, 0, 7500, 1);
            for (; r != 2 && t < 20000; t += 50) { r = gl_tick(&g, t, T[i].range, T[i].step); if (!r) continue; int p = player(g.s, i), d = p - at; if (d * (s0 > 0 ? 1 : -1) > T[i].step) back++; if (d < 0) d = -d; if (d > worst) worst = d; at = p; }
            int full = player(s0, i); if (full < 0) full = -full;
            CHECK(r == 2 && at == 0 && g.s == 0 && t >= 8500 && t <= 8600, "G2 range %d from %d: ends at %d after %ld ms", T[i].range, full, at, t - 1000);
            CHECK(!back && worst <= full / 150 + 2 * T[i].step, "G3 range %d from %d: no step back, none large (%d)", T[i].range, full, worst);
            CHECK(g.state == (s0 < GL_NEAR && s0 > -GL_NEAR ? GL_FREE : GL_HOLD), "G4 the slider is not there: held");
            if (g.state != GL_HOLD) continue;
            gl_go(&g, 0, g.s, g.hand, 4000, 0); for (t = 0, r = 0; r != 2; t += 50) r = gl_tick(&g, t, T[i].range, T[i].step);
            CHECK(g.s == g.hand && g.state == GL_FREE && gl_slider(&g, s0) == GL_PASS, "G5 back: exactly where the slider stands, and it is the slider's again");
        }
    }
    struct glide g; memset(&g, 0, sizeof g);
    CHECK(gl_slider(&g, .4f) == GL_PASS && g.hand == .4f, "G6 nothing going on: the player gets every event");
    gl_go(&g, 0, .4f, 0, 1000, 1); gl_tick(&g, 500, 10, 5);
    CHECK(gl_slider(&g, .405f) == GL_TAKE && gl_slider(&g, .396f) == GL_TAKE && g.state == GL_RUN, "G7 it wavers: kept, the glide goes on");
    CHECK(gl_slider(&g, .37f) == GL_STOP && g.state == GL_HOLD && !gl_tick(&g, 900, 10, 5), "G8 it is moved: the glide ends where it is");
    CHECK(gl_slider(&g, .30f) == GL_TAKE && gl_slider(&g, .21f) == GL_TAKE && gl_slider(&g, .195f) == GL_CATCH && gl_slider(&g, .1f) == GL_PASS, "G9 moved past the tempo that plays: the slider's again");
    g.hand = .4f; gl_go(&g, 0, .4f, 0, 1000, 1); gl_tick(&g, 1000, 10, 5);
    CHECK(gl_slider(&g, .6f) == GL_TAKE && gl_slider(&g, -.1f) == GL_CATCH, "G10 the wrong way first, then a quick pull right past it");
    g.hand = -.5f; gl_go(&g, 0, -.5f, 0, 1000, 1); gl_tick(&g, 1000, 10, 5);
    CHECK(gl_slider(&g, -.004f) == GL_CATCH, "G11 right on it: the same");
    printf("RESULT %s (%d checks, %d failures)\n", failures ? "FAIL" : "ALL_PASS", checks, failures);
    return failures != 0;
}
