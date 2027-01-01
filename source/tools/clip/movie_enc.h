/* movie_enc.h -- ExtendRR tools: makes long films (src/mods/movies/movie_file.h) out of pictures and sound. For a computer, never on
 * the player. movie_tool.c uses it on the command line, studio/wasm/clip/movie_web.c in the browser.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two steps, so that several programs can make the pictures of one film at the same time:
 *   movie_pics   pictures -> pieces, each a silent clip (clip_file.h). A piece needs nothing of the one before it
 *   movie_make   those pieces in their order, each with its sound -> the film, written from front to back but for its first 96 bytes
 */
#ifndef MOVIE_ENC_H
#define MOVIE_ENC_H
#include "../../src/mods/movies/movie_file.h"
#include "clip_enc.h"

struct movie_pics;
struct movie_pics *movie_pics_new(uint32_t target, uint32_t rate_x100);        /* target: bytes a picture, on average */
void movie_pics_free(struct movie_pics *m);
int  movie_pics_add(struct movie_pics *m, const uint8_t *rgb, int stride, int bytes);      /* as clip_enc_picture. 1 = the piece is full: movie_pics_piece now */
uint32_t movie_pics_piece(struct movie_pics *m, const uint8_t **p);            /* -> bytes at *p, good until the next picture; 0 = there are no pictures in it */
double movie_pics_psnr(const struct movie_pics *m);                            /* of all of them */
const uint32_t *movie_pics_shown(const struct movie_pics *m);                  /* the last one as the player will show it, 400 x 240, 0x00RRGGBB */

struct movie_make;
struct movie_make *movie_make_new(uint32_t rate_x100, int ch);
void movie_make_free(struct movie_make *m);
uint32_t movie_make_wants(const struct movie_make *m, const uint8_t *piece);   /* frames of sound that belong to this piece, the next one */
/* piece: n bytes from movie_pics_piece; lr: that many frames, ch samples each. -> bytes at *p to write next, good until the next call; 0 = the
 * file would get larger than 4 GB, or that is no piece */
uint32_t movie_make_piece(struct movie_make *m, const uint8_t *piece, uint32_t n, const int16_t *lr, const uint8_t **p);
/* the end: *p, the list, comes behind the last piece, head at the front of the file. 0 = no piece came, or larger than 4 GB */
uint32_t movie_make_end(struct movie_make *m, const char *name, uint8_t head[MOVIE_HEAD], const uint8_t **p);
#endif
