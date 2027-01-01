/* visual_test.c -- tests of the visualiser's renderer (src/mods/visual). Any computer, or ARM under qemu.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 1. Garbage in every field and array, jumps, loads, pauses, scene changes: nothing is written outside the
 *    canvas and nothing is read outside the arrays (they end or begin at an unmapped page; run it
 *    with the address and undefined-behaviour checkers as well).
 * 2. A field whose "have" bit is clear makes no difference. A deck with nothing known still draws.
 * 3. Every scene follows the music: with other music at the same time the picture is another one.
 * 4. The same calls give the same pictures. The clock may wrap.
 * 5. Flashes: at most three a second on the whole screen, with real music and with input made to flash.
 * 6. The look at a track finds its drops where they are.
 * 7. VJ View: faders and EQ change the picture, the strip shows both tracks in time, a pad's effect leaves no trace.
 *   cc -std=gnu17 -g -O1 -DVIS_GUARD -fsanitize=address,undefined -Ithird_party/xz/upstream -o /tmp/visual_test \
 *      tests/visual_test.c src/mods/visual/visual_*.c -lm && /tmp/visual_test
 * visual_test flash | safe <pictures>: a part of them. visual_test hash: one number for the pictures of every scene, to compare two builds.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../tools/visual_demo.h"
#include "../src/mods/visual/visual_int.h"
#include "visual_flash.h"

static int g_fail, g_pass;
static void check(int ok, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void check(int ok, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    printf("%s ", ok ? "PASS" : "FAIL"); vprintf(fmt, ap); putchar('\n'); va_end(ap); fflush(stdout);
    if (ok) g_pass++; else g_fail++;
}
static uint32_t g_rng = 1;
static uint32_t rnd(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
static uint32_t below(uint32_t n) { return rnd() % n; }

static struct demo g_t[2];
static struct vis_canvas g_c, g_c2;
static struct vis_state g_s;
static uint32_t hash_of(const struct vis_canvas *c) { uint32_t h = 2166136261u; for (int i = 0; i < VIS_W * VIS_H; i++) h = (h ^ c->px[i]) * 16777619u; return h; }
#define BAR (240.0 / 124)

static void both(double a, double b, int scene, uint32_t now)              /* places in bars; < 0 = stopped */
{
    memset(&g_s, 0, sizeof g_s);
    dm_deck(&g_s.deck[0], &g_t[0], a * BAR * DEMO_HZ, a >= 0, 1, 1); dm_deck(&g_s.deck[1], &g_t[1], b * BAR * DEMO_HZ, b >= 0, 2, 1);
    g_s.now_ms = now; g_s.scene = (uint8_t)scene; g_s.seed = 5;
}

