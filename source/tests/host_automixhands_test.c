/* host_automixhands_test.c -- ExtendRR: host test of AUTOMIX: a DJ helps while it mixes, and it goes on. What the hand
 * touches is the hand's within a second and without a jump; nothing is ever louder than the faders allow; nothing gets silent.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks, fails;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
#include "../src/mods/practice/bm_grid.c"
#include "automix_sim.h"
const char *__asan_default_options(void); const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

static struct ssong SET[4];
static struct { double from, len; int d, low, a, b; } MV;           /* a fader or LOW on its way */
static struct { int on, over, step, yours, rise; double v[2], h[2], hole; } G;
static void each(void)
{
    if (MV.len) {
        double x = (S.t - MV.from) / MV.len; x = x > 1 ? 1 : x;
        int v = (int)lrint(MV.a + (MV.b - MV.a) * x); if (MV.low) S.d[MV.d].low = v; else S.d[MV.d].level = v;
        if ((int)S.t % 50 == 0) { S.l.touch = MV.low ? MXT_EQ : MXT_FADER; S.l.touched = (uint8_t)MV.d; }
        if (x >= 1) MV.len = 0;
    }
    if (!G.on) return;
    G.yours += S.m.st == MXS_YOURS;
    double all = 0;
    for (int d = 0; d < 2; d++) {
        double v = S.d[d].vol.now, h = level(d); all += h * h;
        G.over += v > 1.0001 || S.d[d].bass.now > 1.0001;
        G.step += h > 0 && fabs(v - G.v[d]) > 1 / 300. && !(S.m.st == MXS_START || S.m.st == MXS_PICK);
        G.rise += MV.len && !MV.low && MV.d == d && MV.b < MV.a && MV.b > 0 && h > G.h[d] + .06;       /* the hand goes down, and it gets louder */
        G.v[d] = v; if (!MV.len || h < G.h[d]) G.h[d] = h;
    }
    if (all < .02) G.hole++;
}
static int early;                                /* with MIX NOW, long before its end */
static int mixing(int style, double x)           /* 1 = in the middle of a mix, so far */
{
    for (int i = 0; i < 4; i++) make_song(&SET[i], 122 + rf() * 4, 60, 0);
    sim_new(SET, 4, style); S.each = each; memset(&MV, 0, sizeof MV); memset(&G, 0, sizeof G);
    if (early) { run_ms(9000); S.l.soon = 1; }
    for (int i = 0; i < 4000 && S.m.st != MXS_MIX; i++) run_ms(100);
    for (int i = 0; i < 9000 && S.m.st == MXS_MIX && S.m.x < x; i++) run_ms(10);
    G.on = 1; for (int d = 0; d < 2; d++) { G.v[d] = S.d[d].vol.now; G.h[d] = level(d); }
    return S.m.st == MXS_MIX;
}
static void move(int d, int low, int to, int ms) { MV.d = d; MV.low = low; MV.a = low ? S.d[d].low : S.d[d].level; MV.b = to; MV.from = S.t; MV.len = ms; }
static int whole(int d) { return S.d[d].vol.now == 1 && S.d[d].bass.now == 1; }

