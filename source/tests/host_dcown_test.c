/* host_dcown_test.c -- ExtendRR: MIC EQ HI and LOW as the controls of decks 3 and 4 (deckc/dc_own.h), the rule alone.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What must never be: a volume that jumps, a deck that becomes audible without its knob having been at the left end, and a knob at its left end
 * with the deck still to be heard.
 */
#include "host.h"
#include "../src/mods/deckc/dc_own.h"
static int is(int decks, int knob, int deck, int what) { const struct own_job j = own_job(decks, knob); return j.deck == deck && j.what == what; }
int main(void)
{
    CHECK(is(2, OWN_HI, 0, OWN_NOTHING) && is(2, OWN_LOW, 0, OWN_NOTHING), "OW1 two decks: neither knob is ours");
    CHECK(is(3, OWN_HI, 3, OWN_VOLUME) && is(3, OWN_LOW, 3, OWN_BASS), "OW1 three: HI is deck 3's volume, LOW its bass");
    CHECK(is(4, OWN_HI, 3, OWN_VOLUME) && is(4, OWN_LOW, 4, OWN_VOLUME), "OW1 four: HI is still deck 3's volume, LOW is deck 4's");
    CHECK(own_knob(3, 3, OWN_BASS) == OWN_LOW && own_knob(4, 3, OWN_BASS) == -1 && own_knob(4, 4, OWN_VOLUME) == OWN_LOW && own_knob(3, 4, OWN_VOLUME) == -1, "OW1 and the other way round");
    struct own_vol o; own_init(&o); int ok = 1; for (float v = .3f; v < 1; v += .05f) { own_turn(&o, v, 1); ok &= o.val == 0; } CHECK(ok && own_waits(&o), "OW2 from where it stands up to the right end: silent");
    own_turn(&o, .01f, 1); CHECK(!own_waits(&o) && o.val == 0, "OW2 the left end: taken, and silent"); own_turn(&o, .3f, 1); CHECK(o.val == .3f, "OW2 up: it has the volume");
    own_shut(&o); CHECK(o.val == 0 && own_waits(&o), "OW3 a new song: silent, and it waits again"); own_turn(&o, 0, 1); own_shut(&o); CHECK(!own_waits(&o), "OW3 unless the knob is at its left end already");
    own_turn(&o, .5f, 1); own_turn(&o, .1f, 0); CHECK(o.val == .5f && own_waits(&o), "OW4 MIC on: the volume stays, the hand has lost it"); own_turn(&o, .3f, 1); CHECK(o.val == .5f, "OW4 off again: nothing jumps"); own_turn(&o, .55f, 1); CHECK(o.val == .55f, "OW4 it passes the value: it has it");
    own_turn(&o, .1f, 0); own_turn(&o, 0, 1); CHECK(o.val == 0 && !own_waits(&o), "OW4 the left end needs no meeting");
    /* whatever the hand and MIC do */
    unsigned r = 11; float was = 0, at = .5f; int loud = 0, stuck = 0, jump = 0, low = 0; own_init(&o);
    for (int i = 0; i < 400000; i++) {
        r = r * 1103515245u + 12345u; const int k = (int)(r >> 16) % 100, ours = (r >> 24) % 8 != 0; was = o.val;
        if (k == 0) { own_shut(&o); if (o.val != 0) loud++; low = o.hand >= 0 && o.hand <= LH_DOWN; continue; }
        at += (float)((int)(r >> 20) % 41 - 20) / 500.f; if (at < 0) at = 0; if (at > 1) at = 1;
        if (ours && at <= LH_DOWN) low = 1;
        own_turn(&o, at, ours);
        if (o.val > 0 && !low) loud++;                      /* heard, and it was never at the left end */
        if (ours && at <= LH_DOWN && o.val > 0) stuck++;    /* at the left end, and still heard */
        if (o.val > was + .1f || (o.val < was - .1f && at > LH_DOWN)) jump++;
        if (!(o.val >= 0 && o.val <= 1)) jump++;
    }
    printf("     %d loud, %d stuck, %d jumps\n", loud, stuck, jump);
    CHECK(!loud, "OW5 400000 moves: never heard without its left end first"); CHECK(!stuck, "OW5 never heard with the knob at its left end"); CHECK(!jump, "OW5 no jump, but into silence");
    RESULT();
}
