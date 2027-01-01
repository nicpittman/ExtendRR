/* host_groovedemo_test.c -- ExtendRR: the groovebox's DEMO (gro_tour.c, gro_demo.c) with its own sound (gro_play.c) over a song at
 * 126 BPM: its whole tour, block for block; never the room; what ends it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../src/mods/groove/gro_kit.c"
#include "../src/mods/groove/gro_stab.c"
#undef PART
#include "../src/mods/groove/gro_chord.c"
#include "../src/mods/groove/gro_rhythm.c"
#include "../src/mods/groove/gro_song.c"
#include "../src/mods/groove/gro_clock.c"
#include "../src/mods/groove/gro_play.c"
#undef H
#undef C
#undef P
#undef K
#include "../src/mods/groove/gro_tour.c"
#include "../src/mods/groove/gro_demo.c"

static int fails, checks;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) fails++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); } while (0)

struct gro_dj gro_dj = { .energy = 2, .volume = 50, .key = -1, .synth = GRO_AUTO };
static int menu, roomed, opened; static const struct gro_sec *sec; static int secs;
int xrr_page_open(void) { return menu; }
void xrr_log(const char *f, ...) { (void)f; }
void gro_open(int d) { (void)d; if (!gro_dj.runs) { gro_dj.parts = gro_dj.room = 0; gro_dj.volume = 50; opened++; } gro_dj.panel = gro_dj.runs = 1; gro_dj.turn++; }
void gro_close(const char *w) { (void)w; gro_dj.runs = gro_dj.parts = gro_dj.room = 0; gro_dj.turn++; }

static struct gro g; static struct gro_kit kit[GRO_KITS]; static struct gro_set set; static float echo_[2 * GRO_ECHO];
static struct gro_room r = { .deck = 0, .grid = 1, .key = 14 }; static int plays = 1; static int32_t pos; static float top;
static void run(int blocks, unsigned *seen, int *shown)              /* blocks of sound; the own thread looks every 7th (10 ms) */
{
    float out[2 * GRO_BLOCK]; struct gro_line l = { .qpf = (int32_t)(GRO_BEAT / 21000), .speed = 65536, .ok = 1 };
    for (int i = 0; i < blocks; i++) {
        struct gro_ask a = { .parts = gro_dj.parts, .energy = gro_dj.energy, .rhythm = gro_dj.rhythm, .volume = gro_dj.volume, .pitch = 65536, .kit = &kit[gro_dj.kit], .set = r.key < 0 ? NULL : &set, .stabs = gro_dj.stabs, .held = gro_dj.held };
        gro_dj.stabs = 0; l.plan.bar = pos / 84000; for (int k = 0; k < 2; k++) gro_song_bar(sec, secs, l.plan.bar + k, gro_dj.follow, gro_dj.which, &l.plan.b[k]);
        gro_block(&g, &a, &l, pos, plays, out); if (plays) pos += GRO_BLOCK;
        for (int k = 0; k < 2 * GRO_BLOCK; k++) if (fabsf(out[k]) > top) top = fabsf(out[k]);
        if (gro_dj.room || gro_dj.pick) roomed = 1;
        for (int k = 0; k < GRO_STABS && seen; k++) if (g.s[k].at < g.s[k].n) *seen |= 1u << 8;
        if (seen) *seen |= (unsigned)g.live | 1u << (12 + g.a.energy) | 1u << (20 + g.rhythm) | (g.kit == &kit[1] ? 1u << 28 : 0);
        if (i % 7) continue;
        struct gro_now o = { .step = g.step, .bar = (int)g.bars, .count = g.count, .live = g.live, .runs = g.runs };
        const char *was = gro_demo_text(); gro_demo_look(&r, &o, 1);
        if (shown && gro_demo_text() && gro_demo_text() != was) ++*shown;
    }
}
static void fresh(void) { gro_dj.runs = 0; gro_dj.held = gro_dj.stabs = 0; gro_demo_new(); gro_start(&g, echo_); pos = 0; plays = 1; top = 0; r = (struct gro_room){ .deck = 0, .grid = 1, .key = 14 }; }
#define BAR (4 * 21000 / GRO_BLOCK + 1)

