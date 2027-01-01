/* arcade_session_test.c -- ExtendRR: RR Arcade, whole evenings: all real games, one after the other, without leaving.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real shell, the real games and one canvas, as arcade.c has them, with songs as long as real ones (7 minutes, 900 beats,
 * 63,000 waveform entries) on two decks. Pictures come as they do on the player: some steps of 10 ms, then one picture, and
 * the steps before a picture end anywhere, also right after a game was started. Each evening is a process of its own, so a
 * fatal signal is seen from outside, with the last thing that was on the screen.
 * Usage: arcade_session_test [evenings] [games an evening] [first evening]
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/arc_shell.h"

static const struct arc_game *const LIST[] = { &arc_pong, &arc_taptap, &arc_invaders, &arc_kart, &arc_fishing, &arc_blocks };
#define GAMES (int)(sizeof LIST / sizeof *LIST)

/* what the evening leaves behind when it dies */
static struct note { long pictures, first, games, stood, part; int state, digit, players, level, option, steps, room; char game[24], doing[24]; } *N;
static uint32_t R; static unsigned r(unsigned n) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; return (R >> 7) % n; }

/* ---- two songs of real size ---- */
struct tape { uint8_t *bands; struct arc_beat *beats; uint32_t nbands, nbeats, bpm, ms; };
static struct tape tape_make(int beats, uint32_t bpm_x100, uint32_t seed)
{
    struct tape t = { .nbeats = (uint32_t)beats, .bpm = bpm_x100, .ms = (uint32_t)((uint64_t)beats * 6000000 / bpm_x100) + 400 };
    t.nbands = t.ms * 3 / 20; t.bands = malloc(t.nbands * 3); t.beats = calloc(t.nbeats, sizeof *t.beats);
    for (uint32_t i = 0; i < t.nbeats; i++) t.beats[i] = (struct arc_beat){ (uint32_t)((uint64_t)i * 6000000 / bpm_x100) + 120, (uint8_t)(i % 4 + 1), { 0 } };
    for (uint32_t i = 0; i < t.nbands; i++) {
        uint32_t q = (uint32_t)((uint64_t)(i * 20 / 3) * bpm_x100 * 16 / 6000000), part = q / 512 % 4, in = (uint32_t)((uint64_t)(i * 20 / 3) * bpm_x100 / 23437) & 255; seed = seed * 1664525u + 1013904223u;
        int low = part == 1 ? 4 : 120 - (int)(in > 110 ? 110 : in), mid = 30 + (int)(seed >> 16 & 31), high = q % 4 == 2 ? 100 - (int)(in & 63) : 12;
        t.bands[i * 3] = (uint8_t)low; t.bands[i * 3 + 1] = (uint8_t)mid; t.bands[i * 3 + 2] = (uint8_t)high;
    }
    return t;
}
static struct tape T[3]; static struct arc_deck d[2]; static uint32_t g_gen = 1;
static void load(int k, int which, uint32_t ms, int playing)
{
    static const char *const NAME[] = { "Night Ferry", "Glass Signal (Extended Mix)", "Slow Harbour" }; const struct tape *t = &T[which];
    d[k] = (struct arc_deck){ .loaded = 1, .playing = (uint8_t)playing, .level = 256, .gen = ++g_gen, .pos_smp = (uint32_t)((uint64_t)ms * 441 / 10), .bpm_x100 = t->bpm, .rate_q16 = 65536, .left_ms = t->ms - ms, .total_ms = t->ms,
        .left_known = 1, .title = NAME[which], .artist = "Nobody", .bands = t->bands, .nbands = t->nbands, .beats = t->beats, .nbeats = t->nbeats };
}
static void decks_on(int ms) { for (int k = 0; k < 2; k++) if (d[k].playing) { d[k].pos_smp += (uint32_t)ms * 441 / 10; if (d[k].left_ms <= (uint32_t)ms) d[k].playing = 0; else d[k].left_ms -= (uint32_t)ms; } }

