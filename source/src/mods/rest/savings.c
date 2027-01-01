/* savings.c -- ExtendRR: which of the switches that spare the player work are on, in one line.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each of them works alone (reverb_rest.c, platform/screenrest.c, mods/wave/wave_quick.c) and says in the log what it does. This is for whoever
 * reads a log or a profile: were they on in that set? "refused" = the player's code is not the one we know, so it is off whatever the
 * setting says. Log: SAVINGS.
 */
#include "../../core/xrr.h"
#include "reverb_rest.h"
#include "savings.h"

static int reverb(void) { return xrr_reverb_rest(NULL, NULL); }
/* wave_quick lives in the waveform's hook. The hidden screen rests only under a screen of ours, the waveform is quick only where the player draws it itself */
const struct xrr_saving xrr_saving[] = {
    { "reverb_rest", "reverb_rest", "Pause silent REVERB", "player",   NULL,            NULL,    reverb, "Use the Beat FX REVERB once" },
    { "screen_rest", "screen_rest", "Pause hidden screen", "cdj view", "stock_covered", "on",    NULL,   NULL },
    { "wave_quick",  "wave",        "Quick waveform",      "player",   "*waveform",     "stock", NULL,   NULL },
    { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL }
};

static int refused(const char *module)
{
    for (int i = 0, st; i < xrr_module_count(); i++) { const char *n = xrr_module_state(i, &st); if (n && !strcmp(n, module)) return st < 0; }
    return 1;                                    /* left out */
}
int xrr_saving_there(int i) { return !refused(xrr_saving[i].module); }
int xrr_savings_bit(const char *key) { for (int i = 0; xrr_saving[i].key; i++) if (!strcmp(key, xrr_saving[i].key)) return 1 << i; return 0; }
int xrr_savings_on(void)
{
    int on = 0;
    for (int i = 0; xrr_saving[i].key; i++) on |= xrr_cfg_on(xrr_saving[i].key, 1) << i;
    return on;
}
void xrr_savings_text(char *o, size_t n)
{
    const int on = xrr_savings_on(); size_t at = 0;
    o[0] = 0;
    for (int i = 0; xrr_saving[i].key && at < n; i++)
        at += (size_t)snprintf(o + at, n - at, "%s%s=%s", i ? " " : "", xrr_saving[i].key, refused(xrr_saving[i].module) ? "refused" : on >> i & 1 ? "on" : "off");
}
void xrr_at_ready(void)                          /* that as a line in the log, once at the start */
{
    char t[120];
    xrr_savings_text(t, sizeof t);
    xrr_log("SAVINGS at the start: %s", t);
}
