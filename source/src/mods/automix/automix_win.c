/* automix_win.c -- ExtendRR: AUTOMIX's window on the PLAY screen: what comes next and why, when, and how to stop it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With the menu's own fonts and colours. The headline says what moves now; on the left the song, why, and what comes next; on the
 * right both decks as they are heard: HI, MID, LOW and VOL, deck 1 beside deck 2, so that a bass that goes over from one to the
 * other is seen going over. Below it what the knob chooses: the choices are one long row that moves along, and the settings are in it. Where it lies: automix_place.h. While nothing is near, or put away by hand, it is only the one line (radio/radio_card.h). It is a note (menu.h: xrr_note): the menu, a list,
 * a readout and any box of another mod go first, and turning the knob stays the zoom.
 */
#include <pthread.h>
#include <string.h>
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ask/view.h"
#include "../../ui/say.h"
#include "../radio/radio_card.h"
#include "../../ask/rows.h"
#include "automix_int.h"
#include "automix_place.h"
#include "../../core/xrr.h"
#include "../cdjview/cdjview_quick.h"

#pragma weak xrr_screen_playhead_info
#pragma weak xrr_cdjview_dj
XRR_MAY_LACK(cdjv_classic);  /* ../cdjview/cdjview_quick.h */

#define W AMP_W
#define H AMP_H
#define X (g_wide - UI_PAD)                      /* where the right side ends */
#define PIC 142                                  /* the two decks at its right end: four pairs of bars, 8 between them */
#define PAIR 30
#define CALM UI_RGB(84, 90, 102)                 /* the new song's part that is still to come */
#define REST UI_RGB(140, 148, 160)               /* a level while it stands */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct am_win g_w;                        /* g_mx */
static uint16_t g_px[W * H];                     /* the menu's thread */
static int g_wide = W;                           /* the menu's thread: as wide as the place it is drawn for */
static int g_wide_next = W;                      /* g_mx */

