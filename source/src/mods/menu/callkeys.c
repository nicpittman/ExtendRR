/* callkeys.c -- ExtendRR: CUE/LOOP CALL < and > open our panels (keyrule.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Alone they are the player's, always: 1/2X and 2X in a loop, else the cues of the deck's memory. With SHIFT the player makes no
 * difference (HW, 0x4322 and 0x4323), so nothing of it is lost: SHIFT + < is the FX page and SHIFT + > the Groovebox (when it is on in the
 * menu), at this deck's side, and the same again takes it off the screen. Until 18c it was the other way round ("it should
 * be SHIFT right?"). A panel that is not in this build or switched off: stock. `call_keys` = extendrr (default) / stock.
 */
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/panel.h"
#include "keyrule.h"

static volatile int g_fx, g_groove;              /* what the settings say. The key thread only reads them */

void callkeys_follow(void)
{
    char v[16];
    int ours = !(xrr_cfg("call_keys", v, sizeof v) && !strcmp(v, "stock"));
    g_fx = ours && xrr_cfg_on("fx_page", 1);
    g_groove = ours && xrr_cfg("groove", v, sizeof v) && strcmp(v, "off");
}
int callkeys_key(unsigned id, unsigned ch, unsigned op, int shift)
{
    static volatile int cap[2][2];
    if ((id != RRP_KEY_CALLPREV && id != RRP_KEY_CALLNEXT) || ch < 1 || ch > 2) return 0;
    const int d = (int)ch - 1, next = id == RRP_KEY_CALLNEXT;
    return rrp_press(&cap[d][next], op, op == RRP_OP_DOWN && shift && (next ? g_groove : g_fx) && xrr_mods_on() && rrp_computer_mode() != 1 &&
                     xrr_panel_call(next ? XRR_PANEL_GROOVE : XRR_PANEL_FX, d));
}
