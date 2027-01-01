/* host_fxctl_test.c -- ExtendRR: the FX page's choice on the player's own FX controls, on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real fx_ctl.c with everything under it, and fx_grid.h. The player is played by hand here: FX ON/OFF, LEVEL, BEAT, the
 * channel switch with its three last blocks on the old channel. At the end the page, the keys and the sound run on threads of their own.
 */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/mods/beatx/fx_rack.c"
#include "../src/mods/beatx/fx_unit.c"
#include "../src/mods/beatx/fx_list.c"
#include "../src/mods/beatx/fx_ctl.c"
#include "../src/mods/beatx/fx_chain.c"
#include "../src/mods/beatx/fx_grid.h"
#include "../src/mods/practice/bm_grid.c"

#define N  64
#define SR 44100.f
#define CLICK .003f                      /* the tone alone makes 0.0005, the edges of TRANS GATE 0.0025, a real step more than 0.01 */
enum { GATE = 7, SPACE = 12, NOISE = 13, TREMOLO = 14, PHONE = 17, RISER = FXT_RISER };       /* tiles */
static struct fx_ctl *C;
static float *mem;
static int done, bad;
static struct fx_look K;
static float b[2 * N], c[2 * N], z[2], step;
static long T;

static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }
static void fresh(void)
{
    fx_ctl_init(C, mem);
    K = (struct fx_look){ .ch = FXC_DECK1, .level = 1.f, .beats = 1.f, .at = { 0., 126.f, 1, 0 } };
    T = 0; z[0] = z[1] = step = 0.f;
}
/* one block. 1 = the song is as it was, bit for bit */
static int go(void)
{
    for (int i = 0; i < N; i++) { double a = 2 * M_PI * 220. * (double)(T * N + i) / SR; b[2 * i] = .5f * (float)sin(a); b[2 * i + 1] = .5f * (float)cos(a); }
    memcpy(c, b, sizeof c);
    fx_ctl_run(C, &K, SR, b, N);
    for (int i = 0; i < N; i++) { float d = fabsf(b[2 * i] - 2 * z[1] + z[0]); if (T > 2 && d > step) step = d; z[0] = z[1]; z[1] = b[2 * i]; }
    K.at.beats += 126. / 60 / SR * N; T++;
    return !memcmp(b, c, sizeof b);
}
static int many(int n) { int same = 1; while (n--) same &= go(); return same; }
static int never(int n) { int same = 0; while (n--) same += go(); return !same; }

