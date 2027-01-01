/* deck3_preview.c -- pictures of the screens of deck 3 (src/mods/deckc) with made-up songs, as PPM files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For judging the layout on a computer. From source/: sh tools/deck3_preview.sh <folder> [stock.ppm]
 * stock.ppm: an 800 x 480 picture of the stock screen to lay the strip on. Songs, names and numbers are invented here.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/deckc/dc_mixer.h"
#include "../src/mods/deckc/dc_strip.h"
#include "../src/mods/deckc/dc_teach.h"
#include "../src/mods/deckc/dc_face.h"

enum { LEN = 372, N = LEN * 150, BEATS = 800 };
static struct { uint8_t b[N * 3]; struct cdjv_beat beat[BEATS]; struct cdjv_cue cue[4]; } g[3];
static struct cdjv_state s; static struct cdjv_deck three; static struct cdjv_canvas c; static struct desk k; static const char *g_dir;
static void save(const char *name, const uint16_t *px)
{
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", g_dir, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(1); }
    fprintf(f, "P6\n800 480\n255\n");
    for (int i = 0; i < 800 * 480; i++) { uint8_t o[3] = { (uint8_t)((px[i] >> 11) * 255 / 31), (uint8_t)((px[i] >> 5 & 63) * 255 / 63), (uint8_t)((px[i] & 31) * 255 / 31) }; fwrite(o, 1, 3, f); }
    fclose(f);
}
static void song(struct cdjv_deck *d, int n, const char *title, const char *artist, const char *key, int kind)
{
    const double beat = 60 / 126.5; unsigned r = 7u + (unsigned)n * 977u;
    memset(d, 0, sizeof *d);
    for (int i = 0; i < N; i++) {
        double t = i / 150.0, b = fmod(t, beat) / beat, bar = t / beat / 4; int part = (int)(bar / 16) % 6; r = r * 1103515245u + 12345u; double no = (r >> 16 & 255) / 255.0;
        double low = part == 0 || part == 3 ? 4 : 92 * exp(-b * (kind == 2 ? 3 : 6)), mid = (part == 0 ? 16 : 34) * (.5 + .5 * no) * (kind == 1 ? .5 + .5 * sin(bar * 6.283) * sin(bar * 6.283) : exp(-fmod(b + .5, 1) * 2)), hi = 26 * exp(-fmod(b * 2 + (kind ? 1 : 0), 2) / 2 * 9) * (.6 + .4 * no);
        g[n].b[i * 3] = (uint8_t)low; g[n].b[i * 3 + 1] = (uint8_t)mid; g[n].b[i * 3 + 2] = (uint8_t)hi;
    }
    for (int i = 0; i < BEATS; i++) g[n].beat[i] = (struct cdjv_beat){ .ms = (uint32_t)(i * beat * 1000), .in_bar = (uint8_t)(1 + i % 4) };
    d->have = CDJV_TITLE | CDJV_ARTIST | CDJV_PLAY | CDJV_PITCH | CDJV_BPM | CDJV_KEY | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_WAVE | CDJV_GRID | CDJV_HOT | CDJV_HOT_COLOR | CDJV_CUE | CDJV_MIX;
    d->loaded = d->playing = 1; d->title = title; d->artist = artist; snprintf(d->key, sizeof d->key, "%s", key); d->load_gen = (uint32_t)n + 1;
    d->total_ms = LEN * 1000; d->bpm_x100 = 12650; d->bands = g[n].b; d->band_count = N; d->band_norm = 104; d->beats = g[n].beat; d->nbeats = BEATS - 20; d->level = 256; d->low = d->mid = d->high = 128;
    g[n].cue[0] = (struct cdjv_cue){ .smp = (uint32_t)(64 * beat * 44100), .kind = CDJV_CUE_HOT, .index = 0, .rgb = { 72, 224, 96 } }; g[n].cue[1] = (struct cdjv_cue){ .smp = (uint32_t)(192 * beat * 44100), .kind = CDJV_CUE_HOT, .index = 1, .rgb = { 255, 160, 32 } };
    d->cues = g[n].cue; d->ncues = 2;
}
static void at(struct cdjv_deck *d, int beats, double off) { double t = (beats + off) * 60 / 126.5; d->pos_smp = (uint32_t)(t * 44100); d->elapsed_ms = (uint32_t)(t * 1000); }
static void numbers(int i, const struct cdjv_deck *d)          /* what the player's own thread will fill in */
{
    struct desk_deck *o = &k.d[i]; uint32_t left = d->total_ms - d->elapsed_ms;
    memset(o, 0, sizeof *o); o->n = (uint8_t)(i + 1); o->play = d->playing ? 2 : 1; o->master = d->master; o->level = 1000; o->state = DS_AIR; o->fits = i != 1;
    snprintf(o->title, sizeof o->title, "%s", d->title); snprintf(o->artist, sizeof o->artist, "%s", d->artist); snprintf(o->key, sizeof o->key, "%s", d->key);
    snprintf(o->time, sizeof o->time, "%02u:%02u", left / 60000, left / 1000 % 60); o->tenth = (char)('0' + left / 100 % 10); snprintf(o->bpm, sizeof o->bpm, "126.5"); snprintf(o->pitch, sizeof o->pitch, "%s", i == 0 ? "+0.00%" : i == 1 ? "-1.17%" : "+1.20%");
    for (int e = 0; e < 3; e++) o->eq[e] = (struct desk_ctl){ 1, 0, 500, 500 };
    o->fader = (struct desk_ctl){ 1, 0, 1000, 1000 };
}
static void view(const char *name, int lay, int big) { s.layout = (uint8_t)lay; memset(c.priv, 0, sizeof c.priv); three_draw(&s, &three, &k, big, &c); save(name, c.px); }
static void next(const char *t, int care) { snprintf(k.next, sizeof k.next, "%s", t); k.care = (uint8_t)care; }