/* ---- the player's part of arcade.c: arc_picture ---- */
static struct { struct arc_shell shell; uint8_t held[2]; uint64_t canvas[]; } *A; static struct arc_scores best;
#define S (&A->shell)
static struct arc_canvas *cv(void) { return (struct arc_canvas *)(void *)A->canvas; }
#define C cv()
static int g_every;                                                       /* steps to a picture; 0: any */
static struct arc_input g_next[2];
static void hand(int p, uint8_t bit) { g_next[p].down |= bit; }
static int random_hands;
/* the screen as the player has it: only the strips arc_shell_rows names. Beside it a fresh picture; a page that stands has to be the same */
static uint16_t *g_screen; static struct arc_canvas *g_fresh;
static void to_screen(void)
{
    static struct arc_shell t; uint32_t rows = arc_shell_rows(S, d), moves = 0; int st = S->state, k; size_t strip = ARC_STRIP * ARC_PX_W;
    if (rows != 0xffffffffu) { t = *S; arc_shell_draw(&t, g_fresh, d); }
    if (rows) { arc_shell_draw(S, C, d); for (k = 0; k < 8; k++) if (rows >> k & 1) memcpy(g_screen + (size_t)k * strip, arc_canvas_px(C) + (size_t)k * strip, strip * 2);
        if (st <= SH_START && !S->game_on && C->nsprites) { printf("  %d sprites of the last game are still there\n", C->nsprites); _exit(9); } }
    if (rows == 0xffffffffu) return;
    if (rows) N->part++; else N->stood++;
    moves = st == SH_LIST ? 0x1e : st == SH_START ? 0x3e : st == SH_PAUSE || (st == SH_RESULT && arc_shell_game(S)->summary) ? 0xff : 0;
    for (k = 0; k < 8; k++) if (!((moves & ~rows) >> k & 1) && memcmp(g_screen + (size_t)k * strip, arc_canvas_px(g_fresh) + (size_t)k * strip, strip * 2)) { printf("  strip %d is old, rows %02x, page %d, ask %d\n", k, rows & 0xff, st, S->ask); _exit(9); }
}
static void picture(void)
{
    struct arc_input in[2]; int n = g_every ? g_every : r(20) == 0 ? 20 + (int)r(20) : 1 + (int)r(9), was = S->state;
    for (int i = 0; i < n; i++) {
        memcpy(in, g_next, sizeof in); memset(g_next, 0, sizeof g_next);
        if (random_hands) for (int p = 0; p < 2; p++) { if (r(3)) in[p].jog += (int)r(61) - 30; if (r(9) == 0) in[p].down |= (uint8_t)(4u << r(4)); if (r(50) == 0) in[p].down |= ARC_PLAY; if (r(4) == 0) in[p].held |= ARC_TOUCH; if (r(6) == 0) in[p].held |= ARC_CUE; if (r(6) == 0) in[p].up |= (uint8_t)(1u << r(7)); }
        arc_shell_step(S, in, d, (uint32_t)(n - 1 - i) * 10);
    }
    strcpy(N->doing, "drawing"); to_screen(); strcpy(N->doing, "between pictures");
    N->pictures++; if (was == SH_COUNT && S->state == SH_PLAY) N->first++;
    N->state = S->state; uint32_t t = (S->ms - S->since) * 3 / SH_COUNT_MS; N->digit = S->state == SH_COUNT ? 3 - (int)(t > 2 ? 2 : t) : 0; N->steps = n; N->room = ARC_SPRITE_ROOM - (int)C->used;
    decks_on(n * 10);
}
static int page(int state, int most) { while (S->state != state && most--) picture(); return S->state == state; }
static void tap(int p, uint8_t bit) { hand(p, bit); picture(); picture(); }