static void nothing_taken(void)
{
    int same = 1;
    fresh();
    for (int i = 0; i < 4000; i++) { K.on = i / 7 % 2; K.trans = i / 11 % 2; K.ch = i / 40 % 7; K.leaves = i % 40 > 36; K.level = (float)(i % 5) / 4.f; same &= go(); }
    check(same, "nothing taken on the page: the player's sound bit for bit, whatever its controls do");
}
static void controls(void)
{
    fresh(); fx_ctl_take(C, PHONE);
    int off = many(200); K.on = 1; int other = many(200);
    K.trans = 1; many(20); int on = never(300);
    K.level = 0.f; many(60); int nil = many(300);
    K.level = .7f; many(20); int again = never(100);
    K.on = 0; many(40); int out = many(300);
    check(off && out, "FX OFF: the song bit for bit");
    check(other, "another effect of the player stands on the switch: the one from the page keeps out of it");
    check(on && again, "FX ON: it plays");
    check(nil, "LEVEL 0: the song bit for bit");
    check(step < CLICK, "   and no step at any of these");
    K.on = 1; many(200); fx_ctl_take(C, SPACE); many(200); fx_ctl_take(C, -1); many(30);
    K.on = 0; many(6000);
    check(step < CLICK && many(100), "another one taken while it plays, then one of the player's: no step, and it rings out");
}
/* NOISE RISER makes sound itself: a knob that was left up starts nothing */
static void from_zero(void)
{
    fresh(); fx_ctl_take(C, RISER); K.trans = K.on = 1;
    check(many(400) && C->waits, "NOISE RISER taken with LEVEL up: the song bit for bit, and the page is told that it waits");
    K.level = .02f; int near = many(100) && C->waits; K.level = 0.f; many(5); int nil = !C->waits && many(100); K.level = .6f; many(20);
    check(near && nil && never(200), "   LEVEL to 0 and up again: it plays");
    K.on = 0; many(300); int rings = !go(); many(8 * 689); int still = many(100); K.on = 1; many(20);
    check(rings && still && never(200), "   OFF: the hall rings out, then the song bit for bit. ON again: it plays, the knob is known");
    fx_ctl_own(C, RISER, GATE); fx_ctl_take(C, FXT_N + FX_OWN); many(20); check(!C->waits && C->low, "   another one joins it: it goes on");
    fx_ctl_take(C, GATE); many(3); int gone = !C->waits; fx_ctl_own(C, GATE, RISER); fx_ctl_take(C, FXT_N + FX_OWN); many(3);
    check(gone && C->waits, "   taken anew, beside another one: it waits again");
}
static void moves(void)
{
    float other = 0;
    fresh(); fx_ctl_take(C, SPACE); K.on = K.trans = 1; many(700);
    K.leaves = 1; many(3);                                               /* 4.35 ms, then the player is on the other channel */
    float left = step; int gone = !memcmp(b, c, sizeof b);
    K.leaves = 0; K.ch = FXC_DECK2;
    for (int i = 0; i < 700; i++) {
        memset(b, 0, sizeof b); fx_ctl_run(C, &K, SR, b, N);
        for (int j = 0; j < 2 * N; j++) if (fabsf(b[j]) > other) other = fabsf(b[j]);
    }
    check(gone && left < CLICK, "CHANNEL moved while it plays: the old song is itself again before the player leaves it");
    check(other < 1e-12f, "   and nothing of it is heard on the new one");
    many(300); check(never(100), "   where the effect goes on");
}
static void way(int tile, const char *what)
{
    float away = 0, z0[2];
    fresh(); fx_ctl_take(C, tile); K.on = 1; K.trans = tile >= 0; many(700);
    FX_SET(&C->held, 1); FX_SET(&C->echo, 1); many(800);
    for (int i = 0; i < 100; i++) { go(); for (int j = 0; j < 2 * N; j++) if (fabsf(b[j]) > away) away = fabsf(b[j]); }
    FX_SET(&C->held, 2); many(10);                                       /* the button is up; the player takes a moment to switch off */
    memcpy(z0, b, sizeof z0);
    float early = fabsf(b[0]) + fabsf(b[1]);
    K.on = 0; many(20); int back = 0; for (int i = 0; i < 50; i++) { go(); float p = 0, q = 0; for (int j = 0; j < 2 * N; j++) { p += b[j] * c[j]; q += c[j] * c[j]; } back += p > .8f * q; }
    many(6000); int same = many(100);
    printf("     %s: held to the end %.3f, corner %.5f\n", what, away, step);
    check(away < .25f && early < .3f && back == 50 && same && step < CLICK, what);
    K.on = 1; many(20);
    check(tile < 0 ? many(50) : never(50), "   FX ON again: as before");
}
static void way_lost(void)
{
    fresh(); K.on = 1; many(100);
    FX_SET(&C->held, 1); FX_SET(&C->echo, 1); many(900);
    FX_SET(&C->held, 2); many((int)(.3f * SR / N) + 30);
    float p = 0, q = 0; for (int i = 0; i < 20; i++) { go(); for (int j = 0; j < 2 * N; j++) { p += b[j] * c[j]; q += c[j] * c[j]; } }
    check(p > .8f * q, "the player never switches off: the song is back all the same after 0.3 s");
}
static void cut(void)
{
    fresh(); fx_ctl_take(C, SPACE); K.on = K.trans = 1; many(700);
    __atomic_fetch_add(&C->drop, 1, __ATOMIC_RELEASE); many(3); int gone = many(500);
    K.on = 0; int off = many(100); K.on = 1; many(20);
    check(gone && off && step < CLICK, "CUT: in three blocks nothing of it is left, no step, and it stays away until FX was OFF");
    check(never(100), "   FX ON again: it plays");
}
static void beat_choice(void)
{
    fresh();
    check(fx_ctl_choice(C) == -1 && !fx_ctl_def(C), "nothing taken: BEAT is the player's");
    fx_ctl_beat(C, 1); fx_ctl_take(C, TREMOLO); check(fx_ctl_choice(C) == -1, "TREMOLO: BEAT is a length, the player's");
    fx_ctl_take(C, GATE);
    for (int i = 0; i < 9; i++) fx_ctl_beat(C, 1);
    int top = fx_ctl_choice(C); fx_ctl_speed(C, 1);
    check(top == 5 && fx_ctl_manual(C) && C->speed == FX_SPEED_FIRST + 1, "TRANS GATE: BEAT > goes to MANUAL and stops there, a click of the knob is one speed");
    for (int i = 0; i < 9; i++) fx_ctl_speed(C, 1);
    int fast = C->speed; K.at.bpm = 174.f; go(); fx_ctl_speed(C, 0); int less = C->speed;
    for (int i = 0; i < 9; i++) fx_ctl_speed(C, -1);
    for (int i = 0; i < 9; i++) fx_ctl_beat(C, -1);
    check(fast == 5 && less == 4 && C->speed == 0 && fx_ctl_choice(C) == 0 && !fx_ctl_manual(C), "   both stop at their ends, 1/32 is not there at 174 BPM");
    fx_ctl_take(C, NOISE); int first = fx_ctl_choice(C); fx_ctl_take(C, GATE); fx_ctl_beat(C, 2); fx_ctl_take(C, NOISE); fx_ctl_take(C, GATE);
    check(first == 2 && fx_ctl_choice(C) == 2, "each effect keeps its own BEAT");
    int own = 0; for (int i = 0; i < FXT_N; i++) own |= FX_TILE[i].stock ? 1 << FX_TILE[i].stock : 0;
    int mine = 0; for (int i = 0; i < FXT_N; i++) if (FX_TILE[i].ours >= 0) { mine |= 1 << FX_TILE[i].ours; own |= strcmp(FX_TILE[i].name, FX_LIST[FX_TILE[i].ours].name) ? 1 : 0; }
    check(own == 0x1fe && mine == (1 << FXL_N) - 1 && !strcmp(FX_TILE[FXT_REV_ROLL].name, "REV ROLL"), "19 tiles: the player's 8, REV ROLL and all of FX_LIST under their own names");
}