int main(void)
{
    int bars = 0, n = 0, longest = 0, kick_last = 1, jumps = 0; const struct gro_tour *t, *was = NULL;
    for (; (t = gro_tour_at(bars)); bars++) {
        if (t != was) { n++; int l = (int)strlen(t->text); if (l > longest) longest = l; if (was && was->parts && t->parts && (was->parts & ~t->parts)) jumps++; }
        if (t->parts & 1 << GRO_P_KICK && gro_tour_at(bars + 12) && gro_tour_at(bars + 12)->parts) kick_last = 0;
        if (t->energy < 1 || t->energy > 4 || t->rhythm < 0 || t->rhythm >= GRO_RHYTHMS || t->kit < 0 || t->kit >= GRO_KITS || t->field < 0 || t->field == GRO_F_OUT || t->field >= GRO_FIELDS) jumps++;
        was = t;
    }
    printf("  %d steps, %d bars, longest line %d letters\n", n, bars, longest);
    CHECK(bars >= 70 && bars <= 80 && n == 20 && longest <= 52, "about 75 bars, and every line fits");
    CHECK(!gro_tour_at(0)->parts && !strncmp(gro_tour_at(0)->text, "LISTEN IN THE HEADPHONES", 24) && gro_tour_at(4)->parts == 1 << GRO_P_HATS, "it says where to listen first, then the hats");
    CHECK(!jumps && kick_last, "one part after the other comes in, the kick last; the field OUT is never marked");
    CHECK(!gro_tour_at(bars - 1)->parts && !gro_tour_at(bars - 3)->parts && !strncmp(gro_tour_at(bars - 1)->text, "NOW TRY THE PADS", 16) && !gro_tour_at(-1), "at the end all is off: NOW TRY THE PADS");

    for (int k = 0; k < GRO_KITS; k++) if (gro_kit_make(k, &kit[k])) return 1;
    if (gro_set_make(14, 0, 0, &set)) return 1;
    unsigned seen = 0; int shown = 0;
    fresh(); run(20, NULL, NULL); CHECK(!opened && !gro_demo_text(), "not wanted: nothing begins");
    menu = 1; gro_demo_want(1); run(200, NULL, NULL); CHECK(!opened, "it waits until the menu is closed"); menu = 0;
    run(BAR * (bars + 2), &seen, &shown); printf("  heard %08x, %d lines, peak %.3f\n", seen, shown, top);
    CHECK(opened == 1 && (seen & 0x10f) == 0x10f && (seen >> 13 & 15) == 15 && (seen >> 20 & 15) == 15 && seen >> 28 & 1 && shown == n, "all of it: four parts, chords, ENERGY 1 to 4, every rhythm, the 808, every line once");
    CHECK(gro_demo_over() && !gro_dj.parts && !gro_dj.held && !roomed, "over: all parts out, no chord held, and never one word about the room"); run(BAR, NULL, NULL);
    CHECK(opened == 1 && gro_dj.runs && !g.live && gro_dj.follow == GRO_FOLLOW_DRUMS && !gro_dj.which, "it does not begin again; the groovebox stays open for the DJ, FOLLOW and CHORDS as delivered");
    gro_demo_want(0); CHECK(!gro_demo_over(), "the setting is ON now");

    fresh(); gro_demo_want(1); run(BAR * 6, NULL, NULL); gro_dj.parts ^= 1 << GRO_P_PERC; gro_dj.turn++; int parts = gro_dj.parts; run(BAR * 3, NULL, NULL);
    CHECK(gro_demo_over() && gro_dj.parts == parts && !gro_demo_text(), "a pad ends it at once and does what it always does"); gro_demo_want(0);
    fresh(); gro_demo_want(1); run(BAR * 21 + 200, NULL, NULL); int held = gro_dj.held != 0; gro_dj.held |= 1u << 7; gro_dj.turn++; run(20, NULL, NULL);
    CHECK(held && gro_dj.held == 1u << 7, "ended while it holds a chord: its own is let go, the DJ's is not"); gro_demo_want(0);
    fresh(); gro_demo_want(1); run(BAR * 66, NULL, NULL); const char *none = gro_demo_text(); run(BAR * 9, NULL, NULL); r.secs = 2; gro_demo_want(0); run(8, NULL, NULL);
    static const struct gro_sec S2[] = { { 0, PHR_FULL }, { 66, PHR_BREAK } }; sec = S2; secs = 2;
    fresh(); r.secs = 2; gro_demo_want(1); int at0 = 0, brk = 0, most = 0; for (int i = 0; i < 70 * 4; i++) { run(BAR / 4, NULL, NULL); if (gro_demo_text() && !strncmp(gro_demo_text(), "FOLLOW: THE DRUMS", 17)) at0 = 1; if (pos / 84000 == 50) most = g.song.most; if (pos / 84000 == 68) brk = g.song.on && g.song.most == 1 && g.song.chord && !(g.live >> GRO_P_KICK & 1); }
    CHECK(none && !strncmp(none, "FOLLOW NEEDS PHRASES", 20), "a song without phrases: it says so when it comes to FOLLOW"); CHECK(at0 && brk && most == 4, "with them: before that step all is as each step says, then the BREAK is thin, without the kick, with chords");
    gro_dj.turn++; run(8, NULL, NULL); gro_demo_want(0); secs = 0;
    fresh(); gro_demo_want(1); run(BAR * 10, NULL, NULL); gro_dj.turn++; run(8, NULL, NULL); CHECK(gro_dj.follow == GRO_FOLLOW_DRUMS, "ended early: FOLLOW is not left off"); gro_demo_want(0);
    fresh(); gro_dj.runs = 1; gro_dj.room = 1; opened = 0; gro_demo_want(1); run(30, NULL, NULL); CHECK(opened == 1 && !gro_dj.room, "it was in the room before: closed, and opened in the headphones only"); gro_demo_want(0);
    fresh(); r.grid = 0; plays = 0; gro_demo_want(1); run(BAR * 5, NULL, NULL); CHECK(gro_demo_text() && !strcmp(gro_demo_text(), "PLAY A SONG WITH A BEAT GRID") && g_bar == 0 && top == 0, "no song with a grid: it says so and waits");
    r.grid = 1; plays = 1; run(BAR * 7, NULL, NULL); int at = g_bar; plays = 0; r.deck = -1; run(BAR * 5, NULL, NULL); CHECK(at >= 4 && g_bar <= at + 1, "it stands still when the song does"); gro_demo_want(0);
    fresh(); r.key = -1; gro_demo_want(1); run(BAR * 18, NULL, NULL); CHECK(gro_demo_text() && !strncmp(gro_demo_text(), "CHORDS NEED A SONG WITH A KEY", 29), "a song without a key: it says why no chord comes"); gro_demo_want(0);
    run(40, NULL, NULL); CHECK(!gro_dj.parts && !gro_demo_text(), "switched to ON while it plays: over, all out");
    gro_dj.synth = GRO_Y_SUB; fresh(); gro_demo_want(1); run(BAR * 10, NULL, NULL); int own = gro_dj.synth; run(BAR * 20, NULL, NULL); int acid = gro_dj.synth; const char *says = gro_demo_text(); gro_dj.turn++; run(8, NULL, NULL);
    CHECK(own == GRO_AUTO && acid == GRO_Y_ACID && says && strstr(says, "SYNTH") && gro_dj.synth == GRO_Y_SUB, "SYNTH: it plays the kit's own, shows ACID, and the DJ's choice is back after it"); gro_demo_want(0);
    fresh(); gro_demo_want(1); run(BAR * 30, NULL, NULL); gro_dj.synth = GRO_Y_PAD; gro_dj.turn++; run(8, NULL, NULL); CHECK(gro_dj.synth == GRO_Y_PAD, "turned by the key that ends it: that one stays"); gro_demo_want(0);
    fresh(); gro_demo_want(1); run(BAR * 30, NULL, NULL); gro_demo_new(); CHECK(gro_dj.synth == GRO_Y_PAD && !gro_demo_on(), "the groovebox went in the middle of it: with the next beginning the DJ's is back"); gro_demo_want(0);
    gro_kit_free(&kit[0]); gro_kit_free(&kit[1]); gro_set_free(&set);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
