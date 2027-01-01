/* movie_tool.c -- ExtendRR tools: the part of tools/clip/make_movie.py that is too slow for Python. For a computer.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   movie_tool pictures <part> <pictures a second x 100> <bytes a picture> <pictures> <fill: 0 | 1>
 *             raw pictures, 400 x 240, 3 bytes a pixel, red first, on standard input; fill: with fewer of them the last one stays to the end
 *   movie_tool join <out> <name> <pictures a second x 100> <channels> <part> ...
 *             the parts in their order, and their sound, 16 bit 44.1 kHz, on standard input. Where it ends too early the film is silent
 *   movie_tool check <file>                 reads it as the player does, every picture and all of the sound
 *   movie_tool picture <file> <n>           picture n as PPM on standard output
 *   movie_tool sound <file>                 its sound, 16 bit 44.1 kHz stereo, on standard output
 * Lines on standard error: "PICTURE n bytes" and "PIECE n" now and then, "DONE ...", or "ERROR ...". Exit 0 = good.
 */
#include "movie_enc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *what) { fprintf(stderr, "ERROR %s\n", what); return 1; }
static int put(FILE *f, const uint8_t *p, uint32_t n) { return fwrite(p, 1, n, f) == n; }

static int pictures(char **a)
{
    static uint8_t rgb[CLIP_W * CLIP_H * 3]; uint32_t rate = (uint32_t)atoi(a[1]), want = (uint32_t)atoi(a[3]), n = 0; unsigned long long all = 0; int fill = atoi(a[4]), more = 1;
    if (rate < 500 || rate > 2500) return fail("5 to 25 pictures a second");
    FILE *f = fopen(a[0], "wb"); struct movie_pics *m = movie_pics_new((uint32_t)atoi(a[2]), rate);
    if (!f || !m) return fail(f ? "no memory" : "the part can not be written");
    while (more && n < want) {
        int full = 0; const uint8_t *p; uint8_t h[4];
        while (!full && n < want) {
            if (more) more = fread(rgb, sizeof rgb, 1, stdin) == 1;
            if (!more && (!fill || !n)) break;
            full = movie_pics_add(m, rgb, CLIP_W * 3, 3); n++;
        }
        uint32_t k = movie_pics_piece(m, &p);
        if (!k) break;
        for (int i = 0; i < 4; i++) h[i] = (uint8_t)(k >> 8 * i);
        if (!put(f, h, 4) || !put(f, p, k)) return fail("the disk is full");
        all += k; more |= fill;
        fprintf(stderr, "PICTURE %u %llu\n", (unsigned)n, all);
    }
    if (!n) return fail("no pictures came");
    if (fclose(f)) return fail("the disk is full");
    fprintf(stderr, "DONE pictures=%u bytes=%llu psnr=%.1f\n", (unsigned)n, all, movie_pics_psnr(m));
    movie_pics_free(m);
    return 0;
}
static int join(int n, char **a)
{
    static uint8_t piece[MOVIE_LARGE], head[MOVIE_HEAD]; static int16_t lr[2 * (MOVIE_PER * CLIP_RATE / 5 + 1)]; const uint8_t *p; int ch = atoi(a[3]); uint32_t k, pieces = 0; unsigned long long heard = 0, all = MOVIE_HEAD;
    struct movie_make *m = movie_make_new((uint32_t)atoi(a[2]), ch); FILE *o = fopen(a[0], "wb");
    if (!m || !o) return fail(m ? "it can not be written" : "5 to 25 pictures a second, no sound, mono or stereo");
    if (!put(o, head, sizeof head)) return fail("the disk is full");
    for (int i = 4; i < n; i++) {
        FILE *f = fopen(a[i], "rb"); uint8_t h[4];
        if (!f) return fail("a part is missing");
        while (fread(h, 4, 1, f) == 1) {
            if ((k = clip_u32(h)) > sizeof piece || k < CLIP_HEAD || fread(piece, 1, k, f) != k) return fail("a part is damaged");
            uint32_t frames = movie_make_wants(m, piece); size_t got = 0;
            if (frames > sizeof lr / sizeof *lr / 2) return fail("a part is damaged");
            if (ch) { got = fread(lr, 2 * (size_t)ch, frames, stdin); memset(lr + got * (size_t)ch, 0, (frames - got) * 2 * (size_t)ch); }
            heard += got;
            if (!(k = movie_make_piece(m, piece, k, lr, &p))) return fail("it gets larger than 4 GB, more than a stick with FAT32 holds in one file, or a part is damaged");
            if (!put(o, p, k)) return fail("the disk is full");
            all += k; if (++pieces % 50 == 0) fprintf(stderr, "PIECE %u %llu\n", (unsigned)pieces, all);
        }
        fclose(f);
    }
    if (!(k = movie_make_end(m, a[1], head, &p))) return fail("no pictures came");
    if (!put(o, p, k) || fseek(o, 0, SEEK_SET) || !put(o, head, sizeof head) || fclose(o)) return fail("the disk is full");
    fprintf(stderr, "DONE pieces=%u pictures=%u bytes=%llu sound=%llu\n", (unsigned)pieces, (unsigned)clip_u32(head + 16), all + k, heard);
    movie_make_free(m);
    return 0;
}
/* how: 0 all of it, 1 picture `which`, 2 the sound */
static int check(const char *path, int how, uint32_t which)
{
    static uint8_t head[MOVIE_HEAD], piece[MOVIE_LARGE]; static struct clip_dec d; struct movie_file m; struct clip_file c; struct clip_snd s = { .next = UINT32_MAX }; int loud = 0; const char *bad;
    FILE *f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END)) return fail("it can not be read");
    long size = ftell(f); rewind(f);
    if (size < 0 || fread(head, 1, sizeof head, f) != sizeof head) return fail("it can not be read");
    if ((bad = movie_head(&m, head, (uint64_t)size))) return fail(bad);
    uint8_t *list = malloc(movie_list_bytes(&m));
    if (!list || fseek(f, (long)m.list, SEEK_SET) || fread(list, 1, movie_list_bytes(&m), f) != movie_list_bytes(&m)) return fail("it can not be read");
    if ((bad = movie_list(&m, head, list))) return fail(bad);
    clip_dec_reset(&d);
    for (uint32_t i = how == 1 ? which / m.per : 0; i < m.pieces; i++) {
        uint32_t from = movie_piece_from(&m, i), n = movie_piece_from(&m, i + 1) - from;
        if (fseek(f, (long)from, SEEK_SET) || fread(piece, 1, n, f) != n) return fail("it can not be read");
        if ((bad = movie_piece(&m, i, piece, n, &c))) { fprintf(stderr, "ERROR piece %u: %s\n", (unsigned)i, bad); return 1; }
        d.shown = -1; s.next = UINT32_MAX;
        for (uint32_t k = 0; how != 2 && k < c.pictures; k++) {
            if (clip_decode(&d, &c, k)) { fprintf(stderr, "ERROR picture %u is broken\n", (unsigned)(i * m.per + k)); return 1; }
            if (how != 1 || i * m.per + k != which) continue;
            printf("P6\n%d %d\n255\n", CLIP_W, CLIP_H);
            for (int q = 0; q < CLIP_W * CLIP_H; q++) { uint32_t v = d.pic[d.cur][q]; putchar((int)(v >> 16 & 255)); putchar((int)(v >> 8 & 255)); putchar((int)(v & 255)); }
            return fflush(stdout) ? fail("cannot write") : 0;
        }
        for (uint32_t at = 0; at < c.frames; at += 4096) {
            int16_t b[8192]; int k = c.frames - at < 4096 ? (int)(c.frames - at) : 4096;
            clip_sound(&s, &c, at, b, k);
            for (int q = 0; q < 2 * k; q++) if (abs(b[q]) > loud) loud = abs(b[q]);
            if (how == 2 && fwrite(b, 4, (size_t)k, stdout) != (size_t)k) return fail("cannot write");
        }
    }
    fprintf(stderr, "DONE pictures=%u rate=%u seconds=%.2f channels=%d frames=%u pieces=%u largest=%u peak=%d bytes=%u name=%s\n", (unsigned)m.pictures, (unsigned)m.rate_x100, m.frames / (double)CLIP_RATE, m.ch, (unsigned)m.frames,
            (unsigned)m.pieces, (unsigned)m.most, loud, (unsigned)m.size, m.name);
    return 0;
}
int main(int c, char **v)
{
    if (c == 7 && !strcmp(v[1], "pictures")) return pictures(v + 2);
    if (c >= 7 && !strcmp(v[1], "join")) return join(c - 2, v + 2);
    if (c == 3 && !strcmp(v[1], "check")) return check(v[2], 0, 0);
    if (c == 4 && !strcmp(v[1], "picture")) return check(v[2], 1, (uint32_t)atoi(v[3]));
    if (c == 3 && !strcmp(v[1], "sound")) return check(v[2], 2, 0);
    return fail("see the top of movie_tool.c");
}
