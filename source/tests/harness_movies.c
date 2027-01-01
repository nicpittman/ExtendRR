/* harness_movies.c -- ExtendRR bench: long films and clips from the stick (src/mods/movies). Modes:
 * movies            the rows, the folders, the list, a clip, a film with its sound, the keys, PLAY, a deck that starts, the screen saver's timers, All mods off
 *                   and with a side that has no song: its PLAY, CUE and wheel, a song that is started while the wheel turns
 * movies_nofile     no folder MOVIES: no word of them, not one word of the player changed
 * movies_refused    only clips on the stick, and a player whose master is another one: the rows are there, none starts, nothing is changed
 * movies_keep       with Song rescue on: who gets the stick. A deck first, then the film, then the copy of a song
 * The films are movie_plain.h's: one grey for each picture. Uses the stand-ins of harness_clip.c and harness_lizard.c: included after them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "movie_plain.h"
static uint32_t mo_ssm[64]; static volatile uint32_t mo_clock = 5000000;
static int64_t mo_now(void) { return ((int64_t)99 << 32) + mo_clock; }
static void mo_timers(void)                      /* the screen saver's and the standby's, both in the middle of their time */
{
    static const uint32_t get[5] = { 0xe3023d70, 0xe3403187, 0xe5933110, 0xe5930078, 0xe12fff1e };
    uint32_t now[6] = { 0xe92d4070, 0xe24dd010, 0xe28dd010, 0xe8bd4070, 0xe51ff004, (uint32_t)(uintptr_t)mo_now };      /* its two first words, taken back, and on to ours */
    map_page(0x328000); map_page(0x478000);
    memcpy((void *)0x28d2fc, get, sizeof get); memcpy((void *)0x3280ec, now, sizeof now);
    __builtin___clear_cache((char *)0x28d2fc, (char *)0x28d2fc + sizeof get); __builtin___clear_cache((char *)0x3280ec, (char *)0x3280ec + sizeof now);
    mo_ssm[0] = 0x478e80; mo_ssm[0x38 / 4] = mo_clock - 200000; mo_ssm[0x40 / 4] = 300000;
    ((uint32_t *)(uintptr_t)W32(0x1872d70 + 0x110))[0x78 / 4] = (uint32_t)(uintptr_t)mo_ssm;
    W32(0x478eb0 + 12) = 0x24318c; g_pm_obj[0] = 0x478eb0; g_pm_obj[0x50 / 4] = mo_clock - 100000; g_pm_obj[0x58 / 4] = 0;
}
static int mo_most = 6000;                       /* ms until its first picture */
static int mo_go(int folder, int by)             /* the menu, the list, the folder so many further down, that film further down in it */
{
    mk_open(); if (!mk_row("More", "Movie list")) return 0;
    mk_press(0x4206); cv_play(300); for (; folder; folder -= folder > 0 ? 1 : -1) mk_turn(folder > 0 ? 1 : -1);
    mr_read(200); if (strncmp(mr.row, "folder ", 7)) return 0;
    mk_press(0x4206); cv_play(300); if (!strncmp(mr.row, "folder ", 7)) return 0;
    for (; by; by -= by > 0 ? 1 : -1) mk_turn(by > 0 ? 1 : -1);
    mr_read(200); mk_press(0x4206); int up = cq_wait(1, mo_most); mr.open = 0; return up;
}
static int mo_start(int by) { return mo_go(0, by); }
static int mo_ends(void) { int ok = cq_wait(0, 1500); cv_play(400); return ok && !thread_named("xrr-movie") && !lz_heard(200); }
static uint32_t mo_count[2];                     /* the wheels, as the player's panel reports them: steps, speed, its own count */
static volatile int mo_spins, mo_steps, mo_most_us;
static int mo_jog(int d, int steps, float v)     /* 1 = the player got it */
{
    uint8_t k[40]; typedef int (*okf)(void *, void *); int n = g_onkey_calls; memset(k, 0, sizeof k);
    k[8] = 0x05; k[9] = 0x43; k[10] = (uint8_t)(d + 1); k[11] = 4; mo_count[d] = (uint16_t)(mo_count[d] + (unsigned)steps); memcpy(k + 12, &steps, 4); memcpy(k + 16, &v, 4); memcpy(k + 20, &mo_count[d], 4);
    ((okf)(uintptr_t)W32(0x4771d4))((void *)0x1234, k); return g_onkey_calls - n;
}
static int mo_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int)(t.tv_sec % 1000 * 1000000 + t.tv_nsec / 1000); }
static void *mo_spinner(void *none) { (void)none; while (mo_spins) { int t = mo_us(); mo_jog(0, 9, 1.f); t = mo_us() - t; if (t > mo_most_us) mo_most_us = t; mo_steps++; usleep(10000); } return NULL; }
#define MO_REC(d) W32(0x1e291a4 + 0x1610 + (d) * 0x5c)      /* a deck's load record: 1 = empty, 18 = a song is on it */
#define MO_CFG "slip = off\nmenu_rows = on\n"

