/* arcade_pong_test.c -- ExtendRR: RR Arcade, Pong: is it fair, can it be won and lost, does it always end?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up people turn the wheel as people do: they see the ball late, guess where it goes, the further away the worse, and
 * a hand has a top speed. Fixed seeds.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/pong.h"

extern const struct arc_game arc_pong;
static int g_bad;
#define CHECK(c, ...) do { if (!(c) && g_bad++ < 12) { printf("  BAD " __VA_ARGS__); printf("\n"); } } while (0)
static const struct person { const char *who; int late, look; float wrong, hand, slip; } WHO[] = {      /* ms to react, ms between corrections, units of error from far, units a second, misread balls */
    { "beginner", 340, 360, 54, 190, 0.120f }, { "average", 250, 240, 40, 280, 0.065f }, { "good", 190, 150, 24, 400, 0.035f },
};
struct hand { struct { float x, y, vx, vy; uint8_t on; } seen[64]; int n, look, read; float aim, part, slip; uint32_t rnd; };
static float r1(uint32_t *s) { return (float)(arc_rand(s) >> 8) / 16777216; }
static void person(const struct person *w, struct hand *h, const struct pong *s, int p, struct arc_input *in)
{
    int now = h->n++ & 63, then = (h->n - 1 - w->late / 10) & 63; const struct po_ball *b = &s->ball[0];
    h->seen[now].x = b->x; h->seen[now].y = b->y; h->seen[now].vx = b->vx; h->seen[now].vy = b->vy; h->seen[now].on = b->on && !s->serve_ms;
    memset(in, 0, sizeof *in);
    if (s->serve_ms > 0) { if (s->server == p && s->serve_ms < 4400 && !(h->n & 7)) in->down = ARC_PLAY; h->aim = 120; }
    else if ((h->look -= 10) <= 0 && h->n > 40) {
        h->look = w->look; float f = p ? 400 - PO_BAT_X - h->seen[then].x : h->seen[then].x - PO_BAT_X; f = arc_clamp(f / 360, 0, 1);
        if (h->seen[then].on && (h->seen[then].vx > 0) == p) {
            float t = ((p ? 382 : 18) - h->seen[then].x) / h->seen[then].vx, y = h->seen[then].y + h->seen[then].vy * t;
            for (int i = 0; i < 20 && (y < 5 || y > 235); i++) y = y < 5 ? 10 - y : 470 - y;
            if (h->read != s->rally + 1) { h->read = s->rally + 1; h->slip = r1(&h->rnd) < w->slip ? (r1(&h->rnd) < 0.5f ? -1.0f : 1.0f) * (34 + 30 * r1(&h->rnd)) : 0; }
            h->aim = y + w->wrong * (0.3f + 0.7f * f) * (r1(&h->rnd) + r1(&h->rnd) - 1) + h->slip;
        }
    }
    float go = arc_clamp((h->aim - s->side[p].y) * 8, -w->hand, w->hand) * 0.01f / 0.55f + h->part; in->jog = (int)go; h->part = go - (float)in->jog;
}
/* who: -1 = the computer */
static int play(int a, int b, int level, uint32_t seed, int option, int out[2], int *ms, int *rally)
{
    static uint64_t mem[ARC_STATE_MAX / 8]; struct pong *s = (struct pong *)mem; struct hand h[2]; struct arc_music m; int over = 0; long n = 0;
    memset(mem, 0, sizeof mem); memset(h, 0, sizeof h); h[0].rnd = seed * 77 + 1; h[1].rnd = seed * 99 + 5; memset(&m, 0, sizeof m);
    arc_pong.start(s, b < 0 ? 1 : 2, level | (option ? ARC_OPTION : 0), seed);
    for (; !over && n < 180000; n++) {
        struct arc_input in[2]; memset(in, 0, sizeof in);
        person(&WHO[a], &h[0], s, 0, &in[0]); if (b >= 0) person(&WHO[b], &h[1], s, 1, &in[1]);
        if (option && !(arc_rand(&h[0].rnd) % 300)) in[arc_rand(&h[0].rnd) % 2].down |= (uint8_t)(ARC_CUE << arc_rand(&h[0].rnd) % 5);
        over = arc_pong.step(s, in, &m);
        for (int p = 0; p < 2; p++) CHECK(s->side[p].y >= 19.9f && s->side[p].y <= 220.1f && s->side[p].score <= PO_GOAL + 1, "seed %u: bat at %f, score %d", seed, (double)s->side[p].y, s->side[p].score);
        for (int i = 0; i < 2; i++) CHECK(!s->ball[i].on || (s->ball[i].y >= 4 && s->ball[i].y <= 236 && s->ball[i].x > -30 && s->ball[i].x < 430), "seed %u: ball at %f %f", seed, (double)s->ball[i].x, (double)s->ball[i].y);
    }
    CHECK(over, "seed %u level %d: no end after half an hour", seed, level);
    struct arc_result r; arc_pong.result(s, &r); out[0] = r.score[0]; out[1] = r.score[1]; *ms = (int)(n * 10); *rally = s->best_rally;
    CHECK(r.winner == (r.score[0] > r.score[1] ? 0 : 1) && r.line, "seed %u: %d : %d, winner %d", seed, r.score[0], r.score[1], r.winner);
    return r.winner;
}
int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 200, win[3][3]; static const char *const L[] = { "EASY", "NORMAL", "HARD" };
    printf("one player, games won of %d, mean score, minutes, longest rally:\n", n);
    for (int w = 0; w < 3; w++) for (int l = 0; l < 3; l++) {
        int won = 0, a = 0, b = 0, best = 0; double t = 0;
        for (int i = 0; i < n; i++) { int o[2], ms, ra; won += !play(w, -1, l, (uint32_t)(i * 31 + l * 7 + w + 1), 0, o, &ms, &ra); a += o[0]; b += o[1]; t += ms; if (ra > best) best = ra; }
        win[w][l] = won * 100 / n; printf("  %-9s %-7s %3d %%   %4.1f : %4.1f   %.1f min   %d\n", WHO[w].who, L[l], win[w][l], (double)a / n, (double)b / n, t / n / 60000, best);
    }
    CHECK(win[0][0] >= 70 && win[0][0] <= 90, "a beginner wins only %d %% against EASY", win[0][0]);
    CHECK(win[1][1] >= 35 && win[1][1] <= 65, "NORMAL is not even for an average player: %d %%", win[1][1]);
    CHECK(win[2][2] >= 25 && win[2][2] <= 60, "HARD: a good player wins %d %%", win[2][2]);
    CHECK(win[0][2] <= 10, "HARD is no match for a beginner: %d %%", win[0][2]);
    for (int w = 0; w < 3; w++) CHECK(win[w][0] >= win[w][1] + 8 || win[w][0] >= 97 || win[w][1] <= 3, "%s: EASY and NORMAL blur", WHO[w].who);
    for (int w = 0; w < 3; w++) CHECK(win[w][1] >= win[w][2] + 8 || win[w][1] <= 8, "%s: NORMAL and HARD blur", WHO[w].who);
    printf("%s P1 the levels\n", g_bad ? "FAIL" : "PASS");
    int bad = g_bad, first = 0; double t = 0;
    for (int i = 0; i < n * 2; i++) { int o[2], ms, ra; first += !play(1, 1, ARC_NORMAL, (uint32_t)(i * 13 + 5), 0, o, &ms, &ra); t += ms; }
    printf("  two players of the same skill: deck 1 wins %d %%, %.1f min\n", first * 100 / (n * 2), t / (n * 2) / 60000);
    CHECK(first * 100 / (n * 2) >= 42 && first * 100 / (n * 2) <= 58, "deck 1 wins %d %% of even games", first * 100 / (n * 2));
    for (int i = 0; i < n; i++) { int o[2], ms, ra; play(i % 3, i % 2 ? 1 : -1, i % 3, (uint32_t)(i * 17 + 3), 1, o, &ms, &ra); }
    static struct pong x, y; struct arc_input in[2]; struct arc_music m; uint32_t k = 9; memset(&m, 0, sizeof m);      /* nonsense from the keys, twice the same */
    arc_pong.start(&x, 1, ARC_HARD | ARC_OPTION, 5); arc_pong.start(&y, 1, ARC_HARD | ARC_OPTION, 5);
    for (int i = 0; i < 200000; i++) {
        for (int p = 0; p < 2; p++) { in[p].held = (uint8_t)arc_rand(&k); in[p].down = (uint8_t)arc_rand(&k); in[p].up = (uint8_t)arc_rand(&k); in[p].jog = arc_rand(&k) % 9 ? (int)(arc_rand(&k) % 41) - 20 : (int32_t)arc_rand(&k); }
        int a = arc_pong.step(&x, in, &m), b = arc_pong.step(&y, in, &m);
        CHECK(a == b && x.side[1].y == y.side[1].y && x.ball[0].x == y.ball[0].x, "the same keys and seed gave another game at step %d", i);
        CHECK(x.side[0].y >= 0 && x.side[0].y <= 240, "bat at %f", (double)x.side[0].y);
        if (a) { memset(&x, 0, sizeof x); memset(&y, 0, sizeof y); arc_pong.start(&x, 1 + i % 2, i % 3 | ARC_OPTION, (uint32_t)i); arc_pong.start(&y, 1 + i % 2, i % 3 | ARC_OPTION, (uint32_t)i); }
    }
    printf("%s P2 two players, extras, nonsense, the same twice\n", g_bad != bad ? "FAIL" : "PASS");
    return g_bad != 0;
}
