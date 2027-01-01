/* decktest_box.c -- ExtendRR: the deck test on the screen. See decktest_box.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Small while it measures: a line at the top, or the box with the numbers after PUSH. It is drawn when its words or its seconds
 * change, not oftener: it should not be what is measured. The result is one screen, so that one photo has everything.
 */
#include "decktest_box.h"
#include "../fullcheck/fullcheck.h"
#include "../../core/xrr.h"
#include <string.h>

#if __has_include("../../ui/ui.h")
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../tests/look.h"

#define RW  760                          /* the result */
#define RH  452
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct dt_show g_show;
static uint16_t g_px[TL_W * TL_H];       /* all but the result, one at a time */
static uint16_t *g_big;                  /* the result: made the first time, kept */

static const char *const WORD[] = { "", "YES", "ONLY JUST", "NO", "NOT KNOWN", "NOT TESTED" };
static const uint16_t COLOUR[] = { UI_GREY, UI_GREEN, UI_AMBER, UI_RED, UI_AMBER, UI_GREY };
static struct dt_show g_now;             /* the menu's thread: what it draws */
static const struct dt_show *now(void) { pthread_mutex_lock(&g_mx); g_now = g_show; pthread_mutex_unlock(&g_mx); return &g_now; }
static const char *name(const struct dt_show *d, char t[40]) { if (d->decks) snprintf(t, 40, "DECK TEST, %d DECKS", (int)d->decks); else snprintf(t, 40, "DECK TEST: CONTROLS"); return t; }

