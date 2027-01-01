/* harness_gate.c -- ExtendRR bench: harness modes `gate`, `gate_refused`, `protect` and `protect_refused` (src/mods/hotcue).
 * Included by harness.c after harness_upnext.c. The two decks are harness_practice.c's; the hot cue records hang on a reader of
 * their own, and `pause` is a stand-in behind the player's first six instructions. What the player itself does with a pad that we
 * let through (gt_pad) is done here, as the bench has no pads of its own.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint32_t gt_rd[2][0xc0 / 4], gt_rec[2][9 * 16];
static volatile int gt_calls, gt_args;
static void gt_pause(void *dj, int ch, int brake, int sound, int c)
{
    long at = jf_now_pos(ch);
    gt_calls++; gt_args = (dj == (void *)fake_dj) << 20 | ch << 16 | brake << 8 | sound << 4 | c;
    if (ch) jf_play2 = 0; else jf_play = 0;
    jf_put(ch, at, 0);
}
static int gt_seen(unsigned id, int d, unsigned op) { int n = g_onkey_calls; pr_key(id, (unsigned)d + 1, op); return g_onkey_calls - n; }      /* 1 = the player got it */
static void gt_play(int d, long at) { jf_put(d, at, 0); if (d) jf_play2 = 1; else jf_play = 1; }
static int gt_down(int d, int pad) { int n = gt_seen(0x4117u + (unsigned)pad, d, 0); if (n) gt_play(d, (long)gt_rec[d][(pad + 1) * 16 + 8]); return n; }
static int gt_up(int d, int pad) { return gt_seen(0x4117u + (unsigned)pad, d, 2); }
static void gt_still(int d) { if (d) jf_play2 = 0; else jf_play = 0; jf_put(d, 5000000, 0); }
static int gt_at(int d, int cue) { return !(d ? jf_play2 : jf_play) && jf_now_pos(d) == (long)gt_rec[d][cue * 16 + 8]; }