int main(void)
{
    int n = 0, on = 0, own = 0, fine = 0, over = 0, step = 0, rise = 0; double hole = 0;
    for (int r = 0; r < 200; r++) {              /* a fader, up or down, at any time of a mix */
        if (!mixing(r % 2, rf() * .8)) continue;
        int d = r / 2 % 2; S.d[d].level = 180; S.m.lev0[d] = 180; S.m.lev[d] = 180; run_ms(100);
        move(d, 0, r % 3 ? rn(80, 160) : rn(200, 256), rn(150, 1500)); double end = MV.len; run_ms(end + 1350); n++;
        on += S.m.st == MXS_MIX || S.m.st == MXS_OUT || S.m.cur != 0; own += S.m.st != MXS_MIX || S.d[d].vol.now >= .999;
        for (int i = 0; i < 900 && !S.m.mixes; i++) { run_ms(100); if (i == 300 || S.m.waits) S.d[0].level = 0; }
        run_ms(3000); fine += S.m.mixes == 1 && whole(1) && S.d[1].plays && !S.d[0].plays; over += G.over; step += G.step; rise += G.rise; hole += G.hole; if (G.yours) on -= 1000;
    }
    CHECK(n > 150 && on == n, "a fader is moved in the middle of a mix: it mixes on (%d of %d)", on, n);
    CHECK(own == n, "a second later that fader gives all of its song, as it stands (%d of %d)", own, n);
    CHECK(fine == n, "and when the mix is over everything stands where the faders and knobs are (%d of %d)", fine, n);
    CHECK(!over && !step && !rise, "never louder than the fader, nothing jumps (%d), and nothing gets louder while the hand goes down (%d)", step, rise);
    CHECK(hole == 0, "and never a hole (%.0f ms)", hole);
    n = on = own = 0;
    for (int r = 0; r < 60; r++) { if (!mixing(r % 2, rf() * .4)) continue; int d = r % 4 / 2; if (d == 0 && S.m.swapped) continue; move(d, 1, r % 3 ? 20 : 190, 600); run_ms(1800); n++; on += S.m.st == MXS_MIX && !G.yours; own += S.d[d].bass.now == 1 && S.d[d].vol.now == (d ? S.d[1].vol.now : S.d[0].vol.now); }
    CHECK(n > 30 && on == n && own == n, "LOW is turned: the bass of that song is the knob's a second later, the rest goes on (%d and %d of %d)", on, own, n);
    int ok = mixing(0, .4); move(0, 0, 0, 1500); run_ms(4500); ok &= S.m.mixes == 1 && whole(1) && !S.d[0].plays && S.d[1].plays && !G.yours && G.hole == 0;
    CHECK(ok, "the hand pulls the old song's fader all the way down: the new one comes up with it, the mix is done");
    early = 1; ok = mixing(0, .4); early = 0; S.m.lev0[0] = S.m.lev[0] = S.d[0].level = 200; move(0, 0, 230, 300); for (int i = 0; i < 1200 && !S.m.waits; i++) run_ms(100);
    int w = S.m.waits; if (getenv("SHOW")) printf("w %d st %d mine %d x %.2f mixes %u v %.2f lev %d\n", w, S.m.st, S.m.mine, S.m.x, S.m.mixes, S.d[0].vol.now, S.d[0].level); run_ms(3000); ok &= w == MXN_OLD && S.m.st == MXS_MIX && S.d[0].plays && S.d[0].vol.now == 1 && whole(1); move(0, 0, 0, 900); run_ms(4000); ok &= S.m.mixes == 1 && !S.d[0].plays && S.d[1].plays;
    CHECK(ok, "the hand has the old song's fader and it is still up at the end: it says so and waits until it is down");
    ok = mixing(0, .3); move(1, 0, 0, 500); for (int i = 0; i < 1200 && !S.m.waits; i++) run_ms(100);
    w = S.m.waits; ok &= w == MXN_NEW && S.d[0].plays && S.d[0].vol.now > .99 && S.d[0].bass.now > .99 && G.hole == 0; move(1, 0, 256, 800); run_ms(7000); ok &= S.m.mixes == 1 && !S.d[0].plays && whole(1) && G.hole == 0 && !G.step;
    CHECK(ok, "the new song's fader is pulled down: the old one stays, nothing gets silent, and with the fader up again the mix is done (waits %d)", w);
    ok = mixing(0, .3); S.l.touch = MXT_JOG; S.l.touched = 1; run_ms(100); int t = S.tempos; S.d[1].pos += 30; run_ms(6000); ok &= S.m.st == MXS_MIX && S.tempos == t && S.homes == 0;
    for (int i = 0; i < 1200 && !S.m.mixes; i++) run_ms(100); run_ms(2000);
    CHECK(ok && S.m.mixes == 1 && !S.homes && whole(1), "the jog of the new song: from there on the beats are the hand's, the levels go on");
    ok = 1; for (int k = MXT_FADER; k <= MXT_SEARCH; k++) for (int d = 0; d < 2; d++) {
        if (k == MXT_PLAY || (!d && (k == MXT_CUE || k == MXT_LOAD))) continue;
        if (!k) continue; for (int i = 0; i < 2; i++) make_song(&SET[i], 124 + i, 60, 0); sim_new(SET, 2, 0); run_ms(9000); S.l.touch = (uint8_t)k; S.l.touched = (uint8_t)d; run_ms(200); ok &= S.m.st == MXS_READY && S.m.planned;
    }
    CHECK(ok, "before a mix: only PLAY, and CUE and LOAD of the song that plays, stop it; everything else leaves it as planned");
    /* MIX NOW, WAIT */
    n = 0; for (int r = 0; r < 20; r++) { for (int i = 0; i < 2; i++) make_song(&SET[i], 124 + i, 60, 0); sim_new(SET, 2, r % 3); S.each = 0; run_ms(9000 + r * 1300); double at = S.t; S.l.soon = 1; run_ms(200); for (int i = 0; i < 200 && S.m.st != MXS_MIX && !S.m.changes; i++) run_ms(100); n += S.t - at < 7000 && (r % 3 == MX_CUT ? S.m.changes : S.m.plan.kind == MX_BLEND && S.m.plan.bars == 8); if (getenv("SHOW")) printf("now r%d %.0f ms st %d kind %d bars %d changes %u\n", r, S.t - at, S.m.st, S.m.plan.kind, S.m.plan.bars, S.m.changes); }
    CHECK(n == 20, "MIX NOW: within seven seconds it is on its way, eight bars long (%d of 20)", n);
    for (int i = 0; i < 2; i++) make_song(&SET[i], 124 + i, 60, 0); sim_new(SET, 2, 1); S.each = 0; run_ms(9000);
    int64_t was = S.m.plan.from; int up = 1, k = 0; for (; k < 20 && S.m.plan.kind != MX_END; k++) { S.l.later = 1; run_ms(300); if (S.m.plan.kind != MX_END) { up &= S.m.plan.from > was; was = S.m.plan.from; } }
    CHECK(up && k > 1 && k < 20, "WAIT: a later place each time, at last its end (%d times)", k);
    for (int i = 0; i < 1500 && !S.m.ends; i++) run_ms(100); run_ms(500); CHECK(S.m.ends == 1 && S.d[1].plays, "and there the next song starts");
    for (int i = 0; i < 2; i++) make_song(&SET[i], 124 + i, 60, 0); sim_new(SET, 2, 1); S.each = 0; run_ms(9000); S.l.later = 1; run_ms(300); S.l.soon = 1; run_ms(300); CHECK(S.m.secs < 7, "WAIT, then MIX NOW: now (%d s)", S.m.secs);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
