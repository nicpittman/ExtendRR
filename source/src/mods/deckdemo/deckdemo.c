/* deckdemo.c -- ExtendRR, the deck demo: how three and four decks look, with songs from the stick. See dd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   deckdemo = off (default) / start      More > Logs and tests. A button more than a state: it is off again as soon as it is over
 *
 * It borrows the screen as RR Arcade does (xrr_cdjview_lend), so there is nothing to put back. Decks 1 and 2 stay the player's
 * and play on as ever; decks 3 and 4 play on the real engine and are not heard, whatever is turned or pressed.
 *
 * Keys, only while its picture is on the screen: turn BROWSE = the next layout, push = how near the waveforms are, BACK = end.
 * All others are the player's. A list or a warning of the player's comes up over it as over every view.
 *
 * It does not start while the deck test or somebody else has the engine. A Deck 3 that plays is asked for first (ask/deck3.h). It ends as soon as anything could be heard.
 * Log: DECKDEMO lines.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview.h"
#include "../decks/decks.h"
#include "../../ask/menu.h"
#include "../../ask/deck3.h"
#include "../tests/tests.h"
#include "dd_int.h"
#include <string.h>

#define COMES_MS   4000                  /* so long it may take until it is on the screen */
#define COVERED_MS 120000                /* a list, for a song on deck 1 or 2: it comes back */
#define HINT_MS    6000                  /* so long it says what the knob and BACK do */
#define BUSY_MS    5000                  /* so long it waits for the engine */
enum { D_OFF, D_WAITS, D_ON, D_ENDS };

static volatile int g_stage, g_leave;    /* the poll thread's; a key, or CDJ View's thread, wants it to end */
static volatile int g_layout, g_zoom = 1, g_turns, g_came, g_lent;
static const char *volatile g_why = "";
static long g_at, g_seen, g_hint;
static const struct cdjv_guest GUEST;

static void leave(const char *why) { if (!g_leave) { g_why = why; __atomic_store_n(&g_leave, 1, __ATOMIC_RELEASE); } }

/* ---- CDJ View's thread ---- */
static uint16_t *demo_open(void) { return dd_show_open(); }
static void demo_close(void) { dd_show_close(); leave("SHIFT + BACK, or another screen"); }
static void demo_draw(const struct cdjv_state *s, long now)
{
    int by = __atomic_exchange_n(&g_turns, 0, __ATOMIC_ACQ_REL);
    if (!g_came) g_hint = now + HINT_MS;
    for (int d = 0; d < 2; d++) if (s->deck[d].have & CDJV_MSG && s->deck[d].msg_bad && s->deck[d].msg[0]) { leave("the player shows a message"); return; }
    if (by) {
        int to = ((g_layout + by) % DD_LAYOUTS + DD_LAYOUTS) % DD_LAYOUTS;
        g_layout = to; dd_play_want(dd_decks(to)); xrr_log("DECKDEMO %s", DD_NAME[to]);
    }
    dd_show_draw(s, g_layout, g_zoom, dd_play_cross(), now < g_hint);
    g_came = 1;
}
static const struct cdjv_guest GUEST = { "deck demo", demo_open, demo_draw, demo_close };

/* ---- the key thread ---- */
static int demo_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[2];
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (id != RRP_KEY_KNOB && id != RRP_KEY_BACK) return 0;
    int mine = g_lent && xrr_cdjview_shows(&GUEST) && !xrr_page_open() && !(shift[1] || shift[2]);          /* with SHIFT they are CDJ View's and the menu's */
    if (op == RRP_OP_TURN) { if (mine) __atomic_fetch_add(&g_turns, *(const int32_t *)(b + 12) > 0 ? 1 : -1, __ATOMIC_ACQ_REL); return mine; }
    int back = id == RRP_KEY_BACK;
    if (!rrp_press(&own[back], op, op == RRP_OP_DOWN && mine)) return 0;
    if (op == RRP_OP_DOWN) { if (back) leave("BACK"); else g_zoom = (g_zoom + 1) % 3; }
    return 1;
}