/* ------------------------------- 1. garbage --------------------------------- */
#define GUARDS(X) X(guard0) X(guard1) X(guard2) X(guard3)
static void guards_set(struct vis_canvas *c)
{
    #define X(g) for (size_t i = 0; i < sizeof c->g / 2; i++) c->g[i] = (uint16_t)(0xa5c3 ^ i);
    GUARDS(X)
    #undef X
}
static int guards_ok(const struct vis_canvas *c)
{
    #define X(g) for (size_t i = 0; i < sizeof c->g / 2; i++) if (c->g[i] != (uint16_t)(0xa5c3 ^ i)) return 0;
    GUARDS(X)
    #undef X
    return 1;
}
struct arr { char *map; size_t len; void *p; };
static void arr_make(struct arr *a, size_t n)                  /* n bytes that end, or begin, at an unmapped page */
{
    size_t pg = (size_t)sysconf(_SC_PAGESIZE), body = n ? (n + pg - 1) / pg * pg : pg;
    if (a->map) munmap(a->map, a->len);
    a->len = body + 2 * pg; a->map = mmap(NULL, a->len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (a->map == MAP_FAILED) { perror("mmap"); exit(2); }
    mprotect(a->map, pg, PROT_NONE); mprotect(a->map + pg + body, pg, PROT_NONE);
    a->p = a->map + pg + (below(2) ? (body - n) & ~(size_t)3 : 0);
    if (((body - n) & 3) && a->p != a->map + pg) a->p = a->map + pg + (body - n);
}
static void garbage(int pictures)
{
    static struct arr bands[2], beats[2], title[2], artist[2], cues[2]; int ok = 1; uint32_t seen = 0, turn = 0;
    vis_reset(&g_c); guards_set(&g_c); memset(&g_s, 0, sizeof g_s);
    for (int i = 0; i < pictures && ok; i++) {
        for (int d = 0; d < 2; d++) {
            struct vis_deck *k = &g_s.deck[d];
            if (!i || !below(40)) {                            /* a load */
                uint32_t n = below(5) ? below(40000) : below(400), m = below(4) ? below(3000) : below(4), kind = below(4);
                arr_make(&bands[d], n * 3); for (uint32_t j = 0; j < n * 3; j++) ((uint8_t *)bands[d].p)[j] = (uint8_t)(kind == 0 ? rnd() : kind == 1 ? (j / 90 & 1) * 255 : kind == 2 ? 0 : below(128));
                arr_make(&beats[d], m * sizeof(struct vis_beat)); struct vis_beat *b = beats[d].p; uint32_t at = 0;
                for (uint32_t j = 0; j < m; j++) { at += kind == 3 ? rnd() : below(700); b[j] = (struct vis_beat){ at, (uint8_t)rnd(), { 1, 2, 3 } }; }
                size_t l = below(300), q = below(300); arr_make(&title[d], l + 1); arr_make(&artist[d], q + 1);
                for (size_t j = 0; j < l; j++) ((uint8_t *)title[d].p)[j] = (uint8_t)(1 + below(below(2) ? 255 : 120));
                for (size_t j = 0; j < q; j++) ((uint8_t *)artist[d].p)[j] = (uint8_t)(1 + below(255));
                ((char *)title[d].p)[l] = 0; ((char *)artist[d].p)[q] = 0;
                k->bands = bands[d].p; k->band_count = n; k->beats = beats[d].p; k->nbeats = m; k->title = title[d].p; k->artist = artist[d].p; k->load_gen++;
                for (int j = 0; j < 8; j++) k->key[j] = (char)rnd();
                uint32_t c = below(30); arr_make(&cues[d], c * sizeof(struct vis_cue)); struct vis_cue *u = cues[d].p;
                for (uint32_t j = 0; j < c; j++) u[j] = (struct vis_cue){ below(3) ? below(14000000) : rnd(), { (uint8_t)rnd(), (uint8_t)rnd(), (uint8_t)rnd() }, (uint8_t)below(3) };
                k->cues = u; k->ncues = c;
            }
            if (!below(12)) k->have = below(3) ? rnd() : 0xffffffffu;
            if (!below(20)) k->playing = (uint8_t)below(3);
            if (!below(12)) { k->loop_in = below(3) ? k->pos_smp - below(400000) : rnd(); k->loop_out = below(3) ? k->loop_in + below(900000) : rnd(); for (int j = 0; j < 12; j++) k->loop_name[j] = (char)rnd(); }
            if (!below(15)) k->pos_smp = below(4) ? below(14000000) : rnd(); else k->pos_smp += below(4000);
            if (!below(20)) k->bpm_x100 = below(3) ? below(30000) : rnd();
            if (!below(20)) k->level = below(3) ? below(257) : rnd();
            if (!below(20)) { k->low = (uint8_t)rnd(); k->mid = (uint8_t)rnd(); k->high = (uint8_t)rnd(); k->left_ms = rnd() >> below(32); k->pitch_x100 = below(3) ? (int32_t)below(3200) - 1600 : (int32_t)rnd(); }
        }
        if (!below(25)) g_s.scene = (uint8_t)(below(3) ? turn++ % (VIS_SCENES + 1) : rnd());      /* one after the other, so that none is left out by chance */
        g_s.now_ms += below(30) ? below(90) : rnd();
        if (!below(50)) g_s.no_text ^= 1;
        if (!below(50)) g_s.strip = (uint8_t)below(3);
        if (!below(12)) g_s.fx = (uint8_t)(below(2) ? 0 : rnd());
        seen |= 1u << vis_draw(&g_s, &g_c);
        ok = guards_ok(&g_c);
    }
    check(ok, "A1 %d pictures from garbage: nothing written outside the canvas, nothing read outside the arrays", pictures);
    check(seen >> 1 == (1u << (VIS_SCENES - 1)) - 1 + (1u << (VIS_IDLE - 1)), "A2 every scene and the idle picture were among them (0x%x)", seen);
}

/* ---------------------------- 2. missing inputs ----------------------------- */
static void knobs(struct vis_deck *k, uint32_t level, int low, int mid, int high)
{
    k->have |= VIS_LEVEL | VIS_EQ | VIS_LEFT | VIS_PITCH; k->level = level; k->low = (uint8_t)low; k->mid = (uint8_t)mid; k->high = (uint8_t)high;
    k->left_ms = 95000; k->pitch_x100 = 0;
}
static void missing(void)
{
    static const char *const NAME[14] = { "play", "position", "waveform", "beats", "BPM", "title", "artist", "key", "level", "EQ", "time left", "pitch", "cues", "loop" }; int ok = 1; char bad[80] = "";
    for (int bit = 0; bit < 14; bit++)
        for (int scene = 1; scene < VIS_SCENES; scene++) {
            vis_reset(&g_c); vis_reset(&g_c2);
            for (int i = 0; i < 12; i++) {
                both(45 + i * 0.02, 13 + i * 0.02, scene, 1000u + (uint32_t)i * 40);
                for (int d = 0; d < 2; d++) { static const struct vis_cue Q[2] = { { 3900000, { 255, 0, 0 }, 1 }, { 1200000, { 0, 255, 0 }, 0 } }; knobs(&g_s.deck[d], 200, 90, 128, 160); g_s.deck[d].cues = Q; g_s.deck[d].ncues = 2; g_s.deck[d].have |= VIS_CUES; g_s.deck[d].have &= ~(1u << bit); }
                g_s.strip = 1;
                vis_draw(&g_s, &g_c);
                for (int d = 0; d < 2; d++) {
                    struct vis_deck *k = &g_s.deck[d];
                    if (bit == 0) k->playing ^= 1;
                    if (bit == 1) k->pos_smp = rnd();
                    if (bit == 2) { k->bands = (const uint8_t *)16; k->band_count = rnd(); }
                    if (bit == 3) { k->beats = (const struct vis_beat *)(uintptr_t)16; k->nbeats = rnd(); }
                    if (bit == 4) k->bpm_x100 = rnd();
                    if (bit == 5) k->title = (const char *)16;
                    if (bit == 6) k->artist = (const char *)16;
                    if (bit == 7) memset(k->key, 'x', 8);
                    if (bit == 8) k->level = rnd();
                    if (bit == 9) k->low = k->mid = k->high = (uint8_t)rnd();
                    if (bit == 10) k->left_ms = rnd();
                    if (bit == 11) k->pitch_x100 = (int32_t)rnd();
                    if (bit == 13) { k->loop_in = rnd(); k->loop_out = rnd(); memset(k->loop_name, 'x', sizeof k->loop_name); }
                    if (bit == 12) { k->cues = (const struct vis_cue *)(uintptr_t)16; k->ncues = rnd(); }
                }
                vis_draw(&g_s, &g_c2);
                if (memcmp(g_c.px, g_c2.px, sizeof g_c.px)) { ok = 0; snprintf(bad, sizeof bad, " (not: %s in %s)", NAME[bit], vis_scene_name(scene)); }
            }
        }
    check(ok, "B1 a field without its have bit makes no difference, 14 fields x %d scenes, with the strip%s", VIS_SCENES - 1, bad);
    uint32_t last = 0; int moves = 0, scenes = 0;
    for (int scene = 1; scene < VIS_SCENES; scene++, moves = 0) {      /* a playing deck, and nothing else is known */
        vis_reset(&g_c);
        for (int i = 0; i < 40; i++) {
            memset(&g_s, 0, sizeof g_s); g_s.deck[0].have = VIS_PLAY; g_s.deck[0].playing = 1; g_s.scene = (uint8_t)scene; g_s.now_ms = (uint32_t)i * 40;
            vis_draw(&g_s, &g_c); uint32_t h = hash_of(&g_c); moves += h != last; last = h;
        }
        scenes += moves == 40 && g_c.light_q16 > 300;
    }
    check(scenes == VIS_SCENES - 1, "B2 a deck that plays with nothing else known: all %d scenes draw and move (%d)", VIS_SCENES - 1, scenes);
    memset(&g_s, 0, sizeof g_s); vis_reset(&g_c); int s = 0;
    for (int i = 0; i < 80; i++) { g_s.now_ms += 40; s = vis_draw(&g_s, &g_c); }
    check(s == VIS_IDLE && g_c.light_q16 > 300 && g_c.light_q16 < 6500, "B3 two empty decks: the idle picture, dark (mean %.1f %% of white)", g_c.light_q16 / 655.36);
    for (int i = 0; i < 100; i++) { both(46 + i * 0.02, -1, VIS_RING, g_s.now_ms + 40); s = vis_draw(&g_s, &g_c); }
    int ring = s;
    for (int i = 0; i < 140; i++) { both(-1, -1, VIS_RING, g_s.now_ms + 40); s = vis_draw(&g_s, &g_c); }
    check(ring == VIS_RING && s == VIS_IDLE, "B4 a deck starts: the scene asked for; it stops: idle again after a few seconds");
    for (int i = 0; i < 60; i++) { both(-1, -1, VIS_AURORA, g_s.now_ms + 40); s = vis_draw(&g_s, &g_c); if (i == 1 && s == VIS_AURORA) ring += 100; }
    check(ring == VIS_RING + 100 && s == VIS_AURORA && g_c.light_q16 > 300 && g_c.light_q16 < 6500, "B5 AURORA is there at once with nothing playing, and stays, as dark as the idle picture (mean %.1f %%)", g_c.light_q16 / 655.36);
    vis_reset(&g_c); vis_reset(&g_c2); int top = 1, under = 1, edge = 0;
    for (int i = 0; i < 20; i++) { both(46 + i * 0.02, -1, VIS_TUNNEL, 1000u + (uint32_t)i * 40); vis_draw(&g_s, &g_c); g_s.hint = 255; vis_draw(&g_s, &g_c2); int h = 34;
        top &= memcmp(g_c.px + (h - 24) * VIS_W, g_c2.px + (h - 24) * VIS_W, 24 * VIS_W * 2) != 0; under &= !memcmp(g_c.px + h * VIS_W, g_c2.px + h * VIS_W, (VIS_H - h) * VIS_W * 2);
        for (int y = 0; y < h; y++) for (int x = 0; x < 16; x++) edge += g_c2.px[y * VIS_W + x] == 0xffff || g_c2.px[y * VIS_W + VIS_W - 1 - x] == 0xffff; }
    g_s.hint = 0;
    check(top && under && !edge, "B6 the line that names the keys: along the top, inside the edges, and nothing below it changes");
}

/* a deck's error: on a band of its own along the top, whatever the picture is, and nothing else changes */
static void alarms(void)
{
    int red[3] = { 0, 0, 0 }, under = 1, edge = 0;
    vis_reset(&g_c); vis_reset(&g_c2);
    for (int i = 0; i < 24; i++) {
        both(46 + i * 0.02, 8, VIS_AURORA + i % 8, 1000u + (uint32_t)i * 40); g_s.hint = 255; vis_draw(&g_s, &g_c);
        int n = i % 3; g_s.deck[1].alarm = n ? "E-8302 SONG IS NOT READY" : NULL; g_s.deck[0].alarm = n > 1 ? "CUE/LOOP POINTS FULL" : NULL; vis_draw(&g_s, &g_c2);
        int h = n * VIS_ALARM_H, r = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < VIS_W; x++) { int p = g_c2.px[y * VIS_W + x]; r += p == 0xa000; edge += p != 0xa000 && (x < 24 || x >= VIS_W - 24); }
        red[n] += r > h * VIS_W * 3 / 4; under &= !memcmp(g_c.px + h * VIS_W, g_c2.px + h * VIS_W, (size_t)(VIS_H - h) * VIS_W * 2);
    }
    g_s.deck[0].alarm = g_s.deck[1].alarm = NULL; g_s.hint = 0;
    check(red[1] == 8 && red[2] == 8 && under && !edge, "B7 a deck's error: one red band, two for both decks, in every scene, and nothing below changes");
}

