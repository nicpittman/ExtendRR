/* host_dcrun_shown.h -- which of the extra decks are on the screens, and who may hold a side (src/mods/deckc/deckc.c, count_shown). Part of host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One rule, looked at after every step of a long random walk as well: a deck with a song, or with one on its way, is shown; one that is not shown holds no side. */
static int sh_why;                               /* the first thing that was wrong, for the line of the test */
static int shown_right(void)
{
    dc_lock(0);
    const int n = xrr_deckc_shows(), on = dc_mode_now() != DC_OFF && dk_state == UP; int ok = n >= 2 && n <= 4;
    for (int x = 0; on && x < DC_OURS; x++) {
        if (x < DS.ours && dc_decks[x].in.x >= DC_X_LOADS && n < 3 + x) { ok = 0; if (!sh_why) sh_why = 10 + x; }
        if (n < 3 + x && dc_decks[x].side >= 0) { ok = 0; if (!sh_why) sh_why = 20 + x; }
    }
    dc_unlock();
    return ok;
}
static void sh_load(int side, uint32_t id) { t_to = NULL; shifted(RRP_KEY_LOAD, (unsigned)side + 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, id); } }          /* 11: a song; 13: one that fails */
static void sh_start(int decks) { set("off"); is_down(6000); t_mods = 1; t_lock = 0; t_view = t_vj = t_list = 0; t_act = 0; t_auto[0] = t_auto[1] = t_busy = 0; t_no4 = NULL; t_tight = t_nomem = 0; set_fader("fader 1"); set_decks(decks); set("mix"); polls(900); }
static void which_decks(void)
{
    sh_start(4); WANT(LK(DS.ours) == 2 && xrr_deckc_shows() == 2, "DV1 switched on by the setting on the stick: both are ready, and neither is on the screens");
    int took = keep(RRP_KEY_VINYL, 1) | keep(RRP_KEY_VINYL, 2) | keep(RRP_KEY_DECKSELECT, 0); polls(60);
    CHECK(!took && LK(D3.side) < 0 && LK(dc_decks[1].side) < 0 && xrr_deckc_side(0) == 1 && xrr_deckc_side(1) == 2, "DV2 VINYL and DECK 1/2 are the player's then: no side for a deck that nobody sees");
    sh_load(1, 13); WANT(st_of(1) == XD_FAILED && xrr_deckc_shows() == 2, "DV3 the first song on Deck 4 fails: it goes from the screens again");
    CHECK(xrr_deckc_side(1) == 2, "DV3 and the right side is Deck 2's again"); WANT(line()[0], "DV3 the reason is said, though the deck is gone");
    sh_load(1, 11); WANT(st_of(1) == XD_READY && xrr_deckc_shows() == 4, "DV4 a song on Deck 4 alone: four decks"); sh_load(0, 11); WANT(st_of(0) == XD_READY, "DV4 (and one on Deck 3)"); polls(150); key(RRP_KEY_PLAY, 0); WANT(st_of(0) == XD_PLAYING, "DV4 (it plays)");
    sh_load(1, 13); WANT(st_of(1) == XD_FAILED, "DV5 (a later song on Deck 4 fails)"); polls(100); CHECK(xrr_deckc_shows() == 4 && st_of(0) == XD_PLAYING, "DV5 Deck 3 plays and stays on the screens, and Deck 4 stays with its reason");
    sh_start(4); sh_load(0, 11); WANT(st_of(0) == XD_READY && xrr_deckc_shows() == 3, "DV6 a song on Deck 3: three decks"); sh_load(1, 13); WANT(st_of(1) == XD_FAILED && xrr_deckc_shows() == 3, "DV6 one that fails on Deck 4: three again, not two");
    CHECK(xrr_deckc_side(1) == 2 && xrr_deckc_side(0) == 3, "DV6 the right side is Deck 2's again, the left one stays with Deck 3");
    if (LK(D3.side) >= 0) key(RRP_KEY_VINYL, 0);
    polls(60); took = keep(RRP_KEY_VINYL, 2); CHECK(!took && xrr_deckc_side(1) == 2, "DV7 three are shown: VINYL 2 is the player's");
    xrr_deckc_show(4); polls(60); CHECK(xrr_deckc_shows() == 4 && keep(RRP_KEY_VINYL, 2) && xrr_deckc_side(1) == 4, "DV8 4 is chosen: VINYL 2 gives the right side to Deck 4, also while it is empty");
    set_decks(3); polls(600); CHECK(xrr_deckc_shows() == 3 && xrr_deckc_side(1) == 2, "DV9 back to 3: Deck 4 goes, and with it the hand on it");
    /* anything, in any order */
    sh_start(4); unsigned s = 77; int wrong = 0;
    for (int i = 0; i < 400; i++) {
        const int side = (int)(rnd(&s) % 2);
        switch (rnd(&s) % 12) {
        case 0: case 1: sh_load(side, 11); break;
        case 2: sh_load(side, 13); break;
        case 3: case 4: keep(RRP_KEY_VINYL, (unsigned)side + 1); break;
        case 5: keep(RRP_KEY_DECKSELECT, 0); break;
        case 6: shifted(RRP_KEY_BACK, 0); break;
        case 7: xrr_deckc_show(3 + side); break;
        case 8: key(RRP_KEY_PLAY, side); break;
        case 9: if (!(rnd(&s) % 6)) set_decks(3 + side); break;
        case 10: if (!(rnd(&s) % 10)) { set("off"); polls(60); set("mix"); } break;
        default: polls(30 + (int)(rnd(&s) % 60)); break;
        }
        polls(10 + (int)(rnd(&s) % 20)); wrong += !shown_right();
    }
    if (wrong) printf("    %d of 400 steps, the first of kind %d (1x: a deck with a song is hidden, 2x: a hidden deck holds a side)\n", wrong, sh_why);
    CHECK(!wrong, "DV10 400 steps of loads, songs that fail, VINYL, DECK 1/2, BACK, 3 and 4 decks, off and on: a deck with a song is always shown, a hidden one never holds a side");
    set("off"); is_down(6000); set_decks(3); set_fader("left");
}
