/* host_automix_test.c -- ExtendRR: host test of AUTOMIX (src/mods/automix/mix_*.c): whole evenings with made-up songs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is tests/automix_sim.h. What is measured is what really happens there (where the songs are, how loud each is),
 * not what automix thinks.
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
const char *__asan_default_options(void); const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }      /* that one check makes a million short calls 30 times slower */

/* ---------------------------------- one mix, as it was heard ---------------------------------- */
struct heard { int kind, style, bars, half, ppm; double start_ms, first_ms, worst_ms, end_ms; double loud_min, loud_max, bass_max; int at_line, to_line, kinds[2]; double x, bpm[2]; };
static struct heard H[600]; static int nh;
static struct { int on, lost, measured; double err_n, sum; } W;
static int is_line(const struct mx_song *s, int64_t beat) { for (int i = 0; i < s->lines; i++) if ((int64_t)s->line[i] << 16 == beat) return 1; return 0; }
static void watch(void)                          /* every ms */
{
    struct mx_run *m = &S.m; int o = m->cur, n = !o; struct heard *h = &H[nh];
    if (m->st == MXS_MIX && !W.on && nh < 600) {
        memset(h, 0, sizeof *h); W.on = 1; W.measured = 0;
        h->kind = m->plan.kind; h->style = S.style; h->bars = m->plan.bars; h->half = m->plan.half; h->ppm = m->plan.ppm; h->loud_min = 9;
        h->start_ms = (double)(true_beat(o) - m->plan.from) * 6e6 / 65536 / S.l.d[o].bpm_x100;
        h->bpm[0] = on(o)->bpm; h->bpm[1] = on(n)->bpm; h->kinds[0] = on(o)->kind; h->kinds[1] = on(n)->kind;
        h->at_line = is_line(&on(o)->s, m->plan.from); h->to_line = is_line(&on(o)->s, m->plan.to);
    }
    if (!W.on) return;
    if (m->st == MXS_MIX || m->st == MXS_OUT) {
        double a = level(o), b = level(n), l = a * a + b * b, low = a * a * S.d[o].bass.now * S.d[o].bass.now + b * b * S.d[n].bass.now * S.d[n].bass.now;
        if (l < h->loud_min) h->loud_min = l;
        if (l > h->loud_max) h->loud_max = l;
        if (low > h->bass_max) h->bass_max = low;
        if (a > .01 && b > .01 && S.d[o].plays && S.d[n].plays) {
            double off = (double)(true_beat(n) - mx_beat_of(&m->plan, true_beat(o))) * 6e6 / 65536 / S.l.d[n].bpm_x100;
            if (!W.measured) { h->first_ms = off; W.measured = 1; }
            if (b > .35 && fabs(off) > fabs(h->worst_ms)) { h->worst_ms = off; h->x = m->x; }
        }
        if (m->st == MXS_OUT && !h->end_ms && S.d[o].vol.now <= 0) h->end_ms = (double)(true_beat(o) - m->plan.to) * 6e6 / 65536 / S.l.d[o].bpm_x100;
        return;
    }
    W.on = 0; nh++;                              /* over: it went to PICK, or a hand took it */
}
static void clean_up(void) { W.on = 0; S.each = watch; }

