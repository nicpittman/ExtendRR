/* headroom_box.c -- ExtendRR: the headroom test's box on the screen. See headroom_box.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In the middle, over whatever is up, so the screen that is measured goes on being drawn around it; or one line at the
 * top, to see that screen (PUSH changes between them). It is drawn again once a second at most: it should not be what is measured.
 */
#include "headroom_box.h"
#include "../fullcheck/fullcheck.h"

#if __has_include("../../ui/ui.h")
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../tests/look.h"

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct hr_box g_show;
static uint16_t g_px[TL_W * TL_H], g_line[TS_LINE_W * TS_LINE_H];

static uint16_t level(int idle) { return idle < 10 ? UI_RED : idle < 25 ? UI_AMBER : UI_GREEN; }

static void room(const ui_surface *s, int i, const char *name, int cpu, int idle, const char *where)
{
    char t[16];
    int x = TL_PAD + 116, y = TL_BODY + 24 * i, w = 220;
    if (cpu) snprintf(t, sizeof t, "%d %%", idle); else snprintf(t, sizeof t, "?");
    ui_text(s, TL_PAD, y, &UI_R, name, UI_GREY, UI_BLACK);
    ui_fill(s, x, y, w, UI_R.cap, UI_LINE);
    if (cpu) ui_fill(s, x, y, w * (idle > 100 ? 100 : idle < 0 ? 0 : idle) / 100, UI_R.cap, level(idle));
    ui_text(s, x + w + 12, y, &UI_R, t, UI_WHITE, UI_BLACK);
    ui_text_fit(s, x + w + 70, y, s->w - TL_PAD - (x + w + 70), &UI_S, where, UI_GREY, UI_BLACK);
}
static void draw_line(void)
{
    const ui_surface s = { g_line, TS_LINE_W, TS_LINE_H };
    char t[24], left[32];
    pthread_mutex_lock(&g_mx);
    const struct hr_box *b = &g_show;
    int y = (TS_LINE_H - UI_S.cap) / 2, x;
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK); ui_outline(&s, 0, 0, s.w, s.h, 1, UI_CYAN);
    x = ui_text(&s, 8, y, &UI_S, "FREE", UI_GREY, UI_BLACK) + 6;
    for (int c = 0; c < 2; c++) {
        if (b->cpu) snprintf(t, sizeof t, "%d %%", (int)b->idle[c]); else snprintf(t, sizeof t, "?");
        x = ui_text(&s, x, y, &UI_S, t, b->cpu ? level(b->idle[c]) : UI_WHITE, UI_BLACK) + 8;
    }
    snprintf(t, sizeof t, b->mb ? "%d MB" : "? MB", (int)b->mb);
    ui_text(&s, x + 4, y, &UI_S, t, UI_WHITE, UI_BLACK);
    ts_left(left, sizeof left, b->at, b->of, b->left_s, 0);
    ts_line_end(&s, y, left, "big", "stop the test");
    pthread_mutex_unlock(&g_mx);
}
static void ask(const ui_surface *s, const struct hr_box *b)
{
    char t[32]; int plays = b->play[0] > 0 && b->play[1] > 0;
    if (b->minutes > 1) snprintf(t, sizeof t, "about %d minutes", (int)b->minutes); else snprintf(t, sizeof t, "about 20 seconds");
    tl_right(s, t);
    tl_head(s, "How much is still free?", UI_WHITE);
    if (b->head[0]) { tl_row(s, 0, 5, TG_LOOK, b->line, UI_AMBER); tl_row(s, 1, 5, 0, b->head, UI_WHITE); if (b->loud) tl_row(s, 2, 5, 0, "The room hears them if the faders are up.", UI_WHITE); }
    else tl_row(s, 0, 5, plays ? TG_OK : TG_LOOK, plays ? "Two songs play. Good." : "Two songs have to play.", plays ? UI_WHITE : UI_AMBER);
    tl_row(s, 3, 5, 0, b->minutes > 1 ? "The screen will change." : "The screen does not change.", UI_WHITE);
    tl_keys(s, "start", "not now");
}
static void numbers(const ui_surface *s, const struct hr_box *b, int run)
{
    char t[24];
    for (int c = 0; c < 2; c++) room(s, c, c ? "Processor 2" : "Processor 1", b->cpu, b->idle[c], run ? "free now" : b->tight[c]);
    snprintf(t, sizeof t, b->mb ? "%d MB free" : "?", (int)b->mb);
    ui_text(s, TL_PAD, TL_BODY + 48, &UI_R, "Memory", UI_GREY, UI_BLACK); ui_text(s, TL_PAD + 116, TL_BODY + 48, &UI_R, t, UI_WHITE, UI_BLACK);
}
static void draw(void)
{
    const ui_surface s = { g_px, TL_W, TL_H };
    char t[64];
    pthread_mutex_lock(&g_mx);
    const struct hr_box *b = &g_show;
    int run = b->state == HR_RUN;
    tl_frame(&s, run || b->state == HR_ASK ? "HEADROOM TEST" : "HEADROOM TEST: RESULT");
    if (run) tl_time(&s, b->at, b->of, b->left_s, 0);
    if (b->state == HR_ASK) ask(&s, b);
    else if (run && b->head[0]) {                /* it waits */
        tl_head(&s, b->head, UI_AMBER);
        tl_row(&s, 0, 3, 0, b->line, UI_WHITE);
        tl_row(&s, 1, 3, 0, b->loud ? "The room hears it if the fader is up." : "", UI_GREY);
        tl_keys(&s, b->push, "stop the test");
    } else if (run) {
        tl_head(&s, b->what, UI_WHITE); numbers(&s, b, 1);
        tl_bar(&s, tl_foot(&s) - 16, b->done_s, b->all_s);
        tl_keys(&s, "small", "stop the test");
    } else {
        if (b->stopped) snprintf(t, sizeof t, b->stopped > 1 ? "Stopped: no two songs played" : "Stopped");
        else if (b->drops) snprintf(t, sizeof t, "The sound dropped out %d time%s", (int)b->drops, b->drops == 1 ? "" : "s");
        else snprintf(t, sizeof t, "Done. This much was free");
        tl_head(&s, t, b->stopped ? UI_WHITE : b->drops ? UI_RED : UI_GREEN);
        if (b->stopped) tl_row(&s, 0, 3, 0, "What was measured so far is in the log.", UI_GREY); else numbers(&s, b, 0);
        ui_text_fit(&s, TL_PAD, tl_foot(&s) - 46, TL_IN, &UI_R, b->deck3, UI_WHITE, UI_BLACK);
        tl_saved(&s, b->saved[0] ? b->saved : "The numbers are in the log");
        tl_keys(&s, "close", "close");
    }
    pthread_mutex_unlock(&g_mx);
}
static const rrp_view BOX = { TL_W, TL_H, TL_X, TL_Y, 255, g_px, draw, "headroom box", 1 };
static const rrp_view LINE = { TS_LINE_W, TS_LINE_H, TL_X, 0, 255, g_line, draw_line, "headroom line", 1 };

int hr_box(const struct hr_box *b)
{
    static int up;
    int changed, led = xrr_fullcheck_headroom ? xrr_fullcheck_headroom(b) : 0;
    if (led) return led > 0;                           /* Full check started it, and shows it */
    if (!b) { if (up) xrr_box(NULL, 0); up = 0; return 0; }
    pthread_mutex_lock(&g_mx);
    changed = !up || memcmp(&g_show, b, sizeof *b) != 0;
    g_show = *b;
    pthread_mutex_unlock(&g_mx);
    return up = xrr_box(b->small ? &LINE : &BOX, changed);
}
#else
int hr_box(const struct hr_box *b) { (void)b; return 0; }
#endif
