/* arcade_keys_test.c -- ExtendRR: RR Arcade, are the keys and the wheel borrowed cleanly?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A made-up panel (two wheels with their 16 bit counts, all keys) sends events as the player's own code does; a
 * made-up player follows them: what it holds down, and where the wheel has moved the music. Fixed seeds.
 * With -DREAL_JOG the player's count function comes from outside (jog_update), else it is described below.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_keys.h"
#include "../src/platform/input.h"

/* ---- the player's side of the wheel: JogPulse 0xa2a2c (last, sum, first event) ---- */
struct pulse { int32_t last, sum; uint8_t first, on; uint16_t pad; void *to; };
#ifdef REAL_JOG
void jog_update(struct pulse *p, int32_t count);
#else
static void jog_update(struct pulse *p, int32_t count)
{
    if (p->first) { p->last = count; p->first = 0; return; }
    int32_t d = count - p->last;
    if (abs(d) > 0xff7f) d = d > 0 ? d - 65534 : d + 65536;       /* its own: going back over 0 is two steps off */
    p->last = count; p->sum += d;
}
#endif
struct player { struct pulse jog[2], raw[2]; int down[2][8], speed[2], pc_last[2], pc_seen[2]; long pc[2]; };

static unsigned g_seed; static int g_bad; static long g_checks;
static unsigned rnd(unsigned n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }
#define CHECK(c, ...) do { g_checks++; if (!(c)) { if (g_bad++ < 12) { printf("  BAD " __VA_ARGS__); printf("\n"); } } } while (0)

struct wheel { uint16_t count; int speed; };
struct world { struct arc_keys k; struct player p; struct wheel w[2]; int on, down[2][8], ours[2][8]; long game_jog[2], kept, passed; };

static void player_gets(struct world *w, unsigned id, unsigned ch, const uint8_t *key, int32_t raw)
{
    struct player *p = &w->p; unsigned d = ch - 1;
    if (id == RRP_KEY_JOG) {
        int32_t c; float s; memcpy(&c, key + 20, 4); memcpy(&s, key + 16, 4);
        CHECK(c >= 0 && c <= 65535, "count %d is not 16 bit", c);
        jog_update(&p->jog[d], c); jog_update(&p->raw[d], raw); p->speed[d] = s != 0;
        if (p->pc_seen[d]) p->pc[d] += (int16_t)(uint16_t)(c - p->pc_last[d]);   /* PC control mode: its own last count */
        p->pc_seen[d] = 1; p->pc_last[d] = c;
    }
}
/* one event through the hook, with everything that must hold after any event */
static int send(struct world *w, unsigned id, unsigned ch, unsigned op, int32_t step, float speed, int32_t val)
{
    uint8_t key[40], was[40]; struct arc_took t; unsigned d = ch - 1;
    for (int i = 0; i < 40; i++) key[i] = (uint8_t)(i * 7 + 1);
    uint16_t id16 = (uint16_t)id; memcpy(key + 8, &id16, 2); key[10] = (uint8_t)ch; key[11] = (uint8_t)(op | 0x40);
    memcpy(key + 12, &step, 4); memcpy(key + 16, &speed, 4); memcpy(key + 20, &val, 4); memcpy(was, key, 40);
    int32_t before = ch >= 1 && ch <= 2 ? w->p.jog[d].sum : 0; int first = ch >= 1 && ch <= 2 && w->p.jog[d].first;
    int kept = arc_keys_event(&w->k, w->on, id, ch, op, key, &t);
    if (id != RRP_KEY_JOG) CHECK(!memcmp(key, was, 40), "key %04x changed", id);
    else { CHECK(!memcmp(key, was, 20) && !memcmp(key + 24, was + 24, 16), "a turn's event changed outside its count"); if (kept) CHECK(!memcmp(key, was, 40), "a kept turn changed"); }
    if (kept) {
        w->kept++;
        CHECK(id == 0x4101 || id == 0x4102 || (id >= 0x4117 && id <= 0x411a) || id == RRP_KEY_JOG || id == RRP_KEY_JOGTOUCH, "kept key %04x, which is not ours", id);
        if (id == RRP_KEY_JOG) { CHECK(t.jog == step, "the game got %d steps of %d", t.jog, step); w->game_jog[d] += t.jog; }
    } else { w->passed++; player_gets(w, id, ch, key, val); }
    if (id == RRP_KEY_JOG && !first) {            /* the music moves by exactly this step, or not at all */
        int32_t moved = w->p.jog[d].sum - before, c; memcpy(&c, key + 20, 4);
        int32_t want = step + (step < 0 && c > (int32_t)(uint16_t)(c - step) ? 2 : 0);
        if (kept) CHECK(moved == 0, "a kept turn moved the music by %d", moved);
        else CHECK(moved == want || (moved == 0 && speed == 0), "a turn of %d moved the music by %d", step, moved);
    }
    return kept;
}
static void turn(struct world *w, int d, int step, int speed)
{
    w->w[d].count = (uint16_t)(w->w[d].count + step); w->w[d].speed = speed;
    send(w, RRP_KEY_JOG, (unsigned)d + 1, RRP_OP_TURN, step, speed ? (step < 0 ? -1.5f : 1.5f) : 0.f, w->w[d].count);
}
static void spin(struct world *w, int d, long steps)              /* in small steps, as the panel sends them, then at rest */
{
    while (steps) { int s = steps > 90 ? 90 : steps < -90 ? -90 : (int)steps; turn(w, d, s, 1); steps -= s; }
    turn(w, d, 0, 0);
}
static const unsigned IDS[8] = { 0x4101, 0x4102, 0x4117, 0x4118, 0x4119, 0x411a, RRP_KEY_JOGTOUCH, RRP_KEY_SHIFT };
static void press(struct world *w, int d, int b, int down)
{
    int kept = send(w, IDS[b], (unsigned)d + 1, down ? RRP_OP_DOWN : rnd(9) ? RRP_OP_UP : RRP_OP_CANCEL, 0, 0, 0);
    if (down) { w->ours[d][b] = kept; CHECK(kept == (w->on && b != 7), "deck %d key %d went to the wrong side", d, b); }
    else CHECK(kept == w->ours[d][b], "deck %d key %d: pressed for one side, let go for the other", d, b);
    if (!kept) w->p.down[d][b] = down;
    w->down[d][b] = down;
}
static void start(struct world *w, unsigned c0, unsigned c1)
{
    memset(w, 0, sizeof *w); w->w[0].count = (uint16_t)c0; w->w[1].count = (uint16_t)c1;
    for (int d = 0; d < 2; d++) { w->p.jog[d].first = w->p.raw[d].first = 1; w->p.jog[d].on = w->p.raw[d].on = 1; }
}

