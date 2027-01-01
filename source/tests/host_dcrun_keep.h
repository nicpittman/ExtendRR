/* host_dcrun_keep.h -- ExtendRR: a test takes the engine from deck 3 and gives it back (deckc.c a_test, dc_back.c), for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Who asks the DJ, and what the box says, is host_testdeck3_test.c. Here: what happens to a song that plays, and to its place.
 */
static void on_test(const char *v) { pthread_mutex_lock(&t_m); snprintf(t_test, sizeof t_test, "%s", v); pthread_mutex_unlock(&t_m); }
static void plays_at(int32_t at)                 /* song 11 plays on deck 3, from there */
{
    set("mix"); for (int n = 0; n < 200 && dk_state != UP; n++) polls(20);
    t_autocue = DC_ACUE_OFF; for (int n = 0; n < 40 && (state3() != XD_READY || LK(D3.song.id) != 11 || LK(D3.x.id) != 11); n++) { xrr_deckc_list_load(0); polls(300); }
    xd_seek(0, at); dc_lock(0); D3.from = at; dc_unlock(); key(RRP_KEY_PLAY, 0); UNTIL(state3() == XD_PLAYING); polls(100);
}
static void kept_alone(void)                     /* all that an older version can be asked, too */
{
    set("off"); is_down(4000); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); plays_at(441000);
    on_test("3 decks"); polls(1500); CHECK(dk_state == UP && state3() == XD_PLAYING, "G50 the deck test was chosen while deck 3 plays: that alone stops nothing");
    on_test("off"); polls(300);
}
#ifdef XRR_TS_DECK3_H                            /* deckc.c has included ask/deck3.h */
static volatile int t_needs3;                    /* what a test needs, enum in ask/deck3.h */
int xrr_tests_deck3(void) { return t_needs3; }
static int back_there(int ms) { for (; ms > 0 && xrr_deckc_kept() == XRR_DC_KEPT_COMES; ms -= 20) polls(20); return xrr_deckc_kept(); }
static void kept(void)
{
    struct xd_info i; int32_t at; int n;
    kept_alone();
    CHECK(xrr_deckc_plays() && xrr_deckc_there(), "G51 it says that it plays");
    t_needs3 = T3_QUIET; polls(900); CHECK(dk_state == UP && state3() == XD_PLAYING, "G51 a test that only wants no song loaded: it plays on");
    at = pos3(); t_needs3 = T3_ENGINE; is_down(6000); CHECK(!xrr_deckc_there() && !xrr_deckc_plays() && !X.on && xrr_deckc_kept() == XRR_DC_KEPT_COMES, "G52 the DJ said yes: the engine is free, the song is noted"); n = loads();
    polls(1500); CHECK(!X.on && loads() == n, "G53 as long as the test runs nothing comes"); t_needs3 = T3_QUIET; polls(1500); CHECK(dk_state == UP && loads() == n, "G53 a test with the whole player to itself follows: deck 3 is there, its song waits still");
    t_needs3 = T3_NONE; CHECK(back_there(9000) == XRR_DC_KEPT_BACK, "G54 the test is over: the song is back"); xd_get(0, &i);
    CHECK(i.id == 11 && i.state == XD_READY && at > 441000 && i.pos >= at - 4410 && i.pos < at + 88200 && faded() == 0, "G54 paused where it was, nobody hears it"); CHECK(LK(D3.side) == -1, "G54 and the left side's buttons stay on deck 1: the hand did not ask for it"); at = i.pos; polls(2000); CHECK(state3() == XD_READY, "G54 and it does not start by itself");
    for (int k = 0; k < 4 && LK(D3.side) != 0; k++) deck12(200);
    key(RRP_KEY_PLAY, 0); WANT(state3() == XD_PLAYING && xrr_deckc_plays(), "G55 DECK 1/2 to deck 3, PLAY: on from there"); xd_get(0, &i);
    /* QUANTIZE is on: PLAY goes to the nearest beat of the MASTER, so the sound may begin up to half a beat before its place, or after it */
    { const int32_t from = LK(D3.from), half = 44100 * 60 / 126 / 2 + XD_BLOCK; const int ok = from == at && i.pos >= at - half && i.pos < at + 44100 * 20; if (!ok) printf("     place %d, PLAY from %d, now at %d\n", (int)at, (int)from, (int)i.pos);
      CHECK(ok, "G55 from its place, on the nearest beat"); }
    /* the log: a line for each press, and none without one */
    int on = LK(t_mt_said[1]), off = LK(t_mt_said[0]), mt = i.master_tempo; key(RRP_KEY_MASTERTEMPO, 0); polls(80); xd_get(0, &i); CHECK(i.master_tempo == !mt && LK(t_mt_said[!mt]) == (mt ? off : on) + 1 && LK(t_mt_said[mt]) == (mt ? on : off), "G55 MASTER TEMPO: the log has one line, with what it is now");
    key(RRP_KEY_MASTERTEMPO, 0); polls(1500); xd_get(0, &i); CHECK(i.master_tempo == mt && LK(t_mt_said[1]) == on + 1 && LK(t_mt_said[0]) == off + 1, "G55 pressed again: one more, and none by itself");
    /* the stick is out meanwhile */
    t_needs3 = T3_ENGINE; is_down(6000); t_stick = 0; t_needs3 = T3_NONE; CHECK(back_there(9000) == XRR_DC_KEPT_GONE && state3() != XD_PLAYING, "G56 its stick is out: it says that deck 3 is empty"); t_stick = 1;
    /* the DJ is faster */
    plays_at(441000); t_needs3 = T3_ENGINE; is_down(6000); t_needs3 = T3_QUIET; for (n = 0; n < 200 && dk_state != UP; n++) polls(20); n = loads(); for (int k = 0; k < 40 && loads() == n; k++) { xrr_deckc_list_load(0); polls(300); } t_needs3 = T3_NONE; polls(900); n = loads(); polls(1500);
    xd_get(0, &i); CHECK(loads() == n && xrr_deckc_kept() == XRR_DC_KEPT_NONE && i.pos != at, "G57 another song was loaded on deck 3 before: that one stays");
    /* it only stood there: the same, without a question */
    set("off"); is_down(4000); plays_at(882000); key(RRP_KEY_PLAY, 0); UNTIL(state3() == XD_READY); polls(100); xd_get(0, &i); at = i.pos; CHECK(!xrr_deckc_plays() && xrr_deckc_there(), "G58 paused: nobody has to be asked");
    t_needs3 = T3_ENGINE; is_down(6000); t_needs3 = T3_NONE; back_there(9000); xd_get(0, &i); CHECK(i.id == 11 && i.pos == at && i.state == XD_READY, "G58 and it has its song and its place again");
    /* HEAR DECK 3, the deck test's last step, plays another song on it */
    n = plays3(); CHECK(!xrr_deckc_hear(XRR_DC_PHONES, 2, 12) && xrr_deckc_kept() == XRR_DC_KEPT_COMES && UNTIL(now3().id == 12 && now3().state == XD_PLAYING), "G60 HEAR DECK 3 with a song on deck 3: the test's song plays, the DJ's is noted");
    xrr_deckc_hear(XRR_DC_STOP, 0, 0); n = plays3(); CHECK(back_there(9000) == XRR_DC_KEPT_BACK && now3().id == 11 && now3().state == XD_READY && now3().pos == at && plays3() == n && faded() == 0, "G60 over: the DJ's song is back, paused at its place, nobody hears it");
    set("off"); is_down(4000); CHECK(xrr_deckc_kept() == XRR_DC_KEPT_NONE, "G61 deck 3 is switched off later: the next test says nothing of its song"); plays_at(441000);
    /* switched off by hand during the test */
    t_needs3 = T3_ENGINE; is_down(6000); set("off"); t_needs3 = T3_NONE; polls(900); CHECK(!X.on && xrr_deckc_kept() == XRR_DC_KEPT_NONE, "G59 the DJ switched deck 3 off meanwhile: nothing comes back");
    set("off"); is_down(4000);
}
#else
static void kept(void) { kept_alone(); }
#endif