static struct fx_grid *G;
static void copy(uint32_t n, uint32_t from, uint32_t len, int bar1, int32_t offset)
{
    struct fx_grid_copy *g = fx_grid_free(G);
    if (!g) return;
    g->n = n; g->offset_ms = offset;
    for (uint32_t i = 0; i < n; i++) g->b[i] = (struct bm_beat){ .bar = (uint16_t)((i + (uint32_t)bar1 - 1) % 4 + 1), .bpm_x100 = 12000, .ms = from + i * len };
    fx_grid_say(G);
}
static void grid(void)
{
    double at = -9; int ok = 1;
    memset(G, 0, sizeof *G);
    check(!fx_grid_at(G, 44100, &at), "no grid: it says so");
    copy(1000, 250, 500, 3, 0); fx_grid_take(G);                         /* the first beat is a 3 */
    for (int beat = 0; beat < 990; beat++) {
        int32_t pos = (int32_t)((250. + 500. * beat) * 44.1) + 1;
        if (!fx_grid_at(G, pos, &at)) { ok = 0; continue; }
        double want = beat % 4 == 2 ? 0 : beat % 4 == 3 ? 1 : beat % 4 == 0 ? 2 : 3;
        ok &= fabs(at - floor(at / 4) * 4 - want) < .001;
    }
    check(ok, "a multiple of 4 is the first beat of a bar, wherever the grid begins");
    ok = fx_grid_free(G) != NULL; copy(1000, 0, 400, 1, 10); ok &= fx_grid_free(G) == NULL;
    ok &= fx_grid_at(G, (int32_t)(750 * 44.1), &at) && fabs(at - 3.) < .001;
    fx_grid_take(G); ok &= fx_grid_free(G) != NULL && fx_grid_at(G, (int32_t)(810 * 44.1), &at) && fabs(at - 2.) < .001;
    check(ok, "another song: the old grid until the sound thread takes the new one, and no copy is made under it");
}

