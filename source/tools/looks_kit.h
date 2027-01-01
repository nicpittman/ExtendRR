/* looks_kit.h -- made-up songs, numbers and a picture file for tools/looks_double.c and tools/looks_radio.c. For stills only: not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef LOOKS_KIT_H
#define LOOKS_KIT_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/cdjview/cdjview_int.h"
#include "../src/mods/cdjview/cdjview_upright.h"

enum { LK_SECS = 400, LK_N = LK_SECS * 150, LK_BEATS = 900, LK_SONGS = 5 };
struct lk_song { uint8_t b[LK_N * 3]; struct cdjv_beat beat[LK_BEATS]; struct cdjv_cue cue[16]; uint32_t beat_us, first; struct cdjv_deck k; };
static struct lk_song lk[LK_SONGS];
static uint32_t lk_seed;
static uint32_t lk_rnd(uint32_t n) { lk_seed = lk_seed * 1664525u + 1013904223u; return (lk_seed >> 8) % n; }
static uint32_t lk_smp(const struct lk_song *t, double beat) { return (uint32_t)((t->first + beat * t->beat_us / 1000.0) * 44.1); }

/* kind: which parts have what, so that no two songs look alike. own, now: BPM x 100 of the song and as it plays */
static void lk_make(int n, int kind, uint32_t own, uint32_t now, int secs, const char *title, const char *artist, const char *key)
{
    static const char *const PART[] = { "iFFbFFbo", "iffBFFFo", "iFbfFFfo", "ifFFbFFo", "iFbFFFoo", "iifbBFFo" };          /* i intro, f bass, F all, b break, B build, o out */
    struct lk_song *t = &lk[n]; struct cdjv_deck *k = &t->k; memset(t, 0, sizeof *t);
    lk_seed = 17u + (uint32_t)n * 97u; t->first = 60 + (uint32_t)n * 30; t->beat_us = (uint32_t)(6000000000ull / own);
    uint32_t beats = (uint32_t)(secs * 1000 - t->first) / (t->beat_us / 1000), norm = 0; if (beats > LK_BEATS) beats = LK_BEATS;
    for (uint32_t i = 0; i < beats; i++) { t->beat[i].ms = t->first + (uint32_t)((uint64_t)i * t->beat_us / 1000); t->beat[i].in_bar = (uint8_t)(i % 4 + 1); }
    for (int e = 0; e < secs * 150; e++) {
        int64_t us = (int64_t)e * 1000000 / 150 - (int64_t)t->first * 1000; if (us < 0) continue;
        uint32_t beat = (uint32_t)(us / t->beat_us), in = (uint32_t)(us % t->beat_us * 256 / t->beat_us), at = beat * 8 / (beats ? beats : 1); char p = PART[kind][at > 7 ? 7 : at];
        int kick = p != 'b' && p != 'B', bass = p == 'f' || p == 'F', hats = p != 'b', lead = p == 'F' || p == 'b' || p == 'B';
        uint32_t low = kick && in < 90 ? 118 - in : 0, mid = 0, high = 0, off = (in + 128) % 256;
        if (bass) { low += kind & 1 ? (in % 128 < 70 ? 34 - in % 128 / 4 : 8) : off < 130 ? 46 - off / 4 : 10; mid += 12; }
        if (hats) { high += off < 40 ? 44 - off : 0; high += in % 64 < 16 ? 16 - in % 64 : 0; }
        if (beat % 2 && kick && in < 60) { mid += 58 - in / 2; high += 34 - in / 2; }
        if (lead) mid += 24 + (beat * (7 + (uint32_t)kind) + in / 64 * 5) % 5 * 7;
        uint8_t *b = t->b + e * 3;
        b[0] = (uint8_t)(low + (low ? lk_rnd(9) : 0)); b[1] = (uint8_t)(mid + (mid ? lk_rnd(9) : 0)); b[2] = (uint8_t)(high + (high ? lk_rnd(5) : 0));
        uint32_t sum = (uint32_t)b[0] + b[1] + b[2]; if (sum > norm) norm = sum;
    }
    k->have = CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_BPM | CDJV_PITCH | CDJV_KEY | CDJV_TITLE | CDJV_ARTIST | CDJV_GRID | CDJV_WAVE | CDJV_PLAY | CDJV_SLIP | CDJV_LOOP | CDJV_HOT | CDJV_HOT_COLOR | CDJV_CUE | CDJV_MEM | CDJV_SOURCE | CDJV_MIX | CDJV_RANGE | CDJV_MASTER | CDJV_SYNC | CDJV_QUANTIZE | CDJV_MTEMPO;
    k->load_gen = (uint32_t)n + 1; k->loaded = k->playing = 1; k->range = 10; k->quantize = k->master_tempo = 1; k->total_ms = (uint32_t)secs * 1000; k->level = 256; k->low = k->mid = k->high = 128;
    k->bands = t->b; k->band_count = (uint32_t)secs * 150; k->band_norm = norm; k->beats = t->beat; k->nbeats = beats; k->cues = t->cue;
    k->bpm_own_x100 = own; k->bpm_x100 = now; k->pitch_x100 = (int32_t)lrint((now * 10000.0 / own) - 10000); k->title = title; k->artist = artist; snprintf(k->key, sizeof k->key, "%s", key); strcpy(k->source, "USB1");
}
static void lk_at(int n, double beat) { struct cdjv_deck *k = &lk[n].k; k->pos_smp = lk_smp(&lk[n], beat); k->elapsed_ms = (uint32_t)((uint64_t)k->pos_smp * 10 / 441); }
static void lk_cue(int n, int kind, int index, double beat)
{
    static const uint8_t C[4][3] = { { 80, 230, 110 }, { 70, 190, 255 }, { 255, 210, 60 }, { 255, 110, 190 } };
    struct lk_song *t = &lk[n]; struct cdjv_cue *q = &t->cue[t->k.ncues++]; memset(q, 0, sizeof *q);
    q->smp = lk_smp(t, beat); q->kind = (uint8_t)kind; q->index = (uint8_t)index; memcpy(q->rgb, C[index & 3], 3);
}
/* the zoom's step: so many bars in a lane w columns long, by cdjview_zoom.c's own rule */
static void lk_zoom(struct cdjv_state *s, unsigned w, unsigned bars, uint32_t bpm)
{
    s->bar_px = (uint16_t)(w >= 32 * bars ? (w + 2 * bars) / (4 * bars) * 4 : (2 * w + bars) / (2 * bars)); s->bar_bpm = bpm;
    s->zoom_q8 = (uint16_t)((uint64_t)3600000 * 256 / ((uint64_t)bpm * s->bar_px)); s->share = lane_share(s, 0);
}
static int lk_save(const char *dir, const char *name, const uint16_t *px)
{
    char p[600]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); return 1; }
    fprintf(f, "P6\n800 480\n255\n");
    for (int i = 0; i < CDJV_W * CDJV_H; i++) { uint8_t o[3] = { (uint8_t)((px[i] >> 11) * 255 / 31), (uint8_t)((px[i] >> 5 & 63) * 255 / 63), (uint8_t)((px[i] & 31) * 255 / 31) }; fwrite(o, 1, 3, f); }
    return fclose(f) != 0;
}
#endif
