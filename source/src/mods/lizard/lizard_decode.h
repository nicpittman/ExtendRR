/* lizard_decode.h -- ExtendRR: a short sound file as samples. The Lizard button and the sample pad both read theirs with it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LIZARD_DECODE_H
#define XRR_LIZARD_DECODE_H
#include <stdint.h>
/* f: the first n bytes of an MP3, FLAC, WAV or AIFF file with 44.1 or 48 kHz. Its first 10 s, 16 bit stereo at 44.1 kHz, in memory of
 * its own (free() lets go of it). NULL: *bad says why. One at a time: a second thread waits. Never on the sound thread */
int16_t *liz_decode(const uint8_t *f, uint32_t n, uint32_t *frames, const char **bad);
#endif
