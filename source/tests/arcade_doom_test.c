/* arcade_doom_test.c -- ExtendRR: DoomRR's page in the real shell, with a made-up Doom behind it. tests/arcade_test.sh runs it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_gfx.h"
#include "../src/mods/arcade/arc_shell.h"
#include "../src/mods/arcade/doom.h"
#include "../src/mods/arcade/doom_watch.h"

static int fails;
#define CHECK(x, ...) do { int ok_ = !!(x); if (!ok_) fails++; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); puts(""); } while (0)
static uint8_t film[DOOM_W * DOOM_H]; static uint16_t pal[256]; static struct doom_look says; static int skill, starts, steps, jogs; static uint32_t held; static unsigned downs[DOOM_KEYS];
static void t_start(int k) { skill = k; starts++; }
static void t_step(uint32_t h, const uint8_t d[DOOM_KEYS], int j) { steps++; held = h; jogs += j; for (int i = 0; i < DOOM_KEYS; i++) downs[i] += d[i]; }
static void t_look(struct doom_look *o) { *o = says; }
static const char *t_no; static const char *t_missing(void) { return t_no; }
static const struct doom_table T = { t_start, t_step, t_look, t_missing };
static struct arc_shell sh; static struct arc_scores scores; static struct arc_deck d[2];
static const struct arc_game *const G[] = { &arc_doom };
static uint16_t far[ARC_PX_W * ARC_PX_H + 64];

static int one(uint8_t bit, int player, int key)      /* one key alone, held for two steps: exactly that one is Doom's, and it went down once */
{
    static uint8_t g[4096]; struct arc_input in[2] = { { 0 }, { 0 } }; struct arc_music m = { 0 };
    memset(downs, 0, sizeof downs); in[player].held = in[player].down = bit; arc_doom.step(g, in, &m); in[player].down = 0; arc_doom.step(g, in, &m);
    int ok = held == 1u << key; for (int i = 0; i < DOOM_KEYS; i++) ok &= downs[i] == (unsigned)(i == key);
    return ok;
}
static void picture(const char *dir, const char *name, struct arc_canvas *c)
{
    char p[300]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) return;
    const uint16_t *q = arc_canvas_px(c); fprintf(f, "P6\n800 480\n255\n");
    for (int i = 0; i < 800 * 480; i++) { fputc((q[i] >> 11) * 255 / 31, f); fputc((q[i] >> 5 & 63) * 255 / 63, f); fputc((q[i] & 31) * 255 / 31, f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    struct arc_canvas *a = calloc(1, arc_canvas_bytes()), *b = calloc(1, arc_canvas_bytes()); static uint8_t g[4096]; struct arc_input in[2] = { { 0 }, { 0 } }; struct arc_music m = { 0 };
    CHECK(arc_doom.state_bytes <= sizeof g, "DM1 it keeps %u bytes", (unsigned)arc_doom.state_bytes);
    int n = 0; arc_doom.start(g, 1, 1, 1); while (arc_doom.step(g, in, &m) != ARC_OVER && n < 1000) n++;
    arc_canvas_begin(a, 1); arc_doom.draw(g, a, &m); arc_canvas_end(a); CHECK(n > 100 && n < 1000, "DM2 without a player behind it: it says so and ends by itself");
    arc_doom_table = &T;
    for (int l = 0; l < 3; l++) { arc_doom.start(g, 1, l, 1); if (skill != 2 + l) fails++; } CHECK(starts == 3 && skill == 4, "DM3 the three levels are Doom's 2, 3 and 4");
    static const struct { uint8_t bit; int key; } K[] = { { ARC_PAD1, DOOM_LEFT }, { ARC_PAD2, DOOM_AHEAD }, { ARC_PAD3, DOOM_BACK }, { ARC_PAD4, DOOM_RIGHT }, { ARC_PLAY, DOOM_FIRE }, { ARC_CUE, DOOM_USE } };
    n = 0; for (int p = 0; p < 2; p++) for (int i = 0; i < 6; i++) n += one(K[i].bit, p, K[i].key);
    CHECK(n == 12, "DM4 each key of each deck is the right one, and only that: %d of 12", n);
    jogs = 0; in[0].jog = 7; in[1].jog = -3; arc_doom.step(g, in, &m); in[0].jog = in[1].jog = 0;
    memset(downs, 0, sizeof downs); in[0].panel = ARC_PUSH; arc_doom.step(g, in, &m); in[0].panel = 0; arc_doom.step(g, in, &m); n = 0; for (int i = 0; i < DOOM_KEYS; i++) n += (int)downs[i];
    CHECK(downs[DOOM_MAP] == 1 && n == 1 && !held, "DM5b PUSH opens the map, once, and presses nothing else");
    memset(downs, 0, sizeof downs); in[0].knob = 1; arc_doom.step(g, in, &m); in[0].knob = -1; arc_doom.step(g, in, &m); in[0].knob = 0;
    CHECK(downs[DOOM_NEXT] == 1 && downs[DOOM_PREV] == 1 && jogs == 4, "DM5 the knob changes the weapon, both wheels turn");

    /* the graphics chip's way and the processor's: the same picture */
    for (int i = 0; i < 256; i++) pal[i] = (uint16_t)(i * 40503u >> 3);
    arc_shell_open(&sh, G, 1, 1, &scores); sh.state = SH_PLAY; sh.game_on = 1; says = (struct doom_look){ .is = DOOM_IS_ON, .px = film, .pal = pal };
    int same = 0, went = 0, beside = 0;
    for (int r = 0; r < 20; r++) {
        for (int i = 0; i < DOOM_W * DOOM_H; i++) film[i] = (uint8_t)(((unsigned)(i * 7 + r * 13) >> (r & 3)) % 37);
        memset(far, 0x5a, sizeof far); sh.ms += 1000; struct arc_shell keep = sh;
        arc_canvas_far(a, NULL); arc_shell_draw(&sh, a, d); int one_went = arc_canvas_went(a); sh = keep;
        arc_canvas_far(b, far); arc_shell_draw(&sh, b, d); went += !one_went && arc_canvas_went(b);
        same += !memcmp(arc_canvas_px(a), arc_canvas_went(b) ? far : arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2); for (int i = 0; i < 64; i++) beside += far[ARC_PX_W * ARC_PX_H + i] != 0x5a5a;
    }
    CHECK(same == 20 && went == 20 && !beside, "DM6 through the graphics chip's memory: %d of 20 went there, %d the same dot for dot, %d dots beside it", went, same, beside);

    static const char *const WHAT[] = { "a warning of a deck", "the song that ends", "the pause" }; int ok = 0;
    for (int w = 0; w < 3; w++) {
        d[0].alarm = w == 0 ? "NOT LOADED" : NULL; sh.ends_soon = w == 1; sh.state = w == 2 ? SH_PAUSE : SH_PLAY; memset(far, 0x5a, sizeof far); sh.ms += 2000; struct arc_shell keep = sh;
        arc_canvas_far(a, NULL); arc_shell_draw(&sh, a, d); sh = keep; arc_canvas_far(b, far); arc_shell_draw(&sh, b, d);
        int clean = !arc_canvas_went(b) && !memcmp(arc_canvas_px(a), arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2) && far[0] == 0x5a5a; ok += clean; if (!clean) printf("  not with %s\n", WHAT[w]);
    }
    d[0].alarm = NULL; sh.ends_soon = 0; sh.state = SH_PLAY; CHECK(ok == 3, "DM7 a warning, the end of a song and the pause lie over it: then it goes the usual way");

    int dark = 0, equal = 0; pal[0] = 0; pal[1] = 0xffff; struct arc_shell s2 = sh;      /* Doom flashes ten times a second: the limiter's work is the same on both ways */
    for (int r = 0; r < 40; r++) {
        memset(film, r & 1, sizeof film); sh.ms += 50; s2.ms += 50;
        arc_canvas_far(a, NULL); arc_shell_draw(&sh, a, d); arc_canvas_far(b, far); arc_shell_draw(&s2, b, d); dark += s2.dimmed;
        equal += sh.dimmed == s2.dimmed && !(s2.dimmed && arc_canvas_went(b)) && !memcmp(arc_canvas_px(a), arc_canvas_went(b) ? far : arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2);
    }
    CHECK(dark > 5 && equal == 40, "DM8 too many flashes: %d of 40 pictures were made darker, %d of 40 alike on both ways", dark, equal);
    says.px = NULL; says.is = DOOM_IS_LOADING; for (int i = -5; i <= 100; i += 15) { says.percent = i < 0 ? 0 : i; arc_shell_draw(&sh, a, d); }
    says.is = DOOM_IS_GONE; says.why = NULL; arc_shell_draw(&sh, a, d); says.why = "a very long reason that goes on and on and on, over and over, until nobody would read it any more"; arc_shell_draw(&sh, a, d);
    n = 0; while (arc_doom.step(g, in, &m) != ARC_OVER && n < 1000) n++;
    CHECK(n > 100 && n < 1000, "DM9 it loads, it ends, with a reason or without");
    struct arc_final fin = { 0 }; arc_doom.result(g, &fin.r); arc_canvas_begin(a, 1); arc_doom.summary(g, a, &fin); arc_canvas_end(a); CHECK(fin.r.winner == -1 && fin.r.line && !fin.r.score[0] && !fin.r.score[1], "DM10 the end: no winner and no points to keep");
    for (int i = 0; i < 40; i++) { arc_canvas_begin(a, 1); arc_doom.cover(a, 200, 120, 0.3f + (float)i / 20, (float)i / 7); arc_canvas_end(a); }
    says = (struct doom_look){ .is = DOOM_IS_ON, .px = film, .pal = pal }; arc_canvas_begin(a, 1); arc_doom.draw(g, a, &m); arc_canvas_end(a); says.waits = 1; arc_canvas_begin(b, 1); arc_doom.draw(g, b, &m); arc_canvas_end(b);
    CHECK(memcmp(arc_canvas_px(a), arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2), "DM11 while it waits for the music, the page says so");

    /* too little memory: the start page says so before it asks anything, and PLAY does not start it until there is enough */
    arc_shell_open(&sh, G, 1, 1, &scores); sh.state = SH_START; sh.ask = ASK_LEVEL; starts = 0; arc_shell_step(&sh, in, d, 0); sh.ms += 2000; struct arc_shell calm = sh; arc_canvas_far(a, NULL); arc_shell_draw(&sh, a, d);
    t_no = "Not enough memory"; arc_shell_step(&sh, in, d, 0); const int all = arc_shell_rows(&sh, d) != 0; struct arc_shell full = sh; full.ms = calm.ms; full.moved_at = calm.moved_at; arc_canvas_far(b, NULL); arc_shell_draw(&full, b, d);
    const int told = memcmp(arc_canvas_px(a), arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2) != 0; sh.ask = ASK_READY; in[0].down = ARC_PLAY; arc_shell_step(&sh, in, d, 0); const int stays = sh.state == SH_START;
    t_no = NULL; arc_shell_step(&sh, in, d, 0); in[0].down = 0; CHECK(all && told && stays && sh.state == SH_COUNT, "DM18 not enough memory: the start page says it, PLAY waits; enough again: it starts (%d %d %d %d)", all, told, stays, sh.state);

    says.waits = 0; static uint8_t fresh[4096]; arc_canvas_begin(b, 1); arc_doom.draw(fresh, b, &m); arc_canvas_end(b); arc_canvas_begin(a, 1); arc_doom.draw(g, a, &m); arc_canvas_end(a);
    CHECK(memcmp(arc_canvas_px(a), arc_canvas_px(b), ARC_PX_W * ARC_PX_H * 2), "DM11b CUE and PUSH are gold until they were pressed once");
    if (argc > 1) { says.px = NULL; says.is = DOOM_IS_LOADING; says.percent = 60; arc_canvas_begin(a, 1); arc_doom.draw(fresh, a, &m); arc_canvas_end(a); picture(argv[1], "loading", a); picture(argv[1], "plays", b); }

    struct doom_watch w = { 0 }; int one_ = doom_may(&w, 7, 0, 1000), two = doom_may(&w, 7, 0, 1250);
    CHECK(one_ == DOOM_MAY_RUN && two == DOOM_MAY_RUN, "DM12 what came late before the game does not count");
    CHECK(doom_may(&w, 7, 1, 1500) == DOOM_HAS_TO_WAIT && doom_may(&w, 7, 1, 9000) == DOOM_HAS_TO_WAIT && doom_may(&w, 7, 0, 9900) == DOOM_HAS_TO_WAIT && doom_may(&w, 7, 0, 10000) == DOOM_MAY_RUN, "DM13 a deck loads: it waits, and a second longer");
    CHECK(doom_may(&w, 8, 0, 10250) == DOOM_HAS_TO_WAIT && doom_may(&w, 9, 0, 10500) == DOOM_HAS_TO_WAIT && doom_may(&w, 9, 0, 13499) == DOOM_HAS_TO_WAIT && doom_may(&w, 9, 0, 13500) == DOOM_MAY_RUN && w.times == 1, "DM14 the sound came late: it rests three seconds; late again meanwhile rests on, and is not its doing");
    CHECK(doom_may(&w, 11, 1, 14000) == DOOM_HAS_TO_WAIT && w.times == 1 && doom_may(&w, 11, 0, 17000) == DOOM_MAY_RUN, "DM15 late as a load begins: not its doing either");
    CHECK(doom_may(&w, 12, 0, 20000) == DOOM_HAS_TO_WAIT && doom_may(&w, 12, 0, 23000) == DOOM_MAY_RUN && doom_may(&w, 13, 0, 24000) == DOOM_HAS_TO_END, "DM16 the third time in a minute: the end");
    w = (struct doom_watch){ 0 }; int ends = 0; for (int i = 0; i < 40; i++) ends += doom_may(&w, (uint32_t)i, 0, 1000 + i * 31000L) == DOOM_HAS_TO_END; CHECK(!ends, "DM17 once in half a minute: it only rests");
    free(a); free(b);
    printf("checks: %d failed\n", fails); return fails != 0;
}
