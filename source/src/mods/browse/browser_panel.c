/* browser_panel.c -- ExtendRR: what lies over the song list: the letters of the search, the sign of a jump, the LIST MENU.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Drawn after the list, with src/ui, the same for both looks. Large letters: it is read while the hand turns.
 */
#include <string.h>
#include "find.h"
#include "brw_look.h"
#include "../../ui/ui.h"
#include "../../ui/ui_write.h"

/* ---- the letters, over the last two rows ---- */
#define KEYS_Y (BRW_H - 66)
#define KEY_W  19
#define SONGS_W 82
static void draw_find(const ui_surface *s, const brw_panel *p)
{
    const int y = KEYS_Y, h = BRW_H - KEYS_Y, ky = y + 34; char t[40];
    ui_fill(s, 0, y, BRW_W, h, UI_BLACK); ui_fill(s, 0, y, BRW_W, 2, UI_CYAN);
    /* what is typed, and what that gives */
    int x = p->all ? SONGS_W + 9 : UI_PAD, ty = y + 2 + (30 - UI_L.cap) / 2;
    if (p->all) {                                /* only this list so far: the whole stick, above SONGS and one step further left */
        const int me = p->at < -1, w = ui_text_w(&UI_S, p->all);
        if (me) ui_block(s, 6, y + 4, SONGS_W - 8, 26, UI_SELECT, UI_BLACK); else ui_ring(s, 6, y + 4, SONGS_W - 8, 26, UI_GREY, UI_BLACK);
        ui_text(s, 6 + (SONGS_W - 8 - w) / 2, y + 4 + (26 - UI_S.cap) / 2, &UI_S, p->all, me ? UI_BLACK : UI_WHITE, me ? UI_SELECT : UI_BLACK);
    }
    if (p->word[0]) x = ui_text(s, x, ty, &UI_L, p->word, UI_WHITE, UI_BLACK); else x = ui_text(s, x, y + 2 + (30 - UI_M.cap) / 2, &UI_M, p->last ? "TURN and PUSH. Left end: last searches" : "TURN to the first letter, then PUSH", UI_GREY, UI_BLACK) + 4;
    if (p->at < 0) { if (p->at == -1) ui_fill(s, x + 3, ty, 3, UI_L.cap, UI_AMBER); }
    else {                                       /* the letter under the knob stands where it will go: one place to look at */
        t[0] = brw_find_char(p->at); t[1] = 0;
        const int bw = p->at == 36 ? 18 : ui_text_w(&UI_L, t) + 8;
        ui_block(s, x + 2, y + 4, bw, 27, UI_AMBER, UI_BLACK);
        if (p->at == 36) { ui_fill(s, x + 5, y + 22, bw - 6, 3, UI_BLACK); ui_fill(s, x + 5, y + 16, 3, 7, UI_BLACK); ui_fill(s, x + bw - 4, y + 16, 3, 7, UI_BLACK); }
        else ui_text(s, x + 6, ty, &UI_L, t, UI_BLACK, UI_AMBER);
    }
    snprintf(t, sizeof t, "%u song%s", p->found, p->found == 1 ? "" : "s");
    if (p->word[0]) x = ui_text_right(s, BRW_W - UI_PAD, y + 2 + (30 - UI_M.cap) / 2, &UI_M, t, UI_WHITE, UI_BLACK);
    /* SONGS, then the alphabet: every letter always at its place, those that cannot follow only a shadow */
    const int on = p->at == -1, can = p->word[0] || p->last;
    if (on) ui_block(s, 6, ky, SONGS_W - 8, 28, UI_SELECT, UI_BLACK); else ui_ring(s, 6, ky, SONGS_W - 8, 28, can ? UI_GREY : UI_LINE, UI_BLACK);
    const char *w = p->word[0] ? "SONGS" : "LAST"; const int tw = ui_text_w(&UI_B, w);
    ui_text(s, 6 + (SONGS_W - 8 - tw) / 2, ky + (28 - UI_B.cap) / 2, &UI_B, w, on ? UI_BLACK : can ? UI_WHITE : UI_LINE, on ? UI_SELECT : UI_BLACK);
    for (int k = 0; k < FIND_SYMS; k++) {
        const int kx = SONGS_W + 6 + k * KEY_W, me = k == p->at, may = (int)(p->can >> k & 1);
        t[0] = brw_find_char(k); t[1] = 0;
        const ui_font *f = me ? &UI_L : &UI_M; const int bw = me ? KEY_W + 10 : KEY_W, bx = kx - (bw - KEY_W) / 2;
        const uint16_t c = me ? UI_BLACK : may ? UI_WHITE : UI_LINE, bg = me ? UI_SELECT : UI_BLACK;
        if (me) continue;                        /* on top of its neighbours: last */
        if (k == 36) { ui_fill(s, kx + 3, ky + 19, KEY_W - 6, 2, c); ui_fill(s, kx + 3, ky + 14, 2, 6, c); ui_fill(s, kx + KEY_W - 5, ky + 14, 2, 6, c); continue; }
        ui_text(s, bx + (bw - ui_text_w(f, t)) / 2, ky + (28 - f->cap) / 2, f, t, c, bg);
    }
    if (p->at >= 0) {
        const int kx = SONGS_W + 6 + p->at * KEY_W, bw = KEY_W + 10, bx = kx - 5 + bw > BRW_W ? BRW_W - bw : kx - 5;
        ui_block(s, bx, ky, bw, 28, UI_SELECT, UI_BLACK);
        t[0] = brw_find_char(p->at); t[1] = 0;
        if (p->at == 36) { ui_fill(s, bx + 6, ky + 19, bw - 12, 3, UI_BLACK); ui_fill(s, bx + 6, ky + 12, 3, 8, UI_BLACK); ui_fill(s, bx + bw - 9, ky + 12, 3, 8, UI_BLACK); }
        else ui_text(s, bx + (bw - ui_text_w(&UI_L, t)) / 2, ky + (28 - UI_L.cap) / 2, &UI_L, t, UI_BLACK, UI_SELECT);
    }
}