/* two decks, their pads and hot cues A to D on deck 1 and 2, D not stored; one word of the player changed, if it is given */
static void gt_setup(uint32_t bad, uint32_t word)
{
    static const uint32_t A[][2] = { HC_CODE }, B[][2] = { GATE_CODE }, C[][2] = { PROTECT_CODE };
    static uint32_t rcp[64], objs[8];
    pr_sites(); jf_setup(0, 0); pr_calls();
    for (unsigned i = 0; i < sizeof A / sizeof *A; i++) { up_page(A[i][0]); W32(A[i][0]) = A[i][1]; }
    for (unsigned i = 0; i < sizeof B / sizeof *B; i++) { up_page(B[i][0]); W32(B[i][0]) = B[i][1]; }
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { up_page(C[i][0]); W32(C[i][0]) = C[i][1]; }
    { uint32_t t[3] = { 0xe8bd47f0u, 0xe51ff004u, (uint32_t)(uintptr_t)gt_pause }; memcpy((void *)0x437b8, t, sizeof t); __builtin___clear_cache((char *)0x437a0, (char *)0x437c8); }
    if (bad) W32(bad) = word;
    sc_objects();
    rcp[0] = 0x46afc0; objs[0] = (uint32_t)(uintptr_t)sc_pl[0]; objs[1] = (uint32_t)(uintptr_t)sc_pl[1];
    rcp[0x3c / 4] = (uint32_t)(uintptr_t)objs; rcp[0x44 / 4] = 5; W32(0x187266c) = (uint32_t)(uintptr_t)rcp;
    for (int d = 0; d < 2; d++) {
        *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; SC_MODE(d) = 0;
        jf_pl[d][0xc8 / 4] = (uint32_t)(uintptr_t)gt_rd[d]; gt_rd[d][0] = 0x3a7cc0; gt_rd[d][0xa4 / 4] = (uint32_t)(uintptr_t)gt_rec[d];
        for (int c = 0; c < 9; c++) gt_rec[d][c * 16 + 8] = c == 4 ? ~0u : 1000000u * (unsigned)(c + 1) + 33u;
        gt_still(d);
    }
}
static int gate_mode(const char *mode)
{
    int refused = !strcmp(mode, "gate_refused");
    gt_setup(refused ? 0x7be08 : 0, 0x1a00004au);                   /* refused: `pause` would take the brake */
    if (refused) SETCFG("rrfx = on\nbrowse = off\nsplash = off\ngate_cue = on\n"); else SETCFG("rrfx = on\nbrowse = off\nsplash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    pr_load(0, 11); pr_load(1, 12);
    if (refused) {
        MCHECK(pr_log("GATE_REFUSED 0x7be08 holds 1a00004a, expected 0a00004a", 0) && pr_log("MODULE gate_cue REFUSED", 0), "GR1 one word of the player is not stock: refused, the log names it");
        int k = gt_down(0, 1); usleep(50000); k += gt_up(0, 1); usleep(400000);
        MCHECK(k == 2 && jf_play && !gt_calls, "GR2 a hot cue plays on when its pad is let go, as always");
        MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "GR3 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    gt_down(0, 1); gt_up(0, 1);
    MCHECK(jf_play && !gt_calls && !pr_log("GATE ready", 0), "G1 not set: the player's own way"); gt_still(0);
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\ngate_cue = on\n");
    MCHECK(pr_log("GATE ready", 2000), "G2 switched on while the player runs: ready");
    int k = gt_down(0, 1); usleep(300000); int moved = jf_now_pos(0) > 3000033 + 4410; k += gt_up(0, 1);
    MCHECK(k == 2 && moved && gt_at(0, 2) && gt_calls == 1, "G3 held 0.3 s: it plays; let go: it stands at the hot cue, the player saw both");
    MCHECK(gt_args == (1 << 20 | 1 << 4) && jf_set_flag == 0 && jf_set_ch == 0, "G4 `pause` with the engine, deck 1 and 0, 1, 0; the position on deck 1");
    MCHECK(pr_log("GATE deck 1: let go after [0-9]+ ms, stopped, back at 68\\.027 s", 500), "G5 the log says how long and where");
    ((uint8_t *)sc_inn[1])[0x78] = 1; int n = gt_seen(0x4119, 1, 0); gt_play(1, 8000033); usleep(100000); gt_up(1, 2);
    MCHECK(n == 1 && gt_at(1, 7) && gt_calls == 2 && gt_at(0, 2), "G6 deck 2 in the second bank: hot cue G"); ((uint8_t *)sc_inn[1])[0x78] = 0;
    gt_still(0); gt_down(0, 0); usleep(60000); int kept = !gt_seen(0x4101, 0, 0) && !gt_seen(0x4101, 0, 2); gt_up(0, 0); usleep(700000);
    MCHECK(kept && jf_play && gt_calls == 2, "G7 PLAY while it is held: the player does not see it, the deck plays on");
    MCHECK(gt_seen(0x4101, 0, 0) + gt_seen(0x4101, 0, 2) == 2, "G8 the next PLAY is the player's");
    gt_still(0); gt_seen(0x411a, 0, 0); usleep(60000); gt_seen(0x411a, 0, 2); usleep(400000);
    MCHECK(jf_now_pos(0) == 5000000 && gt_calls == 2, "G9 a pad without a hot cue, the deck stands: it is left where it is");
    gt_still(0); gt_seen(0x4118, 0, 0); gt_seen(0x4118, 0, 2); usleep(30000); gt_play(0, 3000033);
    MCHECK(pr_log("GATE deck 1: started only after the release", 1200) && gt_at(0, 2), "G10 the player starts only after the release: stopped then");
    gt_still(0); gt_down(0, 1); usleep(60000); pr_load(0, 13); gt_up(0, 1); usleep(400000);
    MCHECK(jf_play && gt_calls == 3, "G11 another track meanwhile: nothing is stopped"); pr_load(0, 11);
    gt_still(0); SETCFG("rrfx = on\nbrowse = off\nsplash = off\ngate_cue = off\n"); usleep(1500000); gt_down(0, 1); gt_up(0, 1); usleep(400000);
    MCHECK(jf_play && gt_calls == 3, "G12 switched off again: the player's own way");
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "G13 core ready, other modules on");
    if (fails) system("grep -E 'GATE|HOTCUE' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int gt_tap(int d, int pad) { int n = gt_seen(0x4117u + (unsigned)pad, d, 0); return n + gt_seen(0x4117u + (unsigned)pad, d, 2); }      /* 2 = the player got all of it */
static int protect_mode(const char *mode)
{
    int refused = !strcmp(mode, "protect_refused");
    gt_setup(refused ? 0x27a538 : 0, 0xe320f000u);                  /* refused: that call does not delete */
    if (refused) SETCFG("rrfx = on\nbrowse = off\nsplash = off\nhotcue_protect = on\n"); else SETCFG("rrfx = on\nbrowse = off\nsplash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    pr_load(0, 11); pr_load(1, 12); pr_key(0x4103, 1, 0);
    if (refused) {
        MCHECK(pr_log("PROTECT_REFUSED 0x27a538 holds e320f000, expected ebf730a7", 0) && pr_log("MODULE hotcue_protect REFUSED", 0), "PR1 one word of the player is not stock: refused, the log names it");
        MCHECK(gt_tap(0, 0) == 2, "PR2 SHIFT + pad is the player's at once");
        MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "PR3 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    MCHECK(gt_tap(0, 0) == 2 && !pr_log("PROTECT ready", 0), "P1 not set: the player's own way");
    pr_key(0x4103, 1, 2); SETCFG("rrfx = on\nbrowse = off\nsplash = off\nhotcue_protect = on\n");
    MCHECK(pr_log("PROTECT ready", 2000), "P2 switched on while the player runs: ready");
    pr_key(0x4103, 1, 0);
    int a = gt_tap(0, 1); usleep(300000); int b = gt_tap(0, 1);
    MCHECK(a == 0 && b == 2, "P3 SHIFT + pad B: the player does not see the first press, it gets the second");
    MCHECK(pr_log("PROTECT deck 1: SHIFT \\+ pad, hot cue B is kept", 0) && pr_log("PROTECT deck 1: again after [0-9]+ ms, the player deletes hot cue B \\(it was at 68\\.027 s\\)", 0), "P4 the log has both, with where the hot cue was");
    a = gt_tap(0, 1); usleep(2300000); b = gt_tap(0, 1);
    MCHECK(a == 0 && b == 0, "P5 the second one comes after 2.3 s: it is a first one again");
    MCHECK(gt_tap(0, 0) == 0 && gt_tap(0, 2) == 0 && gt_tap(0, 0) == 0, "P6 pads A, C, A: none of them is a second press");
    MCHECK(gt_tap(0, 3) == 2, "P7 a pad without a hot cue: the player's");
    MCHECK(gt_tap(1, 0) == 2, "P8 deck 2 without its own SHIFT: the hot cue plays");
    pr_key(0x4103, 1, 2); MCHECK(gt_tap(0, 0) == 2, "P9 without SHIFT: it plays at once");
    pr_key(0x4103, 1, 0); SC_MODE(0) = 2; MCHECK(gt_tap(0, 0) == 2, "P10 beat loop pads: the player's"); SC_MODE(0) = 0;
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\nhotcue_protect = off\n"); usleep(1500000);
    MCHECK(gt_tap(0, 0) == 2, "P11 switched off again: one press"); pr_key(0x4103, 1, 2);
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "P12 core ready, other modules on");
    if (fails) system("grep -E 'PROTECT|HOTCUE' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
