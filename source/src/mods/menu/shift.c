/* shift.c -- ExtendRR: what a held SHIFT shows.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * SHIFT held for 0.6 s with no other key: a sheet with what SHIFT does now, together with each button. Let go, or press
 * something: it is gone, so a quick SHIFT combination never sees it. Only what is switched on stands on it, and nothing
 * the player itself does. shift_help = on (default) / off.
 *
 * SHIFT + turning the browse knob: a little box with the screens, STOCK, CDJ VIEW, VJ VIEW. It starts on the one that is
 * on and stops at the ends; letting go opens the chosen one, and so does PUSH. Any other key: nothing is changed. The turn is taken only
 * from the player's PLAY screen (or a view over it), where the knob alone is the zoom: in its other screens it is the
 * player's, with SHIFT or without. A mod's own box (practice, headroom) keeps the knob too.
 *
 * As a controller for a computer (rekordbox, MIDI) SHIFT belongs to that: then neither of the two is there.
 *
 * The buttons and their words come from buttons.c, the one table of all of them; here stands when each row is right.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "bothshift.h"
#include "buttons.h"
#include "../../ask/menu.h"
#include "../../ask/busy.h"
#include "../browse/browse.h"
#include "../../ask/dc_sign.h"
#include "../../ask/settings.h"
#include "shift.h"
#include "../splash/splash.h"
#include "../tips/tips.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview.h"
#include "../samples/samples.h"
#include "../../ask/rows.h"

/* asked of other modules, if the build has them */
XRR_MAY_LACK(rrp_stock_play_screen);
XRR_MAY_LACK(rrp_stock_message);
XRR_MAY_LACK(xrr_cdjview_shows_any);
XRR_MAY_LACK(xrr_cdjview_why);
XRR_MAY_LACK(xrr_cdjview_quick_open);
XRR_MAY_LACK(xrr_cdjview_quick_tick);
XRR_MAY_LACK(xrr_brw_upnext);
XRR_MAY_LACK(xrr_brw_tags_on);        /* TAG TRACK and TAG LIST are for the tag list, not for UP NEXT */
XRR_MAY_LACK(xrr_brw_shift_says);
XRR_MAY_LACK(xrr_brw_tag);
XRR_MAY_LACK(xrr_lizard_on);
XRR_MAY_LACK(xrr_samples_pads);
XRR_MAY_LACK(ctc_page);               /* samples/catch.h */
XRR_MAY_LACK(xrr_roll_key_on);
XRR_MAY_LACK(xrr_tips_key);
XRR_MAY_LACK(xrr_tips_sheet);
XRR_MAY_LACK(xrr_tips_sheet_draw);

#define HOLD_MS   600
#define STUCK_MS  20000                          /* a SHIFT that was never let go must not leave the sheet there */

/* ---- key thread ---- */
static volatile int  g_side[3];                  /* the two SHIFTs */
static volatile long g_down;                     /* one is held since then, 0 = none */
static volatile int  g_used;                     /* another key went down since: a combination, no sheet */
static volatile int  g_turns, g_take, g_other;   /* for the menu thread: detents, PUSH, any other key */
static volatile int  g_can;                      /* menu thread, once in each hold: there is another screen to go to */
static volatile int  g_computer;                 /* the same: SHIFT is the computer's */
static volatile int  g_show;                     /* menu thread: SHIFT_ what it shows */

int shift_free(void) { return !g_computer; }
int xrr_shift_switching(void) { return g_show == SHIFT_SCREENS || g_turns; }

int shift_watch(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    both_watch(id, ch, op);
    splash_key(id, ch, op, b);
    if (xrr_tips_key) xrr_tips_key(id, op);                     /* a line of the tips goes with the first press */
    if (id == RRP_KEY_SHIFT) {
        rrp_shift_track(g_side, ch, op);
        if (g_side[1] && g_side[2]) g_used = 1;                 /* both: another matter (bothshift.c), no sheet */
        int held = g_side[1] || g_side[2];
        long now = xrr_now_ms();
        if (held && !g_down) { g_used = g_other = 0; g_down = now ? now : 1; }
        if (!held) g_down = 0;
    } else if (g_down && (op == RRP_OP_DOWN || (id == RRP_KEY_KNOB && op == RRP_OP_TURN))) {
        g_used = 1;
        if (id != RRP_KEY_KNOB) g_other = 1;
    }
    return 0;
}

