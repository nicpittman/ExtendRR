/* movie_file.h -- ExtendRR: a long film from the stick, the file. Its pictures and its sound are those of a clip (../clip/clip_file.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A clip is read whole into memory; a film of 90 minutes has over 1 GB. So it is a row of pieces of 2 seconds, and each piece is a whole
 * clip by itself: its own check, its own list of pictures, the first one a key picture, its own sound. Whoever has a piece can show and
 * play all of it, and a jump to the start of any piece costs one read. The other end of the name, .rrmovie, and other first letters:
 * an older RRMODS never takes one for a clip.
 *
 * Pure C, as clip_file.h: the same code on the player, in the tools and in the browser. Nothing in the file is believed.
 *
 * The file, NAME.rrmovie, all numbers little endian:
 *    0  8  "RRMOVIE1"
 *    8  4  bytes of the whole file. So it stays below 4 GB, as every file on a stick with FAT32
 *   12  4  CRC-32 of bytes 16 to 95 and then of the list. Each piece has its own
 *   16  4  pictures             20  2  pictures a second x 100, 500 to 2500      22  2  channels of sound, 0 to 2
 *   24  4  pieces               28  4  pictures in a piece, in all but the last one, 1 to 100
 *   32  4  where the list begins: behind the last piece                          36  4  bytes of the largest piece
 *   40 24  its name, UTF-8, ended by a 0                                          64 32  0
 *   96     the pieces, one behind the other, each a file as clip_file.h has it
 *          the list: for each piece where it begins, 4 bytes, and one more: where the list begins
 * The sound of a piece is as long as its pictures. Frame n of the film is n / 44100 seconds after its start, with sound or without.
 *
 * A clip (NAME.rrclip) can be played as a film too: it is one of ONE piece, the whole file, at most CLIP_MOST bytes. It has no list, and
 * its sound may be shorter or longer than its pictures: they say how long it is, as in VJ View.
 */
#ifndef XRR_MOVIE_FILE_H
#define XRR_MOVIE_FILE_H
#include "../clip/clip_file.h"

#define MOVIE_HEAD   96
#define MOVIE_PIECE  40                    /* pictures in a piece, as the tools make them */
#define MOVIE_PER    100u                  /* and at the most */
#define MOVIE_LARGE  (2u << 20)            /* bytes of a piece, at the most */
#define MOVIE_PIECES 20000u
#define MOVIE_FRAMES (12u * 3600 * CLIP_RATE)      /* 12 hours: every number of frames fits in 31 bits */

struct movie_file {                        /* a head that was looked through */
    uint32_t size, pictures, rate_x100, pieces, per, list, most, frames; int ch, clip;      /* clip: it is one, all of it one piece */
    const uint8_t *at;                     /* the list, once movie_list was asked; NULL before */
    char name[24];
};
static inline uint32_t movie_list_bytes(const struct movie_file *m) { return 4 * (m->pieces + 1); }
/* NULL = good, else what is wrong, in words for the log and the tools. size: what the file has */
const char *movie_head(struct movie_file *m, const uint8_t *head, uint64_t size);
/* a clip as a film of one piece: h has the first CLIP_HEAD bytes of it. What only the whole file can tell is asked later, by movie_piece */
const char *movie_clip(struct movie_file *m, const uint8_t *h, uint64_t size);
/* the same head once more, and movie_list_bytes() from m->list on; list stays where it is, m points into it */
const char *movie_list(struct movie_file *m, const uint8_t *head, const uint8_t *list);
/* piece i, n bytes at p: is it whole, and the one that belongs there? */
const char *movie_piece(const struct movie_file *m, uint32_t i, const uint8_t *p, uint32_t n, struct clip_file *c);
/* its first `got` bytes are here: 1 = its first picture is among them, and c has that one alone. The check sum needs all of the piece, so a
 * byte that went wrong on the way may be seen for as long as the rest takes. A film's only: a clip is shown when all of it is there */
int movie_piece_first(const struct movie_file *m, uint32_t i, const uint8_t *p, uint32_t got, struct clip_file *c);

static inline uint32_t movie_piece_from(const struct movie_file *m, uint32_t i) { return m->clip ? i * m->size : clip_u32(m->at + 4 * i); }      /* byte in the file */
static inline uint32_t movie_piece_pictures(const struct movie_file *m, uint32_t i) { return i + 1 < m->pieces ? m->per : m->pictures - i * m->per; }
/* the frame a piece begins with; piece m->pieces = the end */
static inline uint32_t movie_piece_frame(const struct movie_file *m, uint32_t i)
{
    return i >= m->pieces ? m->frames : (uint32_t)((uint64_t)i * m->per * 100 * CLIP_RATE / m->rate_x100);
}
static inline uint32_t movie_piece_at(const struct movie_file *m, uint32_t frame)
{
    uint32_t i = (uint32_t)((uint64_t)frame * m->rate_x100 / (100ull * CLIP_RATE * m->per));
    while (i + 1 < m->pieces && movie_piece_frame(m, i + 1) <= frame) i++;      /* where a piece begins is rounded down */
    return i < m->pieces ? i : m->pieces - 1;
}
#endif
