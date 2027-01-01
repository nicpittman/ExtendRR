/* host_dcrun_off.h -- ExtendRR: Extra decks to OFF, at once and without a click, for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "OFF does not work". The thread that looks at the settings stood still (the log ends its lines at that place), and only that one
 * took the decks away. So here it stands still too: rest() lets time go by without it.
 */
static void rest(int ms) { usleep((useconds_t)ms * 1000); }
static void both_loud(void)
{
    t_vinyl = 0; from_zero("mix", "fader 1"); set_decks(4); WANT(LK(DS.ours) == 2, "DZ0 (4 decks)"); song_on(0); song_on(1); key(RRP_KEY_PLAY, 0); key(RRP_KEY_PLAY, 1); polls(200);
    moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .7f); moves_(1, HOLD_FADER, 0.f); moves_(1, HOLD_FADER, .6f);
}
static void switched_off(void)
{
    both_loud(); CHECK(room_has(0) && room_has(1), "DZ1 (the room hears decks 3 and 4)");
    int n = jumps_of(), more = 0, went = 0, a = press(RRP_KEY_PLAY, 1); if (a != 3) printf("     PLAY 1 was not ours: %d\n", a); press(RRP_KEY_PLAY, 1); polls(100); const float was = fader_of(1); float last = was;
    set("off"); rest(120); CHECK(dc_mode_now() == DC_OFF && !xrr_deckc_side(0) && !press(RRP_KEY_PLAY, 1) && !press(RRP_KEY_HPCUE, 2) && !press(RRP_KEY_VINYL, 1) && t_lampis == XRR_LED_STOCK && t_lamp2 == XRR_LED_STOCK, "DZ2 OFF, and the thread of the settings stands still: a tenth of a second later keys, wheel and lamps are decks 1 and 2's");
    for (int k = 0; k < 60; k++) { const float f = fader_of(1); if (f > last) more++; if (f > 0 && f < was) went++; last = f; rest(20); }
    CHECK(went > 5 && !more && jumps_of() == n, "DZ3 what the room hears of them is faded out, and only gets quieter"); CHECK(!room_has(0) && !room_has(1) && st_of(0) != XD_PLAYING && st_of(1) != XD_PLAYING, "DZ3 a second later neither sounds, still without that thread");
    CHECK(as_was_(0) && as_was_(1) && loose_(0) && loose_(1) && !t_jumps, "DZ3 decks 1 and 2 as they were, no control of theirs waits"); CHECK(is_down(6000) && st_of(0) == XD_OFF && st_of(1) == XD_OFF && !t_four, "DZ4 it goes on: the engine and the memory are given back");
    /* off and on again before it was gone */
    both_loud(); set("off"); polls(100); set("mix"); polls(1500); WANT(LK(DS.ours) == 2 && dk_state == UP && dc_mode_now() == DC_MIX, "DZ5 OFF, and MIX again a tenth of a second later: they are there"); CHECK(!room_has(0) && !room_has(1), "DZ5 and silent until a hand asks for them");
    /* songs that only stand there, and nothing at all */
    set("off"); is_down(6000); from_zero("mix", "fader 1"); its_song(); set("off"); { int ms = 0; while (dk_state != DOWN && ms < 6000) { polls(20); ms += 20; } char t[120]; snprintf(t, sizeof t, "DZ6 a song that stands there: gone after %d ms", ms); CHECK(ms < 1500, t); }
    set("mix"); polls(700); set("off"); CHECK(is_down(1500), "DZ6 no song at all: the same");
    /* the number of decks is kept, and starts nothing */
    set_decks(4); polls(900); CHECK(dk_state == DOWN && !X.on && !t_four && dc_mode_now() == DC_OFF, "DZ7 4 DECKS and OFF, as from the stick at power-on: nothing runs"); set("mix"); WANT(LK(DS.ours) == 2, "DZ7 switched on: four at once, the number was kept");
    set("off"); is_down(6000); set_decks(3); set_fader("left"); cross(500);
}
