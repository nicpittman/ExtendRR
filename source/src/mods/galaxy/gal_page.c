/* gal_page.c -- ExtendRR: the song map as rows (gal_board.h), the screen. No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   0 .. 30     four fields under the four buttons above the screen: how the songs are arranged
 *   30 .. 50    what is shown, and what PUSH and BACK make of it
 *   52 .. 336   the rows; below them the tempo from left to right
 *   354 .. 374  what the colours mean, or the first time the three things to know
 *   from 374    the chosen song, the decks and the keys as on the other looks (gal_draw.c)
 */
#include <stdio.h>
#include <string.h>
#include "../../platform/bpm.h"
#include "gal_ink.h"
#include "../browse/brw_look.h"

const char *const gal_tab_key[GAL_TABS] = { "BROWSE", "TAG LIST", "INFO", "MENU" };
const char *const gal_tab_name[GAL_TABS] = { "FOLDERS", "KEY", "PLAYLISTS", "GENRE" };
const int gal_tab_by[GAL_TABS] = { GAL_FOLDERS, GAL_HARMONIC, GAL_SETS, GAL_GENRE };
static const char *const AGAIN[GAL_TABS] = { "close", "tag list", "song info", "list menu" };       /* what the button of the field that is lit does */

#define TOP    (GV_Y + 22)                       /* the first row */
#define FOOT   (TOP + GB_H)
#define MIXES  UI_WHITE
#define OTHERS UI_RGB(132, 140, 154)
#define LANE   UI_RGB(24, 31, 45)                /* the row of the chosen song */

