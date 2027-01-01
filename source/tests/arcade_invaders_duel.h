/* arcade_invaders_duel.h -- ExtendRR: RR Arcade, Invaders, VERSUS: is it fair, does the better one win, does it always end?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Part of arcade_invaders_test.c, whose made-up people play it.
 */
#include "../src/mods/arcade/invaders_duel.h"

struct dhand { int n, think, age[IV_SHOTS]; float aim, part; uint32_t rnd; };
static void duellist(const struct person *w, struct dhand *h, const struct iv_duel *s, int p, struct arc_input *in)
{
    const struct iv_d_side *me = &s->side[p]; float x = IV_D_SHIP(p), least = 1e9f, to; int danger = 0, close = 0;
    memset(in, 0, sizeof *in); h->n++;
    if ((h->think -= 10) <= 0) {                                       /* a figure of theirs, or now and then the other ship */
        float best = 1e9f; h->think = 300 + (int)(arc_rand(&h->rnd) % 300u); h->aim = s->side[!p].y;
        if (arc_rand(&h->rnd) % 3) for (int r = 0; r < IV_D_ROWS; r++) for (int k = 0; k < IV_D_COLS; k++) if (s->of[r][k] != p) { float d = away(iv_d_fig_y(s, r) - me->y) + 20 * r1(&h->rnd); if (d < best) { best = d; h->aim = iv_d_fig_y(s, r); } }
        h->aim = arc_clamp(h->aim + w->wrong * 0.7f * (r1(&h->rnd) + r1(&h->rnd) - 1), IV_D_TOP, IV_D_LOW);
    }
    to = h->aim;
    for (int i = 0; i < IV_SHOTS; i++) h->age[i] = s->shot[i].on && s->shot[i].who != p ? h->age[i] + 10 : 0;
    for (int d = -48; d <= 48; d += 6) {
        float y = me->y + (float)d, cost = 0.02f * away(y - h->aim);
        if (y < IV_D_TOP || y > IV_D_LOW) continue;
        for (int i = 0; i < IV_SHOTS; i++) {
            const struct iv_d_shot *b = &s->shot[i]; float t = (x - b->x) / (b->vx > 1 || b->vx < -1 ? b->vx : 1);
            if (h->age[i] < w->late || t < -0.05f || t > 1 || (arc_hash((uint32_t)(int32_t)(b->y * 64)) & 255) < (uint32_t)w->blind || away(b->y - y) > 13) continue;
            cost += 4 - 3 * t; if (away(b->y - me->y) < 10) { danger = 1; close |= t < 0.22f; }
        }
        if (cost < least) { least = cost; to = danger || away(y - h->aim) > 6 ? y : h->aim; }
    }
    float go = arc_clamp((to - me->want) * 9, -w->hand, w->hand) * 0.01f / 0.3f + h->part; in->jog = (int)go; h->part = go - (float)in->jog;
    if (close && h->n % 7 == 0) in->down |= ARC_CUE;                   /* too late to get away */
    if (away(h->aim - me->y) < 8) { if (h->n % 4 == 0) in->down |= ARC_PLAY; in->held = ARC_PLAY; }
}
static void sane_duel(const struct iv_duel *s, uint32_t seed)
{
    CHECK(s->state <= IV_D_OVER && s->left > 0 && s->left <= 128 && s->drops >= 0 && s->drops <= 5, "seed %u: state %d, drop in %d, %d so far", seed, s->state, s->left, s->drops);
    for (int r = 0; r < IV_D_ROWS; r++) { for (int k = 0; k < IV_D_COLS; k++) CHECK(s->of[r][k] < 2, "seed %u: a figure of nobody", seed); CHECK(iv_d_fig_y(s, r) > 44 && iv_d_fig_y(s, r) < 226, "seed %u: row %d at %f", seed, r, (double)iv_d_fig_y(s, r)); }
    for (int i = 0; i < IV_SHOTS; i++) CHECK(!s->shot[i].on || (s->shot[i].x > 0 && s->shot[i].x < 400 && s->shot[i].y > 40 && s->shot[i].y < 230 && s->shot[i].who < 2), "seed %u: a shot at %f %f", seed, (double)s->shot[i].x, (double)s->shot[i].y);
    for (int p = 0; p < 2; p++) CHECK(s->side[p].lives >= 0 && s->side[p].lives <= 3 && s->side[p].y >= IV_D_TOP && s->side[p].y <= IV_D_LOW && s->side[p].turned <= s->side[p].shots, "seed %u: deck %d: %d lives at %f", seed, p + 1, s->side[p].lives, (double)s->side[p].y);
}
/* a, b: which person, -1 = nobody. Who won; *ms how long it took */
static int duel(int a, int b, uint32_t seed, uint32_t bpm, int drops, int *ms)
{
    static uint64_t mem[ARC_STATE_MAX / 8]; struct iv_duel *s = (struct iv_duel *)mem; struct dhand h[2]; struct arc_music m; int over = 0; uint32_t n = 0;
    memset(mem, 0, sizeof mem); memset(h, 0, sizeof h); h[0].rnd = seed * 77 + 1; h[1].rnd = seed * 99 + 5; arc_invaders.start(s, 2, 1, seed);
    for (; !over && n < 60000; n++) {
        struct arc_input in[2]; memset(in, 0, sizeof in); music(&m, n * 10, bpm); if (drops) { m.drop_known = 1; m.drop_beats = 96 - (int)(m.beat % 96); }
        if (a >= 0) duellist(&WHO[a], &h[0], s, 0, &in[0]);
        if (b >= 0) duellist(&WHO[b], &h[1], s, 1, &in[1]);
        over = arc_invaders.step(s, in, &m); if (n % 5 == 0 || over) sane_duel(s, seed);
    }
    struct arc_result r; memset(&r, 0, sizeof r); arc_invaders.result(s, &r); *ms = (int)n * 10;
    CHECK(over && r.winner >= 0 && r.line && (s->side[0].lives == 0) != (s->side[1].lives == 0), "seed %u: over %d, winner %d", seed, over, r.winner);
    return r.winner;
}
static void duels(int n)
{
    int bad = g_bad; long before = g_checks;
    for (int a = 0; a < 3; a++) for (int b = 0; b <= a; b++) {
        int first = 0; long all = 0; int most = 0;
        for (int i = 0; i < n; i++) { int ms, turned = i & 1, w = turned ? duel(b, a, (uint32_t)i * 7 + 3, 128, i & 2, &ms) : duel(a, b, (uint32_t)i * 7 + 3, 128, i & 2, &ms); first += turned ? w == 1 : w == 0; all += ms; if (ms > most) most = ms; }
        printf("  %-9s wins %3d %% against %-9s %3ld s, most %d s\n", WHO[a].who, first * 100 / n, WHO[b].who, all / n / 1000, most / 1000);
        if (a > b) CHECK(first * 100 >= n * 58, "the better one wins only %d of %d", first, n);
        CHECK(first < n, "the other one has no chance"); CHECK(all / n > 20000 && most < 300000, "a duel takes %ld s, one %d s", all / n / 1000, most / 1000);
    }
    for (int w = 0; w < 3; w++) { int left = 0, ms; for (int i = 0; i < 2 * n; i++) left += duel(w, w, (uint32_t)i * 5 + 11, 92 + (uint32_t)(i % 3) * 41, 0, &ms) == 0; printf("  two like %-9s deck 1 wins %d %%\n", WHO[w].who, left * 50 / n); CHECK(left * 50 > 38 * n && left * 50 < 62 * n, "one side is better: %d of %d", left, 2 * n); }
    int longest = 0; for (int i = 0; i < 20; i++) { int ms; duel(-1, i % 2 ? -1 : 1, (uint32_t)i + 5, 128, 0, &ms); if (ms > longest) longest = ms; }
    printf("  nobody there: over after %d s at most\n", longest / 1000); CHECK(longest < 120000, "nobody plays and it goes on for %d s", longest / 1000);
    printf("%s I3 VERSUS: fair, the better one wins more often, it ends (%ld checks)\n", g_bad != bad ? "FAIL" : "PASS", g_checks - before);
}
static void duel_nonsense(int n, struct arc_canvas *c)
{
    int bad = g_bad, games = 0; static struct iv_duel x, y; struct arc_input in[2]; struct arc_music m; uint32_t k = 77; long before = g_checks;
    arc_canvas_clear(c); arc_invaders.start(&x, 2, 1, 5); arc_invaders.start(&y, 2, 1, 5);
    for (int i = 0; i < n * 1500; i++) {
        for (int p = 0; p < 2; p++) { in[p].held = (uint8_t)arc_rand(&k); in[p].down = (uint8_t)arc_rand(&k); in[p].up = (uint8_t)arc_rand(&k); in[p].jog = arc_rand(&k) % 9 ? (int)(arc_rand(&k) % 41) - 20 : (int)(arc_rand(&k) % 1441) - 720; }
        music(&m, (uint32_t)i * 10, 60 + (uint32_t)(i / 5000 % 140)); m.drop_known = i / 9000 & 1; m.drop_beats = (int32_t)(arc_rand(&k) % 4 ? 40 - (int)(m.beat % 40) : (int)arc_rand(&k));
        if (i / 20000 % 5 == 4) { m.beat = arc_rand(&k); m.beat_q8 = (uint16_t)(arc_rand(&k) & 255); m.bpm_x100 = arc_rand(&k) % 3 ? arc_rand(&k) : 0; }
        int a = arc_invaders.step(&x, in, &m), b = arc_invaders.step(&y, in, &m); CHECK(a == b && !memcmp(&x, &y, sizeof x), "the same keys and seed gave another duel at step %d", i); sane_duel(&x, (uint32_t)i);
        if (i % 40 == 0) { struct iv_duel was = x; arc_canvas_begin(c, 1); arc_invaders.draw(&x, c, &m); arc_canvas_end(c); CHECK(!memcmp(&was, &x, sizeof x), "drawing changed the duel"); }
        if (a) { struct arc_final f = { .players = 2, .level = 1, .ms = arc_rand(&k) % 3000 }; arc_invaders.result(&x, &f.r); arc_canvas_begin(c, 1); arc_invaders.summary(&x, c, &f); arc_canvas_end(c); memset(&x, 0, sizeof x); memset(&y, 0, sizeof y); games++; arc_invaders.start(&x, 2, 1, (uint32_t)i); arc_invaders.start(&y, 2, 1, (uint32_t)i); }
    }
    printf("%s I4 VERSUS: nonsense, the same twice, pictures: %d duels (%ld checks)\n", g_bad != bad || games < 3 ? "FAIL" : "PASS", games, g_checks - before);
}
