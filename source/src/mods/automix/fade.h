/* fade.h -- ExtendRR: turn a deck's channel down and up in software (automix). See fade.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef FADE_H
#define FADE_H
#include <stdint.h>
int  xrr_fade_init(void);                        /* 0 in place, -1 refused: nothing changed */
/* deck 0 / 1; volume and bass 0 .. 1 of what the real fader and knobs give; ms to get there. One thread
 * only, and at least once in FADE_LEASE_MS while anything is turned down (the same values again are fine). */
void xrr_fade_set(int deck, float volume, float bass, int ms);
void xrr_fade_free(int deck, int ms);            /* back to the real fader and knobs */
void xrr_fade_tone(int deck, float mid, float high, int ms);     /* what is left of mids and highs, 0 .. 1; the same thread, and xrr_fade_set keeps them alive */
void xrr_fade_tones(int deck, float *mid, float *high);          /* what of them is heard now */
int  xrr_fade_echoes(void);                      /* 1 = there is memory for an echo; asked for once, never on the audio thread */
void xrr_fade_echo(int deck, int what, int us, float level);     /* echo_dsp.h: ECHO_ */
int  xrr_fade_heard(int deck, float *volume, float *bass);      /* what is heard now; 1 = exactly the player's own */
unsigned xrr_fade_lost(void);                    /* times a channel went back by itself */
uintptr_t xrr_fade_hook(void);                   /* what sits on the player's channel now: ../decks/xd_out.c goes on top of it */
#endif
