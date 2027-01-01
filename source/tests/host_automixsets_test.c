/* host_automixsets_test.c -- ExtendRR: host test of AUTOMIX: switched on at any place of a song, tempos 0 to 8 % apart, SYNC and the
 * slider left anywhere, a hand in the middle, and the changes of 26 December 2026 as the player's log has them (test14).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is tests/automix_sim.h. Counted is what the room hears: how long both songs sound together, how far their beats are apart
 * then, at what speed the new one comes in, and holes and jumps. SHOW=1 prints every change that is not a blend.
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

static struct ssong SET[3];
/* one change of song, as it was heard */
static struct { int old, on, kind, loads, gave_up, songs_seen; double both, apart, speed, from_ms, phase; int first, by; } C;
static void ear(void)                            /* every ms */
{
    int o = C.old, n = !o; double a = level(o), b = level(n);
    if (S.m.gave_up > (unsigned)C.gave_up) C.gave_up = (int)S.m.gave_up;
    if (S.m.st >= MXS_START && S.m.st <= MXS_OUT) C.kind = S.m.plan.kind;
    if (b > .06 && S.d[n].plays && on(n)->bpm > 0) {
        if (!C.first) { C.first = 1; C.from_ms = S.t; C.speed = on(n)->bpm * (1 + S.d[n].ppm * 1e-6); }
        if (a > .1 && b > .1) C.both += 1;
        if (a > .1 && b > .2 && on(o)->s.beats && on(n)->s.beats && S.m.st == MXS_MIX && S.m.plan.kind == MX_BLEND) {
            double off = fabs((double)(true_beat(n) - mx_beat_of(&S.m.plan, true_beat(o))) * 6e4 / 65536 / C.speed);
            if (off > C.apart) C.apart = off;
            double by = (double)((true_beat(n) - true_beat(o)) & 0xffff) / 65536; by = fabs(by > .5 ? by - 1 : by) * 6e4 / C.speed; if (by > C.phase) C.phase = by;
        }
    }
}
/* what stands there: old and new song, how much of the old one is left (s), and how the player is set */
struct set { double bpm[2], left; int kind[2], deck, style, range, sync, master; double held, slider; int level, now, no_echo, late, hand; };
static void begin(const struct set *x)
{
    int o = x->deck, n = !o; struct ssong *s = &SET[0];
    make_song(&SET[0], x->bpm[0], 112, x->kind[0]); make_song(&SET[1], x->bpm[1], 112, x->kind[1]); make_song(&SET[2], x->bpm[1], 112, 0);
    sim_new(SET, 3, x->style); memset(&C, 0, sizeof C); C.old = o;
    S.reach = x->range * 10000; S.step_ppm = x->range > 16 ? 5000 : 200; S.no_echo = x->no_echo; S.start_late = x->late;
    if (o) { S.d[1] = S.d[0]; S.d[1].rec = 1; memset(&S.d[0], 0, sizeof S.d[0]); S.d[0].vol = S.d[0].bass = S.d[0].mid = S.d[0].high = (struct line){ 1, 1, 0, 0 }; S.d[0].low = S.d[0].mids = S.d[0].highs = 128; }
    S.d[n].there = S.d[n].plays = S.d[n].armed = 0; S.d[n].level = x->level ? x->level : 256; S.hand_ppm[n] = (int)(x->slider * 1e4); S.d[n].ppm = S.hand_ppm[n];
    S.master = x->master; S.d[n].sync = x->sync; S.d[n].held = x->held;
    S.d[o].pos = s->s.len_ms - x->left * 1000; if (S.d[o].pos < 0) S.d[o].pos = 0;
    S.each = ear;
}
static int changed(void) { return S.m.mixes + S.m.changes + S.m.ends > 0; }
static void go(const struct set *x)              /* until the new song plays alone */
{
    double pushed = 0;
    begin(x);
    for (int i = 0; i < 6000 && !changed() && (!i || S.m.st != MXS_OFF); i++) {
        run_ms(100);
        if (x->now && !pushed && S.m.st == MXS_READY && S.m.planned) { pushed = S.t; S.l.soon = 1; }
        if (x->hand && S.m.st == MXS_MIX && S.m.x > .4 && !C.by) {
            C.by = 1; int d = x->hand & 1;
            if (x->hand < 4) { S.d[d].level -= 40; S.l.touch = MXT_FADER; S.l.touched = (uint8_t)d; }
            else if (x->hand < 6) { S.d[d].low += 30; S.l.touch = MXT_EQ; S.l.touched = (uint8_t)d; }
            else { S.d[!C.old].pos += 25; S.l.touch = MXT_JOG; S.l.touched = (uint8_t)!C.old; }
        }
        if (C.by && x->hand < 4 && S.m.waits == MXN_OLD) S.d[C.old].level = 0;
    }
    C.loads = S.loads; run_ms(2500);
}
/* what the new song's speed may be: its own, or in time with the old one, at half or double of it */
static int right_speed(const struct set *x)
{
    double o = x->bpm[0], n = x->bpm[1], v = C.speed;
    if (x->kind[1] == 2 || !C.first) return 1;
    return fabs(v / n - 1) < .006 || (C.kind == MX_BLEND && (fabs(v / o - 1) < .035 || fabs(v * 2 / o - 1) < .035 || fabs(v / 2 / o - 1) < .035));
}
struct sum { int n, blend, echo, fade, cut, end, broken, loads, fast, apart, holes, clicks; double bars, slope, silent; int lens[4]; };
static void add(struct sum *s, const struct set *x, const char *what)
{
    double bars = C.both / 60000 * x->bpm[0] / 4; int blend = C.kind == MX_BLEND;
    s->n++; s->blend += blend; s->echo += C.kind == MX_ECHO; s->fade += C.kind == MX_FADE; s->cut += C.kind == MX_CHANGE; s->end += C.kind == MX_END || !C.kind;
    s->broken += C.gave_up > 0; s->loads += C.loads > 1; s->fast += !right_speed(x); s->apart += C.apart > 35; s->clicks += S.clicks != 0;
    if (S.slope > s->slope) s->slope = S.slope;
    if (S.silent > 1500 && C.kind != MX_END) s->holes++;
    if (S.silent > s->silent) s->silent = S.silent;
    if (blend) { s->bars += bars; s->lens[bars < 1.5 ? 0 : bars < 3.5 ? 1 : bars < 12 ? 2 : 3]++; }
    if (getenv("SHOW") && (!blend || C.gave_up || C.apart > 35 || !right_speed(x) || C.loads > 1)) printf("    %s: %.1f to %.1f BPM kinds %d %d, %.0f s left, deck %d, range %d sync %d master %d now %d hand %d: kind %d why %d, bars %d, both %.1f, given up %d, loads %d, apart %.0f ms, speed %.2f, silent %.0f\n", what, x->bpm[0], x->bpm[1], x->kind[0], x->kind[1], x->left, x->deck + 1, x->range, x->sync, x->master, x->now, x->hand, C.kind, S.m.plan.why, S.m.plan.bars, bars, C.gave_up, C.loads, C.apart, C.speed, S.silent);
}
static void show(const char *what, const struct sum *s)
{
    printf("  %-34s %4d: blend %4d (both heard %4.1f bars; under 1.5: %d, to 3.5: %d, to 12: %d, more: %d), echo %3d, fade %3d, cut %d, at the end %3d | broken off %d, loaded again %d, wrong speed %d, beats apart %d, holes %d, clicks %d\n",
        what, s->n, s->blend, s->blend ? s->bars / s->blend : 0, s->lens[0], s->lens[1], s->lens[2], s->lens[3], s->echo, s->fade, s->cut, s->end, s->broken, s->loads, s->fast, s->apart, s->holes, s->clicks);
}
static const double LEFT[] = { 0, 110, 60, 30, 15 };         /* 0: thirty seconds into the song */
static struct set base(double by, int l) { struct set x = { .bpm = { 126, 126 / (1 + by / 100) }, .deck = l & 1, .range = 10, .master = -1 }; x.left = LEFT[l] ? LEFT[l] : 112 * 4 * 60 / 126. - 30; return x; }
static void survey(struct sum all[], int now)
{
    struct sum t, near = { 0 }, far = { 0 }; static const char *const L[] = { "from its first minute", "from the middle", "60 s left", "30 s left", "15 s left" };
    for (int l = 0; l < 5; l++) {
        memset(&t, 0, sizeof t);
        for (int by = -8; by <= 8; by++) for (int k = 0; k < 6; k++) {
            struct set x = base(by, l); x.kind[0] = k == 1 || k == 3; x.kind[1] = k == 2 || k == 3; x.deck = (by + k) & 1; x.range = k == 4 ? 100 : k == 5 ? 6 : 10; x.now = now; x.level = k == 1 ? 150 : 0;
            go(&x); add(&t, &x, L[l]); add(abs(by) <= 5 ? &near : &far, &x, "");
        }
        show(L[l], &t); all[l] = t;
    }
    show("tempos up to 5 % apart, all places", &near); show("6 to 8 % apart, all places", &far); all[5] = near; all[6] = far;
}
static void settings(struct sum *s, struct sum *g, struct sum *h, struct sum *z)
{
    memset(s, 0, sizeof *s); memset(g, 0, sizeof *g); memset(h, 0, sizeof *h); memset(z, 0, sizeof *z);
    for (int i = 0; i < 90; i++) {               /* SYNC on: with the old deck as MASTER, the new one, none; the slider and a tempo from before */
        struct set x = base(i % 9 - 4, i / 9 % 5); x.sync = 1; x.master = i % 3 == 0 ? x.deck : i % 3 == 1 ? !x.deck : -1; x.held = i & 1 ? 137 : 124; x.range = i & 2 ? 100 : 16; x.slider = 10;
        go(&x); add(s, &x, "SYNC");
    }
    for (int i = 0; i < 60; i++) {               /* one of them, or both, without a grid; the slider is somewhere */
        struct set x = base(i % 7 - 3, i / 7 % 5); x.kind[i & 1] = 2; if (i % 5 == 0) x.kind[!(i & 1)] = 2; x.slider = i % 3 * 5 - 5; x.no_echo = i % 4 == 0;
        go(&x); add(g, &x, "no grid");
    }
    for (int i = 0; i < 60; i++) { struct set x = base(i % 7 - 3, i / 7 % 5); x.hand = 2 + i % 5; go(&x); add(h, &x, "a hand"); }
    for (int i = 0; i < 60; i++) { struct set x = base(i % 7 - 3, i / 7 % 5); x.late = 40 + i * 3; x.range = i & 1 ? 6 : 100; go(&x); add(z, &x, "a late start"); }
    show("SYNC on, any MASTER", s); show("without a grid", g); show("a hand in the mix", h); show("the start comes 40 to 217 ms late", z);
}
/* ------------------------------------ the evening of 26 December, as the log has it ------------------------------------ */
/* Deck 2 had SYNC on, deck 1 was not its MASTER, the range was WIDE: whatever was loaded there ran at 137.00, later at 124.00 */
static struct set evening(double from, double to, double held, double left) { struct set x = { .bpm = { from, to }, .deck = 0, .range = 100, .sync = 1, .master = -1, .held = held, .left = left }; return x; }
static int g_fader; static double g_jump;
static void ear_fader(void) { ear(); if (on(C.old)->s.len_ms - S.d[C.old].pos < g_fader * 1000) S.d[!C.old].level = 256; }
static void ear_spin(void) { ear(); if (!C.by && S.m.st == MXS_START && S.d[!C.old].plays && S.t > S.d[!C.old].start_at + 300) { C.by = 1; S.d[C.old].pos += g_jump; } }
static void evenings_log(void)
{
    struct set x; char t[200];
    x = evening(130, 124, 137, 17); go(&x); snprintf(t, sizeof t, "kind %d, both heard %.1f bars, at %.2f BPM", C.kind, C.both / 60000 * 130 / 4, C.speed);
    CHECK(C.kind == MX_BLEND && right_speed(&x) && C.loads <= 1 && !C.gave_up, "L1 6448.9 s, 17 s before the end, 130 to 124, SYNC holds 137: a short blend in time (%s)", t);
    x.level = 1; begin(&x); g_fader = 4; S.each = ear_fader; S.l.problem = MXP_FADER2; for (int i = 0; i < 300 && !changed(); i++) run_ms(100); run_ms(2500);
    CHECK(C.first && fabs(C.speed - 124) < .7 && !S.silent, "L2 the same, and nobody would hear deck 2 until 4 s before the end: no blend then, but the next song has its own speed, not 137 (%.2f BPM, kind %d)", C.speed, C.kind);
    x = evening(124, 140, 137, 80); go(&x);
    CHECK((C.kind == MX_ECHO || C.kind == MX_FADE) && right_speed(&x), "L3 6551.5 s, 124 to 140: they do not fit, an echo, and 140 has its own speed (%.2f BPM)", C.speed);
    x = evening(140, 125, 124, 60); begin(&x); for (int i = 0; i < 200 && !(S.m.st == MXS_READY && S.m.planned); i++) run_ms(100);
    int known = S.m.plan.kind == MX_ECHO && S.m.plan.why == MXW_TEMPO; for (int i = 0; i < 900 && !changed(); i++) run_ms(100); C.loads = S.loads; run_ms(2500);
    CHECK(known && C.loads == 1 && !C.gave_up && C.kind == MX_ECHO && right_speed(&x), "L4 6587 to 6599 s, 140 to 125, planned as a blend of + 12 %%, broken off twice and loaded three times: now an echo, known as soon as the song stands there, loaded once (known %d, loads %d, given up %d)", known, C.loads, C.gave_up);
    x = evening(122, 122, 124, 60); go(&x);
    CHECK(C.kind == MX_BLEND && C.loads == 1 && !C.gave_up && C.apart < 25 && right_speed(&x), "L5 6981 to 7012 s, 122 to 122, SYNC holds 124: a blend, loaded once (kind %d, loads %d, beats %.0f ms apart at most)", C.kind, C.loads, C.apart);
    x = evening(124, 122, 0, 70); x.sync = 0; x.deck = 1; go(&x);
    CHECK(C.kind == MX_BLEND && C.loads == 1 && C.apart < 15, "L6 6629 and 7372 s, onto deck 1 without SYNC: a blend, as it was");
    int bad = 0, n = 0; double most = 0;
    for (int i = 0; i < 40; i++) {               /* BACKSPIN and its like: the old song is somewhere else while the new one runs up */
        x = evening(122, 122 + i % 3, 0, 90); x.sync = 0; x.range = i & 1 ? 10 : 100; x.deck = i >> 1 & 1; begin(&x); g_jump = (i % 8 - 4) * 700 - 137; S.each = ear_spin;
        for (int k = 0; k < 1500 && !changed(); k++) run_ms(100);
        C.loads = S.loads; run_ms(2500); n += C.by; most = fmax(most, C.kind == MX_BLEND ? C.apart : 0);
        int ok = C.loads == 1 && !S.clicks && C.kind == MX_BLEND && C.apart < 35; bad += !ok; if (!ok) printf("    jump %.0f ms: kind %d loads %d apart %.0f clicks %d\n", g_jump, C.kind, C.loads, C.apart, S.clicks);
    }
    CHECK(!bad && n > 30, "L7 the old song jumps by up to 3 s while the next one runs up unheard: a blend all the same, nothing is loaded again (%d wrong of %d, beats %.0f ms apart at most)", bad, n, most);
}
/* a song that Automix brings in never starts at a tempo that was left there */
static void forgotten(void)
{
    int bad = 0, n = 0, kinds[6] = { 0 };
    for (int i = 0; i < 120; i++) {
        double to = i % 3 == 0 ? 126 : i % 3 == 1 ? 140 : 100; struct set x = { .bpm = { 126, to }, .deck = i & 1, .range = i % 4 < 2 ? 100 : 16, .master = -1, .left = i % 5 * 12 + 3, .slider = 10.5, .style = i / 5 % 3, .no_echo = i % 7 == 0 };
        if (i % 4 == 1) { x.sync = 1; x.held = 137; }
        begin(&x); if (i % 6 == 5) S.l.change = MXC_START;
        for (int k = 0; k < 900 && !changed(); k++) run_ms(100);
        run_ms(1500); n += C.first; kinds[C.kind]++; int ok = right_speed(&x); bad += !ok; if (!ok) printf("    kind %d, %.0f BPM: starts at %.2f, %.0f s left, range %d sync %d\n", C.kind, to, C.speed, x.left, x.range, x.sync);
    }
    CHECK(!bad && n > 110, "the slider was left at + 10.5 %%, or SYNC holds 137: the first song that Automix brings in has its own speed, or is in time (%d wrong of %d: %d blends, %d cuts, %d at the end, %d echoes, %d fades)", bad, n, kinds[MX_BLEND], kinds[MX_CHANGE], kinds[MX_END], kinds[MX_ECHO], kinds[MX_FADE]);
    struct set x = { .bpm = { 126, 140 }, .range = 10, .master = -1, .left = 40, .slider = 0 }; begin(&x); run_ms(8000);
    S.hand_ppm[1] = 30000; S.d[1].ppm = 30000; S.l.touch = MXT_TEMPO; S.l.touched = 1; for (int k = 0; k < 900 && !changed(); k++) run_ms(100);
    CHECK(fabs(C.speed - 140 * 1.03) < .1, "somebody sets TEMPO for the next song while it stands there: that stays (%.2f BPM)", C.speed);
}
static void again(void)                          /* a pad in the middle, then PUSH: on from there */
{
    int n = 0; double most = 0;
    for (int i = 0; i < 40; i++) {
        struct set x = base(i % 7 - 3, 1); x.deck = i & 1; begin(&x); for (int k = 0; k < 1500 && !(S.m.st == MXS_MIX && S.m.x > .3); k++) run_ms(50);
        S.l.touch = MXT_DECK; S.l.touched = (uint8_t)(i >> 1 & 1); run_ms(1500); int hand = S.m.st == MXS_YOURS; C.phase = 0; S.l.push = 1; run_ms(200); int on_ = S.m.st == MXS_MIX;
        for (int k = 0; k < 600 && !changed(); k++) run_ms(50);
        n += hand && on_; if (C.phase > most) most = C.phase;
    }
    CHECK(n > 30 && most < 25, "a pad takes the mix over, PUSH goes on with it: the beats stay together to its end (%d times, %.0f ms at most)", n, most);
}
static void right(const char *what, const struct sum *s, int least)
{
    CHECK(s->blend >= least && !s->broken && !s->loads && !s->fast && !s->apart && !s->clicks && !s->holes && s->slope < .0525 && s->lens[0] == 0,
        "%s: %d blends of %d (%d wanted); none broken off, none loaded again, none at a wrong speed, beats together, no hole, no jump (%d %d %d %d %d %d, %.3f)", what, s->blend, s->n, least, s->broken, s->loads, s->fast, s->apart, s->holes, s->clicks, s->slope);
}
int main(void)
{
    struct sum a[7], n[7], s, g, h, z; static const char *const P[] = { "from the first minute", "from the middle", "60 s left", "30 s left", "15 s left" };
    evenings_log(); forgotten(); again();
    printf("  Automix is switched on, the next song is loaded:\n"); survey(a, 0);
    printf("  the same with MIX NOW:\n"); survey(n, 1);
    settings(&s, &g, &h, &z);
    for (int i = 0; i < 5; i++) { right(P[i], &a[i], i < 4 ? 66 : 30); right("MIX NOW", &n[i], i < 4 ? 66 : 30); }          /* 66 of 102 are 5 % apart or less */
    right("SYNC on, whoever is MASTER", &s, 72); right("songs without a grid", &g, 0); right("a hand on a control in the middle", &h, 50); right("the start comes late", &z, 48);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