/* ------------------------------------- whole evenings ------------------------------------- */
static struct ssong SET[40];
static double tempo_near(double b) { return b * (1 + (rf() - .5) * .08); }
static void evening(int style, int songs, int pattern)     /* pattern 0: near, 1: half and double too, 2: anything */
{
    double b = 100 + rf() * 45;
    for (int i = 0; i < songs; i++) {
        int kind = pattern == 2 ? rn(0, 3) : rn(0, 9) < 6 ? 0 : rn(0, 3) ? 1 : 3;
        double x = pattern == 2 && !rn(0, 2) ? 70 + rf() * 110 : tempo_near(b);
        if (pattern == 1 && rn(0, 1)) x = b > 110 ? b / 2 : b * 2;
        b = x < 80 ? x * 2 : x > 160 ? x / 2 : x;
        make_song(&SET[i], x, rn(48, 120), kind);
    }
    sim_new(SET, songs, style); clean_up();
    S.d[0].pos = SET[0].cue_ms;
    run_ms(2000);
    for (int i = 0; i < 3 * 60 * songs && S.m.st != MXS_OFF; i++) run_ms(2000);
}
static double db(double p) { return 10 * log10(p < 1e-9 ? 1e-9 : p); }
static void evenings(void)
{
    unsigned mixes = 0, changes = 0, ends = 0; int clicks = 0, sets = 0, played = 0, silent = 0, off_ok = 1, homes = 0; double slope = 0;
    for (int r = 0; r < 27; r++) {
        int n = rn(9, 14);
        evening(r % 3 == 2 ? (r / 3) % 3 : r % 3, n, r < 15 ? 0 : r < 21 ? 1 : 2);
        sets++; mixes += S.m.mixes; changes += S.m.changes; ends += S.m.ends; clicks += S.clicks; played += (int)(S.m.mixes + S.m.changes + S.m.ends);
        if (S.m.mixes + S.m.changes + S.m.ends != (unsigned)n - 1) { printf("    set %d: %u + %u + %u of %d songs, state %d, gone %d\n", r, S.m.mixes, S.m.changes, S.m.ends, n - 1, S.m.st, S.m.gone_why); off_ok = 0; }
        if (S.slope > slope) slope = S.slope;
        silent += S.silent > 12000; homes += S.homes;
        for (int d = 0; d < 2; d++) if (S.d[d].vol.to != 1 || S.d[d].bass.to != 1 || S.m.bent) off_ok = 0;
    }
    int on_line = 0, to_line = 0, any = 0, n = 0, late = 0, lens[3] = { 0 }, half = 0, end_ok = 0; double s_worst = 0, f_worst = 0, w_worst = 0, e_worst = 0, lmin = 9, lmax = 0, bmax = 0, sum = 0;
    for (int i = 0; i < nh; i++) {
        struct heard *h = &H[i];
        if (h->kind != MX_BLEND || h->end_ms == 0) continue;
        n++; on_line += h->at_line; to_line += h->to_line; any += h->at_line || h->to_line; half += h->half != 0; lens[h->bars >= 32 ? 2 : h->bars >= 16 ? 1 : 0]++;
        if (fabs(h->start_ms) > fabs(s_worst)) s_worst = h->start_ms;
        if (fabs(h->first_ms) > fabs(f_worst)) f_worst = h->first_ms;
        if (fabs(h->worst_ms) > fabs(w_worst)) w_worst = h->worst_ms;
        if (fabs(h->end_ms) > fabs(e_worst)) e_worst = h->end_ms;
        if (getenv("SHOW") && fabs(h->worst_ms) > 15) printf("    mix %d: style %d %d bars half %d %d ppm, first %.1f worst %.1f at x %.2f, songs %.1f to %.1f kinds %d %d\n", i, h->style, h->bars, h->half, h->ppm, h->first_ms, h->worst_ms, h->x, h->bpm[0], h->bpm[1], h->kinds[0], h->kinds[1]);
        late += fabs(h->worst_ms) > 15; sum += fabs(h->worst_ms); end_ok += fabs(h->end_ms) < 120;
        if (h->loud_min < lmin) lmin = h->loud_min;
        if (h->loud_max > lmax) lmax = h->loud_max;
        if (h->bass_max > bmax) bmax = h->bass_max;
    }
    printf("  %d sets, %d changes of song: %u mixes, %u clean changes, %u at the end\n", sets, played, mixes, changes, ends);
    printf("  %d mixes measured: %d of 32 bars, %d of 16, %d of 8; %d at half or double tempo; begin on a line %d, end on one %d\n", n, lens[2], lens[1], lens[0], half, on_line, to_line);
    printf("  begin %.1f ms off at most; beats %.1f ms when first heard, %.1f ms at worst (mean of the worst %.1f), %d over 15 ms; end %.1f ms\n", s_worst, f_worst, w_worst, sum / n, late, e_worst);
    printf("  loudness %.1f to %.1f dB, bass at most %.1f dB, steepest %.3f of full per ms, %d clicks\n", db(lmin), db(lmax), db(bmax), slope, clicks);
    CHECK(n >= 200, "at least 200 mixes (%d)", n);
    CHECK(off_ok, "every set went from its first song to its last one, and all is the player's again");
    CHECK(any >= n * .99, "every mix begins or ends where a phrase of the old song does (%d of %d)", any, n);
    CHECK(fabs(s_worst) < 1000 && fabs(e_worst) < 150, "begins in time, or as soon as the beats are together, and ends in time");
    CHECK(fabs(f_worst) < 35 && fabs(w_worst) < 10, "the beats are together by the time the new song is louder than -9 dB, and stay so (%.1f ms)", w_worst);        /* a start may come 25 ms late, automix_sim.h */
    CHECK(db(lmin) > -1.2 && db(lmax) < 1.8, "loudness stays within 2 dB");
    CHECK(db(bmax) < .5, "never two basses");
    CHECK(clicks == 0 && slope < .0525, "nothing jumps: no gain moves faster than all of it in 20 ms");
    CHECK(silent == 0, "no hole between two songs");
    (void)late; (void)end_ok; (void)homes;
}