/* ---- the cases one by one, each with the music's place before and after ---- */
static void cases(void)
{
    static const unsigned from[] = { 0, 100, 32768, 65500 }; static const long far[] = { 40, 5000, 60000, 65536, 200000, -40, -5000, -60000, -65536, -200000 };
    int jumps = 0;
    for (unsigned a = 0; a < 4; a++) for (unsigned f = 0; f < 10; f++) {
        struct world w; start(&w, from[a], from[a]); long n = far[f];
        spin(&w, 0, 300); int32_t at = w.p.jog[0].sum;
#define SAME(what) CHECK(w.p.jog[0].sum == at, what ": the music moved by %d (count from %u, %ld steps in the game)", w.p.jog[0].sum - at, from[a], n)
        w.on = 1; spin(&w, 0, n); SAME("during a game"); CHECK(w.game_jog[0] == n, "the game got %ld of %ld steps", w.game_jog[0], n);
        w.on = 0; turn(&w, 0, 0, 0); SAME("left at rest");
        jumps += w.p.raw[0].sum != at;                            /* the same with the count untouched: would jump */
        spin(&w, 0, 10); CHECK(w.p.jog[0].sum == at + 10, "10 steps after a game moved the music by %d", w.p.jog[0].sum - at);
        at = w.p.jog[0].sum;                                      /* left while it still turns */
        w.on = 1; spin(&w, 0, n); turn(&w, 0, 50, 1); w.on = 0;
        for (int i = 0; i < 30; i++) { turn(&w, 0, 40, 1); SAME("left turning"); }
        CHECK(!arc_keys_idle(&w.k), "turning, but said to be idle"); turn(&w, 0, 3, 0); SAME("left turning, then at rest"); CHECK(arc_keys_idle(&w.k), "at rest, but not idle");
        CHECK(!w.p.speed[0], "the player still has a speed");
        w.on = 1; press(&w, 0, 6, 1); spin(&w, 0, n); w.on = 0;   /* left while a hand is on it */
        for (int i = 0; i < 30; i++) { turn(&w, 0, i & 1 ? 25 : -20, 1); SAME("left touched"); }
        turn(&w, 0, 0, 0); SAME("left touched, held still"); turn(&w, 0, 7, 1); SAME("left touched, moved again"); turn(&w, 0, 0, 0);
        press(&w, 0, 6, 0); SAME("let go"); CHECK(!w.p.down[0][6], "the player thinks it is touched");
        press(&w, 0, 6, 1); turn(&w, 0, 12, 1); CHECK(w.p.jog[0].sum == at + 12, "the first touch after the game does nothing"); turn(&w, 0, 0, 0); press(&w, 0, 6, 0);
        at = w.p.jog[0].sum;
        w.on = 1; spin(&w, 0, n); turn(&w, 0, 60, 1); w.on = 0;   /* still running, caught by hand: meant for the song */
        press(&w, 0, 6, 1); CHECK(w.p.down[0][6], "the catching hand did not reach the player"); turn(&w, 0, 5, 1);
        CHECK(w.p.jog[0].sum == at + 5, "caught: the music moved by %d", w.p.jog[0].sum - at); turn(&w, 0, 0, 0); press(&w, 0, 6, 0);
        at = w.p.jog[0].sum;
        turn(&w, 0, 30, 1); at += 30; w.on = 1;                   /* a game opens while the DJ still turns it: stays the DJ's until it rests */
        turn(&w, 0, 30, 1); at += 30; SAME("opened while turning"); turn(&w, 0, 0, 0); SAME("opened while turning, at rest");
        CHECK(!w.p.speed[0], "a game took the wheel with the player's speed on");
        spin(&w, 0, n); SAME("opened while turning, then played"); w.on = 0; turn(&w, 0, 0, 0);
        press(&w, 0, 6, 1); w.on = 1; turn(&w, 0, 9, 1); at += 9; SAME("opened while touched"); turn(&w, 0, 0, 0); turn(&w, 0, 4, 1); at += 4; turn(&w, 0, 0, 0); press(&w, 0, 6, 0);
        CHECK(!w.p.down[0][6], "touched before the game, let go in it: the player never heard"); spin(&w, 0, n); SAME("touched before, then played");
        for (int g = 0; g < 5; g++) { w.on = !w.on; spin(&w, 0, w.on ? n : 0); SAME("game after game"); }
        w.on = 0; turn(&w, 0, 0, 0);                              /* never again a game (All mods off): still no gap, for long */
        for (int i = 0; i < 40; i++) { spin(&w, 0, 5000); at += 5000; SAME("all mods off afterwards"); }
        CHECK(w.p.pc[0] == w.p.jog[0].sum, "PC control mode counts %ld, the deck %d", w.p.pc[0], w.p.jog[0].sum);
        CHECK(w.p.jog[1].sum == 0 && w.k.deck[1].taken == 0, "the other deck moved");
    }
    CHECK(jumps == 32, "without the correction %d of 40 would jump, not 32 (65536 steps come back to the same count)", jumps);
    printf("  40 starts and lengths; with the count left alone %d of them would make the music jump\n", jumps);
}

