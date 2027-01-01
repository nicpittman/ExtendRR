/* wave_look.h -- ExtendRR: the waveform's other looks, beside 3-BAND and STOCK.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All are made from the same three heights as 3-BAND and cost the same: a column has at most two colours. CDJ View, its whole song
 * and the player's own screen ask here, so they always match. As xz_layered_data has room for three colours and nothing else, a look
 * travels as a mark in the first one (cdjview_lane.c has others for STOCK: 1, 2, 3).
 *
 *   BASS      the kick and the bass alone, from the middle outwards and the lighter the louder; everything else is only a shadow behind them. Two songs
 *             are lined up by their kicks, and in the dark this is the one thing to look for.
 *   LOUDNESS  one colour, the louder the lighter: where the song is full and where it is empty, from three steps away.
 *
 * The background of wave_look_column() is that of XZ Mods' xz_layered_column() (Copyright (c) 2026 VJ.Tools, MIT; third_party/xz/LICENSE),
 * as the player's own column has it. All in this header: whoever draws has it, no list of files to keep.
 */
#ifndef XRR_WAVE_LOOK_H
#define XRR_WAVE_LOOK_H
#include <stdint.h>
#include "wave.h"
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */

#define WL_MARK 0x0004                                      /* + look (wave.h): colours nobody draws with */

static inline int wave_look_is(uint16_t mark) { return mark >= WL_MARK + WL_BASS && mark < WL_MARK + WL_N ? mark - WL_MARK : 0; }
static inline void wave_look_tall(uint16_t c[3], int ext) { if (wave_look_is(c[0])) c[1] = (uint16_t)ext; }        /* the mark's second word: how tall the place is */
/* h: the heights of all, of mids and highs, of the highs (xz_layered_col). wave_look_runs and wave_look_ink: as wave_runs and wave_ink in
 * ../cdjview/cdjview_int.h; ext: the height of the lane, 0 = not known. wave_look_column: as xz_layered_column, 1 = drawn */
#define WL_RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
#define WL_SHADOW WL_RGB(36, 50, 76)
/* from quiet to loud. The last one stays under the white of the playhead and the numbers, which stand in front */
static const uint16_t WL_TONE[8] = { WL_RGB(44, 60, 88), WL_RGB(58, 78, 112), WL_RGB(74, 98, 136), WL_RGB(92, 118, 158), WL_RGB(114, 140, 180), WL_RGB(138, 164, 202), WL_RGB(166, 188, 220), WL_RGB(198, 214, 238) };

static inline unsigned wl_bass(const uint8_t h[3]) { unsigned low = (h[0] > h[1] ? h[0] - h[1] : 0u) * 3 / 2; return low < h[0] ? low : h[0]; }      /* a kick with much click in it still reaches the edge */
static inline void wave_look_runs(int look, const uint8_t h[3], int run[4])
{
    run[0] = run[1] = 0; run[2] = look == WL_BASS ? (int)wl_bass(h) : 0; run[3] = h[0];
}
static inline uint16_t wave_look_ink(int look, const uint8_t h[3], unsigned r, unsigned ext)
{
    unsigned all = look == WL_BASS ? wl_bass(h) : h[0], k = all * 8u / (ext ? ext : 52u);
    if (look == WL_BASS) { if (r >= all) return WL_SHADOW; k = 3 + all * 7u / (ext ? ext : 52u); }        /* a quiet bass is still no shadow, a kick is light from half the height on */
    return WL_TONE[k < 7 ? k : 7];
}

static inline int wave_look_column(int look, uint16_t *px, unsigned stride, unsigned x, unsigned center, unsigned extent, const struct xz_layered_data *d,
                     uint32_t first, uint32_t end, unsigned flags, unsigned mono)
{
    struct xz_layered_col col; int run[4];
    if (!px || x >= stride || extent > center + 1 || extent > 52 || end - first > 4096 || !xz_layered_heights(d, first, end, extent, &col)) return 0;
    wave_look_runs(look, col.h, run);
    unsigned r = 0;
    for (int i = 0; i < 3; i++) {
        uint16_t c = wave_look_ink(look, col.h, (unsigned)run[i], extent);
        for (; r < (unsigned)run[i + 1] && r < extent; r++) px[(center - r) * stride + x] = c;
    }
    for (; r < extent; r++) {
        unsigned v = extent - r;
        px[(center - r) * stride + x] = flags & 10 ? 0xb300 : flags & 4 ? 0x3186 : mono ? WL_RGB(v, v, v) : WL_RGB(0, v, 2 * v);
    }
    return 1;
}
#endif
