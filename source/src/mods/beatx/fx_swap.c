/* fx_swap.c -- ExtendRR: the FX page while SHIFT is held: the banks, one to a pad, drawn.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Left, over deck 1's pads: the four banks of the COLOR FX buttons. Right, over deck 2's: those of the three places of the BEAT FX switch,
 * the first of them the player's own. MY BANK has no pad: the white one once more.
 * Under each name what those buttons play, in the order they have on the unit. White: the bank that is chosen. What a pad does: fx_btn.c.
 */
#include "../../core/xrr.h"
#include "fx_draw.h"
#include "fx_pads.h"

#define W      FX_PAGE_W
#define H      FX_PAGE_H
#define EDGE   8
#define COL    98
#define COL_W  90
#define RIGHT  (W - EDGE - 3 * COL - COL_W)
#define TILE_Y 28
#define TILE_H 30
#define NAME_Y 70
#define ROW    24
#define FOOT_Y 168

/* A name under its bank, whole: one that is wider than the column begins further left, as far as the one beside it leaves room (*end: where
 * that stopped). No room even so: its first word is one letter, as on its tile */
static void name(const ui_surface *s, int x, int y, int *end, const char *t, uint16_t c)
{
    const char *rest = strchr(t, ' '); char o[20]; const int to = x + COL - 6, from = *end + 10; int w = ui_text_w(&UI_S, t);
    if (w > to - from && rest) { snprintf(o, sizeof o, "%c.%s", t[0], rest); t = o; w = ui_text_w(&UI_S, t); }
    if (x + w > to) x = to - w > from ? to - w : from;
    *end = ui_text_fit(s, x, y, to - x, &UI_S, t, c, UI_BLACK);
}
static void column(const ui_surface *s, const struct fx_show *v, int i)
{
    const struct fx_swap *w = &v->swap; const int d = i > 3, x = (d ? RIGHT : EDGE) + (i & 3) * COL, ours = v->who[d] == FXP_FX;
    const int there = w->name[i][0][0] != 0, on = there && (d ? w->beat == i - 4 : w->color == i); char t[12]; static int end[4];      /* the banks of a side come from left to right */
    if (i == 4) snprintf(t, sizeof t, "STOCK"); else snprintf(t, sizeof t, "BANK %d", (i & 3) + 1);
    const uint16_t bg = on ? FXD_LIGHT : there && ours ? FXD_REST : UI_BLACK;
    if (bg == UI_BLACK) ui_ring(s, x, TILE_Y, COL_W, TILE_H, UI_LINE, UI_BLACK); else ui_block(s, x, TILE_Y, COL_W, TILE_H, bg, UI_BLACK);
    const ui_font *f = &UI_B;
    ui_text(s, x + (COL_W - ui_text_w(f, t)) / 2, TILE_Y + (TILE_H - f->cap) / 2, f, t, on ? UI_BLACK : there ? UI_WHITE : UI_GREY, bg);
    for (int k = 0; k < 4; k++) { if (!(i & 3)) end[k] = x - 10; name(s, x + 2, NAME_Y + k * ROW, &end[k], w->name[i][k], on ? UI_WHITE : UI_GREY); }
}
/* Any thread that owns px, W x H */
void fx_swap_page(const struct fx_show *v, uint16_t *px)
{
    const ui_surface s = { px, W, H }; const struct fx_swap *w = &v->swap;
    ui_fill(&s, 0, 0, W, H, UI_BLACK); ui_fill(&s, 0, 0, W, 1, UI_CYAN);
    int x = ui_text(&s, EDGE, 8, &UI_S, "COLOR FX BUTTONS", UI_WHITE, UI_BLACK);
    if (w->colors && w->color > 3) ui_text(&s, x + 12, 8, &UI_S, "MY BANK is on", UI_WHITE, UI_BLACK);
    ui_text(&s, RIGHT, 8, &UI_S, w->beats && w->beat > 3 ? "BEAT FX SWITCH   MY BANK is on" : "BEAT FX SWITCH: ECHO, REVERB, FLANGER", UI_WHITE, UI_BLACK);
    ui_fill(&s, (EDGE + 3 * COL + COL_W + RIGHT) / 2, 8, 1, FOOT_Y - 16, UI_LINE);
    for (int i = 0; i < 8; i++) if (i > 3 ? w->beats : w->colors) column(&s, v, i);
    if (!w->colors) ui_text(&s, EDGE, NAME_Y, &UI_S, "No other banks: Color FX banks is off", UI_GREY, UI_BLACK);
    ui_fill(&s, 0, FOOT_Y - 1, W, 1, UI_LINE);
    x = ui_text_right(&s, W - EDGE, FOOT_Y + 5, &UI_S, "SHIFT + TURN: more effects", UI_GREY, UI_BLACK) - 24;
    ui_text_fit(&s, EDGE, FOOT_Y + 5, x - EDGE, &UI_S, (w->colors && w->mine & 1 && w->color < 4) || (w->beats && w->mine & 2 && w->beat < 4) ? "SHIFT + a pad: that bank.   The white one again: MY BANK" : "SHIFT + a pad: that bank", UI_WHITE, UI_BLACK);
}
