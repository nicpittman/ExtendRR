/* arcade_taptap_test.c -- ExtendRR: RR Arcade, TAPRR: are the notes of any song possible to play, and do the rules hold?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With "script <song> <level> <players> <who> <who>" (0 beginner .. 2 good, 3 never misses) it writes their presses for
 * tools/arcade_preview.sh, the song from its start at 0. With "look <song> <level>" it prints the notes of a made-up song, one line a bar.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/taptap.h"
#include "../tools/arcade_song.h"

static int g_bad; static long g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c) && g_bad++ < 15) { printf("  BAD line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct made_song g_made; static struct arc_song g_song; static struct tap_note N[TAP_NOTES], N2[TAP_NOTES];
static struct arc_music music(uint32_t pos) { struct arc_music m; memset(&m, 0, sizeof m); m.real = 1; m.bpm_x100 = g_made.bpm_x100; arc_music_at(&m, &g_song, g_made.bands, g_made.nbands, pos); return m; }
static void read_song(void) { arc_song_read(&g_song, g_made.bands, g_made.nbands, g_made.beats, g_made.nbeats); }
#define MS(n) ((double)(n) / 44.1)

/* a beat at this time: the song's, or that of its bar where the grid has a shorter one (made-up songs that jump) */
static double beat_ms(double at)
{
    double all = 60000 / (g_made.bpm_x100 / 100.0), own; int i = 0;
    while (i + 1 < (int)g_made.nbeats && (double)g_made.beats[i + 1].ms <= at + 1) i++;
    while (i > 0 && g_made.beats[i].in_bar != 1) i--;
    own = i + 4 < (int)g_made.nbeats ? (double)(g_made.beats[i + 4].ms - g_made.beats[i].ms) / 4 : all;
    return own < all ? own : all;
}
/* everything taptap.h promises */
static int promises(const char *who, int level, int n)
{
    static const double GAP[] = { 400, 170, 95 }, SAME[] = { 400, 240, 180 };
    int pairs = 0; double pair = -1e9, hold_to = -1e9; int hold_lane = -1, run = 1, dir = 0, bad = g_bad; long holds = 0;
    for (int i = 0; i < n; i++) {
        const struct tap_note *q = &N[i]; double at = MS(q->smp);
        CHECK(q->lane < 4, "%s %d: lane %d", who, level, q->lane);
        if (i && N[i - 1].smp == q->smp) {
            pairs++; CHECK(level > 0 && q->flag & TAP_PAIR && N[i - 1].flag & TAP_PAIR && q->lane != N[i - 1].lane && (i < 2 || N[i - 2].smp != q->smp), "%s %d: note %d, two at once", who, level, i);
            CHECK(at - pair >= 1990, "%s %d: two at once again after %.0f ms", who, level, at - pair); pair = at; run = 1; dir = 0;
        } else if (i) {
            double gap = at - MS(N[i - 1].smp); CHECK(gap > GAP[level] - 1, "%s %d: note %d comes %.0f ms after the last", who, level, i, gap);
            CHECK(at - pair > 0.8 * beat_ms(at) || at - pair > 1e6, "%s %d: %.0f ms after two at once", who, level, at - pair);
            if (gap < 165.9) { int d = q->lane - N[i - 1].lane; run++; CHECK(run <= 4, "%s %d: a run of %d", who, level, run); CHECK(abs(d) == 1, "%s %d: a run jumps by %d", who, level, d); CHECK(!dir || d == dir || q->lane == 1 || q->lane == 2, "%s %d: a run turns", who, level); dir = d; } else { run = 1; dir = 0; }
        }
        for (int k = i - 1; k >= 0 && at - MS(N[k].smp) < SAME[level] - 1; k--) CHECK(N[k].lane != q->lane, "%s %d: lane %d again after %.0f ms", who, level, q->lane, at - MS(N[k].smp));
        if (at < hold_to) CHECK(level > 0 && q->lane != hold_lane && !q->hold_ms && !(q->flag & TAP_PAIR), "%s %d: note %d while one is held", who, level, i);
        if (q->hold_ms) { holds++; CHECK(q->hold_ms >= 300 && q->hold_ms < 6500, "held for %d ms", q->hold_ms); CHECK(at > hold_to + (level == 0 ? 1000 : level == 1 ? 400 : 180), "%s %d: long ones without a rest", who, level); hold_to = at + q->hold_ms; hold_lane = q->lane; }
    }
    if (g_bad == bad && who[0] != '#') printf("  %-28s %-6s %5d notes, %.1f a second, %3d pairs, %2ld long\n", who, (const char *[]){ "EASY", "NORMAL", "HARD" }[level], n, n / (MS(g_song.end_smp) / 1000), pairs, holds);
    return pairs;
}
static void notes(int rounds)
{
    for (int w = 0; w < SONGS; w++) {
        song_make(&g_made, w); read_song(); struct arc_music m = music(0); int n[3], calm = 0, full = 0;
        for (int l = 0; l < 3; l++) {
            n[l] = tap_notes_make(N, TAP_NOTES, &m, l); promises(g_made.title, l, n[l]);
            memset(N2, 0x55, sizeof N2); int again = tap_notes_make(N2, TAP_NOTES, &m, l); CHECK(again == n[l] && !memcmp(N, N2, (size_t)again * sizeof *N), "%s: the same song gave other notes", g_made.title);
            int use[4] = { 0 }; for (int i = 0; i < n[l]; i++) use[N[i].lane]++;
            for (int k = 0; k < 4 && n[l] > 60; k++) CHECK(use[k] * 100 >= n[l] * 10, "%s %d: lane %d has %d of %d notes", g_made.title, l, k, use[k], n[l]);
        }
        /* long ones on every level where there are long sounds, and nearly all of them there */
        if (strchr(SONG_LIST[w].form, 'l')) for (int l = 0; l < 3; l++) {
            int lng = 0, there = 0, k = tap_notes_make(N2, TAP_NOTES, &m, l);
            for (int i = 0; i < k; i++) if (N2[i].hold_ms) { int bar = (int)((MS(N2[i].smp) - SONG_LIST[w].first_ms + 5) / (240000 / (g_made.bpm_x100 / 100.0))); lng++; there += bar >= 0 && strchr("lb", SONG_LIST[w].form[bar / 4]) != NULL; }
            CHECK(there >= (l == 0 ? 3 : 6) && there * 10 >= lng * 7, "%s %d: %d long notes, %d where a sound stays", g_made.title, l, lng, there);
        }
        CHECK(n[0] < n[1] && n[1] <= n[2], "%s: %d %d %d notes", g_made.title, n[0], n[1], n[2]);
        /* a calm part has at most half of what a full one has, for as long */
        for (int i = 0, bar; i < n[2]; i++) { bar = (int)((MS(N[i].smp) - SONG_LIST[w].first_ms + 5) / (240000 / (g_made.bpm_x100 / 100.0))); char p = SONG_LIST[w].form[bar / 4 < (int)strlen(SONG_LIST[w].form) ? bar / 4 : 0]; calm += p == 'b'; full += p == 'd'; }
        int nb = 0, nd = 0; for (const char *f = SONG_LIST[w].form; *f; f++) { nb += *f == 'b'; nd += *f == 'd'; }
        if (nb && nd) CHECK(calm * 10 <= full * 6 * nb / nd, "%s: %d notes in %d calm parts, %d in %d full ones", g_made.title, calm, nb, full, nd);
    }
    /* songs that are none: any bytes, any grid */
    uint32_t r = 9; long all = 0;
    for (int k = 0; k < rounds; k++) {
        memset(&g_made, 0, sizeof g_made); g_made.nbands = 2000 + arc_rand(&r) % (SONG_BANDS - 2000); g_made.bpm_x100 = 4000 + arc_rand(&r) % 20000; int how = (int)(arc_rand(&r) % 4);
        for (uint32_t i = 0; i < g_made.nbands * 3; i++) g_made.bands[i] = (uint8_t)(how == 0 ? arc_rand(&r) : how == 1 ? arc_rand(&r) % 9 ? 3 : 120 : how == 2 ? (i / 3 % 30 < 4 ? 125 : 60) : arc_rand(&r) >> 30 << 5);
        double at = arc_rand(&r) % 3000, step = 6000000.0 / g_made.bpm_x100; while (g_made.nbeats < 1024 && at * 3 / 20 < g_made.nbands) { uint32_t i = g_made.nbeats++; g_made.beats[i] = (struct arc_beat){ (uint32_t)at, (uint8_t)(arc_rand(&r) % 200 ? i % 4 + 1 : arc_rand(&r) % 9), { 0 } }; at += step * (arc_rand(&r) % 300 ? 1 : 0.2 * (arc_rand(&r) % 20)); }
        read_song(); struct arc_music m = music(0); int was = g_bad;
        for (int l = 0; l < 3; l++) { int room = arc_rand(&r) % 4 ? TAP_NOTES : (int)(arc_rand(&r) % 50) + 1, n = tap_notes_make(N, room, &m, l); all += n; CHECK(n <= room, "%d notes in %d", n, room); if (arc_rand(&r) % 300 && how < 4) { /* a grid that is torn has beats of any length: the promise about pairs is in beats, the others hold */ promises("#", l, n); } }
        if (g_bad > was) { printf("  (made-up song %d, kind %d)\n", k, how); if (g_bad > 15) break; }
    }
    printf("%s T1 the notes of %d songs and of %d that are none (%ld notes, %ld checks)\n", g_bad ? "FAIL" : "PASS", SONGS, rounds, all, g_checks);
}

