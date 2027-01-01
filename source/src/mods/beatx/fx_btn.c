/* fx_btn.c -- ExtendRR: the row BUTTONS of the FX page. See fx_btn.h. All of it runs on the page's thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include <strings.h>
#include "../../core/xrr.h"
#include "../colorfx/colorfx.h"
#include "../rrfx/rrfx.h"
#include "fx_btn.h"
#include "fx_on.h"
#include "fx_page.h"
#include "../../ask/settings.h"
XRR_MAY_LACK(set_club);      /* ask/settings.h: Lock settings is on, and these are settings */
static int shut(void) { return set_club && set_club(); }

static const char *const COLOR[4] = { "DUB ECHO", "PITCH", "NOISE", "FILTER" };
/* the three places of the switch: its name, its setting, and what it plays as it comes */
static const struct { const char *name, *key; uint8_t own; } PLACE[3] = { { "ECHO", "beatfx_echo", 1 }, { "REVERB", "beatfx_reverb", 3 }, { "FLANGER", "beatfx_flanger", 6 } };
/* the player's eight, as they stand on the page, then the four of ours that a place can have: name, word in ExtendRR.txt, tile */
#define BEATS 12
static const struct { const char *name, *word; uint8_t tile; } BEAT[BEATS] = { { "DELAY", "delay", 0 }, { "ECHO", "echo", 1 }, { "SPIRAL", "spiral", 2 }, { "REVERB", "reverb", 3 }, { "TRANS", "trans", 6 }, { "ROLL", "roll", 8 }, { "FLANGER", "flanger", 11 }, { "PITCH", "pitch", 4 },
    { "TRANS GATE", "trans gate", 7 }, { "REV ROLL", "rev roll", FXT_REV_ROLL }, { "FILTER", "filter", 10 }, { "CRUSH", "crush", 5 } };
const char *fx_btn_of(int i)
{
    static const char *const T[4] = { "ECHO", "REVERB", "FLANGER", "BANK" };
    return i < 0 || i >= FXB_N ? "" : i < FXBT_BEAT ? COLOR[i] : T[i - FXBT_BEAT];
}
static int g_at = -1, g_pick, g_n;           /* the tile that is being changed, what is offered, of how many */

