/* host_dcrun_four.h -- ExtendRR: 3 or 4 decks (deckc_decks), from the setting and the keys to the engine, for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Deck 4 comes and goes beside a deck 3 that plays, each side works its own deck, each deck has its own volume, and what goes first if it is too much.
 * Here with MIC EQ HI and LOW as their volumes (deckc_fader = mic knobs); on the channels of their sides: host_dcrun_channel.h.
 */
static const char *volatile t_no4;
const char *xd_four(int on) { if (on && t_no4) return t_no4; t_four = on; return NULL; }
#define X4 X_[1]
#define LK4(x) ({ dc_lock(1); __typeof__(x) v_ = (x); dc_unlock(); v_; })
static int st_of(int x) { struct xd_info i = { 0 }; xd_get(x, &i); return i.state; }
static uint32_t id_of(int x) { struct xd_info i = { 0 }; xd_get(x, &i); return i.id; }
static int song_on(int x) { xrr_deckc_list_load(x); for (int n = 0; n < 12; n++) { polls(300); if (st_of(x) == XD_READY) return 1; if (st_of(x) != XD_LOADING) xrr_deckc_list_load(x); } return 0; }          /* one of the three in the list is no song */
static int song_11(int x) { for (int n = 0; n < 40 && !(st_of(x) == XD_READY && id_of(x) == 11); n++) { xrr_deckc_list_load(x); polls(120); } return id_of(x) == 11; }          /* the one that has beats: the list gives one of three by chance */
static const char *line(void) { static struct dc_seen e; dc_seen_get(&e); return e.desk.next; }
static struct desk *desk4(void) { static struct dc_seen e; polls(60); dc_seen_get(&e); return &e.desk; }
static void both_play(float hi, float lo)
{
    if (st_of(0) != XD_PLAYING) key(RRP_KEY_PLAY, 0); if (st_of(1) != XD_PLAYING) key(RRP_KEY_PLAY, 1); polls(200);
    if (hi >= 0) { slow(1, 0.f); slow(1, hi); } if (lo >= 0) { slow(0, 0.f); slow(0, lo); } polls(60);
}
static void four_decks(void)
{
    struct xrr_deckc_now w; float f; uint32_t id; int n;
    t_four = 0; t_micoff = 1; t_riser = 0; t_nknob[0] = t_nknob[1] = 0; t_knob[0] = t_knob[1] = .5f;
    from_zero("mix", "mic knobs"); its_song(); key(RRP_KEY_PLAY, 0); comes_in(); hi_up(.6f); f = faded(); id = id_of(0);
    CHECK(room_has(0) && xrr_decks() == 3 && st_of(1) == XD_OFF, "DF1 3 decks: deck 3 plays in the room, there is no deck 4");
    { struct xdeck x; CHECK(!xrr_xdeck(3, &x) && !t_four, "DF1 and nobody hears of one"); }
    set_decks(4); xrr_deckc_show(4); WANT(LK(DS.ours) == 2, "DF2 4 DECKS is chosen: deck 4 comes"); CHECK(room_has(0) && faded() == f && id_of(0) == id && st_of(1) == XD_EMPTY && t_four && xrr_decks() == 4, "DF2 beside a deck 3 that plays: nothing of that changes");
    n = loads(); CHECK(song_on(1), "DF3 SHIFT + LOAD 2: a song on deck 4"); CHECK(id_of(0) == id && room_has(0) && loads() == n, "DF3 deck 3 has its own and plays on");
    CHECK(LK4(D.h.side) == 1 && xrr_deckc_side(1) == 4 && LK(D3.h.side) == 0 && xrr_deckc_side(0) == 3, "DF3 the right side works deck 4, the left one deck 3");
    { E_IN; int p = X4.want & XD_PHONES; E_OUT; CHECK(p && !room_has(1), "DF3 it is in the headphones first"); }
    key(RRP_KEY_PLAY, 1); polls(200); CHECK(st_of(1) == XD_PLAYING && !room_has(1), "DF4 PLAY 2 plays it, and the room does not hear it before its knob was all the way left");
    CHECK(strstr(line(), "MIC EQ LOW") != NULL, "DF4 the line names its own knob"); slow(0, .3f); CHECK(!room_has(1), "DF4 from the middle: nothing"); slow(0, 0.f); slow(0, .7f); polls(60);
    { E_IN; float v = X4.fader; E_OUT; CHECK(room_has(1) && near(v, lh_volume(.7f)) && faded() == f, "DF4 from the left end up: MIC EQ LOW is the volume of deck 4, that of deck 3 stays"); }
    slow(1, 0.f); CHECK(!room_has(0) && room_has(1), "DF5 MIC EQ HI all the way left: deck 3 is silent at once, deck 4 not"); slow(1, .6f); CHECK(room_has(0), "DF5 and up again");
    key(RRP_KEY_CUE, 1); polls(100); CHECK(st_of(1) == XD_READY && st_of(0) == XD_PLAYING, "DF6 CUE 2 stops deck 4 alone"); key(RRP_KEY_PLAY, 1); polls(100); key(RRP_KEY_PLAY, 0); polls(100); CHECK(st_of(0) == XD_READY && st_of(1) == XD_PLAYING, "DF6 PLAY 1 stops deck 3 alone"); key(RRP_KEY_PLAY, 0); polls(100);
    n = LK(D3.own); { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SYNC, 2, RRP_OP_DOWN, b); polls(40); t_key(RRP_KEY_SYNC, 2, RRP_OP_UP, b); polls(60); t_key(RRP_KEY_SYNC, 2, RRP_OP_DOWN, b); polls(40); t_key(RRP_KEY_SYNC, 2, RRP_OP_UP, b); polls(60); } CHECK(LK(D3.own) == n, "DF6 SYNC on the right is not deck 3's");
    CHECK(press(RRP_KEY_HPCUE, 2) == 3, "DF6 headphones CUE of channel 2 is deck 4's button"); polls(60); { E_IN; int a = X4.want & XD_PHONES, b = X.want & XD_PHONES; E_OUT; CHECK(!a && b, "DF6 and takes only deck 4 out of the headphones"); } press(RRP_KEY_HPCUE, 2);
    { struct desk *k = desk4(); CHECK(k->decks == 4 && k->d[2].n == 3 && k->d[3].n == 4 && k->d[3].play == 2 && k->d[2].play == 2 && k->left == 3 && k->right == 4 && k->d[3].level > 0, "DF7 the screens have both decks, and both sides"); }
    { struct xdeck a, b; CHECK(xrr_xdeck(2, &a) && xrr_xdeck(3, &b) && a.playing && b.playing && b.id == id_of(1), "DF7 and so have the lists"); }
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(1) == 2 && xrr_deckc_side(0) == 3 && st_of(1) == XD_PLAYING, "DF8 VINYL on the right: that side is deck 2's again, the left one stays, deck 4 plays on"); n = st_of(0); key(RRP_KEY_VINYL, 1); polls(60);
    { static const uint8_t L_[] = { 1, 1, 3, 3 }, R_[] = { 4, 2, 2, 4 }; int ok = xrr_deckc_hand() == 4;      /* the right side was touched last: from 4 on, and round */
      for (int i = 0; i < 8; i++) { key(RRP_KEY_DECKSELECT, -1); polls(60); ok &= xrr_deckc_side(0) == L_[i % 4] && xrr_deckc_side(1) == R_[i % 4] && xrr_deckc_hand() == i % 4 + 1 && desk_in_hand(desk4()) == i % 4 + 1; }
      CHECK(ok, "DF8 DECK 1/2: 1, 2, 3, 4 and round again, each time only the side of that deck, and that one is light"); }
    key(RRP_KEY_VINYL, 0); polls(60); CHECK(xrr_deckc_hand() == 1, "DF8 (the left side by hand)"); key(RRP_KEY_DECKSELECT, -1); polls(60); CHECK(xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 4 - 2 && xrr_deckc_hand() == 2, "DF8 it goes on from the deck in the hand"); for (int i = 0; i < 2; i++) { key(RRP_KEY_DECKSELECT, -1); polls(60); } CHECK(xrr_deckc_side(0) == 3 && xrr_deckc_side(1) == 4 && st_of(0) == n && st_of(1) == XD_PLAYING, "DF8 no song stopped for all that");
    /* too much at once: the ladder (dc_ladder.h) on the way through guard() */
    #define TOO_MUCH() do { __atomic_store_n(&t_late, 21, __ATOMIC_SEQ_CST); polls(300); } while (0)
    both_play(0.f, .6f); CHECK(!room_has(0) && room_has(1), "DF9 (deck 3 plays in the headphones only, the room hears deck 4)");
    TOO_MUCH(); CHECK(xd_hold_on(0, NULL) && !xd_hold_on(1, NULL) && st_of(0) == XD_PLAYING && st_of(1) == XD_PLAYING && room_has(1), "DF9 too much: the one that the room does not hear loops first, although it is deck 3; nothing is paused"); id = id_of(0);
    polls(600); TOO_MUCH(); CHECK(xd_hold_on(0, NULL) && xd_hold_on(1, NULL) && room_has(1), "DF10 it was not enough: deck 4 loops too, and the room hears it all the time");
    polls(600); TOO_MUCH(); polls(200); CHECK(st_of(0) == XD_READY && LK(D3.halted_at) && st_of(1) == XD_PLAYING, "DF11 too much while both loop: only now a pause, first the one that the room does not hear"); CHECK(strstr(line(), "Deck 3 paused: too much at once") && strstr(line(), "PLAY 1"), "DF11 the line says why, and what brings it back"); { struct xd_info i; xd_get(0, &i); CHECK(i.pos > 0 && i.id == id && id, "DF11 its song and its place stay"); }
    polls(500); TOO_MUCH(); polls(900); CHECK(st_of(1) == XD_READY && LK4(D.halted_at) && id_of(1) && DS.ours == 2 && !DS.stopped_at, "DF11 then deck 4. It is never unloaded, and both decks stay on"); CHECK(strstr(line(), "Deck 4 paused: too much at once") && strstr(line(), "PLAY 2"), "DF11 its line names deck 4 and PLAY 2");
    __atomic_store_n(&t_left, 100, __ATOMIC_SEQ_CST); polls(900); key(RRP_KEY_PLAY, 1); polls(200); CHECK(st_of(1) == XD_READY && strstr(line(), "too busy"), "DF12 there is still no room: PLAY says so"); __atomic_store_n(&t_left, 500, __ATOMIC_SEQ_CST); polls(1500); key(RRP_KEY_PLAY, 1); polls(200); CHECK(st_of(1) == XD_PLAYING, "DF12 there is: it plays");
    /* the first step: copying waits, and only then a deck */
    polls(2500); both_play(.6f, .6f); polls(7000); g_short_to = 0; t_copies = 1; t_least = 10; polls(1800); CHECK(xrr_deckc_short() && st_of(0) == XD_PLAYING && st_of(1) == XD_PLAYING, "DF19 few blocks are ready, nothing was heard yet: Song rescue waits, both decks play on"); CHECK(strstr(line(), "Song Rescue waits") || strstr(line(), "Song rescue waits"), "DF19 the line says so");
    for (int k = 0; k < 40 && !xd_hold_on(1, NULL); k++) polls(200);
    CHECK(xd_hold_on(1, NULL) && st_of(1) == XD_PLAYING && room_has(0), "DF19 that was not enough: deck 4 loops, before the room hears a gap"); t_least = 90; t_copies = 0; polls(3000); CHECK(room_has(0), "DF19 it was enough: deck 3 never had to"); both_play(.6f, .6f);
    /* memory: a song that does not fit beside the other one */
    key(RRP_KEY_PLAY, 0); polls(60); if (st_of(0) == XD_PLAYING) key(RRP_KEY_PLAY, 0); slow(1, 0.f); polls(60); id = id_of(0); t_tight = 1; key(RRP_KEY_PLAY, 1); slow(0, 0.f); polls(100); if (st_of(1) == XD_PLAYING) key(RRP_KEY_PLAY, 1);
    xrr_deckc_list_load(1); polls(1500); CHECK(st_of(1) == XD_FAILED && id_of(0) == id && st_of(0) == XD_READY, "DF18 it does not fit, and deck 3 was in the hands a moment ago: deck 3 keeps its song");
    key(RRP_KEY_VINYL, 0); polls(60); later(61000); polls(100); CHECK(xrr_deckc_side(0) == 1, "DF18 (nobody needs deck 3 for a minute)");
    n = song_on(1); CHECK(n && st_of(0) == XD_EMPTY, "DF18 now deck 3 makes room, and the song comes by itself"); CHECK(strstr(line(), "Deck 3 unloaded to save memory"), "DF18 and the line says so"); t_tight = 0;
    CHECK(song_on(0) && st_of(1) == XD_READY, "DF18 LOAD brings it back");
    CHECK(__atomic_load_n(&t_load_said[0], __ATOMIC_SEQ_CST) && __atomic_load_n(&t_load_said[1], __ATOMIC_SEQ_CST), "DF18b how long each of them took to be ready is in the log");
    /* the player's own list: it answers later, and looks at one press at a time */
    { const uint32_t four = id_of(1); int seen = loads(); t_to = NULL; shifted(RRP_KEY_LOAD, 1); void (*first)(int, uint32_t) = t_to; shifted(RRP_KEY_LOAD, 2); void (*second)(int, uint32_t) = t_to; t_to = NULL;
      if (first) first(2, 11); polls(400); CHECK(first && second && first != second && id_of(1) == four && id_of(0) == 11 && loads() > seen, "DF20 SHIFT + LOAD 1, and LOAD 2 before the list answered: the song still goes to deck 3"); polls(400); }
    both_play(.6f, .6f);
    /* and back */
    both_play(.6f, .6f); f = faded(); id = id_of(0); t_cut = 0; set_decks(3); WANT(!t_four, "DF13 3 DECKS: deck 4 goes"); CHECK(!t_cut && st_of(1) == XD_OFF && DS.ours == 1, "DF13 silent first, then empty, then its place"); CHECK(room_has(0) && faded() == f && id_of(0) == id, "DF13 deck 3 plays on in the room");
    key(RRP_KEY_VINYL, 1); polls(60); CHECK(xrr_deckc_side(1) == 2, "DF13 the right side is stock again");
    t_no4 = "NOT WITH VJ VIEW: CLOSE IT FIRST"; n = loads(); set_decks(4); polls(300); xrr_deckc_list_load(1); polls(100); CHECK(DS.ours == 1 && loads() == n && id_of(0) == id && room_has(0), "DF14 VJ View is open: no deck 4, and SHIFT + LOAD 2 does not go to deck 3 instead"); CHECK(strstr(line(), "VJ VIEW") || strstr(line(), "VJ view"), "DF14 the line says why"); 
    t_no4 = NULL; WANT(DS.ours == 2, "DF14 it is closed: deck 4 comes by itself"); set_decks(3); WANT(!t_four, "DF14 (3 again)");
    t_nomem = 1; set_decks(4); polls(400); CHECK(DS.ours == 1 && room_has(0) && !t_four && strstr(DS.no_four, "MEMORY"), "DF15 no memory for it: nothing else changes"); t_nomem = 0; WANT(DS.ours == 2, "DF15 (there is again)");
    t_auto[0] = t_busy = 1;
    polls(300);
    CHECK(t_four && t_auto[0] && room_has(0) && id_of(0) == id, "DF15a Automix keeps both extra decks and Deck 3 keeps playing");
    t_auto[0] = t_busy = 0;
    song_on(1); set("off"); CHECK(is_down(6000) && !t_four && st_of(0) == XD_OFF && st_of(1) == XD_OFF, "DF16 Deck 3 off: both go");
    xrr_deckc_list_load(1); CHECK(xrr_deckc_shows() == 2 && !room_has(0) && !room_has(1), "DF17 a cold wake is only a pending wish: no visible deck and no audio yet");
    WANT(DS.ours == 2 && st_of(1) >= XD_LOADING && st_of(1) != XD_FAILED && xrr_deckc_shows() == 4, "DF17 accepted SHIFT + LOAD 2: Deck 4 alone is revealed with its song");
    CHECK(st_of(0) == XD_EMPTY && !room_has(0) && !room_has(1), "DF17 not to deck 3, and no room audio before the fader safety action");
    t_to = NULL; shifted(RRP_KEY_LOAD, 2); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 13); }
    WANT(st_of(1) == XD_FAILED && xrr_deckc_shows() == 2, "DF17 a later failed load restores the two visible decks it had before that request");
    CHECK(!room_has(0), "DF17 failed later load: still no extra-deck audio");
    set("off"); is_down(6000); set_decks(3); set_fader("left"); xrr_deckc_now(&w);
}