int shift_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b, int menu, int answers)
{
    static volatile int own;
    (void)ch;
    if (id == RRP_KEY_KNOB && op != RRP_OP_TURN) {              /* PUSH in the box with the screens is ours until it is let go */
        int take = op == RRP_OP_DOWN && xrr_shift_switching();
        if (take) g_take = 1;
        return rrp_press(&own, op, take);
    }
    if (!g_down || id != RRP_KEY_KNOB || op != RRP_OP_TURN) return 0;
    if (menu || !answers || !g_can || xrr_knob_taken() || (xrr_cdjview_quick_open && xrr_cdjview_quick_open())) return 0;
    if (!rrp_stock_play_screen || rrp_stock_play_screen() != 1) return 0;
    g_other = 0;
    __atomic_fetch_add(&g_turns, *(const int32_t *)(b + 12) > 0 ? 1 : -1, __ATOMIC_RELAXED);
    return 1;
}

/* ---- menu thread from here on ---- */
static int row_of(const char *key) { for (int i = 0; i < set_count(); i++) if (!strcmp(set_at(i)->key, key)) return i; return -1; }
static int is_on(const char *key) { int i = row_of(key); return i >= 0 && xrr_mods_on() && set_usable(i) > 0 && set_is_on(i); }

/* the screens there are: choices of the row Screen */
#define N_SCREEN 3
static int g_scr[N_SCREEN], g_nscr, g_at, g_seen_view, g_four;          /* g_four: the screen that a fourth deck leaves no power for; 0 = none. It stays in the box, dim, and says why */
XRR_MAY_LACK(xrr_deck4_on);
static void screens(void)
{
    int i = row_of("view");
    g_nscr = g_four = 0;
    if (i < 0 || !xrr_mods_on() || set_usable(i) <= 0 || xrr_arcade_on()) return;
    for (int k = 0; k < set_choices(i) && k < N_SCREEN; k++) {
        const char *no = k && xrr_cdjview_why ? xrr_cdjview_why(k) : NULL;
        if (no && xrr_deck4_on && xrr_deck4_on() && !strcmp(no, "NOT WITH 4 DECKS")) g_four = k; else if (no) continue;
        g_scr[g_nscr++] = k;
    }
}
static int view_now(void) { int i = row_of("view"), k = i < 0 ? 0 : set_now(i); return k < 0 ? 0 : k; }

static const struct { const char *name; int w; } COL[N_COL] = { { "IN THE LIST", 262 }, { "GO TO", 240 }, { "THIS DECK", 258 }, { "KNOBS AND FX", 258 } };
#define ROW   btn_all                            /* buttons.h: the one table of all buttons; those with SHIFT and a column stand here */
#define N_ROW btn_n
static char g_says[2][24];                       /* the list's own words for turn and push */
static int g_rule;                               /* menu.h xrr_screen_keys, when the sheet was made */

