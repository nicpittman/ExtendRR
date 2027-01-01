/* open_library.h -- ExtendRR: what others may ask of Open Library (mods/open_library). A build may lack it: ask weakly (XRR_MAY_LACK).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_OPEN_LIBRARY_H
#define XRR_OPEN_LIBRARY_H
#include <stdint.h>
#include <stddef.h>

struct xrr_ol_wave { uint8_t *bands; uint32_t count; };      /* low, mid, high for each 1/150 s, as rekordbox's PWV7. For free() */
enum { OL_NONE, OL_ON_ITS_WAY, OL_THERE };                   /* 0 is always "nothing": Studio answers so for a module that it leaves out */
/* wave's thread, for a song that rekordbox has no waveform of, as often as it likes; the first time for a reader is what starts it.
 * OL_THERE: *o is the caller's now. reader: the deck's ReaderImpl, another one for each load */
int xrr_openlib_wave(int deck, uint32_t reader, const char *path, struct xrr_ol_wave *o);
/* the title and artist in the file of the song on that deck. 1 = known, 0 = not; the artist may be "" */
int xrr_openlib_song(int deck, char *title, char *artist, size_t cap);
/* our beat grid for the song on that deck, folded into the range of the setting grid_bpm_range. 1 = there is one, 0 = none, -1 = ask again. TO LOOK AT ONLY: no SYNC, quantise,
 * loop, jump or Automix may ask here (gridnew.h). Beat number i, from 0, is at first + i * beat ms, to the end */
struct xrr_ol_grid { double first, beat; int sure, one; uint32_t end; };      /* sure: 0 = MAYBE; one: which beat is the 1, and every 4th after it, -1 = not known; end: the song's, ms */
int xrr_openlib_grid(int deck, struct xrr_ol_grid *o);
/* the thread that looks at the sticks, after each look, about once a second. looks: 0 = it does not look any more, so nothing is known */
void xrr_openlib_sticks(int looks);
/* USB STOP, or the stick was pulled (2 USB1, 3 USB2): its files are closed within one read. Any thread, it does not wait */
void xrr_openlib_goes(int kind);
int xrr_openlib_makes(int deck);       /* its waveform is being made: 1 .. 99 % of it; 0 = no */
#endif
