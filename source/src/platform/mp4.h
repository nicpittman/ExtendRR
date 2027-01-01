/* mp4.h -- ExtendRR platform: where the AAC frames of an .m4a or .mp4 song are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only the table: no sound is made here (aac.h), nothing is read but through get(). The file is somebody else's data: every length is
 * checked against the file and the box it is in. AAC-LC, mono or stereo, 44100 or 48000. Bought songs with copy protection and Apple Lossless: none.
 * Sound frame 0 is the first one of AAC frame 0, with the silence the encoder puts first. The player counts so too: its reader knows neither "elst" nor
 * "iTunSMPB" (its table of names: 0x3a7534) and its length is frames x 1024 (0x356bc). So beats and hot cues are where they are on decks 1 and 2.
 */
#ifndef RRP_MP4_H
#define RRP_MP4_H
#include <stdint.h>
#include <stddef.h>
/* `want` bytes from `at`, always inside the file and 64 at most; good until the next call. NULL = not here yet, or it cannot be read */
typedef const uint8_t *(*mp4_get)(void *who, uint32_t at, uint32_t want);
struct mp4_frame { uint32_t at, len; };
struct mp4_song { uint32_t rate, n; int ch; struct mp4_frame *f; size_t room; };
enum { MP4_OK, MP4_OTHER, MP4_WAIT, MP4_NO_MEMORY };          /* OTHER: not a song this can read. WAIT: get() had nothing, ask again */
int  mp4_open(struct mp4_song *s, uint32_t size, mp4_get get, void *who);      /* anything but MP4_OK: nothing is kept */
void mp4_close(struct mp4_song *s);
#endif
