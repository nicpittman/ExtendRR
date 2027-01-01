/* cdjview_quick.c -- ExtendRR: the settings of the view that shows, in one line at its foot.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * TRACK MARK opens it, a push of the knob too (on Layout; in VJ View on Tracks), with SHIFT as well, INFO in VJ View, where it is a small panel on the picture (cdjview_foot.c), and
 * the menu after a choice that only the view can show. In VJ View TRACK MARK goes
 * through the tracks under the picture, FULL, MINI, none (../../platform/panel.h hears it), and opens nothing there.
 * With the line there a push takes the next setting, with SHIFT the one before; TURN changes its value,
 * as in the menu and the groovebox, and stops at the ends; BEAT < and > do it too, round and round. The picture above follows at once. While it is there nothing zooms and no picture is turned on.
 * It has no clock. TRACK MARK or INFO again, BACK and SHIFT + BACK close it (the last one the song info of cdjview_info.c too, and the view stays),
 * and so do the menu, a mod's box and all that takes the view away. SHIFT + TRACK MARK is the player's: it splits a recording.
 * The rows are the menu's own (settings.c): of CDJ View the four in FIRST, of VJ View its page without the ones for the menu only.
 * In a build without that table there is no line.
 *
 * While a view shows, every push of the knob is kept from the player. With no line there a short one opens it (while TURN is another mod's it takes the next
 * layout, or tracks), and in CDJ View one held for HOLD_MS opens the player's GRID ADJUST as on its own screen (UiKey_EncoderPush, CODE): the view gives way
 * to that by itself and comes back after it (elsewhere() in cdjview.c).
 *
 * Threads: the key thread says what was touched, the menu's thread asks and changes the settings, as only it may, and
 * writes the finished line; the view's thread draws a copy of it.
 */
#include "cdjview.h"
#include "cdjview_info.h"
#include "cdjview_quick.h"
#include "../automix/automix_keys.h"
#include "../../ask/keys.h"
#if __has_include("../../ask/settings.h")
#include <stdio.h>
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/panel.h"
#include "../../platform/stockkey.h"
#include "../../ui/deckcolor.h"
#include "../../ask/live.h"
#include "../../ask/look.h"
#include "../../ask/menu.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"

XRR_MAY_LACK(xrr_automix_knob);        /* ../automix/automix_keys.h: its window has the knob before the line */
XRR_MAY_LACK(xrr_shift_switching);         /* the menu's box of screens is up (shift.h): the push is its own */
XRR_MAY_LACK(xrr_panel_mark);              /* ../../platform/panel.h */
XRR_MAY_LACK(xrr_panel_any);
XRR_MAY_LACK(xrr_mark_alone);
XRR_MAY_LACK(xrr_panel_under);
XRR_MAY_LACK(xrr_screen_keys);             /* 1 = the key alone is ours, SHIFT + it the player's; 0 = the other way round (menu/keyrule.h) */
XRR_MAY_LACK(visit_begin);            /* the same: the player's page is open for a while, and all its keys are its own */
#define VISIT_DECKS 1
const int cdjv_quick_built = 1;
#define HOLD_MS  600                       /* the player sends no word of its own for a held knob; 600 ms are clear of a push in a hurry */
#define LATE_MS  1000                      /* a push that nobody could look at for so long is forgotten */
#define SENT_MS  2000                      /* so long the view has to come up after the menu sent a row here */
#define AGAIN_MS 250                       /* a value changed elsewhere, by the knob for example, is seen so soon */
enum { Q_PUSH, Q_BEAT, Q_TURN };

static long g_touched;                     /* open, and when it was touched last; 0 = closed */
static void open_line(void)  { __atomic_store_n(&g_touched, xrr_now_ms() | 1, __ATOMIC_RELEASE); }
static void close_line(void) { __atomic_store_n(&g_touched, 0, __ATOMIC_RELEASE); }
static rrp_evq g_keys;                     /* the key thread's, for the menu's */
static long g_down, g_tap, g_held;         /* since when the knob is down in CDJ View without a line; let go in time, too late: when. 0 = not. Whoever takes one out does it */
static struct cdjv_quick g_line;           /* the finished line, for whoever has g_busy. Nobody waits for it: next time, then */
static int g_busy;
static int  take(void) { return !__atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQUIRE); }
static void give(void) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE); }

int xrr_cdjview_quick_open(void)
{
    long t = __atomic_load_n(&g_touched, __ATOMIC_ACQUIRE);
    if (!t) return 0;
    if (cdjv_knob_ours() && xrr_cdjview_shows_any()) return 1;
    __atomic_compare_exchange_n(&g_touched, &t, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);       /* unless it was touched just now */
    return 0;
}

