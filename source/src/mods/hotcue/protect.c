/* protect.c -- ExtendRR: a stored hot cue is not deleted by one press. SHIFT + pad has to come twice.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * hotcue_protect = on. The player never stores over a hot cue; the pad with its own deck's SHIFT held is the one way to
 * delete one by hand (rr108.h). The first such press is kept from the player and one line says what a second one does. The same
 * pad again, with SHIFT, within 2 s: the player gets it and deletes, as it always does. All else on the pads is the player's:
 * a pad without SHIFT, one without a hot cue, and what they do in the other pad modes.
 */
#include <stdio.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "cue.h"
#include "../../ask/busy.h"

#define AGAIN_MS 2000                            /* from one press to the next */
#define LINE_MS  (AGAIN_MS - 250)                /* the line goes at the next poll after that: it never promises too much */
static struct { volatile int own[4]; int cue; uint32_t track; long t; } g_p[2];      /* own: that press is kept; cue: asked about, at t. The key thread's */
static int g_ready, g_refused;
static unsigned g_n;

static int wanted(void) { return xrr_mods_on() && xrr_cfg_on("hotcue_protect", 0); }

/* ---------------------------------- the line --------------------------------- */
#define BOX_W 344
#define BOX_H 32
static uint16_t g_px[BOX_W * BOX_H];
static volatile char g_letter;
static volatile long g_from; static volatile int g_up;
static void render(void)
{
    const ui_surface s = { g_px, BOX_W, BOX_H };
    char t[48];
    snprintf(t, sizeof t, "SHIFT + PAD AGAIN: DELETE HOT CUE %c", g_letter);
    ui_fill(&s, 0, 0, BOX_W, BOX_H, UI_AMBER);
    ui_text(&s, (BOX_W - ui_text_w(&UI_B, t)) / 2, (BOX_H - UI_B.cap) / 2, &UI_B, t, UI_BLACK, UI_AMBER);
}
static const rrp_view BOX = { BOX_W, BOX_H, 800 - BOX_W, 0, 255, g_px, render, "hot cue", 1 };
static void ask(int d, int cue)
{
    char t[12];
    g_letter = (char)('A' + cue - 1); g_from = xrr_now_ms();
    if (!xrr_box_up() || xrr_box_is(&BOX)) { g_up = 1; if (xrr_box(&BOX, 1)) return; g_up = 0; }
    snprintf(t, sizeof t, "DEL %c?", g_letter); xrr_say_deck(d, t);      /* another mod's box is there: that one stays */
}
static void line_poll(void)
{
    long from = g_from;
    if (!g_up) return;
    if (!xrr_box_is(&BOX)) { g_up = 0; return; }
    if (xrr_now_ms() - from < LINE_MS) { xrr_box(&BOX, 0); return; }
    xrr_box(NULL, 0);
    if (g_from == from) g_up = 0;                /* else asked again just now: the next poll shows it */
    else xrr_box(&BOX, 1);
}

/* ---------------------------------- the pads --------------------------------- */
XRR_MAY_LACK(xrr_fxpage_takes);      /* ../beatx/fx_pads.h */
static int protect_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3];
    (void)key;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (id < RRP_KEY_PAD1 || id > RRP_KEY_PAD4 || ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1, p = (int)(id - RRP_KEY_PAD1), keep = 0, cue; int32_t at;
    if (op == RRP_OP_DOWN && xrr_fxpage_takes && xrr_fxpage_takes(d, id)) return 0;      /* it chooses a bank of effects: nothing is deleted */
    if (op == RRP_OP_DOWN && shift[ch] && wanted() && (cue = hotcue_at(d, p, &at))) {
        long now = xrr_now_ms(), since = now - g_p[d].t; uint32_t track = hotcue_track(d);
        keep = g_p[d].cue != cue || g_p[d].track != track || since > AGAIN_MS;
        g_p[d].cue = keep ? cue : 0; g_p[d].track = track; g_p[d].t = now;
        if (keep) ask(d, cue); else g_from = now - AGAIN_MS;
        if (!keep) xrr_log("PROTECT deck %d: again after %ld ms, the player deletes hot cue %c (it was at %d.%03d s)", d + 1, since, 'A' + cue - 1, (int)at / 44100, (int)(at % 44100 * 10 / 441));
        else if (++g_n <= 20 || g_n % 50 == 0) xrr_log("PROTECT deck %d: SHIFT + pad, hot cue %c is kept; a second press within 2 s deletes it (%u)", d + 1, 'A' + cue - 1, g_n);
    }
    return rrp_press(&g_p[d].own[p], op, keep);
}

/* ---------------------------------- the module ------------------------------ */
static int protect_init(void)
{
    static const uint32_t C[][2] = { PROTECT_CODE };
    return hotcue_known() && hotcue_words(C, (int)(sizeof C / sizeof *C), "PROTECT") ? 0 : -1;
}
static void protect_poll(void)                   /* the keys come with the first ON */
{
    line_poll();
    if (g_ready || g_refused || !wanted()) return;
    if (xrr_onkey_install()) { g_refused = 1; xrr_log("PROTECT_REFUSED no keys"); return; }
    g_ready = 1; xrr_onkey_subscribe(protect_key);
    xrr_log("PROTECT ready: SHIFT + pad deletes a hot cue only when it comes twice");
}
static void protect_live(int on) { if (on) protect_poll(); }      /* a press that is kept while it is switched off is kept to its end */
const xrr_module xrr_mod_protect = { .name = "hotcue_protect", .init = protect_init, .poll = protect_poll, .dynamic = 1, .live = protect_live };