/* ------------------------------- 3. the music ------------------------------- */
static double apart(const uint16_t *a, const uint16_t *b)      /* mean difference, % of full scale */
{
    double s = 0;
    for (int i = 0; i < VIS_W * VIS_H; i++) s += abs((a[i] >> 11) - (b[i] >> 11)) / 31.0 + abs((a[i] >> 5 & 63) - (b[i] >> 5 & 63)) / 63.0 + abs((a[i] & 31) - (b[i] & 31)) / 31.0;
    return s * 100 / 3 / (VIS_W * VIS_H);
}
static void music(void)
{
    static uint8_t quiet[DEMO_BANDS * 3], loud[DEMO_BANDS * 3];
    for (uint32_t i = 0; i < DEMO_BANDS * 3; i++) loud[i] = i / 3 % 72 < 20 ? 120 : 6;
    for (int scene = 1; scene < VIS_SCENES; scene++) {
        double d[3] = { 0, 0, 0 }, step = 0;
        for (int k = 0; k < 3; k++) {                          /* against silence, another rhythm, and the same bar later in the track */
            vis_reset(&g_c); vis_reset(&g_c2);
            for (int i = 0; i < 60; i++) {
                static uint16_t before[VIS_W * VIS_H];
                both(46 + i * 0.0207, -1, scene, 1000u + (uint32_t)i * 40); g_s.no_text = 1; memcpy(before, g_c.px, sizeof before);
                vis_draw(&g_s, &g_c); if (i > 30 && !k) step += apart(before, g_c.px) / 29;
                if (k == 0) g_s.deck[0].bands = quiet;
                if (k == 1) g_s.deck[0].bands = loud;
                if (k == 2) g_s.deck[0].pos_smp -= (uint32_t)(20 * BAR * 44100);
                vis_draw(&g_s, &g_c2); if (i > 30) d[k] += apart(g_c.px, g_c2.px) / 29;
            }
        }
        check(d[0] > 1 && d[1] > 0.5 && d[2] > 0.5 && step > 0.1, "C%d %-7s the picture differs by %.1f %% from silence, %.1f %% from another rhythm, %.1f %% from another part; %.1f %% from one picture to the next", scene, vis_scene_name(scene), d[0], d[1], d[2], step);
    }
    /* two decks are two colours: the same music on deck 1 and on deck 2 */
    int ok = 1;
    for (int scene = 1; scene < VIS_SCENES; scene++) {
        double cold[2] = { 0, 0 };
        for (int k = 0; k < 2; k++) {
            vis_reset(&g_c);
            for (int i = 0; i < 60; i++) { both(46 + i * 0.0207, -1, scene, 1000u + (uint32_t)i * 40); if (k) { g_s.deck[1] = g_s.deck[0]; g_s.deck[0].playing = 0; } g_s.no_text = 1; vis_draw(&g_s, &g_c); }
            for (int i = 0; i < VIS_W * VIS_H; i++) cold[k] += (g_c.px[i] & 31) - (g_c.px[i] >> 11);
        }
        if (cold[0] <= 0 || cold[1] >= cold[0] * 0.5) { ok = 0; printf("     %s %.0f %.0f\n", vis_scene_name(scene), cold[0], cold[1]); }
    }
    check(ok, "C9 deck 1 is blue and deck 2 is red in every scene");
}

/* ----------------------------- 4. the same again ---------------------------- */
static void again(void)
{
    uint32_t h[2] = { 0, 0 }; int wrap = 1;
    for (int k = 0; k < 2; k++) {
        if (k) memset(&g_c, 0x5a, sizeof g_c);                 /* whatever was in the memory before */
        vis_reset(&g_c);
        for (int i = 0; i < 500; i++) { both(40 + i * 0.04, i > 200 ? 8 + i * 0.04 : -1, VIS_AUTO, 0xffffff00u + (uint32_t)i * 77); vis_draw(&g_s, &g_c); h[k] = h[k] * 31 + hash_of(&g_c); if (g_c.light_q16 > 40000) wrap = 0; }
    }
    check(h[0] == h[1], "D1 the same 500 calls twice: the same pictures (%08x)", h[0]);
    check(wrap, "D2 the clock wrapped in them, without a jolt");
}

/* -------------------------------- 5. flashes -------------------------------- */
static struct flashes g_f;
static void run_flash(int kind, int scene, int fps, int secs)
{
    static uint8_t strobe[DEMO_BANDS * 3]; static struct vis_beat fast[2000];
    fl_start(&g_f); vis_reset(&g_c);
    if (kind >= 10) {
        uint32_t half = 150 / (2u * (uint32_t)(kind % 10 + 2));                           /* 2 .. 11 times a second: all or nothing */
        for (uint32_t i = 0; i < DEMO_BANDS; i++) memset(strobe + i * 3, i / half & 1 ? 0 : 127, 3);
        for (uint32_t i = 0; i < 2000; i++) fast[i].ms = i * 1000 / (uint32_t)(kind % 10 + 2);
    }
    for (int i = 0; i < fps * secs; i++) {
        double t = (double)i / fps, a = 36 + t / BAR;
        both(kind == 1 ? a + 12 : a, kind == 1 || kind == 2 ? a - 24 : -1, scene, 1000u + (uint32_t)(t * 1000));
        g_s.no_text = kind >= 10;
        for (int d = 0; d < 2 && kind >= 10; d++) {
            struct vis_deck *k = &g_s.deck[d]; k->bands = strobe; k->band_count = DEMO_BANDS; k->beats = fast; k->nbeats = 2000; k->playing = 1; k->load_gen = 9; k->pos_smp = (uint32_t)(t * 44100);
            if (kind >= 20) k->playing = (int)(t * (kind % 10 + 2)) & 1;                  /* and the decks start and stop */
            if (kind >= 40) { knobs(k, (int)(t * (kind % 10 + 2)) & 1 ? 256 : 0, 128, 128, 128); g_s.fx = (int)(t * (kind % 10 + 2)) & 1 ? (uint8_t)(1 + (kind + scene) % 15) : 0; g_s.strip = 1; }     /* faders and pads hammered */
            else if (kind >= 30) { g_s.scene = (uint8_t)(1 + (int)(t * (kind % 10 + 2)) % (VIS_SCENES - 1)); k->load_gen = (uint32_t)(t * 3); k->pos_smp += (uint32_t)((int)(t * 7) % 3) * 900000u; }     /* and scene, load, position change */
        }
        vis_draw(&g_s, &g_c); fl_picture(&g_f, g_c.px, (float)t);
    }
}
/* The limit on its own: strobing pictures put straight into the last stage, as if a scene had drawn them. */
static void strobes(void)
{
    static struct vis_priv p; static struct fl_one in; int worst = 0, least = 99, runs = 0, held = 0;
    for (int hz = 4; hz <= 12; hz++)                           /* flashes a second */
        for (int kind = 0; kind < 6; kind++) {
            int fps = hz * 2 > 20 ? 60 : 20 + kind % 3 * 20, before = 0;
            memset(&p, 0, sizeof p); memset(&in, 0, sizeof in); fl_start(&g_f); if (kind == 5) p.m.t = 35998;       /* over the end of its clock */
            for (int i = 0; i < fps * 5; i++) {
                float t = (float)i / (float)fps, a = t * (float)hz; int on = !((int)(a * 2) & 1), top = kind == 1 ? 110 : kind == 2 ? 180 : 255;
                if (kind == 3) top = (int)(127 + 127 * cos(a * 6.2832)), on = 1;          /* a soft pulse */
                if (kind == 4 && on) top = 150 + (int)below(106);
                for (int k = 0; k < LW * LH; k++) p.fb[0][k] = on && (kind != 1 || k % LW < 330) ? RGB(top, top, top) : RGB(8, 8, 8);
                p.m.t += 1.0f / (float)fps; if (p.m.t > 36000) p.m.t -= 36000;
                p.pic = p.fb[0]; vis_post(&g_c, &p); fl_picture(&g_f, g_c.px, t); held += g_c.gain_q8 < 256;
                double l = 0; for (int k = 0; k < LW * LH; k += 7) l += fl_lin[(p.fb[0][k] & 255) >> 2]; l /= (LW * LH + 6) / 7;
                int n = fl_step(&in, (float)l, t, 0.10f, 0.80f); if (n > before) before = n;
            }
            runs++; if (g_f.most > worst) worst = g_f.most;
            if (before < least) least = before;
        }
    check(worst <= 3 && least > 3 && held, "E7 %d strobes of 4 to 12 a second (each had %d or more flashes in some second) through the limit: at most %d came out", runs, least, worst);
}
static void flashes(void)
{
    static uint16_t px[VIS_W * VIS_H]; fl_start(&g_f);
    for (int i = 0; i < 50; i++) { memset(px, i / 3 & 1 ? 0xff : 0, sizeof px); fl_picture(&g_f, px, (float)i / 25); }
    check(g_f.most >= 4 && g_f.most_area > 0.99f, "E1 the counter sees a strobe of 4 a second as %d flashes on %.0f %% of the screen", g_f.most, g_f.most_area * 100);
    fl_start(&g_f); for (int i = 0; i < 80; i++) { memset(px, i / 5 & 1 ? 0xff : 0, sizeof px); fl_picture(&g_f, px, (float)i / 25); }
    check(g_f.most <= 3, "E2 and one of 2.5 a second as allowed (%d)", g_f.most);
    int worst = 0, red = 0, bad = 0; float area = 0; char where[64] = "";
    for (int kind = 0; kind < 3; kind++)
        for (int scene = 0; scene < VIS_SCENES; scene++) {
            run_flash(kind, scene, 25, scene ? 24 : 60);
            printf("     %-8s %-24s flashes %d (red %d), blocks over three: %4.1f %% of the screen, mean light %4.1f %%\n", vis_scene_name(scene), kind == 0 ? "one deck, over a drop" : kind == 1 ? "two decks, in a drop" : "two decks", g_f.most, g_f.most_red, g_f.most_area * 100, g_f.sum * 100 / g_f.pictures);
            if (g_f.most > worst) worst = g_f.most;
            if (g_f.most_red > red) red = g_f.most_red;
            if (g_f.most_area > area) area = g_f.most_area;
        }
    check(worst <= 3, "E3 the made-up tracks in every scene and on AUTO: at most %d flashes in any second", worst);
    check(red <= 3, "E4 and at most %d in saturated red", red);
    check(area < 0.25f, "E5 and never more than %.1f %% of the screen in blocks that flash over three times a second each (limit 25 %%)", area * 100);
    worst = red = 0; area = 0;
    for (int kind = 10; kind < 50; kind++)
        for (int scene = kind / 10 == 3 ? 0 : 1; scene < (kind / 10 == 3 ? 1 : VIS_SCENES); scene++)
            for (int fps = 20 + (kind + scene) % 3 * 20, once = 1; once; once = 0) {
                run_flash(kind, scene, fps, 5);
                if (g_f.most > worst) { worst = g_f.most; snprintf(where, sizeof where, " (%s, kind %d, %d/s)", vis_scene_name(scene), kind, fps); }
                if (g_f.most > 3 || (kind >= 40 && g_f.most_red > 3)) bad++;
                if (g_f.most_red > red) red = g_f.most_red;
                if (g_f.most_area > area) area = g_f.most_area;
            }
    check(!bad, "E6 250 runs of input, faders and pads made to flash 2 to 11 times a second, 20, 40 or 60 pictures a second: at most %d flashes in any second%s", worst, where);
    printf("     red in those runs: at most %d; blocks over three: up to %.1f %% of the screen (not limited: such input is not music)\n", red, area * 100);
    strobes();
}

