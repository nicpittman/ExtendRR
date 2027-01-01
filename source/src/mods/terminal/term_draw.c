/* term_draw.c -- ExtendRR: the terminal's picture: 25 rows of 79 letters, only the rows that changed (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * From the top: the text, the line that is typed with what TURN has chosen in grey behind the cursor, four rows of what can come
 * next, one line about the chosen one. While a command goes on the text has all of it. The last row says what the keys do.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "term.h"

#define W 800
#define H 480
#define X0 5
#define Y0 1
#define GRID 4                                   /* rows of choices */

const char *const tt_pads[2][4] = { { "files", "top", "log", "mods" }, { "free", "df", "dmesg", "tour" } };

static const uint16_t INK[TC_N] = { [TC_TEXT] = UI_RGB(204, 210, 216), [TC_DIM] = UI_RGB(118, 128, 140), [TC_WHITE] = UI_RGB(255, 255, 255), [TC_GREEN] = UI_RGB(94, 222, 128),
                                    [TC_CYAN] = UI_RGB(86, 206, 230), [TC_BLUE] = UI_RGB(110, 168, 255), [TC_AMBER] = UI_RGB(255, 190, 70), [TC_RED] = UI_RGB(255, 100, 92) };
static uint16_t g_mix[TC_BAR * 2][16];           /* a colour's sixteen steps from its ground */
static tt_cell g_was[TT_ROWS + 1][TT_COLS];
static tt_cell g_now[TT_ROWS + 1][TT_COLS];

