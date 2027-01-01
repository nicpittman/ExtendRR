/* fc_box.c -- ExtendRR: Full check on the screen (see fc_box.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One table for the whole check: it fills up while the parts run, and at the end it is the result. The keys have a box of
 * their own, a page for each part of the panel. It is drawn again only when its words change, once a second at most while
 * something is measured: it should not be what is measured.
 */
#include "fc_box.h"
#include <string.h>

#if __has_include("../../ui/ui.h")
#include <pthread.h>
#include <stdio.h>
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../tests/look.h"
#include "../decktest/decktest_box.h"
#include "fc_keys.h"

#define KH   310                                 /* the keys: all of one part of the panel */
#define PAD  TL_PAD
#define COLS 5
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct fc_show g_show;
static uint16_t g_px[TL_W * KH];

static struct fc_show now(void) { pthread_mutex_lock(&g_mx); struct fc_show s = g_show; pthread_mutex_unlock(&g_mx); return s; }
static const char *deck_says(int k) { static const char *const SAY[] = { "ready", "does not play", "MASTER TEMPO is off" }; return SAY[k < 0 || k > 2 ? 1 : k]; }
static void decks(const ui_surface *s, int x, int y, const int32_t deck[2])
{
    char t[16];
    for (int d = 0; d < 2; d++) {
        int k = deck[d] < 0 || deck[d] > 2 ? 1 : deck[d];
        snprintf(t, sizeof t, "Deck %d", d + 1);
        x = ui_text(s, x, y, &UI_S, t, UI_WHITE, UI_BLACK) + UI_GAP;
        x = ui_text(s, x, y, &UI_S, deck_says(k), k == DT_READY ? UI_GREEN : UI_AMBER, UI_BLACK) + 3 * UI_GAP;
    }
}
static void draw_ask(const ui_surface *s, const struct fc_show *f)
{
    char t[48];
    tl_frame(s, "FULL CHECK"); tl_right(s, "about 12 minutes");
    tl_head(s, "Test the whole player?", UI_WHITE);
    tl_row(s, 0, 5, 0, "Automatic first. Then press every button.", UI_WHITE);
    for (int d = 0; d < 2; d++) { snprintf(t, sizeof t, "Deck %d: %s", d + 1, deck_says(f->deck[d])); tl_row(s, 1 + d, 5, f->deck[d] == DT_READY ? TG_OK : TG_LOOK, t, f->deck[d] == DT_READY ? UI_WHITE : UI_AMBER); }
    tl_row(s, 3, 5, 0, f->doing[0] ? f->doing : "Not during a set.", UI_WHITE);
    tl_keys(s, "start", "not now");
}
/* The seven rows. done: the result, so an empty one was not tested */
static void table(const ui_surface *s, const struct fc_show *f, int y, int done)
{
    static const uint16_t COLOUR[3] = { UI_GREY, UI_GREEN, UI_AMBER };
    for (int i = 0; i < FR_N; i++, y += done ? 18 : 21) {
        const struct fc_answer *a = &f->a[i];
        int has = done || a->text[0], now_ = !done && !has && f->part == i;
        ui_text(s, PAD, y, &UI_S, fc_name[i], has || now_ ? UI_WHITE : UI_DIM, UI_BLACK);
        if (now_) ui_text(s, PAD + 76, y, &UI_S, "NOW", UI_CYAN, UI_BLACK);
        if (!has) continue;
        ui_text(s, PAD + 76, y, &UI_S, fc_word[a->grade], COLOUR[a->grade], UI_BLACK);
        ui_text_fit(s, PAD + 190, y, s->w - 2 * PAD - 190, &UI_S, a->text, UI_GREY, UI_BLACK);
    }
}
static void draw_run(const ui_surface *s, const struct fc_show *f)
{
    tl_frame(s, "FULL CHECK"); tl_time(s, (int)f->part + 1, FR_N, (int)f->left_s, 0);
    table(s, f, 42, 0);
    ui_text_fit(s, PAD, f->songs ? 192 : 194, TL_IN, f->songs ? &UI_R : &UI_S, f->doing, f->songs ? UI_AMBER : UI_WHITE, UI_BLACK);
    if (f->songs) decks(s, PAD, 213, f->deck); else tl_bar(s, tl_foot(s) - 16, (int)f->done, (int)f->of);
    tl_keys(s, f->push[0] ? f->push : "skip this part", "stop the test");
}
/* as many words of t as fit into w; returns the rest */
static const char *line(const ui_surface *s, int y, int w, const char *t, int last)
{
    char b[128];
    size_t n = 0, end = 0;
    if (last) { ui_text_fit(s, PAD, y, w, &UI_S, t, UI_AMBER, UI_BLACK); return t + strlen(t); }
    while (t[n] && n < sizeof b - 1) {
        b[n] = t[n]; b[n + 1] = 0; n++;
        if (t[n] && t[n] != ' ') continue;
        if (ui_text_w(&UI_S, b) > w) break;
        end = n;
    }
    if (!end) end = n;
    memcpy(b, t, end); b[end] = 0;
    ui_text(s, PAD, y, &UI_S, b, UI_AMBER, UI_BLACK);
    return t[end] == ' ' ? t + end + 1 : t + end;
}
static void draw_result(const ui_surface *s, const struct fc_show *f)
{
    tl_frame(s, "FULL CHECK: RESULT"); tl_right(s, f->end);
    table(s, f, 40, 1);
    if (f->missing[0]) { const char *t = line(s, 168, TL_IN, f->missing, 0); if (*t) line(s, 183, TL_IN, t, 1); }
    ui_text_fit(s, PAD, 200, TL_IN, &UI_S, f->deck3, UI_WHITE, UI_BLACK);
    tl_saved(s, f->saved);
    tl_keys(s, "close", "close");
}
static void chip(const ui_surface *s, int x, int y, int w, int h, const char *t, int st, int asked)
{
    int tx = x + (w - ui_text_w(&UI_S, t)) / 2, ty = y + (h - UI_S.cap) / 2;
    if (st == FK_ANSWERED) { ui_block(s, x, y, w, h, UI_GREEN, UI_BLACK); ui_text(s, tx, ty, &UI_S, t, UI_BLACK, UI_GREEN); return; }
    if (asked) ui_outline(s, x - 1, y - 1, w + 2, h + 2, 2, UI_AMBER);       /* into the gap: MASTER TEMPO fills its place */
    else ui_ring(s, x, y, w, h, st == FK_SKIPPED ? UI_LINE : UI_DIM, UI_BLACK);
    int end = ui_text(s, tx, ty, &UI_S, t, asked ? UI_WHITE : st == FK_SKIPPED ? UI_DIM : UI_GREY, UI_BLACK);
    if (st == FK_SKIPPED) ui_fill(s, tx - 2, ty + UI_S.cap / 2, end - tx + 3, 1, UI_GREY);      /* struck out: a colour never says it alone */
}
static void draw_keys(const ui_surface *s, const struct fc_show *f)
{
    static const char *const SAY[] = { "Press", "Turn", "Move", "Switch", "Touch the", "Turn the", "Turn the" }, *const TAIL[] = { "", " a little", " a little", "", "", "", "" };
    const struct fk_item *k = fk_at(f->asked);
    int w = (s->w - 12 - 3 * (COLS - 1)) / COLS, n = 0, got = 0, page = k->page, foot = tl_foot(s), last = f->asked == fk_count() - 1;           /* nearly the whole width: MASTER TEMPO has to fit on one */
    char t[64];
    for (int i = 0; i < fk_count(); i++) got += f->key[i] == FK_ANSWERED || f->key[i] == FK_SKIPPED;
    snprintf(t, sizeof t, "%s: %s", f->only ? "CONTROLS" : "FULL CHECK", fk_page(page));
    tl_frame(s, t); tl_time(s, got, fk_count(), (int)f->waits_s, 1);
    if (k->how >= FK_TOUCH) snprintf(t, sizeof t, "%s", k->how == FK_TOUCH ? "Touch the top of the wheel" : k->how == FK_WHEEL ? "Turn the wheel" : "Turn BROWSE");
    else snprintf(t, sizeof t, "%s %s%s", SAY[k->how], k->name, TAIL[k->how]);
    tl_head(s, t, UI_AMBER);
    ui_text(s, PAD, 74, &UI_S, last ? "This is the last one. Then you see the result." : "Any order is fine. Only knobs and faders still change the music.", UI_WHITE, UI_BLACK);
    for (int i = 0; i < fk_count(); i++) {
        if (fk_at(i)->page != page) continue;
        chip(s, 6 + n % COLS * (w + 3), 92 + n / COLS * 31, w, 27, fk_at(i)->name, f->key[i], i == f->asked);
        n++;
    }
    int x = ui_hint(s, PAD, foot, UI_I_TURN, NULL, "another key", UI_WHITE) + 3 * UI_GAP;
    x = ui_hint(s, x, foot, UI_I_PUSH, NULL, "skip", UI_WHITE) + 3 * UI_GAP;
    ui_hint(s, x, foot, 0, "HOLD", "skip this page", UI_WHITE);
    if (!last) tl_keys(s, NULL, "stop the test");
}
static void draw_table(void)
{
    const ui_surface s = { g_px, TL_W, TL_H };
    const struct fc_show f = now();
    if (f.stage == FS_ASK) draw_ask(&s, &f); else if (f.stage == FS_RUN) draw_run(&s, &f); else draw_result(&s, &f);
}
static void draw_grid(void)
{
    const ui_surface s = { g_px, TL_W, KH };
    const struct fc_show f = now();
    if (f.stage == FS_KEYS) draw_keys(&s, &f); else tl_frame(&s, "FULL CHECK");
}
static void draw_said(void)
{
    const ui_surface s = { g_px, TS_LINE_W, TS_LINE_H }; int y = (TS_LINE_H - UI_S.cap) / 2;
    const struct fc_show f = now(); char t[96];
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK); ui_outline(&s, 0, 0, s.w, s.h, 1, UI_CYAN);
    snprintf(t, sizeof t, "Full check stopped. %s", f.stage == FS_SAID ? f.saved : "");
    ui_text_fit(&s, 8, y, s.w - 16, &UI_S, t, UI_WHITE, UI_BLACK);
}
static const rrp_view TOP = { TS_LINE_W, TS_LINE_H, TL_X, 0, 255, g_px, draw_said, "full check line", 1 };
static const rrp_view TABLE = { TL_W, TL_H, TL_X, TL_Y, 255, g_px, draw_table, "full check box", 1 };
static const rrp_view GRID = { TL_W, KH, TL_X, (480 - KH) / 2, 255, g_px, draw_grid, "full check keys", 1 };

int fc_box(const struct fc_show *s)
{
    static int up;
    if (!s) { if (up) xrr_box(NULL, 0); return up = 0; }
    pthread_mutex_lock(&g_mx);
    int changed = !up || memcmp(&g_show, s, sizeof *s) != 0;
    g_show = *s;
    pthread_mutex_unlock(&g_mx);
    return up = xrr_box(s->stage == FS_KEYS ? &GRID : s->stage == FS_SAID ? &TOP : &TABLE, changed);
}
#else
int fc_box(const struct fc_show *s) { (void)s; return 0; }
#endif
