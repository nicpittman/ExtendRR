/* sleep_deep.c -- ExtendRR: the lights and picture work of ExtendRR sleep.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No thread is suspended. The light thread asks every part of the player and
 * every module of ours what its lamps are, and hands the list on in one call
 * (LEDSTAT_UPDATE_SITE). While they are to be out each lamp of that list is dark,
 * but REC, the player's WAKE UP button, which is lit. Lamps that the player
 * forces, as for its cautions, stay as they are. The list is made anew every
 * round, so after sleep all of them are what they were.
 */
#include "sleep_deep.h"
#include "../../platform/display.h"

static int g_hook;                               /* 1 = in, -1 = refused, until power off */

#define LEASE_MS 3000                            /* should the poll thread stand, nobody is left in the dark */
static int g_dark; static long g_said;           /* any thread. said: when it was last wanted, 0 = a touch since */

int xrr_sleep_dark(void)
{
    const long at = __atomic_load_n(&g_said, __ATOMIC_ACQUIRE);
    return __atomic_load_n(&g_dark, __ATOMIC_ACQUIRE) && at && xrr_now_ms() - at < LEASE_MS;
}
void xrr_sleep_lamps_keep(int on) { __atomic_store_n(&g_said, on ? xrr_now_ms() | 1 : 0, __ATOMIC_RELEASE); }

static void all_dark(void *ls)
{
    char *r = (char *)(uintptr_t)U32(ls, 8);
    const unsigned n = *(volatile uint16_t *)((char *)ls + 4);
    for (unsigned i = 0; r && i < n && i < LEDSTAT_MAX_RECS; i++, r += 44) {
        if (U32(r, 0) == LED_REC || U8(r, 24)) continue;
        I32(r, 8) = 0; I32(r, 12) = 0; I32(r, 16) = 0; I32(r, 28) = 0; I32(r, 32) = 0;
    }
}
static void h_update(void *to, void *ls)
{
    if (ls && xrr_sleep_dark()) all_dark(ls);
    CALL(void (*)(void *, void *), LEDSTAT_UPDATE_FN)(to, ls);
}
int xrr_sleep_lamps(int on)
{
    if (on && !g_hook) g_hook = xrr_call_hook_plain(LEDSTAT_UPDATE_SITE, LEDSTAT_UPDATE_FN, (void *)h_update) ? -1 : 1;
    if (on && g_hook < 0) return -1;
    if (on) xrr_sleep_lamps_keep(1);
    if (__atomic_exchange_n(&g_dark, on, __ATOMIC_ACQ_REL) == on) return 0;
    if (!xrr_leds_install()) xrr_led_set(LED_REC, on ? XRR_LED_ON : XRR_LED_STOCK, 0, 0);      /* refused: REC stays as the player has it */
    return 0;
}
int xrr_sleep_lights(int on)
{
    if (xrr_sleep_lamps(on)) return -1;
    rrp_fb1_sleep(on);
    return 0;
}
