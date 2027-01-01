/* harness_launch.c -- ExtendRR bench: harness modes `launch`, `launch_off` (what calls it off), `launch_refused`
 * (launch on the bar, src/mods/launch).
 * Included by harness.c after harness_practice.c, whose two decks it uses: one 140 BPM grid, positions that follow the
 * clock in audio blocks, noise on. PLAY's own call is a stand-in behind the player's first five instructions; it notes
 * where deck 1 really is when deck 2 begins to move.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int ln_calls, ln_args, ln_delay = 6; static volatile double ln_err;
static double ln_off(double pos)                                    /* ms from the nearest "one": beat i is at i x 428.57 + 37 + the grid's offset 37 */
{
    double bar = 4 * 6000000.0 / 14000, ms = pos / 44.1 - 74, n = (double)(long)(ms / bar + 0.5);
    return ms - n * bar;
}
static void ln_play(void *dj, int ch, int a, int b, int c, int e)
{
    ln_calls++; ln_args = (dj == (void *)fake_dj) << 20 | ch << 16 | a << 12 | b << 8 | c << 4 | e;
    ln_err = ln_off((double)jf_now_pos(ch ^ 1) + 44.1 * ln_delay);
    jf_put(ch, jf_now_pos(ch), ln_delay); if (ch) jf_play2 = 1; else jf_play = 1;
}
static int ln_push(unsigned id, unsigned ch, int shift)             /* -> how many of the two events the player got */
{
    if (shift) pr_key(0x4103, 1, 0);
    int n = g_onkey_calls;
    pr_key(id, ch, 0); usleep(60000); pr_key(id, ch, 2);
    n = g_onkey_calls - n;
    if (shift) pr_key(0x4103, 1, 2);
    return n;
}
static void ln_still(void) { static int n; jf_play2 = 0; jf_put(1, 9 * 18900 + 1632 + ++n, 0); usleep(500000); }      /* another place each time: the fake's noise starts over */
static int ln_count(const char *pat) { char c[200]; int n = 0; snprintf(c, sizeof c, "grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); FILE *p = popen(c, "r"); if (p) { if (fscanf(p, "%d", &n) != 1) n = 0; pclose(p); } return n; }

static int launch_mode(const char *mode)
{
    static const uint32_t W[][2] = LAUNCH_WORDS;
    static uint32_t rcp[64], objs[8];
    int fails = 0, refused = !strcmp(mode, "launch_refused"), off = !strcmp(mode, "launch_off");
    char on[200]; snprintf(on, sizeof on, "rrfx = on\nbrowse = off\nsplash = off\nlaunch_bar = on\nmenu_dump = %s\n", PR_DUMP);
    pr_sites(); jf_setup(0, 0); pr_calls();
    map_page(0x43000); map_page(0x277000);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x43608) = 0xe1a00000u;                                     /* the word between: nothing */
    { uint32_t t[4] = { 0xe28dd004u, 0xe8bd4ff0u, 0xe51ff004u, (uint32_t)(uintptr_t)ln_play }; memcpy((void *)0x43618, t, sizeof t); __builtin___clear_cache((char *)0x43600, (char *)0x43628); }
    if (refused) W32(0x277930) = 0xebf72f33u;                       /* PLAY calls something else */
    sc_objects();
    rcp[0] = 0x46afc0; objs[0] = (uint32_t)(uintptr_t)sc_pl[0]; objs[1] = (uint32_t)(uintptr_t)sc_pl[1];
    rcp[0x3c / 4] = (uint32_t)(uintptr_t)objs; rcp[0x44 / 4] = 5; W32(0x187266c) = (uint32_t)(uintptr_t)rcp;
    for (int d = 0; d < 2; d++) *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj;
    ((uint8_t *)sc_inn[1])[0x99] = 1;
    jf_noise = 1; jf_play2 = 0; jf_put(0, 20 * 18900, 0); jf_put(1, 9 * 18900 + 1632, 0);
    unlink(PR_DUMP);
    if (refused || off) SETCFG(on); else SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmenu_dump = " PR_DUMP "\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    pr_load(0, 11); pr_load(1, 12);
    if (refused) {
        MCHECK(pr_log("LAUNCH_REFUSED 0x277930 holds ebf72f33", 0) && pr_log("MODULE launch_bar REFUSED", 0), "LR1 PLAY's own call is not the known one: refused, logged");
        MCHECK(ln_push(0x4101, 2, 1) == 2 && !ln_calls, "LR2 SHIFT + PLAY is the player's");
        MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    if (off) goto calls_off;
    MCHECK(ln_push(0x4101, 2, 1) == 2 && !ln_calls && !pr_log("LAUNCH ready", 0), "L1 not set: SHIFT + PLAY is the player's, no thread");
    SETCFG(on);
    MCHECK(pr_log("LAUNCH ready", 2000), "L2 switched on while the player runs: ready");
    MCHECK(ln_push(0x4101, 2, 0) == 2 && !ln_calls, "L3 PLAY alone: the player's");
    double worst = 0; int held = 1, went = 1;
    for (int i = 0; i < 5; i++) {
        ln_still(); int c = ln_calls;
        held &= ln_push(0x4101, 2, 1) == 0 && ln_calls == c;
        for (int k = 0; k < 100 && ln_calls == c; k++) usleep(25000);
        went &= ln_calls == c + 1; double e = ln_err < 0 ? -ln_err : ln_err; if (e > worst) worst = e;
        printf("INFO start %d: %+.1f ms from the bar\n", i + 1, ln_err); usleep(537000 + 40000 * i);
    }
    MCHECK(held, "L4 SHIFT + PLAY on a deck that stands still: both events kept, nothing starts yet");
    MCHECK(went && worst < 15, "L5 five times: it starts once, within 15 ms of deck 1's bar (a busy computer; host_launch_test has the exact figures)");
    MCHECK(ln_args == (1 << 20 | 1 << 16 | 0 << 12 | 1 << 8 | 0 << 4 | 0), "L6 with the engine, the deck and the five values PLAY uses");
    MCHECK(pr_wait("ON BAR", 1500), "L7 the readout says ON BAR");
    MCHECK(pr_log("LAUNCH deck 2 started [+-][0-9]+ us from the bar of deck 1 \\([1-9]", 1500), "L8 and the log how far from the bar it was");
    ln_still(); jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1);
    MCHECK(pr_wait("BAR IN 4", 300) && pr_wait("BAR IN 2", 1500), "L9 the count is on the screen");
    MCHECK(ln_count("LAUNCH deck 2 started") >= 5 && jf_set_calls == 0, "L10 every start is in the log, and the module never moved a deck");
    goto done;
calls_off:;
    ln_still(); int c = ln_calls; jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1); usleep(200000);
    MCHECK(ln_push(0x4101, 2, 0) == 2, "L11 PLAY while it waits: the player's, at once"); usleep(2000000);
    MCHECK(ln_calls == c, "L11b and the bar starts nothing any more");
    ln_still(); jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1); usleep(200000);
    MCHECK(ln_push(0x4102, 2, 0) == 0 && pr_wait("BAR OFF", 600), "L12 CUE while it waits: BAR OFF, and the player does not see that press"); usleep(2000000);
    MCHECK(ln_push(0x4102, 2, 0) == 2, "L12b the next CUE is the player's");
    MCHECK(ln_calls == c, "L13 nothing starts");
    ln_still(); jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1); usleep(200000); pr_load(1, 13);
    MCHECK(pr_log("LAUNCH deck 2: given up, nothing started \\(another track", 600), "L14 another track loaded: given up"); usleep(1800000);
    ln_still(); jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1); usleep(200000); jf_put(0, jf_now_pos(0), 0); jf_play = 0;
    MCHECK(pr_log("given up, nothing started \\(the other deck stopped", 600) && ln_calls == c, "L15 deck 1 stops: nothing starts by itself");
    MCHECK(ln_push(0x4101, 2, 1) == 2 && ln_calls == c, "L16 deck 1 stands still: SHIFT + PLAY is PLAY");
    jf_play = 1; jf_play2 = 1; usleep(100000);
    MCHECK(ln_push(0x4101, 2, 1) == 2 && ln_calls == c, "L17 the deck plays already: the player's, which stops it");
    ln_still(); jf_grid = 0; ln_push(0x4101, 2, 1);
    MCHECK(pr_wait("NO BARS", 600) && ln_calls == c + 1, "L18 deck 1 has no beat grid: starts at once, NO BARS"); jf_grid = 1;
    ln_still(); c = ln_calls; *(uint32_t *)((char *)sc_inn[1] + 0x30) = 0x1000; ln_push(0x4101, 2, 1);
    MCHECK(pr_log("the player.s engine is not where it should be", 2500) && ln_calls == c, "L19 the engine is not where it should be: nothing is called"); *(uint32_t *)((char *)sc_inn[1] + 0x30) = (uint32_t)(uintptr_t)fake_dj;
    ln_still(); jf_put(0, 20 * 18900 + 4000, 0); ln_push(0x4101, 2, 1);
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\nlaunch_bar = off\nmenu_dump = " PR_DUMP "\n"); usleep(2300000);
    MCHECK(ln_calls == c && ln_push(0x4101, 2, 1) == 2, "L20 switched off while it waits: nothing starts, the key is the player's");
done:
    if (fails) system("grep -E 'LAUNCH|READOUT' /dev/shm/extendrr/extendrr.log | cut -c1-260 | sed 's/^/    | /'");
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