/* ---- the jump: a sign in the middle ---- */
static void draw_jump(const ui_surface *s, const brw_panel *p)
{
    const int w = 420, h = 74, x = (BRW_W - w) / 2, y = 54 + 32 * 5 - 8;
    char t[32];
    ui_fill(s, x, y, w, h, UI_BLACK); ui_outline(s, x, y, w, h, 2, UI_AMBER);
    const int bw = ui_text_w(&UI_L, p->big) + 2 * UI_PAD, box = bw > w - 220 ? w - 220 : bw < 56 ? 56 : bw, bx = x + (w - box) / 2, by = y + 9, bh = 34;
    ui_block(s, bx, by, box, bh, UI_AMBER, UI_BLACK);
    const int tw = ui_text_w(&UI_L, p->big);
    if (tw <= box - 8) ui_text(s, bx + (box - tw) / 2, by + (bh - UI_L.cap) / 2, &UI_L, p->big, UI_BLACK, UI_AMBER);
    else ui_text_fit(s, bx + 6, by + (bh - UI_M.cap) / 2, box - 12, &UI_M, p->big, UI_BLACK, UI_AMBER);
    const int side = bx - x - 2 * UI_PAD, my = by + (bh - UI_M.cap) / 2, lw = ui_text_w(&UI_M, p->before);
    if (p->before[0]) ui_text_fit(s, lw < side ? bx - UI_PAD - lw : x + UI_PAD, my, side, &UI_M, p->before, UI_GREY, UI_BLACK);
    if (p->after[0]) ui_text_fit(s, bx + box + UI_PAD, my, side, &UI_M, p->after, UI_GREY, UI_BLACK);
    snprintf(t, sizeof t, "next %s", p->what);
    const int hy = y + h - 10 - UI_S.cap, hw = ui_hint_w(UI_I_TURN, NULL, t) + 2 * UI_PAD + ui_hint_w(UI_I_PUSH, NULL, "done");
    int hx = ui_hint(s, x + (w - hw) / 2, hy, UI_I_TURN, NULL, t, UI_GREY);
    ui_hint(s, hx + 2 * UI_PAD, hy, UI_I_PUSH, NULL, "done", UI_GREY);
}

