/* host_beatx_test.c -- ExtendRR: Backspin and Rev Roll never play a piece of the other song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real xrr_bfx.c and beatx.c against a stand-in for the player's Beat FX manager. Deck 1 plays
 * nothing but +0.25, deck 2 nothing but -0.5, so one frame of the wrong song is seen at once.
 */
#include "host.h"

static void (*g_hook)(void *, float *, int, int);
static void fake_operate(void *mgr, float *music, int n, int b);
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return 0; }
int xrr_inline_hook(uint32_t t, uint32_t w0, uint32_t w1, void *fn, void **orig) { (void)t; (void)w0; (void)w1; g_hook = (void (*)(void *, float *, int, int))fn; *orig = (void *)fake_operate; return 0; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_beatfx_on(void) { return 0; }
#include "../src/abi/rr108.h"
#define g_blocks bfx_blocks
#include "../src/core/xrr_bfx.c"
#undef g_blocks
#include "../src/mods/beatx/beatx.c"

#define N 64
static uint32_t rate(void *self) { (void)self; return 48000; }
static uint32_t vt[16];
static _Alignas(8) char obj[128], mgr[256];
static void put(void *p, int o, float v) { memcpy((char *)p + o, &v, 4); }
/* what the player does once per block: music * G + the effect; G = 0 while ON */
static void fake_operate(void *m, float *music, int n, int b)
{
    (void)b; static float out[2 * N];
    float G; memcpy(&G, (char *)m + 136, 4);
    bx_exec(obj, music, out, n);
    for (int i = 0; i < 2 * n; i++) music[i] = music[i] * G + out[i];
}
static const float SONG[2] = { 0.25f, -0.5f };
static int g_ch, g_wrong, g_played;                 /* frames that hold anything of the other song; frames that are not just the song (silence of a spin) */
static void play(int blocks, int on)
{
    float x[2 * N];
    obj[56] = (char)on;
    put(mgr, 136, on ? 0.f : 1.f);
    for (int k = 0; k < blocks; k++) {
        *(volatile int32_t *)mgr = g_ch;
        for (int i = 0; i < 2 * N; i++) x[i] = SONG[g_ch];
        g_hook(mgr, x, N, 0);
        for (int i = 0; i < 2 * N; i++) {
            float q = x[i] / SONG[g_ch];            /* own song: 0 (silence) .. 1 */
            if (!(q > -1e-5f && q < 1.00001f)) g_wrong++;
            else if (q < 0.99f) g_played++;
        }
    }
}

int main(void)
{
    *(uint32_t *)((char *)vt + 16) = (uint32_t)(uintptr_t)rate;
    *(uint32_t *)obj = (uint32_t)(uintptr_t)vt;
    put(obj, 24, 1.f); *(volatile uint32_t *)(obj + 28) = 0; memcpy(obj + 28, &(unsigned){ 250 }, 4);
    obj[76] = 1;                                    /* a type with a tail: called while OFF too */
    mgr[156] = 1;
    CHECK(beatx_init() == 0, "beatx loads");
    for (int x = 1; x <= 2; x++) {
        char t[96];
        xrr_beatx_set(0); g_ch = 0; play(4, 0); xrr_beatx_set(x);
        play(2000, 0); g_wrong = g_played = 0;
        g_ch = 1; play(1, 0); play(600, 1);
        snprintf(t, sizeof t, "%s: switch moved just before ON: nothing of the other song", NAME[x]); CHECK(!g_wrong, t);
        snprintf(t, sizeof t, "%s: it does start once its length is there", NAME[x]); CHECK(g_played > 100, t);
        g_wrong = g_played = 0;
        g_ch = 0; play(600, 1);
        snprintf(t, sizeof t, "%s: switch moved while ON: nothing of the other song", NAME[x]); CHECK(!g_wrong, t);
        CHECK(g_played > 100, "it starts again on the new channel");
        g_wrong = 0; for (int k = 0; k < 40; k++) { g_ch ^= 1; play(7 * k % 50 + 1, k % 3 != 0); }
        snprintf(t, sizeof t, "%s: switch to and fro, ON and OFF: nothing of the other song", NAME[x]); CHECK(!g_wrong, t);
    }
    RESULT();
}
