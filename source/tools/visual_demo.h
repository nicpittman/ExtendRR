/* visual_demo.h -- two made-up tracks for looking at and testing the visualiser. Not part of the library.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The sound is synthesised here (22,050 Hz, mono) and its 3-band waveform is measured from that
 * sound, 150 entries a second, so what the pictures move to is what the page plays. Included by
 * tools/visual_preview.c, tools/visual_web.c and tests/visual_test.c. No C library mathematics.
 */
#ifndef VISUAL_DEMO_H
#define VISUAL_DEMO_H
#include <stdint.h>
#include "../src/ask/visual_draw.h"

#define DEMO_HZ 22050
#define DEMO_BARS 80
#define DEMO_SECS 160
#define DEMO_PCM (DEMO_HZ * DEMO_SECS)
#define DEMO_BANDS (DEMO_SECS * 150)

struct demo {
    int16_t pcm[DEMO_PCM]; uint32_t npcm;
    uint8_t bands[DEMO_BANDS * 3]; uint32_t nbands;
    struct vis_beat beats[DEMO_BARS * 4]; uint32_t nbeats;
    uint32_t bpm_x100; const char *title, *artist, *key;
};

/* ---------------------------------- numbers --------------------------------- */
static float dm_sin(float turns)
{
    turns -= (float)(int)turns; if (turns < 0) turns += 1;
    float x = turns < 0.5f ? turns : turns - 0.5f, y = x * (0.5f - x) * 16; y = y * (0.775f + 0.225f * y);
    return turns < 0.5f ? y : -y;
}
static float dm_exp(float x)              /* for x <= 0 */
{
    if (x < -20) return 0;
    x = 1 + x / 256; for (int i = 0; i < 8; i++) x *= x;
    return x;
}
static uint32_t dm_seed = 1;
static float dm_noise(void) { dm_seed = dm_seed * 1664525u + 1013904223u; return (float)(int32_t)dm_seed * (1.0f / 2147483648.0f); }

/* ------------------------- from sound to a 3-band waveform ------------------- */
struct dm_split { float l1, l2, h1, h2, peak[3]; uint32_t in; };
static uint32_t dm_bands(struct dm_split *s, const float *x, uint32_t n, uint8_t *out, uint32_t room)        /* -> entries written */
{
    uint32_t made = 0;
    for (uint32_t i = 0; i < n; i++) {
        s->l1 += (x[i] - s->l1) * 0.055f; s->l2 += (s->l1 - s->l2) * 0.055f;                   /* about 200 Hz */
        s->h1 += (x[i] - s->h1) * 0.50f; s->h2 += (s->h1 - s->h2) * 0.50f;                     /* about 2.4 kHz */
        float v[3] = { s->l2, s->h2 - s->l2, x[i] - s->h2 };
        for (int k = 0; k < 3; k++) { float a = v[k] < 0 ? -v[k] : v[k]; if (a > s->peak[k]) s->peak[k] = a; }
        if (++s->in < DEMO_HZ / 150) continue;
        s->in = 0;
        if (made < room) for (int k = 0; k < 3; k++) { float a = s->peak[k] * (k == 0 ? 150 : k == 1 ? 130 : 190); out[made * 3 + (uint32_t)k] = (uint8_t)(a > 127 ? 127 : a); }
        made++;
        for (int k = 0; k < 3; k++) s->peak[k] *= 0.55f;
    }
    return made < room ? made : room;
}

/* ---------------------------------- the tracks ------------------------------- */
/* one letter for four bars: i intro, g groove, b breakdown, u build, d drop, o outro */
static const char *const DM_FORM[2] = { "iiggggbbbuuddddbdddo", "iiggddddbbbbuuddddoo" };
static const float DM_ROOT[2][4] = { { 55.0f, 43.65f, 65.41f, 49.0f }, { 49.0f, 58.27f, 43.65f, 65.41f } };

