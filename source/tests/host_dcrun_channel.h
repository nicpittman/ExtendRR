/* host_dcrun_channel.h -- ExtendRR: decks 3 and 4 on the fader and knobs of their own sides (deckc_fader = fader 1, as delivered), for
 * tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With 4 decks VINYL takes the side over, and that side's own fader and EQ work the deck. What must hold: decks 1 and 2 keep what they
 * had to the bit while nothing of theirs is moved, no level jumps when a side changes hands, and the screen names what stands elsewhere.
 */
static int as_was_(int d) { static const float V[HOLD_N] = { .38f, .5f, .5f, .5f, 1.f }; int n = 1; for (int i = 0; i < HOLD_N; i++) n &= hold_bits(has(d, i)) == hold_bits(V[i]); return n; }          /* the same bits, not nearly */
static int all_(int d, int s) { int n = 1; for (int i = 0; i < HOLD_N; i++) n &= xrr_hold_state(d, i) == s; return n; }
static int loose_(int d) { return !all_(d, HOLD_HELD) && xrr_hold_state(d, HOLD_FADER) != HOLD_WAIT; }
static float fader_of(int x) { E_IN; float v = X_[x].fader; E_OUT; return v; }
static float vol_of(int x) { E_IN; float v = X_[x].vol; E_OUT; return v; }
static int jumps_of(void) { E_IN; int n = X.jumps + X4.jumps; E_OUT; return n; }
static const struct desk_move *edit(const struct desk *k, int what) { for (int i = 0; i < k->set.n; i++) if (k->set.m[i].what == what && !k->set.m[i].done) return &k->set.m[i]; return NULL; }
static void hold2(void) { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SYNC, 2, RRP_OP_DOWN, b); UNTIL(!LK4(D.h.sync_at)); polls(60); t_key(RRP_KEY_SYNC, 2, RRP_OP_UP, b); }
static void held2(void) { hold2(); if (LK4(D.h.give_until)) hold2(); }          /* it asks first */
static void channels(void)
{
    int n; float f, g; struct desk *k;
    t_four = 0; t_micoff = 1; t_riser = 0; t_vinyl = 0; t_nknob[0] = t_nknob[1] = 0; t_knob[0] = t_knob[1] = .5f;
    from_zero("mix", ""); CHECK(LK(DS.fader) == DC_F_ONE && all_(0, HOLD_PASS) && all_(1, HOLD_PASS), "DH1 nothing set, 3 decks: the channel of its side; with the hands on decks 1 and 2 nothing is taken");
    set_fader("something"); polls(60); CHECK(LK(DS.fader) == DC_F_ONE, "DH1 a word nobody knows: the same"); set_fader("fader 1");
    set_decks(4); WANT(LK(DS.ours) == 2, "DH1 (4 decks)"); CHECK(LK(DS.fader) == DC_F_ONE && !t_lent && all_(1, HOLD_PASS), "DH1 4 decks: each its own side, and FX EQ and RISER keep their knobs");
    CHECK(song_on(0) && song_on(1) && all_(0, HOLD_HELD) && all_(1, HOLD_HELD) && as_was_(0) && as_was_(1), "DH2 a song on each: both sides are theirs, decks 1 and 2 keep what they had");
    key(RRP_KEY_PLAY, 0); key(RRP_KEY_PLAY, 1); polls(200); CHECK(st_of(0) == XD_PLAYING && st_of(1) == XD_PLAYING && !room_has(0) && !room_has(1), "DH2 both play, and nobody in the room hears them");
    moves_(1, HOLD_FADER, .6f); CHECK(!room_has(1) && !strcmp(line(), "First: FADER 2 all the way down") , "DH3 FADER 2 stood at the top for deck 2: no sound yet, and the line says that it has to be down once");
    k = desk4(); { const struct desk_move *m = edit(k, DM_FADER); CHECK(k->side == 2 && k->set.deck == 4 && m && !m->up && !strcmp(m->to, "DOWN") && k->d[3].fader.pick == 1, "DH3 and the picture has its box: DECK 4, FADER, down"); }
    moves_(1, HOLD_FADER, 0.f); moves_(1, HOLD_FADER, .7f); CHECK(room_has(1) && near(fader_of(1), lh_volume(.7f)) && !room_has(0) && as_was_(0) && as_was_(1), "DH3 down and up: the room hears deck 4, and nothing else changes");
    moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .5f); f = fader_of(1); CHECK(room_has(0) && near(fader_of(0), lh_volume(.5f)) && fader_of(1) == f && as_was_(0) && as_was_(1), "DH3 FADER 1 the same for deck 3");
    moves_(1, HOLD_LOW, .1f); moves_(1, HOLD_MID, .3f); moves_(1, HOLD_HI, .8f); CHECK(near(t_eqs[1][0], dc_eq_gain(.1f)) && near(t_eqs[1][1], dc_eq_gain(.3f)) && near(t_eqs[1][2], dc_eq_gain(.8f)) && t_eq[0] == 1.f && t_eq[1] == 1.f && t_eq[2] == 1.f, "DH4 LOW 2, MID 2, HI 2: deck 4's alone");
    g = vol_of(1); moves_(1, HOLD_TRIM, .45f); CHECK(vol_of(1) == g && !strcmp(line(), "TRIM 2: first right to the middle"), "DH4 TRIM 2 stood left of the middle: nothing yet, and which way"); moves_(1, HOLD_TRIM, .7f); CHECK(near(vol_of(1), g * dc_eq_gain(.7f)) && as_was_(1) && as_was_(0), "DH4 over the middle: it is deck 4's");
    { const float a = fader_of(0), b = fader_of(1), e = t_eqs[1][0]; slow(0, 0.f); slow(1, 0.f); slow(1, 1.f); CHECK(fader_of(0) == a && fader_of(1) == b && t_eqs[1][0] == e && t_eq[0] == 1.f && t_eq[2] == 1.f, "DH4 MIC EQ does nothing to either"); slow(0, .5f); slow(1, .5f); }
    /* one side changes hands, the other one does not notice */
    n = jumps_of(); f = fader_of(1); g = vol_of(1); const float low = t_eqs[1][0];
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(1) == 2 && xrr_deckc_side(0) == 3 && as_was_(1) && fader_of(1) == f && vol_of(1) == g && t_eqs[1][0] == low && room_has(1), "DH5 VINYL 2: the right side is deck 2's again, and both sound on as they were");
    CHECK(xrr_hold_state(1, HOLD_FADER) == HOLD_WAIT && all_(0, HOLD_HELD), "DH5 FADER 2 stands at 700, deck 2 has 1000: it waits; the left side stays deck 3's");
    k = desk4(); { const struct desk_move *m = edit(k, DM_FADER); CHECK(k->right == 2 && k->left == 3 && k->side == 2 && desk_in_hand(k) == 2 && k->set.deck == 2 && m && m->up && !strcmp(m->to, "100 %") && k->back_2[HOLD_FADER].pick == 1 && !k->back[HOLD_FADER].pick, "DH5 the picture says it of deck 2: FADER, up, to 100 %"); }
    moves_(1, HOLD_FADER, .85f); CHECK(as_was_(1) && fader_of(1) == f && !strcmp(line(), "FADER 2: first up to where deck 2 has it"), "DH5 moved: the line says which way, and neither deck changes");
    moves_(1, HOLD_FADER, 1.f); CHECK(xrr_hold_state(1, HOLD_FADER) == HOLD_PASS, "DH5 there: it is deck 2's again"); moves_(1, HOLD_FADER, .5f); CHECK(has(1, HOLD_FADER) == .5f && fader_of(1) == f, "DH5 and works it; deck 4 stays where it was");
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(1) == 4 && all_(1, HOLD_HELD) && LK4(lh_waits(&D.st, LH_FADER)) && !LK4(lh_waits(&D.st, LH_LOW)) && fader_of(1) == f, "DH6 VINYL 2 again: deck 4 has 700, the hand is at 500, so that waits; LOW 2 was not moved and has it at once");
    moves_(1, HOLD_FADER, .6f); CHECK(fader_of(1) == f && !strcmp(line(), "FADER 2: first up to where deck 4 has it"), "DH6 on the way: which way, and no sound changes"); moves_(1, HOLD_FADER, .8f); CHECK(near(fader_of(1), lh_volume(.8f)) && has(1, HOLD_FADER) == .5f, "DH6 past it: it has it, deck 2 keeps its 500");
    /* both sides at once */
    f = fader_of(0); g = fader_of(1); { const float a = has(0, HOLD_FADER), b = has(1, HOLD_FADER);
      TAPS_TO(2); int ok = xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 2 && fader_of(0) == f && fader_of(1) == g && has(0, HOLD_FADER) == a && has(1, HOLD_FADER) == b && xrr_hold_state(0, HOLD_FADER) == HOLD_WAIT && xrr_hold_state(1, HOLD_FADER) == HOLD_WAIT;
      CHECK(ok, "DH7 DECK 1/2 as far as deck 2: both sides are decks 1 and 2, all four sound on as they were, both faders wait"); TAPS_TO(4); CHECK(all_(0, HOLD_HELD) && all_(1, HOLD_HELD) && fader_of(0) == f && fader_of(1) == g, "DH7 on to deck 4: decks 3 and 4, each as loud as it was"); }
    CHECK(!t_jumps && jumps_of() == n, "DH7 in all that none of the four decks made a jump");
    CHECK(t_lampis == XRR_LED_ON && t_lamp2 == XRR_LED_ON, "DH8 headphones CUE of both channels: lit for decks 3 and 4"); CHECK(press(RRP_KEY_HPCUE, 2) == 3, "DH8 CUE 2 is deck 4's"); polls(60); CHECK(t_lampis == XRR_LED_ON && t_lamp2 == XRR_LED_DARK && !LK4(D.phones) && LK(D3.phones), "DH8 deck 4 is out of the headphones, and only its lamp is dark"); press(RRP_KEY_HPCUE, 2);
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(t_lamp2 == XRR_LED_STOCK && t_lampis == XRR_LED_ON && !press(RRP_KEY_HPCUE, 2), "DH8 the right side on deck 2: its lamp and button are deck 2's"); key(RRP_KEY_VINYL, 1); polls(60);
    /* VINYL for both sides (deckc_vinyl) */
    t_vinyl = 1; polls(60); key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 2, "DV1 VINYL changes both sides: one press on the right, decks 1 and 2"); key(RRP_KEY_VINYL, 0); polls(60); CHECK(xrr_deckc_side(0) == 3 && xrr_deckc_side(1) == 4, "DV1 one on the left: decks 3 and 4");
    t_vinyl = 0; polls(60); key(RRP_KEY_VINYL, 0); polls(60); CHECK(xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 4, "DV2 this side: only the left one"); t_vinyl = 1; polls(60); key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 2, "DV2 one here and one there, both sides chosen: the other one goes along"); key(RRP_KEY_VINYL, 1); t_vinyl = 0; polls(60);
    CHECK(xrr_deckc_side(0) == 3 && xrr_deckc_side(1) == 4 && st_of(0) == XD_PLAYING && st_of(1) == XD_PLAYING && !t_jumps && jumps_of() == n, "DV2 no song stopped and no level jumped for all that");
    /* a song of deck 4 goes to deck 2: that one needs its own fader. The left side is not concerned */
    moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .5f); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 256, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST); polls(100);
    f = fader_of(1); held2(); CHECK(m_deck == 1 && xrr_hold_state(1, HOLD_FADER) != HOLD_HELD && all_(0, HOLD_HELD) && LK4(D.h.side) == 1 && fader_of(1) == f, "DH12 SYNC 2 held, deck 2 takes the song of deck 4: FADER 2 is deck 2's for that, the left side stays deck 3's, deck 4 is as loud as it was");
    m_st = GV_THERE; polls(100); CHECK(LK4(D.in.first_down) && !strcmp(line(), "FADER 2 down, then up: deck 2 takes over"), "DH12 it is there, and that fader stands elsewhere: down first, and with the names of that side");
    dc_move_off(); dc_lock(1); dc_move_seen(); dc_unlock(); polls(200); CHECK(all_(1, HOLD_HELD) && fader_of(1) == f, "DH12 called off: it is deck 4's again");
    __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 256, __ATOMIC_SEQ_CST); polls(100); g = fader_of(0);
    held2(); CHECK(m_deck == 0 && all_(1, HOLD_HELD) && xrr_hold_state(0, HOLD_FADER) != HOLD_HELD && fader_of(0) == g && fader_of(1) == f, "DH12 deck 1 takes it, and FADER 1 is deck 3's at the moment: that one lets go of it");
    dc_move_off(); dc_lock(1); dc_move_seen(); dc_unlock(); polls(200); m_of = 0; m_st = GV_OFF; CHECK(all_(0, HOLD_HELD) && all_(1, HOLD_HELD), "DH12 (called off)");
    /* 3 decks again: deck 4 goes, and leaves the right side as deck 2 had it */
    f = fader_of(0); { const float b = has(1, HOLD_FADER); set_decks(3); WANT(!t_four, "DH9 3 DECKS: deck 4 goes"); polls(100); CHECK(room_has(0) && fader_of(0) == f && has(1, HOLD_FADER) == b && loose_(1) && all_(0, HOLD_HELD) && t_lamp2 == XRR_LED_STOCK, "DH9 deck 3 plays on, deck 2 as it was, and nothing of its side waits"); }
    /* the choice MIC KNOBS, while the room hears it */
    set_fader("mic knobs"); polls(300); CHECK(LK(DS.fader) == DC_F_KNOBS && xrr_hold_state(0, HOLD_FADER) != HOLD_HELD && !(LK(D3.st.on)) && fader_of(0) <= f, "DH10 MIC KNOBS is chosen while it plays: the left side is deck 1's, and nothing gets louder"); set_fader("fader 1"); polls(300); CHECK(LK(DS.fader) == DC_F_ONE && all_(0, HOLD_HELD) && fader_of(0) <= f, "DH10 and back");
    /* off, with both there */
    set_decks(4); WANT(LK(DS.ours) == 2, "DH11 (4 decks)"); song_on(1); key(RRP_KEY_PLAY, 1); polls(200); moves_(1, HOLD_FADER, 0.f); moves_(1, HOLD_FADER, .7f); CHECK(room_has(1) && all_(1, HOLD_HELD), "DH11 (the room hears deck 4)");
    { const float a = has(0, HOLD_FADER), b = has(1, HOLD_FADER); n = t_jumps; set("off"); CHECK(is_down(6000) && has(0, HOLD_FADER) == a && has(1, HOLD_FADER) == b && loose_(0) && loose_(1) && t_lampis == XRR_LED_STOCK && t_lamp2 == XRR_LED_STOCK, "DH11 OFF: decks 1 and 2 as they were, no control waits on either side");
      sound(100); at_(1, HOLD_FADER, xrr_hold_hand(1, HOLD_FADER) + .05f); sound(2000); CHECK(xrr_hold_state(1, HOLD_FADER) == HOLD_PASS && t_jumps == n, "DH11 the next hand on FADER 2 has it, sliding there"); }
    set_decks(3); set_fader("left"); cross(500);
}
/* EMPTY on both sides, without a mixer seat: the extra decks own their CUE buttons and lamps while their songs play,
 * and each returns to stock independently. No physical LED colour is inferred. */
