/* harness_deckgive.c -- ExtendRR bench: harness modes `deckgive` and `deckgive_refused`: deck C's song goes on on deck 2 (src/mods/
 * deckc/dc_move.c). Included by harness.c after harness_deckc.c (deck C's song, sound and keys) and harness_automix.c (the known
 * words of the player's load, PLAY, pause and tempo).
 *
 * What is decided when is a host test (host_dcgive_test.c). Here the ARM library itself, once through, with every call it makes and
 * the values in it. Deck 2 behaves worse than expected of the player: a load takes 1.6 s, a start 35 ms, a place is 40 frames off.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int dg_loads, dg_places, dg_plays, dg_pauses, dg_bad, dg_heard_stop, dg_mts, dg_heard_mt, dg_busy, dg_wait, dg_state = 18; static volatile uint32_t dg_id = 12;
static float dg_level(void) { return dq_gain(1, 0x124); }
static int dg_isplay(void *dj, int ch) { if (dj != (void *)fake_dj) dg_bad++; return ch ? jf_play2 : jf_play; }
static void dg_play(void *dj, int ch, int a, int b, int c, int e) { dg_plays++; if (dj != (void *)fake_dj || ch != 1 || a || b != 1 || c || e != 1 || dg_state != 18 || jf_play2) dg_bad++; dg_wait = 7; }
static void dg_pause(void *dj, int ch, int a, int b, int c)
{
    dg_pauses++; if (dj != (void *)fake_dj || ch != 1 || a != 1 || b != 1 || c) dg_bad++;
    if (dg_level() > 0.01f) dg_heard_stop++;
    long at = dq_pos(1); jf_play2 = 0; dq_put(1, at, dq.rate[1]);
}
static int dg_load(int ch, const uint8_t *id, int how) { if (ch != 1 || how != 3 || id[1] != 2 || jf_play2) { dg_bad++; return 0; } dg_loads++; memcpy((void *)&dg_id, id + 4, 4); dg_state = 7; dg_busy = 320; return 1; }
static void dg_setpos(void *pl, long pos, int flag) { dg_places++; if (pl != jf_pl[1] || flag || jf_play2 || dg_state != 18) dg_bad++; dq_put(1, pos + 40, dq.rate[1]); }
static void *dg_run(void *arg)                   /* the player's own time, every 5 ms */
{
    (void)arg;
    for (;; usleep(5000)) {
        double r = 1 + gf_tempo(1) / 10000.0;
        if (dg_state == 7 && !--dg_busy) { dg_state = 18; dq_put(1, 0, r); }
        if (dg_wait && !--dg_wait) { long at = dq_pos(1); jf_play2 = 1; dq_put(1, at, r); }
        if (r != dq.rate[1]) dq_put(1, dq_pos(1), r);
        cv_load(0, 18, 101); cv_load(1, (unsigned)dg_state, dg_id);                              /* pr_sites() gave the records a new page */ cv_stat[1][1] = dg_state != 18 ? 0 : jf_play2 ? 2 : 3; cv_stat[1][5] = gf_bpm(0, 1, 1);
    }
    return NULL;
}
static void dg_mt(unsigned ch, int on) { uint8_t *f = (uint8_t *)cv_stat[1] + PS_FLAGS; dg_mts++; if (ch != 1 || (on != 0 && on != 1)) dg_bad++; if (dg_level() > 0.01f) dg_heard_mt++; *f = (uint8_t)(on ? *f | PS_MT_BIT : *f & ~PS_MT_BIT); }
static int dg_hold(int ms) { int n = g_onkey_calls; mk_key(0x410a, 1, 0, 0); usleep((unsigned)ms * 1000); mk_key(0x410a, 1, 2, 0); return g_onkey_calls - n; }
static void dg_twice(void) { dg_hold(1000); usleep(400000); dg_hold(1000); }                 /* the first one only asks */
static void dg_xf(float to) { static float at = 0.5f; for (int i = 0; i < 20; i++) { cv_cross(at + (to - at) * (float)(i + 1) / 20); usleep(30000); } at = to; }
static int dg_song3(void)                        /* a song on deck 3, in the room */
{
    dg_xf(0); dq_fresh(); if (dq_tap(0x4310, 2, 1) || !dt_wait("DECKC song: [0-9]+ beats", 8000)) return 0;
    usleep(1500000); dq_tap(0x4101, 1, 0); if (!dt_wait("DECKC plays from", 3000)) return 0;
    usleep(5000000); dg_xf(.9f); return 1;               /* it stays in the headphones, where the test listens */
}
static int deckgive_mode(const char *mode)
{
    pthread_t th, tr; int refused = !strcmp(mode, "deckgive_refused"), stray = 0; static uint32_t objs[2];
    fails = 0; tm_engine(); dq_player(); pr_sites();
    stub(0x43ec8, (void *)gf_set); stub(0x43f80, (void *)gf_get); stub(0x44248, (void *)gf_free); jf_tramp(0x5bbe4, 0xe590005c, 0xe3500000, 0, (void *)gf_sync);
    jf_tramp(0x7c540, 0xe92d40f8, refused ? 0xe1a04001 : 0xe1a04000, 0xe8bd40f8, (void *)dg_setpos);
    {   static const uint32_t W[][2] = GLIDE_WORDS, L[][2] = LAUNCH_WORDS, R[][2] = RADIO_WORDS;
        for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { fd_page(W[i][0] & ~0xfffu); W32(W[i][0]) = W[i][1]; }
        for (unsigned i = 0; i < sizeof R / sizeof *R; i++) { fd_page(R[i][0] & ~0xfffu); W32(R[i][0]) = R[i][1]; }
        for (unsigned i = 0; i < sizeof L / sizeof *L; i++) { fd_page(L[i][0] & ~0xfffu); W32(L[i][0]) = L[i][1]; } }
    {   /* each: the player's first words, its registers and stack given back, then the stand-in (as harness_automix.c) */
        static const uint32_t play[] = { 0xe92d4ff0, 0xe24dd004, 0xe1a00000, 0xe1a05001, 0xe1a04002, 0xe1a06003, 0xe28dd004, 0xe8bd4ff0, 0xe51ff004 },
            pause[] = { 0xe92d47f0, 0xe1a05001, 0xe1a00000, 0xe1a04002, 0xe1a06003, 0xe5dd8020, 0xe8bd47f0, 0xe51ff004 },
            is[] = { 0xe92d40f8, 0xe1a05001, 0xe8bd40f8, 0xe51ff004 },
            load[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe1a00004, 0xe28dd048, 0xe8bd41f0, 0xe51ff004 };
        static const uint32_t MT[][2] = { MT_CODE }; for (unsigned i = 0; i < sizeof MT / sizeof *MT; i++) { fd_page(MT[i][0] & ~0xfffu); W32(MT[i][0]) = MT[i][1]; }
        W32(0xbcd24) = 0xe51ff004u; W32(0xbcd28) = (uint32_t)(uintptr_t)dg_mt; __builtin___clear_cache((char *)0xbcd1c, (char *)0xbcd2c);         /* behind the two words it is known by */
        fd_page(0x138000);
        rd_code(0x43600, play, 9, (void *)dg_play); rd_code(0x437a0, pause, 8, (void *)dg_pause); rd_code(0x439e0, is, 4, (void *)dg_isplay); rd_code(0x138ae4, load, 8, (void *)dg_load); }
    __builtin___clear_cache((char *)0x43000, (char *)0x45000);
    sc_objects();
    for (int d = 0; d < 2; d++) { objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; ((uint8_t *)sc_inn[d])[0x99] = 0; }
    { uint32_t *ui = (uint32_t *)(uintptr_t)W32(0x187266c); ui[0x3c / 4] = (uint32_t)(uintptr_t)objs; ui[0x44 / 4] = 2; }
    tm_row_[0] = tm_row_[1] = 1; gf_set((void *)fake_dj, 0, 0.f); gf_set((void *)fake_dj, 1, -.3f);                        /* deck 2's slider is somewhere else */
    dq_put(0, 441000, 1); dq_put(1, 0, 1); jf_play = 1; jf_play2 = 0; cv_fader(1, 0); cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0;          /* the curve switch is on THRU */
    DQ_CFG("deckc_left = 500\ndeckc_fader = fader 1\ndeckc = mix\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    dq.on = 1; pthread_create(&th, NULL, dq_audio, NULL); pthread_create(&tr, NULL, dg_run, NULL);
    MCHECK(dt_wait("DECKC on", 8000) && !usleep(5000000) && dg_song3() && dq_intime(4000, 5000), "GV0 deck 3 plays in time with deck 1, deck 2 stands with its fader down");
    if (refused) {
        dg_twice(); usleep(1500000);
        MCHECK(!dg_loads && !dg_places && !dg_plays && dq_intime(5000, 5000), "GVR1 the function for the place is not the known one: nothing is asked of deck 2, deck 3 plays on"); goto done;
    }
    MCHECK(dg_hold(200) == 0 && (usleep(1500000), !dg_loads), "GV1 a short SYNC on the left is kept and moves no song");
    MCHECK(dg_hold(200) == 0 && (usleep(1500000), !dg_loads) && dq_intime(4000, 5000), "GV1a it switched SYNC off, as on decks 1 and 2, and the next one on again: deck 3 is in time");
    dg_hold(3000); usleep(1500000); MCHECK(!dg_loads && !jf_play2 && dq_intime(4000, 5000), "GV1b held once, for three seconds: it asks, no deck gets the song"); usleep(4000000);
    dq_fresh(); dg_twice();
    MCHECK(dt_wait("DECKC deck 2 is in time", 20000) && dg_loads == 1 && dg_id == 303 && dg_places >= 1 && dg_plays == 1 && !dg_pauses && !dg_bad && dg_mts == 1 && !(((uint8_t *)cv_stat[1])[PS_FLAGS] & PS_MT_BIT), "GV2 SYNC held: song 303 loaded, placed, started once and brought in time, Master Tempo off as on deck 3, each call with its known values");
    printf("    %d places, tempo of deck 2 %d of 10000, %s", dg_places, gf_tempo(1), ""); fflush(stdout); system("grep -a 'DECKC deck 2' /dev/shm/extendrr/extendrr.log | tail -2 | cut -c1-160");
    MCHECK(dt_wait("is in time: fader up: [+-][0-9]{1,4} us", 100) && dq_intime(4000, 5000), "GV3 it stands within some ms of deck 3, and deck 3 did not move by a hair meanwhile");
    { unsigned m = dq.master; usleep(300000); MCHECK(dq.master > m, "GV4 the room still hears deck 3"); }
    for (int i = 1; i <= 20; i++) { cv_fader(1, (float)i / 20); usleep(60000); }
    MCHECK(dt_wait("DECKC deck 2 has the song", 4000), "GV5 the fader is up: deck 2 has the song"); usleep(1000000);
    { unsigned m = dq.master; usleep(1000000); MCHECK(dq.master == m && jf_play2 && !dg_pauses, "GV6 the room hears decks 1 and 2 bit for bit, deck 2 plays on"); }
    DQ_SHOW(); usleep(3000000); MCHECK(dq_tap(0x4101, 1, 0) == 2 && dq_tap(0x410a, 1, 0) == 2 && dq_tap(0x4101, 2, 0) == 2, "GV7 PLAY and SYNC of both sides are the player's again");
    jf_play2 = 0; cv_fader(1, 0); usleep(300000); MCHECK(dg_song3(), "GV8 another round: a song on deck 3 again");
    dq_fresh(); dg_twice(); int there = dt_wait("DECKC deck 2 is in time", 20000); dg_hold(1000); usleep(500000);
    MCHECK(there && dg_pauses == 1 && !dg_heard_stop && !jf_play2 && dq_threads(&stray) >= 4 && dq_intime(4000, 5000), "GV9 SYNC held once more: called off, deck 2 stops unheard, deck 3 plays on in time");
    DQ_CFG("deckc = off\n"); MCHECK(dq_gone(6000) && !dg_bad, "GV10 off: nothing left");
done:
    printf("    %u blocks, %d loads, %d places, %d starts, %d stops, %d wrong\n", dq.blocks, dg_loads, dg_places, dg_plays, dg_pauses, dg_bad); DQ_SHOW();
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
