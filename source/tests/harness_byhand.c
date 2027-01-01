/* harness_byhand.c -- ExtendRR bench: harness mode `automix_byhand`: LOAD is pressed while AUTOMIX loads a song of its own.
 * Included by harness.c after harness_automix.c, whose player, decks and stick it uses.
 *
 * What was seen on the player on 26 December 2026: the press came 0.4 s after Automix had asked for its song, and was lost. Here the ARM
 * library itself, with the keys as the player's key thread brings them. Every case and every message: host_loadhand_test.c,
 * host_automixload_test.c and host_songlist_test.c. A song takes about 2 s to load here (0.65 to 4.1 s on the player).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int bh_want, bh_deck;
static int bh_loads(void) { return ax_state[bh_deck] == 7; }
static int bh_there(void) { return ax_state[bh_deck] == 18 && (int)ax_id[bh_deck] == bh_want; }

static int byhand_mode(void)
{
    int fails = 0; pthread_t th; char at[160];
    ax_slow = 340;
    if (ax_start_player(&th, 0, "automix_key = off\nmenu_style = professional\n")) return 2;
    cv_play(1500); jf_play = 1; cv_play(1200);
    MCHECK(mx_log("open rc=0, tracks 200 \\(rc=0\\)"), "BH0 bench: the stick is read, 200 songs, one of them plays on deck 1");
    sl_hold(0x0208, 1000); sl_hold(0x4207, 800); mx_mark(); mx_press(0x4206, 0); for (int i = 0; i < 5; i++) mk_turn(1);
    MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=0 n=200 cur=0"), "BH1 our list is open, a song is marked"); bh_want = 244;        /* by title: Alpha, Alpha 10 .. Alpha 14 */
    jf_put(0, 40 * AX_BEAT, 0); mx_mark(); bh_deck = 1;
    ax_cfg("automix = on\nautomix_style = quick\nmenu_style = professional\n");
    int began = ax_until(bh_loads, 12000), own = (int)ax_id[1]; if (own == bh_want) { mk_turn(1); bh_want += 11; }
    cv_play(400); mx_press(0x4310, 2);
    snprintf(at, sizeof at, "BRW_LOAD deck=2 id %d by hand: the deck is loading .state 7., kept", bh_want);
    MCHECK(began && ax_loads == 1 && ax_state[1] == 7 && mx_log(at) && ax_loads <= 2, "BH2 Automix loads its song on deck 2, LOAD 2 comes 0.4 s later: kept, the player is not asked while the deck loads");
    int there = ax_until(bh_there, 12000); snprintf(at, sizeof at, "BRW_LOAD deck=2 confirmed: .* id %d", bh_want);
    MCHECK(there && ax_loads == 2 && mx_log(at), "BH3 the deck has finished: the DJ's song is loaded by itself"); printf("INFO Automix had id %d, the DJ's is %d, deck 2 has %d after %d loads\n", own, bh_want, (int)ax_id[1], ax_loads);
    cv_play(5000);
    MCHECK(ax_loads == 2 && bh_there() && ax_log("AUTOMIX .*a song loaded by hand is the next one", 0), "BH4 Automix takes it as the next one and loads no other");
    MCHECK(ax_until(ax_both, 45000) && (int)ax_id[1] == bh_want && ax_until(ax_only2, 25000), "BH5 and mixes it in");

    bh_deck = 0; began = ax_until(bh_loads, 12000); own = (int)ax_id[0]; int l = ax_loads; mx_mark(); cv_play(300); mx_press(0x4310, 1); int kept = mx_log("BRW_LOAD deck=1 id .* by hand: the deck is loading"); mx_press(0x4207, 0);
    MCHECK(began && kept && mx_log("BRW_LOAD deck=1 the kept press .* taken back") && mx_quiet("BRW_VIEW"), "BH6 LOAD 1 while Automix loads there, then BACK: taken back, and the list stays where it is");
    bh_want = own; there = ax_until(bh_there, 12000); cv_play(3000);
    MCHECK(there && ax_loads == l && (int)ax_id[0] == own, "BH7 Automix's own song stays");
    MCHECK(!ax_bad, "BH8 no call the player would not take: none while a deck loads, none on a deck that plays");
    MCHECK(ax_log("CORE_READY", 0) && ax_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    fflush(stdout); system("grep -E 'AUTOMIX|BRW_LOAD' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -60 | sed 's/^/    | /'");
    ax_end = 1; pthread_join(th, NULL);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