static void dm_make(struct demo *t, int style, uint32_t bpm_x100)
{
    double beat = 60.0 * DEMO_HZ * 100 / bpm_x100; const char *form = DM_FORM[style];
    float bass = 0, bass_f = 0, lead_f = 0, pad_f = 0, nh = 0, echo[8192] = { 0 }, ph[8] = { 0 }, block[DEMO_HZ / 10]; uint32_t nb = 0; struct dm_split split = { 0 };
    dm_seed = 77u + (uint32_t)style;
    t->bpm_x100 = bpm_x100; t->nbeats = DEMO_BARS * 4; t->npcm = (uint32_t)(beat * DEMO_BARS * 4); t->nbands = 0;
    if (t->npcm > DEMO_PCM) t->npcm = DEMO_PCM;
    for (uint32_t i = 0; i < t->nbeats; i++) t->beats[i] = (struct vis_beat){ (uint32_t)(beat * i * 1000 / DEMO_HZ), 0, { 0, 0, 0 } };
    for (uint32_t n = 0; n < t->npcm; n++) {
        double at = n / beat; int b = (int)at, bar = b / 4, six = (int)(at * 4); char part = form[bar / 4];
        float in = (float)(at - b), s = in * (float)beat / DEMO_HZ, s16 = ((float)(at * 4) - (float)six) * (float)beat / (4 * DEMO_HZ), left = 1;
        for (int k = bar / 4; form[k] == part && k < DEMO_BARS / 4; k++) left = (float)((k + 1) * 16);
        left -= (float)at;                                     /* beats to the end of this part */
        int kick = part != 'b' && part != 'u', full = part == 'd', groove = full || part == 'g', build = part == 'u'; float up = build ? 1 - left / 32 : 0, out = 0;
        float duck = kick ? 1 - 0.75f * dm_exp(-s * 9) : 1, root = DM_ROOT[style][bar / 2 % 4], noise = dm_noise();
        if (build && left < 1) duck = 0.25f;                   /* a breath before the drop */
        if (kick && !(left < 1 && (part == 'g' || part == 'i'))) { float f = 46 * s + 3.6f * (1 - dm_exp(-s * 34)); out += 0.95f * dm_sin(f) * dm_exp(-s * 7.5f); }
        if (build) { int div = left > 16 ? 1 : left > 8 ? 2 : 4; float x = (float)(at * div); x = (x - (float)(int)x) * (float)beat / (float)(div * DEMO_HZ); if (left > 1) out += (0.25f + 0.35f * up) * (noise * 0.6f + dm_sin(185 * x) * 0.5f) * dm_exp(-x * 22); }
        nh += (noise - nh) * 0.7f;
        if (kick) { float o = in >= 0.5f ? (in - 0.5f) * (float)beat / DEMO_HZ : 9; out += 0.30f * (noise - nh) * dm_exp(-o * 16) + (groove ? 0.16f : 0.05f) * (noise - nh) * dm_exp(-s16 * 55); }
        if (groove && b % 2) out += 0.32f * noise * dm_exp(-s * 20);
        if (full && bar % 16 == 0 && b % 4 == 0) out += 0.3f * noise * dm_exp(-s * 2.2f);
        /* bass: a saw through a filter that opens on each note */
        int on = groove || part == 'o'; float note = root * (style == 0 ? (six % 4 ? 1 : 2) : (six % 8 == 3 || six % 8 == 6 ? 1.5f : 1));
        ph[0] += note / DEMO_HZ; ph[0] -= (float)(int)ph[0];
        bass_f += ((on && six % 4 ? (0.05f + 0.16f * dm_exp(-s16 * 14)) : 0.01f) - bass_f) * 0.01f; bass += (2 * ph[0] - 1 - bass) * bass_f; if (on) out += (full ? 0.85f : 0.6f) * bass * duck;
        /* pad: four saws, brighter as a build goes on */
        static const float CHORD[4] = { 2, 2.378f, 2.997f, 4.01f }; float pad = 0;
        for (int k = 0; k < 4; k++) { ph[1 + k] += root * CHORD[k] / DEMO_HZ; ph[1 + k] -= (float)(int)ph[1 + k]; pad += 2 * ph[1 + k] - 1; }
        pad_f += (pad - pad_f) * (part == 'b' ? 0.07f : build ? 0.08f + 0.30f * up : full ? 0.13f : 0.03f); out += (part == 'b' ? 0.15f : build ? 0.13f : 0.075f) * pad_f * duck;
        /* lead: plucked sixteenths with an echo */
        static const float TUNE[2][8] = { { 8, 9.51f, 12, 9.51f, 14.25f, 12, 9.51f, 12 }, { 8, 12, 8, 10.68f, 9.51f, 8, 12, 14.25f } };
        int sing = full || part == 'b' || build; ph[5] += root * TUNE[style][(six + bar) % 8] / DEMO_HZ; ph[5] -= (float)(int)ph[5];
        lead_f += ((ph[5] < 0.4f ? 1.0f : -1.0f) - lead_f) * (0.12f + 0.4f * up); float lead = sing && six % 3 != 2 ? lead_f * dm_exp(-s16 * 13) * (full ? 0.20f : 0.17f + 0.08f * up) : 0;
        float wet = echo[(n + 8192 - (uint32_t)(beat * 0.75)) & 8191]; echo[n & 8191] = lead + wet * 0.5f; out += (lead + wet * 0.6f) * duck;
        if (build) { ph[6] += (200 + 1500 * up * up) / DEMO_HZ; ph[6] -= (float)(int)ph[6]; out += up * up * (0.10f * dm_sin(ph[6]) + 0.16f * (noise - nh)) * duck; }
        out *= 0.72f; out = out > 1 ? 1 : out < -1 ? -1 : out * (1.5f - 0.5f * out * out);
        t->pcm[n] = (int16_t)(out * 0.8f * 32000);
        block[nb++] = out;
        if (nb == sizeof block / sizeof *block || n + 1 == t->npcm) { t->nbands += dm_bands(&split, block, nb, t->bands + t->nbands * 3, DEMO_BANDS - t->nbands); nb = 0; }
    }
}

/* the deck as the player would describe it, at a place in the track (22,050 Hz samples) */
static void dm_deck(struct vis_deck *k, const struct demo *t, double pos, int playing, uint32_t gen, float tempo)
{
    *k = (struct vis_deck){ .have = VIS_PLAY | VIS_POS | VIS_WAVE | VIS_GRID | VIS_BPM | VIS_TITLE | VIS_ARTIST | VIS_KEY, .load_gen = gen, .playing = (uint8_t)playing };
    k->pos_smp = pos > 0 ? (uint32_t)(pos * 2) : 0; k->bpm_x100 = (uint32_t)((float)t->bpm_x100 * tempo + 0.5f);
    k->title = t->title; k->artist = t->artist; k->bands = t->bands; k->band_count = t->nbands; k->beats = t->beats; k->nbeats = t->nbeats;
    for (int i = 0; i < 7 && t->key[i]; i++) k->key[i] = t->key[i];
}
static void dm_both(struct demo t[2])
{
    dm_make(&t[0], 0, 12400); dm_make(&t[1], 1, 12400);
    t[0].title = "Night Ferry"; t[0].artist = "Salt Harbour"; t[0].key = "8A";
    t[1].title = "Glass Signal (Extended Mix)"; t[1].artist = "Mira Okonedo"; t[1].key = "9A";
}
#endif
