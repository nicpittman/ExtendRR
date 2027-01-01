/* harness_radio.c -- ExtendRR bench: harness modes `radio`, `radio_refused` (RR Radio, src/mods/radio, on the engine of
 * src/mods/automix). Included by harness.c after harness_automix.c: its decks, its sound and its keys.
 *
 * Which songs come is a host test (host_radiopick_test.c, host_radio_test.c), and so is every moment a hand can take over in
 * (host_automix_test.c, host_automixmod_test.c). Here the ARM library itself, once through: the free deck, a song that starts
 * by itself, a touch and how it goes on, the line, both switches, the stick pulled.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define RD_ON "radio = on\nautomix_style = quick\n"
static int rd_line(void) { return ffb_var.xres == 536 && ffb_var.yres == 18 && ffb_y == 142 && ffb_blank == FB_BLANK_UNBLANK; }
static int rd_still2(void) { return ax_state[1] == 18 && !jf_play2; }
static int rd_out(void) { return !jf_play && !jf_play2; }
static int rd_play1(void) { return jf_play && !jf_play2; }
static int radio_mode(const char *mode)
{
    int fails = 0, refused = !strcmp(mode, "radio_refused"), n, l; pthread_t th;
    if (ax_start_player(&th, refused, refused ? "radio = on\n" : "automix_key = off\n")) return 2;
    cv_play(1500); jf_play = 1; cv_play(1200);
    if (refused) {
        cv_play(3000);
        MCHECK(ax_log("RADIO_REFUSED 0x27794c holds ebf72f94, expected ebf72f93", 0) && ax_log("MODULE radio REFUSED", 0), "RR1 the pause of the PLAY key is not the known one: refused, logged");
        MCHECK(W32(0x3c9418) == 0x79b08 && !ax_loads && !ax_plays && !ax_pauses && !ax_log("AUTOMIX ready", 0) && !ax_box() && !rd_line(), "RR2 nothing is patched, nothing is loaded, nothing on the screen");
        MCHECK(ax_tap(0x4211, 1, 0, 60) == 2 && ax_tap(0x410a, 1, 1, 60) == 2, "RR3 TRACK SEARCH and SHIFT + SYNC are the player's");
        goto done;
    }
    MCHECK(W32(0x3c9418) == 0x79b08 && !ax_loads && !ax_log("AUTOMIX on", 0), "R1 all off: a song plays and nothing happens");
    MCHECK(mx_log("open rc=0, tracks 200 \\(rc=0\\)"), "R2 bench: the stick is read, 200 songs");
    jf_put(0, 4 * AX_BEAT, 0); ax_auto = 1;
    ax_cfg(RD_ON);
    MCHECK(ax_log("AUTOMIX ready", 4000) && ax_until(ax_loaded2, 8000) && ax_loads == 1 && ax_log("SONGS copied from USB1: 200,", 0) && jf_play, "R3 Radio on: the next song is loaded on the other deck, the one that plays goes on");
    MCHECK(ax_until(rd_still2, 3000) && ax_pauses >= 1 && !ax_heard, "R4 AUTO CUE is off, so it starts by itself: unheard, and it is stopped again"); ax_auto = 0;
    MCHECK(ax_until(ax_box, 3000), "R5 the window is there");
    MCHECK(ax_tap(0x4207, 0, 1, 60) == 0 && ax_log("AUTOMIX_KEY BACK: the window is its line", 1000) && !ax_log("SETTING radio = off|AUTOMIX Radio off", 0), "R6 SHIFT + BACK folds the window into its line, the player does not get it, Radio stays on"); cv_play(300);
    n = ax_plays + ax_pauses; l = ax_loads;
    MCHECK(ax_tap(0x411f, 1, 0, 60) == 2 && !ax_log("AUTOMIX .*yours", 600) && jf_play, "R7 SEARCH on the deck that plays: the player gets it, and the next mix is planned anew");
    MCHECK(ax_tap(0x4102, 1, 0, 60) == 2 && ax_log("AUTOMIX .*yours \\(0, 7\\)", 1000) && jf_play, "R7b CUE there: the player gets it, the mix is the hand's");
    cv_play(4000); int still = !ax_log("AUTOMIX goes on", 0) && ax_plays + ax_pauses == n; jf_put(0, 20 * AX_BEAT, 0);
    MCHECK(still && ax_log("AUTOMIX goes on", 7000) && ax_loads == l && !ax_log("SETTING radio = off|AUTOMIX Radio off", 0), "R8 eight seconds later it goes on by itself, with the same next song");
    ax_cfg(RD_ON "radio_play = everything\nradio_order = faster\n"); for (int i = 0; i < 60 && ax_loads == l; i++) cv_play(100);
    MCHECK(ax_loads == l + 1 && jf_play && ax_until(rd_still2, 6000), "R9 its settings are changed while it runs: another next song, and it stays on");
    ax_start = 0; MCHECK(ax_until(ax_both, 45000) && (fabs(ax_start - 32) < .1 || fabs(ax_start - 96) < .1), "R10 it mixes: deck 2 starts 8 bars before deck 1's phrase ends"); printf("INFO at beat %.3f of deck 1\n", ax_start);
    MCHECK(ax_until(ax_only2, 25000) && ax_until(ax_loaded1, 10000), "R11 the old song is out, the next one is on deck 1");
    cv_play(1000); ax_tap(0x410a, 1, 1, 60); cv_play(400); n = ax_tap(0x4206, 0, 0, 900); jf_put(1, 0, 0); cv_play(9000); ax_tap(0x410a, 1, 1, 60); cv_play(1200);            /* a long PUSH: this song to its end, and that is a minute away. What SHIFT + SYNC opened it puts away */
    MCHECK(!n && rd_line() && ax_tap(0x4206, 0, 0, 60) == 2, "R12 put away it is one line between the two waveforms, and the knob is the player's");
    MCHECK(ax_tap(0x410a, 1, 1, 60) == 0 && ax_until(ax_box, 1000) && !ax_log("AUTOMIX Radio off", 0), "R16 SHIFT + SYNC: the line opens to the window, and Radio stays on");
    cv_play(600); MCHECK(ax_tap(0x410a, 1, 1, 60) == 0 && ax_until(rd_line, 1000) && !ax_log("AUTOMIX Radio off", 0), "R17 again: the window is put away");
    ax_cfg(RD_ON "practice = 2\n");                                       /* note 7: beatmatching is chosen while Radio is on */
    MCHECK(ax_log("PRACTICE asks: RADIO on", 5000) && !ax_log("PRACTICE on", 600), "R18 beatmatching while Radio is on: it asks first, and does not start over it"); cv_play(300);
    MCHECK(ax_tap(0x4207, 0, 0, 60) == 0 && ax_log("PRACTICE not started: RADIO on", 1500) && !ax_log("SETTING radio = off|PRACTICE on", 0) && jf_play2, "R19 BACK is no: Radio stays, the song plays on, the player does not get the key");
    cv_play(1500); ax_cfg(RD_ON "# again\npractice = 3\n"); cv_play(3000);
    MCHECK(ax_tap(0x4206, 0, 0, 60) == 0 && ax_log("PRACTICE yes: RADIO off", 1500) && ax_log("SETTING radio = off", 1500) && ax_log("PRACTICE on, level 3", 20000) && jf_play2, "R20 PUSH is yes: Radio goes off, then practice starts, the song plays on");
    ax_cfg(RD_ON); MCHECK(ax_log("PRACTICE off after", 4000) && !ax_until(ax_never, 2500), "R21 practice off, Radio on again");
    ax_tap(0x410a, 1, 1, 60); cv_play(600);
    cv_play(600); MCHECK(ax_tap(0x410a, 1, 1, 1100) == 0 && ax_log("AUTOMIX Radio off by SHIFT . SYNC", 0) && ax_log("SETTING radio = off", 1500) && jf_play2, "R13 SHIFT + SYNC held: Radio off, the song plays on"); cv_play(6500);
    MCHECK(!rd_line() && !ax_box() && ax_tap(0x410a, 1, 1, 60) == 0 && ax_log("AUTOMIX Radio on by SHIFT . SYNC", 1500), "R14 nothing on the screen any more; SHIFT + SYNC: Radio on again");
    ax_cfg(RD_ON "auto_change = manual\n"); MCHECK(ax_log("AUTOMIX way: Radio, manual", 3000) && ax_until(ax_loaded1, 10000) && jf_play2, "R22 Change: MANUAL, the next song is on deck 1");
    jf_put(1, (AX_BEATS - 8) * AX_BEAT, 0); n = ax_plays; int out = ax_until(rd_out, 12000); for (int i = 0; i < 50; i++) { cv_play(100); out &= rd_out(); }
    printf("INFO out and silent %d, PLAY sent %d times\n", out, ax_plays - n); MCHECK(out && ax_plays == n && !ax_log("AUTOMIX Radio off: (That was|No song)", 0), "R23 the song ends: nothing starts by itself, and it is still on");
    ax_cfg(RD_ON "auto_change = just start\n"); MCHECK(ax_log("AUTOMIX way: Radio, just start", 3000) && ax_until(rd_play1, 6000), "R24 Change: JUST START, and the song that stands there starts");
    ax_cfg(RD_ON "auto_change = mix\n"); ax_log("AUTOMIX way: Radio, mix", 3000);
    cv_play(3000); system("rm -rf " MX_MEDIA "/usb1");
    for (int i = 0; i < 90 && !ax_log("AUTOMIX Radio off: (That was|No song)", 0); i++) {      /* the songs are short from now on */
        for (int d = 0; d < 2; d++) if ((d ? jf_play2 : jf_play) && ax_beat(d) < AX_BEATS - 12) jf_put(d, (AX_BEATS - 8) * AX_BEAT, 0);
        cv_play(1000);
    }
    printf("INFO bad %d, stopped while heard %d\n", ax_bad % 100, ax_bad / 100);
    MCHECK(ax_log("AUTOMIX Radio off: (That was the last song|No more songs load)", 0) && !ax_bad, "R15 the stick is pulled out: the song ends, Radio is off and says why");
done:
    MCHECK(ax_log("CORE_READY", 0) && ax_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    fflush(stdout);
    system("grep -E 'AUTOMIX|RADIO|SETTING radio' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -60 | sed 's/^/    | /'");
    ax_end = 1; pthread_join(th, NULL);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