static void empty_cue_sides(void)
{
    from_zero("mix", "empty"); set_decks(4); WANT(LK(DS.ours) == 2, "DE1 both extra decks for EMPTY"); song_on(0); song_on(1); key(RRP_KEY_PLAY, 0); key(RRP_KEY_PLAY, 1); polls(300);
    CHECK(LK(D3.h.side) == 0 && LK4(D.h.side) == 1 && LK(D3.in.strip) && LK4(D.in.strip) && press(RRP_KEY_HPCUE, 1) == 3 && press(RRP_KEY_HPCUE, 2) == 3, "DE1 EMPTY: CUE 1 follows deck 3 and CUE 2 follows deck 4");
    polls(60); CHECK(t_lampis == XRR_LED_DARK && t_lamp2 == XRR_LED_DARK, "DE1 and both lamps are dark with CUE off");
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(!press(RRP_KEY_HPCUE, 2) && t_lamp2 == XRR_LED_STOCK && t_lampis == XRR_LED_DARK, "DE1 the right side returns to deck 2 alone");
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(press(RRP_KEY_HPCUE, 2) == 3 && t_lamp2 == XRR_LED_DARK, "DE1 deck 4 again: CUE 2 is deck 4's and its lamp stays dark while CUE is off");
    t_mods = 0; is_down(6000); CHECK(t_lampis == XRR_LED_STOCK && t_lamp2 == XRR_LED_STOCK, "DE1 all mods off: both lamps return to stock"); t_mods = 1;
    set_decks(3); set_fader("left"); cross(500);
}