/* ---- the LIST MENU ---- */
#define LM_ROW 32
static void draw_menu(const ui_surface *s, const brw_panel *p)
{
    const int rows = p->n < PAN_ROWS - 1 ? p->n : PAN_ROWS - 1, w = 540, h = 30 + rows * LM_ROW + 6, x = (BRW_W - w) / 2, y = 36, sc = p->n > rows ? UI_SCROLL + 3 : 0;
    ui_fill(s, x, y, w, h, UI_BLACK); ui_outline(s, x, y, w, h, UI_FRAME, UI_CYAN);
    ui_fill(s, x + UI_FRAME, y + UI_FRAME, w - 2 * UI_FRAME, 27, UI_BAR);
    ui_text(s, x + UI_PAD, y + (30 - UI_B.cap) / 2, &UI_B, p->title, UI_WHITE, UI_BAR);
    const char *back = "back";
    const int bw = ui_hint_w(UI_I_PUSH, NULL, "choose") + 2 * UI_PAD + ui_hint_w(UI_I_N, "BACK", back);
    if (p->beat) ui_hint_on(s, x + w - UI_PAD - bw - 2 * UI_PAD - ui_hint_w(UI_I_N, "BEAT < >", "order"), y + (30 - UI_S.cap) / 2, UI_I_N, "BEAT < >", "order", UI_GREY, UI_BAR);
    int hx = ui_hint_on(s, x + w - UI_PAD - bw, y + (30 - UI_S.cap) / 2, UI_I_PUSH, NULL, "choose", UI_GREY, UI_BAR);
    ui_hint_on(s, hx + 2 * UI_PAD, y + (30 - UI_S.cap) / 2, UI_I_N, "BACK", back, UI_GREY, UI_BAR);
    ui_fill(s, x + UI_FRAME, y + 29, w - 2 * UI_FRAME, 1, UI_LINE);
    for (int r = 0; r < rows; r++) {
        const int ry = y + 30 + r * LM_ROW, on = p->top + r == p->cur, ty = ry + (LM_ROW - 1 - UI_M.cap) / 2;
        const ui_ink in = ui_row(s, x + UI_FRAME, ry, w - 2 * UI_FRAME - sc, LM_ROW, on ? UI_SELECTED : UI_IDLE, 1);
        int right = x + w - UI_PAD - sc;
        if (p->row[r].more) { right -= ui_icon_w(UI_I_MORE); ui_icon(s, right, ry + (LM_ROW - 1 - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.sub); right -= UI_GAP; }
        if (p->row[r].on) ui_fill(s, x + UI_PAD, ry + (LM_ROW - 1 - 10) / 2, 10, 10, in.bg == UI_BLACK ? UI_CYAN : UI_BLACK);
        const int nx = ui_text(s, x + UI_PAD + 20, ty, &UI_M, p->row[r].text, in.text, in.bg) + 2 * UI_GAP, vw = ui_text_w(&UI_M, p->row[r].val);
        if (vw <= right - nx) ui_text_right(s, right, ty, &UI_M, p->row[r].val, in.sub, in.bg); else ui_text_fit(s, nx, ty, right - nx, &UI_M, p->row[r].val, in.sub, in.bg);
    }
    if (sc) ui_scroll(s, x + w - UI_FRAME - UI_SCROLL, y + 30, rows * LM_ROW, p->top, rows, p->n);
}

/* ---- a name, letter by letter ---- */
static void draw_write(const ui_surface *s, const brw_panel *p)
{
    const int w = BRW_W - 16, h = 196, x = 8, y = 36, end = p->write->at < 0, any = p->write->t[0] != 0, ty = y + (30 - UI_S.cap) / 2; const char *push = end ? "done" : "add", *back = any ? "delete" : "back";
    ui_fill(s, x, y, w, h, UI_BLACK); ui_outline(s, x, y, w, h, UI_FRAME, UI_CYAN);
    ui_fill(s, x + UI_FRAME, y + UI_FRAME, w - 2 * UI_FRAME, 27, UI_BAR);
    ui_text(s, x + UI_PAD, y + (30 - UI_B.cap) / 2, &UI_B, p->title, UI_WHITE, UI_BAR);
    int hx = x + w - UI_PAD - ui_hint_w(UI_I_PUSH, NULL, push) - ui_hint_w(UI_I_N, "BACK", back) - ui_hint_w(UI_I_N, "SHIFT + TURN", "further") - 4 * UI_PAD;
    hx = ui_hint_on(s, hx, ty, UI_I_N, "SHIFT + TURN", "further", UI_GREY, UI_BAR) + 2 * UI_PAD;
    hx = ui_hint_on(s, hx, ty, UI_I_PUSH, NULL, push, UI_GREY, UI_BAR) + 2 * UI_PAD;
    ui_hint_on(s, hx, ty, UI_I_N, "BACK", back, UI_GREY, UI_BAR);
    ui_write_draw(s, x + 12, y + 40, w - 24, p->write, "DONE", any);
}

void brw_panel_draw(uint16_t *px, const brw_panel *p)
{
    const ui_surface s = { px, BRW_W, BRW_H };
    if (p->kind == PAN_FIND) draw_find(&s, p); else if (p->kind == PAN_JUMP) draw_jump(&s, p); else if (p->kind == PAN_MENU) draw_menu(&s, p); else if (p->kind == PAN_WRITE) draw_write(&s, p);
}
