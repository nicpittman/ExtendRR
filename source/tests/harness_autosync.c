/* harness_autosync.c -- ExtendRR bench: harness modes `automix_sync` and `automix_sync_refused`: SYNC is on on deck 2, that deck is its own
 * MASTER, and holds the tempo of a song from before. Included by harness.c after harness_automix.c, whose player, decks and stick it uses.
 *
 * On the evening of 25 December 2026 every song that Automix brought to such a deck came in too fast (137 for a song of 124). Here the ARM
 * library itself: SYNC is taken off with the function of its key, the tempo that stays is outside the slider's range (12 % at 10), and is set
 * free by way of WIDE. automix_sync_refused: one word of that function is another one: SYNC is left alone, and that is said.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int as_free(void) { return !tm_synced[1] && gf_held[1] == 99999; }

static int autosync_mode(const char *mode)
{
    int fails = 0, refused = !strcmp(mode, "automix_sync_refused"); pthread_t th;
    if (ax_start_player(&th, 0, "automix_key = off\n")) return 2;
    if (refused) W32(0x48ca8) = 0xe1a04003u;
    tm_synced[1] = 1; gf_held[1] = 1200; ax_master = 1;
    cv_play(1500); jf_play = 1; cv_play(1200); jf_put(0, 40 * AX_BEAT, 0);
    ax_cfg("automix = on\nautomix_style = quick\n");
    MCHECK(ax_until(ax_loaded2, 12000) && gf_tempo(1) == 1200 && !ax_syncs, "AS1 the next song is on deck 2, and SYNC there still holds + 12 %: nothing is changed before it is needed");
    int both = ax_until(ax_both, 45000), row = tm_row_[1], at = gf_tempo(1);
    if (refused) {
        MCHECK(both && ax_log("GLIDE_REFUSED 0x48ca8 holds e1a04003, expected e1a04002: SYNC stays as it is", 0) && !ax_syncs && tm_synced[1] && ax_log("AUTOMIX deck 2: SYNC does not go off", 0), "ASR1 the SYNC function is not the known one: never called, said in the log");
        goto done;
    }
    MCHECK(both && ax_syncs == 1 && as_free() && ax_log("GLIDE deck 2: SYNC left a tempo outside the range: set free", 0), "AS2 before the start SYNC is taken off, and the tempo it left is set free");
    MCHECK(at >= 195 && at <= 205 && row == 1, "AS3 deck 2 starts at deck 1's tempo (+ 2 %), and its TEMPO RANGE is the DJ's again"); printf("INFO tempo %d, range row %d, %d calls\n", at, row, ax_syncs);
    MCHECK(ax_until(ax_only2, 25000) && ax_log("AUTOMIX mix: deck 1 to 2, .*SYNC off and taken off", 0), "AS4 the mix, and its line in the log says so");
    ax_cfg("automix = off\nautomix_style = quick\n"); cv_play(6000);
    MCHECK(ax_log("AUTOMIX off: ", 5000) && !tm_synced[1] && ax_syncs == 1, "AS5 Automix is off: SYNC does not come back while that song is heard");
    jf_play2 = 0; cv_play(1000);
    MCHECK(ax_syncs == 2 && tm_synced[1] && ax_log("AUTOMIX deck 2: SYNC is on again, as it was", 0), "AS6 it stops: SYNC is on again, as the DJ had it");
done:
    MCHECK(!ax_bad, "AS7 no call with a value the player would not use, no song stopped while it was heard");
    MCHECK(ax_log("CORE_READY", 0) && ax_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    fflush(stdout); system("grep -E 'AUTOMIX|GLIDE' /dev/shm/extendrr/extendrr.log | cut -c1-260 | tail -40 | sed 's/^/    | /'");
    ax_end = 1; pthread_join(th, NULL);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
