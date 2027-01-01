/* host_automixclean_test.c -- ExtendRR: host test of AUTOMIX: no hard cut where nobody asked for one. Whole sets with songs that do
 * not go together, the echo and the three bands as samples, range WIDE, and a beat that cannot be read for a while.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is tests/automix_sim.h. What is measured is what really happens there.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static int checks, fails;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
#include "../src/mods/practice/bm_grid.c"
#include "automix_sim.h"
const char *__asan_default_options(void); const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

static struct ssong SET[40];
static struct { int kinds[6], cuts, both, long_wrong, uneven, left; double worst[2], sum[2]; int n[2], seen; double low, mid, low_echo; } W;
static int quiet_end(const struct mx_song *s) { return s->known && s->lines > 1 && soft_part(s, s->lines - 2); }
static int g_was, g_on;
static void look(void)                           /* every ms */
{
    struct mx_run *m = &S.m; int o = m->cur, n = !o;
    if (m->st >= MXS_START && m->st <= MXS_OUT) {
        const struct mx_plan *p = &m->plan;
        if (g_was < MXS_START) {
            const struct mx_song *a = &on(o)->s, *b = &on(n)->s;
            W.kinds[p->kind]++; g_on = 1;
            if (p->kind == MX_CHANGE && S.style != MX_CUT) W.cuts++;
            if (p->kind == MX_BLEND && p->bars >= 16 && (S.clash || S.style == MX_QUICK || (a->known && !quiet_end(a)))) W.long_wrong++;
            if (p->kind == MX_BLEND && p->bars > 16 && !(a->known && b->known)) W.long_wrong++;
            if (p->kind == MX_BLEND && p->bars > 16 && p->bars % 8) W.uneven++;
        }
        double a = level(o), b = level(n), low = fmin(a * S.d[o].bass.now, b * S.d[n].bass.now), mid = fmin(a * S.d[o].mid.now, b * S.d[n].mid.now);
        if (p->kind == MX_BLEND || p->kind == MX_FADE) { if (low > W.low) W.low = low; if (p->kind == MX_BLEND && mid > W.mid) W.mid = mid; }
        if (p->kind == MX_ECHO && low > W.low_echo) W.low_echo = low;
        if (a > .9 && b > .9 && S.d[o].bass.now > .9 && S.d[n].bass.now > .9) W.both++;
        if (p->kind == MX_BLEND && m->st == MXS_MIX && a > .2 && b > .35 && !S.d[n].sync) {
            int wide = S.step_ppm >= 5000; double off = fabs((double)(true_beat(n) - mx_beat_of(p, true_beat(o))) * 6e6 / 65536 / S.l.d[n].bpm_x100);
            if (on(o)->kind != 3 && on(n)->kind != 3) { if (off > W.worst[wide]) { W.worst[wide] = off; } W.sum[wide] += off; W.n[wide]++; }
        }
    } else if (g_on) { g_on = 0; if (m->st == MXS_PICK && S.d[n].plays && level(n) > 0) { W.left++; if (getenv("SHOW")) printf("    left: kind %d t %.0f vol %.2f\n", m->plan.kind, S.t, level(n)); } W.seen++; }
    g_was = m->st;
}
static void any_set(int songs, int style, int mode)      /* any tempo, any phrases, any keys; mode 1: no memory for an echo; 2: WIDE */
{
    double b = 120;
    for (int i = 0; i < songs; i++) {
        int far = rn(0, 2) == 0; double x = far ? 70 + rf() * 110 : b * (1 + (rf() - .5) * .07);
        x = x < 70 ? 75 : x > 180 ? 176 : x; b = x;
        make_song(&SET[i], x, rn(24, 130), rn(0, 9) < 6 ? 0 : rn(1, 3));
        if (SET[i].np > 3 && rn(0, 1)) { int k = rn(1, SET[i].np / 3); for (int j = 0; j < k; j++) SET[i].p[j].kind = PHR_INTRO; SET[i].p[SET[i].np - 1].kind = PHR_OUTRO; if (rn(0, 1)) SET[i].p[SET[i].np - 2].kind = PHR_DOWN; mx_lines(&SET[i].s, SET[i].p, SET[i].np); }
    }
    sim_new(SET, songs, style); S.each = look; g_was = g_on = 0; S.d[0].pos = SET[0].cue_ms; S.no_echo = mode == 1; if (mode == 2) { S.reach = 1000000; S.step_ppm = 5000; }
}
static void sets(void)
{
    int changes = 0, clicks = 0, bad = 0, silent = 0; double low = 0, mid = 0, slope = 0;
    for (int r = 0; r < 90; r++) {
        int n = rn(8, 14), was = -1; any_set(n, r % 2 ? MX_QUICK : MX_SMOOTH, r % 3); run_ms(200);
        for (int i = 0; i < 400 * n && S.m.st != MXS_OFF; i++) {
            run_ms(1000);
            if (S.m.cur != was && S.m.st == MXS_PICK) { was = S.m.cur; S.clash = !rn(0, 3); S.brief = !rn(0, 3); }
            if (!rn(0, 300) && S.m.st == MXS_READY) S.l.soon = 1;
            if (!rn(0, 300) && S.m.st == MXS_READY) S.l.later = 1;
        }
        changes += (int)(S.m.mixes + S.m.changes + S.m.ends); clicks += S.clicks; if (S.m.st != MXS_OFF || S.m.gone_why != MXO_LAST) bad++;
        for (int d = 0; d < 2; d++) if (S.d[d].vol.to != 1 || S.d[d].bass.to != 1 || S.d[d].mid.to != 1 || S.d[d].high.to != 1) bad++;
        slope = fmax(slope, S.slope); silent += S.silent > 12000;
    }
    low = W.low; mid = W.mid;
    printf("  90 sets, %d changes of song: %d blends, %d echoes, %d fades, %d at the end, %d cuts\n", changes, W.kinds[MX_BLEND], W.kinds[MX_ECHO], W.kinds[MX_FADE], W.kinds[MX_END], W.kinds[MX_CHANGE]);
    CHECK(changes > 700 && W.kinds[MX_BLEND] > 150 && W.kinds[MX_ECHO] > 80 && W.kinds[MX_FADE] > 60, "enough of each");
    CHECK(!W.cuts, "SMOOTH and QUICK: never a cut (%d)", W.cuts);
    CHECK(!W.both, "never both songs full with both basses (%d ms)", W.both);
    CHECK(low < .72, "during the gradual bass change at most %.2f of the lesser one is heard beside the other", low);
    CHECK(W.low_echo < .55, "an echo: one goes down while the other comes up, in 20 ms (%.2f)", W.low_echo);
    CHECK(mid < .7, "never two full mids: at most %.2f of the lesser one", mid);
    CHECK(!W.left, "the old song is silent at the end of each (%d of %d are not)", W.left, W.seen);
    CHECK(!clicks && slope < .0525, "nothing jumps (%d, steepest %.3f of full per ms)", clicks, slope);
    CHECK(!bad, "every set comes to its last song, and all is the player's again (%d)", bad);
    CHECK(!W.long_wrong && !W.uneven, "16 bars and more only where both songs have the room, and then 16, 24 or 32 (%d, %d)", W.long_wrong, W.uneven);
    CHECK(!silent, "no hole between two songs (%d)", silent);
    printf("  beats while both are heard: fine range %.1f ms at worst, %.2f on average; WIDE %.1f and %.2f\n", W.worst[0], W.sum[0] / W.n[0], W.worst[1], W.sum[1] / W.n[1]);
}
static void two(double a, double b, int bars) { make_song(&SET[0], a, bars, 1); make_song(&SET[1], b, bars, 1); make_song(&SET[2], b, bars, 1); sim_new(SET, 3, MX_SMOOTH); S.each = look; g_was = g_on = 0; S.d[0].pos = SET[0].s.len_ms * .3; }
static void until(int st) { if (S.m.st == MXS_OFF) run_ms(200); for (int i = 0; i < 400000 && S.m.st != st && S.m.st != MXS_OFF; i++) run_ms(1); }
/* ------------------------------------ the case that was heard ------------------------------------ */
static void far_apart(void)
{
    two(93, 123, 60); until(MXS_START); int kind = S.m.plan.kind, why = S.m.plan.why, line = 0; for (int i = 0; i < SET[0].s.lines; i++) line |= (int64_t)SET[0].s.line[i] << 16 == S.m.plan.from;
    until(MXS_OUT); double gone = S.t; run_ms(30); double old = level(0), nw = level(1); run_ms(6000);
    CHECK(kind == MX_ECHO && why == MXW_TEMPO && line && S.echoes == 1 && gone > 0, "93 to 123 BPM: an echo on a line, because of the tempo");
    CHECK(old == 0 && nw == 1 && S.m.changes == 1 && !S.clicks && S.d[1].ppm == 0, "the new one is all there in its own tempo at that moment");
    two(100, 105, 60); until(MXS_START); CHECK(S.m.plan.kind == MX_BLEND && S.m.plan.bars <= 8 && S.m.plan.brief == MXB_TEMPO, "five percent apart: a blend, eight bars and no more in the wrong tempo");
    two(100, 107, 60); until(MXS_START); CHECK(S.m.plan.kind == MX_ECHO && S.m.plan.why == MXW_TEMPO, "seven percent: an echo");
    two(100, 103.5, 60); until(MXS_START); CHECK(S.m.plan.kind == MX_BLEND, "three and a half: a blend");
    two(93, 123, 60); S.style = MX_CUT; until(MXS_START); CHECK(S.m.plan.kind == MX_CHANGE, "CUT: a cut on the one, as chosen");
    two(93, 123, 60); S.no_echo = 1; until(MXS_MIX); int fade = S.m.plan.kind; double hi = 0, was = 1; int up = 0;
    for (int i = 0; i < 60000 && S.m.st == MXS_MIX; i++) { run_ms(1); if (level(0) > was + 1e-6) up++; was = level(0); if (S.d[0].bass.now * level(0) > .5 && level(1) > .5) hi = 1; }
    CHECK(fade == MX_FADE && !up && !hi && S.m.mixes == 1 && !S.clicks && S.d[1].plays, "no memory for an echo: the old one goes down over some bars, without its bass when the new one comes");
}
static void no_grid(void)
{
    int bad = 0, now = 0;
    for (int i = 0; i < 24; i++) {
        make_song(&SET[0], 120, 40, 2); make_song(&SET[1], 126, 60, i & 1 ? 2 : 0); make_song(&SET[2], 126, 60, 0); sim_new(SET, 3, i % 3 == 1 ? MX_QUICK : MX_SMOOTH); S.each = look; g_was = g_on = 0;
        run_ms(9000); if (i >= 12) S.l.soon = 1;
        double t = S.t; until(MXS_MIX); if (i >= 12) now += S.t - t < 4000;
        if (S.m.plan.kind != MX_FADE || S.m.st != MXS_MIX) { bad++; continue; }
        until(MXS_OUT); if (S.clicks || S.d[0].vol.now > .02 || S.d[1].vol.now < .99 || !S.d[1].plays || S.silent > 0) { bad++; printf("    %d: clicks %d vol %.2f %.2f silent %.0f\n", i, S.clicks, S.d[0].vol.now, S.d[1].vol.now, S.silent); }
    }
    CHECK(!bad && now == 12, "a song without a beat grid goes down over its last bars, or at once with MIX NOW, and the next one is there (%d wrong, %d of 12 at once)", bad, now);
}
/* ------------------------------------ the beat cannot be read ------------------------------------ */
static void blind(void)
{
    int bad = 0, back = 0; double most = 0;
    for (int i = 0; i < 40; i++) {
        two(124, 126, 60); until(MXS_MIX); run_ms(3000 + rf() * (S.m.plan.bars * 1900 - 9000)); if (S.m.st != MXS_MIX) { bad++; continue; }
        double v = level(0), w = level(1); int swapped = S.d[0].bass.now < .01; S.blind = S.t + 5000;
        for (int k = 0; k < 5000; k++) {
            run_ms(1); double a = level(0), b = level(1);
            if (S.m.st == MXS_MIX && (a > v + 1e-6 || b < w - 1e-6 || (swapped && S.d[0].bass.now > .01) || (a > .9 && b > .9))) back++;
            most = fmax(most, fmax(a - v, w - b)); v = a; w = b;
        }
        until(MXS_OUT); if (getenv("SHOW") && (S.m.st != MXS_OUT || S.clicks)) printf("    blind %d: st %d clicks %d gave up %d\n", i, S.m.st, S.clicks, S.m.gave_up); bad += S.m.st != MXS_OUT || S.clicks;
    }
    CHECK(!bad && !back && most < 1e-6, "the beat of the old song cannot be read for 5 s in a mix: the levels go on as planned, none comes back (%d, %d)", bad, back);
}
/* ------------------------------------ range WIDE ------------------------------------ */
static void wide(void)
{
    double worst = 0, sum = 0; int n = 0, homes = 0, steps = 0, early = 0;
    for (int i = 0; i < 40; i++) {
        double a = 100 + rf() * 40, by = i < 8 ? -.035 : (rf() - .5) * .076; two(a, a / (1 + by), 100); S.reach = 1000000; S.step_ppm = 5000; W.worst[1] = 0; W.n[1] = 0; W.sum[1] = 0;
        until(MXS_MIX); if (S.m.plan.kind != MX_BLEND) continue;
        until(MXS_OUT); if (W.worst[1] > worst) worst = W.worst[1]; sum += W.sum[1] / W.n[1]; n++;
        double p = S.d[1].ppm, last = -1; int first = 1;
        for (int k = 0; k < 150000 && S.m.st != MXS_START && S.m.st != MXS_MIX; k++) {
            run_ms(1); double q = S.d[1].ppm;
            if (q != p) { steps++; if (fabs(q - p) > 5001 || fabs(q) > fabs(p)) early++; if (!first && S.t - last < 5000) early++; first = 0; last = S.t; if (S.d[0].plays && level(0) > 0) early++; }
            p = q;
        }
        homes += p == 0; if (p && getenv("SHOW")) printf("    not home: %.0f away %d st %d\n", p, S.m.away, S.m.st);
    }
    CHECK(n > 30 && worst < 3, "WIDE, half a percent a step: the beats %.1f ms apart at worst, %.2f on average (%d mixes)", worst, sum / n, n);
    CHECK(homes == n && steps > n && !early, "after that the song goes back to its own tempo: %d steps of half a percent on bar lines, %d of %d are home (%d wrong)", steps, homes, n, early);
    two(100, 103, 100); S.reach = 1000000; S.step_ppm = 5000; until(MXS_OUT); run_ms(1000); double p = S.d[1].ppm; S.l.touch = MXT_TEMPO; S.l.touched = 1; run_ms(60000);
    CHECK(p != 0 && S.d[1].ppm == p, "a hand on TEMPO: it stays where the hand has it");
    two(100, 103, 60); until(MXS_OUT); run_ms(1000); CHECK(S.homes == 1, "a fine range: the player's slider way home, as before");
}
/* ------------------------------------ hands in the new ones ------------------------------------ */
static void hands(void)
{
    int bad = 0;
    for (int i = 0; i < 60; i++) {
        two(93, 123, 60); S.no_echo = i & 1; until(i & 1 ? MXS_MIX : MXS_START); run_ms(rf() * (i & 1 ? 12000 : 300)); int d = rn(0, 1), to = rn(0, 2) * 60;
        for (int k = 0; k <= 20; k++) { S.d[d].level = 256 - (256 - to) * k / 20; S.l.touch = MXT_FADER; S.l.touched = (uint8_t)d; run_ms(40); }
        run_ms(4000); S.d[d].level = 256; run_ms(60000);
        if (S.clicks || S.m.st < MXS_PICK || S.m.st == MXS_YOURS || S.m.st == MXS_LEAVE) { bad++; printf("    fader %d to %d in %s: clicks %d state %d\n", d + 1, to, i & 1 ? "a fade" : "an echo", S.clicks, S.m.st); }
    }
    CHECK(!bad, "a fader moved in an echo or a fade: nothing jumps, and it goes on");
    bad = 0;
    for (int i = 0; i < 40; i++) {               /* HI and MID in a blend */
        two(124, 126, 60); until(MXS_MIX); run_ms(4000 + rf() * 6000); int d = rn(0, 1); if (i & 1) S.d[d].mids = 20; else S.d[d].highs = 200; run_ms(1500); bad += S.m.st != MXS_MIX || S.d[d].mid.now != 1 || S.d[d].high.now != 1;
    }
    CHECK(!bad, "HI or MID turned in a blend: ours on that deck is gone in a second and a half (%d)", bad);
    bad = 0;
    for (int i = 0; i < 60; i++) {               /* PLAY, CUE: all is the hand's */
        two(93, 123, 60); S.no_echo = i & 1; until(i & 1 ? MXS_MIX : MXS_START); run_ms(rf() * (i & 1 ? 14000 : 300)); S.l.touch = MXT_DECK; S.l.touched = (uint8_t)(i / 2 & 1); run_ms(12000);
        S.l.want = 0; run_ms(12000); bad += S.clicks || S.m.st != MXS_OFF || S.d[0].vol.now != 1 || S.d[1].vol.now != 1 || S.d[0].bass.now != 1 || S.d[1].bass.now != 1;
    }
    CHECK(!bad, "stopped in the middle of an echo or a fade: everything is the player's again (%d)", bad);
}
/* ------------------------------------ the samples ------------------------------------ */
static float RING[2 * FADE_ECHO_RING]; static fade_ch C;
static double g_ph; static void music(float *x, int n, double bpm) { for (int i = 0; i < n; i++, g_ph += 1 / 44100.) { double b = g_ph * bpm / 60, f = b - floor(b); x[2 * i] = x[2 * i + 1] = (float)(.5 * exp(-f * 6) * sin(339.3 * g_ph) + .2 * sin(2764 * g_ph) + .1 * sin(12000 * g_ph)); } }
static void echo_sound_test(void)
{
    double bpm = 128, peak = 0, tail = 0, jump = 0, own = 0, low = 0, low0 = 0, last = 0, rms[10] = { 0 }; int delay = (int)(60 / bpm * 44100), end = 0; float x[2 * 1024];
    memset(&C, 0, sizeof C); C.echo.ring = RING; fade_order(&C, 1, 1, 20); g_ph = 0;
    int same = 1; float y[2 * 1024];
    for (int at = 0; at < 88200; at += 256) { if (at == 256 * 60) fade_echo(&C.echo, ECHO_LISTEN, 0, 1); music(x, 256, bpm); memcpy(y, x, sizeof y); fade_block(&C, x, 256); same &= !memcmp(x, y, 8 * 256); for (int i = 0; i < 256; i++) { double s = x[2 * i]; if (at) own = fmax(own, fabs(s - last)); last = s; peak = fmax(peak, fabs(s)); } }
    CHECK(same, "listening for an echo leaves every sample as it is");
    fade_echo(&C.echo, ECHO_GO, delay, 1); fade_order(&C, 0, 1, 20); double lp = 0;
    for (int at = 0, n; at < 10 * delay; at += n) {
        n = rn(1, 700); music(x, n, bpm); fade_block(&C, x, n); if (at % 44100 < n) fade_order(&C, 0, 1, 20);
        for (int i = 0; i < n; i++) {
            double s = x[2 * i]; jump = fmax(jump, fabs(s - last)); last = s; if (at + i > 1000) tail = fmax(tail, fabs(s)); lp += .0072 * (s - lp); if (at + i > 4000) low = fmax(low, fabs(lp));
            int k = (at + i) / delay; if (k < 10) rms[k] += s * s / delay; if (s != 0) end = at + i;
        }
    }
    for (int i = 0; i < 44100; i++) { music(x, 1, bpm); lp += .0072 * (x[0] - lp); low0 = fmax(low0, fabs(lp)); }
    printf("  echo: song peak %.2f, tail %.2f; steepest step %.3f, the song's own %.3f; below 50 Hz %.3f of %.3f; the rounds in dB:", peak, tail, jump, own, low, low0); for (int i = 0; i < 9; i++) printf(" %.0f", 10 * log10(rms[i] + 1e-12)); putchar('\n');
    CHECK(tail <= .75 * peak, "the echo is never as loud as the song");
    CHECK(jump <= own * 1.02, "no step is larger than the song's own");
    CHECK(end <= FADE_ECHO_TIMES * delay + 700 && end > (FADE_ECHO_TIMES - 1) * delay && !C.echo.on, "it is over after %d beats, and exactly 0 then", FADE_ECHO_TIMES);
    CHECK(low < low0 * .25, "its bass is out");
    int falls = 1; for (int i = 1; i < 8; i++) falls &= rms[i] < rms[i - 1]; CHECK(falls, "each round is quieter than the one before");
    int bad = 0;
    for (int r = 0; r < 3000; r++) {             /* anything, in any order: it always ends, it never grows */
        double most = 0; memset(&C, 0, sizeof C); if (rn(0, 9)) C.echo.ring = RING; for (int i = 0; i < 2 * FADE_ECHO_RING; i += 97) RING[i] = 0; if (rn(0, 1)) fade_order(&C, 1, 1, 20);
        for (int at = 0; at < 60; at++) {
            int n = rn(1, 1024), what = rn(0, 12); for (int i = 0; i < 2 * n; i++) x[i] = (float)(rf() * 2 - 1); if (!rn(0, 200)) x[rn(0, 2 * n - 1)] = (float)NAN;
            if (what < 4) fade_echo(&C.echo, what, rn(0, 60000), (float)rf() * 1.2f);
            if (what == 5) fade_order(&C, rn(0, 1), rn(0, 1), rn(0, 300));
            if (what == 6) fade_tone(&C, (float)rf(), (float)rf(), rn(0, 300));
            fade_block(&C, x, n);
        }
        fade_order(&C, 0, 1, 20); fade_echo(&C.echo, ECHO_OFF, r & 1, 0);
        for (int at = 0; at < 12; at++) { memset(x, 0, sizeof x); for (int i = 0; i < 2048; i++) x[i] = .5f; fade_block(&C, x, 1024); for (int i = 0; i < 2048 && at > 2; i++) if (!(fabs(x[i]) <= most)) most = fabs(x[i]); }
        if (most != 0 || C.echo.on) bad++;
    }
    CHECK(!bad, "3000 times any orders in any order, also without memory and with broken samples: silent when it is told so (%d)", bad);
}
static void tone_test(void)
{
    static const int HZ[] = { 60, 200, 500, 1100, 2500, 5000, 9000 }; float x[2 * 512]; int same = 1; double g[4][7];
    static const float SETS[4][3] = { { 1, 1, 1 }, { 1, .35f, 1 }, { 1, 1, .35f }, { 0, .35f, .35f } };
    for (int k = 0; k < 4; k++) for (int h = 0; h < 7; h++) {
        memset(&C, 0, sizeof C); fade_order(&C, 1, SETS[k][0], 20); fade_tone(&C, SETS[k][1], SETS[k][2], 20); double in = 0, out = 0, w = 6.283185307 * HZ[h] / 44100; int at = 0;
        for (int b = 0; b < 90; b++) { float y[2 * 512]; for (int i = 0; i < 512; i++, at++) x[2 * i] = x[2 * i + 1] = y[2 * i] = y[2 * i + 1] = (float)(.5 * sin(w * at)); fade_block(&C, x, 512); if (!k) same &= !memcmp(x, y, sizeof x); if (b > 45) for (int i = 0; i < 512; i++) { in += y[2 * i] * y[2 * i]; out += x[2 * i] * x[2 * i]; } }
        g[k][h] = 10 * log10(out / in);
    }
    printf("  dB at 60, 200, 500, 1100, 2500, 5000, 9000 Hz: "); for (int k = 1; k < 4; k++) { printf(" %s", k == 1 ? "mids back:" : k == 2 ? "highs back:" : "bass out, both back:"); for (int h = 0; h < 7; h++) printf(" %.1f", g[k][h]); putchar(k < 3 ? ',' : '\n'); }
    CHECK(same, "bass, mids and highs all at 1: the samples are not touched");
    CHECK(g[1][3] < -8 && g[1][3] > -10 && g[1][0] > -1 && g[2][6] < -4 && g[2][0] > -.5 && g[2][1] > -1, "mids back: -9 dB at 1.1 kHz and the bass stays; highs back: the top goes, the rest stays");
    double step = 0, last = 0; memset(&C, 0, sizeof C); fade_order(&C, 1, 1, 20); int at = 0;
    for (int b = 0; b < 4000; b++) { if (!(b % 7)) { fade_tone(&C, (float)rf(), (float)rf(), 20); fade_order(&C, 1, 1, 20); } for (int i = 0; i < 64; i++, at++) x[2 * i] = x[2 * i + 1] = (float)(.5 * sin(.03 * at)); fade_block(&C, x, 64); for (int i = 0; i < 64; i++) { step = fmax(step, fabs(x[2 * i] - last)); last = x[2 * i]; } }
    CHECK(step < .5 * .03 * 1.3, "turned back and forth as fast as it goes: no step in the sound (%.4f, the tone itself %.4f)", step, .5 * .03);
}
static double cost(int what)                     /* ns for a block of 256 */
{
    float x[512]; struct timespec a, b; const int N = 20000;
    memset(&C, 0, sizeof C); C.echo.ring = RING; fade_order(&C, 1, 1, 20); music(x, 256, 120);
    if (what == 2) fade_order(&C, .5f, 1, 20);
    if (what == 3) fade_order(&C, .5f, 0, 20);
    if (what == 4) { fade_order(&C, .5f, 0, 20); fade_tone(&C, .4f, .4f, 20); }
    if (what >= 5) { fade_echo(&C.echo, ECHO_LISTEN, 0, 1); for (int i = 0; i < 200; i++) fade_block(&C, x, 256); }
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < N; i++) {
        if (!(i % 64) && what > 1 && what < 5) fade_order(&C, i & 64 ? .5f : .6f, what == 2 ? 1 : 0, 20);
        if (!(i % 64) && what == 5) fade_echo(&C.echo, ECHO_LISTEN, 0, 1);
        if (!(i % 400) && what == 6) { fade_echo(&C.echo, ECHO_LISTEN, 0, 1); C.echo.on = ECHO_LISTEN; C.echo.have = 32768; fade_echo(&C.echo, ECHO_GO, 20000, 1); fade_order(&C, 0, 1, 20); C.echo.seq--; }
        for (int k = 0; k < 512; k += 64) x[k] = .1f;
        fade_block(&C, x, 256);
    }
    clock_gettime(CLOCK_MONOTONIC, &b);
    return ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / N;
}
static void keys(void)
{
    int bad = 0; for (int a = 1; a <= 24; a++) for (int b = 1; b <= 24; b++) bad += mx_clash(a, b) != mx_clash(b, a);
    CHECK(!bad && !mx_clash(0, 5) && !mx_clash(1, 2) && !mx_clash(1, 3) && !mx_clash(1, 23) && !mx_clash(24, 2) && mx_clash(1, 4) && mx_clash(1, 5) && mx_clash(1, 13), "keys: the same number and the neighbours go together, all others clash");
}

