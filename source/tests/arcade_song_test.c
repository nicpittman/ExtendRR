/* arcade_song_test.c -- ExtendRR: RR Arcade, RACERR's song race with every kind of song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real shell, the real race and one canvas. Songs of real size (60,000 waveform entries, 900 beats) as they come from
 * sticks: a grid that begins late or not with a one, that changes its tempo, that is damaged or missing; entered at the start,
 * in the middle, right before its end or past it; the tempo fader moved; both decks on air. Both ways into the race, the race's
 * own count 4 3 2 1, the start, a race to its end; decks that stop, jump, loop or change at any moment. Pictures 10 ms to 2 s apart.
 * The checkers stop on a division by zero and on any access outside; here it also counts that the race really ran.
 * Usage: arcade_song_test [rounds] [first round]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/arc_shell.h"
#include "../src/mods/arcade/kart.h"

static const struct arc_game *const LIST[] = { &arc_kart };
static struct note { long pictures, counted, raced, ended, waited, refused; char doing[40]; int phase, count; } *N;
static uint32_t R; static unsigned r(unsigned n) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; return (R >> 7) % n; }

#define BANDS 60000
#define BEATS 900
enum { G_EVEN, G_LATE, G_TEMPO, G_NOT_ONE, G_NONE, G_17, G_SAME, G_BACK, G_ZERO_BAR, G_ALL_ONE, G_WILD, G_FAST, G_KINDS };
static const char *const GRID[] = { "even", "begins at 0:40", "changes its tempo", "begins with a three", "no grid", "17 beats", "all beats at one place", "backwards", "no beat has a number", "every beat is a one", "damaged", "400 BPM" };
static uint8_t *bands; static struct arc_beat beats[2][BEATS]; static struct arc_deck d[2]; static uint32_t gen = 1;
static void make_beats(struct arc_beat *b, int kind, uint32_t *n, uint32_t *bpm)
{
    double at = kind == G_LATE ? 40000 : 120, ms = 60000.0 / (kind == G_FAST ? 400 : 128); *n = kind == G_17 ? 17 : BEATS; *bpm = kind == G_FAST ? 40000 : 12800;
    for (uint32_t i = 0; i < *n; i++) {
        if (kind == G_TEMPO && i == 200) ms = 60000.0 / 87; else if (kind == G_TEMPO && i == 420) ms = 60000.0 / 174;
        b[i] = (struct arc_beat){ (uint32_t)at, (uint8_t)((i + (kind == G_NOT_ONE ? 2 : 0)) % 4 + 1), { 0 } }; at += ms;
        if (kind == G_SAME) b[i].ms = 5000; else if (kind == G_BACK) b[i].ms = 400000 - i * 400; else if (kind == G_ZERO_BAR) b[i].in_bar = 0; else if (kind == G_ALL_ONE) b[i].in_bar = 1;
        else if (kind == G_WILD) b[i] = (struct arc_beat){ r(3) ? r(500000) : R, (uint8_t)r(256), { 0 } };
    }
}
static void load(int k, int kind, uint32_t ms, int playing)
{
    static const uint32_t RATE[] = { 65536, 65536, 65536 * 106 / 100, 65536 * 84 / 100, 65536 * 2, 6554, 1, 0 }, ODD[] = { 0, 1, 65535, 3000, 0xffffffffu };
    uint32_t n, bpm, rate = RATE[r(8)], total = BANDS * 20 / 3; make_beats(beats[k], kind, &n, &bpm);
    d[k] = (struct arc_deck){ .loaded = 1, .playing = (uint8_t)playing, .key = (uint8_t)r(25), .level = 256, .gen = ++gen, .pos_smp = (uint32_t)((uint64_t)ms * 441 / 10), .bpm_x100 = (uint32_t)((uint64_t)bpm * rate >> 16), .rate_q16 = rate,
        .left_ms = ms < total ? total - ms : 0, .total_ms = total, .left_known = r(5) != 0, .title = "Night Ferry", .artist = "Nobody", .bands = bands, .nbands = BANDS, .beats = kind == G_NONE ? NULL : beats[k], .nbeats = kind == G_NONE ? 0 : n };
    if (r(12) == 0) d[k].bpm_x100 = ODD[r(5)];
    if (r(12) == 0) { d[k].bands = NULL; d[k].nbands = 0; } else if (r(12) == 0) d[k].nbands = 151 + r(2000);
}
static void on(int ms)
{
    for (int k = 0; k < 2; k++) if (d[k].playing) {
        d[k].pos_smp += (uint32_t)((uint64_t)(uint32_t)ms * 441 / 10 * d[k].rate_q16 >> 16); d[k].left_ms = d[k].left_ms > (uint32_t)ms ? d[k].left_ms - (uint32_t)ms : 0;
        if (!d[k].left_ms && r(3)) d[k].playing = 0;
    }
}

static struct { struct arc_shell s; uint64_t canvas[]; } *A; static struct arc_scores best;
#define S (&A->s)
static struct arc_canvas *cv(void) { return (struct arc_canvas *)(void *)A->canvas; }
#define C cv()
static const struct ka_game *kart(void) { return (const struct ka_game *)(const void *)S->game; }
#define KART kart()
static uint8_t g_down[2]; static int g_wild;
static void picture(void)
{
    int n = r(12) == 0 ? 30 + (int)r(170) : 1 + (int)r(9); struct arc_input in[2];        /* up to 2 s late */
    for (int i = 0; i < n; i++) {
        memset(in, 0, sizeof in);
        for (int p = 0; p < 2; p++) {
            in[p].down = g_down[p]; g_down[p] = 0;
            if (!g_wild) continue;
            in[p].jog = r(60) ? (int)r(41) - 20 : (int)R;
            if (r(40) == 0) in[p].down |= (uint8_t)(4u << r(4));
            if (r(5) == 0) in[p].held |= ARC_CUE;
            if (r(3) == 0) in[p].held |= ARC_TOUCH;
            if (r(300) == 0) in[p].down |= ARC_PLAY;
        }
        int a = S->state == SH_PLAY ? KART->phase : -1;
        strcpy(N->doing, "a step"); arc_shell_step(S, in, d, (uint32_t)(n - 1 - i) * 10);
        int b = S->state == SH_PLAY ? KART->phase : -1; if (a == KP_COUNT && b == KP_RACE) N->raced++; if (b == KP_COUNT && KART->count == 4) N->counted++;
        if (b >= 0) { N->phase = b; N->count = KART->count; }
    }
    strcpy(N->doing, "a picture"); arc_shell_draw(S, C, d); N->pictures++; strcpy(N->doing, "between"); on(n * 10);
}
static void disturb(void)
{
    int k = (int)r(2);
    switch (r(9)) {
    case 0: d[k].playing ^= 1; break;
    case 1: d[k].pos_smp = r(20000000); break;
    case 2: d[k].pos_smp = d[k].pos_smp > 169344 ? d[k].pos_smp - 169344 : 0; break;
    case 3: d[k].level = (uint16_t)r(257); break;
    case 4: d[k].bpm_x100 = r(3) ? 9000 + r(9000) : r(2) ? 0 : 65535; break;
    case 5: d[k].beats = NULL; d[k].nbeats = 0; break;
    case 6: d[k].bands = NULL; d[k].nbands = 0; break;
    case 7: d[k].nbeats = d[k].beats ? r(BEATS) : 0; break;
    default: if (r(4) == 0) load(k, (int)r(G_KINDS), r(390000), 1); break;
    }
}
static void one(int no)
{
    static const uint32_t FROM[] = { 0, 0, 60000, 200000, 330000, 372000, 384900, 399900, 400000, 500000 }; uint32_t from = FROM[no / G_KINDS % 10]; int kind = no % G_KINDS;
    R = 991u + (uint32_t)no * 2654435761u; R = R ? R : 1; r(3);
    bands = malloc(BANDS * 3);
    for (int i = 0; i < BANDS; i++) { int part = i * 32 / 1500 / 256 % 4; bands[i * 3] = (uint8_t)(no % 5 == 4 ? 0 : part == 1 ? 4 : 120 - i % 70); bands[i * 3 + 1] = (uint8_t)(20 + r(60)); bands[i * 3 + 2] = (uint8_t)r(128); }
    A = calloc(1, sizeof *A + arc_canvas_bytes()); arc_canvas_clear(C); arc_shell_open(S, LIST, 1, R, &best); memset(d, 0, sizeof d);
    load(0, kind, from, 1); if (r(3) == 0) load(1, (int)r(G_KINDS), r(380000), 1);
    picture(); while (S->state == SH_LIST) { g_down[0] = ARC_PLAY; picture(); }
    S->other = 1; S->choice = (int)r(6); S->ask = ASK_SONG; S->another = no & 1;
    if (S->state != SH_START || arc_shell_game(S) != &arc_kart_song) { printf("  round %d: not on the start page\n", no); _exit(3); }
    for (int i = 0; i < 3 && S->state == SH_START; i++) { g_down[0] = ARC_PLAY; picture(); }      /* another song, or the one that plays; START */
    for (int i = 0; i < 300 && S->state == SH_COUNT; i++) picture();
    if (S->state == SH_SONG) { load(0, kind, from, 0); picture(); d[0].playing = 1; for (int i = 0; i < 6 && S->state == SH_SONG; i++) picture(); N->waited++; }
    if (S->state != SH_PLAY) { N->refused++; _exit(0); }                  /* it can not be read, or is at its end: it says so on the screen */
    if (r(4)) g_down[0] = g_down[1] = ARC_PLAY;
    for (int i = 0; i < 3; i++) picture();
    g_wild = 1;
    for (int i = 0, n = 300 + (int)r(1800); i < n && S->state != SH_RESULT && S->state != SH_START && S->state != SH_LIST; i++) {
        if (S->state == SH_PAUSE && r(3) == 0) g_down[0] = ARC_PLAY;
        if (r(60) == 0) disturb();
        picture();
    }
    if (S->state == SH_RESULT) { N->ended++; for (int i = 0; i < 20; i++) picture(); }
    free(A); free(bands);
}
int main(int argc, char **argv)
{
    int most = argc > 1 ? atoi(argv[1]) : 240, from = argc > 2 ? atoi(argv[2]) : 0, bad = 0; struct note all; memset(&all, 0, sizeof all); setvbuf(stdout, NULL, _IOLBF, 0);
    N = mmap(NULL, sizeof *N, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (int e = from; e < from + most; e++) {
        memset(N, 0, sizeof *N); int st = 0; pid_t p = fork(); if (!p) { alarm(200); one(e); _exit(0); }
        waitpid(p, &st, 0); all.pictures += N->pictures; all.counted += N->counted > 0; all.raced += N->raced; all.ended += N->ended; all.waited += N->waited; all.refused += N->refused;
        if (st) { printf("  round %d DIED, signal %d, exit %d, in %s, phase %d, count %d, picture %ld; grid %s\n", e, WIFSIGNALED(st) ? WTERMSIG(st) : 0, WIFEXITED(st) ? WEXITSTATUS(st) : 0, N->doing, N->phase, N->count, N->pictures, GRID[e % G_KINDS]); bad++; }
    }
    int thin = most >= 120 && (all.counted < most / 5 || all.raced < most / 5 || all.ended < most / 20);      /* a test that never gets there proves nothing. A third could at best: 4 of 10 places are too near the end, 3 of 8 speeds too slow for the count */
    printf("%s SO1 %d songs of 12 kinds, %ld pictures; %ld times through the count, %ld races driven, %ld to the end, %ld after CHOOSE A SONG, %ld not taken; %d died\n", bad || thin ? "FAIL" : "PASS", most, all.pictures, all.counted, all.raced, all.ended, all.waited, all.refused, bad);
    return bad || thin;
}