/* What Song rescue copies while the film fetches: looked at every millisecond */
static int (*mo_reads)(void), (*mo_part)(int); static volatile int mo_look, mo_film_ms, mo_free_ms, mo_beside, mo_between;
static void *mo_looker(void *none)
{
    int was = mo_part(0), run = 0, t = mo_us(); (void)none;
    while (mo_look) {
        usleep(1000); int now = mo_us(), ms = (now - t) / 1000, p = mo_part(0); if (ms < 1) continue;
        t = now; run = mo_reads() ? run + ms : 0;
        if (run) mo_film_ms += ms; else mo_free_ms += ms;
        if (p > was) { if (run > 15) mo_beside += p - was; else mo_between += p - was; }      /* 15 ms: the piece that was on its way when the film began to ask */
        was = p;
    }
    return NULL;
}
static int movies_keep(void)
{
    pthread_t th, look; int n, i;
    fails = 0; pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); ke_player(); lz_player(); mo_timers();
    system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt; mkdir " LZ_STICK "/MOVIES"); mp_film(LZ_STICK "/MOVIES/one.rrmovie", "First film", 6000, 2, 0);
    ke_load(0); ke_load(1); ke_plays(0, 0); ke_plays(1, 0); MO_REC(1) = 1;
    cv_cfg("off", MO_CFG "movies = on\n"); if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    mo_reads = (int (*)(void))ar_find("xrr_movie_reads"); mo_part = (int (*)(int))ar_find("xrr_keep_percent"); pthread_create(&th, NULL, lz_audio, NULL); cq_plays(0, 0); cq_plays(1, 0); cv_play(3000);
    n = mo_start(0); MCHECK(n && mo_reads && mo_part && LZ_LOG("MOVIE film 1 from 0 s"), "MK1 a song is on deck 1 and stands, deck 2 is empty: the film starts"); if (!mo_reads || !mo_part) goto done;
    for (i = 0; i < 300 && mo_reads(); i++) usleep(10000); MCHECK(i < 300 && cq_sounds(300), "MK2 it has what it shows next: it does not need the stick");
    dt_decks(0, 0, 1000, 0); cv_play(200); cv_cfg("off", MO_CFG "movies = on\nkeep_songs = on\n"); n = dt_wait("KEEP ready", 5000); { static uint8_t b[12288]; ke_slot_read(0, 0, b, 12288); }
    mk_key(0x4103, 1, 0, 0); mk_key(0x4206, 1, 4, 1); mk_key(0x4103, 1, 2, 0); cv_play(300); MCHECK(n && mo_reads() && !mo_part(0), "MK3 deck 1 needs its stick: the film waits for it after a jump, and not one piece of the song is copied");
    mo_look = 1; pthread_create(&look, NULL, mo_looker, NULL); dt_decks(0, 0, 800000, 0);
    for (i = 0; i < 24 && mo_part(0) < 100; i++) { mk_key(0x4103, 1, 0, 0); mk_key(0x4206, 1, 4, i & 1 ? -1 : 1); mk_key(0x4103, 1, 2, 0); usleep(i < 12 ? 60000 : 150000); }
    printf("    INFO %d jumps: the film fetched for %d ms, the stick was free for %d ms; of the song %d %% came in the free time, %d %% while the film fetched\n", i, mo_film_ms, mo_free_ms, mo_between, mo_beside);
    MCHECK(mo_film_ms > 300 && !mo_beside, "MK4 the deck has enough: while the film fetches not one piece of the song is copied");
    for (i = n = 0; i < 100 && n < 10; i++) { int p = mo_part(0); usleep(100000); n = p == mo_part(0) ? n + 1 : 0; } mo_look = 0; pthread_join(look, NULL); printf("    INFO %d %% of the song are in memory\n", mo_part(0)); MCHECK(LZ_LOG("KEEP deck 1: in memory, 6890 KB") && mo_part(0) == 100 && mo_between > 15 && !mo_beside, "MK5 what a deck that stands is to have (all of its song, when no deck that plays needs the room) is copied in between, while the film runs");
    MCHECK(cq_moves() && cq_sounds(600) && thread_named("xrr-movie"), "MK6 the film moves and is heard"); MCHECK(ke_same(0), "MK7 the deck reads its song, byte for byte");
    n = cq_push(0x4101, 1); MCHECK(n == 2 && mo_ends() && LZ_LOG("PLAY or CUE"), "MK8 PLAY on deck 1: the player's, the film is over"); MCHECK(!mo_reads() && !LZ_LOG("CRASH|SIGSEGV"), "MK9 and nobody waits for it");