/* ---- anything in any order ---- */
static void fuzz(unsigned seed, int n)
{
    struct world w; g_seed = seed; start(&w, rnd(65536), rnd(65536)); int bad = g_bad;
    static const unsigned OTHER[] = { 0x4104, 0x4109, 0x4112, 0x4115, 0x4206, 0x4207, 0x4310, 0x0202, 0x0205, 0x8002, 0x4408, 0x7777 };
    for (int i = 0; i < n && g_bad == bad; i++) {
        int d = (int)rnd(2);
        switch (rnd(8)) {
        case 0: if (!rnd(12)) w.on = !w.on; break;
        case 1: case 2: { int b = (int)rnd(8); press(&w, d, b, !w.down[d][b]); break; }
        case 3: { unsigned o = OTHER[rnd(12)]; CHECK(!send(&w, o, rnd(4), rnd(6), (int)rnd(9), 0, (int)rnd(1024)), "key %04x did not reach the player", o); break; }
        case 4: { int b = (int)rnd(8); if (w.down[d][b] && !w.ours[d][b]) CHECK(!send(&w, IDS[b], (unsigned)d + 1, RRP_OP_HOLD, 0, 0, 0), "a hold of the player's own press was kept"); break; }
        default: turn(&w, d, (int)rnd(120) - 60, rnd(6) != 0);
        }
    }
    for (int d = 0; d < 2; d++) { for (int b = 0; b < 8; b++) if (w.down[d][b]) press(&w, d, b, 0); }
    w.on = 0; for (int d = 0; d < 2; d++) { turn(&w, d, 0, 0); turn(&w, d, 0, 0); }
    for (int d = 0; d < 2; d++) {
        for (int b = 0; b < 8; b++) CHECK(!w.p.down[d][b], "deck %d key %d is stuck at the player", d, b);
        int32_t at = w.p.jog[d].sum; spin(&w, d, 77); CHECK(w.p.jog[d].sum == at + 77 && !w.p.speed[d], "deck %d: the wheel does not work after it", d);
    }
    CHECK(arc_keys_idle(&w.k), "something is still ours");
    if (g_bad != bad) printf("  seed %u\n", seed);
}

int main(int argc, char **argv)
{
    int seeds = argc > 1 ? atoi(argv[1]) : 400; long n;
    cases(); printf("%s A1 the wheel's count across a game (%ld checks)\n", g_bad ? "FAIL" : "PASS", g_checks);
    n = g_checks; int bad = g_bad;
    for (int s = 1; s <= seeds; s++) fuzz((unsigned)s * 7919u, 5000);
    printf("%s A2 any keys in any order, %d seeds of 5000 (%ld checks)\n", g_bad != bad ? "FAIL" : "PASS", seeds, g_checks - n);
    return g_bad != 0;
}
