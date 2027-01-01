/* cdjview_info.c -- ExtendRR: INFO over CDJ View and VJ View: both loaded songs in full, in a box over the picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A tap of INFO opens it, the next one closes it: both songs one above the other, or with SINGLE the one that is on the screen; the text, and
 * right of it the cover. All there is to say about any song is in the song list's INFO. In VJ View INFO opens the settings of that view instead
 * (cdjview_quick.c).
 *
 * It lies over the deck that does not play, or, while both do, over the one with more of its song left; the title, the time and the tempo of
 * that one stay in sight. With STACKED that is its row, with DOUBLE and VERTICAL its column. SINGLE has only one deck: while that plays the
 * box is on the lower half of its waveform, which shows the same as the upper one. With nothing playing it is at the top. Where it is is
 * decided as it opens, and stays. With deck 3 on, or 3 and 4, it is at the top in every layout and has a row for each of them.
 *
 * The next tap takes it away, and so does all that takes the view away (a warning, a list,
 * SHIFT + BACK) and the first PLAY, CUE, LOAD or touch of a jog wheel. The view goes on behind it, and the player never sees that INFO: its own info screen is under the view.
 * What there is to say and how it is drawn is the song list's (songinfo.h), in the menu's look. The box is the menu's
 * (menu.h: xrr_box), so the MODS menu and the readouts go first. In a build without either, INFO stays the player's.
 *
 * Threads: the key thread only turns g_on. The view's thread asks for the box, the menu's asks the library and draws,
 * about once a second.
 */
#include "cdjview.h"
#include "cdjview_draw.h"
#include "cdjview_info.h"
#include "cdjview_quick.h"

/* What INFO does here besides the songs: 1 = that was it */
static int other(void)
{
    int mode = 0;
    if (!xrr_cdjview_shows_any()) return 0;
    xrr_cdjview_info(&mode);
    return mode == 3 && !xrr_cdjview_dj() && cdjv_quick_built && (cdjv_quick_tap() || 1);      /* VJ View; with the decks under the picture it is the songs, as in CDJ View */
}
#include "../../platform/decks.h"
int xrr_cdjview_aside(int plays[2])
{
    long left[2];
    for (int d = 0; d < 2; d++) {
        struct rrp_transport t; uint32_t seen; int no = rrp_deck_transport(d, &t, &seen);
        plays[d] = !no && t.playing; left[d] = no ? 0 : (long)t.total_ms - (long)t.elapsed_ms;
    }
    return !plays[0] && !plays[1] ? -1 : plays[0] != plays[1] ? plays[0] : left[1] >= left[0];
}
#if __has_include("../browse/songinfo.h")
#include <string.h>
#include "../../core/xrr.h"
#include "../../ask/menu.h"
#include "../browse/songinfo.h"
#include "../../ask/dc_line.h"

#define IW 792                             /* under 800: a wider one would take the plane from the view (display.c). Every width here can be divided by 8, as the display wants it */
#define IROW 93                            /* two of them and a line are deck 1's waveforms in STACKED, 44 .. 231 */
#define TOP 44
#define LOW_Y 237                          /* STACKED: deck 2's, down to its title */
#define LOW_H 175
#define COL_W 392                          /* DOUBLE: a deck's waveform, between its phase meter and its time */
#define COL_Y 72
#define COL_H 229
#define UP_W 384                           /* VERTICAL: a deck's waveform. The meter is between the two */
#define UP_X 2                             /* that far from the sides */
#define UP_H 343
#define HALF_Y 207                         /* SINGLE: the lower half of its waveform */
#define AGAIN_MS 1000
#define SAYS 84                            /* "INFO: close" */

XRR_MAY_LACK(xrr_browser_deck_info);

static volatile int g_on;                  /* wanted */
static volatile int g_ours;                /* the box that is up is this one */
static volatile int g_deck;                /* SINGLE: whose song */
static const rrp_view *volatile g_box;     /* the one that is up: the view's look decides */
#define ROWS_H(n) ((n) * (IROW + 1) - 1)     /* n decks one above the other, a line between two */
#define THREE_H 290                         /* down to deck 3's waveform: the line of words over that would be cut in two */
static uint16_t g_px[IW * ROWS_H(DECKS_MOST)];

