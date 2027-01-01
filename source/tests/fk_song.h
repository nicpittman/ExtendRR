/* fk_song.h -- a made-up song for the tests of FISHRR and RACERR, with everything a DJ may do to it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Bars: groove, a breakdown from 1/4 to 3/8, a build to 1/2, the drop, groove again from 3/4, the end.
 */
#ifndef FK_SONG_H
#define FK_SONG_H
#include "../src/mods/arcade/arcade.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct song {
    double bpm, rate, at;                 /* rate: the tempo fader, 1 = as made. at: beats into the song */
    int bars, key, real, waves, hits, knows, playing, loop_from, loop_to;       /* a loop in beats; loop_to 0 = none */
    uint32_t beat; int last; uint8_t *bands; uint32_t nbands; struct arc_note *notes; uint32_t nnotes; double free_t;
};
enum { S_GROOVE, S_BREAK, S_BUILD, S_DROP, S_OUT };
static int song_part(const struct song *s, double beat)
{
    double f = beat / 4 / s->bars;
    return f < .25 ? S_GROOVE : f < .375 ? S_BREAK : f < .5 ? S_BUILD : f < .75 ? S_DROP : f < .9 ? S_GROOVE : S_OUT;
}
static void song_level(const struct song *s, double beat, uint8_t v[3])
{
    static const uint8_t LOW[5] = { 190, 8, 30, 255, 120 }, MID[5] = { 90, 110, 130, 200, 60 }, HIGH[5] = { 80, 40, 90, 160, 40 };
    int part = song_part(s, beat); double q = beat - floor(beat), h = fmod(beat + .5, 1), f = (beat / 4 / s->bars - .375) / .125;
    v[0] = (uint8_t)(LOW[part] * (1 - q * .9)); v[1] = (uint8_t)(MID[part] * (.6 + .4 * sin(beat * .7))); v[2] = (uint8_t)(HIGH[part] * (1 - h * .8));
    if (part == S_BUILD) v[2] = (uint8_t)(60 + 180 * f);
}
static int song_short;                    /* 1 = for counting instructions: the least song that will do */
static double song_spb(const struct song *s) { return 60 / s->bpm; }      /* seconds a beat, as made */
static void song_make(struct song *s, double bpm, int bars, int key)
{
    memset(s, 0, sizeof *s); if (song_short && bars > 24) bars = 24;
    s->bpm = bpm; s->rate = 1; s->bars = bars; s->key = key; s->real = s->waves = s->hits = s->knows = s->playing = 1; s->last = -1;
    s->nbands = (uint32_t)(bars * 4 * song_spb(s) * 150); s->bands = malloc(s->nbands * 3 + 1);
    for (uint32_t i = 0; i < s->nbands; i++) song_level(s, i / 150. / song_spb(s), s->bands + i * 3);
    s->notes = malloc(sizeof *s->notes * (size_t)(bars * 8 + 1));
    for (int i = 0; i < bars * 8; i++) {
        double b = i / 2.; int part = song_part(s, b);
        if (part == S_BREAK && i & 1) continue;
        s->notes[s->nnotes++] = (struct arc_note){ (uint32_t)(b * song_spb(s) * 44100), (uint8_t)(i & 1 ? 2 : 0), (uint8_t)(part == S_DROP ? 255 : 150), (uint8_t)(i & 1 ? 0 : 1 + i / 2 % 4), (uint8_t)(i & 3) };
    }
}
static void song_free(struct song *s) { free(s->bands); free(s->notes); memset(s, 0, sizeof *s); }
/* 10 ms more of it. Not playing, or none: the arcade's own steady 120 BPM */
static void song_step(struct song *s, struct arc_music *m)
{
    uint8_t v[3]; double b, end = s->bars * 4;
    memset(m, 0, sizeof *m);
    if (s->real && s->playing) {
        s->at += s->bpm * s->rate / 6000;
        if (s->loop_to && s->at >= s->loop_to) s->at -= s->loop_to - s->loop_from;
        if (s->at >= end) { s->at = end - .001; s->playing = 0; }
        b = s->at; song_level(s, b, v); m->real = 1; m->bpm_x100 = (uint32_t)(s->bpm * s->rate * 100 + .5); m->pos_smp = (uint32_t)(b * song_spb(s) * 44100);
        m->left_ms = (uint32_t)((end - b) * song_spb(s) * 1000 / s->rate); m->key = (uint8_t)s->key; m->title = "Night Ferry";
        if (s->waves) { m->bands = s->bands; m->band_count = s->nbands; }
        if (s->hits) { m->notes = s->notes; m->note_count = s->nnotes; }
        if (s->knows && b < s->bars * 2) { m->drop_known = 1; m->drop_beats = s->bars * 2 - (int)b; }
        else if (s->knows && b < s->bars * 2 + 1) { m->drop_known = 1; m->drop_beats = 0; }
    } else {
        s->free_t += .02; b = s->free_t; v[0] = (uint8_t)(200 - 180 * (b - floor(b))); v[1] = 90; v[2] = 60; m->bpm_x100 = 12000; m->pos_smp = (uint32_t)(b * 22050);
    }
    if ((int)floor(b) != s->last) { s->last = (int)floor(b); s->beat++; }
    m->beat = s->beat; m->beat_in_bar = (uint8_t)((int)b % 4 + 1); m->beat_q8 = (uint16_t)((b - floor(b)) * 256);
    m->low = v[0]; m->mid = v[1]; m->high = v[2]; m->level = (uint8_t)((v[0] + v[1] + v[2]) / 3);
}

/* What may happen to the deck in the middle of a game, and once more a little later (again). The old song's memory is given back at
 * once: whoever kept a pointer into it is caught by the checker */
enum { T_PULLED, T_BARE, T_BACK, T_OTHER, TROUBLES };
static const char *const TROUBLE[TROUBLES] = { "stick pulled, then another song", "beats and waveform gone, then back", "back 16 bars, then to the start", "a faster song, then a slow one" };
static inline void song_trouble(struct song *s, int kind, int again)
{
    const uint32_t beat = s->beat; const int last = s->last; const double free_t = s->free_t;
    switch (kind) {
    case T_PULLED: song_free(s); if (again) song_make(s, 140, 64, 3); break;                 /* nothing loaded: real 0, every pointer NULL */
    case T_BARE:   s->waves = s->hits = s->knows = again; return;                            /* the deck goes on playing */
    case T_BACK:   s->at = again || s->at < 64 ? 0 : s->at - 64; return;
    default:       song_free(s); song_make(s, again ? 70 : 174, 90, 5); s->at = 30.5; break;
    }
    s->beat = beat; s->last = last; s->free_t = free_t;
}

static uint32_t t_seed = 1;
static inline uint32_t t_rnd(void) { t_seed ^= t_seed << 13; t_seed ^= t_seed >> 17; t_seed ^= t_seed << 5; return t_seed; }
static int all_pass = 1;
#define CHECK(name, ok, ...) do { int ok_ = (ok); if (!ok_) all_pass = 0; printf("%s %s ", ok_ ? "PASS" : "FAIL", name); printf(__VA_ARGS__); puts(""); } while (0)
#endif