static long g_backed;                      /* when BACK closed the line: that press is for nobody else */
int xrr_cdjview_quick_back(void) { return xrr_cdjview_quick_open() || xrr_now_ms() - __atomic_load_n(&g_backed, __ATOMIC_RELAXED) < 50; }
static void toggle(void)
{
    if (xrr_panel_mark && xrr_panel_mark()) return;                                  /* one of our panels goes or comes back */
    if (xrr_cdjview_quick_open()) close_line();
    else if (!xrr_cdjview_shows_any()) xrr_say("WITH SHIFT");          /* the player's key is that now; 11 letters are all that its screen has room for */
    else if (!cdjv_knob_ours()) xrr_say("TURN IS IN USE");
    else open_line();
}
static int mark_alone(void) { return xrr_mark_alone ? xrr_mark_alone() : xrr_screen_keys ? xrr_screen_keys() : xrr_mods_on(); }
const char *cdjv_quick_hint(void) { return mark_alone() ? "TRACK MARK: settings" : "SHIFT + TRACK MARK: settings"; }
static int mark_ours(int shift)            /* TRACK MARK goes down */
{
    if (mark_alone()) return !shift;
    return shift && (xrr_cdjview_shows_any() || (xrr_panel_any && xrr_panel_any() >= 0));
}
static void let_go(long now)
{
    long t = __atomic_exchange_n(&g_down, 0, __ATOMIC_ACQ_REL);
    if (t && cdjv_push_ours()) __atomic_store_n(now - t < HOLD_MS ? &g_tap : &g_held, now | 1, __ATOMIC_RELEASE);
}

int cdjv_quick_key(unsigned id, unsigned op, int shift, const uint8_t *b)
{
    static volatile int push, back, mark;
    int open = xrr_cdjview_quick_open(), down = op == RRP_OP_DOWN;
    if (id == RRP_KEY_BACK && down && open && !shift) __atomic_store_n(&g_backed, xrr_now_ms(), __ATOMIC_RELAXED);
    if (id == RRP_KEY_BACK) {
        int songs = shift && cdjv_info_up() && cdjv_knob_ours() && xrr_cdjview_shows_any();      /* BACK alone shuts those as any box of ours (menu.c) */
        if (!rrp_press(&back, op, down && (open || songs))) return 0;
        if (down) { close_line(); if (songs) cdjv_info_done(); }
        return 1;
    }
    if (id == RRP_KEY_TRACKMARK) {
        if (!rrp_press(&mark, op, down && mark_ours(shift))) return 0;
        if (down && !xrr_page_open()) toggle();
        return 1;
    }
    if (id == RRP_KEY_BEATPREV || id == RRP_KEY_BEATNEXT) {     /* the value before, the next one; with no line the Beat FX beat, and held together the FX page */
        static volatile int beat[2]; int up = id == RRP_KEY_BEATNEXT;
        if (!rrp_press(&beat[up], op, down && open && !shift)) return 0;
        if (!down) return 1;
        rrp_ev_push(&g_keys, Q_BEAT, up ? 1 : -1); open_line();
        return 1;
    }
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {              /* with SHIFT it chooses the screen (the menu's) */
        if (!open || shift || (xrr_automix_knob && xrr_automix_knob(1))) return 0;
        rrp_ev_push(&g_keys, Q_TURN, *(const int32_t *)(b + 12) > 0 ? 1 : -1); open_line();
        return 1;
    }
    if (id != RRP_KEY_KNOB) return 0;
    int screens = xrr_shift_switching && xrr_shift_switching();
    if (!rrp_press(&push, op, down && !screens && xrr_cdjview_shows_any() && cdjv_push_ours())) return 0;
    if (!down) { let_go(xrr_now_ms()); return 1; }
    if (!open && !shift) { if (xrr_cdjview_shows_any()) __atomic_store_n(&g_down, xrr_now_ms() | 1, __ATOMIC_RELEASE); return 1; }
    if (!cdjv_knob_ours()) return 1;
    if (open) rrp_ev_push(&g_keys, Q_PUSH, shift ? -1 : 1);
    open_line();
    return 1;
}

int cdjv_quick_tap(void)
{
    if (xrr_cdjview_quick_open()) { close_line(); return 1; }
    if (!xrr_cdjview_shows_any() || !cdjv_knob_ours()) return 0;
    open_line();
    return 1;
}

/* the menu's thread from here on */
static int g_at, g_sent = -1, g_asked = -1;        /* the chosen row of the table: the line opens where it was; the menu's, not yet shown; the menu's, in the line though it is not for it */
static long g_sent_ms;

