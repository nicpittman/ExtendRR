/* automix_place.h -- ExtendRR: where AUTOMIX's window lies on each screen: right of the playhead, in the middle row. No player in here;
 * tests/host_automixplace_test.c holds each place against what CDJ View really draws there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Never over a playhead, a title, a time, a BPM or a song's whole waveform. Of a zoomed waveform it takes the lower part or the inner
 * half: both halves say the same, so what comes next can still be read above it. Side by side there is no room of this width on
 * the right of player 2's playhead, so there it lies between the two playheads. CDJ View's look without waveforms is large digits
 * all over: there it lies over the phase meter or the ring, and where neither has the room it is only there when a key opens it
 * (AMP_CLASSIC_OVER); by itself it is the line then. */
#ifndef AUTOMIX_PLACE_H
#define AUTOMIX_PLACE_H
#include "../../platform/display.h"
enum { AMP_STOCK, AMP_STOCK_CENTRE, AMP_DOUBLE, AMP_SINGLE, AMP_STACKED, AMP_VERTICAL, AMP_VJ, AMP_VJ_DECKS, AMP_CLASSIC_STACKED, AMP_CLASSIC_SINGLE, AMP_CLASSIC_VERTICAL, AMP_CLASSIC_OVER, AMP_N };
#define AMP_W 368                        /* this and the next a multiple of 8: the player's own screen shows whole eights */
#define AMP_NARROW 272                   /* without the two decks' levels */
#define AMP_H 114
static const rrp_rect AM_PLACE[AMP_N] = {
    [AMP_STOCK]            = { 300,  94, AMP_W, AMP_H },         /* over both waveforms' inner halves, the playhead at 276 */
    [AMP_STOCK_CENTRE]     = { 410,  94, AMP_NARROW, AMP_H },    /* the playhead at 400, Beat FX from 688 on */
    [AMP_DOUBLE]           = { 156, 186, AMP_W, AMP_H },         /* the playheads at 131 and 535 */
    [AMP_SINGLE]           = { 428, 112, AMP_W, AMP_H },         /* the playhead at 264. Lower it would leave too little of the waveform with the other deck's above it and the next 64 bars below */
    [AMP_STACKED]          = { 428, 180, AMP_W, AMP_H },         /* the playhead at 296 */
    [AMP_VERTICAL]         = { 334, 277, AMP_W, AMP_H },         /* under the playhead's row 274: what has been played */
    [AMP_VJ]               = { 428, 183, AMP_W, AMP_H },
    [AMP_VJ_DECKS]         = { 428,  63, AMP_W, AMP_H },         /* the decks are below 240 */
    [AMP_CLASSIC_STACKED]  = { 428, 171, AMP_W, AMP_H },         /* over the phase meter */
    [AMP_CLASSIC_SINGLE]   = {   8, 201, AMP_NARROW, AMP_H },    /* over the ring */
    [AMP_CLASSIC_VERTICAL] = { 264, 334, AMP_NARROW, AMP_H },    /* over the phase meter, under its line at 318 */
    [AMP_CLASSIC_OVER]     = { 156, 186, AMP_W, AMP_H },         /* over digits */
};
/* mode: xrr_cdjview_info, 0 = the player's own screen; classic: CDJ View without waveforms, meter: its phase meter is there */
static inline int am_place(int mode, int vj_decks, int stock_left, int classic, int meter)
{
    if (mode == 3) return vj_decks ? AMP_VJ_DECKS : AMP_VJ;
    if (classic && mode) return mode == 2 ? AMP_CLASSIC_SINGLE : !meter || mode == 1 ? AMP_CLASSIC_OVER : mode == 4 ? AMP_CLASSIC_STACKED : AMP_CLASSIC_VERTICAL;
    return mode == 1 ? AMP_DOUBLE : mode == 2 ? AMP_SINGLE : mode == 4 ? AMP_STACKED : mode == 5 ? AMP_VERTICAL : stock_left ? AMP_STOCK : AMP_STOCK_CENTRE;
}
#endif
