/* harness_guard.c -- ExtendRR bench: harness modes `tguard` and `tguard_refused` (tempo slider guard, src/mods/guard).
 * Included by harness.c after harness_glide.c: the decks, the tempo sum and the slider are that file's. Here the player's end of
 * the key stream is a stand-in that takes the number out of the event as it arrives there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static float gd_move(int d, float v)                                /* the slider; the number the player gets */
{
    static uint8_t b[40]; int n = g_onkey_calls;
    memset(b, 0, sizeof b); b[8] = 0x09; b[9] = 0x41; b[10] = (uint8_t)(d + 1); b[11] = 5; memcpy(b + 16, &v, 4);
    ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, b);
    if (g_onkey_calls != n + 1) return 99;
    memcpy(&v, b + 16, 4); gf_set((void *)fake_dj, d, v); return v;
}
static float gd_slide(int d, float a, float z) { float o = 0; int n = (int)((z > a ? z - a : a - z) * 200) + 1; for (int i = 1; i <= n; i++) { usleep(8000); o = gd_move(d, i == n ? z : a + (z - a) * (float)i / (float)n); } return o; }
static int gd_is(float a, float b) { return a - b < 0.0005f && b - a < 0.0005f; }

static int guard_mode(const char *mode)
{
    static const uint32_t W[][2] = { GUARD_CODE };
    int fails = 0, refused = !strcmp(mode, "tguard_refused"); float o;
    pr_sites(); jf_setup(0, 0); pr_calls(); tm_engine();
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { up_page(W[i][0]); W32(W[i][0]) = W[i][1]; }
    { uint32_t t[3] = { 0xe8bd40f8u, 0xe51ff004u, (uint32_t)(uintptr_t)gf_free }; memcpy((void *)0x44254, t, sizeof t); __builtin___clear_cache((char *)0x44248, (char *)0x44260); }      /* behind the three words that are checked */
    if (refused) W32(0x277c88) = 0xe5913014u;                       /* the slider's number is somewhere else */
    tm_row_[0] = 0; tm_row_[1] = 1; gf_set((void *)fake_dj, 0, 0.5f); gf_set((void *)fake_dj, 1, 0.3f);
    unlink(PR_DUMP);
    if (refused) SETCFG("rrfx = on\nbrowse = off\nsplash = off\ntempo_guard = 10\nmenu_dump = " PR_DUMP "\n"); else SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmenu_dump = " PR_DUMP "\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000); pr_load(0, 11); pr_load(1, 12);
    if (refused) {
        MCHECK(pr_log("TGUARD_REFUSED 0x277c88 holds e5913014", 0) && pr_log("MODULE tempo_guard REFUSED", 0), "TR1 the slider's event is not the known one: refused, logged");
        MCHECK(gd_is(gd_move(0, 0.51f), 0.51f), "TR2 the slider is the player's");
        goto done;
    }
    MCHECK(gd_is(gd_move(1, 0.31f), 0.31f) && !pr_log("TGUARD ready", 0), "T1 not set: the slider is the player's");
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\ntempo_guard = 10\nmenu_dump = " PR_DUMP "\n");
    MCHECK(pr_log("TGUARD ready: a slider that rested 10 s", 2000), "T2 switched on while the player runs: ready");
    MCHECK(gd_is(gd_slide(1, 0.31f, 0.3f), 0.3f) && gf_tempo(1) == 300, "T3 no rest yet: the slider's");
    usleep(10300000); o = gd_slide(1, 0.3f, 0.33f);
    MCHECK(gd_is(o, 0.3f) && gf_tempo(1) == 300 && pr_wait("LOCKED", 600), "T4 a bump after 10 s of rest: the tempo stays, LOCKED");
    gf_mark(); o = gd_slide(1, 0.33f, 0.5f);
    MCHECK(gd_is(o, 0.5f) && gf_tempo(1) == 500 && gf_jump <= 25, "T5 moved clearly: it gets there"); printf("INFO largest step %d of 100 to 1 %%\n", gf_jump);
    MCHECK(gd_is(gd_slide(1, 0.5f, 0.49f), 0.49f), "T6 and follows small moves again");
    MCHECK(pr_log("TGUARD deck 2: the slider was moved by [0-9]+ of 1000, the tempo stays", 0), "T7 one line in the log");
    gd_move(0, 0.5f); usleep(10300000); tm_synced[0] = 1; o = gd_slide(0, 0.5f, 0.52f); tm_synced[0] = 0;
    MCHECK(gd_is(o, 0.52f), "T8 SYNC is on: the player gets the slider as it is");
    jf_play = 0; o = gd_slide(0, 0.52f, 0.5f); MCHECK(gd_is(o, 0.5f), "T9 the deck stands: the slider's"); jf_play = 1;
    MCHECK(gf_press(0) == 2, "T10 MASTER TEMPO is the player's");
done:
    if (fails) system("grep -E 'TGUARD|READOUT' /dev/shm/extendrr/extendrr.log | cut -c1-220 | sed 's/^/    | /'");
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "T11 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
