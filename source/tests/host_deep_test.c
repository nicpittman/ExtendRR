/* host_deep_test.c -- ExtendRR: the lamps of the second sleep stage.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A list as the player makes one each round (rr108.h, LEDSTAT_*), not panel hardware: asleep, all lamps in it are dark but REC and
 * what the player forces; awake, not one byte is touched. Refused, nothing is changed and the black screen stays as it is.
 */
#include "host.h"
static int t_refuse, t_hooks, t_mode = -1, t_dark, t_no_leds; static uint32_t t_site, t_fn; static void *t_hook;
int xrr_leds_install(void) { return t_no_leds ? -1 : 0; }
void xrr_led_set(unsigned id, int mode, int period, long for_ms) { (void)period; (void)for_ms; if (id == LED_REC) t_mode = mode; }
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { t_hooks++; if (t_refuse) return -1; t_site = site; t_fn = callee; t_hook = fn; return 0; }
void rrp_fb1_sleep(int on) { t_dark = on; } int rrp_fb1_asleep(void) { return t_dark; }
#include "../src/mods/sleep/sleep_deep.c"
static union { uint32_t w[5]; uint16_t h[10]; } t_ls; static uint32_t t_rec[LEDSTAT_MAX_RECS + 1][11], t_was[LEDSTAT_MAX_RECS + 1][11];
static void round_of(int n) { memset(t_rec, 0, sizeof t_rec); for (int i = 0; i <= (int)LEDSTAT_MAX_RECS; i++) { t_rec[i][0] = (uint32_t)i + 1; t_rec[i][4] = 1 + (i & 1); t_rec[i][7] = 250; } t_ls.h[2] = (uint16_t)n; t_ls.w[2] = (uint32_t)(uintptr_t)t_rec; memcpy(t_was, t_rec, sizeof t_rec); }
int main(void)
{
    CHECK(!xrr_sleep_dark() && !xrr_sleep_lights(0) && !xrr_sleep_dark() && !t_hooks, "DL0 never asleep: nothing of the player's is changed");
    CHECK(!xrr_sleep_lights(1) && xrr_sleep_dark() && t_hooks == 1 && t_site == LEDSTAT_UPDATE_SITE && t_fn == LEDSTAT_UPDATE_FN && t_hook == (void *)h_update && t_mode == XRR_LED_ON, "DL1 asleep: one checked call is ours, and REC is lit");
    if ((uintptr_t)t_rec >> 32) printf("     64 bit: the list itself is checked on Linux\n");
    else {
        round_of(58); t_rec[7][6] = t_was[7][6] = 1; all_dark(&t_ls); int dark = 1; for (int i = 0; i < 58; i++) dark &= i == 7 || t_rec[i][0] == LED_REC ? !memcmp(t_rec[i], t_was[i], 44) : !t_rec[i][4] && !t_rec[i][7] && t_rec[i][0] == t_was[i][0];
        CHECK(dark, "DL2 each lamp is dark, REC and the one the player forces are as they were"); CHECK(!memcmp(t_rec[58], t_was[58], 44), "DL3 nothing behind the end of the list");
        round_of(60000); all_dark(&t_ls); CHECK(!memcmp(t_rec[LEDSTAT_MAX_RECS], t_was[LEDSTAT_MAX_RECS], 44), "DL4 a count that cannot be: no further than the list can be long");
        round_of(58); t_ls.w[2] = 0; all_dark(&t_ls); CHECK(!memcmp(t_rec, t_was, sizeof t_rec), "DL5 no list: nothing");
    }
    CHECK(!xrr_sleep_lights(0) && !xrr_sleep_dark() && t_mode == XRR_LED_STOCK, "DL6 awake: REC is the player's again"); CHECK(!xrr_sleep_lights(1) && t_hooks == 1, "DL7 asleep again: the call is changed once");
    CHECK(!xrr_sleep_lights(0) && !xrr_sleep_lamps(1) && xrr_sleep_dark() && !t_dark && t_mode == XRR_LED_ON, "DL7b the lamps alone: out, and the pictures go on"); CHECK(!xrr_sleep_lamps(0) && !xrr_sleep_dark() && t_mode == XRR_LED_STOCK, "DL7c and back");
    xrr_sleep_lamps(1); xrr_sleep_lamps_keep(0); CHECK(!xrr_sleep_dark(), "DL7d a touch: lit at once, before the poll thread has looked"); xrr_sleep_lamps_keep(1); later(2900); int still_ = xrr_sleep_dark(); later(200); CHECK(still_ && !xrr_sleep_dark(), "DL7e nobody says it again for 3 s: they come back by themselves"); xrr_sleep_lamps(0);
    t_no_leds = 1; t_mode = -1; CHECK(!xrr_sleep_lights(1) && xrr_sleep_dark() && t_mode == -1, "DL8 the mixer's lamps are not the known ones: dark all the same, REC as the player has it");
    xrr_sleep_lights(0); g_hook = 0; g_dark = 0; t_refuse = 1; t_hooks = 0; CHECK(xrr_sleep_lights(1) == -1 && !xrr_sleep_dark(), "DL9 the call is another one: refused, the lamps stay on"); CHECK(xrr_sleep_lights(1) == -1 && t_hooks == 1, "DL10 and it does not try again");
    RESULT();
}