/* --------------------------------- 6. drops --------------------------------- */
static void drops(void)
{
    static struct vis_priv p; int ok = 1; char t[2][160] = { "", "" };
    for (int i = 0; i < 2; i++) {
        memset(&p, 0, sizeof p); vis_tables(&p); both(1, 1, 0, 0);
        vis_music(&g_s, &p);
        const struct track *k = &p.track[i]; int want[8], n = 0; const char *f = DM_FORM[i];
        for (int b = 1; b < DEMO_BARS / 4; b++) if (((f[b] == 'd' && f[b - 1] != 'd' && f[b - 1] != 'g') || (f[b] == 'g' && f[b - 1] == 'i'))) want[n++] = b * 4;
        for (uint32_t j = 0; j < k->ndrop; j++) snprintf(t[i] + strlen(t[i]), sizeof t[i] - strlen(t[i]), "%s%.2f", j ? ", " : "", (double)k->drop[j].at / 150 / BAR);
        if ((int)k->ndrop != n) ok = 0;
        for (int j = 0; j < n && ok; j++) if (fabs((double)k->drop[j].at / 150 / BAR - want[j]) > 0.05) ok = 0;
    }
    check(ok, "F1 the drops of both tracks (and where the kick first comes in) are found, to 1/20 bar: at bars %s and %s", t[0], t[1]);
    float before = 0, at = 0, build = 0;
    for (int i = 0; i < 40; i++) { both(43.0 + i * 0.04, -1, 0, (uint32_t)i * 80); vis_music(&g_s, &p); if (i == 0) before = p.m.d[0].drop; if (p.m.d[0].build > build) build = p.m.d[0].build; if (p.m.d[0].drop > at) at = p.m.d[0].drop; }
    check(before < 0.01f && at > 0.8f && build > 0.8f, "F2 the build rises to %.2f before the drop, and the drop says %.2f", (double)build, (double)at);
}