static void bar(const ui_surface *s, const struct am_win *w, uint16_t c)
{
    int x = UI_PAD, y = 80, n = (w->decks ? X - PIC - UI_GAP : X) - UI_PAD, m = n * (w->filled < 0 ? 0 : w->filled > 1000 ? 1000 : w->filled) / 1000;
    ui_fill(s, x, y, n, 8, UI_LINE);
    if (w->bar == 2) {                           /* the new song's part grows from the left */
        ui_fill(s, x, y, m, 8, UI_WHITE); ui_fill(s, x + m + 1, y, n - m - 1, 8, CALM);
    } else ui_fill(s, x, y, m, 8, c);
    for (int i = 0; i < 3; i++) if (w->tick[i] > 0 && w->tick[i] < 1000) ui_fill(s, x + n * w->tick[i] / 1000 - 1, y - 3, 3, 14, UI_WHITE);
}
static void arrow(const ui_surface *s, int x, int y, int up) { for (int i = 0; i < 6; i++) ui_fill(s, x + 6 - i, up ? y + i : y + 5 - i, 2 * i + 2, 1, UI_WHITE); }        /* 12 x 6 in 14 */
static void decks(const ui_surface *s, const struct am_win *w)       /* a bar is filled as far as it is heard; white with an arrow: Automix moves it now; YOU: the hand has it. A line only where the knob stands somewhere else */
{
    static const char *const NAME[] = { "HI", "MID", "LOW", "VOL" };
    for (int i = 0; i < 4; i++) {
        int x = X - PIC + i * (PAIR + 8), y = 37, h = 28, any = (w->pic[0].mine | w->pic[1].mine) >> i & 1;
        for (int d = 0; d < 2; d++) {
            const struct am_pic *p = &w->pic[d]; int bx = x + d * 16, now = h * p->now[i] / 255, knob = h * p->knob[i] / 255, up = p->up >> i & 1, down = p->down >> i & 1, you = p->mine >> i & 1;
            char t[2] = { (char)('1' + d), 0 };
            ui_fill(s, bx, y, 14, h, UI_LINE); ui_fill(s, bx, y + h - now, 14, now, up || down ? UI_WHITE : REST);
            if (knob - now > 2) ui_fill(s, bx, y + h - knob, 14, 2, UI_GREY);
            if (!any && (up || down)) arrow(s, bx, 27, up);
            ui_text(s, bx + (14 - ui_text_w(&UI_S, t)) / 2, 67, &UI_S, t, up || down || you ? UI_WHITE : UI_GREY, UI_BLACK);
        }
        if (any) ui_text(s, x + (PAIR - ui_text_w(&UI_S, "YOU")) / 2, 24, &UI_S, "YOU", UI_WHITE, UI_BLACK);
        ui_text(s, x + (PAIR - ui_text_w(&UI_S, NAME[i])) / 2, 80, &UI_S, NAME[i], (w->pic[0].up | w->pic[0].down | w->pic[1].up | w->pic[1].down) >> i & 1 ? UI_WHITE : UI_GREY, UI_BLACK);
    }
}
static int split(const ui_font *f, const char *t, int room)          /* letters of the first line; 0: all of it fits, or it can not be split */
{
    char a[64]; int cut = 0;
    if (ui_text_w(f, t) <= room) return 0;
    for (int i = 0; t[i] && i < (int)sizeof a - 1; i++) { a[i] = 0; if (t[i] == ' ' && ui_text_w(f, a) <= room) cut = i; a[i] = t[i]; }
    return cut;
}
#define CHIP(t) (ui_text_w(&UI_S, t) + 12)
static int rows(const ui_surface *s, const struct am_win *w)         /* what the knob chooses. Where it ends. More than there is room for: it moves along, and an arrow says that there is more */
{
    int x = UI_PAD, from = 0, used = 0;
    for (int i = 0; i < w->rows; i++) used += CHIP(w->chip[i]) + 5;
    int over = used - 5 > X - UI_PAD, more = 0;
    if (over) for (int to = w->row < 0 ? 0 : w->row, all; from < to; from++) {      /* as far to the left as the chosen one allows, with the one after it if there is one */
        all = from ? 14 : 0; for (int i = from; i <= to + 1 && i < w->rows; i++) all += CHIP(w->chip[i]) + 5;
        if (all + 9 <= X - UI_PAD) break;
    }
    if (from) { for (int i = 0; i < 5; i++) ui_fill(s, x + 5 - i, 98 + i, 1, 9 - 2 * i, UI_GREY); x += 14; }
    for (int i = from; i < w->rows; i++) {
        const char *t = w->chip[i]; int n = CHIP(t), on = i == w->row;
        if (x + n > X - (i + 1 < w->rows ? 9 : 0)) { more = 1; break; }
        if (on) ui_block(s, x, 94, n, 17, UI_CYAN, UI_BLACK); else ui_ring(s, x, 94, n, 17, UI_GREY, UI_BLACK);
        ui_text(s, x + 6, 98, &UI_S, t, on ? UI_BLACK : UI_WHITE, on ? UI_CYAN : UI_BLACK); x += n + 5;
    }
    if (more) { for (int i = 0; i < 5; i++) ui_fill(s, X - 6 + i, 98 + i, 1, 9 - 2 * i, UI_GREY); }
    return over ? X : x;
}
static void draw(void)
{
    static const uint16_t COLOUR[] = { [AMW_CYAN] = UI_CYAN, [AMW_GREEN] = UI_GREEN, [AMW_AMBER] = UI_AMBER, [AMW_WHITE] = UI_WHITE };
    struct am_win w; int x = UI_PAD, end;
    pthread_mutex_lock(&g_mx); w = g_w; g_wide = g_wide_next; pthread_mutex_unlock(&g_mx);
    const ui_surface s = { g_px, g_wide, H };
    if (g_wide < W) w.decks = 0;
    const uint16_t c = COLOUR[w.colour]; end = w.decks ? X - PIC - UI_GAP : X;
    ui_block(&s, 0, 0, g_wide, H, c, UI_BLACK); ui_block(&s, UI_FRAME, UI_FRAME, g_wide - 2 * UI_FRAME, H - 2 * UI_FRAME, UI_BLACK, c);
    int big = w.colour == AMW_AMBER && ui_text_w(&UI_M, w.head) <= X - x;        /* it asks for a hand: larger */
    ui_text_fit(&s, x, big ? 6 : 8, X - x, big ? &UI_M : &UI_B, w.head, c, UI_BLACK);
    if (w.decks) decks(&s, &w);
    if (w.side[0]) ui_text_fit(&s, x, 46, end - x, &UI_S, w.side, UI_GREY, UI_BLACK);
    if (w.does[0]) ui_text_fit(&s, x, 63, end - x, &UI_S, w.does, UI_WHITE, UI_BLACK);
    if (w.from) {
        ui_deck(&s, x, 25, UI_B.cap + 6, w.from - 1); x += UI_DECK_W + 6;
        x = ui_text(&s, x, 28, &UI_S, "to", UI_GREY, UI_BLACK) + 6;
        ui_deck(&s, x, 25, UI_B.cap + 6, 2 - w.from); x += UI_DECK_W + UI_GAP;
    }
    if (w.word[0]) x = ui_text(&s, x, 27, &UI_R, w.word, UI_GREY, UI_BLACK) + UI_GAP;
    const ui_font *f = w.word[0] || (ui_text_w(&UI_R, w.main) > end - x && ui_text_w(&UI_B, w.main) <= end - x) ? &UI_B : &UI_R; uint16_t ink = w.green ? UI_GREEN : UI_WHITE;       /* no single word goes over to the next line */
    int cut = w.word[0] || w.side[0] ? 0 : split(f, w.main, end - x);        /* a sentence may take the next line too */
    if (cut) { ui_text_fit(&s, UI_PAD, 45, end - UI_PAD, f, w.main + cut + 1, ink, UI_BLACK); w.main[cut] = 0; }
    ui_text_fit(&s, x, 27, end - x, f, w.main, ink, UI_BLACK);
    if (w.bar) bar(&s, &w, c);
    x = w.rows ? rows(&s, &w) : UI_PAD;
    if (w.hold && x > X - 110) ui_fill(&s, UI_PAD, 93, X - UI_PAD, 19, UI_BLACK);      /* it says what the finger is doing: the choice has to wait */
    if (w.rows && !w.hold && x + UI_GAP + ui_text_w(&UI_S, w.out) > X) {      /* no room beside the choice: beside the headline, if there is some */
        int from = UI_PAD + ui_text_w(big ? &UI_M : &UI_B, w.head) + 2 * UI_GAP; const char *t = from + ui_text_w(&UI_S, w.out) <= X ? w.out : w.sign;      /* whole, or at least RADIO */
        if (from + ui_text_w(&UI_S, t) <= X) ui_text_right(&s, X, 10, &UI_S, t, UI_GREY, UI_BLACK);
        w.out[0] = 0;
    }
    end = (w.hold ? radio_card_hold(&s, X, 95, 16, w.hold) : ui_text_right(&s, X, 98, &UI_S, w.out, UI_GREY, UI_BLACK)) - UI_GAP;
    if (!w.rows) ui_text_fit(&s, x, 98, end - x, &UI_S, w.foot, UI_GREY, UI_BLACK);
}
static rrp_view g_spot[AMP_N];                     /* automix's thread fills one before it is shown the first time; it never changes then */
static const rrp_view *lies(int at)
{
    const rrp_rect *r = &AM_PLACE[at];
    if (!g_spot[at].w) g_spot[at] = (rrp_view){ .w = r->w, .h = r->h, .x = r->x, .y = r->y, .alpha = 255, .px = g_px, .render = draw, .name = "automix", .quiet = 1 };
    return &g_spot[at];
}

