/* stopped.c -- ExtendRR: the box that says a screen of ours has stopped (xrr_guard.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Once, for 12 s or until BACK or the knob is pushed; those two are ours only while it shows. Poll thread (xrr_last.c), but for the
 * key and the drawing, which is the menu's thread's.
 */
#include "../../core/xrr.h"
#include "../../core/xrr_guard.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "../../ask/menu.h"

#define SW 440
#define SH 104
#define SHOW_MS 12000
static uint16_t g_px[SW * SH];
static char g_what[40];
static volatile int g_up, g_away;

static void draw(void)
{
    const ui_surface s = { g_px, SW, SH }; char t[60];
    ui_fill(&s, 0, 0, SW, SH, UI_BLACK); ui_outline(&s, 0, 0, SW, SH, UI_FRAME, UI_AMBER);
    snprintf(t, sizeof t, "%s stopped", g_what);
    ui_text(&s, 14, 14, &UI_B, t, UI_AMBER, UI_BLACK);
    ui_text(&s, 14, 42, &UI_S, "The music continues. This screen stays off", UI_WHITE, UI_BLACK);
    ui_text(&s, 14, 60, &UI_S, "until you restart the player.", UI_WHITE, UI_BLACK);
    ui_text_right(&s, SW - 14, SH - 12 - UI_S.cap, &UI_S, "BACK: back", UI_GREY, UI_BLACK);
}
static const rrp_view BOX = { SW, SH, (800 - SW) / 2, 150, 255, g_px, draw, "stopped", 1 };

static int stopped_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int own[2]; int k = id == RRP_KEY_BACK; (void)ch; (void)b;
    if ((!k && id != RRP_KEY_KNOB) || op == RRP_OP_TURN) return 0;
    if (!rrp_press(&own[k], op, op == RRP_OP_DOWN && g_up && !g_away && !xrr_page_open() && xrr_box_is(&BOX))) return 0;
    if (op == RRP_OP_DOWN) g_away = 1;
    return 1;
}
void xrr_stopped_poll(long now)
{
    static long from; static int said; const char *is = xrr_fell_which(NULL), *title;
    if (!is) { said = g_away = 0; return; }
    if (said == 2) return;
    if (!said) {
        title = xrr_fell_title; snprintf(g_what, sizeof g_what, "%s", title ? title : is);
        said = 1; from = now;
        if (xrr_onkey_install() || xrr_onkey_claim(stopped_key)) xrr_log("SAFETY_NET the box has no keys: it goes by itself");
    }
    if (g_away || now - from > SHOW_MS) { if (g_up) xrr_box(NULL, 0); g_up = 0; said = 2; return; }
    if (xrr_box_up() && !xrr_box_is(&BOX)) { g_up = 0; return; }      /* another mod's box is there: after it, if that is soon */
    g_up = xrr_box(&BOX, !g_up);
}