/* -------------------------------- 7. VJ View -------------------------------- */
#define PIC_H (VIS_H - 66)                                     /* the rows above the strip */
static double light_of(const uint16_t *px, int y0, int y1) { double s = 0; for (int i = y0 * VIS_W; i < y1 * VIS_W; i++) s += (px[i] >> 11) + (px[i] >> 5 & 63) / 2.0 + (px[i] & 31); return s / 93 / ((y1 - y0) * VIS_W); }
static int marks(const struct vis_canvas *c, int y, int *at, int max)       /* columns with a bar mark in this row of the strip */
{
    int n = 0;
    for (int x = 34; x < 590 && n < max; x++) if (c->px[y * VIS_W + x] == 0xffff && x != 234) at[n++] = x;
    return n;
}
/* the last seconds of a deck in the strip: as in CDJ View, with or without a waveform */
static int reds(int y0, int y1) { int n = 0; for (int i = y0 * VIS_W; i < y1 * VIS_W; i++) n += g_c.px[i] == 0xd0a3; return n; }
static void track_end(void)
{
    int calm = 1, lit = 1, edges[2] = { 0, 0 }, last = -1, time = 1;
    for (int d = 0; d < 2; d++) {
        int y0 = VIS_H - VIS_STRIP_H + (d ? 34 : 2), y1 = y0 + 30; vis_reset(&g_c); last = -1; edges[0] = edges[1] = 0;
        both(8, 8, VIS_AURORA, 1000); g_s.strip = 1;
        struct vis_deck *k = &g_s.deck[d]; knobs(k, 256, 128, 128, 128); knobs(&g_s.deck[!d], 256, 128, 128, 128);
        k->left_ms = 30000; k->playing = 1; k->have |= VIS_PLAY; vis_draw(&g_s, &g_c); if (reds(0, VIS_H)) calm = 0;
        k->playing = 0; for (uint32_t left = 250; left < 30000; left += 1250) { k->left_ms = left; g_s.now_ms += 50; vis_draw(&g_s, &g_c); if (reds(0, VIS_H)) calm = 0; }
        k->playing = 1; k->have &= ~(uint32_t)VIS_WAVE;
        for (uint32_t left = 29950; left > 50; left -= 50) {
            k->left_ms = left; g_s.now_ms += 50; vis_draw(&g_s, &g_c);
            int on = reds(y0, y1) > 1500;
            if (reds(0, VIS_H) != reds(y0, y1)) lit = 0;
            if (last >= 0 && on != last) edges[left < 15000]++;
            last = on;
        }
        if (edges[0] < 29 || edges[0] > 31 || edges[1] < 58 || edges[1] > 61) { lit = 0; printf("INFO deck %d: %d, %d changes\n", d + 1, edges[0], edges[1]); }
        static uint16_t a[VIS_W * VIS_H]; k->left_ms = 95000; vis_draw(&g_s, &g_c); memcpy(a, g_c.px, sizeof a); k->have &= ~(uint32_t)VIS_LEFT; vis_draw(&g_s, &g_c);
        int n = 0; for (int y = y0; y < y1; y++) for (int x = 620; x < 706; x++) n += a[y * VIS_W + x] != g_c.px[y * VIS_W + x];
        if (n < 200) time = 0;
    }
    check(calm, "TE1 a deck with 30 s left, or one that stands, does not flash");
    check(lit, "TE2 the last 30 s: number and time of that deck flash red, once a second, then twice, nothing else does");
    check(time, "TE3 the time left is there without a waveform");
}
/* a loop in the strip: where it begins and ends, its name, only on its own deck. And a deck that loads says so */
static int same_rows(const uint16_t *a, const uint16_t *b, int y0, int y1) { return !memcmp(a + y0 * VIS_W, b + y0 * VIS_W, (size_t)(y1 - y0) * VIS_W * 2); }
#define TIME_END 710                             /* the BPM is right of it */
static void strip_own(void)                                      /* Open Library's own grid: blue lines and OUR GRID in the strip, and nothing else follows it */
{
    static struct vis_canvas was; int shown = 1, above = 1, there = 1, says = 1;
    for (int scene = 1; scene < VIS_SCENES; scene++) {
        for (int turn = 0; turn < 3; turn++) {
            struct vis_canvas *c = turn ? &g_c : &was; vis_reset(c); both(46, 46.1, scene, 1000); g_s.strip = 1; g_s.no_text = 1; struct vis_deck *k = &g_s.deck[0];
            if (turn < 2) { k->have &= ~(uint32_t)VIS_GRID; k->beats = NULL; k->nbeats = 0; }
            if (turn) { k->own_first = 100; k->own_beat = 468.75; k->own_end = 600000; k->own_one = 1; k->own_sure = 1; }
            vis_draw(&g_s, c); int in = 0, out = 0; for (int i = 0; turn < 2 && i < VIS_W * VIS_H; i++) if (was.px[i] != c->px[i]) { if (i / VIS_W >= VIS_H - VIS_STRIP_H && i / VIS_W < VIS_H - VIS_LANE_H) in++; else out++; }
            if (turn == 1) { shown &= in > 100; above &= !out; memcpy(was.px, g_c.px, sizeof was.px); k->own_sure = 0; vis_reset(&g_c); vis_draw(&g_s, &g_c); says &= memcmp(was.px, g_c.px, sizeof was.px) != 0; }
            if (turn == 2) { memcpy(was.px, g_c.px, sizeof was.px); k->own_beat = 0; vis_reset(&g_c); vis_draw(&g_s, &g_c); there &= !memcmp(was.px, g_c.px, sizeof was.px); }
        }
    }
    check(shown, "SO1 our own grid is in the strip, with every picture"); check(above, "SO2 and nothing else changes: no picture moves with it, nor the other deck");
    check(says, "SO3 not sure looks different"); check(there, "SO4 a song with a grid of its own: ours is never looked at");
}
static void strip_loop(void)
{
    static uint16_t a[VIS_W * VIS_H]; const uint16_t ink = (uint16_t)(255 >> 3 << 11 | 144 >> 2 << 5 | 24 >> 3); int ends = 1, name = 1, own = 1, gone = 1, loads = 1;
    for (int d = 0; d < 2; d++) for (int big = 0; big < 3; big++) {
        int y0 = VIS_H - VIS_STRIP_H + (d ? 34 : 2), y1 = y0 + 30, lo = 999, hi = -1; vis_reset(&g_c); both(46, 46, VIS_AURORA, 1000); g_s.strip = 1; g_s.no_text = 1;
        for (int i = 0; i < 2; i++) { knobs(&g_s.deck[i], 256, 128, 128, 128); g_s.deck[i].have &= ~(uint32_t)(VIS_LOOP | VIS_LOADS | VIS_CUES); }
        struct vis_deck *k = &g_s.deck[d]; vis_draw(&g_s, &g_c); memcpy(a, g_c.px, sizeof a); for (int i = 0; i < VIS_W * VIS_H; i++) gone &= a[i] != ink;
        uint32_t col = 294 * 22 / 10, before = big == 2 ? 900 : 20, after = big ? big == 2 ? 900 : 200 : 10; k->have |= VIS_LOOP; k->loop_in = k->pos_smp - before * col; k->loop_out = k->pos_smp + after * col; memcpy(k->loop_name, "LOOP 1/2", 9);
        vis_reset(&g_c); vis_draw(&g_s, &g_c);
        for (int y = y0; y < y1; y++) for (int x = 34; x < 590; x++) if (g_c.px[y * VIS_W + x] == ink && x > (big == 2 ? 33 : 150)) { if (x < lo) lo = x; if (x > hi) hi = x; }
        int in = big == 2 ? 34 : 234 - 20, out = big == 2 ? 589 : 234 + (int)after; if (abs(lo - in) > 3 || abs(hi - out) > 3) { ends = 0; printf("INFO deck %d, loop %d: %d .. %d, wanted %d .. %d\n", d + 1, big, lo, hi, in, out); }
        int n = 0; for (int y = y0; y < y1; y++) for (int x = 36; x < 150; x++) n += g_c.px[y * VIS_W + x] == ink; if (n < 600) { name = 0; printf("INFO name: %d\n", n); }
        own &= same_rows(a, g_c.px, 0, y0) && same_rows(a, g_c.px, y1, VIS_H);
        k->have = (k->have & ~(uint32_t)VIS_LOOP) | VIS_LOADS; vis_reset(&g_c); vis_draw(&g_s, &g_c); n = 0; for (int y = y0; y < y1; y++) for (int x = 34; x < 590; x++) n += x != 234 && g_c.px[y * VIS_W + x] == 0xffff;
        int t = 0; for (int y = y0; y < y1; y++) for (int x = 620; x < 706; x++) t += g_c.px[y * VIS_W + x] == a[y * VIS_W + x]; loads &= n > 150 && t < 86 * 30 - 200 && same_rows(a, g_c.px, 0, y0) && same_rows(a, g_c.px, y1, VIS_H);
    }
    check(ends, "SL1 a loop in the strip: where it begins and ends, also one that is longer than what is seen"); check(name, "SL2 and its length in words");
    check(own && gone, "SL3 on its own deck only, and nothing of it without a loop"); check(loads, "SL4 a deck that loads says LOADING, without the time of the song before");
}
/* SYNC and MASTER in the strip: on their own deck only, before the playhead, the loop's length beside them, the master's BPM amber */
static void strip_says(void)
{
    static uint16_t a[VIS_W * VIS_H]; const uint16_t amber = (uint16_t)(255 >> 3 << 11 | 184 >> 2 << 5 | 40 >> 3), orange = (uint16_t)(255 >> 3 << 11 | 144 >> 2 << 5 | 24 >> 3); int own = 1, ahead = 1, word = 1, bpm = 1, loop = 1, both_on = 1;
    for (int d = 0; d < 2; d++) for (int m = 0; m < 2; m++) {
        const int y0 = VIS_H - VIS_STRIP_H + (d ? 34 : 2), y1 = y0 + 30; int n = 0, l = 0, r = 0;
        both(46, 46, VIS_AURORA, 1000); g_s.strip = 1; g_s.no_text = 1;
        for (int i = 0; i < 2; i++) { knobs(&g_s.deck[i], 256, 128, 128, 128); g_s.deck[i].have &= ~(uint32_t)(VIS_LOOP | VIS_LOADS | VIS_CUES | VIS_SYNC | VIS_MASTER); g_s.deck[i].have |= VIS_BPM; g_s.deck[i].bpm_x100 = 12800; }
        struct vis_deck *k = &g_s.deck[d]; vis_reset(&g_c); vis_draw(&g_s, &g_c); memcpy(a, g_c.px, sizeof a);
        k->have |= m ? VIS_MASTER : VIS_SYNC; vis_reset(&g_c); vis_draw(&g_s, &g_c);
        own &= same_rows(a, g_c.px, 0, y0) && same_rows(a, g_c.px, y1, VIS_H);
        for (int y = y0; y < y1; y++) { ahead &= !memcmp(a + y * VIS_W + 234, g_c.px + y * VIS_W + 234, (TIME_END - 234) * 2); for (int x = 34; x < 234; x++) n += g_c.px[y * VIS_W + x] == (m ? amber : 0xffff); for (int x = TIME_END; x < VIS_W; x++) r += g_c.px[y * VIS_W + x] == amber; }
        word &= n > 500; bpm &= m ? r > 100 : !r;
        static uint16_t w[VIS_W * VIS_H]; memcpy(w, g_c.px, sizeof w); k->have |= VIS_SYNC; if (m) { vis_reset(&g_c); vis_draw(&g_s, &g_c); both_on &= !memcmp(w, g_c.px, sizeof w); }
        k->have |= VIS_LOOP; k->loop_in = k->pos_smp - 100; k->loop_out = k->pos_smp + 20000; memcpy(k->loop_name, "LOOP 1/2", 9); vis_reset(&g_c); vis_draw(&g_s, &g_c);
        for (int y = y0; y < y1; y++) for (int x = 34; x < 230; x++) l += g_c.px[y * VIS_W + x] == orange;
        loop &= l > 600;
    }
    check(word, "SS1 SYNC and MASTER are said in the strip"); check(own && ahead, "SS2 on their own deck only, and nothing that is still to come is covered"); check(bpm, "SS3 the master's BPM is amber, no other one"); check(both_on, "SS4 the master with SYNC on says MASTER"); check(loop, "SS5 the loop's length fits beside them");
}
/* FREEZE goes down in the very picture in which another scene begins (Automatic, or the knob): the one before stays, whatever the two are */
static void freeze_change(void)
{
    static uint16_t was[VIS_W * VIS_H]; int stands = 1; char bad[60] = "";
    for (int a = 1; a < VIS_SCENES; a++) for (int b = 1; b < VIS_SCENES; b++) {
        if (a == b) continue;
        vis_reset(&g_c);
        for (int i = 0; i < 32; i++) {
            if (i == 26) memcpy(was, g_c.px, sizeof was);
            both(46 + i * 0.0207, -1, i < 26 ? a : b, 1000u + (uint32_t)i * 40); g_s.no_text = 1; g_s.fx = i >= 26 && i < 30 ? VIS_FX_FREEZE : 0; vis_draw(&g_s, &g_c);
            if (i == 27 && apart(was, g_c.px) > 6) { stands = 0; snprintf(bad, sizeof bad, " (not: %s to %s, %.1f %%)", vis_scene_name(a), vis_scene_name(b), apart(was, g_c.px)); }
        }
    }
    check(stands, "V7b FREEZE together with a change of picture: the one before stands, from every scene to every other%s", bad);
}
static void vj(void)
{
    static uint16_t plain[VIS_W * VIS_H]; char bad[120] = ""; int ok = 1;
    for (int scene = 1; scene < VIS_SCENES; scene++) {         /* centred knobs and an open fader are what was there before; a cut band is seen */
        double same = 0, cut[4] = { 0, 0, 0, 0 };
        for (int k = 0; k < 5; k++) {
            vis_reset(&g_c); vis_reset(&g_c2);
            for (int i = 0; i < 60; i++) {
                both(46 + i * 0.0207, -1, scene, 1000u + (uint32_t)i * 40); g_s.no_text = 1; vis_draw(&g_s, &g_c);
                knobs(&g_s.deck[0], k == 4 ? 60 : 256, k == 1 ? 0 : 128, k == 2 ? 0 : 128, k == 3 ? 0 : 128); vis_draw(&g_s, &g_c2);
                if (i > 30) *(k ? &cut[k - 1] : &same) += apart(g_c.px, g_c2.px) / 29;
            }
        }
        printf("     %-8s centred %.2f %%, LOW cut %.1f %%, MID cut %.1f %%, HI cut %.1f %%, fader low %.1f %%\n", vis_scene_name(scene), same, cut[0], cut[1], cut[2], cut[3]);
        if (same > 0 || cut[0] < 0.4 || cut[1] < 0.3 || cut[2] < 0.3) { ok = 0; snprintf(bad, sizeof bad, " (not: %s)", vis_scene_name(scene)); }
    }
    check(ok, "V1 centred knobs and an open fader change nothing; a band cut with the EQ is seen in every scene%s", bad);
    int s = 0; vis_reset(&g_c);
    for (int i = 0; i < 140; i++) { both(46 + i * 0.0207, -1, VIS_TERRAIN, 1000u + (uint32_t)i * 40); knobs(&g_s.deck[0], 0, 128, 128, 128); s = vis_draw(&g_s, &g_c); }
    check(s == VIS_IDLE, "V2 a deck plays with its fader down: the night sky");
    vis_reset(&g_c); vis_reset(&g_c2); double warm[2] = { 0, 0 };
    for (int i = 0; i < 60; i++) {
        both(46 + i * 0.0207, 10 + i * 0.0207, VIS_TERRAIN, 1000u + (uint32_t)i * 40); g_s.no_text = 1;
        knobs(&g_s.deck[0], 256, 128, 128, 128); knobs(&g_s.deck[1], 0, 128, 128, 128); vis_draw(&g_s, &g_c);
        knobs(&g_s.deck[0], 0, 128, 128, 128); knobs(&g_s.deck[1], 256, 128, 128, 128); vis_draw(&g_s, &g_c2);
    }
    for (int i = 0; i < VIS_W * VIS_H; i++) { warm[0] += (g_c.px[i] >> 11) - (g_c.px[i] & 31); warm[1] += (g_c2.px[i] >> 11) - (g_c2.px[i] & 31); }
    check(warm[0] < 0 && warm[1] > 0, "V3 both play: the picture has the colour of the deck whose fader is up");

    ok = 1;                                                    /* the strip: nothing above it changes, and it is lit */
    for (int scene = 1; scene < VIS_SCENES; scene++) {
        vis_reset(&g_c); vis_reset(&g_c2);
        for (int i = 0; i < 30; i++) { both(46 + i * 0.0207, 10 + i * 0.0207, scene, 1000u + (uint32_t)i * 40); g_s.no_text = 1; vis_draw(&g_s, &g_c); g_s.strip = 1; vis_draw(&g_s, &g_c2); }
        int stands = scene == VIS_PARTY || scene == VIS_PULSAR || scene == VIS_LIZARD;        /* the crowd, the range and the stage stand on the strip */
        if ((memcmp(g_c.px, g_c2.px, PIC_H * VIS_W * 2) != 0) != stands || light_of(g_c2.px, PIC_H, VIS_H) < 0.03) { ok = 0; printf("     %s: above it %s, light %.3f\n", vis_scene_name(scene), memcmp(g_c.px, g_c2.px, PIC_H * VIS_W * 2) ? "changed" : "same", light_of(g_c2.px, PIC_H, VIS_H)); }
    }
    check(ok, "V4 the strip leaves the picture above it as it is (PARTY, PULSAR and LIZARD stand on it), and both waveforms are in it");
    int a[16], b[16], na, nb, lined = 1, seen = 0, beside = 0;
    for (int i = 0; i < 40; i++) {                             /* deck 2's file is 5 % slower and its pitch 5 % up: in the room the beats are together */
        static struct vis_beat slow[4000]; vis_reset(&g_c); both(46 + i * 0.031, 46 + i * 0.031, VIS_RING, 1000);
        const struct vis_deck *k = &g_s.deck[0]; uint32_t n = k->nbeats < 4000 ? k->nbeats : 4000;
        for (uint32_t j = 0; j < n; j++) { slow[j] = k->beats[j]; slow[j].ms = (uint32_t)((uint64_t)slow[j].ms * 105 / 100); slow[j].in_bar = (uint8_t)(j % 4 + 1); }
        static struct vis_beat own[4000]; for (uint32_t j = 0; j < n; j++) { own[j] = k->beats[j]; own[j].in_bar = (uint8_t)(j % 4 + 1); }
        g_s.deck[1].beats = slow; g_s.deck[1].nbeats = n; g_s.deck[0].beats = own; g_s.deck[0].nbeats = n; g_s.deck[1].pos_smp = (uint32_t)((uint64_t)g_s.deck[0].pos_smp * 105 / 100);
        for (int d = 0; d < 2; d++) knobs(&g_s.deck[d], 256, 128, 128, 128);
        g_s.deck[1].pitch_x100 = 500; g_s.strip = 1; g_s.no_text = 1; vis_draw(&g_s, &g_c);
        na = marks(&g_c, PIC_H + 17 - 14, a, 16); nb = marks(&g_c, PIC_H + 17 + 32 - 14, b, 16);
        if (na != nb && abs(na - nb) > 1) lined = 0;
        for (int j = 0; j < na; j++) { int near = 0; for (int l = 0; l < nb; l++) near |= abs(a[j] - b[l]) <= 1 ? 1 + (a[j] == b[l]) : 0; if (a[j] > 40 && a[j] < 628) { if (!near) lined = 0; beside += near == 1; } seen++; }
    }
    if (beside * 20 > seen) lined = 0;                         /* a beat is in whole ms: now and then the two are rounded to columns side by side */
    check(lined && seen > 60, "V5 beats that are together in the room are under each other in the strip, whatever the pitch (%d bar lines, %d a column beside)", seen, beside);

    /* a deck that is cued: four times as wide, its cue points marked in their colours, and one scale again when it plays */
    int gap[2] = { 0, 0 }, flag = 0, plainly = 0;
    vis_reset(&g_c);
    for (int i = 0; i < 90; i++) {
        static struct vis_cue q[2]; int stands = i < 45;
        both(46 + (i % 45) * 0.0207, 46.1, VIS_RING, 1000u + (uint32_t)i * 40); g_s.strip = 1; g_s.no_text = 1;
        struct vis_deck *k = &g_s.deck[1]; k->playing = !stands; knobs(&g_s.deck[0], 256, 128, 128, 128); knobs(k, 256, 128, 128, 128);
        static struct vis_beat own[4000]; uint32_t n = k->nbeats < 4000 ? k->nbeats : 4000;
        for (uint32_t j = 0; j < n; j++) { own[j] = k->beats[j]; own[j].in_bar = 1; }
        k->beats = own; k->nbeats = n;
        q[0] = (struct vis_cue){ k->pos_smp + 8000, { 255, 0, 255 }, 1 }; q[1] = (struct vis_cue){ k->pos_smp - 8000, { 0, 255, 0 }, 0 }; k->cues = q; k->ncues = 2; k->have |= VIS_CUES;
        vis_draw(&g_s, &g_c);
        if (i != 44 && i != 89) continue;
        int m = marks(&g_c, PIC_H + 17 + 32 + 14, b, 16); if (m > 1) gap[!stands] = b[1] - b[0];
        for (int x = 34; x < 590; x++) { uint16_t c = g_c.px[(PIC_H + 17 + 32 - 13) * VIS_W + x]; flag += (c & 0xf81f) == c && (c >> 11) > 24 && (c & 31) > 24; plainly += (c & 0x7e0) == c && (c >> 5) > 48; }
    }
    check(gap[0] > gap[1] * 7 / 2 && gap[0] < gap[1] * 9 / 2 && gap[1] > 10, "V9 a deck that stands still is shown four times as wide (a beat is %d columns, %d when it plays)", gap[0], gap[1]);
    check(flag == 12 && plainly == 12, "V10 its cue points are there: a flag in the hot cue's own colour, the other one plain (%d, %d)", flag, plainly);
    {   /* Automix's mark: a dashed white line with a hollow flag, on the very column a cue there would have, and nothing else changes */
        static uint16_t none[VIS_W * VIS_H], cue[VIS_W * VIS_H]; static struct vis_cue q; int at = -1, whole = 0, dashes = 0, ours = 0, beside = 0;
        for (int how = 0; how < 3; how++) {
            vis_reset(&g_c); both(46, 46.1, VIS_RING, 1000); g_s.strip = 1; g_s.no_text = 1; struct vis_deck *k = &g_s.deck[1]; k->playing = 1; knobs(k, 256, 128, 128, 128); k->ncues = 0; k->have |= VIS_CUES;
            q = (struct vis_cue){ k->pos_smp + 90000, { 255, 255, 255 }, how == 1 ? 0 : VIS_CUE_PLAN }; if (how) { k->cues = &q; k->ncues = 1; }
            vis_draw(&g_s, &g_c); if (how < 2) memcpy(how ? cue : none, g_c.px, sizeof none);
        }
        int mid = PIC_H + 17 + 32;
        for (int x = 34; x < 590 && at < 0; x++) { int n = 0; for (int y = -13; y <= 13; y++) n += cue[(mid + y) * VIS_W + x] == 0xffff && none[(mid + y) * VIS_W + x] != 0xffff; if (n > 20) at = x; }
        for (int y = -13; at >= 0 && y <= 13; y++) { whole += cue[(mid + y) * VIS_W + at] == 0xffff; dashes += g_c.px[(mid + y) * VIS_W + at] == 0xffff; ours += g_c.px[(mid + y) * VIS_W + at + 6] == 0xffff; }
        for (int i = 0; i < VIS_W * VIS_H; i++) beside += g_c.px[i] != none[i] && (i % VIS_W < at - 1 || i % VIS_W > at + 7 || i / VIS_W < mid - 13 || i / VIS_W > mid + 13);
        check(at > 0 && whole == 27 && dashes >= 18 && dashes <= 23 && ours >= 7 && !beside, "V10b Automix's mark: dashed, with a hollow flag, on the column of a cue at that place, nothing else is touched (%d of 27 rows, %d beside)", dashes, beside);
    }

    int trace = 0, sym = 1, still = 1, differ = 1;
    for (int scene = 1; scene < VIS_SCENES; scene++)
        for (int fx = 1; fx < 16; fx++) {
            vis_reset(&g_c); vis_reset(&g_c2); double most = 0;
            for (int i = 0; i < 45; i++) {
                both(46 + i * 0.0207, -1, scene, 1000u + (uint32_t)i * 40); g_s.no_text = 1; vis_draw(&g_s, &g_c);
                int on = i >= 15 && i < 25; g_s.fx = on ? (uint8_t)fx : 0; if (i == 24) memcpy(plain, g_c2.px, sizeof plain);
                vis_draw(&g_s, &g_c2);
                if (on) { double x = apart(g_c.px, g_c2.px); if (x > most) most = x; }
                if (i == 24 && fx == VIS_FX_FREEZE && apart(plain, g_c2.px) > 0.4) still = 0;
                if (i == 24 && fx == VIS_FX_MIRROR) {
                    const struct vis_priv *p = vis_p(&g_c2);
                    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) if (p->pic[y * LW + x] != p->pic[y * LW + LW - 1 - x] || p->pic[y * LW + x] != p->pic[(LH - 1 - y) * LW + x]) sym = 0;
                }
                if (i >= 26 && !(fx & VIS_FX_FREEZE) && (vis_is_lite(scene) ? memcmp(&vis_p(&g_c)->l.b, &vis_p(&g_c2)->l.b, sizeof vis_p(&g_c)->l.b) || !vis_p(&g_c2)->l.only : memcmp(vis_p(&g_c)->fb[vis_p(&g_c)->cur], vis_p(&g_c2)->fb[vis_p(&g_c2)->cur], sizeof(px_t) * LW * LH))) trace++;
            }
            if (most < 0.3) { differ = 0; printf("     %s fx %d only %.2f %%\n", vis_scene_name(scene), fx, most); }
        }
    check(differ, "V6 every pad, and every mix of pads, is seen in every scene");
    check(sym && still, "V7 MIRROR is the same left and right, top and bottom; FREEZE stands still");
    check(!trace, "V8 a pad let go leaves nothing behind in any scene (%d pictures differ)", trace);
}