XRR_MAY_LACK(xrr_groove_on);  /* groove/groove.h */
XRR_MAY_LACK(xrr_deckc_sign); /* ask/dc_sign.h: 3 = the left side works deck 3 */
static int groove(void) { return xrr_groove_on && xrr_groove_on(); }
static int samples(int d) { return xrr_samples_pads && xrr_samples_pads(d); }
static int call_key(int i) { return strncmp(ROW[i].key, "CUE/LOOP CALL ", 14) ? 0 : ROW[i].key[14]; }      /* '<' or '>', 0 = another key */
static int stands(int i, int list)
{
    int view = view_now(), when = ROW[i].when, liz = !list && xrr_lizard_on && xrr_lizard_on(); char v[16];      /* the lizard: its column has room; over the list there is none of it */
    if (ROW[i].col >= N_COL || (when >= L_TURN && !list)) return 0;
    switch (when) {
    case S_MENU: case S_LIST: case S_TAGS: return g_rule && (list || !btn_other(&ROW[i]));
    case S_INFO:   return !list && g_rule && !liz && !btn_other(&ROW[i]);
    case OTHER:    return !list && btn_other(&ROW[i]) && !(liz && ROW[i].col == C_KNOB);
    case SCREENS:  return !list && g_nscr > 1 && !xrr_knob_taken();      /* a panel that has the knob keeps it with SHIFT too (shift_key) */
    case QUICK:    return !list && view && xrr_cdjview_quick_tick != NULL;
    case BACK_TO:  return !list && !g_rule && !view && g_seen_view && g_nscr > 1;
    case LEAVE:    return !list && view && xrr_mods_on() && !groove() && !samples(0) && !samples(1);      /* those go first, the view with the next press */
    case UPNEXT:   return !list && !g_rule && xrr_brw_upnext && is_on("browse");
    case MENU:     return !g_rule;
    case LIZ:      return liz;
    case SAMP:     return !list && (samples(0) || samples(1));
    case SAMP_OFF: return !list && (samples(0) || samples(1)) && !groove();
    case GROOVE:   return !list && groove();
    case ROLL:     return !list && xrr_roll_key_on && xrr_roll_key_on();  /* here for the same reason */
    case VJ:       return !list && !groove() && !(samples(0) && samples(1)) && view == 2 && xrr_mods_on() && !xrr_cfg_on("vj_decks", 0) && !(xrr_cfg("vj_pads", v, sizeof v) && !strcmp(v, "off"));      /* then SHIFT + pad is the player's: it deletes a hot cue */
    case SETTING:  return !list && is_on(ROW[i].set) && (!call_key(i) || is_on(call_key(i) == '<' ? "fx_page" : "groove"));       /* callkeys.c: what it opens is off, that key is stock */
    case L_TURN:   return g_says[0][0] != 0;
    case L_PUSH:   return g_says[1][0] != 0;
    case L_TAG:    return !g_rule && xrr_brw_tag != NULL;
    case L_DECKC:  return xrr_deckc_sign && xrr_mods_on() && !is_on("groove") && !(xrr_cfg("deckc_decks", v, sizeof v) && v[0] == '2');
    case HAND:     return !list && xrr_deckc_sign && xrr_mods_on() && xrr_cfg("deckc", v, sizeof v) && strcmp(v, "off");      /* VINYL changes the deck only while an extra one runs. The menu has no row "deckc" */
    case HAND3: case EQ3: case CH3: return !list && xrr_deckc_sign && xrr_deckc_sign() == 3 && (ROW[i].when == HAND3 || (ROW[i].when == CH3) == (!xrr_cfg("deckc_fader", v, sizeof v) || !strncmp(v, "fader", 5)));      /* only while they do it, and the ones that do */
    case L_UPNEXT: return !g_rule && xrr_brw_upnext != NULL;
    default:       return 1;
    }
}

