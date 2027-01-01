/* arcade_invaders_test.c -- ExtendRR: RR Arcade, Invaders: how far do people get, does it always end, does anything break?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up people see everything late, aim with an error, turn the wheel no faster than a hand does, and now and then do not
 * see a shot that comes at them. Fixed seeds.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/invaders.h"

extern const struct arc_game arc_invaders;
static int g_bad; static long g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c) && g_bad++ < 12) { printf("  BAD " __VA_ARGS__); printf("\n"); } } while (0)
static const struct person { const char *who; int late; float wrong, hand; int blind; } WHO[] = {      /* ms to react, units of error, units a second, of 256: shots not seen in time */
    { "beginner", 420, 15, 130, 90 }, { "average", 300, 9, 210, 46 }, { "good", 220, 5, 330, 16 },
};
struct hand { int n, think, age[IV_SHOTS]; float aim, part; uint32_t rnd; };
static float r1(uint32_t *s) { return (float)(arc_rand(s) >> 8) / 16777216; }
static float away(float v) { return v < 0 ? -v : v; }
static void person(const struct person *w, struct hand *h, const struct invaders *s, int p, struct arc_input *in)
{
    const struct iv_ship *me = &s->ship[p]; float go = 0; int danger = 0;
    memset(in, 0, sizeof *in); h->n++;
    if (me->lives <= 0 || me->down_ms) return;
    if ((h->think -= 10) <= 0) {                                       /* the next target: low ones first, not under a shield, and where it will be */
        float best = 1e9f; h->think = 250 + (int)(arc_rand(&h->rnd) % 200u); h->aim = 200;
        for (int r = 0; r < s->rows; r++) for (int k = 0; k < IV_COLS; k++) if (s->cell[r][k]) {
            float x = iv_fig_x(s, k), y = iv_fig_y(s, r), cost = away(x - me->x) - 0.8f * y + (s->players == 2 && (x < 200) == p ? 60 : 0);
            if (cost < best) { best = cost; h->aim = x + (float)s->dir * 7 * (214 - y) / 150 + w->wrong * (r1(&h->rnd) + r1(&h->rnd) - 1); }
        }
        if (s->saucer_v != 0 && w->wrong < 6 && s->saucer_x > 40 && s->saucer_x < 360) h->aim = s->saucer_x + s->saucer_v * 0.55f;
    }
    float to = h->aim, least = 1e9f;
    for (int i = 0; i < IV_SHOTS; i++) h->age[i] = s->shot[i].on && s->shot[i].who == 2 ? h->age[i] + 10 : 0;
    for (int d = -48; d <= 48; d += 6) {                               /* where to be: near the aim, and not under what it has had time to see */
        float x = me->x + (float)d, cost = 0.02f * away(x - h->aim);
        if (x < 15 || x > 385) continue;
        for (int i = 0; i < IV_SHOTS; i++) {
            const struct iv_shot *b = &s->shot[i]; float t = (IV_SHIP_Y - b->y) / (b->vy > 1 ? b->vy : 1);
            if (h->age[i] < w->late || t < -0.05f || t > 1 || (arc_hash((uint32_t)(int32_t)(b->x * 64)) & 255) < (uint32_t)w->blind || away(b->x - x) > 13) continue;
            cost += 4 - 3 * t; danger |= away(b->x - me->x) < 12;
        }
        if (cost < least) { least = cost; to = danger || away(x - h->aim) > 6 ? x : h->aim; }
    }
    go = arc_clamp((to - me->want) * 9, -w->hand, w->hand) * 0.01f / 0.5f + h->part; in->jog = (int)go; h->part = go - (float)in->jog;
    if (!danger ? away(h->aim - me->x) < 7 : 0) { if (h->n % 4 == 0) in->down = ARC_PLAY; in->held = ARC_PLAY; }
}
static void music(struct arc_music *m, uint32_t ms, uint32_t bpm) { uint64_t q = (uint64_t)ms * bpm * 256 / 60000; memset(m, 0, sizeof *m); m->bpm_x100 = bpm * 100; m->beat = (uint32_t)(q >> 8); m->beat_q8 = (uint16_t)(q & 255); }
static void sane_(const struct invaders *s, uint32_t seed)
{
    int n = 0; for (int r = 0; r < IV_ROWS; r++) for (int k = 0; k < IV_COLS; k++) { CHECK(!s->cell[r][k] || r < s->rows, "seed %u: a figure in row %d of %d", seed, r, s->rows); n += s->cell[r][k] != 0; }
    CHECK(n == s->alive && s->wave >= 1 && s->rows >= 3 && s->rows <= IV_ROWS, "seed %u: %d there, %d counted, wave %d", seed, n, s->alive, s->wave);
    for (int k = 0; k < IV_COLS; k++) for (int r = 0; r < s->rows; r++) if (s->cell[r][k]) CHECK(iv_fig_x(s, k) > 8 && iv_fig_x(s, k) < 392 && iv_fig_y(s, r) > 40 && iv_fig_y(s, r) < 215, "seed %u: a figure at %f %f", seed, (double)iv_fig_x(s, k), (double)iv_fig_y(s, r));
    for (int i = 0; i < IV_SHOTS; i++) CHECK(!s->shot[i].on || (s->shot[i].x > 0 && s->shot[i].x < 400 && s->shot[i].y > 15 && s->shot[i].y < 240 && s->shot[i].who < 3), "seed %u: a shot at %f %f", seed, (double)s->shot[i].x, (double)s->shot[i].y);
    for (int p = 0; p < 2; p++) CHECK(s->ship[p].lives >= 0 && s->ship[p].lives <= 4 && (p >= s->players || (s->ship[p].x >= 13.9f && s->ship[p].x <= 386.1f)) && s->ship[p].score >= 0 && s->ship[p].hits <= s->ship[p].shots, "seed %u: ship %d at %f, %d left, %d of %d", seed, p, (double)s->ship[p].x, s->ship[p].lives, s->ship[p].hits, s->ship[p].shots);
}
/* a, b: which person, -1 = nobody touches anything, b -2 = one player */
static int play(int a, int b, int level, uint32_t seed, uint32_t bpm, int out[3])
{
    static uint64_t mem[ARC_STATE_MAX / 8]; struct invaders *s = (struct invaders *)mem; struct hand h[2]; struct arc_music m; int over = 0, was = 0; uint32_t n = 0;
    memset(mem, 0, sizeof mem); memset(h, 0, sizeof h); h[0].rnd = seed * 77 + 1; h[1].rnd = seed * 99 + 5;
    arc_invaders.start(s, b == -2 ? 1 : 2, level, seed);
    for (; !over && n < 360000; n++) {
        struct arc_input in[2]; memset(in, 0, sizeof in); music(&m, n * 10, bpm);
        if (a >= 0) person(&WHO[a], &h[0], s, 0, &in[0]);
        if (b >= 0) person(&WHO[b], &h[1], s, 1, &in[1]);
        over = arc_invaders.step(s, in, &m);
        if (n % 5 == 0 || over) sane_(s, seed);
        CHECK(s->ship[0].score + s->ship[1].score >= was, "seed %u: points were taken away", seed); was = s->ship[0].score + s->ship[1].score;
    }
    CHECK(over, "seed %u level %d: no end after an hour", seed, level);
    struct arc_result r; memset(&r, 0, sizeof r); arc_invaders.result(s, &r); out[0] = r.score[0] + r.score[1]; out[1] = s->wave; out[2] = (int)(n / 100);
    CHECK(r.winner == -1 && r.line && r.score[0] >= 0, "seed %u: winner %d", seed, r.winner);
    return s->ship[0].lives > 0 || s->ship[1].lives > 0;               /* they landed */
}
#include "arcade_invaders_duel.h"
int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 100; float far[3][3], pts[3][3], together[3]; static const char *const L[] = { "EASY", "NORMAL", "HARD" };
    printf("%d games each: waves, points, seconds, how often they landed\n", n);
    for (int w = 0; w < 3; w++) for (int l = 0; l < 3; l++) {
        long wa = 0, pt = 0, t = 0, land = 0; for (int i = 0; i < n; i++) { int o[3]; land += play(w, -2, l, (uint32_t)(i * 31 + l * 7 + w + 1), 128, o); wa += o[1]; pt += o[0]; t += o[2]; }
        far[w][l] = (float)wa / (float)n; pts[w][l] = (float)pt / (float)n; printf("  %-9s %-7s %4.1f  %6ld  %4ld  %3ld %%\n", WHO[w].who, L[l], (double)far[w][l], pt / n, t / n, land * 100 / n);
    }
    for (int w = 0; w < 3; w++) { long wa = 0, pt = 0, t = 0, land = 0; for (int i = 0; i < n; i++) { int o[3]; land += play(w, w, 0, (uint32_t)(i * 13 + w), 128, o); wa += o[1]; pt += o[0]; t += o[2]; } together[w] = (float)wa / (float)n; printf("  two %-6.6s NORMAL %4.1f  %6ld  %4ld  %3ld %%\n", WHO[w].who, (double)together[w], pt / n, t / n, land * 100 / n); }
    CHECK(far[0][0] >= 1.8f && far[1][1] >= 2.5f && far[2][2] >= 2.5f, "too hard: %f %f %f", (double)far[0][0], (double)far[1][1], (double)far[2][2]);
    CHECK(far[1][0] < 25 && far[2][1] < 25, "it never ends for good players: %f %f", (double)far[1][0], (double)far[2][1]);
    for (int w = 0; w < 3; w++) CHECK(far[w][0] > far[w][1] && far[w][1] > far[w][2], "%s: the levels blur", WHO[w].who);
    for (int l = 0; l < 3; l++) CHECK(pts[2][l] > pts[0][l] * 1.15f && pts[2][l] > pts[1][l] * 0.93f, "%s: skill does not count", L[l]);
    for (int w = 0; w < 3; w++) CHECK(together[w] > far[w][1], "%s: two get no further than one", WHO[w].who);
    int longest = 0; for (int i = 0; i < 20; i++) { int o[3]; play(-1, i % 2 ? -1 : -2, i % 2 ? 0 : i % 3, (uint32_t)i + 9, 128, o); if (o[2] > longest) longest = o[2]; }
    printf("  nobody there: over after %d s at most\n", longest); CHECK(longest < 200, "nobody plays and it goes on for %d s", longest);
    long slow = 0, fast = 0; for (int i = 0; i < n; i++) { int o[3]; play(1, -2, ARC_NORMAL, (uint32_t)i + 70, 92, o); slow += o[0]; play(1, -2, ARC_NORMAL, (uint32_t)i + 70, 174, o); fast += o[0]; }
    printf("  the same person at 92 BPM %ld points, at 174 BPM %ld\n", slow / n, fast / n); CHECK(slow * 10 < fast * 18 && fast * 10 < slow * 18, "the tempo of the song decides the score: %ld, %ld", slow / n, fast / n);
    printf("%s I1 how far people get (%ld checks)\n", g_bad ? "FAIL" : "PASS", g_checks);

    int bad = g_bad; static struct invaders x, y; struct arc_input in[2]; struct arc_music m; uint32_t k = 9; int games = 0;       /* nonsense from the keys and the music, twice the same */
    static uint64_t room[1200000 / 8]; struct arc_canvas *c = (struct arc_canvas *)room; if (arc_canvas_bytes() > sizeof room) return 2;
    arc_canvas_clear(c); arc_invaders.start(&x, 1, 0, 5); arc_invaders.start(&y, 1, 0, 5);
    for (int i = 0; i < n * 3000; i++) {
        for (int p = 0; p < 2; p++) { in[p].held = (uint8_t)arc_rand(&k); in[p].down = (uint8_t)arc_rand(&k); in[p].up = (uint8_t)arc_rand(&k); in[p].jog = arc_rand(&k) % 9 ? (int)(arc_rand(&k) % 41) - 20 : (int)(arc_rand(&k) % 1441) - 720; }
        music(&m, (uint32_t)i * 10, 60 + (uint32_t)(i / 5000 % 140)); if (i / 20000 % 5 == 4) { m.beat = arc_rand(&k); m.beat_q8 = (uint16_t)(arc_rand(&k) & 255); m.bpm_x100 = arc_rand(&k) % 3 ? arc_rand(&k) : 0; }
        if (x.state == IV_PLAYS && !(arc_rand(&k) % 900)) { for (int r = 0; r < x.rows; r++) for (int q = 0; q < IV_COLS; q++) if (r || q) { x.alive -= x.cell[r][q]; y.alive = x.alive; x.cell[r][q] = y.cell[r][q] = 0; } }       /* on to the later waves */
        int a = arc_invaders.step(&x, in, &m), b = arc_invaders.step(&y, in, &m);
        CHECK(a == b && !memcmp(&x, &y, sizeof x), "the same keys and seed gave another game at step %d", i); sane_(&x, (uint32_t)i);
        if (i % 40 == 0) { struct invaders before = x; arc_canvas_begin(c, 1); iv_draw(&x, c, &m); arc_canvas_end(c); CHECK(!memcmp(&before, &x, sizeof x), "drawing changed the game"); }
        if (a) { struct arc_final f = { .players = x.players, .level = x.level, .ms = arc_rand(&k) % 3000, .best = { (int)(arc_rand(&k) % 900), 5 }, .known = { 1, arc_rand(&k) & 1 } }; arc_invaders.result(&x, &f.r); arc_canvas_begin(c, 1); iv_summary(&x, c, &f); arc_canvas_end(c);
            memset(&x, 0, sizeof x); memset(&y, 0, sizeof y); games++; arc_canvas_clear(c); arc_invaders.start(&x, 1 + games % 2, games % 2 ? 0 : games % 3, (uint32_t)i); arc_invaders.start(&y, 1 + games % 2, games % 2 ? 0 : games % 3, (uint32_t)i); }
    }
    printf("%s I2 nonsense, the same twice, pictures: %d games (%ld checks)\n", g_bad != bad || games < 3 ? "FAIL" : "PASS", games, g_checks);
    duels(n < 300 ? 300 : n); duel_nonsense(n, c);      /* of 1000 duels the better one wins 62 to 74 %; of only 30 it can be 17 by chance, and that said the game is unfair */
    return g_bad != 0 || games < 3;
}