static void mixes(void)
{
    if (g_mix[TC_WHITE][15]) return;
    for (int c = 0; c < TC_N; c++) for (int k = 0; k < 16; k++) {
        int r = (INK[c] >> 11) * k / 15, g = (INK[c] >> 5 & 63) * k / 15, b = (INK[c] & 31) * k / 15;
        int r2 = (INK[c] >> 11) * (15 - k) / 15, g2 = (INK[c] >> 5 & 63) * (15 - k) / 15, b2 = (INK[c] & 31) * (15 - k) / 15;
        g_mix[c][k] = (uint16_t)(r << 11 | g << 5 | b); g_mix[TC_BAR + c][k] = (uint16_t)(r2 << 11 | g2 << 5 | b2);
    }
}
static void row_px(uint16_t *px, int row)
{
    uint16_t *to = px + (Y0 + row * TT_HIGH) * W + X0;
    for (int c = 0; c < TT_COLS; c++, to += TT_WIDE) {
        tt_cell k = g_now[row][c];
        const uint8_t (*g)[TT_WIDE / 2] = tt_font[k.ch >= 32 && k.ch < 127 ? k.ch - 32 : '?' - 32];
        const uint16_t *mix = g_mix[k.col & (TC_BAR * 2 - 1)];
        for (int y = 0; y < TT_HIGH; y++) for (int x = 0; x < TT_WIDE / 2; x++) { to[y * W + 2 * x] = mix[g[y][x] >> 4]; to[y * W + 2 * x + 1] = mix[g[y][x] & 15]; }
    }
}
static int put(int row, int at, int col, const char *t)      /* returns where it ends */
{
    for (; *t && at < TT_COLS; t++, at++) if (at >= 0) g_now[row][at] = (tt_cell){ (uint8_t)*t, (uint8_t)col };
    return at;
}
/* The line that is typed. A long one shows its end */
static void prompt(int row)
{
    char p[LI_PATH + 16], t[3 * LI_PATH + 8], a[3 * LI_PATH + 8], g[80]; int col, n, at;
    tt_prompt(a, sizeof a); tt_plain(a, p, sizeof p);
    tt_typed(a, sizeof a); tt_plain(a, t, sizeof t);
    tt_item(tt->p.cur, g, sizeof g, &col);
    if (g[0] == '[') g[0] = 0;
    n = (int)strlen(p);
    int room = TT_COLS - 26, over = n + (int)strlen(t) - room;      /* room for the choice behind it */
    if (over > 0) { int cut = over + 3 < n - 2 ? over + 3 : n - 2 > 0 ? n - 2 : 0; memmove(p, p + cut, (size_t)(n - cut) + 1); at = put(row, 0, TC_DIM, "..."); over -= cut - 3; }
    else at = put(row, 0, TC_GREEN, "");
    int first = at;
    at = put(row, at, TC_BLUE, p);
    if (!first) put(row, 0, TC_GREEN, "extendrr"), g_now[row][8].col = TC_DIM;
    if (at >= 2) g_now[row][at - 2].col = TC_DIM;
    at = put(row, at, TC_WHITE, over > 0 && over < (int)strlen(t) ? t + over : t);
    if (at < TT_COLS) {
        g_now[row][at] = (tt_cell){ (uint8_t)(g[0] ? g[0] : ' '), TC_BAR + TC_WHITE };      /* the cursor */
        if (g[0]) put(row, at + 1, TC_DIM, g + 1);
    }
}
static void choices(int row)
{
    char t[TT_COLS + 1], b[TT_COLS + 1]; int col, w = tt->p.wide;
    for (int r = 0; r < GRID; r++) for (int c = 0; c < tt->p.per; c++) {
        int i = (tt->p.top + r) * tt->p.per + c, on = i == tt->p.cur;
        if (i >= tt->p.n) break;
        tt_item(i, t, sizeof t, &col);
        if ((int)strlen(t) > w - 2) { t[w - 3] = '~'; t[w - 2] = 0; }
        snprintf(b, sizeof b, " %s ", t);
        put(row + r, c * w, on ? TC_BAR + TC_GREEN : col, b);
    }
    tt_help(b, sizeof b);
    put(row + GRID, 1, tt->p.word ? TC_AMBER : TC_DIM, b);
}
static int key(int at, int end, const char *k, const char *does)
{
    if (at + (int)strlen(k) + (int)strlen(does) + 1 > end) return at;
    at = put(TT_ROWS, at, TC_BAR + TC_TEXT, k); at = put(TT_ROWS, at, TC_BAR + TC_TEXT, " ");
    return put(TT_ROWS, at, TC_BAR + TC_TEXT, does) + 2;
}
static void bar(const struct tt_look *l, int back, int files)
{
    char b[TT_COLS + 1]; int deck, end = TT_COLS;
    for (int c = 0; c < TT_COLS; c++) g_now[TT_ROWS][c] = (tt_cell){ ' ', TC_BAR + TC_TEXT };
    for (int d = DECKS_MOST - 1; d >= 0 && !l->shift; d--) if (l->deck[d][0]) { end -= (int)strlen(l->deck[d]) + 2; put(TT_ROWS, end, TC_BAR + (l->soon[d] ? TC_RED : TC_CYAN), " "); put(TT_ROWS, end + 1, TC_BAR + (l->soon[d] ? TC_RED : TC_CYAN), l->deck[d]); put(TT_ROWS, end + 1 + (int)strlen(l->deck[d]), TC_BAR + (l->soon[d] ? TC_RED : TC_CYAN), " "); }
    long ms = li_waits(&deck);
    if (l->shift) {
        int at = 1;
        for (int d = 0; d < 2; d++) for (int k = 0; k < 4; k++) {
            const char *is = files ? tt_files_place_name(d * 4 + k) : tt_pads[d][k];
            if (is) at = put(TT_ROWS, at, TC_BAR + (d ? TC_AMBER : TC_GREEN), " "), at = put(TT_ROWS, at, TC_BAR + (d ? TC_AMBER : TC_GREEN), is), at = put(TT_ROWS, at, TC_BAR + (d ? TC_AMBER : TC_GREEN), " ");
        }
        put(TT_ROWS, at + 1, TC_BAR + TC_TEXT, files ? "TURN a page" : tt->run && tt->run->go == go_top ? "TURN faster  PUSH save" : back ? "TURN look back  PUSH save" : "PUSH save");
        return;
    }
    if (tt->said[0]) { put(TT_ROWS, 1, TC_BAR + TC_GREEN, tt->said); return; }
    if (tt->run && !files && tt->asked == 2 && ms > 400) { put(TT_ROWS, 1, TC_BAR + TC_AMBER, deck ? "a deck is loading and has priority" : ms > 3000 ? "no answer yet. BACK stops" : "reading"); return; }
    if (tt->up && !files) { snprintf(b, sizeof b, tt->run ? "%d lines back. TURN: further. PUSH: newest line" : "%d lines back. SHIFT + TURN: further. TURN: newest line", tt->up); put(TT_ROWS, 1, TC_BAR + TC_AMBER, b); return; }
    const char *w[12]; int at = 1, n = tt_words(w);
    for (int i = 0; i < n; i += 2) at = key(at, end, w[i], w[i + 1]);
}
void tt_draw(uint16_t *px, const struct tt_look *l, int all)
{
    int files = tt->run && tt->run->go == go_files, tall = tt->run && (tt->log || (tt->run->push && tt->run->go != go_tail) || xrr_now_ms() - tt->began > 300), rows = tall ? TT_ROWS : TT_ROWS - 2 - GRID;
    long end = tt_end(), first = end - rows + 1 - tt->up;
    mixes();
    for (int r = 0; r <= TT_ROWS; r++) for (int c = 0; c < TT_COLS; c++) g_now[r][c] = (tt_cell){ ' ', TC_TEXT };
    if (files) { tt_files_draw(g_now); goto drawn; }
    if (first < tt->first) { first = tt->first; tt->up = end - rows + 1 > first ? (int)(end - rows + 1 - first) : 0; }
    int lines = end - first + 1 < rows ? (int)(end - first + 1) : rows;
    for (int r = 0; r < lines; r++) tt_row(first + r, g_now[r]);
    if (!tt->run) { prompt(lines); choices(lines + 1); }
    else if (tall && lines < TT_ROWS) g_now[lines][0].col = TC_BAR + TC_WHITE;
drawn:
    if (tt->keys) tt_keys_draw(g_now);
    bar(l, end - tt->first >= rows, files);
    if (all) for (int i = 0; i < W * H; i++) px[i] = 0;
    for (int r = 0; r <= TT_ROWS; r++) if (all || memcmp(g_was[r], g_now[r], sizeof g_now[r])) { row_px(px, r); memcpy(g_was[r], g_now[r], sizeof g_now[r]); }
    if (all) for (int x = 0; x < W; x++) for (int y = 0; y < TT_HIGH; y++) if (x < X0 || x >= X0 + TT_COLS * TT_WIDE) px[(Y0 + TT_ROWS * TT_HIGH + y) * W + x] = g_mix[TC_BAR + TC_TEXT][0];
}
