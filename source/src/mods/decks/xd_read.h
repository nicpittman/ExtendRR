/* xd_read.h -- ExtendRR: a song's file into memory, and its sound out of that: MP3, FLAC, WAV, AIFF, AAC. For any module that needs samples (xd_file.c, xd_rate.c, xd_dec.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_XD_READ_H
#define XRR_XD_READ_H
#include "../../core/xrr.h"
#include "../../platform/aac.h"
#include "decks.h"

typedef struct { float l, r; } xd_f2;            /* the player's Float2 */

/* ---- xd_file.c ---- */
#define XD_PIECE   65536u
#define XD_MAX_MB  96u                           /* one song's file at most ... */
#define XD_LEAVE_MB 80u                          /* ... and this much memory is left for the player */
struct xd_file {
    uint8_t *p; volatile uint32_t size; uint32_t room;
    volatile uint32_t got;                       /* bytes that are in p */
    int fd;
    volatile uint32_t read_ms, worst_ms;         /* time spent in read(), the longest one */
    int slow;                                    /* pieces in a row that took too long */
};
int  xd_file_open(struct xd_file *f, const char *path);      /* enum xd_why */
int  xd_file_piece(struct xd_file *f);           /* reads one: 1 = more to come, 0 = it is all here, -1 = the read failed, -2 = the stick is too slow */
void xd_file_drop(struct xd_file *f);            /* its memory; the numbers stay for the log */
void xd_file_close(struct xd_file *f);

/* ---- xd_rate.c: 48000 to 44100 ---- */
#define XD_RATE_TAPS 64
#define XD_RATE_MOST 1152                        /* new frames in one go */
#define XD_RATE_IN   2560                        /* old ones kept: 1254 for those, 64 around them, and room for one MP3 frame more */
struct xd_rate { xd_f2 in[XD_RATE_IN]; int32_t at, n, end; };            /* old frames at .. at + n; end: the song had no more there, 0 = not seen yet */
uint32_t xd_rate_len(uint32_t old);              /* how many new frames a song of that many old ones has */
int  xd_rate_read(struct xd_rate *r, uint32_t from, xd_f2 *out, int n, int (*get)(void *who, uint32_t from, xd_f2 *out, int n), void *who);

/* ---- xd_dec.c: all of it on one thread. Frames are the file's own ---- */
enum { XD_FMT_MP3 = 1, XD_FMT_FLAC, XD_FMT_PCM, XD_FMT_AAC };
struct xd_feed { volatile int stop; };
struct xd_dec {
    int kind;                                    /* 0 = closed */
    struct xd_feed *feed;                        /* fixed deck's channel; NULL for a standalone, complete file */
    const uint8_t *p; uint32_t size; const volatile uint32_t *got;
    uint32_t rate;                               /* of the file: 44100 or 48000 */
    volatile uint32_t frames;                    /* the file's own, known so far; all of them once `whole` */
    volatile int whole;
    void *lib;                                   /* mpg123_handle / drflac */
    /* MP3: where every frame starts, found while the file comes in */
    uint32_t *at; volatile uint32_t nat; uint32_t room, scan, head; int spf;
    uint32_t fed, next, held;                    /* frame to feed next, frame that comes out next, frame in pcm */
    int16_t pcm[1152 * 2];
    /* FLAC */
    uint32_t pos, flac_at, fl_need; int ch;
    /* WAV, AIFF */
    uint32_t data; int bits, big, flt;
    /* AAC: pcm and held as for MP3 */
    struct mp4_song mp4; struct aac aac;
    struct xd_rate r;
};
#define XD_NOT_YET  (-1)
#define XD_BROKEN   (-2)
const char *xd_dec_format(const struct xd_dec *d);     /* "FLAC" and so on, for the log */
int  xd_dec_open(struct xd_dec *d, const uint8_t *p, uint32_t size, const volatile uint32_t *got);   /* XD_OK, XD_W_FORMAT, XD_W_BUSY = more of the file first */
void xd_dec_scan(struct xd_dec *d);              /* more of the file is here */

int  xd_dec_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n);        /* frames, 0 = the end, or XD_NOT_YET, XD_BROKEN */
void xd_dec_close(struct xd_dec *d);
/* the same at 44100 a second, whatever the file has (xd_rate.c): this is what the extra decks play */
int  xd_dec_read44(struct xd_dec *d, uint32_t from, xd_f2 *out, int n);
uint32_t xd_dec_len44(const struct xd_dec *d);
int  xd_mp3_known(void);                         /* 1 = the player's decoder can be called */

#endif