/* ---- the sheet ---- */
#define ROW_H   34
#define HEAD    84                               /* down to the first row */
#define MOST    6                                /* rows in a column: 780 x 294 is what the picture has room for */
#define BOTTOM  302                              /* its lower edge: the times begin below it, in the player's screen and in CDJ View */
static uint8_t g_row[BTN_MOST]; static int g_nrow, g_w, g_h;
XRR_MAY_LACK(xrr_automix_on);
static const char *words(int i)
{
    if (ROW[i].set && !strcmp(ROW[i].set, "automix_key") && xrr_automix_on && xrr_automix_on()) return "Window, HOLD: off";
    if ((ROW[i].when == L_TAG || ROW[i].when == UPNEXT || ROW[i].when == L_UPNEXT) && xrr_brw_tags_on && xrr_brw_tags_on()) return ROW[i].when == L_TAG ? "Tag, HOLD: Up Next" : "The tagged songs";
    if (ROW[i].when == SAMP && ctc_page && ctc_page()) return "Empty the pad";
    if (ROW[i].when == LEAVE && (deck_lent(0) || deck_lent(1))) return "Decks 1 and 2";       /* the first press only gives the sides back, the view stays */
    if (ROW[i].when == L_DECKC && xrr_deckc_offers && xrr_deckc_offers() > 3) return "Load on Deck 3, 4";
    return ROW[i].when == L_TURN ? g_says[0] : ROW[i].when == L_PUSH ? g_says[1] : btn_what(&ROW[i]);
}
static int stands_roll(int list) { return !list && xrr_roll_key_on && xrr_roll_key_on(); }
static int cap_w(const char *key) { return ui_text_w(&UI_S, key) + 2 * UI_GAP; }
static int room(int i) { return COL[ROW[i].col].w - 8 - cap_w(ROW[i].key) - UI_GAP - 2; }         /* for its words */
/* With tips on the sheet speaks of the screen one is on first (../tips): the rows of ROW go there one by one */
static int g_tips;
int shift_row(int i, int list, const char **key, const char **what)
{
    if (i < 0 || i >= N_ROW) return -1;
    *key = ROW[i].key; *what = words(i);
    if (call_key(i) == '>' || (call_key(i) && stands_roll(list))) return 0;       /* that sheet is nearly full: < alone, and not beside Rickroll */
    return ROW[i].when != EQ3 && ROW[i].when != CH3 && stands(i, list);                /* that one needs no SHIFT: the tips have it among those (TW_HAND3) */
}
static int eights(int w) { return (w + 7) & ~7; }          /* the display unit takes a box in steps of 8, and fills up the rest with its edge's colour (platform/display.c) */
static void fill(int list)
{
    int n[N_COL] = { 0 }, most = 0;
    g_says[0][0] = g_says[1][0] = 0;
    g_rule = xrr_screen_keys && xrr_screen_keys();
    if (list && xrr_brw_shift_says && !xrr_brw_shift_says(g_says[0], g_says[1])) g_says[0][0] = g_says[1][0] = 0;
    for (int k = 0; k < 2; k++) if (g_says[k][0] >= 'a' && g_says[k][0] <= 'z') g_says[k][0] -= 32;
    g_tips = xrr_tips_sheet ? xrr_tips_sheet(list, &g_w, &g_h) : 0;
    if (g_tips) { g_nrow = g_tips; return; }
    g_nrow = 0; g_w = 2 * UI_PAD;
    for (int i = 0; i < N_ROW; i++) if (stands(i, list) && n[ROW[i].col] < MOST) { g_row[g_nrow++] = (uint8_t)i; if (++n[ROW[i].col] > most) most = n[ROW[i].col]; }
    for (int c = 0; c < N_COL; c++) if (n[c]) g_w += COL[c].w;
    for (int k = 0; k < g_nrow; k++) if (ui_text_w(&UI_R, words(g_row[k])) > room(g_row[k])) xrr_log("SHIFT_NO_ROOM %s", words(g_row[k]));
    g_w = eights(g_w < 300 ? 300 : g_w);
    g_h = HEAD + most * ROW_H + 6;
}
static void frame(const ui_surface *s, int x, int y, int w, int h)
{
    ui_fill(s, x, y, w, h, UI_BLACK);
    ui_outline(s, x, y, w, h, UI_FRAME, UI_CYAN);
}
static int cap(const ui_surface *s, int x, int y, const char *t)         /* a button's name on a key */
{
    int w = cap_w(t);
    ui_block(s, x, y, w, 24, UI_LINE, UI_BLACK);
    ui_text(s, x + UI_GAP, y + (24 - UI_S.cap) / 2, &UI_S, t, UI_WHITE, UI_LINE);
    return x + w;
}
static void draw_sheet(const ui_surface *s, int x0, int y0)
{
    if (g_tips) { xrr_tips_sheet_draw(s, x0, y0); return; }
    frame(s, x0, y0, g_w, g_h);
    ui_text(s, x0 + UI_PAD, y0 + 14, &UI_M, "SHIFT", UI_CYAN, UI_BLACK);
    ui_text_right(s, x0 + g_w - UI_PAD, y0 + 16, &UI_S, xrr_mods_on() ? "HOLD both SHIFT: all mods off" : "HOLD both SHIFT: mods back on", UI_GREY, UI_BLACK);
    int x = x0 + UI_PAD;
    for (int c = 0; c < N_COL; c++) {
        int n = 0;
        for (int k = 0; k < g_nrow; k++) {
            int i = g_row[k], y = y0 + HEAD + n * ROW_H;
            if (ROW[i].col != c) continue;
            if (!n++) { ui_text(s, x, y0 + 50, &UI_S, COL[c].name, UI_GREY, UI_BLACK); ui_fill(s, x, y0 + 68, COL[c].w - 2 * UI_PAD, 1, UI_LINE); }
            int at = cap(s, x, y, ROW[i].key) + UI_GAP + 2;
            ui_text_fit(s, at, y + (24 - UI_R.cap) / 2, room(i), &UI_R, words(i), UI_WHITE, UI_BLACK);
        }
        if (n) x += COL[c].w;
    }
}
void shift_over_list(uint16_t *px, int w, int h) { ui_surface s = { px, w, h }; draw_sheet(&s, (w - g_w) / 2, g_tips && g_h > h - 60 ? h - 2 - g_h : 58); }

/* ---- the box with the screens ---- */
#define SC_W 124
#define SC_H 40
static void draw_screens(const ui_surface *s)
{
    int i = row_of("view");
    frame(s, 0, 0, s->w, s->h);
    for (int k = 0; k < g_nscr; k++) {
        char t[24];
        int x = 14 + k * (SC_W + UI_GAP), on = k == g_at, w;
        set_text(i, g_scr[k], t, sizeof t);
        w = ui_text_w(&UI_B, t);
        if (on) ui_block(s, x, 14, SC_W, SC_H, UI_SELECT, UI_BLACK);      /* chosen = light, as in every list (theme.h) */
        ui_text(s, x + (SC_W - w) / 2, 14 + (SC_H - UI_B.cap) / 2, &UI_B, t, on ? UI_BLACK : g_four && g_scr[k] == g_four ? UI_DIM : UI_WHITE, on ? UI_SELECT : UI_BLACK);
    }
    const char *how = g_four && g_scr[g_at] == g_four ? "Not enough power for 4 decks and VJ View" : "Hold SHIFT and turn. PUSH or let go: open it";
    ui_text(s, (s->w - ui_text_w(&UI_S, how)) / 2, 14 + SC_H + 12, &UI_S, how, UI_GREY, UI_BLACK);
}

