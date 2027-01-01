/* fx_on.c -- ExtendRR: see fx_on.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player keeps which Color FX is on in one place, the engine, and its own button's second press does no more than
 * setSoundColorFxType(channel, 0). So the page does the same. The four lights look at a record that the player makes new only after a key of
 * its mixer: after a change of ours that is asked for on their own thread, with the next refresh (rr108.h, MXUPD_CODE).
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../colorfx/colorfx.h"
#include "fx_on.h"

typedef int  (*get_fn)(void *dj, int ch);
typedef void (*set_fn)(void *dj, int ch, int type);
typedef uint32_t (*color_fn)(void *dj, int ch);
typedef void (*upd_fn)(void *mixer, int channel, int all);
static int g_lights;                                 /* so many refreshes to go in which the record is made new. Two: a key of the mixer may write it at the same moment */
static int g_known, g_knobs;                         /* the player's calls are as known; and the one for the COLOR knobs, which is only looked at */

static void light(void *mixer, int after)                       /* the LED thread, before the player looks */
{
    int n = __atomic_load_n(&g_lights, __ATOMIC_ACQUIRE);
    if (after || n <= 0 || !mixer) return;
    __atomic_compare_exchange_n(&g_lights, &n, n - 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);      /* another change just now: its own two are still to come */
    for (int ch = 1; ch <= 2; ch++) CALL(upd_fn, A_MX_UPDCHANNEL)(mixer, ch, 1);
}
int fx_color_check(void)
{
    static const struct { uint32_t a, w[4]; } W[] = { CFXTYPE_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w[4];
        if (rrp_peek(W[i].a, w, sizeof w) || memcmp(w, W[i].w, sizeof w)) { xrr_log("FX_PAGE leaves the Color FX alone: 0x%x is not stock", W[i].a); return 0; }
    }
    static const struct { uint32_t a, w[4]; } K[] = { CFXCOLOR_CODE };
    g_knobs = 1;
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) { uint32_t w[4]; unsigned n = K[i].w[3] ? 16 : 12; if (rrp_peek(K[i].a, w, n) || memcmp(w, K[i].w, n)) g_knobs = 0; }
    if (!g_knobs) xrr_log("FX_PAGE does not show the COLOR knobs: their call is not stock");
    static const struct { uint32_t a, w[4]; } L[] = { MXUPD_CODE };
    int lit = 1;
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) { uint32_t w[4]; if (rrp_peek(L[i].a, w, sizeof w) || memcmp(w, L[i].w, sizeof w)) lit = 0; }
    if (lit && !xrr_leds_install()) xrr_led_around(light); else xrr_log("FX_PAGE leaves the lights of the COLOR FX buttons alone: they are not stock");
    return g_known = 1;
}
int fx_color_knob(int ch, int *at)
{
    void *dj = g_knobs ? xrr_dj() : NULL; float v; uint32_t w;
    *at = 0;
    if (!dj || ch < 0 || ch > 1) return 0;
    w = CALL(color_fn, A_DJ_GETCFXCOLOR)(dj, ch); memcpy(&v, &w, 4);
    if (!(v >= 0.f && v <= 1.f)) return 0;
    *at = (int)(v * 200.f + .5f) - 100;
    if (*at > -3 && *at < 3) *at = 0;
    return 1;
}
int fx_color_on(void)
{
    void *dj = g_known ? xrr_dj() : NULL; int t = 0;
    for (int ch = 0; dj && ch < 2 && !t; ch++) t = CALL(get_fn, A_DJ_GETCFXTYPE)(dj, ch);
    return t > 0 && t < 5 ? t : 0;
}
void fx_color_set(int type)
{
    void *dj = g_known ? xrr_dj() : NULL;
    if (!dj || type < 0 || type > 4) return;
    for (int ch = 0; ch < 2; ch++) CALL(set_fn, A_DJ_SETCFXTYPE)(dj, ch, type);
    __atomic_store_n(&g_lights, 2, __ATOMIC_RELEASE);
    xrr_log(type ? "FX_PAGE Color FX %d" : "FX_PAGE Color FX off", type);
}
void fx_color_off(void) { if (fx_color_on()) fx_color_set(0); }
int fx_color_button(int i) { static const int8_t T[4] = { 3, 4, 2, 1 }; return i >= 0 && i < 4 ? T[i] : 0; }
static const char *const OWN[5] = { "", "FILTER", "NOISE", "DUB ECHO", "PITCH" };      /* the player's, by its number */
void fx_color_name(int type, char *o, size_t cap)
{
    static const int8_t BUTTON[5] = { 0, 3, 2, 0, 1 };                   /* the order of xrr_cfx_bank_fx */
    const char *fx[XRR_CFX_BUTTONS] = { NULL }; int bank = 0, banks, on = 0;
    if (type < 0 || type > 4) type = 0;
    if (type && !xrr_cfx_info(&bank, &banks, &on) && on) xrr_cfx_bank_fx(bank, fx);
    snprintf(o, cap, "%s", type && fx[BUTTON[type]] ? fx[BUTTON[type]] : OWN[type]);
}
int fx_color_all(char name[][14], int *on)
{
    int bank = 0, banks = 0, ours = 0, is = fx_color_on();
    *on = 0;
    if (!g_known) return 0;
    if (xrr_cfx_info(&bank, &banks, &ours) || !ours) bank = banks = ours = 0;
    int n = banks ? 16 : 4;
    for (int k = 0; k < n; k++) {
        const char *fx[XRR_CFX_BUTTONS] = { NULL }; int t = fx_color_button(k & 3);
        if (ours) xrr_cfx_bank_fx(k >> 2, fx);
        snprintf(name[k], 14, "%s", fx[k & 3] ? fx[k & 3] : OWN[t]);
        if (is == t && k >> 2 == bank) *on = k + 1;
    }
    if (ours && is && bank == XRR_CFX_MINE) {        /* MY BANK is made of the others: the tile with that name */
        char me[14]; fx_color_name(is, me, sizeof me);
        for (int k = 0; k < n && !*on; k++) if (!strcmp(name[k], me)) *on = k + 1;
    }
    return n;
}
static int g_away;                                   /* page thread: 1 + the bank that is there for a while instead of MY BANK */
int fx_color_go(int k)
{
    int bank, banks, ours, to = k >> 2, t;
    if (k < 0 || k > 15) return 0;
    t = fx_color_button(k & 3);
    if (!xrr_cfx_info(&bank, &banks, &ours) && ours && banks && bank != to) {
        if (bank == XRR_CFX_MINE) {
            const char *want[XRR_CFX_BUTTONS] = { NULL }, *mine[XRR_CFX_BUTTONS] = { NULL };
            xrr_cfx_bank_fx(to, want); xrr_cfx_bank_fx(bank, mine);
            const char *w = want[k & 3] ? want[k & 3] : OWN[t];
            for (int i = 0; i < XRR_CFX_BUTTONS; i++) if (!strcmp(mine[i] ? mine[i] : OWN[fx_color_button(i)], w)) { t = fx_color_button(i); fx_color_set(t); return t; }
        }
        fx_color_off(); xrr_cfx_set_bank(to);        /* off first: else the one that is on becomes another one for a moment */
        g_away = bank == XRR_CFX_MINE || g_away ? to + 1 : 0;
    }
    fx_color_set(t);
    return t;
}
void fx_color_home(void)
{
    int bank, banks, ours;
    if (!g_away) return;
    if (xrr_cfx_info(&bank, &banks, &ours) || !ours || bank + 1 != g_away) { g_away = 0; return; }      /* somebody has chosen another one meanwhile: that counts */
    if (!fx_color_on()) { g_away = 0; xrr_cfx_set_bank(XRR_CFX_MINE); }
}