static int page(void) { return xrr_cdjview_shows(NULL) ? PG_CDJ : PG_VJ; }
void xrr_cdjview_quick_show(int row) { g_sent = row; g_sent_ms = xrr_now_ms(); }
static void arrive(long now)
{
    if (g_sent < 0) return;
    if (now - g_sent_ms > SENT_MS) g_sent = -1;
    else if (xrr_cdjview_shows_any() && cdjv_knob_ours() && set_on_page(g_sent, page())) { g_at = g_asked = g_sent; g_sent = -1; open_line(); }
}
static int named(const char *key) { for (int i = 0; i < set_count(); i++) if (*key ? !strcmp(set_at(i)->key, key) : set_at(i)->live == LV_WAVE) return i; return -1; }
static int can(int i) { int kind = i < 0 ? ROW_SHOWN : set_kind(i); return kind == ROW_SWITCH || kind == ROW_CHOOSE; }
static int rows(int *row)                  /* the view's rows that can be changed here */
{
    static const char *const FIRST[] = { "cdjview_meter", "", "cdjview_phrase", "cdjview_layout", "cdjview_look", "cdjview_cues" };      /* CDJ View, without the zoom, which is the knob's; "" = Waveform, which has no name in ExtendRR.txt of its own */
    int n = 0, on = page();
    if (on == PG_CDJ) {
        int asked = g_asked;
        for (unsigned k = 0; k < sizeof FIRST / sizeof *FIRST; k++) { int i = named(FIRST[k]); if (i == asked) asked = -1; if (can(i)) row[n++] = i; }
        if (can(asked)) row[n++] = asked;
        return n;
    }
    for (int i = 0; i < set_count() && n < CDJV_QUICK; i++) {
        if (!set_on_page(i, on) || (set_at(i)->menu_only && i != g_asked)) continue;
        if (can(i)) row[n++] = i;
    }
    return n;
}
static void capitals(char *out, size_t cap, const char *t)
{
    size_t i = 0;
    for (; t[i] && i + 1 < cap; i++) out[i] = (char)(t[i] >= 'a' && t[i] <= 'z' ? t[i] - 32 : t[i]);
    out[i] = 0;
}
static long g_refused;                     /* a key wanted to change a row that Lock settings keeps: for a moment the line says so in the place of its name */
static int line(const int *row, int n, int at)       /* 0 = it is being copied: next time */
{
    if (!take()) return 0;
    g_line.n = (uint8_t)n; g_line.at = (uint8_t)at;
    for (int i = 0; i < n; i++) {
        char t[24];
        int sw = set_kind(row[i]) == ROW_SWITCH;
        g_line.row[i].kind = !sw ? CDJV_Q_VALUE : set_now(row[i]) > 0 ? CDJV_Q_ON : CDJV_Q_OFF;
        set_text(row[i], -1, t, sizeof t);
        capitals(g_line.row[i].label, sizeof g_line.row[i].label, i == at && g_refused && xrr_now_ms() - g_refused < 1500 && set_locked(row[i]) ? "SETTINGS LOCKED" : set_name(row[i]));
        capitals(g_line.row[i].value, sizeof g_line.row[i].value, sw ? "" : t);
    }
    give();
    return 1;
}