static void tabs(const ui_surface *s, const gal_view *v)
{
    const int w = GV_W / GAL_TABS;
    ui_fill(s, 0, 0, GV_W, GV_Y, UI_BAR);
    for (int k = 0; k < GAL_TABS; k++) {
        const int on = gal_tab_by[k] == v->tab, x = k * w, kw = ui_text_w(&UI_S, gal_tab_key[k]) + 12, all = kw + 10 + ui_text_w(&UI_M, gal_tab_name[k]); const uint16_t bg = on ? UI_SELECT : UI_BAR; int at = x + (w - all) / 2;
        if (on) ui_block(s, x + 3, 3, w - 6, GV_Y - 5, UI_SELECT, UI_BAR);
        if (k) ui_fill(s, x, 6, 1, GV_Y - 12, UI_CYAN);
        ui_ring(s, at, 6, kw, 19, on ? UI_BLACK : UI_GREY, bg); ui_text(s, at + 6, 11, &UI_S, gal_tab_key[k], on ? UI_BLACK : UI_GREY, bg);
        ui_text(s, at + kw + 10, 7, &UI_M, gal_tab_name[k], on ? UI_BLACK : UI_WHITE, bg);
    }
}
static int says(const ui_surface *s, int r, const char *key, const char *what)       /* "PUSH: only Techno", ending at r. Where it begins */
{
    char t[72]; snprintf(t, sizeof t, "%s: ", key); const int k = ui_text_w(&UI_R, t); int w = ui_text_w(&UI_R, what); if (w > 170) w = 170;
    ui_text(s, r - w - k, GV_Y + 4, &UI_R, t, UI_GREY, INK); ui_text_fit(s, r - w, GV_Y + 4, w, &UI_R, what, UI_WHITE, INK);
    return r - w - k - 22;
}
static void line(const ui_surface *s, const gal_view *v)
{
    char t[160]; int r = GV_W - UI_PAD;
    ui_fill(s, 0, GV_Y, GV_W, TOP - GV_Y, INK);
    if (v->msg && v->msg[0]) {
        static const uint16_t C[] = { [M_HINT] = UI_GREY, [M_DONE] = UI_GREEN, [M_WAIT] = UI_AMBER, [M_FAIL] = UI_RED };
        ui_fill(s, 0, GV_Y, GV_W, 21, C[v->msgkind]); ui_text_fit(s, UI_PAD, GV_Y + 5, GV_W - 2 * UI_PAD, &UI_B, v->msg, UI_BLACK, C[v->msgkind]);
        return;
    }
    if (v->back) r = says(s, r, "BACK", v->back);
    if (v->push) r = says(s, r, "PUSH", v->push);
    gal_path(v->part, v->parts, v->wait ? v->how && v->how[0] ? 0 : -1 : (int)v->g->n, &UI_R, r - UI_PAD, t, sizeof t);
    ui_text(s, UI_PAD, GV_Y + 4, &UI_R, t, UI_WHITE, INK);
}
static uint16_t ink_of(const gal_view *v, uint32_t i)        /* of a name */
{
    const gal_song *q = &v->g->song[i];
    if (v->colour != GAL_FIT) return gi_565(gi_mix(gal_dot(v, i), 0xffffff, 60));
    return !v->g->has || (q->mixes && q->cost < GAL_USED) || (int)i == v->g->me ? MIXES : OTHERS;
}
static void name(const ui_surface *s, const gal_view *v, const gb_name *n, int y, int on, uint16_t ground)
{
    const int h = v->bd->row_h; int x = GB_X + n->x, w = n->w; const uint16_t bg = on ? UI_SELECT : ground;
    if (on) ui_block(s, x - 5, y, w + 10, h, UI_SELECT, ground);
    if ((int)n->i == v->g->me) { ui_deck(s, x, y + (h - 15) / 2, 15, v->deck < 0 ? 0 : v->deck); x += GB_BADGE; w -= GB_BADGE; }
    else if (n->next) { const char t[2] = { (char)('0' + n->next), 0 }; ui_fill(s, x, y + (h - 15) / 2, 14, 15, UI_GREEN); ui_text(s, x + (14 - ui_text_w(&UI_B, t)) / 2, y + (h - 15) / 2 + 2, &UI_B, t, UI_BLACK, UI_GREEN); x += GB_BADGE; w -= GB_BADGE; }
    if (!on && v->bd->here >= n->x - 3 && v->bd->here < n->x + n->w + 3) ui_fill(s, x - 2, y + 1, w + 4, h - 2, bg);       /* not on the line */
    ui_text_fit(s, x, y + (h - 13) / 2, w, &UI_R, n->t, on ? UI_BLACK : ink_of(v, n->i), bg);
    if (!v->bd->steps || v->bd->cols > 2) return;
    const int from = GB_X + n->x + n->w + 14, to = GB_X + n->x + GB_W / v->bd->cols - 14;    /* there is room beside it: who made it */
    if (to - from > 70) ui_text_fit(s, from, y + (h - 11) / 2, to - from, &UI_S, gal_text(v->g, v->g->song[n->i].artist), OTHERS, ground);
}
static void rows(const ui_surface *s, const gal_view *v)
{
    const gal *g = v->g; const gal_board *b = v->bd; const int lane = v->sel < 0 ? -1 : g->song[v->sel].y; char t[16];
    ui_fill(s, 0, TOP, GV_W, GAL_FOOT - TOP, INK);
    for (int k = 0; k < b->lanes; k++) {
        const gb_lane *l = &b->lane[k]; const int y = TOP + gb_y(b, l->row), h = l->rows * b->row_h, on = k == lane, here = b->steps && k == b->here_lane; const uint16_t bg = on ? LANE : INK; int r = GB_X - 14;
        if (on) ui_fill(s, 0, y, GV_W, h, LANE);
        snprintf(t, sizeof t, "%u", (unsigned)l->n);
        if (b->steps && b->all) { } else if (l->rows > 1) ui_text(s, UI_PAD, y + b->row_h + (b->row_h - 11) / 2, &UI_S, t, UI_GREY, bg); else if (UI_PAD + ui_text_w(&UI_B, l->name) + 8 + ui_text_w(&UI_S, t) <= r) r = ui_text_right(s, r, y + (b->row_h - 11) / 2, &UI_S, t, on ? UI_GREY : UI_DIM, bg) - 8;
        else r = GB_X - 6;                       /* the name is what counts */
        if (here && v->deck >= 0) { ui_deck(s, r - UI_DECK_W, y + (b->row_h - 15) / 2, 15, v->deck); r -= UI_DECK_W + 6; }
        ui_text_fit(s, UI_PAD, y + (b->row_h - 12) / 2, r - UI_PAD, &UI_B, l->name, on ? UI_WHITE : UI_GREY, bg);
        ui_fill(s, 0, y + h, GV_W, GB_STRIP, INK); ui_fill(s, 0, y + h + GB_STRIP - 1, GV_W, 1, UI_LINE);
        for (int x = 0; !b->steps && x < GB_W; x++) if (b->bar[k][x] > 8) ui_fill(s, GB_X + x, y + h, 1, GB_STRIP, gi_565(gi_mix(0x2c3038, 0x8fa4c8, b->bar[k][x])));
    }
    const int end = TOP + gb_y(b, b->rows - 1) + b->row_h + GB_STRIP;
    if (b->here >= 0) ui_fill(s, GB_X + b->here, TOP, 1, end - TOP, UI_CYAN);      /* the tempo of what plays, through all of them */
    gb_name n = { .row = 255 };
    if (v->sel >= 0) {
        const int at = gb_name_of(b, v->sel);
        if (at >= 0) n = b->name[at];
        else {                                   /* one of those that have no room for a name: over the others */
            n.i = (uint32_t)v->sel; n.row = b->lane[lane].row; gal_title(gal_text(g, g->song[v->sel].title), n.t, sizeof n.t);
            const int w = ui_text_w(&UI_R, n.t), x = g->song[v->sel].x; n.w = (int16_t)(w > 260 ? 260 : w); n.x = (int16_t)(x > GB_W - n.w ? GB_W - n.w : x);
        }
    }
    for (int k = 0; k < b->names; k++) if ((int)b->name[k].i != v->sel && !gb_over(b, &n, &b->name[k])) name(s, v, &b->name[k], TOP + gb_y(b, b->name[k].row), 0, b->name[k].lane == lane ? LANE : INK);
    if (v->sel >= 0) name(s, v, &n, TOP + gb_y(b, n.row), 1, LANE);
    if (b->steps) return;
    ui_text(s, UI_PAD, end + 4, &UI_S, "Tempo in BPM", UI_GREY, INK);
    int free_from = 0;
    if (b->here >= 0) {                          /* its own tempo first, the others beside it */
        snprintf(t, sizeof t, BPM1_F, BPM1(g->ask.bpm));
        const int w = UI_DECK_W + 6 + ui_text_w(&UI_S, t); int x = GB_X + b->here - w / 2; if (x + w > GV_W - 4) x = GV_W - 4 - w;
        if (v->deck >= 0) ui_deck(s, x, end + 2, 14, v->deck);
        ui_text(s, x + UI_DECK_W + 6, end + 4, &UI_S, t, UI_WHITE, INK); free_from = x;
    }
    for (int k = 0; k < b->ticks; k++) {
        const int x = GB_X + b->tick[k].x; if (b->here >= 0 && x > free_from - 34 && x < free_from + 72) continue;
        snprintf(t, sizeof t, "%u", b->tick[k].bpm); ui_fill(s, x, end, 1, 4, UI_GREY); ui_text(s, x + 4, end + 4, &UI_S, t, UI_GREY, INK);
    }
}
static int word(const ui_surface *s, int x, int y, const char *t, uint16_t c, uint16_t bg) { ui_text(s, x, y, &UI_S, t, c, bg); return x + ui_text_w(&UI_S, t) + 20; }
static void legend(const ui_surface *s, const gal_view *v)
{
    const int y = GAL_FOOT - 20, ty = y + 5; int x = UI_PAD;
    if (v->first) {                              /* the two things, once */
        ui_fill(s, 0, y - 2, GV_W, 22, UI_BAR);
        const char *const SAY[] = { "Buttons above: arrange", "PUSH: closer   BACK: wider" };          /* what TURN does stands in the last line */
        ui_text(s, x, y + 3, &UI_R, SAY[0], UI_WHITE, UI_BAR); ui_text_right(s, GV_W - UI_PAD, y + 3, &UI_R, SAY[1], UI_WHITE, UI_BAR);
        return;
    }
    if (v->read < v->of && (v->g->by == GAL_SOUND || v->colour == GAL_ENERGY)) { char t[48]; snprintf(t, sizeof t, "Reading waveforms: %u of %u", (unsigned)v->read, (unsigned)v->of); word(s, x, ty, t, UI_GREY, INK); }
    if (v->colour != GAL_FIT) { gal_legend(s, v, GV_W - UI_PAD, ty, INK); return; }
    if (v->read < v->of && v->g->by == GAL_SOUND) return;
    if (!v->g->has) { word(s, x, ty, "Load a song: its best next songs get a number", UI_GREY, INK); return; }
    if (v->deck >= 0) { ui_deck(s, x, y + 3, 15, v->deck); x = word(s, x + GB_BADGE, ty, v->g->me >= 0 ? "plays" : "its tempo", UI_WHITE, INK); }
    ui_fill(s, x, y + 3, 14, 15, UI_GREEN); ui_text(s, x + (14 - ui_text_w(&UI_B, "1")) / 2, y + 5, &UI_B, "1", UI_BLACK, UI_GREEN);
    x = word(s, x + GB_BADGE, ty, "best next song", UI_WHITE, INK); x = word(s, x, ty, "White: fits, key and tempo", UI_WHITE, INK); word(s, x, ty, "Grey: does not", OTHERS, INK);
    if (!v->bd->steps) ui_text_right(s, GV_W - UI_PAD, ty, &UI_S, v->g->by == GAL_HARMONIC || v->bd->lanes < 2 ? "Left: slower   Right: faster" : "Slowest: top left", UI_GREY, INK);
}
void gal_page(const ui_surface *s, const gal_view *v)
{
    if (!v->wait) { rows(s, v); legend(s, v); }
    line(s, v); tabs(s, v);
}
int gal_page_y(const gal_view *v)                /* where the chosen song is */
{
    const int at = gb_name_of(v->bd, v->sel);
    return TOP + gb_y(v->bd, at < 0 ? v->bd->lane[v->g->song[v->sel].y].row : v->bd->name[at].row);
}
const char *gal_page_again(int tab, const char **key)
{
    for (int k = 0; k < GAL_TABS; k++) if (gal_tab_by[k] == tab) { *key = gal_tab_key[k]; return AGAIN[k]; }
    return NULL;
}
