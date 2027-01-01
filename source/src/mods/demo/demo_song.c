/* demo_song.c -- ExtendRR: demo mode, two songs that nobody made (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only shown, never heard: a waveform, a beat grid, phrases and cues as rekordbox would write them, so that every picture
 * has something to move to. Their names say what they are. Once a deck plays, the demo shows that song instead.
 */
#include <string.h>
#include <stdlib.h>
#include "../arcade/arc_gfx.h"
#include "../phrases/keysec.h"
#include "demo_int.h"

enum { INTRO, UP, DROP, DOWN, OUT };
struct part { uint8_t bar, what; };
static const struct part PART[2][8] = {
    { { 0, INTRO }, { 16, UP }, { 32, DROP }, { 48, DOWN }, { 56, UP }, { 64, DROP }, { 80, OUT }, { DM_BARS, OUT } },
    { { 0, INTRO }, { 8, UP }, { 24, DROP }, { 40, DOWN }, { 48, UP }, { 56, DROP }, { 88, OUT }, { DM_BARS, OUT } } };
static const uint32_t OWN[2] = { 12400, 12200 };                /* BPM x 100; deck 2 is pulled up to deck 1 with its slider */
#define PLAYED 12400u
static uint32_t len_ms(int d) { return (uint32_t)(DM_BARS * 4 * 6000000ull / OWN[d]); }

void dm_song_make(struct dm_song *g)
{
    static const float LOW[] = { 0.62f, 0.72f, 1.0f, 0.06f, 0.66f }, MID[] = { 0.18f, 0.42f, 0.66f, 0.62f, 0.22f }, HIGH[] = { 0.22f, 0.44f, 0.74f, 0.2f, 0.3f };
    static const struct { uint8_t bar, kind, i, rgb[3]; const char *name; } CUE[2][7] = {
        { { 0, CDJV_CUE_POINT, 0, { 0, 0, 0 }, "" }, { 16, CDJV_CUE_HOT, 0, { 40, 226, 60 }, "IN" }, { 32, CDJV_CUE_HOT, 1, { 255, 60, 90 }, "DROP" }, { 48, CDJV_CUE_HOT, 2, { 40, 160, 255 }, "BREAK" },
          { 64, CDJV_CUE_HOT, 3, { 255, 170, 0 }, "DROP 2" }, { 56, CDJV_CUE_MEMORY, 0, { 0, 0, 0 }, "" }, { 80, CDJV_CUE_MEMORY, 1, { 0, 0, 0 }, "" } },
        { { 0, CDJV_CUE_POINT, 0, { 0, 0, 0 }, "" }, { 8, CDJV_CUE_HOT, 0, { 40, 226, 60 }, "IN" }, { 24, CDJV_CUE_HOT, 1, { 200, 80, 255 }, "DROP" }, { 40, CDJV_CUE_HOT, 2, { 0, 210, 200 }, "BREAK" },
          { 56, CDJV_CUE_HOT, 3, { 255, 170, 0 }, "DROP 2" }, { 48, CDJV_CUE_MEMORY, 0, { 0, 0, 0 }, "" }, { 88, CDJV_CUE_MEMORY, 1, { 0, 0, 0 }, "" } } };
    for (int d = 0; d < 2; d++) {
        const float per = (float)OWN[d] / (6000.0f * 150);      /* beats an entry */
        uint32_t n = sizeof g->bands[d] / 3; int p = 0;
        for (uint32_t i = 0; i < n; i++) {
            float b = (float)i * per, bar = b / 4, q = b - (float)(int)b, half = q < 0.5f ? q + 0.5f : q - 0.5f, s16 = q * 4 - (float)(int)(q * 4);
            while (p < 6 && bar >= (float)PART[d][p + 1].bar) p++;
            int w = PART[d][p].what, beat = (int)b & 3; uint32_t r = arc_hash(i * 2 + (uint32_t)d); float grain = 0.82f + 0.18f * (float)(r & 255) / 255;
            float through = (bar - (float)PART[d][p].bar) / (float)(PART[d][p + 1].bar - PART[d][p].bar + (p == 6));
            float kick = arc_clamp(1 - q * 2.4f, 0, 1), bass = arc_clamp(1 - half * 1.7f, 0, 1) * 0.55f, clap = beat & 1 ? arc_clamp(1 - q * 4, 0, 1) : 0;
            float lo = (kick * kick + (w == INTRO ? 0 : bass)) * LOW[w], mi = (0.35f + 0.25f * arc_sin(bar / 4) + 0.4f * (float)(arc_hash((uint32_t)(b * 2) % 16 + 7u * (unsigned)d) & 255) / 255 * (1 - s16) + clap * 0.5f) * MID[w];
            float hi = (arc_clamp(1 - half * 3, 0, 1) * 0.8f + (1 - s16) * 0.25f + clap * 0.4f) * HIGH[w];
            if (w == UP) { mi *= 0.7f + 0.5f * through; hi *= 0.6f + 0.8f * through; if (through > 0.93f) lo *= 0.1f; }           /* a build: more of the highs, then the bass is gone */
            if (bar >= DM_BARS) lo = mi = hi = 0;
            g->bands[d][i * 3] = (uint8_t)(arc_clamp(lo * grain, 0, 1) * 250); g->bands[d][i * 3 + 1] = (uint8_t)(arc_clamp(mi * grain, 0, 1) * 215); g->bands[d][i * 3 + 2] = (uint8_t)(arc_clamp(hi * grain, 0, 1) * 185);
        }
        for (int i = 0; i < DM_BARS * 4; i++) g->beat[d][i] = (struct cdjv_beat){ .ms = (uint32_t)((uint64_t)i * 6000000u / OWN[d]), .in_bar = (uint8_t)(i % 4 + 1) };
        for (int i = 0; i < 7; i++) {
            struct cdjv_cue *c = &g->cue[d][i];
            *c = (struct cdjv_cue){ .smp = (uint32_t)(CUE[d][i].bar * 4 * 6000000ull / OWN[d] * 441 / 10), .kind = CUE[d][i].kind, .index = CUE[d][i].i };
            memcpy(c->rgb, CUE[d][i].rgb, 3); strncpy(c->name, CUE[d][i].name, sizeof c->name - 1);
        }
        static const uint8_t KIND[] = { PHR_INTRO, PHR_UP, PHR_CHORUS, PHR_DOWN, PHR_OUTRO };          /* as rekordbox calls them */
        uint32_t raw[2 + 7], grid[DM_BARS * 4]; struct xrr_phrases *o = (struct xrr_phrases *)(void *)raw, *k;
        *o = (struct xrr_phrases){ .n = 7, .end = DM_BARS * 4 };
        for (int i = 0; i < 7; i++) o->p[i] = (struct xrr_phrase){ (uint16_t)(PART[d][i].bar * 4), KIND[PART[d][i].what] };
        for (int i = 0; i < DM_BARS * 4; i++) grid[i] = g->beat[d][i].ms << 3 | g->beat[d][i].in_bar;
        k = key_sections(o, grid, DM_BARS * 4, g->bands[d], (uint32_t)((uint64_t)len_ms(d) * 150 / 1000), NULL);
        if (k && k->n + k->ticks <= 16) o = k;
        g->secs[d] = (uint8_t)o->n; g->ticks[d] = (uint8_t)o->ticks; memcpy(g->sec[d], o->p, (size_t)(o->n + o->ticks) * sizeof *o->p);
        free(k);
    }
}

