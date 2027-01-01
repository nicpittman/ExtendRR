/* bothshift.c -- ExtendRR: both SHIFT keys held for half a second, and the player is as it was; once more, and all is back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The way out that works from everywhere: a view, a game, a list, a test, a box that asks. It is the row All mods of the menu, so
 * each mod leaves as it does there: an effect ends the way it is switched off, a tempo range waits for the decks to stop.
 *
 * Not by accident: both have to be down, and from the first press until then no other button, no wheel and no turn of the browse
 * knob. SHIFT + AUX and SHIFT + LEVEL/DEPTH work with both SHIFTs too, so these two knobs end it as well; the other knobs and the
 * faders do not, they report by themselves. Thrown once, it waits until both are let go. While a computer has the player SHIFT is
 * the computer's, unless something of ours is on the screen then.
 *
 * It must not need the thread it is there to save us from. Three can throw it, and one of them does: the menu's (15 ms), the one
 * that looks after the settings (250 ms), and the key thread itself when a SHIFT is let go. The settings have no lock. If the
 * picture is still there 1 s later, its thread hangs, and the plane goes dark without it (display.h). Only that picture: what a key opens
 * after it, the menu with SHIFT + MENU for example, stays (25 December, on a unit: the menu was there, and nobody saw it).
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "bothshift.h"
#include "bothshift_rule.h"
#include "../sleep/sleep_deep.h"

#define HOLD_MS BOTH_HOLD_MS
#define LATE_MS 150                              /* the menu's thread had its chance: another one throws it */
#define GONE_MS 1000                             /* so long a view has to go by itself */
#define SAY_MS  3500
#define OFF_BOX "mods off"

static volatile int  g_side[3];                  /* key thread */
static volatile long g_since;                    /* both are down since (ms), and nothing else happened; 0 = no */
static long g_done;                              /* the hold that has thrown it */
static volatile int  g_due, g_on;                /* thrown, and the menu's thread has yet to close what is open; to which side */
static volatile long g_off_at;                   /* OFF, and is the plane free? */
static volatile unsigned g_off_nr;               /* the last picture that was put up before it (display.h) */
static volatile int g_cut;                       /* key thread: a key was pressed while it says ON */
static long g_said;                              /* menu thread: the box is there since */
static long g_deaf;                              /* a hold that begins before this does nothing: the same hand still, that has just woken ExtendRR. 0 = it was not woken so */

XRR_MAY_LACK(xrr_sleep_woken_by);      /* sleep/sleep.c */
static int throw_it(long now, long after, const char *who)
{
    long since = g_since, was = __atomic_load_n(&g_done, __ATOMIC_ACQUIRE);
    if (!since || since == was || now - since < after || (g_deaf && since - g_deaf < 0)) return 0;
    if (!__atomic_compare_exchange_n(&g_done, &was, since, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 0;      /* another thread has just done it */
    if (rrp_computer_mode() == 1 && !rrp_fb1_lit()) return 0;
    if (xrr_sleep_woken_by && xrr_sleep_woken_by(since)) { xrr_log("BOTH_SHIFT woke the screen: the mods stay as they are"); return 0; }
    const unsigned nr = rrp_fb1_last_nr();
    int on = !xrr_mods_on(), rc = xrr_cfg_set("mods", on ? "on" : "off");
    xrr_log("BOTH_SHIFT held %ld ms: all mods %s rc=%d (%s)", now - since, on ? "ON" : "OFF", rc, who);
    if (rc) return 0;
    g_on = on; if (!on) g_off_nr = nr; g_off_at = on ? 0 : now;
    __atomic_store_n(&g_due, 1, __ATOMIC_RELEASE);
    return 1;
}
static void look(long now)                       /* is the player's screen really there? */
{
    long at = g_off_at;
    if (!at || now - at < GONE_MS) return;
    const char *lit = rrp_fb1_lit();
    int late = now - at >= SAY_MS + GONE_MS;     /* until then the box that says so may have the plane */
    const int before = (int)(rrp_fb1_lit_nr() - g_off_nr) <= 0, box = lit && !strcmp(lit, OFF_BOX);
    if (lit && (box ? late : before)) { rrp_fb1_dark(); xrr_log("BOTH_SHIFT %s does not go by itself: the plane is dark, the player's own screen is there", lit); }
    if (late) g_off_at = 0;
}

void both_watch(unsigned id, unsigned ch, unsigned op)
{
    static int spoilt;                           /* something else was pressed in this hold */
    look(xrr_now_ms());
    if (id == RRP_KEY_SHIFT) { if (op == RRP_OP_UP) throw_it(xrr_now_ms(), HOLD_MS, "the key thread"); }
    else if (op == RRP_OP_DOWN && g_said && g_on) g_cut = 1;         /* somebody goes on: what it said is said */
    if (!both_counts(g_side, &spoilt, id, ch, op)) g_since = 0;
    else if (!g_since) { long now = xrr_now_ms(); g_since = now ? now : 1; }      /* the player says SHIFT again while it is held: that is no new press */
}
void both_start(void)
{
    if (access(BOTH_ASLEEP_MARK, F_OK)) return;
    g_deaf = xrr_now_ms() + BOTH_DEAF_MS; if (!g_deaf) g_deaf = 1;
    xrr_log("BOTH_SHIFT woke ExtendRR (it was asleep): pressed again in the next %d s it does nothing", BOTH_DEAF_MS / 1000);
}
void both_poll(void)
{
    long now = xrr_now_ms();
    throw_it(now, HOLD_MS + LATE_MS, "the settings' thread");
    look(now);
}
int both_tick(long now)
{
    throw_it(now, HOLD_MS, "the menu's thread");
    if (!__atomic_exchange_n(&g_due, 0, __ATOMIC_ACQ_REL)) return 0;
    g_cut = 0; g_said = now ? now : 1;
    return 1;
}
int  both_on(void) { return g_on; }
void both_silent(void) { g_said = 0; }

/* ---- what it says ---- */
#define W 464                            /* a multiple of 8: the display unit fills up the rest with the last colour, which made the right edge 6 wide */
#define H 78
static uint16_t *g_px;
static void draw(void)
{
    ui_surface s = { g_px, W, H };
    const char *big = g_on ? XRR_PRODUCT " ON" : "ALL MODS OFF", *how = g_on ? "All your settings are back." : "This is the stock player. Hold both SHIFT buttons: mods on.";
    ui_fill(&s, 0, 0, W, H, UI_BLACK);
    ui_outline(&s, 0, 0, W, H, UI_FRAME, g_on ? UI_CYAN : UI_AMBER);
    ui_text(&s, (W - ui_text_w(&UI_L, big)) / 2, 16, &UI_L, big, g_on ? UI_CYAN : UI_AMBER, UI_BLACK);
    ui_text(&s, (W - ui_text_w(&UI_S, how)) / 2, 52, &UI_S, how, UI_WHITE, UI_BLACK);
}
const rrp_view *both_view(long now, uint16_t *px)
{
    static rrp_view v[2];                        /* two, so that OFF after ON is another box and drawn anew */
    if (!g_said) return NULL;
    if (now - g_said >= SAY_MS || (g_cut && g_on && now - g_said >= 300)) { g_said = 0; return NULL; }
    g_px = px;
    v[g_on] = (rrp_view){ W, H, (800 - W) / 2, 196, 255, px, draw, g_on ? "mods on" : OFF_BOX, 1 };
    return &v[g_on];
}