static song_info g_song[DECKS_MOST];       /* the menu's thread only, as all below */
static int original(void) { char v[24]; return xrr_cfg("menu_style", v, sizeof v) && !strcmp(v, "original"); }      /* as the menu: Professional when it is not said */
static int none(const ui_surface *s, int d, int x, int y, int w, int h)       /* no song there */
{
    uint32_t st = 0, id; int kind; struct xdeck e;
    if (xrr_browser_deck_info(d, &g_song[d])) return 0;
    ui_fill(s, x, y, w, h, UI_BLACK);
    ui_text(s, x + UI_PAD, y + h / 2 - UI_M.cap / 2, &UI_M, (d > 1 ? xdeck_now(d, &e) && e.loads : rrp_deck_loading(d)) ? "LOADING" : "NO SONG", UI_GREY, UI_BLACK);
    return 1;
}
static void songs(int w, int h, int n, int one)   /* n decks; one: only g_deck's */
{
    const ui_surface s = { g_px, w, h }; int each = one ? h : (h - n + 1) / n, side = 0, there[DECKS_MOST] = { 0 };
    ui_fill(&s, 0, 0, w, h, UI_LINE);
    for (int d = 0; d < n; d++) if (!one || d == g_deck) { there[d] = !none(&s, d, UI_DECK_W, one ? 0 : d * (each + 1), w - UI_DECK_W, each); if (there[d] && g_song[d].art) side = 90; }
    for (int d = 0; d < n; d++) {
        int y = one ? 0 : d * (each + 1), end = one || d == n - 1;
        if (one && d != g_deck) continue;
        ui_deck(&s, 0, y, each, d);
        if (there[d]) songinfo_deck(&s, UI_DECK_W, y, w - UI_DECK_W, each, &g_song[d], original(), side, end ? SAYS : 0);
        if (end) ui_text_right(&s, w - UI_PAD - (there[d] && g_song[d].art && w == IW ? 90 : 0), y + each - 18, &UI_S, "INFO: close", UI_GREY, original() && there[d] ? s.px[(y + 1) * w + w - 3] : UI_BLACK);
    }
}
static void draw_rows(void) { songs(IW, ROWS_H(2), 2, 0); }
static void draw_three(void) { songs(IW, THREE_H, 3, 0); }
static void draw_four(void) { songs(IW, ROWS_H(4), 4, 0); }
static void draw_low(void)  { songs(IW, LOW_H, 2, 0); }
static void draw_one(void)  { songs(IW, IROW, 2, 1); }
static void draw_col(void)  { songs(COL_W, COL_H, 2, 0); }
static void draw_up(void)   { songs(UP_W, UP_H, 2, 0); }
#define AT(x, y, w, h, f) { w, h, x, y, 255, g_px, f, "song info", 1 }
#define MID ((800 - IW) / 2)
enum { ROWS, THREE, FOUR, LOWER, ONE, HALF, LEFT, RIGHT, UP_LEFT, UP_RIGHT, PLACES };
static const rrp_view PLACE[PLACES] = { [ROWS] = AT(MID, TOP, IW, ROWS_H(2), draw_rows), [THREE] = AT(MID, TOP, IW, THREE_H, draw_three), [FOUR] = AT(MID, TOP, IW, ROWS_H(4), draw_four), [LOWER] = AT(MID, LOW_Y, IW, LOW_H, draw_low), [ONE] = AT(MID, TOP, IW, IROW, draw_one), [HALF] = AT(MID, HALF_Y, IW, IROW, draw_one),
    [LEFT] = AT(0, COL_Y, COL_W, COL_H, draw_col), [RIGHT] = AT(800 - COL_W, COL_Y, COL_W, COL_H, draw_col), [UP_LEFT] = AT(UP_X, TOP, UP_W, UP_H, draw_up), [UP_RIGHT] = AT(800 - UP_X - UP_W, TOP, UP_W, UP_H, draw_up) };
_Static_assert(!(IW % 8) && !(COL_W % 8) && !(UP_W % 8) && UP_W * UP_H <= IW * ROWS_H(2) && COL_W * COL_H <= IW * ROWS_H(2) && TOP + ROWS_H(DECKS_MOST) <= CDJV_H, "widths for the display unit, and one memory for all");


static int place(int layout, int show, int deck, const int plays[2])
{
    const int n = decks_now();
    if (n > 2) return n > 3 ? FOUR : THREE;
    if (layout == CDJV_SINGLE) return plays[show] ? HALF : ONE;
    if (deck < 0 || layout == CDJV_DJ) return ROWS;            /* VJ View with the decks: they are below */
    return layout == CDJV_STACKED ? deck ? LOWER : ROWS : layout == CDJV_VERTICAL ? deck ? UP_RIGHT : UP_LEFT : deck ? RIGHT : LEFT;
}

int xrr_cdjview_info_tap(void)
{
    if (other()) return 1;
    if (!xrr_browser_deck_info || !xrr_cdjview_shows_any() || (xrr_box_up() && !g_ours)) return 0;      /* or another mod's box is up */
    g_on = !g_on;
    return 1;
}
int  cdjv_info_up(void) { return g_ours; }
void cdjv_info_done(void) { g_on = 0; }
void cdjv_info(int shown, int layout, int show, long now)
{
    static long at; static int deck, plays[2], open;
    if (!shown) g_on = 0;
    if (!g_on) {
        open = 0;
        if (g_ours) { xrr_box(NULL, 0); g_ours = 0; xrr_log("CDJVIEW_INFO off%s", shown ? "" : ": the view went"); }
        return;
    }
    if (g_ours && !xrr_box_is(g_box)) { g_on = g_ours = 0; xrr_log("CDJVIEW_INFO off: another mod's box has the place"); return; }
    if (!open) { open = 1; deck = xrr_cdjview_aside(plays); }              /* it stays there until it is closed */
    const rrp_view *box = &PLACE[place(layout, show == 1, deck, plays)];
    int again = !g_ours || g_box != box || g_deck != show || now - at >= AGAIN_MS;
    if (again) { at = now; g_deck = show == 1; g_box = box; }
    if (!xrr_box(box, again)) { g_on = g_ours = 0; xrr_log("CDJVIEW_INFO no box here"); return; }
    if (!g_ours) { g_ours = 1; xrr_log("CDJVIEW_INFO on"); }
}
#else
int  xrr_cdjview_info_tap(void) { return other(); }
int  cdjv_info_up(void) { return 0; }
void cdjv_info_done(void) { }
void cdjv_info(int shown, int layout, int show, long now) { (void)shown; (void)layout; (void)show; (void)now; }
#endif
