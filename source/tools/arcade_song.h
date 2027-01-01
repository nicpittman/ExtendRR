/* arcade_song.h -- made-up songs for looking at and testing RR Arcade. Not part of the library.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No sound: the three-band waveform and the beat grid as the player would have them, 150 entries a second.
 */
#ifndef ARCADE_SONG_H
#define ARCADE_SONG_H
#include <string.h>
#include "../src/mods/arcade/arc_music.h"

#define SONG_BANDS (150 * 240)
struct made_song { uint8_t bands[SONG_BANDS * 3]; uint32_t nbands; struct arc_beat beats[1024]; uint32_t nbeats, bpm_x100; const char *title; };
/* one letter for four bars: i intro, g groove, b breakdown, u build, d drop, o outro, l long sounds, h half time: kick on 1, snare on 3, a tune beside the beats */
static const struct { const char *title, *form; uint32_t bpm_x100, first_ms; } SONG_LIST[] = {
    { "Night Ferry", "iiggggbbbuuddddbbudddo", 12800, 120 }, { "Glass Signal (Extended Mix)", "iggddddbbbbuudddddoo", 17400, 40 },
    { "Slow Harbour", "iggggbbudddgo", 9200, 300 }, { "Quiet Room", "bbbbbbbbbbbb", 12000, 0 },
    { "Long Way Home", "iggllllggllddddllo", 12400, 200 },      /* l: long sounds */
    { "Half The Speed", "iihhhhllhhhhbbhhhhllho", 14000, 90 },      /* h: half time */
};
#define SONGS (int)(sizeof SONG_LIST / sizeof *SONG_LIST)
static const uint8_t SONG_HALF[2][16] = { { 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0 }, { 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0 } };      /* the tune of h: never on a beat */
static float song_fall(float s, float speed) { float x = 1 / (1 + s * speed); return x * x * x; }      /* 1 at a hit, then gone */
static void song_make(struct made_song *t, int which)
{
    const char *form = SONG_LIST[which].form; double beat = 6000.0 / SONG_LIST[which].bpm_x100, first = SONG_LIST[which].first_ms / 1000.0; uint32_t seed = 5u + (uint32_t)which, bars = (uint32_t)strlen(form) * 4;
    memset(t, 0, sizeof *t);
    t->title = SONG_LIST[which].title; t->bpm_x100 = SONG_LIST[which].bpm_x100; t->nbeats = bars * 4;
    for (uint32_t i = 0; i < t->nbeats && i < 1024; i++) t->beats[i] = (struct arc_beat){ (uint32_t)((first + beat * i) * 1000 + 0.5), (uint8_t)(i % 4 + 1), { 0 } };
    t->nbands = (uint32_t)((first + beat * t->nbeats) * 150);
    if (t->nbands > SONG_BANDS) t->nbands = SONG_BANDS;
    for (uint32_t e = 0; e < t->nbands; e++) {
        double at = (e / 150.0 - first) / beat; float v[3] = { 0.02f, 0.02f, 0.02f };
        seed = seed * 1664525u + 1013904223u; float noise = (float)(seed >> 16 & 255) / 255 * 0.05f;
        if (at >= 0) {
            int b = (int)at, bar = b / 4, six = (int)(at * 4); char p = form[bar / 4]; float s = (float)((at - b) * beat), s16 = (float)((at * 4 - six) * beat / 4), off = (float)((at - b - 0.5) * beat);
            int kick = p == 'i' || p == 'g' || p == 'd' || p == 'o';
            if (kick) v[0] += 0.9f * song_fall(s, 9);
            if (p == 'g' || p == 'd') v[0] += six % 4 ? 0.35f * song_fall(s16, 14) : 0;
            if ((p == 'g' || p == 'd') && b % 2) { v[1] += 0.7f * song_fall(s, 10); v[2] += 0.5f * song_fall(s, 14); }
            if (kick && off >= 0) v[2] += 0.6f * song_fall(off, 22);
            if (p == 'd') v[2] += 0.3f * song_fall(s16, 30);
            if (p == 'd' || p == 'b' || p == 'u') { static const uint8_t TUNE[2][16] = { { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0 }, { 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1 } }; if (TUNE[bar % 2][six % 16]) v[1] += (p == 'b' ? 0.45f : 0.55f) * song_fall(s16, 9); }
            if (p == 'b') v[1] += 0.18f;
            if (p == 'l') { double x = (at - (int)(at / 4) * 4); if (bar % 2 == 0 ? x < 2.9 : x < 1.8 || (x >= 2 && x < 3.8)) v[1] += 0.55f + (x - (int)x < 0.1 ? 0.1f : 0); if (b % 4 == 0) v[0] += 0.7f * song_fall(s, 9); }
            if (p == 'h') {
                if (b % 4 == 0) v[0] += 0.9f * song_fall(s, 7);
                if (b % 4 == 2) { v[1] += 0.6f * song_fall(s, 12); v[2] += 0.8f * song_fall(s, 14); }
                if (SONG_HALF[bar % 2][six % 16]) { v[1] += 0.65f * song_fall(s16, 4); v[2] += 0.25f * song_fall(s16, 8); }
            }
            if (p == 'u') { int in = bar % 8 * 4 + b % 4, div = in >= 24 ? 4 : in >= 16 ? 2 : 1; double x = at * div; v[1] += 0.6f * song_fall((float)((x - (int)x) * beat / div), 14); v[2] += 0.2f + (float)in / 80; }
        }
        for (int k = 0; k < 3; k++) { float x = (v[k] + noise) * 120; t->bands[e * 3 + (uint32_t)k] = (uint8_t)(x > 127 ? 127 : x); }
    }
}
#endif