/* The Lizard button: LIZARD for as long as it sounds, then the picture from before, the same one, also on AUTO and while nobody plays */
/* DJing in VJ View: the decks lie over the lower rows, so the picture's middle goes up, and what is under them is not made */
static void lower(void)
{
    static struct vis_canvas full; int same = 1, left = 1, light = 1;
    for (int s = VIS_AURORA; s < VIS_SCENES; s++) for (int below_ = 160; below_ <= 240; below_ += 80) {
        int up = below_ / 2, rows = VIS_H - below_; vis_reset(&g_c); vis_reset(&full);
        for (int i = 0; i < 24; i++) {
            both(42 + i * 0.05, i < 12 ? -1 : 10 + i * 0.05, s, 1000u + (uint32_t)i * 45); g_s.no_text = 1; g_s.strip = 0; g_s.fx = i > 18 ? VIS_FX_MIRROR : 0;
            g_s.under = 0; vis_draw(&g_s, &full); for (int k = rows * VIS_W; k < VIS_W * VIS_H; k++) g_c.px[k] = 0x4321;
            g_s.under = (uint16_t)below_; vis_draw(&g_s, &g_c); g_s.under = 0;
            if (memcmp(g_c.px, full.px + up * VIS_W, (size_t)rows * VIS_W * 2)) same = 0;
            for (int k = rows * VIS_W; k < VIS_W * VIS_H; k++) if (g_c.px[k] != 0x4321) { left = 0; break; }
            if (g_c.light_q16 != full.light_q16 || g_c.gain_q8 != full.gain_q8) light = 0;
        }
        if (!same || !left) { printf("INFO %s, %d rows\n", vis_scene_name(s), below_); break; }
    }
    check(same, "with decks under it every picture is its own middle, pixel for pixel"); check(left, "and their rows are left alone"); check(light, "the guard against flashes sees the whole picture all the same");
    both(42, 10, VIS_AURORA, 1000); g_s.no_text = g_s.strip = g_s.fx = 0;
}
/* Rows of the picture in other memory, for the graphics chip (vis_canvas.far): the same picture dot for dot, and the canvas has nothing written in those rows */
static int s_top(const struct vis_state *s) { return s->hint || s->rate || s->deck[0].alarm || s->deck[1].alarm; }
static void far_rows(void)
{
    static struct vis_canvas plain; static uint16_t away[VIS_W * VIS_H + VIS_W]; int same = 1, clean = 1, fits = 1, went = 0, all = 0, tops = 0;
    static const uint16_t UNDER[] = { 0, 0, 0, 160, 240 }; char bad[100] = "";
    vis_reset(&g_c); vis_reset(&plain); uint32_t now = 1000;
    for (int i = 0; i < 1560 && same && clean; i++) {
        static int scene, how; if (!(i % 13)) { scene = i / 13 % (VIS_CLIP + 1); how = (int)rnd(); }
        both(scene == VIS_IDLE ? -1 : 42 + i * 0.05, how & 1 ? 10 + i * 0.05 : -1, scene, now += below(8) ? 45 : 700);
        g_s.under = UNDER[(how >> 1 & 1023) % 5]; g_s.no_text = (uint8_t)(g_s.under || !(how >> 12 & 3)); g_s.strip = (uint8_t)(g_s.under ? 0 : (how >> 14 & 3) % 3); g_s.foot = (uint8_t)(g_s.under || how >> 16 & 1 ? 0 : 22);
        g_s.fx = (uint8_t)(how >> 17 & 3 ? 0 : how >> 19 & 15); g_s.tight = (uint8_t)(how >> 23 & 1); g_s.shout = !(how >> 24 & 31);
        if (!below(9)) { g_s.hint = 200; g_s.hint_text = "TURN: picture"; } if (!below(9)) g_s.rate = 12; if (!below(9)) g_s.deck[below(2)].alarm = "LOW";
        if (scene == VIS_CLIP) g_s.clip_says = how & 4 ? "NO CLIP" : NULL;
        vis_draw(&g_s, &plain);
        for (int k = 0; k < VIS_W * VIS_H; k++) g_c.px[k] = 0x4321;
        for (int k = 0; k < VIS_W * VIS_H + VIS_W; k++) away[k] = 0x1234;
        g_c.far = away; vis_draw(&g_s, &g_c); g_c.far = NULL; const int f = g_c.far_from, n = g_c.far_to, shown = g_s.under ? VIS_H - g_s.under : VIS_H; all++; went += n > 0;
        if (f < 0 || f > n || n > VIS_H || n % 15 || f % 15 || (n && n - f < 180) || (n && s_top(&g_s) && !f)) { fits = 0; break; }
        tops += n && f;
        if (memcmp(away + f * VIS_W, plain.px + f * VIS_W, (size_t)(n - f) * VIS_W * 2) || memcmp(g_c.px, plain.px, (size_t)f * VIS_W * 2) || (shown > n && memcmp(g_c.px + n * VIS_W, plain.px + n * VIS_W, (size_t)(shown - n) * VIS_W * 2))) same = 0;
        for (int k = 0; k < f * VIS_W; k++) if (away[k] != 0x1234) clean = 0;
        for (int k = f * VIS_W; k < n * VIS_W; k++) if (g_c.px[k] != 0x4321) clean = 0;
        for (int k = n * VIS_W; k < VIS_W * VIS_H + VIS_W; k++) if (away[k] != 0x1234) clean = 0;
        if (!same || !clean) snprintf(bad, sizeof bad, " (%s, rows %d to %d, picture %d)", vis_scene_name(scene), f, n, i);
    }
    check(same, "F1 with its upper rows in the chip's memory every picture is the same, dot for dot%s", bad);
    check(clean, "F2 and those rows are written there and nowhere else, and no others there%s", bad);
    check(fits, "F3 whole pieces of 15 rows, 180 or more"); check(tops > 100, "F4 %d of them below a hint, an alarm or the rate at the top", tops);
    check(went * 3 > all, "F5 %d of %d pictures went that way", went, all);
    memset(&g_s, 0, sizeof g_s);
}
static void shouts(void)
{
    int at_once = 1, back = 1, flash = 0; char bad[80] = "";
    for (int scene = 0; scene <= VIS_SCENES; scene++) {
        int plays = scene < VIS_SCENES, was = 0, look = 0, seen = 0; vis_reset(&g_c); fl_start(&g_f);
        for (int i = 0; i < 250; i++) {                        /* a press every 0.6 s, 25 pictures a second; the sound is 0.56 s long */
            both(plays ? 40 + i * 0.0207 : -1, -1, plays ? scene : VIS_AUTO, 1000u + (uint32_t)i * 40); g_s.no_text = 1;
            int on = i >= 40 && i < 200 && (i - 40) % 15 < 14; if (i == 39) { was = vis_p(&g_c)->scene; look = vis_p(&g_c)->variant; }
            g_s.shout = (uint8_t)on; int now = vis_draw(&g_s, &g_c); fl_picture(&g_f, g_c.px, (float)i / 25);
            if (on && now != VIS_LIZARD) at_once = 0;
            if (i >= 40 && !on && i < 201) { seen++; if (now != was || vis_p(&g_c)->variant != look) { back = 0; snprintf(bad, sizeof bad, " (not: %s)", vis_scene_name(scene)); } }
        }
        if (seen < 10 || vis_p(&g_c)->back) back = 0;
        if (g_f.most > flash) flash = g_f.most;
        if (g_f.most_red > flash) flash = g_f.most_red;
    }
    check(at_once, "SH1 a press shows LIZARD with the very next picture, whatever is on");
    check(back, "SH2 when the sound is over the picture from before is back, with its own look%s", bad);
    check(flash <= 3, "SH3 pressed again and again: at most %d flashes in any second", flash);
}

