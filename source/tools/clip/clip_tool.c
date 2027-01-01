/* clip_tool.c -- ExtendRR tools: the part of tools/clip/make_clip.py that is too slow for Python. For a computer.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   clip_tool make <out> <name> <pictures a second x 100> <bytes a picture> <channels> <sound: 16 bit 44.1 kHz | ->
 *             raw pictures, 400 x 240, 3 bytes a pixel, red first, on standard input
 *   clip_tool check <file>                  reads it as the player does, every picture and all of the sound
 *   clip_tool picture <file> <n>            picture n as PPM on standard output
 *   clip_tool raw <file>                    all pictures, as `make` takes them, on standard output
 *   clip_tool sound <file>                  its sound, 16 bit 44.1 kHz stereo, on standard output
 * Lines on standard error: "PICTURE n bytes" now and then, "DONE ...", or "ERROR ...". Exit 0 = good.
 */
#include "clip_enc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *what) { fprintf(stderr, "ERROR %s\n", what); return 1; }
static uint8_t *whole(const char *path, uint32_t most, uint32_t *n)
{
    FILE *f = fopen(path, "rb"); uint8_t *p = f ? malloc((size_t)most + 1) : NULL; size_t k = p ? fread(p, 1, (size_t)most + 1, f) : 0;
    if (f) fclose(f);
    if (!p || k > most) { free(p); return NULL; }
    *n = (uint32_t)k;
    return p;
}
static int check(const char *path, int how, uint32_t which)
{
    struct clip_file f; static struct clip_dec d; uint32_t n = 0;
    uint8_t *p = whole(path, CLIP_MOST, &n);
    if (!p) return fail("it cannot be read, or it is larger than 24 MB, more than the player takes");
    const char *bad = clip_open(&f, p, n);
    if (bad) return fail(bad);
    clip_dec_reset(&d);
    for (uint32_t i = 0; i < f.pictures && how != 3; i++) {
        if (clip_decode(&d, &f, i)) { fprintf(stderr, "ERROR picture %u is broken\n", (unsigned)i); return 1; }
        if (how && (how == 2 || i == which)) {
            static uint8_t o[CLIP_W * CLIP_H * 3]; const uint32_t *q = d.pic[d.cur];
            for (int k = 0; k < CLIP_W * CLIP_H; k++) { o[3 * k] = (uint8_t)(q[k] >> 16); o[3 * k + 1] = (uint8_t)(q[k] >> 8); o[3 * k + 2] = (uint8_t)q[k]; }
            if (how == 1) printf("P6\n%d %d\n255\n", CLIP_W, CLIP_H);
            if (fwrite(o, sizeof o, 1, stdout) != 1) return fail("cannot write");
        }
    }
    struct clip_snd s = { .next = UINT32_MAX }; int loud = 0;
    for (uint32_t at = 0; at < f.frames; at += 4096) {
        int16_t b[8192]; int k = f.frames - at < 4096 ? (int)(f.frames - at) : 4096;
        clip_sound(&s, &f, at, b, k);
        for (int i = 0; i < 2 * k; i++) if (abs(b[i]) > loud) loud = abs(b[i]);
        if (how == 3 && fwrite(b, 4, (size_t)k, stdout) != (size_t)k) return fail("cannot write");
    }
    fprintf(stderr, "DONE pictures=%u rate=%u seconds=%.2f channels=%d frames=%u peak=%d bytes=%u name=%s\n", (unsigned)f.pictures, (unsigned)f.rate_x100, f.pictures * 100.0 / f.rate_x100, f.ch, (unsigned)f.frames, loud, (unsigned)n, f.name);
    free(p);
    return 0;
}
static int make(char **a)
{
    const char *path = a[0], *name = a[1], *large = "it gets larger than 24 MB: make it shorter, or with --size smaller";
    uint32_t rate = (uint32_t)atoi(a[2]), target = (uint32_t)atoi(a[3]), frames = 0, n = 0, len = 0, most = 0, keys = 0; int ch = atoi(a[4]);
    static uint8_t rgb[CLIP_W * CLIP_H * 3]; static uint32_t at[CLIP_PICTURES + 1]; int16_t *pcm = NULL; double psnr = 0;
    uint8_t *all = malloc(CLIP_ENC_ROOM); struct clip_enc *e = clip_enc_new(target);
    if (!all || !e) return fail("no memory");
    if (rate < 500 || rate > 2500 || ch < 0 || ch > 2) return fail("5 to 25 pictures a second, no sound, mono or stereo");
    while (n < CLIP_PICTURES && fread(rgb, sizeof rgb, 1, stdin) == 1) {
        int key; uint32_t k = clip_enc_picture(e, rgb, CLIP_W * 3, 3, all + CLIP_ENC_AT + len, &key);
        at[n++] = len | (uint32_t)key << 31; len += k; psnr += clip_enc_psnr(e); keys += (uint32_t)key; if (k > most) most = k;
        if (len > CLIP_MOST) return fail(large);
        if (n % 20 == 0) fprintf(stderr, "PICTURE %u %u\n", (unsigned)n, (unsigned)len);
    }
    if (!n) return fail("no pictures came");
    at[n] = len;
    if (ch) {
        uint32_t k = 0; pcm = (int16_t *)(void *)whole(a[5], 200u << 20, &k);
        if (!pcm) return fail("its sound cannot be read");
        frames = k / 2 / (uint32_t)ch;
    }
    uint32_t size = clip_enc_file(all, at, n, rate, pcm, frames, ch, name);
    if (!size) return fail(large);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(all, size, 1, f) != 1 || fclose(f)) return fail("it cannot be written");
    fprintf(stderr, "DONE pictures=%u bytes=%u a_picture=%u most=%u keys=%u psnr=%.1f sound=%u\n", (unsigned)n, (unsigned)size, (unsigned)(len / n), (unsigned)most, (unsigned)keys, psnr / n, (unsigned)clip_u32(all + 28));
    clip_enc_free(e); free(all); free(pcm);
    return 0;
}
int main(int argc, char **argv)
{
    if (argc == 8 && !strcmp(argv[1], "make")) return make(argv + 2);
    if (argc == 3 && !strcmp(argv[1], "check")) return check(argv[2], 0, 0);
    if (argc == 4 && !strcmp(argv[1], "picture")) return check(argv[2], 1, (uint32_t)atoi(argv[3]));
    if (argc == 3 && !strcmp(argv[1], "raw")) return check(argv[2], 2, 0);
    if (argc == 3 && !strcmp(argv[1], "sound")) return check(argv[2], 3, 0);
    return fail("see the head of clip_tool.c");
}
