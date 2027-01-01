/* dc_box.h -- ExtendRR, deck C on the screen: where it stands, and what its thread puts down for whoever draws it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In CDJ View deck 3 is a deck of the picture (dc_scene.c, dc_three.c). On the stock screen it has a strip between the two waveforms
 * (dc_strip.c), on a list one line for a moment. The mixer and "Show me how" are pages over either.
 */
#ifndef XRR_DC_BOX_H
#define XRR_DC_BOX_H
#include <stdint.h>
#include "../cdjview/cdjview_draw.h"
#include "dc_core.h"
#include "dc_desk.h"
#include "dc_stock.h"
#include "dc_strip.h"
#include "dc_sync.h"

#define DC_LINE_W  STRIP_W       /* no song, or a list is on the screen: one line, the next step */
#define DC_LINE_H  20
#define DC_LINE_X  STRIP_X
#define DC_LINE_Y  141
#define DC_LOW_Y   (480 - DC_LINE_H - 2)

/* Put down by deck C's thread every 40 ms for the picture's thread. k: the song; its title and artist are in desk.d[2], its waveform and
 * its beats in dc_about (dc_song.h): hold dc_about_m from before dc_waveform(&k, dc_about.gen) until the picture is drawn */
struct dc_seen { int is; uint8_t busy; struct cdjv_deck k, k4; struct desk desk; };          /* is: a song is there or comes; busy: as dc_busy_words(), of one deck; k4: deck 4 */
int  dc_seen_get(struct dc_seen *o);     /* 1 = deck 3 is on. One caller */
void dc_waveform(int x, struct cdjv_deck *k, unsigned gen);
#endif