/* --------------------------------------- the sound itself --------------------------------------- */
/* Two songs of our own making (kick, bass, a chord, a hi-hat) through the filter and the gain of fade_dsp.h, as automix orders it */
static struct { double k_out, k_in, jump_out, jump_in, bar_all, bar_low, low, last[2][2]; int n; double all[400], bass[400]; } Z;
static float tone_of(int d, double ms_)
{
    struct sdeck *k = &S.d[d]; double p = (k->pos + ms_) / 1000, b = p * on(d)->bpm / 60, f = b - floor(b), w = 6.283185307; int hat = ((int)(b * 4) & 3) == 2;
    return !k->plays ? 0 : (float)(.55 * exp(-f * 7) * sin(w * 52 * p) + .22 * (f > .45) * sin(3.14159265 * (f - .45) / .55) * sin(w * 78 * p) + .06 * sin(w * (d ? 330 : 440) * p) + .05 * sin(w * (d ? 495 : 660) * p) + .05 * hat * exp(-(b * 4 - floor(b * 4)) * 9) * sin(w * 7900 * p));
}
static void sound(void)
{
    float x[2][88]; double lp = .017;
    watch();
    for (int d = 0; d < 2; d++) for (int i = 0; i < 44; i++) x[d][2 * i] = x[d][2 * i + 1] = tone_of(d, i / 44.1);
    for (int i = 0; i < 44; i++) { double y = x[0][2 * i] + x[1][2 * i], j = fabs(y - 2 * Z.last[0][0] + Z.last[0][1]); if (S.t > 9100 && j > Z.jump_in) Z.jump_in = j; Z.last[0][1] = Z.last[0][0]; Z.last[0][0] = y; }
    for (int d = 0; d < 2; d++) fade_block(&S.d[d].f, x[d], 44);
    for (int i = 0; i < 44; i++) {
        double y = x[0][2 * i] + x[1][2 * i], j = fabs(y - 2 * Z.last[1][0] + Z.last[1][1]);
        if (S.t > 9100 && j > Z.jump_out) Z.jump_out = j;
        Z.last[1][1] = Z.last[1][0]; Z.last[1][0] = y; Z.low += lp * (y - Z.low); Z.bar_all += y * y; Z.bar_low += Z.low * Z.low;
    }
    if ((int)S.t % 1900 == 0) { if (Z.n < 400) { Z.all[Z.n] = Z.bar_all / 1900 / 44; Z.bass[Z.n++] = Z.bar_low / 1900 / 44; } Z.bar_all = Z.bar_low = 0; }
}
static void sounds(void)
{
    double lo = 0, hi = 0, blo = 0, bhi = 0, jump = 0; int n = 0;
    for (int r = 0; r < 6; r++) {
        make_song(&SET[0], 126.3, 48, r & 1); make_song(&SET[1], r == 3 ? 63.4 : 125.2 + r, 60, 0);
        sim_new(SET, 2, r == 5 ? MX_CUT : r & 1 ? MX_QUICK : MX_SMOOTH); memset(&Z, 0, sizeof Z); W.on = 0; S.each = sound; S.every = 1;
        S.d[0].pos = SET[0].s.len_ms * .1; run_ms(9000);
        for (int i = 0; i < 400 && !S.m.mixes && !S.m.changes; i++) run_ms(500);
        run_ms(8000); n += (int)(S.m.mixes + S.m.changes);
        double ref = 0, bref = 0, nref = 0, nb = 0; for (int i = 1; i < 5; i++) { ref += Z.all[i] / 4; bref += Z.bass[i] / 4; nref += Z.all[Z.n - i] / 4; nb += Z.bass[Z.n - i] / 4; }
        for (int i = 5; i < Z.n; i++) {
            double a = db(Z.all[i] / fmin(ref, nref)), A = db(Z.all[i] / fmax(ref, nref)), b = db(Z.bass[i] / fmin(bref, nb)), B = db(Z.bass[i] / fmax(bref, nb));
            if (a < lo) lo = a;
            if (A > hi) hi = A;
            if (b < blo) blo = b;
            if (B > bhi) bhi = B;
        }
        if (getenv("SHOW")) printf("   r%d %u %u lo %.1f blo %.1f bars %d why %d end %d ms left %.1f jump %.2f\n", r, S.m.mixes, S.m.changes, lo, blo, S.m.plan.bars, S.m.plan.why, Z.n, (SET[0].s.len_ms - S.d[0].pos) / 1000, Z.jump_out / Z.jump_in);
        if (Z.jump_out / Z.jump_in > jump) jump = Z.jump_out / Z.jump_in;
        S.each = 0;
    }
    printf("  the sound of %d changes: loudness %.1f to %+.1f dB against the two songs alone, below 120 Hz %.1f to %+.1f dB, sharpest corner %.2f of the songs' own\n", n, lo, hi, blo, bhi, jump);
    CHECK(n == 6 && lo > -3 && hi < 2.5 && blo > -3.5 && bhi < 2, "heard through the real filter: no hole and no bump, and one bass");
    CHECK(jump < 1.05, "no click: no corner in the sound is sharper than the songs have themselves");
}

