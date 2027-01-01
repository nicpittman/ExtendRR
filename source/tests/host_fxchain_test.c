/* host_fxchain_test.c -- ExtendRR: two effects of the FX page one after the other, on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real fx_chain.c and fx_ctl.c with everything under them. The player's own effect is played by hand: it adds twice the song,
 * more than its ECHO does on made-up music, so that what comes into ours is far over full scale. Every pair OWN can have is played.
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

#define N  64
#define SR 44100.f
#define TRANS 2
static struct fx_ctl *C;
static float *mem;
static int done, bad;
static struct fx_look K;
static float b[2 * N], c[2 * N], z[2], step, top, amp, stock;
static long T;
static int late, was_type = TRANS, left_blocks;       /* the player's effect follows the page so many blocks later */
static unsigned seed = 9;

static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }
static unsigned some(unsigned n) { seed = seed * 1664525u + 1013904223u; return (seed >> 12) % n; }
static void fresh(float loud)
{
    fx_ctl_init(C, mem);
    K = (struct fx_look){ .ch = FXC_DECK1, .level = 1.f, .beats = .5f, .at = { 0., 126.f, 1, 0 } };
    T = 0; late = left_blocks = 0; was_type = TRANS; z[0] = z[1] = step = top = stock = 0.f; amp = loud;
}
/* one block: the song, a tone, then the player's effect (`stock` times the song on top), then ours. 1 = nothing of ours in it, bit for bit */
static int go(void)
{
    float a[2 * N], loud = 0.f; struct fx_parts p = fx_parts(C->tile, C->own);
    for (int i = 0; i < N; i++) { double t = 2 * M_PI * 220. * (double)(T * N + i) / SR; a[2 * i] = amp * (float)sin(t); a[2 * i + 1] = amp * (float)cos(t); }
    for (int i = 0; i < 2 * N; i++) if (fabsf(a[i]) > loud) loud = fabsf(a[i]);
    int to = p.tile[0] >= 0 && p.stock ? p.stock : TRANS;
    if (to == was_type) left_blocks = late; else if (left_blocks-- <= 0) { was_type = to; left_blocks = late; }
    K.type = was_type; K.trans = K.type == TRANS;
    K.song = C->tile >= FXT_N ? loud : 0.f;
    for (int i = 0; i < 2 * N; i++) b[i] = a[i] + (K.on && p.stock ? stock * a[i] : 0.f);
    memcpy(c, b, sizeof c);
    C->low = 1;                                                          /* NOISE RISER: LEVEL was at 0 (host_fxctl_test.c) */
    fx_ctl_run(C, &K, SR, b, N);
    for (int i = 0; i < 2 * N; i++) if (!(fabsf(b[i]) <= top)) top = fabsf(b[i]);      /* a bad number counts too */
    for (int i = 0; i < N; i++) { float d = fabsf(b[2 * i] - 2 * z[1] + z[0]); if (T > 2 && d > step) step = d; z[0] = z[1]; z[1] = b[2 * i]; }
    K.at.beats += 126. / 60 / SR * N; T++;
    return !memcmp(b, c, sizeof b);
}
static int many(int n) { int same = 1; while (n--) same &= go(); return same; }
static int never(int n) { int same = 0; while (n--) same += go(); return !same; }
static int out(void) { int k = 0; for (int i = 0; i < 12000 && k < 100; i++) k = go() ? k + 1 : 0; return k == 100; }      /* it rings out: then the song, bit for bit */

