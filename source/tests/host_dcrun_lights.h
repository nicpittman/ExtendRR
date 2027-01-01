/* host_dcrun_lights.h -- ExtendRR: decks 3 and 4 beside each other: every light of a side shows the deck that the side works, and QUANTIZE is that of
 * the real deck of the side, for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "SYNC flashed weird", and QUANTIZE on decks 3 and 4 is that of decks 1 and 2.
 */
static int same_(int ch, const char *t) { return UNTIL(!strcmp(deck_l(ch), t)); }
#define BOTH(t, msg) do { const int a_ = same_(1, t), b_ = same_(2, t); char l_[2][16], m_[220]; snprintf(l_[0], 16, "%s", deck_l(1)); snprintf(l_[1], 16, "%s", deck_l(2)); snprintf(m_, sizeof m_, "%s (%s, %s)", msg, l_[0], l_[1]); CHECK(a_ && b_, m_); } while (0)
static const struct cdjv_deck *seen_(int x) { static struct dc_seen e; polls(60); dc_seen_get(&e); return x ? &e.k4 : &e.k; }
static void side_lights(void)
{
    char m[200];
    t_four = 0; t_micoff = 1; t_riser = 0; t_vinyl = 0; from_zero("mix", "fader 1"); set_decks(4); xrr_deckc_show(4); WANT(LK(DS.ours) == 2, "LS0 (4 decks)");
    TAPS_TO(4); if (xrr_deckc_side(0) != 3) { TAPS_TO(3); TAPS_TO(4); } BOTH("00000000", "LS1 both sides on decks 3 and 4, no song on either: dark");
    CHECK(song_11(0) && song_11(1), "LS1 (a song on each)"); BOTH("*1100110", "LS2 both stand at their cue points: PLAY flashes, CUE and SYNC are on, MASTER is dark");
    /* PLAY: SYNC does not flash on its way to the beat */
    t_snap = 8; for (int c = 0; c < 2; c++) {
        int flashed = 0, n = 0; key(RRP_KEY_PLAY, c); for (; n < 150; n++) { polls(20); lights(c + 1); flashed += l_st[LED_SYNC] == 2; }
        snprintf(m, sizeof m, "LS3 PLAY %d: SYNC is steady from the press on, also while it waits for its beat (%d of %d looks flashing)", c + 1, flashed, n); CHECK(!flashed, m);
    }
    BOTH("11100110", "LS3 they play, in sync with deck 1");
    { int flashed = 0; sync_key(1); polls(60); sync_key(0); polls(60); for (int n = 0; n < 60; n++) { polls(20); lights(1); flashed += l_st[LED_SYNC] == 2; } CHECK(!flashed, "LS3 SYNC off and on again: no flash either"); if (strcmp(deck_l(1), "11100110")) { sync_key(1); polls(60); sync_key(0); } }
    for (int c = 0; c < 2; c++) { key(RRP_KEY_BEATLOOP, c); key(RRP_KEY_PAD1 + 1, c); } BOTH("11100**1", "LS4 a loop on each: LOOP IN and OUT flash, RELOOP is on");
    { lights(1); int a = l_st[LED_BEATLOOP] == 1 && !l_st[LED_HOTCUE]; lights(2); CHECK(a && l_st[LED_BEATLOOP] == 1 && !l_st[LED_HOTCUE], "LS4 the pads of both sides say BEAT LOOP"); }
    key(RRP_KEY_RELOOP, 0); key(RRP_KEY_RELOOP, 1); BOTH("11100111", "LS4 out of it");
    key(RRP_KEY_HOTCUE, 1); polls(60); { lights(1); int a = l_st[LED_BEATLOOP] == 1; lights(2); CHECK(a && l_st[LED_HOTCUE] == 1 && !l_st[LED_BEATLOOP], "LS4 HOT CUE on the right: the pads of that side alone"); }
    key(RRP_KEY_MASTERTEMPO, 1); polls(80); { deck_l(1); int a = l_st[LED_MASTERTEMPO]; deck_l(2); CHECK(a == LK((int)D.in.mt) && l_st[LED_MASTERTEMPO] == LK4((int)D.in.mt) && seen_(1)->master_tempo == LK4((int)D.in.mt) && seen_(0)->master_tempo == LK((int)D.in.mt), "LS5 MASTER TEMPO: the light and the sign MT of each deck are its own"); }
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(!strcmp(deck_l(2), "--------") && t_lamp2 == XRR_LED_STOCK && strcmp(deck_l(1), "--------"), "LS6 VINYL 2: every light of the right side is deck 2's, the left side stays deck 3's");
    key(RRP_KEY_VINYL, 1); polls(60); lights(2); CHECK(deck_l(2)[0] == '1' && l_st[LED_VINYL] == 2, "LS6 again: deck 4's, and VINYL flashes slowly");
    key(RRP_KEY_PLAY, 0); key(RRP_KEY_PLAY, 1); polls(60); key(RRP_KEY_CUE, 0); key(RRP_KEY_CUE, 1); polls(80); { char a = deck_l(1)[1], b = deck_l(2)[1]; CHECK(a == '1' && b == '1' && deck_l(1)[0] == '*' && deck_l(2)[0] == '*', "LS7 stopped and set: PLAY flashes, CUE is on"); }
    /* QUANTIZE: deck 3 has that of deck 1, deck 4 that of deck 2, at every press */
    t_snaps[0] = 8; t_snaps[1] = 0; { int q3 = seen_(0)->quantize, q4 = seen_(1)->quantize, h = seen_(1)->have; CHECK(q3 && !q4 && h & CDJV_QUANTIZE, "QU1 QUANTIZE is on at deck 1 and off at deck 2: deck 3 has the sign Q, deck 4 has not"); }
    CHECK(seen_(0)->range == 10 && seen_(1)->range == 16 && seen_(1)->have & CDJV_RANGE, "QU1 and each has the range of the slider of its side");
    polls(333); key(RRP_KEY_PLAY, 0); polls(20); { int three = LK((int)D.own); key(RRP_KEY_CUE, 0); polls(60); key(RRP_KEY_PLAY, 1); polls(20); int four = LK4((int)D.own); key(RRP_KEY_CUE, 1); polls(60); CHECK(three == SY_ON && four == SY_START, "QU2 PLAY on deck 3 goes onto the beat with SYNC, on deck 4 it starts where the hand is, without"); }
    t_snaps[0] = 0; t_snaps[1] = 8; polls(333); key(RRP_KEY_PLAY, 0); polls(20); { int three = LK((int)D.own); key(RRP_KEY_CUE, 0); polls(60); key(RRP_KEY_PLAY, 1); polls(20); int four = LK4((int)D.own); key(RRP_KEY_CUE, 1); polls(60); CHECK(three == SY_START && four == SY_ON, "QU3 changed at the real decks while the songs are there: the other way round with the next press"); }
    CHECK(!seen_(0)->quantize && seen_(1)->quantize, "QU3 and so the signs");
    t_snaps[0] = t_snaps[1] = -1; set_decks(3); set_fader("left"); cross(500);
}