int main(int argc, char **argv)
{
    dm_both(g_t);
    if (argc > 1 && !strcmp(argv[1], "hash")) {
        for (int s = 0; s <= VIS_SCENES; s++) {
            uint32_t h = 0; vis_reset(&g_c);
            for (int i = 0; i < 90; i++) { both(s == VIS_IDLE ? -1 : 42 + i * 0.05, s == VIS_IDLE || i < 40 ? -1 : 10 + i * 0.05, s, 1000u + (uint32_t)i * 45); vis_draw(&g_s, &g_c); h = h * 31 + hash_of(&g_c); }
            printf("%s %08x\n", vis_scene_name(s), h);
        }
        return 0;
    }
    const char *only = argc > 1 ? argv[1] : "";                /* flash: that part alone; safe <n>: the rest, with n pictures of garbage */
    if (strcmp(only, "flash")) { garbage(argc > 2 ? atoi(argv[2]) : 3000); missing(); alarms(); music(); again(); drops(); freeze_change(); vj(); track_end(); strip_loop(); strip_own(); strip_says(); shouts(); lower(); far_rows(); }
    if (strcmp(only, "safe")) flashes();
    printf("%s (%d checks, %d failed)\n", g_fail ? "RESULT FAIL" : "RESULT ALL_PASS", g_pass + g_fail, g_fail);
    return g_fail != 0;
}