static void table(void)
{
    int ok = 1, pairs = 0, right = 1; char n[24];
    for (int i = 0; i < FX_CHAINS - 1; i++) {
        const struct fx_chain *k = &FX_CHAIN[i]; struct fx_parts p = fx_parts(FXT_N + i, -1);
        ok &= fx_chain_can(k->first, k->second) && p.tile[0] == k->first && p.tile[1] == k->second && k->first != k->second;
        for (int j = 0; j < i; j++) ok &= FX_CHAIN[j].first != k->first || FX_CHAIN[j].second != k->second;
        for (int j = 0; j < 2; j++) { int f = FX_TILE[j ? k->second : k->first].ours; if (f >= 0 && FX_LIST[f].picks) ok &= k->pick[j] >= 0 && k->pick[j] < FX_LIST[f].picks; }
    }
    check(ok, "every chain made up here is one that can be, no two are the same, and what stays is a choice the effect has");
    for (int i = 0; i < FXT_N; i++) for (int j = 0; j < FXT_N; j++) {
        struct fx_parts p = fx_parts(FXT_N + FX_OWN, i | j << 8);
        if (!fx_chain_can(i, j)) { right &= i == j || FX_TILE[j].ours < 0; continue; }
        pairs++; fx_chain_name(n, sizeof n, i, j); right &= strlen(n) < 16;
        right &= p.stock == FX_TILE[i].stock && (p.f[1] >= 0) == (FX_TILE[i].ours >= 0) && p.f[0] >= 0 && p.beat < 2 && (p.beat < 1 || p.f[1] >= 0);
        if (p.beat >= 0) right &= FX_LIST[(int)p.f[(int)p.beat]].picks > 1;
    }
    check(right && pairs == 10 * 18, "OWN: 180 pairs, the second one always of this mod; their names fit CDJ View");
    struct fx_parts p = fx_parts(FXT_N + FX_OWN, -1); check(p.tile[0] == -1 && p.f[0] == -1, "OWN before it is put together is nothing");
}
/* what a push on the page does with what is on (fx_join) */
static void joins(void)
{
    #define PLAYERS(t) (FX_TILE[t].ours < 0)
    int ok = 1, right = 1, says = 1, alone = 1, most = 0; char t[96];
    for (int a = 0; a < FXT_N; a++) for (int b = -1; b < FXT_N; b++) for (int x = 0; x < FXT_N; x++) for (int two = 0; two < 2; two++) {
        if ((b >= 0 && !fx_chain_can(a, b)) || (b >= 0 && !two) || x == a || x == b) continue;
        struct fx_join j = fx_join(a, b, x, two); int had = 1 + (b >= 0), have = 1 + (j.b >= 0);
        ok &= (j.a == x || j.b == x) && (j.b < 0 || fx_chain_can(j.a, j.b)) && (j.a == x || j.a == a || j.a == b) && (j.b < 0 || j.b == x || j.b == a || j.b == b);
        ok &= have == had + 1 - (j.gone >= 0) && (j.gone < 0 || ((j.gone == a || j.gone == b) && j.gone != j.a && j.gone != j.b)) && (j.gone < 0) == (j.why == FXJ_JOINS);
        if (two && b < 0) right &= (j.gone < 0) == !(PLAYERS(a) && PLAYERS(x));                      /* the player's two are the only ones that can not */
        if (j.why == FXJ_STOCK) right &= PLAYERS(a) && PLAYERS(x) && j.gone == a && j.b == b;         /* one of ours beside them stays */
        if (!two) alone &= j.b < 0 && j.gone == a;
        t[0] = 'x'; fx_join_says(t, sizeof t, &j, x); says &= j.gone < 0 ? !t[0] : strstr(t, FX_TILE[(int)j.gone].name) == t && strlen(t) < sizeof t - 1;
        if ((int)strlen(t) > most) most = (int)strlen(t);
    }
    check(ok, "a push: what plays then is a pair that can be, the pushed one is in it, and at most one had to go");
    check(right, "   two of the player's own can not be on together, all others join, and what can stay does"); check(alone, "   no memory for two: it takes the place of the first");
    printf("     the longest line: %d letters\n", most); check(says, "   the line names the one that went, and nothing went is no line");
    struct fx_join j = fx_join(-1, -1, 1, 1); check(j.a == 1 && j.b < 0 && j.gone < 0, "   nothing is on: that one alone");
}
/* every pair as pushes put it together and take it apart while it plays (a, then b2 beside it, then a off), the player's own effect coming a moment late: only ours is listened to here */
static void come_and_go(void)
{
    float worst = 0; int pairs = 0, ok = 1, holes = 0, clean = 1;
    for (int a = 0; a < FXT_N; a++) for (int b2 = 0; b2 < FXT_N; b2++) {
        struct fx_join p = fx_join(a, -1, b2, 1);
        #define TWIN(t) (FX_TILE[t].stock && (t) != 0 && (t) != 6)      /* the player's own are played by hand here, all alike: DELAY and TRANS stand for the eight */
        if (a == b2 || p.gone >= 0 || TWIN(a) || TWIN(b2)) continue;
        int i = p.a, j = p.b, wait = FX_TILE[i].stock ? 40 : 0; float plays, joint;
        #define ONE(t) fx_ctl_take(C, FX_TILE[t].stock ? -1 : (t))
        fresh(.4f); late = wait; ONE(a); K.on = 1; many(700); fx_ctl_own(C, i, j); fx_ctl_take(C, FXT_N + FX_OWN); many(900); ONE(b2); many(700); plays = step;      /* the same without anybody listening: how sharp these are by themselves */
        fresh(.4f); ONE(a); K.on = 1; many(700); K.on = 0; many(60); K.on = 1; float alone = 0; step = 0; many(500); alone = step;
        fresh(.4f); fx_ctl_own(C, i, j); fx_ctl_take(C, FXT_N + FX_OWN); K.on = 1; many(700); step = 0; many(1500); joint = step;
        fresh(.4f); ONE(b2); K.on = 1; many(700); step = 0; many(500); float other = step;
        float lim = 1.25f * fmaxf(fmaxf(alone, other), joint) + .004f;
        if (plays > lim) { ok = 0; if (plays / lim > worst) { worst = plays / lim; printf("     %s, then %s: corner %.4f, %.4f by themselves, %d blocks late\n", FX_TILE[a].name, FX_TILE[b2].name, plays, lim, wait); } }
        fresh(.4f); late = wait; ONE(a); K.on = 1; many(300); fx_ctl_own(C, i, j); fx_ctl_take(C, FXT_N + FX_OWN); many(300); ONE(b2); many(300); K.on = 0; clean &= out();
        pairs++;
    }
    /* TRANS GATE is on and the player's ECHO joins 40 blocks late: the gate goes on chopping */
    fresh(.4f); late = 40; fx_ctl_take(C, 7); K.on = 1; many(700); fx_ctl_own(C, 1, 7); fx_ctl_take(C, FXT_N + FX_OWN);
    for (int k = 0; k < 40; k++) { go(); holes += !fx_rack_busy(&C->rack, FXP_KEYS); }
    check(ok, "every pair, the second one pushed while the first plays, then the first one off: no corner they do not make by themselves"); check(clean, "   and after OFF the song bit for bit");
    check(!holes && pairs == 10 * 9 + 2 * 3 * 10, "   the player's effect comes late: the one of ours that is on goes on without a hole");
    K.type = 6; K.trans = 0; int kept = 0; for (int k = 0; k < 300; k++) { float s[2 * N]; for (int m = 0; m < 2 * N; m++) s[m] = .1f; K.type = 6; fx_ctl_run(C, &K, SR, s, N); if (k > 250) kept += fx_rack_busy(&C->rack, FXP_KEYS); }
    check(!kept, "   another one than the page asked for: ours is out after 0.3 s at the latest");
}
/* the row of choices on the page */
static void choices(void)
{
    int n;
    fresh(.4f); fx_ctl_take(C, 7); fx_ctl_row_set(C, 2); check(fx_ctl_row(C, &n) == FXL_TRANS_GATE && n == 6 && fx_ctl_row_at(C) == 2 && fx_ctl_choice(C) == 2, "TRANS GATE alone: the row is BEAT's, MANUAL is in it");
    fx_ctl_own(C, 1, 7); fx_ctl_take(C, FXT_N + FX_OWN); check(fx_ctl_row(C, &n) == FXL_TRANS_GATE && n == 5 && fx_ctl_row_at(C) == 2 && fx_ctl_stays(C) == 2 && !fx_ctl_def(C), "ECHO joins: BEAT is the player's, the row is the gate's, on the same pattern, without MANUAL");
    fx_ctl_row_set(C, 4); check(fx_ctl_stays(C) == 4, "   the knob sets another one"); fx_ctl_row_set(C, 5); check(fx_ctl_stays(C) == 4, "   and not one that is not there");
    fx_ctl_keep(C); fx_ctl_take(C, 7); check(fx_ctl_choice(C) == 4, "   ECHO goes: the gate keeps it");
    fx_ctl_own(C, 5, 7); fx_ctl_take(C, FXT_N + FX_OWN); fx_ctl_beat(C, -1); fx_ctl_keep(C); fx_ctl_take(C, 7); check(fx_ctl_choice(C) == 3, "CRUSH + GATE, BEAT <, CRUSH goes: the gate keeps what BEAT set");
    fx_ctl_own(C, 1, 10); fx_ctl_take(C, FXT_N + FX_OWN); check(fx_ctl_row(C, &n) < 0 && !n && fx_ctl_row_at(C) == -1, "ECHO + FILTER: no row");
}
static void off_and_on(int i)
{
    char t[90], n[24]; float most, first;
    fx_chain_name(n, sizeof n, FX_CHAIN[i].first, FX_CHAIN[i].second);
    fresh(.4f); fx_ctl_take(C, FXT_N + i);
    int off = many(300); K.on = 1; many(400); int on = FX_CHAIN[i].second == 7 ? !many(200) : never(200); most = step;      /* where the gate is open the song goes through as it is */
    first = top;
    K.level = 0.f; many(9000); int nil = many(300); K.level = 1.f; many(400);
    for (int j = 0; j < 40; j++) { K.level = (float)some(101) / 100.f; many(12); }
    K.on = 0; int rings = out();
    printf("     %-11s loudest %.3f, corner while it plays %.4f, at OFF, ON and LEVEL jumps %.4f\n", n, first, most, step);
    snprintf(t, sizeof t, "%s: OFF and LEVEL 0 bit for bit, ON it plays, and it rings out", n); check(off && on && nil && rings, t);
    check(step < 1.25f * most + .003f, "   no corner at ON, OFF or a jump of LEVEL that it does not make while it plays");
}
/* what changes while it plays, and the ways out */
static void changes(void)
{
    fresh(.4f); K.on = 1;
    fx_ctl_take(C, FXT_N); many(500); fx_ctl_take(C, FXT_N + 1); many(500); fx_ctl_take(C, 12); many(500); fx_ctl_take(C, FXT_N + 2); many(500);
    fx_ctl_own(C, 15, 14); fx_ctl_take(C, FXT_N + FX_OWN); many(500); fx_ctl_own(C, 9, 12); many(500); fx_ctl_take(C, -1); many(500);
    printf("     corner over all changes %.4f\n", step);
    check(step < .06f, "another chain, one effect, OWN put together anew, none: no step while it plays"); K.on = 0; check(out(), "   and the song is itself again");
    for (int i = 0; i < FX_CHAINS - 1; i++) {
        float away = 0; char t[90], n[24]; fx_chain_name(n, sizeof n, FX_CHAIN[i].first, FX_CHAIN[i].second);
        fresh(.4f); fx_ctl_take(C, FXT_N + i); stock = 2.f; K.on = 1; many(700);
        FX_SET(&C->held, 1); FX_SET(&C->echo, 1); many(1300); top = 0; many(100); away = top; FX_SET(&C->held, 2); many(10); K.on = 0;
        int rings = out(); K.on = 1; many(30); int again = never(50);
        printf("     %-11s ECHO OUT held to the end: %.3f\n", n, away);
        snprintf(t, sizeof t, "%s, ECHO OUT: both go into one echo, then the song; ON: the chain again", n); check(away < .25f && rings && again, t);
        fresh(.4f); fx_ctl_take(C, FXT_N + i); K.on = 1; many(700); __atomic_fetch_add(&C->drop, 1, __ATOMIC_RELEASE); many(4); many(40);
        int gone = many(300); K.on = 0; many(10); check(gone && many(100), "   CUT and BACKSPIN: ours are gone at once and stay away until FX was OFF");
    }
}
/* every pair, with everything moved by chance: a quiet song, one at full scale and one over it, the player's effect far over all of them */
static void every_pair(void)
{
    static const float LOUD[3] = { .25f, 1.f, 1.4f }; float worst = 0; int rings = 1, pairs = 0;
    for (int i = 0; i < FXT_N; i++) for (int j = 0; j < FXT_N; j++) {
        if (!fx_chain_can(i, j)) continue;
        for (int k = 0; k < 3; k++) {
            fresh(LOUD[k]); stock = 2.f; fx_ctl_own(C, i, j); fx_ctl_take(C, FXT_N + FX_OWN); K.on = 1;
            for (int m = 0; m < 60; m++) {
                K.level = (float)some(101) / 100.f; K.beats = (float)(1 << some(7)) / 16.f;
                if (!some(8)) K.on = !K.on;
                fx_ctl_beat(C, some(2) ? 1 : -1); fx_ctl_speed(C, some(2) ? 1 : -1);
                if (!some(20)) { FX_SET(&C->held, 1); __atomic_fetch_add(&C->echo, 1, __ATOMIC_RELEASE); } else if (!some(4) && C->held) FX_SET(&C->held, 2);
                many(1 + (int)some(24));
            }
            float over = top - fmaxf(1.f, LOUD[k]); if (!(over <= worst)) worst = over;
            FX_SET(&C->held, 0); K.on = 0; if (k == 1) { int r = out(); if (!r) printf("     %s after %s goes on\n", FX_TILE[j].name, FX_TILE[i].name); rings &= r; pairs++; }
        }
    }
    printf("     %d pairs: %.6f over the limit at most\n", pairs, worst);
    check(worst <= 1e-6f, "nothing over full scale or the song, whichever is higher, with every pair and every knob moved");
    check(rings, "and each pair rings out: the song bit for bit");
}
/* a song that is at full scale all the time, as a held bass note is: after the effect it has to be itself again too */
static void full_scale(void)
{
    static const int ONE[3] = { 12, 7, 17 }; int ok = 1;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) { fresh(k ? 1.4f : 1.f); fx_ctl_take(C, ONE[i]); K.on = 1; many(1000); K.on = 0; ok &= out(); }
    check(ok, "one effect alone on a song at full scale, or over it, without a break: after OFF the song bit for bit");
}
static void beat_choice(void)
{
    fresh(.4f);
    fx_ctl_take(C, FXT_N); check(!fx_ctl_def(C) && fx_ctl_choice(C) == -1 && fx_ctl_stays(C) == 0, "ECHO+GATE: BEAT is the player's, the gate stays on STEADY");
    fx_ctl_beat(C, 1); check(fx_ctl_stays(C) == 0, "   whatever is pressed");
    fx_ctl_own(C, 5, 7); fx_ctl_take(C, FXT_N + FX_OWN); int was = fx_ctl_choice(C); fx_ctl_beat(C, 1); fx_ctl_beat(C, 1);
    check(fx_ctl_def(C) == &FX_LIST[FXL_TRANS_GATE] && was == 0 && fx_ctl_choice(C) == 2 && fx_ctl_stays(C) == -1, "CRUSH+GATE: BEAT goes through the gate's patterns, CRUSH has no use for it");
    fx_ctl_own(C, 12, 7); check(fx_ctl_def(C) == &FX_LIST[FXL_SPACE] && fx_ctl_choice(C) == 1 && fx_ctl_stays(C) == 0, "SPACE+GATE: BEAT is SPACE's, the gate stays on STEADY");
    fx_ctl_take(C, 7); check(fx_ctl_choice(C) == 0, "   TRANS GATE alone keeps its own");
    { struct fx_parts g = fx_parts(FXT_N, -1), one = fx_parts(7, -1), f = fx_parts(FXT_N + 2, -1);
      check(fx_part_level(&g, 0, 1.f) == .5f && fx_part_level(&g, 0, .5f) == .25f && fx_part_level(&one, 0, 1.f) == 1.f && fx_part_level(&f, 0, 1.f) == 1.f,
            "LEVEL full right: the gate of a chain goes as far as TRANS at half way, open half the time; alone, and all others, all the way"); }
    for (int i = 0; i < 9; i++) fx_ctl_beat(C, 1);
    fx_ctl_own(C, 17, 7); fx_ctl_take(C, FXT_N + FX_OWN);
    check(fx_ctl_manual(C) == 0 && fx_ctl_stays(C) == 0 && fx_ctl_choice(C) == 2, "PHONE+GATE: BEAT is PHONE's; MANUAL, left on the gate alone, is STEADY where BROWSE is not the gate's");
}
static int stop;
static void *hands(void *a)
{
    unsigned s = 7; (void)a;
    while (!__atomic_load_n(&stop, __ATOMIC_ACQUIRE)) {
        s = s * 1664525u + 1013904223u; unsigned r = s >> 16;
        switch (r % 7) {
        case 0: fx_ctl_take(C, FXT_N + (int)(r / 7 % FX_CHAINS)); break;
        case 1: { int i = (int)(r / 7 % FXT_N), j = (int)(s >> 8 & 0xff) % FXT_N; if (fx_chain_can(i, j)) fx_ctl_own(C, i, j); break; }
        case 2: fx_ctl_beat(C, r & 64 ? 1 : -1); break;
        case 3: fx_ctl_take(C, (int)(r / 7 % (FXT_N + 1)) - 1); break;
        case 4: FX_SET(&C->held, 1); __atomic_fetch_add(&C->echo, 1, __ATOMIC_RELEASE); break;
        case 5: FX_SET(&C->held, 2); break;
        default: (void)fx_ctl_stays(C); (void)fx_ctl_manual(C); (void)fx_ctl_def(C);
        }
        if (r % 5 == 0) usleep(200);
    }
    return NULL;
}
static void together(void)
{
    pthread_t th; struct fx_look k; float s[2 * N], most = 0.f;
    fresh(.9f); pthread_create(&th, NULL, hands, NULL);
    for (int i = 0; i < 30000; i++) {
        for (int j = 0; j < 2 * N; j++) s[j] = .9f * (float)sin((i * N + j / 2) * .03);
        k = K; k.on = i / 300 % 4 != 0; k.type = i / 50 % 9; k.trans = k.type == TRANS; k.level = (float)(i / 40 % 11) / 10.f; k.song = .9f; k.at.beats = i * .003;
        fx_ctl_run(C, &k, SR, s, N);
        for (int j = 0; j < 2 * N; j++) if (!(fabsf(s[j]) <= most)) most = fabsf(s[j]);
    }
    __atomic_store_n(&stop, 1, __ATOMIC_RELEASE); pthread_join(th, NULL);
    printf("     loudest with everything changed under it: %.4f\n", most);
    check(most <= 1.f, "the page puts chains together and takes them while they play: nothing bad comes out");
}
int main(void)
{
    C = calloc(1, sizeof *C); mem = calloc((size_t)FXP_N * FX_MEM, sizeof *mem);
    table(); for (int i = 0; i < FX_CHAINS - 1; i++) off_and_on(i);
    joins(); choices(); changes(); full_scale(); beat_choice(); every_pair(); come_and_go(); together();
    free(C); free(mem);
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", done, bad);
    return bad != 0;
}
