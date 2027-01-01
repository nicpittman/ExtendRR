/* wave.h -- ExtendRR: public interface of the scrolling waveform module (src/mods/wave).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_WAVE_H
#define XRR_WAVE_H
#include <stddef.h>
#include <stdint.h>

/* <0 = not available (wave not on / observe). *on = 3-band. */
int   xrr_wave_info(int *on);
int   xrr_wave_set(int on);                     /* 0 = STOCK, 1 = 3-BAND, or another look, WL_ below */

/* The looks of ours beside 3-BAND (wave_look.h): the numbers of xrr_wave_set() */
enum { WL_STOCK, WL_BANDS, WL_BASS, WL_LOUD, WL_N, WL_STICK = WL_N, WL_PICKS };      /* WL_STICK: no look, but a choice: the one rekordbox has set on the stick */
int   xrr_wave_look(void);                      /* the one that is on; -1 = the waveform is the player's alone */
int   xrr_wave_pick(void);                      /* what is chosen: a look, or WL_STICK */
const char *xrr_wave_stick(void);               /* what the stick says: "BLUE", "RGB", "3-BAND", "" = nothing, or no stick was read yet */
const char *xrr_wave_word(int look);            /* "STOCK", "3-BAND" .., "REKORDBOX" for WL_STICK */
int   wave_look_named(const char *word, int other);     /* its number, in any case of letters */

/* For CDJ View: the analysis a deck's waveform is drawn from, so nobody loads it twice. 0 = out is
 * set and stays valid until xrr_wave_release(), which must follow soon (no copy is freed while
 * any is held); -1 = none now (no track, still loading, no analysis); no release then. gen: another number for every
 * load. Whoever asks gets it whatever the Waveform item says: the first answer after a pause can take a second. Any thread. */
struct xrr_wave_bands { const uint8_t *bands; uint32_t count, norm, gen; };       /* low, mid, high per entry, 150 entries/s; norm: the largest sum */
int   xrr_wave_hold(int deck, struct xrr_wave_bands *out);
/* When there is none now: 1 = the deck has a track and its waveform is still being read, or waits for the library of
 * that stick; 0 = there is none to wait for. Any thread. */
int   xrr_wave_reading(int deck);
void  xrr_wave_release(void);
int   xrr_wave_reader(void);                    /* starts the thread that reads, if wave = on did not; -1 = it cannot. Not on two threads at once */
/* The sections of the load with this gen as the setting `sections` wants them (../phrases/phrases.h): the key sections, or
 * rekordbox's own; NULL = it has none, or sections = off. Only while that load is
 * held (xrr_wave_hold); the pointer is good for as long as the hold. */
struct xrr_phrases;
const struct xrr_phrases *xrr_wave_phrases(int deck, uint32_t gen);
/* Without a hold: a copy of rekordbox's own phrases of the track that is on the deck now, whatever the setting says, -> how many (0 = none). Any thread. */
struct xrr_phrase;
int   xrr_wave_phrases_copy(int deck, struct xrr_phrase *out, int room);
int   xrr_wave_sections_copy(int deck, struct xrr_phrase *out, int room);     /* the same with the names of the setting; off: the key sections, as nobody looks at them here */
int   xrr_wave_key_copy(int deck, struct xrr_phrase *out, int room);          /* sound analysis only, regardless of the display setting */

/* d34 (prof module): sampled column timing (1 column in 64): sums since the last call, then reset.
 * -1 = timing off. */
void  xrr_wave_prof_enable(int on);
struct xrr_wave_prof { uint32_t n[2], timed[2], us[2]; };      /* [0] the player's columns, [1] ours: drawn; one in 64 timed; the sum of those */
int   xrr_wave_prof(struct xrr_wave_prof *o);      /* since the last call. -1 = not enabled */
#endif
