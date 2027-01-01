/* host_dcrun_busy.h -- ExtendRR: too much at once, from the guard to the engine and the screen (dc_busy.c, guard() in deckc.c), for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rule alone is host_dcladder_test.c, the sound of the loop host_hop_hold.h. Here: the warning, the loop and its end, the hands while it loops and memory.
 */
static int hold_of(int x) { return xd_hold_on(x, NULL); }
#define GAP() __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST)
static int line_is(const char *t) { return UNTIL(strstr(line(), t) != NULL); }
static void calm(void) { t_least = 90; t_left = 500; for (int k = 0; k < 900 && (hold_of(0) || hold_of(1)); k++) polls(100); polls(4500); }          /* until nothing loops and no warning stands */
static void busy(void)
{
    char m[260]; int n;
    t_four = 0; t_micoff = 1; t_riser = 0; t_mb = 200; t_least = 90; from_zero("mix", "mic knobs"); set_decks(4); WANT(LK(DS.ours) == 2, "BB0 (4 decks)"); CHECK(song_11(0) && song_11(1), "BB0 (a song on each)");
    both_play(.6f, .6f); CHECK(room_has(0) && room_has(1), "BB0 (the room hears both)"); polls(4500);
    /* the warning */
    t_least = 10; CHECK(line_is("Getting busy: Deck 4 may loop") && !hold_of(0) && !hold_of(1), "BB1 few blocks are ready: a warning that names deck 4, nothing is heard yet"); { struct desk *k = desk4(); CHECK(k->care, "BB1 it has the colour of a warning"); }
    t_least = 90; polls(5000); CHECK(!strstr(line(), "busy") && !hold_of(1), "BB1 it was enough: the warning goes, and nothing else happened");
    t_least = 10; for (n = 0; n < 60 && !hold_of(1); n++) polls(100); snprintf(m, sizeof m, "BB2 it stays like that: %d ms later deck 4 goes into the loop, deck 3 plays on", n * 100); t_least = 90; CHECK(n > 10 && n < 60 && !hold_of(0) && room_has(0) && room_has(1), m);
    CHECK(line_is("Deck 4 loops 16 bars, ends automatically"), "BB2 the line says what happens, and that it ends"); { struct desk *k = desk4(); CHECK(!k->care, "BB2 calmly"); }
    CHECK(line_is("Deck 4 continues after this round") || line_is("Deck 4 continues after this round"), "BB2 a few seconds later all is well: it goes on after this round"); WANT(!hold_of(1), "BB2 it does"); polls(100); CHECK(st_of(1) == XD_PLAYING && room_has(1) && !LK4(D.halted_at) && !strstr(line(), "loop"), "BB2 the song plays, nothing was paused, and the line is quiet again");
    calm();
    /* a gap was heard */
    GAP(); UNTIL(hold_of(1)); CHECK(hold_of(1) && !hold_of(0) && st_of(0) == XD_PLAYING, "BB3 a gap: deck 4 loops at the next look, without a warning first"); GAP(); polls(260); CHECK(!hold_of(0), "BB3 the next one right after it: first it is seen whether that helped"); polls(500);
    GAP(); polls(350); CHECK(hold_of(0) && hold_of(1), "BB3 another one: deck 3 loops too"); CHECK(room_has(0) && room_has(1) && !LK(D3.halted_at) && !LK4(D.halted_at), "BB3 the room hears both, nothing is paused");
    polls(600); GAP(); polls(1200); CHECK(st_of(1) == XD_READY && LK4(D.halted_at) && st_of(0) == XD_PLAYING && hold_of(0), "BB3 a gap while both loop: only now deck 4 is paused"); CHECK(line_is("Deck 4 paused: too much at once") && strstr(line(), "PLAY 2"), "BB3 and the line says so");
    { E_IN; const int at = X_[1].i.pos; E_OUT; key(RRP_KEY_PLAY, 1); polls(100); struct xd_info i; xd_get(1, &i); CHECK(i.state == XD_PLAYING && !hold_of(1) && i.pos > at - 22050 && i.pos < at + 44100, "BB3 PLAY 2: from where it was paused, on the nearest beat"); } calm();
    /* the hands */
    both_play(.6f, .6f); polls(300); t_round = 4000; GAP(); polls(350); CHECK(hold_of(1), "BB4 (deck 4 loops)"); { struct xd_info a, b; xd_get(1, &a); key(RRP_KEY_PLAY, 1); polls(60); xd_get(1, &b); CHECK(b.state == XD_READY && !hold_of(1) && b.pos >= a.pos && b.pos - a.pos < 22050, "BB4 PLAY 2 in the loop: it is paused, at the place that was heard"); }
    key(RRP_KEY_PLAY, 1); polls(600); GAP(); polls(350); CHECK(hold_of(1), "BB4 (it loops again)"); key(RRP_KEY_CUE, 1); polls(60); { struct xd_info b; xd_get(1, &b); CHECK(b.state == XD_READY && b.pos == LK4(D.cue) && !hold_of(1), "BB4 CUE 2: it is at its cue point"); }
    key(RRP_KEY_PLAY, 1); polls(1600); GAP(); polls(350); CHECK(hold_of(1), "BB5 (it loops again)"); key(RRP_KEY_BEATLOOP, 1); key(RRP_KEY_PAD1 + 1, 1); polls(60); E_IN; n = X_[1].hold_want; int loop = N_[1].i.loop; E_OUT; CHECK(n == XD_NOW && loop != 2, "BB5 a pad: the song is asked for at once");
    polls(400); E_IN; loop = N_[1].i.loop; E_OUT; CHECK(!hold_of(1) && loop == 2 && st_of(1) == XD_PLAYING, "BB5 and then the pad does what it does"); polls(600); GAP(); polls(350); CHECK(hold_of(1), "BB5 (the DJ's own loop runs, and the emergency loop)"); key(RRP_KEY_RELOOP, 1); polls(500); E_IN; loop = N_[1].i.loop; E_OUT; CHECK(!hold_of(1) && loop != 2, "BB5 RELOOP/EXIT: out of both");
    polls(600); GAP(); polls(350); key(RRP_KEY_RELOOP, 1); polls(500); E_IN; loop = N_[1].i.loop; E_OUT; CHECK(!hold_of(1) && loop != 2 && st_of(1) == XD_PLAYING, "BB5 without a loop of the DJ's it only ends the emergency loop"); t_round = 1000; calm();
    /* there is none to go into */
    t_noloop = 2; GAP(); polls(350); CHECK(hold_of(0) && !hold_of(1) && st_of(1) == XD_PLAYING, "BB6 deck 4 has only just begun and has no bars to repeat: deck 3 loops instead, nothing is paused"); t_noloop = 0; calm();
    /* room on the processor */
    t_left = 100; CHECK(line_is("Getting busy: Deck 4 may loop"), "BB7 the processor is full, the sound is fine: the warning"); polls(6000); CHECK(!hold_of(0) && !hold_of(1), "BB7 and no more than that, however long"); GAP(); polls(350); t_least = 90; CHECK(hold_of(1), "BB7 (deck 4 loops)"); polls(9000); CHECK(hold_of(1), "BB7 calm, but no room for the song: it stays in the loop"); t_left = 500; polls(12000); CHECK(!hold_of(1) && st_of(1) == XD_PLAYING, "BB7 there is room: it goes on"); calm();
    /* memory */
    t_less = 0; n = loads(); t_mb = 50; CHECK(line_is("Memory is low: no new song for now"), "BB8 50 MB left: a warning"); polls(4000); CHECK(t_less == 3 && st_of(0) == XD_PLAYING && st_of(1) == XD_PLAYING && !hold_of(0) && !hold_of(1) && !DS.stopped_at, "BB8 what the loops keep is halved, and no deck that plays is touched");
    key(RRP_KEY_PLAY, 1); polls(200); { const uint32_t was = id_of(1); const int l4 = X_[1].loads; xrr_deckc_list_load(1); polls(200); const int told = line_is("Memory is low: no new song now") || line_is("Memory is low: no new song for now");          /* the standing warning gives the same reason */ snprintf(m, sizeof m, "BB8 (the line: %s; %d loads, song %u, state %d)", line(), X_[1].loads - l4, (unsigned)id_of(1), st_of(1)); puts(m); CHECK(told && X_[1].loads == l4 && id_of(1) == was && st_of(1) == XD_READY, "BB8 a new song is not taken, with the reason, and the one that is there stays"); } t_mb = 200; polls(9000); CHECK(!strstr(line(), "emory"), "BB8 enough again: the warning goes");
    both_play(.6f, .6f);
    /* deck 3 alone */
    set_decks(3); WANT(!t_four, "BB10 (3 decks)"); if (st_of(0) != XD_PLAYING) key(RRP_KEY_PLAY, 0); polls(300); GAP(); polls(350); CHECK(hold_of(0) && !LK(D3.halted_at) && !DS.stopped_at, "BB10 3 decks: the same, deck 3 loops"); CHECK(line_is("Deck 3 loops 16 bars, ends automatically"), "BB10 and says so"); set("off"); CHECK(is_down(6000), "BB10 OFF in the menu ends it all");
    t_mb = 200; t_least = 0; set_decks(3);
}