/* ------------------------------------------ a hand ------------------------------------------ */
static const char *const HAND[] = { "", "fader", "crossfader", "EQ", "TRIM", "jog", "PLAY", "CUE", "TEMPO", "pad", "SYNC" };
static struct { double from, len; int a[2], b[2], what; } MV;        /* the faders on their way */
static double pressed;                           /* PLAY by a hand: a song may come up from nothing in 20 ms there, it begins */
static struct { int on, bad_step, bad_play, bad_tempo, tempos, plays[2], stops[2]; double v[2], b[2], steepest; } G;
static void guard(void)                          /* every ms after a hand took over */
{
    if (MV.len) {
        if ((int)S.t % 50 == 0) { S.l.touch = (uint8_t)MV.what; S.l.touched = MV.a[0] == MV.b[0]; }
        double x = (S.t - MV.from) / MV.len; x = x > 1 ? 1 : x;
        for (int d = 0; d < 2; d++) { int v = (int)lrint(MV.a[d] + (MV.b[d] - MV.a[d]) * x); if (MV.what == MXT_EQ) S.d[d].low = v; else S.d[d].level = v; }
        if (x >= 1) MV.len = 0;
    }
    watch();
    if (S.m.st >= MXS_PICK && S.m.st <= MXS_OUT) G.on = 0;           /* it has gone on by itself, the hand rested long enough */
    if (!G.on) return;
    for (int d = 0; d < 2; d++) {
        struct sdeck *k = &S.d[d]; double by = fabs(k->vol.now - G.v[d]), bb = fabs(k->bass.now - G.b[d]);
        if (level(d) > 0 && by > G.steepest) G.steepest = by;
        if (level(d) > 0 && S.t - pressed > 60 && (by > 1 / 200. || (bb > 1 / 15. && MV.what != MXT_EQ))) { G.bad_step++; if (getenv("SHOW") && G.bad_step < 3) printf("    step %s deck %d: vol %.3f to %.3f bass %.3f to %.3f level %d state %d quiet %d blend %d\n", HAND[S.m.touch], d + 1, G.v[d], k->vol.now, G.b[d], k->bass.now, k->level, S.m.st, S.m.quiet, S.m.blend); }        /* never faster than a hand */
        G.v[d] = k->vol.now; G.b[d] = k->bass.now;
        if (S.plays_by_us[d] != G.plays[d]) G.bad_play++;
        if (S.stops_by_us[d] != G.stops[d] && !(S.m.quiet & (1 << d))) G.bad_play++;
        G.plays[d] = S.plays_by_us[d]; G.stops[d] = S.stops_by_us[d];
    }
    if (S.tempos != G.tempos) G.bad_tempo++;
    G.tempos = S.tempos;
}
static void guard_on(void) { memset(&G, 0, sizeof G); G.on = 1; G.tempos = S.tempos; for (int d = 0; d < 2; d++) { G.v[d] = S.d[d].vol.now; G.b[d] = S.d[d].bass.now; G.plays[d] = S.plays_by_us[d]; G.stops[d] = S.stops_by_us[d]; } }
static void move(int what, int a0, int a1, int ms) { MV.what = what; for (int d = 0; d < 2; d++) MV.a[d] = what == MXT_EQ ? S.d[d].low : S.d[d].level; MV.b[0] = a0; MV.b[1] = a1; MV.from = S.t; MV.len = ms; }
static void touch(int what, int d)               /* the module hears of it, and the player does it */
{
    struct sdeck *k = &S.d[d]; int o = !d;
    if (what == MXT_FADER) { int to[2] = { S.d[0].level, S.d[1].level }; to[d] = rn(0, 1) ? 0 : rn(0, 200); move(what, to[0], to[1], rn(150, 2500)); }
    if (what == MXT_CROSS) { int to[2] = { 256, 256 }; to[d] = 0; move(what, to[0], to[1], rn(300, 3000)); }
    if (what == MXT_EQ) { int to[2] = { S.d[0].low, S.d[1].low }; to[d] = rn(0, 255); move(what, to[0], to[1], rn(150, 1500)); }
    if (what == MXT_JOG && k->plays) k->pos += rn(-40, 40);
    if (what == MXT_PLAY) { pressed = S.t; if (k->armed) { k->stop_at = S.t + 3; k->armed = 0; } else { k->start_at = S.t + 3; k->armed = 1; } }
    if (what == MXT_CUE) { if (k->armed) { k->armed = 0; k->plays = 0; } k->pos = on(d)->cue_ms; }
    if (what == MXT_TEMPO) { S.hand_ppm[d] = rn(-20000, 20000); k->ppm = S.hand_ppm[d]; }
    if (what == MXT_SYNC) k->sync = !k->sync;
    S.l.touch = (uint8_t)what; S.l.touched = (uint8_t)d; (void)o;
}
static void hands(void)
{
    int n[11] = { 0 }, in[9] = { 0 }, steps = 0, plays = 0, tempo = 0, stuck = 0, own_ok = 0, back = 0, self = 0, clicks = 0, late = 0, sets = 0; double steepest = 0;
    for (int r = 0; r < 900; r++) {
        make_song(&SET[0], 100 + rf() * 40, 60, r % 5 == 4); make_song(&SET[1], tempo_near(SET[0].bpm), 60, r % 7 == 6); make_song(&SET[2], tempo_near(SET[1].bpm), 60, 0);
        sim_new(SET, 3, r % 3); memset(&MV, 0, sizeof MV); G.on = 0; W.on = 0; S.each = guard;
        S.d[0].pos = SET[0].s.len_ms * (r % 4 ? .5 : .1); S.d[0].rec = 1;
        run_ms(9000);                            /* loaded and planned by now */
        int want = r % 6 == 0 ? MXS_READY : r % 6 == 1 ? MXS_START : r % 6 == 2 ? MXS_OUT : MXS_MIX;
        for (int i = 0; i < 400000 && S.m.st != want && S.m.st != MXS_OFF; i++) run_ms(1);
        if (S.m.st != want) { late++; continue; }
        if (want == MXS_MIX) { int bars = S.m.plan.bars; run_ms(rf() * bars * 4 * 60000 / SET[0].bpm); }
        else run_ms(rn(0, want == MXS_READY ? 4000 : 25));
        if (S.m.st < MXS_READY || S.m.st > MXS_OUT) { late++; continue; }
        static const int TAKES[] = { MXT_PLAY, MXT_CUE, MXT_DECK };   /* what helps only: tests/host_automixhands_test.c */
        int what = TAKES[rn(0, S.m.st == MXS_READY ? 1 : 2)], d = what == MXT_CUE && S.m.st == MXS_READY ? S.m.cur : rn(0, 1), clicks0 = S.clicks;
        n[what]++; in[S.m.st]++; sets++;
        touch(what, d); see(); S.l.touch = (uint8_t)what;
        mx_step(&S.m, &S.l, &S.p); S.l.touch = 0; guard_on();
        if (S.m.st != MXS_YOURS) { printf("    %s in state %d: not taken over\n", HAND[what], S.m.st); stuck++; }
        run_ms(4000);
        /* and then what a DJ does: one of the two is brought out, and stopped */
        int out = rn(0, 1), lv[2]; for (int i = 0; i < 2; i++) lv[i] = i == out ? 0 : 256;
        if (S.d[0].plays && S.d[1].plays) { move(MXT_FADER, lv[0], lv[1], rn(300, 6000)); run_ms(7000); }
        if (S.m.st == MXS_YOURS && !S.m.blend) run_ms(300);          /* one that ended just now: its gain is on its way back */
        if (S.m.st >= MXS_PICK && S.m.st <= MXS_OUT) own_ok++;       /* the songs ended meanwhile: on it goes, and what it loads is silent */
        else if (S.m.blend || S.d[0].vol.now != 1 || S.d[1].vol.now != 1 || S.d[0].bass.now != 1 || S.d[1].bass.now != 1) {
            if (S.d[0].plays || S.d[1].plays) { printf("    %s of deck %d: not all given back: %.2f %.2f, bass %.2f %.2f, plays %d %d level %d %d\n", HAND[what], d + 1, S.d[0].vol.now, S.d[1].vol.now, S.d[0].bass.now, S.d[1].bass.now, S.d[0].plays, S.d[1].plays, S.d[0].level, S.d[1].level); stuck++; }
        } else own_ok++;
        steps += G.bad_step; plays += G.bad_play; tempo += G.bad_tempo; if (G.steepest > steepest) steepest = G.steepest;
        if (getenv("SHOW") && S.clicks != clicks0) printf("    click %s deck %d: %d, songs %d %d, level %d %d\n", HAND[what], d + 1, S.clicks - clicks0, S.d[0].plays, S.d[1].plays, S.d[0].level, S.d[1].level);
        clicks += what == MXT_PLAY || what == MXT_CUE ? 0 : S.clicks - clicks0;
        G.on = 0;
        if (S.d[0].plays == S.d[1].plays) continue;                  /* PUSH: continue */
        S.d[0].level = S.d[1].level = 256; S.d[0].sync = S.d[1].sync = 0;
        if (r & 1) { run_ms(21000); if (S.m.st == MXS_YOURS) { printf("    %s: it did not go on by itself\n", HAND[what]); stuck++; } self++; continue; }       /* or nothing at all */
        S.l.push = 1; run_ms(3000);
        back += S.m.st == MXS_PICK || S.m.st == MXS_READY || S.m.st == MXS_START;
        if (S.m.st == MXS_YOURS) { printf("    %s: PUSH did not carry on\n", HAND[what]); stuck++; }
    }
    printf("  %d touches:", sets); for (int i = 1; i < 11; i++) printf(" %s %d", HAND[i], n[i]); printf("\n  while ready %d, started %d, mixing %d, at the end %d (%d too late); carried on with PUSH %d, by itself %d\n", in[MXS_READY], in[MXS_START], in[MXS_MIX], in[MXS_OUT], late, back, self);
    printf("  steepest %.4f of full per ms\n", steepest);
    CHECK(sets > 700, "enough touches");
    CHECK(!stuck, "PLAY, CUE and pads give the mix to the hand at once, and at the end all is the hand's (%d of %d)", own_ok, sets);
    CHECK(!steps, "no volume moves faster than all of it in 200 ms, unless the hand does it");
    CHECK(!plays && !tempo, "no song is started or stopped and no tempo touched after that, but the one nobody has heard");
    CHECK(!clicks, "nothing is cut off");
}
/* -------------------------------------- off, and what goes wrong -------------------------------------- */
static void offs(void)
{
    int bad = 0, n = 0, in[9] = { 0 }, mute = 0, came = 0;
    for (int r = 0; r < 200; r++) {
        make_song(&SET[0], 124, 60, 0); make_song(&SET[1], 126, 60, 0); make_song(&SET[2], 125, 60, 0);
        sim_new(SET, 3, r % 3); S.d[0].pos = SET[0].s.len_ms * .4; MV.len = 0; G.on = 0; S.each = guard;
        run_ms(r <= 150 && rn(0, 1) ? rn(500, 100000) : 9000);
        if (r % 2 && r <= 150) for (int i = 0; i < 300000 && S.m.st != MXS_MIX; i++) run_ms(1);
        if (r <= 150) run_ms(rn(0, 8000));
        if (!S.l.want) continue;                 /* the last song was over already */
        in[S.m.st]++; n++;
        if (r > 150) for (int i = 0; i < 100000 && S.m.st != MXS_START; i++) run_ms(1);
        if (r > 150) run_ms(rn(5, 2000));
        int silent = S.m.st == MXS_START && S.d[!S.m.cur].plays && S.d[!S.m.cur].vol.now == 0 && S.l.d[S.m.cur].plays && S.l.d[S.m.cur].left_ms > 2000 ? !S.m.cur : -1;
        int ends = silent >= 0 && S.l.d[!silent].left_ms < 10100;      /* the one that is heard comes to its end meanwhile: then it is quiet, as with Automix off */
        S.l.want = 0; run_ms(60); guard_on(); run_ms(10000);
        if (silent >= 0) { mute++; came += S.d[silent].plays; }
        if (S.m.st != MXS_OFF || G.bad_step || S.clicks || S.d[0].vol.now != 1 || S.d[1].vol.now != 1 || S.d[0].bass.now != 1 || S.d[1].bass.now != 1 || !(S.d[0].plays || S.d[1].plays || ends)) { bad++; printf("    off: state %d steps %d clicks %d plays %d %d vol %.2f %.2f bass %.2f %.2f gone %d\n", S.m.st, G.bad_step, S.clicks, S.d[0].plays, S.d[1].plays, S.d[0].vol.now, S.d[1].vol.now, S.d[0].bass.now, S.d[1].bass.now, S.m.gone_why); }
    }
    CHECK(mute > 5 && !came, "a song that nobody has heard yet is stopped then, it does not come up (%d times)", mute);
    CHECK(!bad, "switched off at %d moments (%d of them in a mix): all is the player's within ten seconds, nothing jumps, a song plays on", n, in[MXS_MIX]);
}
static void three(int style) { make_song(&SET[0], 124, 60, 0); make_song(&SET[1], 126, 60, 0); make_song(&SET[2], 125, 60, 0); sim_new(SET, 3, style); G.on = 0; MV.len = 0; S.each = watch; W.on = 0; }
/* the player's own sound; the deck a song is being loaded on may be kept silent */
static int all_own(void) { int ok = 1; for (int d = 0; d < 2; d++) ok &= (S.d[d].vol.now == 1 && S.d[d].bass.now == 1) || (S.m.st == MXS_PICK && d != S.m.cur && !S.d[d].plays); return ok; }
static void wrongs(void)
{
    three(0); S.fail_load = 1; run_ms(20000);
    CHECK(S.m.st == MXS_READY && S.loads == 2 && S.d[1].there, "a song cannot be loaded: the next one is taken");
    three(0); S.songs = 40; S.fail_load = 99; run_ms(60000);
    CHECK(S.m.st == MXS_OFF && S.m.gone_why == MXO_LOAD && S.loads == 3 && S.d[0].plays && all_own(), "three in a row: off, and the song plays on");
    three(0); S.no_start = 1; int seen = 0; for (int i = 0; i < 130 && !seen; i++) { run_ms(1000); seen = S.m.gave_up; }
    run_ms(1500);
    CHECK(seen == 1 && S.d[0].plays && all_own() && !S.clicks, "the new song does not start: no mix, the old one plays on"); run_ms(120000);
    CHECK(S.m.mixes + S.m.changes + S.m.ends >= 1, "and a later place, or its end, is used");
    three(0); S.no_stop = 1; for (int i = 0; i < 200 && !S.m.mixes; i++) run_ms(1000); run_ms(3000);
    CHECK(S.m.mixes == 1 && S.stops_by_us[0] == 2 && !S.d[0].plays && all_own() && !S.clicks, "the old song does not stop at the first time: once more, unheard");
    three(0); for (int i = 0; i < 200 && S.m.st != MXS_MIX; i++) run_ms(500); run_ms(5000); S.d[1].plays = S.d[1].armed = S.d[1].there = 0; run_ms(1500);        /* the stick is pulled in the middle */
    CHECK(S.d[0].plays && S.d[0].vol.now == 1 && S.d[0].bass.now == 1, "the new song is gone in the middle of the mix: the old one comes back up");
    three(0); for (int i = 0; i < 200 && S.m.st != MXS_MIX; i++) run_ms(500); run_ms(5000); S.d[0].plays = S.d[0].armed = S.d[0].there = 0; run_ms(1500);
    CHECK(S.d[1].plays && all_own(), "the old one is gone: the new one is all there");
    three(0); run_ms(9000); S.d[1].there = 0; S.d[1].rec = 0; run_ms(8000);
    CHECK(S.m.st == MXS_READY && S.d[1].there && S.loads == 2, "the loaded song goes away before the mix: another one is loaded");
    three(0); run_ms(9000); S.l.problem = MXP_FADERS; S.d[0].level = S.d[1].level = 40; for (int i = 0; i < 260 && S.m.st == MXS_READY; i++) run_ms(500);
    run_ms(3000); for (int i = 0; i < 9 && !all_own(); i++) run_ms(20);
    CHECK(!S.m.mixes && !S.m.changes && S.m.ends == 1 && all_own() && S.d[1].plays, "a fader is down when it should begin: no mix, the next song comes when this one has ended");
    for (int i = 0; i < 40; i++) {
        make_song(&SET[1], 126, rn(4, 20), rn(0, 3)); make_song(&SET[0], 124, rn(6, 30), rn(0, 3)); make_song(&SET[2], 125, 60, 0); sim_new(SET, 3, i % 3); S.each = 0;
        run_ms(400000); if (S.m.st != MXS_OFF || S.m.gone_why != MXO_LAST || S.clicks || !all_own()) { printf("    short %d: state %d gone %d, %u %u %u\n", i, S.m.st, S.m.gone_why, S.m.mixes, S.m.changes, S.m.ends); seen = 99; }
    }
    CHECK(seen != 99, "40 sets with songs of 8 to 60 seconds: each comes to its end, nothing jumps");
}
static void wishes(void)
{
    three(1); run_ms(9000); S.l.push = 1; run_ms(6000);
    CHECK(S.loads == 2 && S.m.st == MXS_READY && S.d[1].song == 2, "PUSH: another song");
    three(1); run_ms(9000); S.l.hold = 1; run_ms(200); int held = S.m.held; for (int i = 0; i < 200 && S.m.st == MXS_READY; i++) run_ms(1000);
    CHECK(held && !S.m.mixes && S.d[1].plays && S.m.ends == 1, "HOLD: this song plays to its end, then comes the next one");
    three(0); S.d[1].there = 1; S.d[1].rec = 7; S.d[1].song = 2; run_ms(3000);
    CHECK(!S.loads && S.m.st == MXS_READY, "a song that is already on the free deck is the next one");
    three(0); run_ms(9000); S.d[1].rec = 55; S.d[1].song = 2; run_ms(2000);
    CHECK(S.m.st == MXS_READY && S.loads == 1 && S.m.rec[1] == 55 && S.m.planned, "a hand loads another one: that is the next one");
    three(0); S.d[1].sync = 1; for (int i = 0; i < 200 && !S.m.mixes; i++) run_ms(1000);
    CHECK(S.m.mixes == 1 && !S.tempos && fabs(H[nh - 1].worst_ms) < 25, "SYNC is on: it has the tempo, we do not touch it (%.1f ms)", H[nh - 1].worst_ms);
    three(0); S.d[1].there = S.d[1].plays = S.d[1].armed = 1; S.d[1].song = 1; run_ms(3000); int two = S.m.st == MXS_SETUP && S.m.problem == MXP_TWO; S.d[0].plays = S.d[0].armed = 0; run_ms(500);
    CHECK(two && S.m.cur == 1 && S.m.st > MXS_SETUP, "two songs play: it waits until one is out");
    three(0); S.d[1].armed = 1; run_ms(9000);
    CHECK(S.m.st == MXS_READY && !S.d[1].plays && all_own() && S.clicks == 0, "the free deck stands at its end, still in play: nothing starts by itself");
    int fine = 0; double worst = 0, off = 0;
    for (int i = 0; i < 30; i++) {
        three(i % 3); S.auto_start = 1; S.loud_max = 0; run_ms(9000); int good = S.m.st == MXS_READY && !S.d[1].plays && S.clicks == 0 && S.loads == 1 && S.d[1].pos - on(1)->cue_ms < 150 && S.loud_max < 1.001;
        for (int k = 0; k < 200 && !S.m.mixes && !S.m.changes; k++) run_ms(1000);
        fine += good && S.m.mixes + S.m.changes == 1 && !S.clicks; if (S.m.mixes && fabs(H[nh - 1].start_ms) > worst) worst = fabs(H[nh - 1].start_ms);
        if (S.m.mixes && fabs(H[nh - 1].worst_ms) > off) off = fabs(H[nh - 1].worst_ms);
    }
    /* it is heard as soon as its beats are together (mix_door.h): some hundredths after the line, not at once and a little off */
    CHECK(fine == 30 && worst < 150 && off < 25, "AUTO CUE is off: the new song starts by itself, unheard, is stopped again and still begins in time (%d of 30, heard %.0f ms after its place at most, the beats %.1f ms apart at most)", fine, worst, off);
}
/* ------------------------------------ it never goes off by a hand ------------------------------------ */
static void on_it_goes(void)
{
    three(0); S.d[0].plays = S.d[0].armed = 0; S.d[1].there = 0; run_ms(2000); int wait = S.m.st == MXS_SETUP && S.m.problem == MXP_PLAY && !S.loads;
    S.l.touch = MXT_PLAY; S.l.touched = 0; run_ms(4000); int none = !S.loads; S.l.touch = MXT_PLAY; S.l.touched = 1; run_ms(9000);
    CHECK(wait && none && S.loads >= 1 && S.d[1].plays && !S.d[0].plays && S.m.st >= MXS_PICK && S.m.cur == 1, "PLAY on an empty deck: it brings the first song, too");
    three(0); run_ms(9000); S.d[0].stop_at = S.t + 1; S.d[0].armed = 0; S.l.touch = MXT_PLAY; S.l.touched = 0; run_ms(60000);
    int still = S.m.st == MXS_YOURS && !S.d[0].plays && !S.d[1].plays && !S.m.wait; S.d[0].start_at = S.t + 1; S.d[0].armed = 1; S.l.touch = MXT_PLAY; run_ms(4000); int soon = S.m.st == MXS_YOURS && S.m.wait == 5; run_ms(6000);
    CHECK(still && soon && S.m.st == MXS_READY, "PLAY stops the song: it waits as long as it takes, and goes on 8 s after it plays again (state %d, wait %d)", S.m.st, S.m.wait);
    three(0); run_ms(9000); still = 1; for (int t = MXT_FADER; t <= MXT_SEARCH; t++) if (t != MXT_PLAY) { S.l.touch = (uint8_t)t; S.l.touched = 1; run_ms(300); still &= S.m.st == MXS_READY; S.d[1].pos = 900 * t; run_ms(300); }
    CHECK(still && S.m.planned && S.m.pos_ms == (int)S.d[1].pos && S.loads == 1, "a hand prepares something on the deck that waits: it is planned from where it stands now, nothing stops");
    three(0); run_ms(9000); S.l.touch = MXT_CUE; S.l.touched = 0; for (int i = 0; i < 40 && !(S.m.mixes + S.m.changes + S.m.ends); i++) { run_ms(5000); if (i < 30) { S.l.touch = MXT_CUE; S.l.touched = 0; } }
    CHECK(S.d[1].song == 1 && (S.m.mixes + S.m.changes + S.m.ends >= 1 || (S.m.cur == 1 && S.d[1].plays)) && S.m.st > MXS_SETUP, "touched again and again until the song has ended: the next one starts all the same");
    three(0); run_ms(9000); S.d[0].rec = 77; S.d[0].song = 2; S.d[0].pos = 0; S.l.touch = MXT_LOAD; S.l.touched = 0; run_ms(12000);
    CHECK(S.m.st == MXS_READY && S.m.rec[0] == 77 && S.m.cur == 0, "a hand loads another song on the deck that plays: it goes on from that one");
    three(0); S.l.down = 1; run_ms(5000); wait = S.m.st == MXS_SETUP && !S.loads; S.l.down = 0; run_ms(9000);
    CHECK(wait && S.m.st == MXS_READY, "a song that only sounds because a pad or CUE is held does not count");
    for (int bad = 0; bad < 2; bad++) {
        three(0); S.songs = 4; make_song(&SET[3], 126, 60, 0); S.l.problem = bad ? MXP_CROSS : MXP_FADER2; S.d[1].level = 40; run_ms(9000); int said = S.m.problem == S.l.problem && S.m.st == MXS_READY && S.loads == 1;
        for (int i = 0; i < 260 && S.m.st == MXS_READY; i++) run_ms(500);
        run_ms(12000); int same = S.d[0].plays && !S.d[1].plays && S.d[0].song == 1 && S.m.ends == 1 && S.m.cur == 0 && S.m.st == MXS_READY; S.l.problem = 0; S.d[1].level = 256;
        for (int i = 0; i < 260 && !S.m.mixes; i++) run_ms(500);
        CHECK(said && same && S.m.mixes == 1 && S.d[1].song > 1, "%s: it is said, the next song comes on the same deck at the end, and with the fader up it mixes again", bad ? "the crossfader is on the one side" : "fader 2 is down");
    }
    three(0); S.no_start = 99; S.l.problem = 0; run_ms(1000); for (int i = 0; i < 400 && S.m.st; i++) run_ms(1000);
    CHECK(S.m.st == MXS_OFF && (S.m.gone_why == MXO_START || S.m.gone_why == MXO_LAST) && all_own(), "nothing starts any more: off, and it says why (%d)", S.m.gone_why);
    three(0); S.songs = 3; run_ms(20000); S.next = 2; int l0 = S.loads; S.l.anew = 1; run_ms(60); S.l.anew = 0; run_ms(6000);
    CHECK(S.loads == l0 + 1 && S.m.st == MXS_READY && S.d[1].song == 2, "a setting is changed long before the mix: another next song");
    three(0); for (int i = 0; i < 400 && !(S.m.st == MXS_READY && S.m.planned && S.m.secs < 12); i++) run_ms(500);
    l0 = S.loads; S.l.anew = 1; for (int i = 0; i < 40 && S.m.st == MXS_READY; i++) run_ms(500);
    CHECK(S.loads == l0 && S.m.st > MXS_READY, "just before it: the mix goes on as planned"); S.l.anew = 0;
}

int main(void)
{
    evenings();
    sounds();
    hands();
    offs();
    wrongs();
    wishes();
    on_it_goes();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
