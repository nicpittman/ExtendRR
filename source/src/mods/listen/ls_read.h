/* ls_read.h -- ExtendRR: a song's file in small pieces, and its sound out of that, for whoever reads a song beside the decks (ls_file.c, ls_dec.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LS_READ_H
#define XRR_LS_READ_H
#include <stdint.h>
#include <stddef.h>
#include "../../platform/aac.h"

typedef int (*ls_may)(void);                     /* before each read: waits while a deck needs the stick; 0 = stop */
/* ---- ls_file.c. One thread ---- */
#define LS_WINDOW 65536u                         /* of the file in memory at a time */
#define LS_PIECE  16384u                         /* read at once; twice that while it goes straight on */
struct ls_file {
    int fd; uint32_t size, at, n, reads, worst_ms;        /* the window: n bytes from `at` */
    ls_may may;
    int stop;                                    /* may() said so, or the stick is gone (2) */
    uint8_t *b;                                  /* LS_WINDOW */
};
int  ls_file_open(struct ls_file *f, const char *path, ls_may may);    /* 0 */
void ls_file_close(struct ls_file *f);
/* `want` bytes from `at` (at most LS_PIECE); *have = so many are there: fewer at the end of the file. NULL = none, look at stop */
const uint8_t *ls_file_get(struct ls_file *f, uint32_t at, uint32_t want, uint32_t *have);
static inline uint32_t ls_be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }

/* ---- ls_dec.c. One thread ---- */
enum { LS_NO_FILE = 1, LS_NO_FORMAT, LS_NO_MEMORY, LS_NO_STICK, LS_NOT_NOW };            /* why not */
#define LS_MOST 1152                             /* frames of one ls_dec_read */
struct ls_dec {
    struct ls_file f;
    int kind, ch, bits, flt, big;
    uint32_t rate, frames, ms;                   /* its own rate, its length */
    void *lib;                                   /* the decoder's */
    uint32_t pos;                                /* the next byte (MP3, FLAC) or frame (WAV, AIFF) */
    uint32_t first, head, vbytes; int spf, drop, toc, bad; float flen; uint8_t table[100];         /* MP3 */
    struct mp4_song mp4; struct aac aac;         /* AAC: pos counts its frames, drop as for MP3 */
};
int  ls_dec_open(struct ls_dec *d, const char *path, uint32_t secs, ls_may may);   /* 0 or LS_NO_*; then nothing is open */
void ls_dec_close(struct ls_dec *d);
int  ls_dec_seek(struct ls_dec *d, uint32_t ms);                             /* 0 */
int  ls_dec_read(struct ls_dec *d, int16_t *out);                            /* so many frames, left and right; 0 = the end; -1 = stopped, or broken */

/* ---- ls_out.c ---- */
extern volatile unsigned ls_held;                /* the press that is held, 0 = none: without it nothing sounds, whatever else goes on */
#endif