void dm_song_at(const struct dm_song *g, struct cdjv_state *s, uint32_t ms, int bar)
{
    static const char *const TITLE[2] = { "Demo song 1", "Demo song 2" }, *const KEY[2] = { "8A", "9A" };
    memset(s, 0, sizeof *s);
    ms %= (uint32_t)(DM_SONG_WRAP * 4 * 6000000ull / PLAYED);
    float turn = arc_cos((float)ms / 16000);                    /* the faders: over to the other deck and back in 16 s */
    for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &s->deck[d]; int from = d ? (bar + 8) % 32 : bar % 32;      /* deck 2 is somewhere else in its song, bar on bar */
        uint64_t at = from * 4 * 6000000ull / OWN[d] + (uint64_t)ms * PLAYED / OWN[d];    /* ms of the song as recorded */
        k->have = CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_BPM | CDJV_PITCH | CDJV_RANGE | CDJV_KEY | CDJV_TITLE | CDJV_ARTIST | CDJV_GRID | CDJV_WAVE | CDJV_PLAY | CDJV_HOT | CDJV_HOT_NAME | CDJV_HOT_COLOR |
                  CDJV_CUE | CDJV_MEM | CDJV_MASTER | CDJV_SYNC | CDJV_QUANTIZE | CDJV_MTEMPO | CDJV_MIX | CDJV_BPM_OWN | CDJV_PHRASES;
        k->load_gen = 0x0de30000u + (uint32_t)d; k->loaded = k->playing = k->quantize = k->master_tempo = 1; k->master = !d; k->range = 6;
        k->pos_smp = (uint32_t)(at * 441 / 10); k->elapsed_ms = (uint32_t)at; k->total_ms = len_ms(d);
        k->bpm_x100 = PLAYED; k->bpm_own_x100 = OWN[d]; k->pitch_x100 = (int32_t)(PLAYED * 10000 / OWN[d]) - 10000;
        k->level = (uint16_t)arc_clamp(176 + (d ? -110 : 110) * turn, 0, 256); k->low = k->mid = k->high = 128;
        strncpy(k->key, KEY[d], sizeof k->key - 1); k->title = TITLE[d]; k->artist = "Made up by this demo";
        k->bands = g->bands[d]; k->band_count = (uint32_t)((uint64_t)len_ms(d) * 150 / 1000); k->band_norm = 250 + 215 + 185;
        k->beats = g->beat[d]; k->nbeats = DM_BARS * 4; k->cues = g->cue[d]; k->ncues = 7;
        k->phrases = g->sec[d]; k->nphrases = g->secs[d]; k->nticks = g->ticks[d]; k->phrase_end = DM_BARS * 4;
    }
    s->key_fits = 1; s->active = 1;
}
