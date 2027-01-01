/* deckcol.h -- ExtendRR: what one deck does, as a column of the line under the menu and the FX page, when there are more than two.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With two decks each has half the screen and says all in one row (deck() in full_draw.c and fx_full.c). Three or four have less room, so all of
 * them, 1 and 2 too, say the same in two rows: the title with ON AIR at its end, below it the time left and the BPM. As the foot of the song list.
 */
#ifndef XRR_DECKCOL_H
#define XRR_DECKCOL_H
#include "../ui/ui.h"
#include "full.h"

#define COL_X(d, n) ((d) * FM_W / (n))
#define COL_AIR UI_RGB(255, 40, 32)              /* the red of CDJ View */
/* y, h: the whole field, 38 or more. fx: as the FX page has it, a slate number and the last seconds black on white, and no ON AIR */
static inline void deck_col(const ui_surface *s, int n, int d, int y, int h, const fm_deck *k, int fx)
{
    const int x = COL_X(d, n), w = COL_X(d + 1, n) - x, top = y + (h - 34) / 2, low = top + 18, t = x + 8 + UI_DECK_W + 8, end = x + w - 10; int r = end;
    ui_fill(s, x, y, w, h, UI_BLACK);
    if (d) ui_fill(s, x, y + 4, 1, h - 8, UI_LINE);
    if (fx) {
        const char c[2] = { (char)('1' + d), 0 }; uint16_t ink, g = xrr_deck_tile(d, k->playing ? TILE_PLAYS : TILE_USE, &ink);
        ui_fill(s, x + 8, y + (h - 24) / 2, UI_DECK_W, 24, g); ui_text(s, x + 8 + (UI_DECK_W - ui_text_w(&UI_B, c)) / 2, y + (h - UI_B.cap) / 2, &UI_B, c, ink, g);
    } else ui_deck(s, x + 8, y + (h - 24) / 2, 24, d);
    if (!fx && k->loaded && k->air) {
        const int a = ui_text_w(&UI_S, "ON AIR") + 8;
        ui_block(s, r - a, top - 2, a, 17, COL_AIR, UI_BLACK); ui_text(s, r - a + 4, top - 2 + (17 - UI_S.cap) / 2, &UI_S, "ON AIR", UI_WHITE, COL_AIR); r -= a + 6;
    }
    if (k->flac) {
        const ui_ink in = { UI_BLACK, UI_WHITE, UI_GREY };
        r = ui_pill(s, r, top - 2, 21, "[FLAC]", UI_PLAIN, in) - 6;
    }
    ui_text_fit(s, t, top, r - t, k->msg[0] ? &UI_B : &UI_R, k->msg[0] ? k->msg : k->loaded ? k->title : "No song",
        fx ? k->msg[0] || k->playing ? UI_WHITE : UI_GREY : k->msg[0] ? k->bad ? UI_RED : UI_AMBER : k->playing ? UI_WHITE : UI_GREY, UI_BLACK);
    if (!k->loaded) return;
    const int soon = fx && k->soon && k->left[0];
    if (soon) ui_fill(s, t - 4, low - 2, ui_text_w(&UI_M, k->left) + 8, UI_M.cap + 4, UI_WHITE);
    if (k->left[0]) ui_text(s, t, low, &UI_M, k->left, soon ? UI_BLACK : k->soon ? UI_RED : k->playing ? UI_WHITE : UI_GREY, soon ? UI_WHITE : UI_BLACK);
    if (k->bpm[0]) ui_text_right(s, end, low + UI_M.cap - UI_R.cap, &UI_R, k->bpm, UI_GREY, UI_BLACK);
}
#endif