static rrp_view g_v;
static uint16_t *g_pic;
static void render(void)
{
    ui_surface s = { g_pic, g_v.w, g_v.h };
    if (g_show == SHIFT_SCREENS) draw_screens(&s); else draw_sheet(&s, 0, 0);
}
const rrp_view *shift_view(int what, uint16_t *px)
{
    int w = what == SHIFT_SCREENS ? 2 * 14 + g_nscr * (SC_W + UI_GAP) - UI_GAP : g_w, h = what == SHIFT_SCREENS ? 14 + SC_H + 12 + UI_S.h + 12 : g_h;
    if (what == SHIFT_SCREENS) w = eights(w < 300 ? 300 : w);
    g_pic = px;
    g_v = (rrp_view){ w, h, (800 - w) / 2 & ~1, what == SHIFT_SCREENS ? 196 : BOTTOM - h, 245, px, render, what == SHIFT_SCREENS ? "screens" : "shift", 1 };
    return &g_v;
}

/* ---- */
static long g_gone;                              /* not again in this hold (its g_down) */
void shift_hidden(void) { g_gone = g_down; g_show = SHIFT_NONE; }

static int show_screens(int plane, int turns, long now, long down, int *changed)
{
    static long moved;
    int take = __atomic_exchange_n(&g_take, 0, __ATOMIC_RELAXED);
    if (turns && plane == SHIFT_FREE && g_nscr > 1) {
        int opens = g_show != SHIFT_SCREENS, end = g_nscr - 1;
        if (opens) for (int k = g_at = 0; k < g_nscr; k++) if (g_scr[k] == view_now()) g_at = k;
        if (opens && !g_at && turns < 0) g_at = end;                    /* it stops at the ends, so that a fast turn lands well. But the first step always leads */
        else if (opens && g_at == end && turns > 0) g_at = 0;           /* to another screen: turned to the left on STOCK it did nothing, three times in a row (test15) */
        else { g_at += turns; g_at = g_at < 0 ? 0 : g_at > end ? end : g_at; }
        g_show = SHIFT_SCREENS; moved = now; *changed = 1;
    }
    if (g_show != SHIFT_SCREENS) return 0;
    if (plane != SHIFT_FREE || g_other || now - moved > STUCK_MS) { g_show = SHIFT_NONE; return 0; }
    if (down && !take) return 1;
    int k = g_scr[g_at], was = view_now();
    char t[24];
    set_text(row_of("view"), k, t, sizeof t);
    int rc = k == was ? 0 : set_apply(row_of("view"), k);
    if (rc) set_forget();
    xrr_log("SHIFT_SCREEN %s rc=%d (%s)", t, rc, k == was ? "it was on" : take ? "PUSH" : "SHIFT let go");
    shift_hidden();
    return 0;
}

int shift_tick(long now, int plane, int readout, int *changed)
{
    static long was, looked;
    static unsigned sheets;
    long down = g_down;
    int turns = __atomic_exchange_n(&g_turns, 0, __ATOMIC_RELAXED);
    *changed = 0;
    if (now - looked >= 500) { looked = now; if (view_now()) g_seen_view = 1; }
    if (down && down != was) { was = down; g_computer = rrp_computer_mode() == 1; screens(); g_can = g_nscr > 1 && !g_computer; }
    if (show_screens(plane, turns, now, down, changed)) return SHIFT_SCREENS;
    int want = down && !g_computer && !xrr_arcade_on() && !(xrr_cdjview_lent && xrr_cdjview_lent()) && down != g_gone && !g_used && !readout && plane != SHIFT_BUSY && now - down >= HOLD_MS && now - down < STUCK_MS &&
               (!rrp_stock_message || rrp_stock_message() <= 0) && xrr_cfg_on("shift_help", 1);
    if (want && g_show != SHIFT_SHEET) {
        fill(plane == SHIFT_LIST);
        *changed = 1;
        if (++sheets <= 3) xrr_log("SHIFT_SHEET %d keys%s", g_nrow, plane == SHIFT_LIST ? ", over the song list" : "");
    }
    return g_show = want ? SHIFT_SHEET : SHIFT_NONE;
}