int main(int n, char **a)
{
    static uint16_t px[800 * 480]; struct cdjv_rect r[4];
    if (n < 2) return 1;
    g_dir = a[1];
    song(&s.deck[0], 0, "Night Circuit", "Test Artist One", "5A", 0); song(&s.deck[1], 1, "Parallel Motion", "Test Artist Two", "11A", 1); song(&three, 2, "Slow Harbour", "Test Artist Three", "4A", 2);
    at(&s.deck[0], 196, .3); at(&s.deck[1], 68, .3); at(&three, 60, .3); s.deck[0].master = 1; s.deck[0].have |= CDJV_MASTER;
    s.have = CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE; strcpy(s.fx_name, "ECHO"); strcpy(s.fx_ch, "MASTER"); strcpy(s.fx_value, "1/2"); s.zoom_q8 = 256; s.playhead_q8 = 90; s.extra = CDJV_X_BARS;
    numbers(0, &s.deck[0]); numbers(1, &s.deck[1]); numbers(2, &three);
    k.d[0].eq[DESK_LOW].now = 500; k.d[1].eq[DESK_LOW].now = 0; k.d[1].eq[DESK_HI].now = 430; k.d[1].fader.now = 820; k.d[1].level = 820;
    struct desk_deck *d = &k.d[2];                             /* deck 3 plays in the headphones, the left side's buttons work it */
    d->hand = 1; d->state = DS_PHONES; d->cue = 1; d->level = 0; d->fader.now = 0; d->eq[DESK_MID].there = 0; d->eq[DESK_LOW].now = 0; s.deck[1].level = 210;
    next("Push the CROSSFADER right: mix in deck 3", 0); k.left = 3; k.act = 1; k.d[0].rest = 1;          /* as board_rest() */
    view("1-vertical", CDJV_VERTICAL, 0); view("2-stacked", CDJV_STACKED, 0); view("3-double", CDJV_DOUBLE, 0); view("4-single", CDJV_SINGLE, 2);
    { uint8_t was = s.extra; s.extra = CDJV_X_CLASSIC | CDJV_X_METER; view("11-classic-vertical", CDJV_VERTICAL, 0); view("12-classic-stacked", CDJV_STACKED, 0); view("13-classic-double", CDJV_DOUBLE, 0); view("14-classic-single", CDJV_SINGLE, 2); s.extra = was; }

    if (n > 2) {                          /* the strip, on a picture of the stock screen */
        FILE *f = fopen(a[2], "rb"); uint8_t o[3]; if (!f || fscanf(f, "P6 800 480 255") != 0 || fgetc(f) < 0) return 1;
        for (int i = 0; i < 800 * 480 && fread(o, 1, 3, f) == 3; i++) px[i] = CDJV_RGB(o[0], o[1], o[2]);
        fclose(f); s.zoom_q8 = 512; strip_draw(px, STRIP_X, STRIP_Y, 144, &s, &three, &k, &c.peaks[3]); save("6-stock", px); s.zoom_q8 = 256;
    }
    /* the mixer: deck 3 is in the mix, its bass still has to be picked up */
    d->state = DS_AIR; d->level = 640; d->fader.now = d->fader.real = 640; d->eq[DESK_LOW] = (struct desk_ctl){ 1, 1, 0, 620 };
    next("Bass of deck 3: first turn MIC EQ LOW all the way left", 0);
    mixer_draw(px, &k, NULL, r); save("5-mixer", px);
    {   int was = d->state, l = d->level; d->state = DS_PHONES; d->level = 0; k.row = 1; next("DECK 1/2 again: deck 1", 0); view("9-boxes", CDJV_STACKED, 0); k.row = 0;          /* DECK 1/2 was tapped */
        k.left = 1; k.d[0].rest = 0; k.d[2].rest = 1; d->hand = 0; next("DECK 1/2: the left side's buttons work deck 3", 0); view("10-deck1", CDJV_STACKED, 0); k.left = 3; k.d[0].rest = 1; k.d[2].rest = 0; d->hand = 1; d->state = (uint8_t)was; d->level = (int16_t)l; }
    /* Show me how, all its steps */
    static const uint8_t W[TEACH_STEPS] = { [TEACH_TIME] = TW_LISTEN, [TEACH_BASS] = TW_LEFT }; struct teach t = { 0 };
    for (int n = 0; n < TEACH_STEPS; n++) {
        char f[16]; t.step = (uint8_t)n; t.wait = W[n]; t.done = 0; d->play = n > TEACH_PLAY ? 2 : n; d->state = n > TEACH_PLAY ? DS_PHONES : n ? DS_READY : DS_EMPTY; d->hand = n > 0; d->level = 0;
        if (!n) { snprintf(d->title, sizeof d->title, "NO SONG"); snprintf(d->time, sizeof d->time, "--:--"); d->tenth = 0; } else if (n == 1) numbers(2, &three), d->hand = 1, d->play = 1, d->state = DS_READY, d->level = 0;
        d->fader = (struct desk_ctl){ 1, 0, (int16_t)(n == TEACH_FADER ? 380 : n > TEACH_FADER ? 760 : 0), 0 };
        teach_draw(px, &t, &k, NULL); snprintf(f, sizeof f, "step%d", n + 1); save(f, px);
    }
    return 0;
}