static void draw_line(void)              /* also the step while a list is up: no key is ours then */
{
    const ui_surface s = { g_px, TS_LINE_W, TS_LINE_H }; const struct dt_show *d = now();
    char t[64]; int y = (TS_LINE_H - UI_S.cap) / 2, right;
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK); ui_outline(&s, 0, 0, s.w, s.h, 1, UI_CYAN);
    if (d->thin) {
        int x = ui_text(&s, 8, y, &UI_B, d->head, d->good ? UI_GREEN : UI_AMBER, UI_BLACK) + 14;
        right = ui_text_right(&s, s.w - 8, y, &UI_B, d->count, UI_WHITE, UI_BLACK) - 14;
        ui_text_fit(&s, x, y, right - x, &UI_S, d->text, UI_WHITE, UI_BLACK);
        return;
    }
    ts_left(t, sizeof t, d->part, d->parts, d->left_s, 0); right = ts_line_end(&s, y, t, "big", "stop the test");
    snprintf(t, sizeof t, "%d DECKS", (int)d->decks);
    int x = ui_text(&s, 8, y, &UI_S, t, UI_CYAN, UI_BLACK) + 10;
    ui_text_fit(&s, x, y, right - x, &UI_S, d->note[0] ? d->note : d->text, d->note[0] ? UI_AMBER : UI_WHITE, UI_BLACK);
}
static void draw_guide(void)             /* the DJ's turn: one thing */
{
    const ui_surface s = { g_px, TL_W, TL_STEP_H }; const struct dt_show *d = now();
    char t[40]; int y = tl_foot(&s), x = TL_PAD, right;
    tl_frame(&s, name(d, t));
    if (d->steps && d->step >= d->steps) tl_right(&s, "");
    else tl_time(&s, d->steps ? d->step + 1 : d->part, d->steps ? d->steps : d->parts, d->waits || !d->steps ? d->left_s : -1, d->waits);
    right = d->count[0] ? ui_text_right(&s, s.w - TL_PAD, TL_HEAD, &UI_L, d->count, UI_WHITE, UI_BLACK) - 16 : s.w - TL_PAD;
    if (d->good) { ui_icon(&s, x, TL_HEAD + 4, UI_I_DONE, UI_GREEN); x += 22; }
    ui_text_fit(&s, x, TL_HEAD, right - x, &UI_L, d->head, d->good ? UI_GREEN : UI_AMBER, UI_BLACK);
    ui_text_fit(&s, TL_PAD, TL_HEAD + 32, TL_IN, &UI_R, d->need[0] ? d->need : d->text, UI_WHITE, UI_BLACK);
    if (d->steps) for (x = TL_PAD; x < TL_PAD + 20 * d->steps; x += 20) {          /* a square for each step */
        int i = (x - TL_PAD) / 20;
        if (d->ticks >> i & 1) ui_icon(&s, x, y - 1, UI_I_DONE, UI_GREEN); else ui_outline(&s, x, y - 1, 12, 12, 1, i == d->step ? UI_AMBER : UI_GREY);
    }
    else if (d->push[0]) x = ui_hint(&s, TL_PAD, y, UI_I_PUSH, NULL, d->push, UI_WHITE) + 16;
    else x = TL_PAD;
    const char *stop = d->decks ? "stop the test" : "skip", *also = d->note[0] ? d->note : d->todo[0];
    ui_text_fit(&s, x, y, s.w - TL_PAD - ui_hint_w(0, "BACK", stop) - 16 - x, &UI_S, also, d->note[0] ? UI_AMBER : UI_GREY, UI_BLACK);
    tl_keys(&s, NULL, stop);
}
static void draw_numbers(void)
{
    const ui_surface s = { g_px, TL_W, TL_H }; const struct dt_show *d = now();
    char t[40];
    tl_frame(&s, name(d, t)); tl_time(&s, d->part, d->parts, d->left_s, 0);
    tl_head(&s, d->note[0] ? d->note : d->text, d->note[0] ? UI_AMBER : UI_WHITE);
    for (int i = 0; i < DT_NUMS; i++) {
        int y = TL_BODY + 19 * i;
        ui_text(&s, TL_PAD, y, &UI_S, d->num_name[i], UI_GREY, UI_BLACK);
        for (int k = 0; k < 2; k++) if (d->num[i][k][0]) { int w = d->num_word[i][k]; ui_text_right(&s, s.w - TL_PAD - (k ? 0 : 110), y, &UI_B, d->num[i][k], w == DT_JUST || w == DT_NO ? COLOUR[w] : UI_WHITE, UI_BLACK); }
    }
    tl_keys(&s, "small", "stop the test");
}
static void draw_ask(void)
{
    const ui_surface s = { g_px, TL_W, TL_H }; const struct dt_show *d = now();
    char t[96]; int ok = d->real[0] == DT_READY && d->real[1] == DT_READY;
    tl_frame(&s, "DECK TEST"); tl_right(&s, d->is_long ? "20 minutes" : "about 8 minutes");
    if (d->is_long) snprintf(t, sizeof t, "Can it play %d decks for 20 minutes?", (int)d->decks); else snprintf(t, sizeof t, "Can it play 3 decks? And 4?");
    tl_head(&s, t, UI_WHITE);
    tl_row(&s, 0, 5, 0, d->text[0] ? d->text : d->is_long ? "Play as always. Load songs." : "You do not hear decks 3 and 4.", UI_GREY);
    for (int k = 0; k < 2; k++) { snprintf(t, sizeof t, "Deck %d: %s", k + 1, d->side[k]); tl_row(&s, 1 + k, 5, d->real[k] == DT_READY ? TG_OK : TG_LOOK, t, d->real[k] == DT_READY ? UI_WHITE : UI_AMBER); }
    if (!ok) tl_row(&s, 4, 5, 0, d->head[0] ? d->head : "The test waits for you.", UI_WHITE);
    tl_keys(&s, ok ? "start" : d->push, "not now");
}
static void draw_hear(void)
{
    const ui_surface s = { g_px, TL_W, TL_LOW_H }; const struct dt_show *d = now();
    tl_frame(&s, "HEAR DECK 3"); tl_right(&s, d->part >= 2 ? "speakers" : "headphones only");
    tl_head(&s, d->todo[0], UI_WHITE);
    tl_row(&s, 0, 3, 0, d->todo[1], UI_WHITE); tl_row(&s, 1, 3, 0, d->text, UI_AMBER);
    tl_keys(&s, d->push3, d->part == 0 ? "back" : "stop it");
}
#define PAD TL_PAD
static void draw_result(void)
{
    const ui_surface s = { g_big, RW, RH }; const struct dt_show *d = now();
    static const int X[3] = { 396, 516, 636 };           /* the columns: 2, 3, 4 decks */
    int y = TL_HEAD, foot = tl_foot(&s); char t[64];
    tl_frame(&s, "DECK TEST: RESULT"); ui_text_right(&s, s.w - TL_PAD, 13, &UI_S, d->line[DT_LINES - 1], strncmp(d->line[DT_LINES - 1], "NOT", 3) ? UI_GREEN : UI_AMBER, UI_BLACK);
    for (int k = 0; k < 2; k++) {
        int w = d->extra[k].word;
        if (d->is_long && d->decks != k + 3) continue;
        snprintf(t, sizeof t, "%d decks: ", k + 3);
        int x = ui_text(&s, PAD, y, &UI_L, t, UI_WHITE, UI_BLACK);
        char fair[40]; int left, got = dt_fair(d, k, fair, sizeof fair, &left) && w == DT_OPEN;          /* one part without an answer does not take the others away */
        x = ui_text(&s, x, y, &UI_L, got ? fair : w ? WORD[w] : "NOT TESTED", got ? UI_WHITE : COLOUR[w], UI_BLACK) + 16;
        ui_text_fit(&s, x, y, RW - TL_PAD - x, &UI_S, d->extra[k].why, UI_WHITE, UI_BLACK);
        ui_text_fit(&s, x, y + 15, RW - TL_PAD - x, &UI_S, d->extra[k].numbers, UI_GREY, UI_BLACK);
        y += 36;
    }
    y += 2; ui_fill(&s, PAD, y, RW - 2 * PAD, 1, UI_LINE); y += 8;
    for (int n = 0; n < 3; n++) { snprintf(t, sizeof t, "%d DECKS", n + 2); ui_text(&s, X[n], y, &UI_S, t, UI_CYAN, UI_BLACK); }
    y += 18;
    if (!d->is_long) {
        for (int c = 0; c < DT_CASES; c++, y += 17) {
            ui_text(&s, PAD, y, &UI_S, DT_CASE_SAY[c], UI_WHITE, UI_BLACK);
            for (int n = 0; n < 3; n++) { int w = d->cell[c][n]; ui_text(&s, X[n], y, &UI_B, w < 0 ? "-" : w ? WORD[w] : "-", w < 0 ? UI_GREY : COLOUR[w], UI_BLACK); }
        }
        y += 6;
    }
    for (int i = 0; i < DT_NUMS; i++, y += 15) {
        ui_text(&s, PAD, y, &UI_S, d->num_name[i], UI_GREY, UI_BLACK);
        for (int n = 0; n < 3; n++) if (d->num[i][n][0]) { int w = d->num_word[i][n]; ui_text(&s, X[n], y, &UI_S, d->num[i][n], w == DT_JUST || w == DT_NO ? COLOUR[w] : UI_WHITE, UI_BLACK); }
    }
    y += 6;
    for (int i = 0; i < DT_LINES - 1 && y < foot - 40; i++) if (d->line[i][0]) {                      /* the first over the whole width, the controls two on a line */
        int half = i > 0, x = half && !(i & 1) ? RW / 2 : PAD;
        ui_text_fit(&s, x, y, half ? RW / 2 - PAD - 8 : RW - 2 * PAD, &UI_S, d->line[i], UI_WHITE, UI_BLACK);
        if (!half || !(i & 1)) y += 16;
    }
    int x = PAD;
    for (int i = 0; i < d->choices; i++) {
        int w = ui_text_w(&UI_B, d->choice[i]) + 16;
        if (i == d->at) ui_block(&s, x, foot - 9, w, 26, UI_AMBER, UI_BLACK); else ui_ring(&s, x, foot - 9, w, 26, UI_GREY, UI_BLACK);
        ui_text(&s, x + 8, foot - 1, &UI_B, d->choice[i], i == d->at ? UI_BLACK : UI_WHITE, i == d->at ? UI_AMBER : UI_BLACK);
        x += w + 8;
    }
    ui_text_fit(&s, PAD, foot - 29, RW - 2 * PAD, &UI_S, d->deck3, UI_WHITE, UI_BLACK);
    const char *key = d->at ? "BACK" : "PUSH or BACK";           /* CLOSE is the first choice */
    ui_hint(&s, RW - PAD - ui_hint_w(0, key, "close"), foot, 0, key, "close", UI_WHITE);
}
#define VIEW(name, w, h, y, px, draw, what) static rrp_view name = { w, h, (800 - w) / 2, y, 255, px, draw, what, 1 }
VIEW(ASK_V, TL_W, TL_H, TL_Y, g_px, draw_ask, "deck test box");
VIEW(HEAR_V, TL_W, TL_LOW_H, TL_LOW_Y, g_px, draw_hear, "deck test box");
VIEW(LINE_V, TS_LINE_W, TS_LINE_H, 0, g_px, draw_line, "deck test line");
VIEW(GUIDE_V, TL_W, TL_STEP_H, 0, g_px, draw_guide, "deck test guide");
VIEW(NUM_V, TL_W, TL_H, TL_Y, g_px, draw_numbers, "deck test numbers");
VIEW(RESULT_V, RW, RH, (480 - RH) / 2, NULL, draw_result, "deck test result");

