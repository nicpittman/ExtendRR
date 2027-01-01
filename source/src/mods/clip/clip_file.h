/* clip_file.h -- ExtendRR: a short film for VJ View, the file and its pictures.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player has no video decoder, and a real one (MPEG-1) takes about as much of the processor as the dearest picture of VJ
 * View alone. So a film is made ready on a computer (tools/clip) in a form that is nearly only copying: each picture is a small
 * box of building blocks, and a list which block goes where, or which part of the picture before stays or moves.
 *
 * Pure C: no player addresses, no memory requests, no clock, no log. The same code runs on the player, in the tools and in the
 * browser. The file comes from a stick and may hold anything: nothing in it is believed before it is compared with what was read.
 *
 * The file, NAME.rrclip, all numbers little endian:
 *    0  8  "RRCLIP1\n"
 *    8  4  bytes of the whole file: half a copy is seen at once
 *   12  4  CRC-32 (as zlib's) of everything from byte 16 on
 *   16  2  width, 400           18  2  height, 240
 *   20  4  pictures             24  2  pictures a second x 100, 500 to 2500
 *   26  2  channels of sound, 0 to 2                28  4  frames of sound, 44.1 kHz
 *   32  4  where the sound begins (0 = none)        36  4  0
 *   40 24  its name, UTF-8, ended by a 0
 *   64  4 for each picture and one more: where it begins; bit 31: a key picture, it needs none before it. The first is one.
 *
 * A picture: flags (1 key, 2 new cells, 4 new tiles, 8 nothing changed: no more bytes), then with 2: how many cells - 1 and for each 6
 * bytes, four times brightness (left, right, below left, below right), blue, red, as in JPEG; with 4: how many tiles - 1 and for each
 * four cells, in the same order; then two signed bytes, how far the whole picture moved, right and down. A cell is 2 x 2 pixels, a tile
 * 4 x 4. Then the blocks of 8 x 8, row by row, each with a code of 2 bits, for SPLIT four more for its 4 x 4 parts. The codes stand in
 * words of 16 bits, the first in the highest bits; a word is read when its first code is needed.
 *             8 x 8                                   4 x 4
 *   0 STAY    as in the picture before                the same
 *   1 MOVE    a byte: from there, right x 16 + down, each - 8, added to the move of the whole
 *   2 TILE    a byte: that tile, twice as large       a byte: that tile
 *   3 SPLIT   four codes follow                       four bytes: four cells
 *
 * The sound: IMA ADPCM in blocks of 256 frames: for each channel its first value (2 bytes), its step (1), 0; then 4 bits a sample, for
 * stereo left in the low half and right in the high half of a byte, for mono two samples in a byte, the first one low.
 */
#ifndef XRR_CLIP_FILE_H
#define XRR_CLIP_FILE_H
#include <stddef.h>
#include <stdint.h>

#define CLIP_W      400
#define CLIP_H      240
#define CLIP_HEAD   64
#define CLIP_RATE   44100
#define CLIP_BLOCK  256                   /* frames of sound */
#define CLIP_MOST   (24u << 20)           /* bytes of a file, about 2 minutes: more is not read */
#define CLIP_PICTURES 20000u
#define CLIP_KEYS   40                    /* a key picture at least this often */

enum { CLIP_KEY = 1, CLIP_CELLS = 2, CLIP_TILES = 4, CLIP_SAME = 8 };
enum { CLIP_STAY, CLIP_MOVE, CLIP_TILE, CLIP_SPLIT };

struct clip_file {                        /* a file that was looked through; all of it points into p */
    const uint8_t *p; uint32_t size;
    uint32_t pictures, rate_x100;
    const uint8_t *at;                    /* the table */
    const uint8_t *sound; uint32_t frames; int ch;           /* ch 0 = silent */
    char name[24];
};
struct clip_dec {                         /* 790 KB: static or one allocation */
    uint32_t pic[2][CLIP_W * CLIP_H];     /* 0x00RRGGBB; pic[cur] = the picture */
    int cur, shown;                       /* shown: its number, -1 = none yet */
    uint32_t cell[256][4], tile[256][16];
};

static inline uint32_t clip_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint32_t clip_u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static inline uint32_t clip_sound_bytes(uint32_t frames, int ch) { return (frames + CLIP_BLOCK - 1) / CLIP_BLOCK * (uint32_t)(ch * (4 + CLIP_BLOCK / 2)); }

uint32_t clip_crc(uint32_t crc, const uint8_t *p, uint32_t n);      /* start with 0 */
/* NULL = good, and *f says what is in it; else what is wrong, in words for the log and the tools */
const char *clip_open(struct clip_file *f, const uint8_t *p, uint32_t n);
void clip_dec_reset(struct clip_dec *d);
/* The next picture to make so that number n can follow: n itself when it is a key or shown + 1, else what is in between; -1 = none, it is there */
int  clip_next(const struct clip_dec *d, const struct clip_file *f, uint32_t n);
int  clip_decode(struct clip_dec *d, const struct clip_file *f, uint32_t n);      /* 0 = d->pic[d->cur] is picture n; -1 = it is broken, the last good one stays */
/* A picture by itself, n bytes at p, for the tools too */
int  clip_decode_bytes(struct clip_dec *d, const uint8_t *p, uint32_t n);
void clip_cell_rgb(const uint8_t *c, uint32_t *px);          /* a cell's four pixels */

/* The sound: frame `from` and the ones after it, n of them, L and R in turn (mono: twice the same). Keeps its place in s */
struct clip_snd { uint32_t next; int32_t v[2]; int step[2]; };
void clip_sound(struct clip_snd *s, const struct clip_file *f, uint32_t from, int16_t *lr, int n);
int  clip_adpcm_step(int32_t *v, int *step, int code);       /* for the tools: -> the new value */
int  clip_adpcm_code(int32_t v, int step, int32_t want);
#endif
