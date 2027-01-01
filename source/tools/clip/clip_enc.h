/* clip_enc.h -- ExtendRR tools: makes the films of VJ View (src/mods/clip/clip_file.h). For a computer, never on the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CLIP_ENC_H
#define CLIP_ENC_H
#include "../../src/mods/clip/clip_file.h"

struct clip_enc;
/* target: bytes a picture it aims for on average; it takes fewer when the picture is easy */
struct clip_enc *clip_enc_new(uint32_t target);
void clip_enc_free(struct clip_enc *e);
/* One picture, 400 x 240, stride bytes a row, 3 or 4 bytes a pixel, red first. Returns the bytes of it, at most CLIP_ENC_MOST, and *key */
#define CLIP_ENC_MOST 40000u
uint32_t clip_enc_picture(struct clip_enc *e, const uint8_t *rgb, int stride, int bytes, uint8_t *out, int *key);
double clip_enc_psnr(const struct clip_enc *e);            /* of the last picture, dB, as the player will show it */
const struct clip_dec *clip_enc_shown(const struct clip_enc *e);
uint32_t clip_enc_sound(const int16_t *lr, uint32_t frames, int ch, uint8_t *out);      /* lr: ch samples a frame; -> clip_sound_bytes() */
uint32_t clip_enc_sound_on(const int16_t *lr, uint32_t frames, int ch, uint8_t *out, int step[2]);      /* the same, in pieces: step stays from one to the next, 0 before the first */
void clip_enc_key(struct clip_enc *e);                     /* the next picture is a key */
/* The first 64 bytes; crc: of everything from byte 64 on is added to that of the head */
/* The whole file from its pictures: they stand in out from CLIP_ENC_AT on, one after the other, at[n] says where each begins (bit 31: a key) and at[count]
 * where they end; both are changed. out has CLIP_ENC_ROOM bytes. Returns its bytes, 0 = more than CLIP_MOST. No sound: frames 0 */
#define CLIP_ENC_AT   (CLIP_HEAD + 4 * (CLIP_PICTURES + 1))
#define CLIP_ENC_ROOM (CLIP_ENC_AT + CLIP_MOST + CLIP_ENC_MOST)
uint32_t clip_enc_file(uint8_t *out, uint32_t *at, uint32_t count, uint32_t rate_x100, const int16_t *pcm, uint32_t frames, int ch, const char *name);
void clip_enc_head(uint8_t *head, uint32_t size, uint32_t pictures, uint32_t rate_x100, int ch, uint32_t frames, uint32_t sound_at, const char *name);
#endif