/* people: how far off they are (ms), how often they do not see a note or take the wrong pad, how late they always are */
static const struct person { const char *who; double off, blind, wrong; } WHO[] = { { "beginner", 65, .10, .05 }, { "average", 34, .03, .012 }, { "good", 14, .004, .001 }, { "machine", 6, 0, 0 } };
static double gauss(uint32_t *r) { double s = 0; for (int i = 0; i < 12; i++) s += (arc_rand(r) >> 8) / 16777216.0; return s - 6; }
struct plan { double at[TAP_NOTES]; int lane[TAP_NOTES], up; };
static struct plan P[2]; static struct taptap A, B;
static void plan(struct plan *p, const struct taptap *t, const struct person *w, double late, uint32_t seed)
{
    for (uint32_t i = 0; i < t->count; i++) { double u = (arc_rand(&seed) >> 8) / 16777216.0; p->at[i] = u < w->blind ? -1 : MS(t->note[i].smp) + late + gauss(&seed) * w->off; p->lane[i] = (arc_rand(&seed) >> 8) / 16777216.0 < w->wrong ? (int)(arc_rand(&seed) % 4) : t->note[i].lane; }
}
/* one game to its end; how: 0 people, 1 all pads eight times a second, 2 nobody. jump: at 60 s the song jumps by so many ms */
static int run(struct taptap *t, int players, int level, const struct person *const w[2], double late, int how, int jump, uint32_t seed)
{
    memset(t, 0, sizeof *t); tap_learnt = 0; arc_taptap.start(t, players, level, seed); uint32_t pos = 0; int held[2] = { 0 }, steps = 0, planned = 0; static double rel[2][4]; memset(rel, 0, sizeof rel);
    for (;; steps++) {
        struct arc_music m = music(pos); struct arc_input in[2]; memset(in, 0, sizeof in); double now = MS(pos);
        if (planned && how == 0) for (int p = 0; p < players; p++) {
            for (int l = 0; l < 4; l++) if (held[p] >> l & 1 && now >= rel[p][l]) { held[p] &= ~(1 << l); in[p].up |= (uint8_t)(ARC_PAD1 << l); }
            for (uint32_t i = t->side[p].next > 40 ? t->side[p].next - 40 : 0; i < t->count && MS(t->note[i].smp) < now + 500; i++) if (P[p].at[i] >= 0 && P[p].at[i] <= now) {
                int l = P[p].lane[i]; in[p].down |= (uint8_t)(ARC_PAD1 << l); in[p].at_smp[l + 2] = (int32_t)(P[p].at[i] * 44.1); held[p] |= 1 << l; rel[p][l] = P[p].at[i] + 90 + t->note[i].hold_ms; P[p].at[i] = -1; }
        }
        if (how == 1) for (int p = 0; p < players; p++) { if (steps % 12 == 0) { in[p].down = 15 * ARC_PAD1; held[p] = 15; for (int l = 0; l < 4; l++) in[p].at_smp[l + 2] = (int32_t)pos; } if (steps % 12 == 6) held[p] = 0; }
        for (int p = 0; p < 2; p++) in[p].held = (uint8_t)(held[p] * ARC_PAD1);
        int over = arc_taptap.step(t, in, &m);
        if (!planned) { planned = 1; for (int p = 0; p < players && how == 0; p++) plan(&P[p], t, w[p], late, seed * 2 + (uint32_t)p); }
        for (int p = 0; p < 2; p++) { const struct tap_side *s = &t->side[p]; CHECK(s->heat >= 0 && s->heat <= 5 && s->streak >= 0 && s->best >= s->streak && s->score >= 0 && s->hold < (int)t->count && s->next <= t->last, "side %d: heat %f, streak %d", p, (double)s->heat, s->streak); }
        if (over == ARC_OVER) return steps;
        if (steps > 100 * 900) { CHECK(0, "no end"); return steps; }
        pos += 441; if (jump && steps == 6000) pos = (uint32_t)((int64_t)pos + (int64_t)jump * 441 / 10);
    }
}
static void games(int seeds)
{
    int bad = g_bad, acc[3][3], pts[3][3]; const struct person *w[2];
    printf("accuracy (score, best streak) of %d games on two songs:\n", seeds * 2);
    for (int q = 0; q < 3; q++) for (int l = 0; l < 3; l++) {
        long a = 0, s = 0, b = 0, sec = 0; w[0] = w[1] = &WHO[q];
        for (int k = 0; k < seeds * 2; k++) { if (k % seeds == 0) { song_make(&g_made, k ? 1 : 0); read_song(); } sec += run(&A, 1, l, w, 0, 0, 0, (uint32_t)k + 1); a += tap_accuracy(&A.side[0]); s += A.side[0].score; b += A.side[0].best;
            int n = A.side[0].perfect + A.side[0].good + A.side[0].missed, in = 0; for (uint32_t i = 0; i < A.count; i++) in += A.side[0].did[i] != TAP_SKIPPED; CHECK(n == in, "%d of %d notes were counted", n, in); CHECK(A.side[1].score == 0, "nobody has a score"); }
        acc[q][l] = (int)(a / (seeds * 2)); pts[q][l] = (int)(s / (seeds * 2)); printf("  %-9s %-6s %5.1f %%  %6d  %4ld   %.1f min\n", WHO[q].who, (const char *[]){ "EASY", "NORMAL", "HARD" }[l], acc[q][l] / 10.0, pts[q][l], b / (seeds * 2), (double)sec / (seeds * 2) / 6000);
    }
    CHECK(acc[0][0] >= 550, "EASY is not easy for a beginner"); CHECK(acc[2][2] >= 850 && acc[2][2] < 995, "HARD: a good player gets %d", acc[2][2]); for (int l = 0; l < 3; l++) CHECK(acc[0][l] + 50 < acc[1][l] && acc[1][l] + 30 < acc[2][l], "level %d does not tell people apart", l);
    song_make(&g_made, 0); read_song();
    for (int l = 0; l < 3; l++) {
        w[0] = w[1] = &WHO[1]; run(&A, 1, l, w, 0, 1, 0, 1); int mash = A.side[0].score, ma = tap_accuracy(&A.side[0]); run(&A, 1, l, w, 0, 0, 0, 1);
        CHECK(mash * 10 < A.side[0].score * 2 && ma < 250, "level %d: all pads all the time gives %d, an average player %d", l, mash, A.side[0].score); printf("  all pads all the time, %s: %d points, %.1f %%\n", (const char *[]){ "EASY", "NORMAL", "HARD" }[l], mash, ma / 10.0);
        run(&A, 2, l, w, 0, 2, 0, 1); struct arc_result r = { .winner = -1 }; arc_taptap.result(&A, &r); CHECK(!A.side[0].score && !A.side[0].streak && A.side[0].missed > 50 && r.winner == -1 && r.line, "nobody plays: %d points", A.side[0].score);
    }
    /* two players: the same notes; each side is as if it were alone; the better one wins */
    w[0] = &WHO[2]; w[1] = &WHO[0]; run(&A, 2, 1, w, 0, 0, 0, 7); struct arc_result r = { .winner = -1 }; arc_taptap.result(&A, &r); CHECK(r.winner == 0 && r.score[0] > r.score[1], "the better one did not win");
    run(&B, 2, 1, w, 0, 0, 0, 7); CHECK(!memcmp(&A, &B, sizeof A), "the same keys gave another game");
    run(&B, 1, 1, w, 0, 0, 0, 7); CHECK(!memcmp(&A.side[0], &B.side[0], sizeof A.side[0]), "deck 2 changes deck 1's game");
    /* always 60 ms late: TIMING puts it right; the browse knob changes it, a hand on the wheel does not */
    w[0] = &WHO[2]; run(&A, 1, 1, w, 60, 0, 0, 3); int off = tap_accuracy(&A.side[0]); CHECK(abs(A.side[0].late_sum / A.side[0].late_n - 60) < 8, "it says %d ms late", A.side[0].late_sum / A.side[0].late_n);
    struct arc_input in[2]; memset(in, 0, sizeof in); struct arc_music m = music(4410); memset(&B, 0, sizeof B); arc_taptap.start(&B, 1, 1, 1); in[0].jog = 720; in[0].held = ARC_CUE; arc_taptap.step(&B, in, &m); CHECK(tap_timing == 0, "a hand on the wheel changed TIMING"); in[0].jog = 0; in[0].held = 0; in[0].knob = 12; arc_taptap.step(&B, in, &m); CHECK(tap_timing == 60, "twelve clicks are %d ms", tap_timing); in[0].knob = 60;
    run(&A, 1, 1, w, 60, 0, 0, 3); CHECK(abs(tap_accuracy(&A.side[0]) - off) < 60, "with TIMING %d, without it, but learnt, %d", tap_accuracy(&A.side[0]), off); for (int i = 0; i < 9; i++) arc_taptap.step(&B, in, &m); CHECK(tap_timing == TAP_TIMING_MAX, "TIMING ran to %d", tap_timing); in[0].knob = -100; for (int i = 0; i < 9; i++) arc_taptap.step(&B, in, &m); CHECK(tap_timing == -TAP_TIMING_MAX, "TIMING ran to %d", tap_timing); in[0].knob = 0; tap_timing = 0;
    /* late or early by a lot, whatever the reason: learnt within a few notes */
    { int keep = tap_timing; tap_timing = 0; for (int l = 0; l < 3; l++) { run(&A, 1, l, w, 0, 0, 0, 3); int even = tap_accuracy(&A.side[0]); for (int by = -150; by <= 150; by += 50) { run(&A, 1, l, w, by, 0, 0, 3); int now = tap_accuracy(&A.side[0]);
        CHECK(now > even - 60 && abs(A.side[0].learnt - by) < 25, "level %d, %d ms late: %d instead of %d, learnt %d", l, by, now, even, A.side[0].learnt); } } tap_timing = (int16_t)keep; }
    /* the song jumps: nobody's fault; back: the old notes are not played twice */
    static const int JUMP[] = { 20000, -20000, 500, 3600000, -60000 };
    for (int k = 0; k < 5; k++) { w[0] = &WHO[2]; run(&A, 1, 2, w, 0, 0, JUMP[k], 11); const struct tap_side *s = &A.side[0]; CHECK(s->missed < 14, "a jump of %d ms: %d missed", JUMP[k], s->missed); CHECK(s->perfect + s->good + s->missed <= (int)A.count, "notes were counted twice"); }
    /* a song that stops or never was, no grid, a song too short; then nonsense */
    memset(&A, 0, sizeof A); arc_taptap.start(&A, 2, 9, 1); memset(&m, 0, sizeof m); int st = 0; while (arc_taptap.step(&A, in, &m) != ARC_OVER && st < 1000) st++; CHECK(st > 200 && st < 400, "without a song it goes on for %d steps", st); arc_taptap.result(&A, &r); CHECK(r.line != NULL, "no line");
    m.real = 1; m.bands = g_made.bands; m.band_count = 100; memset(&A, 0, sizeof A); arc_taptap.start(&A, 1, 1, 1); CHECK(arc_taptap.step(&A, in, &m) == ARC_OVER, "a song without notes goes on"); arc_taptap.result(&A, &r); CHECK(strstr(r.line, "No notes") != NULL, "it says: %s", r.line);
    uint32_t x = 4; memset(&A, 0, sizeof A); arc_taptap.start(&A, 2, 2, 1);
    for (int i = 0; i < 60000; i++) { uint32_t at = arc_rand(&x) % 50 ? A.was + arc_rand(&x) % 900 : arc_rand(&x); m = music(at); m.real = arc_rand(&x) % 90 != 0; for (int p = 0; p < 2; p++) { in[p].down = (uint8_t)arc_rand(&x); in[p].held = (uint8_t)arc_rand(&x); in[p].jog = (int32_t)(arc_rand(&x) % 1441) - 720; in[p].knob = (int8_t)arc_rand(&x); for (int b = 0; b < 6; b++) in[p].at_smp[b] = arc_rand(&x) % 9 ? (int32_t)at : (int32_t)arc_rand(&x); } arc_taptap.step(&A, in, &m); }
    tap_timing = 0;
    printf("%s T2 games with people, two players, TIMING, jumps, nonsense (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", g_checks);
}
/* hands: by so many ms beside the note, for good, with so much scatter. Returns after how many presses the game knew it, within 25 ms, and did not
 * lose it again; -1 = never. The song and tap_learnt stay as they were */