/* ---- an evening ---- */
static void play(int which, int other, int choice, int option)
{
    while (S->state != SH_LIST) { if (r(4)) g_next[0].panel = ARC_BACK; else hand(0, ARC_CUE); picture(); if (S->leaves) { S->leaves = 0; d[0].playing = d[1].playing = 0; } if (S->state == SH_SONG && r(3) == 0) { load(0, (int)r(3), r(2) * 60000, 0); picture(); d[0].playing = 1; } }
    S->leaves = 0;
    while (S->pick != which) { g_next[0].knob = S->pick < which ? 1 : -1; picture(); }
    tap(0, ARC_PLAY);                                                     /* through all the questions, some of them twice */
    for (int i = 0; i < 12 && S->state == SH_START && S->ask != ASK_READY; i++) { if (r(2)) { g_next[0].knob = (int8_t)((int)r(5) - 2); picture(); } if (r(6) == 0) { g_next[0].panel = ARC_BACK; picture(); if (S->state == SH_LIST) hand(0, ARC_PLAY); } else g_next[0].panel = ARC_PUSH; picture(); }
    if (S->state == SH_LIST) tap(0, ARC_PLAY);
    if (S->state == SH_START) S->ask = ASK_READY;
    S->other = other && LIST[which]->other; S->choice = S->lev = choice; S->lev %= 3; picture(); if (option) tap(1, ARC_PAD1);
    const struct arc_game *g = arc_shell_game(S); snprintf(N->game, sizeof N->game, "%s", g->id); N->players = choice < 3 ? 1 : 2; N->level = choice % 3; N->option = S->option; N->games++;
    if (r(6) == 0) { d[0].playing = d[1].playing = 0; } else if (!d[0].playing && !d[1].playing) load((int)r(2), (int)r(3), r(4) * 50000, 1);
    if (r(4) == 0) load(1, (int)r(3), r(4) * 50000, 1);
    hand(0, ARC_PLAY); picture();
    for (int i = 0; i < 400 && S->state == SH_COUNT; i++) { if (r(1500) == 0) load((int)r(2), (int)r(3), 0, 1); picture(); }
    if (S->state == SH_SONG) { load(0, (int)r(3), 0, 0); picture(); d[0].playing = 1; page(SH_PLAY, 5); }
    random_hands = 1; hand(0, ARC_PLAY); hand(1, ARC_PLAY);
    for (int i = 0, n = 60 + (int)r(500); i < n && S->state != SH_RESULT; i++) {
        picture(); if (S->state == SH_PAUSE && r(3) == 0) tap(0, ARC_PLAY);
        if (r(400) == 0) load((int)r(2), (int)r(3), r(5) * 60000, 1);
        if (r(500) == 0) d[r(2)].playing ^= 1;
        if (r(300) == 0) arc_shell_away(S);
        if (r(700) == 0) { int k = (int)r(2); d[k].pos_smp = d[k].pos_smp > 2000000 ? d[k].pos_smp - 2000000 : 0; }
    }
    random_hands = 0; memset(g_next, 0, sizeof g_next);
    if (r(3) == 0) { if (S->state == SH_PLAY) g_next[0].panel = ARC_BACK; for (int i = 0; i < 25; i++) picture(); }      /* nobody touches anything: the pause or the result stands */
}
static void evening(int no, int games)
{
    R = 77u + (uint32_t)no * 2654435761u; R = R ? R : 1; r(9);
    A = calloc(1, sizeof *A + arc_canvas_bytes()); arc_canvas_clear(C); g_screen = calloc(ARC_PX_W * ARC_PX_H, 2); g_fresh = calloc(1, arc_canvas_bytes()); arc_canvas_clear(g_fresh); arc_shell_open(S, LIST, GAMES, R, &best);
    g_every = no % 3 ? 0 : 5;                                             /* the player's 20 pictures a second, or any */
    memset(d, 0, sizeof d); load(0, no % 3, 30000, 1);
    for (int i = 0; i < 3; i++) picture();
    for (int i = 0; i < games; i++) { int w = (int)r(GAMES); play(w, (int)r(2), (int)r(6), (int)r(2)); }
    free(A); free(g_screen); free(g_fresh);
}

int main(int argc, char **argv)
{
    int most = argc > 1 ? atoi(argv[1]) : 24, games = argc > 2 ? atoi(argv[2]) : 12, from = argc > 3 ? atoi(argv[3]) : 0, bad = 0; long pics = 0, first = 0, played = 0, stood = 0, part = 0;
    setvbuf(stdout, NULL, _IOLBF, 0);
    N = mmap(NULL, sizeof *N, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    T[0] = tape_make(900, 12800, 5); T[1] = tape_make(1210, 17400, 6); T[2] = tape_make(640, 9200, 7);
    for (int e = from; e < from + most; e++) {
        memset(N, 0, sizeof *N); int st = 0; pid_t p = fork();
        if (!p) { evening(e, games); _exit(0); }
        waitpid(p, &st, 0); pics += N->pictures; first += N->first; played += N->games; stood += N->stood; part += N->part;
        if (st) {
            static const char *const PAGE[] = { "the list", "the start page", "choose a song", "the count", "the game", "the pause", "the result" };
            printf("  evening %d DIED, signal %d, exit %d, %s: game %ld, %s, %d player(s), level %d, option %d; on the screen: %s", e, WIFSIGNALED(st) ? WTERMSIG(st) : 0, WIFEXITED(st) ? WEXITSTATUS(st) : 0, N->doing, N->games, N->game, N->players, N->level, N->option, PAGE[N->state]);
            if (N->digit) printf(" at %d", N->digit);
            printf(" (picture %ld)\n", N->pictures); bad++;
        }
    }
    printf("%s SE1 %d evenings, %ld games one after the other, %ld pictures, %ld of them the first of a game, %ld stood, %ld new in part; %d died\n", bad ? "FAIL" : "PASS", most, played, pics, first, stood, part, bad);
    return bad != 0;
}
