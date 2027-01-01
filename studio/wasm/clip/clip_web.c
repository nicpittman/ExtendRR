/* clip_web.c -- ExtendRR Studio: the clip page's own small WASM (clip.wasm). It holds ExtendRR' code for a film as it is: the encoder
 * of source/tools/clip and the reader that runs on the player (source/src/mods/clip/clip_dec.c). Nothing about the format is written
 * a second time here or in the page.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One film at a time, in one instance: make_*: a film from pictures; look_*: a finished file. movie_web.c: long ones. build-clip.sh builds it.
 */
#include <string.h>
#include "../../../source/tools/clip/clip_enc.h"
#define OUT(name) __attribute__((export_name(#name))) name
#define SOUND_MOST (CLIP_RATE * 60 * 5)                       /* frames: a clip of the smallest pictures is shorter */

static uint8_t g_file[CLIP_ENC_ROOM], g_rgba[CLIP_W * CLIP_H * 4];
static uint32_t g_at[CLIP_PICTURES + 1], g_n, g_len, g_size;
static int16_t g_pcm[SOUND_MOST * 2];
static char g_text[96];
static struct clip_enc *g_enc; static double g_psnr;
static struct clip_file g_f; static struct clip_dec g_d; static struct clip_snd g_s;

uint8_t *OUT(file_at)(void) { return g_file; }                /* the finished file, or where one to look at belongs */
uint8_t *OUT(rgba_at)(void) { return g_rgba; }                /* a picture, 400 x 240, in and out */
int16_t *OUT(pcm_at)(void) { return g_pcm; }                  /* sound, left and right in turn, in and out */
char *OUT(text_at)(void) { return g_text; }                   /* a name in; a reason out */
int OUT(most)(int what) { return what == 0 ? (int)CLIP_MOST : what == 1 ? SOUND_MOST : (int)CLIP_PICTURES; }

void web_show(const uint32_t *px)
{
    for (int i = 0; i < CLIP_W * CLIP_H; i++) { g_rgba[4 * i] = (uint8_t)(px[i] >> 16); g_rgba[4 * i + 1] = (uint8_t)(px[i] >> 8); g_rgba[4 * i + 2] = (uint8_t)px[i]; g_rgba[4 * i + 3] = 255; }
}
int OUT(make_begin)(int target)
{
    clip_enc_free(g_enc); g_enc = clip_enc_new((uint32_t)target); g_n = g_len = g_size = 0; g_psnr = 0;
    return g_enc ? 0 : -1;
}
/* the picture at rgba_at(); -> bytes so far, 0 = it gets too large. The picture as the player will show it is at rgba_at() then */
int OUT(make_picture)(void)
{
    int key;
    if (!g_enc || g_n >= CLIP_PICTURES || g_len > CLIP_MOST) return 0;
    uint32_t k = clip_enc_picture(g_enc, g_rgba, CLIP_W * 4, 4, g_file + CLIP_ENC_AT + g_len, &key);
    g_at[g_n++] = g_len | (uint32_t)key << 31; g_len += k; g_psnr += clip_enc_psnr(g_enc);
    const struct clip_dec *d = clip_enc_shown(g_enc); web_show(d->pic[d->cur]);
    return g_len > CLIP_MOST ? 0 : (int)g_len;
}
/* sound at pcm_at(), name at text_at(); -> bytes at file_at(), 0 = too large */
int OUT(make_end)(int rate_x100, int frames)
{
    if (!g_enc || !g_n || rate_x100 < 500 || rate_x100 > 2500 || frames < 0 || frames > SOUND_MOST) return 0;
    g_at[g_n] = g_len; g_text[sizeof g_text - 1] = 0;
    g_size = clip_enc_file(g_file, g_at, g_n, (uint32_t)rate_x100, g_pcm, (uint32_t)frames, 2, g_text);
    clip_enc_free(g_enc); g_enc = NULL;
    return (int)g_size;
}
double OUT(make_quality)(void) { return g_n ? g_psnr / g_n : 0; }      /* dB */

/* the file at file_at(); 0 = whole, every picture of it can be read. Else the reason is at text_at() */
int OUT(look_open)(int size)
{
    const char *bad = size < 0 || (uint32_t)size > CLIP_MOST ? "it is larger than 24 MB, the limit of the player" : clip_open(&g_f, g_file, (uint32_t)size);
    clip_dec_reset(&g_d); g_s.next = UINT32_MAX;
    for (uint32_t i = 0; !bad && i < g_f.pictures; i++) if (clip_decode(&g_d, &g_f, i)) bad = "a picture is broken";
    if (bad) { strncpy(g_text, bad, sizeof g_text - 1); memset(&g_f, 0, sizeof g_f); return -1; }
    clip_dec_reset(&g_d); memcpy(g_text, g_f.name, sizeof g_f.name);
    return 0;
}
int OUT(look_what)(int what) { return what == 0 ? (int)g_f.pictures : what == 1 ? (int)g_f.rate_x100 : what == 2 ? g_f.ch : (int)g_f.frames; }
int OUT(look_picture)(int n)                                  /* 0 = it is at rgba_at() */
{
    if (n < 0 || (uint32_t)n >= g_f.pictures) return -1;
    for (int k; (k = clip_next(&g_d, &g_f, (uint32_t)n)) >= 0; ) if (clip_decode(&g_d, &g_f, (uint32_t)k)) return -1;
    web_show(g_d.pic[g_d.cur]);
    return 0;
}
int OUT(look_sound)(int from, int n)                          /* -> frames at pcm_at() */
{
    if (from < 0 || n < 0 || n > SOUND_MOST || (uint32_t)from >= g_f.frames || !g_f.ch) return 0;
    if ((uint32_t)n > g_f.frames - (uint32_t)from) n = (int)(g_f.frames - (uint32_t)from);
    clip_sound(&g_s, &g_f, (uint32_t)from, g_pcm, n);
    return n;
}
