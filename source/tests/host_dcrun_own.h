/* host_dcrun_own.h -- ExtendRR, a part of host_dcrun_test.c: MIC EQ HI and LOW as deck 3's volume and bass (dc_own.h), with deckc_fader = mic knobs, and
 * all of deck C's program around them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rule by itself is tested in host_dcown_test.c. Here: that nothing of deck 1 is touched, that nothing gets into the room by accident, that MIC
 * on ends it at once, who else waits for these knobs, and what is left if they cannot be had.
 */
static volatile int t_four; int xrr_deck4_on(void) { return t_four; }
static int g_knobs_no; int xrr_mic_knobs_in(void) { return g_knobs_no ? -1 : 0; }
static void slow(int high, float to) { float a = t_knob[high]; for (int k = 1; k <= 8; k++) turn(high, a + (to - a) * (float)k / 8.f); }
static void hi_up(float v) { slow(1, 0.f); slow(1, v); polls(60); }

static void own_knobs(void)
{
    static const char *const dk_watch[] = { "mic knobs", "mic" }; int ok = 1; float f;
    t_four = 0; t_micoff = 1; t_riser = 0; t_fxeq = 1; t_nknob[0] = t_nknob[1] = 0; t_knob[0] = .5f; t_knob[1] = .8f;
    for (int i = 0; i < 2; i++) { set_fader(dk_watch[i]); set("mix"); polls(900); ok &= LK(DS.fader) == DC_F_KNOBS; } CHECK(ok, "DO1 mic knobs is chosen: MIC EQ HI is its volume");
    from_zero("mix", "mic knobs"); CHECK(all(HOLD_PASS) && t_lent == 2, "DO1 deck 1 keeps its fader, TRIM and EQ, and FX EQ and RISER have lent their knobs");
    its_song(); CHECK(LK(D3.h.side) == DC_SIDE && all(HOLD_PASS) && LK(D3.in.strip), "DO2 a song goes on deck 3 and the hands are on it: still nothing of deck 1 is taken but its headphones CUE button");
    key(RRP_KEY_PLAY, 0); comes_in(); CHECK(!in_room() && LK(D3.in.xf) == DC_XF_LOCKED, "DO2 PLAY: nobody in the room hears it, though the knob stands far up");
    slow(1, .6f); slow(1, .9f); CHECK(!in_room() && TOLD("MIC EQ HI ALL THE WAY LEFT, THEN UP"), "DO3 it is turned up from where it stood: nothing, and it says what it wants");
    slow(1, 0.f); CHECK(!in_room() && LK(D3.in.xf) == DC_XF_OPEN, "DO3 at its left end: deck 3 has it, and is silent"); slow(1, .7f); f = faded(); CHECK(in_room() && near(f, lh_volume(.7f)) && as_was(), "DO3 and up: the room hears it as loud as a fader there, deck 1 as before");
    turn(0, .49f); slow(0, 0.f); CHECK(t_eq[0] == 0.f && t_eq[1] == 1.f && t_eq[2] == 1.f, "DO4 LOW all the way left: its bass is out, nothing else"); slow(0, .5f); CHECK(t_eq[0] == 1.f && t_eq[2] == 1.f, "DO4 back in the middle: as in the song; HI does nothing to its highs");
    to_deck(1); CHECK(in_room() && faded() == f && all(HOLD_PASS) && as_was(), "DO5 the hands go back to deck 1: both sound on, no control has to be set back"); slow(1, .4f); CHECK(near(faded(), lh_volume(.4f)), "DO5 and its volume is under the hand from there too"); slow(1, 0.f); CHECK(!in_room(), "DO5 silent at once");
    hi_up(.6f); moves(HOLD_FADER, .3f); CHECK(stays(HOLD_FADER, .3f) && near(faded(), lh_volume(.6f)), "DO6 FADER 1 is deck 1's all the time"); moves(HOLD_FADER, 1.f); to_deck(3); moves(HOLD_FADER, .5f); CHECK(stays(HOLD_FADER, .5f) && near(faded(), lh_volume(.6f)), "DO6 with the hands on deck 3 as well"); moves(HOLD_FADER, 1.f);
    f = faded(); t_micoff = 0; polls(60); slow(1, .1f); slow(0, .9f); CHECK(faded() == f && t_eq[0] == 1.f, "DO7 MIC is on: the knobs are the microphone's, deck 3 sounds on as it was"); t_micoff = 1; polls(60); slow(1, .3f); CHECK(faded() == f, "DO7 off again: no jump"); slow(1, .7f); CHECK(near(faded(), lh_volume(.7f)), "DO7 it has it again where the two met");
    t_micoff = 0; slow(1, .2f); t_micoff = 1; polls(60); slow(1, 0.f); CHECK(!in_room(), "DO7 and its left end always takes it: silence needs no search");
    t_riser = 1; hi_up(.5f); CHECK(near(faded(), lh_volume(.5f)), "DO8 RISER is switched on: it waits while deck 3 is there"); t_riser = 0;
    { E_IN; int d = X.want & XD_PHONES; E_OUT; CHECK(d, "DO9 its headphones CUE is on"); } CHECK(press(RRP_KEY_HPCUE, 1) == 3, "DO9 headphones CUE of channel 1 is its button while the hands are on it"); polls(60); { E_IN; int d = X.want & XD_PHONES; E_OUT; CHECK(!d, "DO9 and takes it out of the headphones"); } (void)press(RRP_KEY_HPCUE, 1); polls(60);
    /* another song: silent, and from the left end again */
    key(RRP_KEY_CUE, 0); polls(200); key(RRP_KEY_CUE, 0); polls(200); xrr_deckc_list_load(0); polls(600); { struct xd_info i; xd_get(0, &i); for (int n = 0; n < 20 && i.state != XD_READY; n++) { if (i.state != XD_LOADING) xrr_deckc_list_load(0); polls(200); xd_get(0, &i); } } key(RRP_KEY_PLAY, 0); comes_in(); CHECK(!in_room() && LK(D3.in.xf) == DC_XF_LOCKED, "DO10 the next song with the knob halfway up: the room hears nothing"); hi_up(.6f); CHECK(in_room(), "DO10 left and up: now it does");
    set("off"); is_down(6000); CHECK(!t_lent && all(HOLD_PASS), "DO12 deck 3 off: the knobs are given back");
    /* four decks: LOW is deck 4's volume, so it is nobody's bass. Set the actual count and reveal it, not only the legacy engine flag. */
    from_zero("mix", "mic knobs"); set_decks(4); xrr_deckc_show(4); WANT(LK(DS.ours) == 2 && t_four && xrr_decks() == 4, "DO13 (four decks)"); its_song(); key(RRP_KEY_PLAY, 0); comes_in(); hi_up(.6f); f = faded(); slow(0, 0.f); CHECK(in_room() && t_eq[0] == 1.f && faded() == f, "DO13 with a fourth deck LOW is that one's volume: deck 3 keeps its bass"); slow(0, .4f); CHECK(LK(DS.own_vol[1].val) == 0 && near(LK(DS.own_vol[0].val), .6f), "DO13 nobody has that volume before deck 4 is really there"); t_four = 0; slow(0, .5f);
    /* the hooks cannot be had */
    set("off"); is_down(6000); g_knobs_no = 1; set("mix"); polls(900); CHECK(LK(DS.fader) == DC_F_ONE, "DO14 the player does not give the knobs away: FADER 1, as it was before"); g_knobs_no = 0;
    set("off"); is_down(6000); set_fader("left");
}