static const rrp_view *place(void)               /* NULL: nowhere, something else is up */
{
    int mode = 0;
    if (xrr_page_open()) return NULL;
    if (xrr_cdjview_shows_any()) {
        if (xrr_cdjview_info(&mode) < 0) return NULL;
        char v[8]; int meter = !xrr_cfg("cdjview_meter", v, sizeof v) || strcmp(v, "off");
        return lies(am_place(mode, mode == 3 && xrr_cdjview_dj && xrr_cdjview_dj(), 1, cdjv_classic && cdjv_classic(), meter));
    }
    int left = 0; if (!xrr_screen_playhead_info || xrr_screen_playhead_info(&left)) left = 0;        /* the player's own playhead stands in the middle */
    return rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1) ? lies(am_place(0, 0, left, 0, 0)) : NULL;
}
int am_covers(void) { const rrp_view *v = cdjv_classic && cdjv_classic() ? place() : NULL; return v && v == &g_spot[AMP_CLASSIC_OVER]; }
static int as_line(const struct am_win *w)
{
    radio_card c;
    memset(&c, 0, sizeof c);
    c.hold = w->hold; c.turn = w->turn; memcpy(c.key, w->key, sizeof c.key);
    c.on = w->colour == AMW_AMBER ? 2 : w->colour != AMW_WHITE;
    memcpy(c.sign, w->sign, sizeof c.sign); memcpy(c.now, w->now, sizeof c.now); memcpy(c.right, w->right, sizeof c.right);
    if (w->brief[0]) memcpy(c.main, w->brief, sizeof w->brief);
    else { memcpy(c.word, w->word, sizeof c.word); memcpy(c.main, w->main, sizeof c.main); memcpy(c.more, w->side, sizeof w->side); }
    return radio_card_show(&c);
}
int am_window(const struct am_win *w, int small)
{
    static const rrp_view *at;                   /* where it is */
    const rrp_view *to = w && !small ? place() : NULL;
    if (!small || !w) radio_card_show(NULL);
    if (!to) { if (at && xrr_note_mine(at)) xrr_note(NULL, 0); at = NULL; return small && w ? as_line(w) : 0; }
    pthread_mutex_lock(&g_mx);
    int changed = at != to || memcmp(&g_w, w, sizeof *w) != 0;
    g_w = *w; g_wide_next = to->w;
    pthread_mutex_unlock(&g_mx);
    at = to;
    return xrr_note(to, changed);
}