/* ---- threads: the page and its keys, the one that copies grids, the sound ---- */
static int stop;
static void *hands(void *a)
{
    unsigned s = 7; (void)a;
    while (!__atomic_load_n(&stop, __ATOMIC_ACQUIRE)) {
        s = s * 1664525u + 1013904223u; unsigned r = s >> 16;
        switch (r % 9) {
        case 0: case 1: fx_ctl_take(C, (int)(r / 9 % (FXT_N + 1)) - 1); break;
        case 2: fx_ctl_beat(C, r & 64 ? 1 : -1); break;
        case 3: fx_ctl_speed(C, r & 64 ? 1 : -1); break;
        case 4: FX_SET(&C->held, 1); __atomic_fetch_add(&C->echo, 1, __ATOMIC_RELEASE); break;
        case 5: FX_SET(&C->held, 2); break;
        case 6: __atomic_fetch_add(&C->drop, 1, __ATOMIC_RELEASE); break;
        default: { float x; __atomic_load(&C->beats, &x, __ATOMIC_RELAXED); if (x < 0.f || FX_GET(&C->far) > 1000 || FX_GET(&C->level) > 1000) bad++; (void)fx_ctl_manual(C); (void)fx_ctl_def(C); }
        }
        if (r % 5 == 0) usleep(200);
    }
    return NULL;
}
static void *copies(void *a)
{
    unsigned k = 0; (void)a;
    while (!__atomic_load_n(&stop, __ATOMIC_ACQUIRE)) { k++; copy(100 + k % 900, k % 700, 300 + k % 400, 1 + (int)(k % 4), 0); usleep(300); }
    return NULL;
}
static void together(void)
{
    pthread_t t[2]; unsigned s = 3; int fine = 1; float in = 0, top = 0;
    fresh(); memset(G, 0, sizeof *G);
    pthread_create(&t[0], 0, hands, NULL); pthread_create(&t[1], 0, copies, NULL);
    for (int i = 0; i < 40000; i++) {
        s = s * 1664525u + 1013904223u; unsigned r = s >> 16;
        if (r % 300 == 0) K.on ^= 1;
        if (r % 700 == 1) K.trans ^= 1;
        if (r % 200 == 2) K.level = (float)(r / 200 % 5) / 4.f;
        if (r % 900 == 3) { K.leaves = 1; } else if (K.leaves && ++K.leaves > 3) { K.leaves = 0; K.ch = (int)(r / 900 % 7); }
        fx_grid_take(G); double at = 0; K.at.grid = fx_grid_at(G, i * N, &at); if (K.at.grid) K.at.beats = at;
        go();
        for (int j = 0; j < 2 * N; j++) { fine &= isfinite(b[j]) != 0; if (fabsf(b[j]) > top) top = fabsf(b[j]); if (fabsf(c[j]) > in) in = fabsf(c[j]); }
        if (i % 64 == 0) usleep(100);
    }
    __atomic_store_n(&stop, 1, __ATOMIC_RELEASE);
    pthread_join(t[0], NULL); pthread_join(t[1], NULL);
    printf("     together: song %.3f, out %.3f\n", in, top);
    check(fine && top <= 1.f, "page, keys, grid copies and sound at once: no bad number, never over full scale");
}

int main(void)
{
    C = malloc(sizeof *C); mem = calloc(FXP_N * FX_MEM, sizeof *mem); G = calloc(1, sizeof *G);
    if (!C || !mem || !G) return 2;
    nothing_taken(); controls(); from_zero(); moves();
    way(-1, "ECHO OUT from one of the player's effects: the song goes, and is back once FX is OFF");
    way(SPACE, "ECHO OUT from SPACE"); way(GATE, "ECHO OUT from TRANS GATE"); way(NOISE, "ECHO OUT from NOISE UP");
    way_lost(); cut(); beat_choice(); grid(); together();
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", done, bad);
    free(C); free(mem); free(G);
    return bad != 0;
}
