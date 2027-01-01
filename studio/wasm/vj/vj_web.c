/* vj_web.c -- ExtendRR Studio: the pictures of VJ View behind a set video (js/setvideo/vj.js).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * source/src/mods/visual, unchanged, as WebAssembly without the rest of the mod. The page works out the three bands of the
 * recording and its beats, writes them into room() and says for each picture which stretch belongs to which deck. No imports.
 */
#define VIS_WEB 1                              /* no loaded-title metadata or libc formatting in the video-only renderer */
#include "../../../source/src/ask/visual_draw.h"
#define EXPORT(name) __attribute__((export_name(#name), visibility("default")))

__attribute__((no_builtin("memset"))) void *memset(void *d, int c, __SIZE_TYPE__ n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
__attribute__((no_builtin("memcpy"))) void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }

struct said {                             /* what the page says about one deck, all of 32 bits */
    uint32_t bands, band_count, beats, nbeats, pos_smp, level, bpm_x100, gen;      /* level 0..256; gen: another number for every song */
};
static struct said g_said[2];
static struct vis_canvas g_c;
static struct vis_state g_s;
static uint32_t g_rgba[VIS_W * VIS_H];

EXPORT(said) struct said *vj_said(void) { return g_said; }
EXPORT(pixels) uint32_t *vj_pixels(void) { return g_rgba; }
EXPORT(reset) void vj_reset(void) { vis_reset(&g_c); }
EXPORT(scenes) int vj_scenes(void) { return VIS_SCENES; }
EXPORT(name) const char *vj_name(int scene) { return vis_scene_name(scene); }

/* memory for the bands and beats of a recording, once for each: the address of so many bytes, 0 = there is none */
EXPORT(room) uint32_t vj_room(uint32_t bytes)
{
    static uint32_t from, size;
    if (!from) from = (uint32_t)__builtin_wasm_memory_size(0) << 16;
    if (bytes > size) {
        if (__builtin_wasm_memory_grow(0, (bytes - size + 65535) >> 16) == (__SIZE_TYPE__)-1) return 0;
        size += (bytes - size + 65535) & ~65535u;
    }
    return from;
}

/* one picture -> the scene it shows */
EXPORT(frame) int vj_frame(uint32_t now_ms, int scene, uint32_t seed)
{
    for (int i = 0; i < 2; i++) {
        struct vis_deck *k = &g_s.deck[i]; const struct said *a = &g_said[i];
        *k = (struct vis_deck){ 0 };
        k->have = VIS_PLAY | VIS_LEVEL | VIS_POS;
        k->playing = a->level > 0; k->level = a->level; k->pos_smp = a->pos_smp; k->load_gen = a->gen;
        if (a->band_count >= 150) { k->have |= VIS_WAVE; k->bands = (const uint8_t *)(uintptr_t)a->bands; k->band_count = a->band_count; }
        if (a->nbeats >= 2) { k->have |= VIS_GRID; k->beats = (const struct vis_beat *)(uintptr_t)a->beats; k->nbeats = a->nbeats; }
        if (a->bpm_x100) { k->have |= VIS_BPM; k->bpm_x100 = a->bpm_x100; }
    }
    g_s.now_ms = now_ms; g_s.scene = (uint8_t)scene; g_s.no_text = 1; g_s.seed = seed;
    int shown = vis_draw(&g_s, &g_c);
    for (int i = 0; i < VIS_W * VIS_H; i++) {
        uint32_t c = g_c.px[i], r = c >> 11, g = c >> 5 & 63, b = c & 31;
        g_rgba[i] = 0xff000000u | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
    }
    return shown;
}
