/* slip_live.c -- ExtendRR: the rows of the page Deck settings, and the probe, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "slip.h"
#include "../../ask/look.h"

/* brake values offered: Pioneer's ramp steps */
static const int VSA_STEPS[] = { 0, 12, 32, 48, 64, 96, 128, 160, 192, 224, 240, 255 };
#define N_VSA ((int)(sizeof VSA_STEPS / sizeof *VSA_STEPS))
static int vsa_step(int v)
{
    int best = 0;
    for (int i = 1; i < N_VSA; i++) if (abs(VSA_STEPS[i] - v) < abs(VSA_STEPS[best] - v)) best = i;
    return best;
}
/* d27: a brake value as its ramp time */
void menu_vsa_text(int v, char *o, size_t n)
{
    int ms = xrr_vsa_ms(v);
    if (v < 0) snprintf(o, n, "?");
    else if (ms < 0) snprintf(o, n, "%d", v);
    else if (ms < 1000) snprintf(o, n, "%d ms", ms);      /* 0 ms = instant, stock */
    else snprintf(o, n, "%d.%02d s", ms / 1000, (ms % 1000 + 5) / 10 > 99 ? 99 : (ms % 1000 + 5) / 10);
}

static int probe_now(int l) { (void)l; int st[2][3]; return xrr_slip_info(st) < 0 ? -2 : 0; }
static void probe_text(int l, int k, int now, char *out, size_t n)      /* now: per deck, S = slip mode, R = reverse */
{
    int st[2][3];
    (void)l;
    if (!now) snprintf(out, n, "%s", xrr_slip_name(k));
    else if (xrr_slip_info(st) >= 0) snprintf(out, n, "1:%c%c 2:%c%c", st[0][0] == 1 ? 'S' : '-', st[0][2] == 1 ? 'R' : '-', st[1][0] == 1 ? 'S' : '-', st[1][2] == 1 ? 'R' : '-');
}
static int probe_apply(int l, int k) { (void)l; return xrr_slip_action(k); }

static int deck_now(int l)
{
    xrr_deckset d;
    memset(&d, 0, sizeof d);
    if (xrr_deck_info(&d) < 0) return -2;
    return l == LV_KEEP ? d.keep : l == LV_MODE ? d.mode : vsa_step(d.vsa[l - LV_VSA1]);
}
static void keep_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, k > 0 ? "ON" : "OFF"); }
static int keep_apply(int l, int k) { (void)l; return xrr_deck_set_keep(k); }
static void mode_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_brake_mode_name(k)); }
static int mode_apply(int l, int k) { (void)l; return xrr_deck_set_mode(k); }
static void vsa_text(int l, int k, int now, char *out, size_t n)
{
    xrr_deckset d;
    memset(&d, 0, sizeof d);
    if (now) xrr_deck_info(&d);
    menu_vsa_text(now ? d.vsa[l - LV_VSA1] : VSA_STEPS[k], out, n);
}
static int vsa_apply(int l, int k) { return xrr_deck_set_vsa(l - LV_VSA1, VSA_STEPS[k]); }

const live_row xrr_live_slip[] = {
    { .l = LV_KEEP, .now = deck_now, .n = 2, .text = keep_text, .apply = keep_apply },
    { .l = LV_MODE, .now = deck_now, .n = 3, .text = mode_text, .apply = mode_apply },
    { .l = LV_VSA1, .last = LV_VSA2, .now = deck_now, .n = N_VSA, .text = vsa_text, .apply = vsa_apply },
    { .l = LV_PROBE, .now = probe_now, .n = 4, .text = probe_text, .apply = probe_apply },
    { 0 } };
