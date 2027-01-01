/* phrases.h -- ExtendRR: the sections of a track: rekordbox's own phrases (intro, up, chorus ...), and ours by its sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rekordbox 6 and later write them into the track's ANLZ0000.EXT when it analyses phrases; the
 * XDJ-RR itself never reads them. The wave module loads them with the waveform and hands them
 * out: xrr_wave_phrases() in wave.h. The names by the sound (INTRO, FULL, BREAK, BUILD, OUTRO) are made in keysec.c.
 */
#ifndef XRR_PHRASES_H
#define XRR_PHRASES_H
#include <stddef.h>
#include <stdint.h>

enum { PHR_NONE, PHR_INTRO, PHR_UP, PHR_DOWN, PHR_VERSE, PHR_BRIDGE, PHR_CHORUS, PHR_OUTRO, PHR_FULL, PHR_BREAK, PHR_BUILD, PHR_KINDS };       /* rekordbox's own: up to PHR_OUTRO */
enum { PHR_MAX = 1024 };                         /* more than a five-hour mix has */
struct xrr_phrase  { uint16_t beat, kind; };     /* its first beat: the entry of the beat grid, from 0 */
/* n >= 1, rising; end: the beat after the last phrase; ticks: so many small edges inside them stand behind the n (key sections only) */
struct xrr_phrases { uint16_t n, end, ticks, none; struct xrr_phrase p[]; };

const char *phr_name(int kind);                  /* "INTRO"; "" = none */

/* The PSSI tag of len bytes, for a grid of so many beats: 0 = o is set (it has room for room phrases),
 * else nothing in it is used and *why says what is wrong. Never reads outside the tag. */
int phr_decode(const uint8_t *tag, size_t len, uint32_t beats, struct xrr_phrases *o, unsigned room, const char **why);
uint32_t phr_beats(const uint8_t *dat, size_t n);          /* how many beats the grid in an ANLZ0000.DAT has; 0 = none */
uint32_t *phr_grid(const uint8_t *dat, size_t n, uint32_t *beats);         /* the grid itself, for free(): ms << 3 | beat of the bar (1 .. 4, 0 = odd); NULL = none, *beats is set anyway */

/* The phrases of the track at source (the deck's path) from its .EXT, for free(); NULL = none, *why says why.
 * Reads the heads of the tags, the track's name and PSSI, about 2 KB, whatever the file's size. */
struct xrr_phrases *phr_load(const char *ext, const char *source, uint32_t beats, const char **why);

/* The cues rekordbox wrote into the same file (PCO2): memory cues, and the hot cues with their names. phr_load keeps those of
 * the last four tracks it was asked for, phrases or not. */
struct xrr_filecue { uint32_t ms; uint8_t hot, rgb[3]; char name[14]; };       /* hot: 1 .. 8 = A .. H, 0 = a memory cue; name: UTF-8, ends with a NUL */
enum { PHR_CUES = 40 };
int phr_cues(const char *source, struct xrr_filecue *out, int room);          /* how many; -1 = that track's file was not read. Any thread but the audio thread */
#endif