static void next(int i, int by, int ends)  /* its next value, or the one before, and the picture with it. ends: it stops there */
{
    int n = i < 0 ? 0 : set_choices(i), was = n ? set_now(i) : 0;
    if (n && set_locked(i)) { g_refused = xrr_now_ms() | 1; xrr_say("SETTINGS LOCKED"); return; }
    if (ends && was >= 0 && (was + by < 0 || was + by >= n)) return;
    if (n < 1 || set_apply(i, was < 0 ? 0 : (was + by + n) % n)) return;
    cdjv_parts();
    char v[24]; set_text(i, -1, v, sizeof v);
    xrr_log("CDJVIEW_QUICK %s: %s", set_at(i)->label, v);
}
static void grid(void)                     /* the player's own GRID ADJUST: its screen is under the view, and it is that key's page */
{
    int able = rrp_stock_can_open(RRP_OPEN_GRID);
    if (able != 1 || rrp_stock_open(RRP_OPEN_GRID)) { xrr_say(able < 0 ? "NOT AVAILABLE" : "NO BEAT GRID"); return; }
    if (visit_begin) visit_begin(VISIT_DECKS);
    xrr_log("CDJVIEW_GRID the knob was held: GRID ADJUST");
}
/* The tracks in VJ View, for TRACK MARK: FULL, MINI, none, and FULL again. The key thread counts the presses, the menu's thread does it */
static int g_steps;
static int tracks_up(void) { return !xrr_cdjview_shows_any() || xrr_cdjview_shows(NULL) ? -1 : 1; }
static void tracks_step(void) { close_line(); __atomic_add_fetch(&g_steps, 1, __ATOMIC_ACQ_REL); }
static const struct xrr_panel TRACKS = { "tracks in VJ View", tracks_up, tracks_step, tracks_step };
static void tracks(int i, int steps)
{
    static const char *const SAYS[] = { "NO TRACKS", "MINI SIZE", "FULL SIZE" };
    if (steps % 3) next(i, -(steps % 3), 0);
    const int now = set_now(i);
    if (now >= 0 && now < 3 && !set_locked(i)) xrr_say(SAYS[now]);
}
static void tracks_do(void)
{
    static int told; int n, i;
    if (!told) { told = 1; if (xrr_panel_under) xrr_panel_under(&TRACKS); }
    if ((n = __atomic_exchange_n(&g_steps, 0, __ATOMIC_ACQ_REL)) && can(i = named("vj_tracks"))) tracks(i, n);
}
static void alone(long now)                /* the knob without a line: a tap, or held */
{
    long down = __atomic_load_n(&g_down, __ATOMIC_ACQUIRE), tap = __atomic_exchange_n(&g_tap, 0, __ATOMIC_ACQ_REL), held = __atomic_exchange_n(&g_held, 0, __ATOMIC_ACQ_REL);
    if (down && now - down >= HOLD_MS && __atomic_compare_exchange_n(&g_down, &down, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) held = now | 1;
    if (!xrr_cdjview_shows_any() || !cdjv_push_ours()) return;
    int vj = !xrr_cdjview_shows(NULL);
    if (held && now - held < LATE_MS) grid();
    else if (tap && now - tap < LATE_MS) {
        int i = named(vj ? "vj_tracks" : "cdjview_layout"); char v[24], t[16];
        if (cdjv_knob_ours()) { if (i >= 0) g_at = i; open_line(); return; }          /* the settings, on that row: TURN changes it at once */
        if (!can(i)) return;                                                          /* TURN is another mod's: the push alone does it */
        if (vj) { tracks(i, 1); return; }
        next(i, 1, 0);
        set_text(i, -1, v, sizeof v); capitals(t, sizeof t, v); xrr_say(t);
    }
}

void xrr_cdjview_quick_tick(long now)
{
    static int was, stale;                 /* rows in the line; it has to be made again */
    static long made;
    static long looked;
    if (!looked || now - looked >= AGAIN_MS) { looked = now | 1; xrr_deck_set_follow(); }
    tracks_do(); alone(now); arrive(now);
    int row[CDJV_QUICK], t, d, open = xrr_cdjview_quick_open(), k = 0;
    const int late = !open && xrr_cdjview_shows_any() && rrp_ev_pending(&g_keys);      /* turned, and BACK came before we did: what the line took still counts */
    const int n = open || late ? rows(row) : 0;
    if (!open && !late) g_asked = -1;
    while (k < n - 1 && row[k] != g_at) k++;
    if (n && row[k] != g_at) k = page() == PG_VJ && n > 1;      /* the first row; of VJ View the second: without the line the knob turns through its pictures */
    while (rrp_ev_pop(&g_keys, &t, &d)) {
        if (!n) continue;
        stale = 1;
        if (t == Q_PUSH) k = (k + d + n) % n; else next(row[k], d, t == Q_TURN);
    }
    if (n) g_at = row[k]; else if (open) close_line();
    if ((stale || n != was || (n && now - made >= AGAIN_MS)) && line(row, n, k)) { stale = 0; was = n; made = now; }
}

void cdjv_quick_get(struct cdjv_quick *q)
{
    if (!xrr_cdjview_quick_open()) q->n = 0;
    else if (take()) { *q = g_line; give(); }
}
#else
const int cdjv_quick_built = 0;
const char *cdjv_quick_hint(void) { return ""; }
int  xrr_cdjview_quick_open(void) { return 0; }
void xrr_cdjview_quick_tick(long now) { (void)now; }
void xrr_cdjview_quick_show(int row) { (void)row; }
int  cdjv_quick_tap(void) { return 0; }
int  cdjv_quick_key(unsigned id, unsigned op, int shift, const uint8_t *b) { (void)id; (void)op; (void)shift; (void)b; return 0; }
void cdjv_quick_get(struct cdjv_quick *q) { q->n = 0; }
#endif
