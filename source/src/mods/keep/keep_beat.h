/* keep_beat.h -- ExtendRR: how long a beat is where a deck plays now.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_KEEP_BEAT_H
#define XRR_KEEP_BEAT_H
int kp_beat_frames(int deck);                    /* deck 0 or 1 -> frames, 0 = not known. Any thread but the audio thread */
int kp_sleeps(int deck);                         /* 1 = the decoder has given up after a read that came up short, and sleeps */
int kp_decode(int deck);                         /* 1 = the decoder had given up after a read that came up short: it tries again now */
int kp_ahead(int deck);                          /* frames that are decoded from the place it plays on */
int kp_sure(int deck);                           /* the frame up to which it is decoded. Does not move while it plays: place + ahead, asked one after the other, is a little less */
int kp_plays(int deck);                          /* 1 = it plays, by the engine's own word */
int kp_place(int deck);                          /* frames: where it plays */
uint32_t kp_which(int deck);                     /* the engine's song on it, another number for each load; 0 = none */
int kp_frames(int deck);                         /* frames: how long its song is */
/* A good place to begin a loop between two frames, the latest: *kind 3 = 8, 16 .. bars after a phrase or the first bar began, 2 = a bar, 1 = a beat.
 * -1 = there is none. Only one thread */
int kp_start(int deck, int32_t from, int32_t to, int *kind);
/* The frame that a byte of its file belongs to, reckoned from where the decoder is now in both. page: the page stream; size: the file's */
int kp_frame_of(int deck, uint32_t page, uint32_t byte, uint32_t size);
uint32_t kp_byte_of(int deck, uint32_t page, int32_t frame, uint32_t size);      /* the other way round */
int kp_loop(int deck, int32_t *in, int32_t *out);            /* 1 = it is in a loop, from in to out, frames */
int kp_saved(int deck, int32_t *in, int32_t *out);           /* 1 = the engine has a loop that it begins by itself when the deck comes to in; 0 = none; -1 = cannot tell */
/* A loop of so many beats that ends with a phrase, else with a bar, as late as possible before `to`, and begins at `from` or later: ms[0] to ms[1], a few
 * ms before the beat both. From beat to beat of the song's own grid, so it is as long as they are. 0 = there is none. Only one thread */
int kp_long(int deck, int32_t from, int32_t to, int beats, uint32_t ms[2]);
#endif