static int show(const struct dt_show *s)
{
    static int up;
    const rrp_view *v = NULL;
    if (s && s->state == DT_RESULT && !g_big) { g_big = calloc(RW * RH, 2); RESULT_V.px = g_big; }
    if (s) v = s->state == DT_ASK ? &ASK_V : s->state == DT_HEAR ? &HEAR_V : s->state == DT_GUIDE ? (s->thin ? &LINE_V : &GUIDE_V) : s->state == DT_RESULT ? (g_big ? &RESULT_V : NULL) : s->big ? &NUM_V : &LINE_V;
    if (!v) { if (up) xrr_box(NULL, 0); return up = 0; }
    pthread_mutex_lock(&g_mx);
    int changed = !up || memcmp(&g_show, s, sizeof *s) != 0;
    g_show = *s;
    pthread_mutex_unlock(&g_mx);
    return up = xrr_box(v, changed);
}
#else
static int show(const struct dt_show *s) { (void)s; return 0; }
#endif
/* Full check shows it on its own page (src/mods/fullcheck): not 0 = it does, above 0 = it is up */
XRR_MAY_LACK(xrr_fullcheck_decktest);
int dt_show(const struct dt_show *s)
{
    int led = xrr_fullcheck_decktest ? xrr_fullcheck_decktest(s) : 0;
    if (led) { show(NULL); return led > 0; }
    return show(s);
}
