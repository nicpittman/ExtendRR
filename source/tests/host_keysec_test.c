/* host_keysec_test.c -- ExtendRR: host test of the key sections (src/mods/phrases/keysec.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The songs are made in code (keysongs.h): what plays in each bar is known, so a name is right, wrong or missing. The limits
 * below are what the rule reached with them and a little more room. Then odd data in buffers of exactly their size, memory
 * that runs out at each place, and the longest song.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static int g_left = -1;                                        /* so many more blocks of memory; -1 = no end */
static long g_open;
static void *t_alloc(size_t n, size_t size, int zero)
{
    if (!g_left) return NULL;
    if (g_left > 0) g_left--;
    void *p = zero ? calloc(n, size) : malloc(n * size); g_open += p != NULL;
    return p;
}
static void t_free(void *p) { g_open -= p != NULL; free(p); }
#define malloc(n)    t_alloc(1, n, 0)
#define calloc(n, s) t_alloc(n, s, 1)
#define free(p)      t_free(p)
#include "../src/mods/phrases/keysec.c"
#undef malloc
#undef calloc
#undef free
#include "keysongs_list.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
static uint32_t below(uint32_t n) { return n ? ks_rnd() % n : 0; }

/* what every answer must be, whatever went in: edges and small edges rise, lie inside, and are rekordbox's own or at most most beats beside one:
 * 8 = 2 bars, 11 when they need not begin on a bar (then the nearest bar counts) */
static int sound(const struct xrr_phrases *raw, const struct xrr_phrases *o, uint32_t beats, int most)
{
    if (o->n < 1 || o->end != raw->end || o->n + o->ticks > raw->n || o->p[0].beat != raw->p[0].beat) return 0;
    for (int part = 0; part < 2; part++) for (int i = part ? o->n : 0; i < (part ? o->n + o->ticks : o->n); i++) {
        int near = 99999; for (int j = 0; j < raw->n; j++) { int far = abs(raw->p[j].beat - o->p[i].beat); if (far < near) near = far; }
        if (near > most || o->p[i].beat >= o->end || o->p[i].beat >= beats || o->p[i].kind >= PHR_KINDS) return 0;
        if (!part && o->p[i].kind && o->p[i].kind != PHR_INTRO && o->p[i].kind != PHR_OUTRO && o->p[i].kind < PHR_FULL) return 0;
        if (i > (part ? o->n : 0) && o->p[i].beat <= o->p[i - 1].beat) return 0;
        if (!part && i && o->p[i].kind && o->p[i].kind == o->p[i - 1].kind) return 0;          /* neighbours of one kind are one section */
    }
    return 1;
}

static void test_songs(void)
{
    int right = 0, wrong = 0, none = 0, bars[3] = { 0, 0, 0 }, all = 0, fine = 1, exact[2] = { 0, 0 }, true_edges = 0, more = 0, swapped = 0;
    for (int i = 0; i < KS_SONGS; i++) {
        struct ks_data d; ks_make(&KS_LIST[i], &d, (uint32_t)i + 1); int lead = KS_LIST[i].lead_in;
        struct xrr_phrases *o = key_sections(d.raw, d.grid, d.beats, d.bands, d.count, NULL);
        if (!o) { fine = 0; ks_free(&d); continue; }
        if (!sound(d.raw, o, d.beats, 8)) { fine = 0; printf("INFO %s: not sound\n", KS_LIST[i].name); }
        more += o->n > d.raw->n;
        for (int e = 0; e < o->n; e++) {
            unsigned a = (unsigned)(o->p[e].beat - lead) / 4, z = e + 1 < o->n ? (unsigned)(o->p[e + 1].beat - lead) / 4 : d.bars; int h[PHR_KINDS] = { 0 }, best = 0, k = o->p[e].kind;
            for (unsigned b = a; b < z && b < d.bars; b++) { h[d.truth[b]]++; bars[!k ? 2 : k != d.truth[b]]++; }
            for (int q = 0; q < PHR_KINDS; q++) if (h[q] > h[best]) best = q;
            all++; if (!k) none++; else if (k == best) right++; else { wrong++; swapped += (k == PHR_FULL) != (best == PHR_FULL) && (k == PHR_BREAK || best == PHR_BREAK); }
        }
        for (unsigned e = 1; e < d.edges; e++) {
            true_edges++;
            for (int w = 0; w < 2; w++) { const struct xrr_phrases *l = w ? o : d.raw; for (int q = 0; q < l->n; q++) if ((unsigned)(l->p[q].beat - lead) / 4 == d.edge[e]) { exact[w]++; break; } }
        }
        t_free(o); ks_free(&d);
    }
    printf("INFO %d songs, %d sections: %d right, %d wrong, %d without a name; bars %d / %d / %d; of %d true changes rekordbox's edges hit %d, the key sections %d\n", KS_SONGS, all, right, wrong, none, bars[0], bars[1], bars[2], true_edges, exact[0], exact[1]);
    CHECK(fine, "each song has an answer, and each edge is one of rekordbox's or at most 2 bars beside one");
    CHECK(wrong * 100 <= all * 5, "at most 5 of 100 sections have a wrong name");
    CHECK(right * 100 >= all * 55, "at least 55 of 100 have the right one, the others none");
    CHECK(bars[1] * 100 <= (bars[0] + bars[1] + bars[2]) * 8, "at most 8 of 100 bars are under a wrong name");
    CHECK(swapped <= 4, "BREAK where it is full, or FULL where it is a break: hardly ever (%d)", swapped);
    CHECK(exact[1] * 100 >= exact[0] * 130 && exact[1] * 100 >= true_edges * 85, "more of the true changes have their edge on the bar than with rekordbox's own");
    CHECK(!more, "never more sections than rekordbox has");
}