static int banks(int *bank)                  /* 0 = no banks: the four are the player's own */
{
    int n, on = 0;
    if (xrr_cfx_info(bank, &n, &on) || !on) { *bank = 0; return 0; }
    return n;
}
static const char *color_name(int k, int bank)
{
    const char *fx[XRR_CFX_BUTTONS] = { NULL };
    xrr_cfx_bank_fx(bank, fx);
    return fx[k] ? fx[k] : COLOR[k];
}
static int color_now(int k, int bank)        /* which of the choices that is */
{
    const char *fx[XRR_CFX_BUTTONS] = { NULL }; int n = xrr_cfx_choices();
    xrr_cfx_bank_fx(bank, fx);
    for (int i = 1; fx[k] && i < n; i++) if (!strcmp(xrr_cfx_choice(i, 1), fx[k])) return i;
    return 0;
}
static int beat_in(int bank, int p)          /* 0 .. 11 */
{
    const char *is = xrr_rrfx_name(xrr_rrfx_place(bank, p));
    for (int i = 0; i < BEATS; i++) if (!strcasecmp(is, BEAT[i].word)) return i;
    return PLACE[p].own;
}
static int beat_now(int p)
{
    return beat_in(xrr_rrfx_bank(), p);
}
int fx_btn_beat(int i) { return i >= 0 && i < 3 ? BEAT[beat_now(i)].tile : 0; }
int fx_btn_edit(void) { return g_at; }
int fx_btn_there(int i)
{
    int type, on, b;
    return i < FXBT_BEAT || i == FXBT_BANK ? banks(&b) != 0 : i < FXBT_BANK && xrr_rrfx_info(&type, &on) >= 0;
}
void fx_btn_begin(int i)
{
    int b;
    if (i < 0 || i >= FXB_N || !fx_btn_there(i) || shut()) return;
    banks(&b); g_at = i;
    g_n = i < FXBT_BEAT ? xrr_cfx_choices() : i < FXBT_BANK ? xrr_fxpage_ours() ? BEATS : 8 : XRR_CFX_MINE + 1;
    g_pick = i < FXBT_BEAT ? color_now(i, b) : i < FXBT_BANK ? beat_now(i - FXBT_BEAT) : b;
}
void fx_btn_turn(int d) { if (g_at >= 0) { g_pick += d; g_pick = g_pick < 0 ? 0 : g_pick >= g_n ? g_n - 1 : g_pick; } }      /* it stops at the ends, as in the menu */
static void bank_name(int b, char *o, size_t cap) { if (b == XRR_CFX_MINE) snprintf(o, cap, "MY BANK"); else snprintf(o, cap, "BANK %d", b + 1); }
static void mine_from(int bank)              /* MY BANK is what the four play now */
{
    int is[XRR_CFX_BUTTONS];
    for (int k = 0; k < XRR_CFX_BUTTONS; k++) is[k] = color_now(k, bank);
    for (int k = 0; k < XRR_CFX_BUTTONS; k++) xrr_cfx_mine_set(k, 0);
    for (int k = 0; k < XRR_CFX_BUTTONS; k++) xrr_cfx_mine_set(k, is[k]);
}
void fx_btn_end(int take, char *said, size_t cap)
{
    int i = g_at, k = g_pick, b; char n[16];
    g_at = -1;
    if (i < 0 || !take) return;
    banks(&b);
    if (i < FXBT_BEAT) {
        if (k == color_now(i, b)) return;
        if (b != XRR_CFX_MINE) mine_from(b);
        xrr_cfx_mine_set(i, k); xrr_cfx_set_bank(XRR_CFX_MINE);
        snprintf(said, cap, "The %s button now plays %s. Saved in MY BANK", COLOR[i], color_name(i, XRR_CFX_MINE));
    } else if (i < FXBT_BANK) {
        int p = i - FXBT_BEAT;
        if (k == beat_now(p)) return;
        for (int q = 0, is[3] = { beat_now(0), beat_now(1), beat_now(2) }; q < 3; q++)       /* another bank was on: MY BANK is what it plays, with this one changed */
            if (q == p || xrr_rrfx_bank() != XRR_RRFX_MINE) { const int to = q == p ? k : is[q]; xrr_cfg_set(PLACE[q].key, to == PLACE[q].own ? "stock" : BEAT[to].word); }
        xrr_rrfx_set_bank(XRR_RRFX_MINE);
        snprintf(said, cap, "%s on the BEAT FX switch now plays %s", PLACE[p].name, BEAT[k].name);
    } else {
        if (k == b || xrr_cfx_set_bank(k)) return;
        bank_name(k, n, sizeof n); snprintf(said, cap, "The COLOR FX buttons now play %s", n);
    }
    xrr_log("FX_PAGE buttons: %s", said);
}
/* ---- SHIFT + a pad: another bank ---- */
static int color_mine(void) { for (int k = 0; k < XRR_CFX_BUTTONS; k++) if (xrr_cfx_mine(k)) return 1; return 0; }
void fx_btn_swaps(struct fx_swap *o)
{
    int b, type, on; memset(o, 0, sizeof *o);
    o->colors = banks(&b) != 0; o->beats = xrr_rrfx_info(&type, &on) >= 0; o->color = (uint8_t)b;
    o->mine = (uint8_t)(color_mine() | xrr_rrfx_mine() << 1); o->beat = (uint8_t)xrr_rrfx_bank();
    for (int c = 0; c < 4; c++) {
        for (int k = 0; k < 4 && o->colors; k++) snprintf(o->name[c][k], sizeof o->name[c][k], "%s", color_name(k, c));
        for (int p = 0; p < 3 && o->beats; p++) snprintf(o->name[4 + c][p], sizeof o->name[0][0], "%s", BEAT[beat_in(c, p)].name);
    }
}
int fx_btn_swap(int pad, char *said, size_t cap)
{
    struct fx_swap s; char n[16]; int col = pad & 3;
    fx_btn_swaps(&s);
    if (pad < 4) {
        if (!s.colors) { snprintf(said, cap, "The COLOR FX buttons have no other banks here (FX and EQ > Color FX banks)"); return -1; }
        int to = col == s.color && s.mine & 1 ? XRR_CFX_MINE : col;
        if (to != s.color && xrr_cfx_set_bank(to)) return -1;
        bank_name(to, n, sizeof n); snprintf(said, cap, "COLOR FX buttons: %s. %s, %s, %s, %s", n, color_name(0, to), color_name(1, to), color_name(2, to), color_name(3, to));
        xrr_log("FX_PAGE SHIFT + pad: COLOR FX buttons %s", n);
        return to == XRR_CFX_MINE ? FXT_BTN : FXT_CFX + 4 * to;
    }
    if (!s.beats) { snprintf(said, cap, "The BEAT FX switch has no banks: rrfx is off"); return -1; }
    if (col == s.beat && s.mine & 2) col = XRR_RRFX_MINE;       /* as the four of the COLOR FX */
    xrr_rrfx_set_bank(col);
    if (!col) snprintf(n, sizeof n, "STOCK"); else if (col == XRR_RRFX_MINE) snprintf(n, sizeof n, "MY BANK"); else snprintf(n, sizeof n, "BANK %d", col + 1);
    snprintf(said, cap, "BEAT FX switch: %s. %s, %s, %s", n, BEAT[beat_now(0)].name, BEAT[beat_now(1)].name, BEAT[beat_now(2)].name);
    xrr_log("FX_PAGE SHIFT + pad: BEAT FX switch %s", n);
    return BEAT[beat_now(0)].tile;
}
void fx_btn_look(struct fx_guest_bank *o, int cur)
{
    int b, type = 0, on = 0, n = banks(&b), beat = xrr_rrfx_info(&type, &on) >= 0, is = fx_color_on(), see = g_at == FXBT_BANK ? g_pick : b; char bank[16];
    memset(o, 0, sizeof *o);
    if (!n && !beat) return;
    snprintf(o->name, sizeof o->name, "BUTTONS");
    for (int k = 0; k < 4; k++) {
        const char *t = g_at == k ? g_pick ? xrr_cfx_choice(g_pick, 1) : COLOR[k] : n ? color_name(k, see) : COLOR[k];
        snprintf(o->tile[k].name, sizeof o->tile[k].name, "%s", t);
        o->tile[k].is = g_at == k ? FXG_ARMED : is && is == fx_color_button(k) ? FXG_ON : FXG_IDLE;
    }
    for (int p = 0; p < 3 && beat; p++) {
        int i = FXBT_BEAT + p; snprintf(o->tile[i].name, sizeof o->tile[i].name, "%s", BEAT[g_at == i ? g_pick : beat_now(p)].name);
        o->tile[i].is = g_at == i ? FXG_ARMED : FXG_IDLE;
    }
    bank_name(see, bank, sizeof bank);
    if (n) { snprintf(o->tile[FXBT_BANK].name, sizeof o->tile[0].name, "%s", bank); o->tile[FXBT_BANK].is = g_at == FXBT_BANK ? FXG_ARMED : FXG_IDLE; }
    o->warn = g_at >= 0;
    if (cur < 0 || cur >= FXB_N) return;
    const char *can = shut() ? "Settings are locked" : "PUSH: change it";
    if (g_at >= 0) snprintf(o->help, sizeof o->help, "TURN: another effect   PUSH: set   BACK: cancel");
    else if (cur < FXBT_BEAT) snprintf(o->help, sizeof o->help, "%s button.   %s", COLOR[cur], can);
    else if (cur < FXBT_BANK) snprintf(o->help, sizeof o->help, "BEAT FX switch at %s.   %s", PLACE[cur - FXBT_BEAT].name, can);
    else snprintf(o->help, sizeof o->help, "Bank of the four COLOR FX buttons.   %s", can);
}