static int until_known(int level, int by, double off, uint32_t seed)
{
    struct person who = { "", off, 0, 0 }; uint32_t pos = 0; int known = -1, over = 0;
    memset(&A, 0, sizeof A); arc_taptap.start(&A, 1, level, seed); const struct tap_side *s = &A.side[0];
    for (int step = 0; !over && step < 9000; step++, pos += 441) {
        struct arc_music m = music(pos); struct arc_input in[2]; memset(in, 0, sizeof in); double now = MS(pos);
        if (step) for (uint32_t i = 0; i < A.count; i++) if (P[0].at[i] >= 0 && P[0].at[i] <= now) { int l = A.note[i].lane; in[0].down |= (uint8_t)(ARC_PAD1 << l); in[0].at_smp[l + 2] = (int32_t)(P[0].at[i] * 44.1); P[0].at[i] = -1; }
        over = arc_taptap.step(&A, in, &m) == ARC_OVER;
        if (!step) { plan(&P[0], &A, &who, by, seed); for (uint32_t i = 0; i < A.count; i++) if (A.side[0].did[i] == TAP_SKIPPED) P[0].at[i] = -1; }
        if (abs(s->learnt - by) > 25) known = -1; else if (known < 0) known = (int)s->presses;
    }
    return known;
}
/* one press beside the first note, with so much learnt: what became of it */
static int one_press(int level, int learnt, int by)
{
    struct arc_input in[2]; memset(in, 0, sizeof in); struct arc_music m = music(0); memset(&A, 0, sizeof A); tap_learnt = (int16_t)learnt; arc_taptap.start(&A, 1, level, 1); tap_learnt = 0;
    arc_taptap.step(&A, in, &m); uint32_t i = A.side[0].next; int l = A.note[i].lane; m = music(A.note[i].smp - 44100 / 5); A.was = m.pos_smp; A.side[0].samples = 9;      /* these hands are known */
    in[0].down = in[0].held = (uint8_t)(ARC_PAD1 << l); in[0].at_smp[l + 2] = (int32_t)A.note[i].smp + by * 441 / 10; arc_taptap.step(&A, in, &m); return A.side[0].did[i];
}
static void timing(void)
{
    int bad = g_bad; struct arc_input in[2]; uint32_t r = 5; song_make(&g_made, 0); read_song(); tap_timing = 0;
    for (int l = 0; l < 3; l++) for (int by = -150; by <= 150; by += 30) for (uint32_t k = 1; k < 6; k++) {
        tap_learnt = 0; int n = until_known(l, by, 18, k); CHECK(n >= 0 && n <= (by > 25 || by < -25 ? 14 : 0) + (l == 2 ? 4 : 0), "level %d, %d ms: known after %d presses", l, by, n);
        if (k == 1 && l == 1 && by % 60) printf("  hands %+4d ms: known after %d presses\n", by, n);
        int kept = tap_learnt; if (n >= 0) { CHECK(abs(kept - by) <= 25, "kept %d of %d", kept, by); n = until_known(l, by, 18, k + 50); CHECK(n == 0, "the next song begins with %d of %d and knows it after %d", kept, by, n); }
    }
    /* the note is on its line when it is heard, so a press at that moment is right whatever was learnt; so is one where these hands mostly are; beyond that it is not */
    for (int l = 0; l < 3; l++) for (int by = -150; by <= 150; by += 50) { int out = by < 0 ? by - 80 : by + 80; CHECK(one_press(l, by, 0) == TAP_HIT_PERFECT && one_press(l, by, by) == TAP_HIT_PERFECT && one_press(l, by, out) != TAP_HIT_PERFECT, "level %d, learnt %d: %d %d %d", l, by, one_press(l, by, 0), one_press(l, by, by), one_press(l, by, out)); }
    /* what was learnt never moves the picture: hands that follow the picture would push it on and on */
    {
        static struct arc_canvas c; static uint16_t was[ARC_PX_W * ARC_PX_H]; int differ = 0; struct arc_music m = music(40000 * 44); memset(&A, 0, sizeof A); memset(in, 0, sizeof in); arc_taptap.start(&A, 1, 1, 1); arc_taptap.step(&A, in, &m);
        for (int i = 0; i < 2; i++) { A.side[0].learnt = (int16_t)(-150 * i); arc_canvas_clear(&c); arc_canvas_begin(&c, 1); arc_taptap.draw(&A, &c, &m); arc_canvas_end(&c); if (!i) memcpy(was, arc_canvas_px(&c), sizeof was); else differ = memcmp(was, arc_canvas_px(&c), sizeof was) != 0; }
        CHECK(!differ, "what was learnt moves the picture");
    }
    /* drumming about: all pads, one pad, any pad any time, at every speed. Nothing is learnt, and TIMING never moves by itself */
    for (int how = 0; how < 3; how++) for (int each = 7; each < 60; each += 8) for (int l = 0; l < 3; l++) {
        tap_learnt = 0; memset(&A, 0, sizeof A); arc_taptap.start(&A, 1, l, 1); uint32_t pos = 0; int next = 1, most = 0;
        for (int step = 0; step < 12000; step++, pos += 441) {
            struct arc_music m = music(pos); memset(in, 0, sizeof in);
            if (step == next) { in[0].down = (uint8_t)(how == 0 ? 15 * ARC_PAD1 : how == 1 ? ARC_PAD2 : ARC_PAD1 << (arc_rand(&r) & 3)); for (int k = 0; k < 4; k++) in[0].at_smp[k + 2] = (int32_t)pos; next += how == 2 ? 1 + (int)(arc_rand(&r) % (uint32_t)(2 * each)) : each; }
            if (arc_taptap.step(&A, in, &m) == ARC_OVER) break;
            if (abs(tap_learnt) > most) most = abs(tap_learnt);
        }
        CHECK(most <= (how == 0 ? 0 : 60), "drumming %d, every %d0 ms, level %d taught %d ms", how, each, l, most); CHECK(tap_timing == 0, "TIMING moved");
    }
    tap_learnt = 0;
    printf("%s T3 hands that come early or late are known soon and stay known, drumming teaches nothing (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", g_checks);
}
/* a machine that hits everything and holds the long ones for so much of their length, less so many ms */
static void hold_all(int level, int percent, int less)
{
    memset(&A, 0, sizeof A); tap_learnt = 0; arc_taptap.start(&A, 1, level, 1); uint32_t pos = 0; double until[4] = { 0 }; const struct tap_side *s = &A.side[0]; int held = 0, word = 0, streak = 0;
    for (int step = 0; step < 30000; step++, pos += 441) {
        struct arc_music m = music(pos); struct arc_input in[2]; memset(in, 0, sizeof in); double now = MS(pos);
        for (int l = 0; l < 4; l++) if (held >> l & 1 && now >= until[l]) held &= ~(1 << l);
        for (uint32_t i = s->next; step && i < A.last && MS(A.note[i].smp) <= now; i++) if (!s->did[i]) { int l = A.note[i].lane; in[0].down |= (uint8_t)(ARC_PAD1 << l); in[0].at_smp[l + 2] = (int32_t)A.note[i].smp; held |= 1 << l; until[l] = MS(A.note[i].smp) + (A.note[i].hold_ms ? A.note[i].hold_ms * percent / 100 - less : 60); }
        in[0].held = (uint8_t)(held * ARC_PAD1); int was = s->dropped; streak = s->streak;
        if (arc_taptap.step(&A, in, &m) == ARC_OVER) break;
        if (s->dropped > was) { word++; CHECK(s->word == TAP_LET_GO && s->gone >= 0 && s->streak == 0 && streak >= 0, "let go: word %d, streak %d", s->word, s->streak); }
        if (s->word == TAP_HELD && !s->word_ms) word += 1000;
    }
    CHECK(word == (s->longs - s->dropped) * 1000 + s->dropped, "%d long, %d let go, words %d", s->longs, s->dropped, word);
}
static void long_ones(void)
{
    int bad = g_bad; song_make(&g_made, 4); read_song(); static const int LEAST[] = { 3, 8, 8 };
    for (int l = 0; l < 3; l++) {
        hold_all(l, 100, 0); int full = A.side[0].score, acc = tap_accuracy(&A.side[0]), n = A.side[0].longs; CHECK(n >= LEAST[l] && !A.side[0].dropped && acc == 1000, "level %d: %d long, %d let go, %d", l, n, A.side[0].dropped, acc);
        hold_all(l, 130, 0); CHECK(!A.side[0].dropped && A.side[0].score == full, "level %d: held for longer: %d instead of %d", l, A.side[0].score, full);
        hold_all(l, 100, 70); CHECK(!A.side[0].dropped, "level %d: 70 ms before its end is as good: %d", l, A.side[0].dropped);
        hold_all(l, 50, 0); CHECK(A.side[0].dropped == n && A.side[0].score < full && tap_accuracy(&A.side[0]) < acc, "level %d: half: %d of %d let go", l, A.side[0].dropped, n);
        hold_all(l, 0, -60); CHECK(A.side[0].dropped == n, "level %d: only tapped: %d of %d let go", l, A.side[0].dropped, n);
        printf("  long ones, %s: %d in %d s, held %d points, tapped %d\n", (const char *[]){ "EASY", "NORMAL", "HARD" }[l], n, (int)(MS(A.note[A.last - 1].smp) / 1000), full, A.side[0].score);
    }
    printf("%s T4 long notes: held to the end, let go too soon (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", g_checks);
}
/* half time, with a tune that is never on a beat: does it get its notes, and the kick on 1 and the snare on 3? */
static void follows(void)
{
    static const int LEAST[3][3] = { { 5, 80, 40 }, { 70, 90, 80 }, { 90, 90, 90 } };      /* percent: tune, kick, snare. EASY has the one, the snare and no sixteenths */
    int bad = g_bad; const char *form = SONG_LIST[5].form; song_make(&g_made, 5); read_song(); struct arc_music m = music(0);
    for (int l = 0; l < 3; l++) {
        int n = tap_notes_make(N, TAP_NOTES, &m, l), there[3] = { 0 }, got[3] = { 0 }, beside = 0, all = 0; double six = 15000 / (g_made.bpm_x100 / 100.0);
        for (int bar = 0; form[bar / 4]; bar++) for (int i = 0; form[bar / 4] == 'h' && i < 16; i++) {
            int what = SONG_HALF[bar % 2][i] ? 0 : i == 0 ? 1 : i == 8 ? 2 : -1, has = 0; double at = SONG_LIST[5].first_ms + (bar * 16 + i) * six;
            for (int k = 0; k < n; k++) has |= MS(N[k].smp) > at - 30 && MS(N[k].smp) < at + 30;
            all += has; if (what < 0) beside += has; else { there[what]++; got[what] += has; }
        }
        printf("  half time, %-6s: a note for %d %% of the tune, %d %% of the kicks, %d %% of the snares; %d of %d for nothing\n", (const char *[]){ "EASY", "NORMAL", "HARD" }[l], got[0] * 100 / there[0], got[1] * 100 / there[1], got[2] * 100 / there[2], beside, all);
        for (int k = 0; k < 3; k++) CHECK(got[k] * 100 >= there[k] * LEAST[l][k], "level %d: %d of %d, sort %d", l, got[k], there[k], k);
        CHECK(beside * 50 <= all, "level %d: %d of %d notes where nothing is", l, beside, all);
    }
    printf("%s T5 the notes follow the tune, beside the beat too (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", g_checks);
}
static void look(int which, int level)
{
    song_make(&g_made, which); read_song(); struct arc_music m = music(0); int n = tap_notes_make(N, TAP_NOTES, &m, level), i = 0; double bar = 240000 / (g_made.bpm_x100 / 100.0);
    for (int b = 0; b < (int)strlen(SONG_LIST[which].form) * 4; b++) {
        char l[4][17]; for (int k = 0; k < 4; k++) { memset(l[k], '.', 16); l[k][16] = 0; }
        for (; i < n && MS(N[i].smp) < SONG_LIST[which].first_ms + (b + 1) * bar - 5; i++) { int s = (int)((MS(N[i].smp) - SONG_LIST[which].first_ms - b * bar) / bar * 16 + .5), h = N[i].hold_ms ? (int)(N[i].hold_ms / bar * 16 + .5) : 0; if (s < 0 || s > 15) continue; l[N[i].lane][s] = N[i].flag & TAP_PAIR ? '#' : 'o'; for (int k = 1; k < h && s + k < 16; k++) l[N[i].lane][s + k] = '='; }
        printf("%c %3d  %s  %s  %s  %s\n", SONG_LIST[which].form[b / 4], b, l[0], l[1], l[2], l[3]);
    }
}
static void script(int which, int level, int players, const int who[2])
{
    song_make(&g_made, which); read_song(); struct arc_music m = music(0); memset(&A, 0, sizeof A); arc_taptap.start(&A, players, level, 1); struct arc_input in[2]; memset(in, 0, sizeof in); arc_taptap.step(&A, in, &m);
    printf("0 song %d 0\n", which);
    for (int p = 0; p < players; p++) {
        plan(&P[p], &A, &WHO[who[p] & 3], 0, 7 + (uint32_t)p);
        for (uint32_t i = 0; i < A.count; i++) if (P[p].at[i] >= 0) printf("%d %d PAD%d down\n%d %d PAD%d up\n", (int)P[p].at[i], p + 1, P[p].lane[i] + 1, (int)P[p].at[i] + 70 + A.note[i].hold_ms, p + 1, P[p].lane[i] + 1);
    }
}
int main(int argc, char **argv)
{
    if (argc > 6 && !strcmp(argv[1], "script")) { int who[2] = { atoi(argv[5]), atoi(argv[6]) }; script(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), who); return 0; }
    if (argc > 3) { look(atoi(argv[2]), atoi(argv[3])); return 0; }
    int n = argc > 1 ? atoi(argv[1]) : 20; notes(n * 15); if (g_bad < 200) { games(n); timing(); long_ones(); follows(); }
    printf("%ld checks\n", g_checks);
    return g_bad != 0;
}
