/* sound.h -- ExtendRR: the player's sound output never stays dead (sound.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SOUND_H
#define XRR_SOUND_H
#include <stdint.h>
long xrr_sound_write(void *pcm, const void *buf, unsigned long frames);      /* prof.c, the player's sound thread: snd_pcm_writei and what follows if it stands */
int xrr_sound_skip(void);                        /* prof.c, the sound thread, before each write: 1 = the output was just prepared for the other one of the pair, leave this block out */
unsigned xrr_sound_stops(uint32_t *last_ms, uint32_t *hole_ms);                           /* so often it stood since power on; when, and how long it was silent */
#endif
