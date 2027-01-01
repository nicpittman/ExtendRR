/* visual_web.c -- the visualiser in a browser: the page's side of tools/visual_web.html.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Built to WebAssembly by tools/visual_web.sh together with src/mods/visual, unchanged. Two decks: the
 * made-up tracks of visual_demo.h, or a sound file the page has decoded (22,050 Hz mono), whose
 * waveform, tempo and beats are worked out here. Nothing leaves the page. No imports.
 */
#include "visual_demo.h"
#define EXPORT(name) __attribute__((export_name(#name), visibility("default")))
#define OWN_SECS 1500
#define OWN_ENTRIES (OWN_SECS * 150)

__attribute__((no_builtin("memset"))) void *memset(void *d, int c, __SIZE_TYPE__ n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
__attribute__((no_builtin("memcpy"))) void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }

static struct demo g_t[2];
static struct vis_canvas g_c;
static struct vis_state g_s;
static uint8_t g_rgba[VIS_W * VIS_H * 4];
static struct own { uint8_t bands[OWN_ENTRIES * 3]; uint32_t n, nbeats, bpm_x100; struct vis_beat beats[OWN_SECS * 4]; struct dm_split split; char title[128]; int on; } g_own[2];
static float g_chunk[65536];

EXPORT(init) void web_init(void) { dm_both(g_t); vis_reset(&g_c); }
EXPORT(reset) void web_reset(void) { vis_reset(&g_c); }
EXPORT(pcm) int16_t *web_pcm(int i) { return g_t[i & 1].pcm; }
EXPORT(samples) uint32_t web_samples(int i) { return g_t[i & 1].npcm; }
EXPORT(pixels) uint8_t *web_pixels(void) { return g_rgba; }
EXPORT(chunk) float *web_chunk(void) { return g_chunk; }
EXPORT(title) char *web_title(int i) { return g_own[i & 1].title; }
EXPORT(bpm) uint32_t web_bpm(int i) { return g_own[i & 1].on ? g_own[i & 1].bpm_x100 : g_t[i & 1].bpm_x100; }
EXPORT(gain) int web_gain(void) { return g_c.gain_q8; }
EXPORT(light) float web_light(void) { return (float)g_c.light_q16 / 655.36f; }
EXPORT(shown) int web_shown(void) { return g_c.scene; }
EXPORT(own_begin) void web_own_begin(int i) { struct own *o = &g_own[i & 1]; o->n = o->nbeats = o->bpm_x100 = 0; o->on = 0; o->split = (struct dm_split){ 0 }; }
EXPORT(own_add) void web_own_add(int i, uint32_t n) { struct own *o = &g_own[i & 1]; o->n += dm_bands(&o->split, g_chunk, n < 65536 ? n : 65536, o->bands + o->n * 3, OWN_ENTRIES - o->n); }

/* tempo: the beat length whose multiples fit the rises of the lows best; then where the first beat lies */
EXPORT(own_end) uint32_t web_own_end(int i)
{
    struct own *o = &g_own[i & 1]; static uint8_t rise[OWN_ENTRIES]; float best = 0, len = 0; uint32_t n = o->n, from = n / 5, to = n * 4 / 5;
    o->on = 1;
    for (uint32_t e = 0; e < n; e++) { int f = e < 3 ? 0 : o->bands[e * 3] - o->bands[(e - 3) * 3]; rise[e] = (uint8_t)(f > 0 ? f : 0); }
    for (int pass = 0; pass < 2; pass++) {
        float a = pass ? len * 0.997f : 150 * 60 / 178.0f, b = pass ? len * 1.003f : 150 * 60 / 76.0f, mid = len, step = pass ? len * 0.00005f : 0.05f; best = 0;
        for (float l = a; l <= b; l += step) {
            float sum = 0; uint32_t reach = pass ? 512 : 16, c = 0;
            for (uint32_t k = pass ? 64 : 4; k <= reach; k *= 2) {
                uint32_t lag = (uint32_t)(l * (float)k + 0.5f), every = 1 + (to - from) / 20000;
                for (uint32_t e = from; e + lag + 1 < to; e += every) if (rise[e] > 8) { int m = rise[e + lag]; if (rise[e + lag + 1] > m) m = rise[e + lag + 1]; if (rise[e + lag - 1] > m) m = rise[e + lag - 1]; sum += (float)(rise[e] * m); c++; }
            }
            float bpm = 9000 / l, like = bpm > 95 && bpm < 150 ? 1.12f : 1;               /* a beat, not half or two of them */
            if (c && sum / (float)c * like > best) { best = sum / (float)c * like; mid = l; }
        }
        len = mid;
    }
    if (best <= 0 || n < 1500) return 0;
    float phase = 0; best = 0;
    for (float p = 0; p < len; p += 1) { float s = 0; for (float e = p; e < (float)n - 1; e += len) s += rise[(int)e]; if (s > best) { best = s; phase = p; } }
    for (float e = phase; e < (float)n && o->nbeats < OWN_SECS * 4; e += len) o->beats[o->nbeats++] = (struct vis_beat){ (uint32_t)(e * 20 / 3), 0, { 0, 0, 0 } };
    return o->bpm_x100 = (uint32_t)(900000 / len + 0.5f);
}

static uint32_t g_gen[2] = { 1, 2 };
EXPORT(loaded) void web_loaded(int i) { g_gen[i & 1] += 2; }
EXPORT(form) int web_form(int i, int k) { return k >= 0 && k < DEMO_BARS / 4 ? DM_FORM[i & 1][k] : 0; }

/* one picture. pos: samples at 22,050 Hz. level 0..256, or -1 = not known, as on the unit today */
EXPORT(frame) int web_frame(double now, double pos0, int play0, float tempo0, int level0, double pos1, int play1, float tempo1, int level1, int scene, int no_text, uint32_t seed)
{
    double pos[2] = { pos0, pos1 }; int play[2] = { play0, play1 }, level[2] = { level0, level1 }; float tempo[2] = { tempo0, tempo1 };
    for (int i = 0; i < 2; i++) {
        struct vis_deck *k = &g_s.deck[i]; const struct own *o = &g_own[i];
        dm_deck(k, &g_t[i], pos[i], play[i], g_gen[i], tempo[i]);
        if (o->on) {
            k->bands = o->bands; k->band_count = o->n; k->beats = o->beats; k->nbeats = o->nbeats; k->bpm_x100 = (uint32_t)((float)o->bpm_x100 * tempo[i]);
            k->title = o->title; k->have &= ~(uint32_t)(VIS_KEY | VIS_ARTIST | (o->nbeats ? 0 : VIS_GRID | VIS_BPM));
        }
        if (level[i] >= 0) { k->level = (uint32_t)level[i]; k->have |= VIS_LEVEL; }
    }
    g_s.now_ms = (uint32_t)now; g_s.scene = (uint8_t)scene; g_s.no_text = (uint8_t)no_text; g_s.seed = seed;
    int shown = vis_draw(&g_s, &g_c);
    for (int i = 0; i < VIS_W * VIS_H; i++) {
        uint16_t c = g_c.px[i]; uint32_t r = c >> 11, g = c >> 5 & 63, b = c & 31;
        ((uint32_t *)(void *)g_rgba)[i] = 0xff000000u | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
    }
    return shown;
}
