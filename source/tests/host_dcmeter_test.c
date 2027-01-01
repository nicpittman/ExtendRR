/* host_dcmeter_test.c -- ExtendRR: the level lights of a channel while its side works Deck 3 or 4 (src/mods/deckc/dc_meter.c), on the build
 * machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/mods/deckc/deckc_int.h"
#include "../src/platform/peek.h"
#include "../src/mods/deckc/dc_meter.c"

struct deckc dc_decks[DC_OURS] = { { .n = 0, .trim = 1 }, { .n = 1, .trim = 1 } }; struct deckc *dc_in_work = &dc_decks[0];
static int t_mode = DC_MIX, t_other; int dc_mode_now(void) { return t_mode; }
static int t_fns; void xrr_led_around(void (*fn)(void *, int)) { t_fns += fn != NULL; }
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const struct { uint32_t a, w[4]; } W[] = { MXLEVEL_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i].a == a) { memcpy(o, W[i].w, n); if (t_other) *(uint32_t *)o ^= 1; return 0; }
    return -1;
}
/* the player's record: level, held peak and two words that are not the lights' */
static int32_t rec[8]; static const int32_t STOCK[8] = { 3, 9, 77, 78, -12, -4, 87, 88 };
static int looks(int a, int b)                   /* what the player sees between the two calls; then its record is as before */
{
    memcpy(rec, STOCK, sizeof rec); dc_meter_lend(rec, 0);
    const int ok = rec[0] == (a == DC_METER_NOT ? 3 : a) && rec[1] == (a == DC_METER_NOT ? 9 : a) && rec[4] == (b == DC_METER_NOT ? -12 : b) && rec[5] == (b == DC_METER_NOT ? -4 : b) && rec[2] == 77 && rec[7] == 88;
    dc_meter_lend(rec, 1); return ok && !memcmp(rec, STOCK, sizeof rec);
}
static void deck(int x, int ours, int state, float peak, float trim) { dc_in_work = &dc_decks[x]; dc_in_work->x.state = state; dc_in_work->x.peak = peak; dc_in_work->trim = trim; dc_meter_look(ours); }
int main(void)
{
    CHECK(dc_meter_db(1.f) == 21 && dc_meter_db(.5f) == 14 && dc_meter_db(.1f) == 1 && dc_meter_db(0.f) == -60 && dc_meter_db(8.f) == 24, "the player's scale: full is 21, half is 6 dB less, silence is dark, too loud stays in its table");
    CHECK(looks(DC_METER_NOT, DC_METER_NOT), "the hands are on decks 1 and 2: the lights are the player's");
    deck(0, 1, XD_PLAYING, 1.f, 1.f); CHECK(looks(21, DC_METER_NOT), "VINYL on the left: channel 1 shows Deck 3, channel 2 is untouched, and the player's numbers come back");
    deck(0, 1, XD_PLAYING, 1.f, .5f); CHECK(looks(14, DC_METER_NOT), "its TRIM counts");
    deck(1, 1, XD_PLAYING, .1f, 1.f); CHECK(looks(14, 1), "both sides: Deck 3 and Deck 4, each on its own channel");
    deck(0, 1, XD_READY, 1.f, 1.f); CHECK(looks(-60, 1), "Deck 3 is paused: dark, not deck 1's level");
    deck(0, 0, XD_PLAYING, 1.f, 1.f); deck(1, 0, XD_PLAYING, 1.f, 1.f); CHECK(looks(DC_METER_NOT, DC_METER_NOT), "back on decks 1 and 2: the player's again");
    deck(0, 1, XD_PLAYING, 1.f, 1.f); t_mode = DC_OFF; CHECK(looks(DC_METER_NOT, DC_METER_NOT), "extra decks off: the player's, whatever was left over"); t_mode = DC_MIX;
    memcpy(rec, STOCK, sizeof rec); dc_meter_lend(rec, 1); CHECK(!memcmp(rec, STOCK, sizeof rec), "an end without a beginning writes nothing");
    t_other = 1; dc_meter_in(); CHECK(!t_fns, "another firmware: nothing is hooked"); t_other = 0; dc_meter_in(); CHECK(!t_fns, "and it is not tried again");
    RESULT();
}
