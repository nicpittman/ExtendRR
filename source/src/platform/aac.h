/* aac.h -- ExtendRR platform: AAC frames to sound, with the decoder that is in the player's own program.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The decoder keeps all it knows in 20,000 bytes that its caller brings and writes nowhere else (READ in its code, and run by itself in the
 * emulator: tests/aac_player_test.sh). So each song of ours has one of its own, beside those of decks 1 and 2.
 */
#ifndef RRP_AAC_H
#define RRP_AAC_H
#include "mp4.h"
#define AAC_FRAME 1024                           /* sound frames in one of AAC. The first one of the file is the song's beginning, as on decks 1 and 2 */
struct aac { void *room, *lib; uint32_t rate, next; int ch; };
int  aac_known(void);                            /* 1 = the program has that decoder where we know it */
int  aac_open(struct aac *a, uint32_t rate, int ch);      /* 0 */
void aac_close(struct aac *a);
/* Frame k of the song, 1024 left and right; one thread. 0 = it is there (silence for a damaged one), -1 = get() had nothing: ask again */
int  aac_read(struct aac *a, const struct mp4_song *s, uint32_t k, mp4_get get, void *who, int16_t *out);
#endif