static void bass_intro(void)
{
    two(128, 128, 64);
    SET[1].s.first_full = 16;
    S.style = S.l.style = MX_QUICK;
    until(MXS_MIX);
    int gradual = 0, missing = 0, early = 0;
    int64_t start, end;
    mx_bass_window(&S.m.plan, &start, &end);
    for (int i = 0; i < 30000 && S.m.st == MXS_MIX; i++) {
        run_ms(1);
        if (S.m.st != MXS_MIX) break;
        double old = S.d[0].bass.now, incoming = S.d[1].bass.now;
        if (true_beat(1) < 16 * Q && old < .98) early++;
        if (old > .05 && incoming > .05) gradual++;
        if (old * level(0) + (true_beat(1) >= 16 * Q ? incoming * level(1) : 0) < .35) missing++;
    }
    CHECK(end - start == 16 * Q && gradual > 5000 && !early && !missing, "four-bar bass change after a bass-free intro: overlap %d ms, early %d, missing %d", gradual, early, missing);
}

int main(void)
{
    keys(); far_apart(); no_grid(); blind(); wide(); hands(); echo_sound_test(); tone_test();
    memset(&W, 0, sizeof W); sets();
    bass_intro();
    printf("  cost of a block of 256 samples on this machine, ns: untouched %.0f, volume %.0f, and bass %.0f, and mids and highs %.0f, listening %.0f, echo %.0f\n", cost(1), cost(2), cost(3), cost(4), cost(5), cost(6));
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