done:
    lz.stop = 1; pthread_join(th, NULL);
    system("grep -E 'MOVIE|KEEP' /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-230 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
static int movies_mode(const char *mode)
{
    if (!strcmp(mode, "movies_keep")) return movies_keep();
    pthread_t th; int n, none = !strcmp(mode, "movies_nofile"), words = !strcmp(mode, "movies_refused");
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); lz_player(); mo_timers();
    if (words) { W32(0x7629c) = 0xe3530001u; memcpy(lz_was[1], (void *)0x76000, 4096); }
    system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt");
    if (!none) { system("mkdir " LZ_STICK "/CLIPS"); mp_clip(LZ_STICK "/CLIPS/Short one.rrclip", 400, 1, 0);      /* 20 s, 1.2 MB: the decks here always need the stick, so each 64 KB waits 0.4 s, 8 s in all */ }
    if (!none && !words) { system("mkdir " LZ_STICK "/MOVIES"); mp_film(LZ_STICK "/MOVIES/one.rrmovie", "First film", 2400, 2, 0); mp_film(LZ_STICK "/MOVIES/two.rrmovie", "Second film", 90, 1, 0); }
    cv_cfg("off", none || words ? MO_CFG "movies = on\n" : MO_CFG);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, lz_audio, NULL);
    cq_plays(0, 0); cq_plays(1, 0); cv_play(3000);
    if (none) {
        mk_open(); n = mk_row("More", "Movies"); mk_shut(); mk_open(); n += mk_row("More", "Movie list"); mk_shut();
        MCHECK(!n && !LZ_LOG("MOVIE ") && lz_untouched() && !thread_named("xrr-movie") && LZ_LOG("MODULE movies (ON|READY)"), "MN1 no film on the stick: no row, no thread, nothing changed");
        goto done;
    }
    if (words) {
        mk_open(); n = mk_row("More", "Movie list"); mk_shut(); MCHECK(n && LZ_LOG("MOVIE 0 films and 1 clips"), "MR0 only a clip on the stick: the list is there");
        int up = mo_start(0); MCHECK(!up && LZ_LOG("MOVIE_REFUSED there is no way into the sound") && lz_untouched() && !thread_named("xrr-movie"), "MR1 the master is another one: none starts, the log says why, nothing is changed");
        MCHECK(cq_push(0x4101, 1) == 2 && cq_push(0x4206, 1) == 2, "MR2 the keys are the player's"); goto done;
    }
    MCHECK(LZ_LOG("MOVIE 2 films and 1 clips, 0 more do not play") && lz_untouched(), "MO1 two films and a clip are found, nothing is changed");
    mk_open(); n = mk_row("More", "Movie list"); mk_shut(); MCHECK(!n, "MO2 off: no list");
    n = mk_choose("More", "Movies", 0); cv_play(600); MCHECK(n && LZ_LOG("SETTING movies = on"), "MO3 switched on in the menu");
    cq_plays(1, 1); cv_play(200); n = mo_start(0); MCHECK(!n && !thread_named("xrr-movie"), "MO4 a deck plays: PUSH starts nothing"); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); mr.open = 1; mk_shut(); cq_plays(1, 0); cv_play(500);
    n = mo_start(0); MCHECK(n && LZ_LOG("MOVIE film 1 from 0 s"), "MO5 the folder MOVIES, PUSH: the first film fills the screen"); MCHECK(cq_moves() && cq_sounds(600) && lz.peak > 0.02f && lz.peak < 0.35f, "MO6 it moves and is heard, no louder than it should be"); printf("    INFO peak %.3f\n", (double)lz.peak);
    MCHECK(mo_ssm[0x38 / 4] == mo_clock && g_pm_obj[0x50 / 4] == mo_clock - 100000, "MO7 the screen saver's time begins anew, the standby's timer does not run and is left alone");
    n = cq_push(0x4206, 1); cv_play(300); int g = cq_grey(), q = lz_heard(300); cv_play(600); MCHECK(!n && !q && g >= 0 && g == cq_grey(), "MO8 push: kept, it stands, silent"); cq_push(0x4206, 1); cv_play(300); MCHECK(cq_moves() && cq_sounds(300), "MO9 push: it goes on");
    n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); mk_key(0x4206, 1, 4, 1); cv_play(700); MCHECK(n == g_onkey_calls && cq_moves(), "MO10 two turns: kept, and it runs on");
    n = cq_push(0x4207, 0); MCHECK(!n && mo_ends() && cv_boot() && LZ_LOG("film 1 ends after .* s at (1[6-9]|2[0-9]|3[0-9]) s: BACK"), "MO11 BACK: kept, the player's own screen is back, 20 s further on");
    n = cq_push(0x4206, 1); MCHECK(n == 2, "MO12 after it the knob is the player's");
    n = mo_start(0); MCHECK(n && LZ_LOG("MOVIE film 1 from (1[4-9]|2[0-9]|3[0-9]) s"), "MO13 again: it goes on where it was");
    n = cq_push(0x4101, 1); int e = mo_ends(); MCHECK(n == 2 && e && LZ_LOG("PLAY or CUE"), "MO14 PLAY: the player's, and the film is over");
    mo_start(0); cq_plays(1, 1); e = mo_ends(); MCHECK(e && LZ_LOG("a deck plays"), "MO15 a deck starts by itself: over"); cq_plays(1, 0); cv_play(300);
    mo_start(0); cv_shift_back(0); e = mo_ends(); MCHECK(e && cv_boot() && LZ_LOG("the picture was put away"), "MO16 SHIFT + BACK: over"); cv_play(500);
    n = mo_start(1); MCHECK(n && LZ_LOG("MOVIE film 2 from 0 s"), "MO17 the second film"); cv_play(6500); MCHECK(mo_ends() && cv_boot() && LZ_LOG("film 2 ends after .* it was over"), "MO18 runs to its end, and the player's screen is back");
    mo_most = 16000; n = mo_go(1, 0); MCHECK(n && LZ_LOG("MOVIE clip 3 from 0 s") && cq_moves() && cq_sounds(600) && lz.peak < 0.35f, "MO20 the folder CLIPS, PUSH: the clip fills the screen, it moves and is heard");
    n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(700); MCHECK(n == g_onkey_calls && cq_moves() && cq_sounds(300), "MO21 a turn: kept, and it runs on");
    n = cq_push(0x4101, 1); e = mo_ends(); MCHECK(n == 2 && e && cv_boot() && LZ_LOG("clip 3 ends after .* s at 1[1-9] s: PLAY or CUE"), "MO22 PLAY: the player's, the clip is over at once, 10 s further on"); cv_play(500);
    n = mo_go(0, 0); MCHECK(n && LZ_LOG("MOVIE clip 3 from 0 s"), "MO23 again: from its start"); n = cq_push(0x4207, 0); MCHECK(!n && mo_ends() && cv_boot(), "MO24 BACK: kept, the player's own screen is back"); cv_play(500);
    /* a side without a song: its keys are the film's */
    MO_REC(0) = 1; MO_REC(1) = 6; mo_most = 6000; n = mo_go(-1, 0); MCHECK(n && LZ_LOG("MOVIE film 1 from"), "MO30 no song on either side: the first film"); cv_play(600);
    n = cq_push(0x4101, 1); cv_play(300); q = lz_heard(300); MCHECK(!n && !q && thread_named("xrr-movie"), "MO31 PLAY: kept, it stands, silent"); n = cq_push(0x4102, 2); cv_play(200); MCHECK(!n && thread_named("xrr-movie"), "MO32 CUE on the other side: kept"); n = cq_push(0x4101, 2); cv_play(300); MCHECK(!n && cq_moves() && cq_sounds(300), "MO33 PLAY there: it goes on");
    for (n = e = q = 0; n < 60; n++) { e += mo_jog(0, 6, .8f); usleep(16000); if (n == 20) lz.heard = 0; if (n == 59) q = (int)lz.heard; } MCHECK(!e && !q, "MO34 the wheel: the player gets none of it, silent while it turns"); mo_jog(0, 0, 0); cv_play(700); MCHECK(cq_moves() && cq_sounds(300), "MO35 it rests: the film plays on");
    n = cq_push(0x4102, 1); cv_play(300); g = cq_grey(); cv_play(400); MCHECK(!n && g >= 0 && g == cq_grey() && !lz_heard(200), "MO36 CUE while it plays: back to the cue point, it stands there"); cq_push(0x4101, 1); cv_play(400);
    MO_REC(1) = 18; cv_play(300); pthread_t sp; mo_spins = 1; pthread_create(&sp, NULL, mo_spinner, NULL); cv_play(500); MCHECK(mo_steps > 10 && thread_named("xrr-movie"), "MO37 a song is on deck 2, the wheel of deck 1 turns the film");
    n = g_onkey_calls; int t = mo_us(); mk_key(0x4101, 2, 0, 0); t = mo_us() - t; n = g_onkey_calls - n; usleep(12000); q = lz_heard(30); mk_key(0x4101, 2, 2, 0); e = mo_ends(); printf("    INFO PLAY while the wheel turns: %d us in all until the player had it, %d steps, the longest %d us\n", t, mo_steps, mo_most_us);
    MCHECK(n == 1 && !q && e && cv_boot(), "MO38 PLAY on deck 2: the player has it with the press itself, the film is silent and over, though the wheel turns on"); mo_spins = 0; pthread_join(sp, NULL); mo_jog(0, 0, 0); cv_play(400); MCHECK(mo_jog(0, 2, .3f) == 1 && mo_jog(1, 2, .3f) == 1, "MO39 the wheels are the player's"); mo_jog(0, 0, 0); mo_jog(1, 0, 0);
    MO_REC(0) = MO_REC(1) = 18; cv_play(300);
    n = system("grep MOVIE /dev/shm/extendrr/extendrr.log | grep -qE 'rrmovie|rrclip|First film|Second film|Short one'"); MCHECK(n != 0, "MO25 no name of a file is in the log");
    mo_most = 6000; mo_go(-1, 0); mk_choose("MODS", "All mods", 0); cv_play(900); MCHECK(mo_ends() && !LZ_LOG("CRASH|SIGSEGV") && lz.over == 0, "MO19 the menu ends it; All mods off");
done:
    lz.stop = 1; pthread_join(th, NULL);
    system("grep -E 'MOVIE|MODULE movies|SETTING|MENU_ROW.*Movi|CDJVIEW_(SHOWN|SET|REF)' /dev/shm/extendrr/extendrr.log | tail -50 | cut -c1-230 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