/* ---- the poll thread ---- */
static int on(const char *key) { char v[16]; return xrr_cfg(key, v, sizeof v) && v[0] && strcmp(v, "off") != 0; }
static const char *not_now(void)         /* NULL = it may run */
{
    if (!xrr_mods_on()) return "All mods are off";
    if (rrp_computer_mode() == 1) return "a computer controls the player";
    if (on("decktest")) return "the deck test is on";
    if (on("headroom")) return "the headroom test is on";
    if (dd_play_loud()) return "an extra deck can be heard";
    return NULL;
}
static int first(void)                   /* the way CDJ View stands: side by side, or in rows */
{
    char v[16];
    return xrr_cfg("cdjview_layout", v, sizeof v) && (!strcmp(v, "vertical") || !strcmp(v, "double")) ? DD_UPRIGHT4 : DD_ROWS4;
}
static void done(const char *how, const char *why)       /* the log goes on the stick, as after every test (tests.c) */
{
    g_stage = D_OFF; g_lent = 0; if (on("deckdemo")) xrr_cfg_set("deckdemo", "off");
    if (xrr_tests_ended) xrr_tests_ended(TS_DECKDEMO, "%s: %s", how, why);
    char t[72]; int ran = !strcmp(how, "ended");
    if (ran) snprintf(t, sizeof t, "it was shown%s%s", t3_says()[0] ? ". " : "", t3_says()); else snprintf(t, sizeof t, "%s: %.55s", how, why);
    if (xrr_tests_said) xrr_tests_said(TS_DECKDEMO, ran ? TG_OK : TG_NONE, t, 0);
}
static void demo_step(void)
{
    long now = xrr_now_ms(); const char *no;
    if (g_stage == D_OFF) {
        if (!on("deckdemo") || xrr_page_open()) return;                  /* the menu closes first */
        g_stage = D_WAITS; g_at = now; g_leave = 0;
    }
    if (g_stage == D_WAITS) {
        no = !on("deckdemo") ? "switched off" : (no = not_now()) ? no : now - g_at > BUSY_MS ? "decks 3 and 4 are in use" : NULL;
        if (no) { xrr_log("DECKDEMO does not start: %s", no); xrr_say("NO DEMO"); done("not started", no); return; }
        if (rrp_stock_play_screen() == 0) { g_at = now; return; }        /* a list is up: afterwards */
        int go = t3_gate(T3_DEMO);                                       /* Deck 3 has the engine: the DJ is asked while it plays */
        if (go == T3_NOT) { xrr_log("DECKDEMO does not start: not now, Deck 3 plays"); done("not started", "Deck 3 plays on"); return; }
        if (go == T3_WAIT) { g_at = now; return; }
        if (xd_count() || xrr_xd_in_use()) return;
        int rc = dd_play_start();
        if (rc == XD_W_BUSY) return;
        if (rc) { xrr_log("DECKDEMO does not start: the engine says %d", rc); xrr_say("NO DEMO"); done("not started", "the engine for decks 3 and 4 does not run"); return; }
        g_layout = first(); dd_play_want(dd_decks(g_layout));
        g_stage = D_ON; g_seen = now; g_came = g_turns = 0; __atomic_store_n(&g_lent, 1, __ATOMIC_RELEASE);
        xrr_log("DECKDEMO starts: %s. Decks 3 and 4 are not heard", DD_NAME[g_layout]);
        if (xrr_cdjview_lend(&GUEST)) leave("the screen is in use");
        return;
    }
    if (g_stage == D_ON) {
        if (xrr_cdjview_shows(&GUEST)) g_seen = now;
        if (!on("deckdemo")) leave("switched off");
        else if ((no = not_now())) leave(no);
        else if (now - g_seen > (g_came ? COVERED_MS : COMES_MS)) leave(g_came ? "covered for 2 minutes" : "the screen did not open");
        if (!g_leave) return;
        g_stage = D_ENDS; xrr_cdjview_lend(NULL);
        xrr_log("DECKDEMO ends: %s", g_why);
    }
    if (dd_play_stop()) return;                                          /* its thread and the engine's still have a moment to go */
    done("ended", g_why);
}
static void demo_poll(void) { demo_step(); if (g_stage != D_WAITS) t3_keep(T3_DEMO, g_stage == D_OFF ? T3_NONE : T3_ENGINE); }
static int demo_init(void)
{
    if (xrr_onkey_install() || xrr_onkey_claim(demo_key)) { xrr_log("DECKDEMO_REFUSED it could not hear the keys, so nobody could end it"); return -1; }
    return 0;
}
const xrr_module xrr_mod_deckdemo = { "deckdemo", 0, demo_init, demo_poll, 1 };
