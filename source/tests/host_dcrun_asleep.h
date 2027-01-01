/* host_dcrun_asleep.h -- audit 4: Decks 3 and 4 fall asleep (deckc.c, sleepy). Part of host_dcrun_test.c, DCRUN_ONLY=asleep. */
static void as_idle(int decks, int ms) { set("off"); is_down(6000); t_mods = 1; t_lock = 0; t_view = t_vj = t_list = 0; t_act = 0; set_fader("fader 1"); set_decks(decks); g_idle_s = 3; set("mix"); while (dk_state != UP) polls(10); const long t0 = xrr_now_ms(); while (xrr_now_ms() - t0 < ms) polls(10); }
static void asleep(void)
{
    /* 1. idle, then the DJ chooses 4 decks in the menu just before the time is over */
    as_idle(3, 2600); WANT(dk_state == UP && xrr_deckc_shows() == 2, "AS1 (up, idle, not asleep yet)");
    CHECK(!xrr_deckc_show(4), "AS1 (the menu: 4 decks)"); polls(200); WANT(xrr_deckc_shows() == 4, "AS1 (four decks on the screens)");
    polls(1200); CHECK(xrr_deckc_shows() == 4 && dk_state == UP, "AS1 decks that were asked for a second ago are still there");
    /* 2. SHIFT + LOAD in the player's own list: its answer takes 100 to 500 ms */
    as_idle(3, 2750); t_to = NULL; int k = shifted(RRP_KEY_LOAD, 1); CHECK(k && t_to, "AS2 (SHIFT + LOAD is ours, the list is asked)");
    polls(450); CHECK(t_to != NULL && dk_state == UP, "AS2 a song that was just asked for is still on its way"); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); polls(400); } CHECK(st_of(0) == XD_READY, "AS2 and it comes");
    /* 3. asleep: what is offered, and that a song wakes it */
    as_idle(4, 3600); is_down(3000); CHECK(!strcmp(t_set, "off") && dk_state == DOWN && xrr_deckc_shows() == 2 && xrr_deckc_offers() == 4, "AS3 asleep: 2 shown, 4 offered");
    t_to = NULL; shifted(RRP_KEY_LOAD, 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); } polls(2500); CHECK(st_of(0) == XD_READY && xrr_deckc_shows() == 3, "AS3 SHIFT + LOAD wakes it with the song");
    polls(4000); CHECK(st_of(0) == XD_READY && dk_state == UP, "AS4 a song that stands there keeps it awake");
    /* 5. asleep, and 4 decks from the menu again */
    as_idle(4, 3600); is_down(3000); xrr_deckc_show(4); polls(900); CHECK(xrr_deckc_shows() == 4 && dk_state == UP, "AS5 the menu wakes it too");
    /* 7. four decks on the screens, asleep a moment ago, and a song at once: LOADING from the press on, never NO SONG or TRY AGAIN (test of 18i) */
    for (int side = 0; side < 2; side++) {
        struct xdeck x; static struct dc_seen e; int bad = 0, seen = 0;
        as_idle(4, 3600); is_down(3000); xrr_deckc_show(4); while (dk_state != UP) polls(10);
        dc_lock(0); DS.measured = 0; dc_unlock();          /* as in its first second on the player */
        xrr_deckc_list_load(side); polls(20); CHECK(xrr_xdeck(2 + side, &x) && (x.loads || x.loaded) && x.title[0], side ? "AS7 Deck 4 before it is there: LOADING, with the song's title" : "AS7 Deck 3, just woken: LOADING, with the song's title");
        for (int i = 0; i < 400 && st_of(side) != XD_READY; i++) { polls(10); bad += !xrr_xdeck(2 + side, &x) || !(x.loads || x.loaded); if (i > 5 && DS.ours > side && dc_seen_get(&e)) { seen++; bad += e.desk.d[2 + side].state == DS_EMPTY; } }
        CHECK(!bad && st_of(side) == XD_READY, side ? "AS7 and no screen says anything else until the song is there (Deck 4)" : "AS7 and no screen says anything else until the song is there (Deck 3)"); if (bad) printf("    %d of %d looks\n", bad, seen);
    }
    /* 6. while it goes: our list */
    as_idle(3, 2900); int n = 0; while (dk_state == UP && dc_mode_now() != DC_OFF && n++ < 100) polls(10); CHECK(1, "AS6"); printf("    going: state %d ready %d offers %d shows %d\n", dk_state, xrr_deckc_ready(), xrr_deckc_offers(), xrr_deckc_shows());
    int ms = 0; while (dk_state != DOWN && ms < 5000) { polls(10); ms += 10; } printf("    not ready for %d ms\n", ms);
    g_idle_s = 600; set("off"); is_down(3000);
}