/* a grid and phrases with every fault that a file can have: buffers of exactly their size */
static void test_odd(void)
{
    int good = 1, some = 0; ks_seed = 77;
    for (int r = 0; r < 4000; r++) {
        uint32_t beats = 1 + below(r % 7 ? 300 : 3), n = 1 + below(r % 5 ? 20 : 200), count = below(r % 3 ? 30000 : 40), ms = below(2000);
        uint32_t *grid = malloc(beats * sizeof *grid); uint8_t *bands = malloc(count * 3 + !count); struct xrr_phrases *raw = malloc(sizeof *raw + n * sizeof raw->p[0]);
        for (uint32_t i = 0; i < beats; i++) { grid[i] = ms << 3 | (r % 4 ? i % 4 + 1 : below(8)); ms = r % 11 ? ms + 200 + below(700) : ks_rnd() >> 3; }
        int how = (int)below(5); for (uint32_t i = 0; i < count * 3; i++) bands[i] = (uint8_t)(how == 0 ? 0 : how == 1 ? 127 : how == 2 ? ks_rnd() : how == 3 ? ks_rnd() & 127 : (i / 9000 % 2) * 90 + ks_rnd() % 9);
        uint32_t at = below(4), k = 0; for (; k < n && at < beats; k++) { raw->p[k] = (struct xrr_phrase){ (uint16_t)at, (uint16_t)(1 + below(7)) }; at += 1 + below(r % 2 ? 40 : 3); }
        raw->n = (uint16_t)k; raw->end = (uint16_t)(at < beats ? at : beats); raw->ticks = raw->none = 0;
        if (k) { struct key_info info; struct xrr_phrases *o = key_sections(raw, grid, beats, bands, count, &info); if (o) { some++; if (!sound(raw, o, beats, 11)) good = 0; t_free(o); } }
        free(grid); free(bands); free(raw);
    }
    CHECK(good && some > 1000, "4000 odd grids, phrases and waveforms: %d answers, all sound, nothing read outside", some);
    struct xrr_phrases *one = malloc(sizeof *one + sizeof one->p[0]); *one = (struct xrr_phrases){ .n = 1, .end = 4 }; one->p[0] = (struct xrr_phrase){ 0, PHR_UP };
    uint32_t g[4] = { 1, 4001, 8001, 12001 }; uint8_t w[3] = { 9, 9, 9 }; int gone = 1; struct xrr_phrases *o;
    o = key_sections(one, NULL, 0, w, 1, NULL); gone &= !o || o->p[0].kind == 0; t_free(o);
    o = key_sections(one, g, 4, NULL, 0, NULL); gone &= !o || o->p[0].kind == 0; t_free(o);
    free(one); CHECK(gone, "no grid or no waveform: no names");
}

static void test_memory(void)
{
    struct ks_data d; ks_make(&KS_LIST[0], &d, 1); long before = g_open; int none = 0, tries = 0;
    for (g_left = 0; ; ) { int had = g_left = tries; struct xrr_phrases *o = key_sections(d.raw, d.grid, d.beats, d.bands, d.count, NULL); int done = o && g_left > 0; (void)had; if (!o) none++; else { t_free(o); } g_left = -1; if (g_open != before) break; if (done || ++tries > 20) break; }
    CHECK(none > 0 && tries <= 20 && g_open == before, "memory that runs out at each of %d places: no answer, and nothing stays behind", none);
    ks_free(&d);
}

/* 7 minutes at 128: 900 beats, 63,000 entries */
SONG(seven, {IN_,32,F4,0,5}, {FU,48,F4,B_OFF,7,6}, {BR,24,0,0,4,0,7}, {BU,8,0,0,5,0,7,0,0,8,9}, {FU,64,F4,B_OFF,7,6,3}, {BR,16,0,0,0,0,6}, {FU,17,F4,B_OFF,7,6}, {OU,16,F4,0,6});
static void test_long(void)
{
    static const struct ks_song S = { "seven", 1280, 10, 0, seven, (int)(sizeof seven / sizeof *seven) }; struct ks_data d; ks_make(&S, &d, 5);
    struct xrr_phrases *o = NULL; struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < 50; i++) { t_free(o); o = key_sections(d.raw, d.grid, d.beats, d.bands, d.count, NULL); }
    clock_gettime(CLOCK_MONOTONIC, &b); long us = (long)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000) / 50;
    CHECK(o && d.beats >= 900 && d.count >= 60000 && sound(d.raw, o, d.beats, 8) && us < 50000, "a song of %u beats and %u entries: %ld us here", (unsigned)d.beats, (unsigned)d.count, us);
    t_free(o); ks_free(&d);
}

int main(void)
{
    test_songs(); test_odd(); test_memory(); test_long();
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
