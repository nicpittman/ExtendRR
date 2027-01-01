/* smp_led.c -- ExtendRR: the lights of a deck whose pads are samples.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All four pad mode buttons lit: the player never lights more than one, and stems two. A pad with a sound is lit, orange, and green
 * while it sounds, like its tile, where the player takes a colour for it (CODE; nobody has seen it on a unit yet). So that it can be
 * told without colours too it flashes while its sound is there, slowly while it waits for the beat; a pad without a sound is dark.
 *
 * On top of whatever else is on the player's LED round (stems, beat jump pages, pad lights), which stays as it is underneath: without
 * samples on the pads the call is only passed on.
 */
#include "../../core/xrr.h"
#include "../stems/stemctl.h"
#include "smp_int.h"
#include "catch.h"

#define SETTLE 8                          /* polls: the other users of the slot have had their turn */
#define ORANGE 0xff6000
#define GREEN  0x28ff50                   /* it sounds, as on the FX page (beatx/fx_pads.c) */
typedef void (*fn_led)(void *player, void *ls);
static volatile fn_led g_next;            /* what the slot held */

static void show(void *player, void *ls)
{
    unsigned ch = *((volatile uint8_t *)player + UIP_CH), s = smp_sounding(); long t = xrr_now_ms();
    if (*(volatile uint32_t *)player != UIP_VTBL || ch < 1 || ch > 2 || !xrr_samples_pads((int)ch - 1)) return;
    for (unsigned id = LED_HOTCUE; id <= LED_BEATJUMP; id++) sct_led(ls, id, ch, 1, 0, 0);
    for (unsigned n = 0; n < 4; n++) {
        unsigned p = 4 * (ch - 1) + n;
        int lit = smp_st((int)p) == SMP_GOOD && !(s >> p & 1 ? t / 80 % 2 : s & SMP_WAITS(p) ? t / 200 % 2 : 0), loop = ctc_lit ? ctc_lit((int)p, t) : -1;
        int sounds = s >> p & 1;
        if (loop >= 0) lit = loop, sounds = ctc_plays && ctc_plays((int)p);
        sct_led(ls, LED_PAD1 + n, ch, lit, 0, sounds ? GREEN : ORANGE);
    }
}
static void h_smp(void *player, void *ls)
{
    g_next(player, ls);
    if (player && ls) show(player, ls);
}
void smp_led_poll(void)
{
    static int polls; uint32_t was;
    if (polls > SETTLE || ++polls <= SETTLE) return;
    was = *(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED; g_next = (fn_led)(uintptr_t)was;
    xrr_patch p = { UIP_SLOT_LED, was, (void *)h_smp, "ui::Player::checkLedStat (sample pad)" };
    if (!was || xrr_patch_all(&p, 1)) xrr_log("SAMPLES no lights: the LED slot could not be patched. The pads and the sign work");
}
