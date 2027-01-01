/* harness_practice.c -- ExtendRR bench: harness modes `practice`, `practice_off`, `practice_refused`
 * (beatmatch practice, src/mods/practice). Included by harness.c just before main().
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The decks are harness_jump.c's two fake players (one 140 BPM grid, positions that follow the clock,
 * its unit-like noise on), with a tempo for each. The five calls the module takes over are real `bl`
 * instructions at the player's addresses, each in a tiny function of its own, so the test asks them as
 * the screen's thread would. What the DJ reads is checked pixel by pixel in the menu's dump file.
 */
#define PR_DUMP "/dev/shm/extendrr/ro.raw"
static const uint32_t PR_SITE[5] = { 0xf812c, 0xf83d0, 0xf83e0, 0xf8420, 0xf9898 }, PR_FN[5] = { 0xdefa0, 0xdefa0, 0x136bf0, 0x136bf0, 0xdfae8 };
static const int PR_REAL[5] = { -1, -1, 12800, 12800, 1280 }, PR_NONE[5] = { 0xffff, 0xffff, 0xffff, 0xffff, -1 };
static volatile int pr_sync[2], pr_stall;
static uint32_t pr_bl(int i) { return 0xeb000000u | (((PR_FN[i] - PR_SITE[i] - 8) >> 2) & 0xffffffu); }
static int pr_tempobpm(int d) { return d == 1 ? -1 : 0; }          /* the deck number must arrive */
static int pr_valid(int d) { return d == 1 ? 12800 : 0; }
static int pr_bfx(void) { return 1280; }
static long pr_getpos(void *pe, int ch) { while (pr_stall) usleep(5000); return f_getpos(pe, ch); }
static long pr_issync(void *pe, int ch) { (void)pe; return pr_sync[ch & 1]; }
static unsigned pr_qbpm(void *pe, int ch, int t) { (void)pe; (void)t; return (unsigned)(14000.0 * (ch ? jf_rate2 : jf_rate) / 44.1 + 0.5); }
static int pr_ask(int i) { return ((int (*)(int))(uintptr_t)(PR_SITE[i] - 4))(1); }
static int pr_all(const int *want) { int ok = 1; for (int i = 0; i < 5; i++) ok &= pr_ask(i) == want[i]; return ok; }
static int pr_text_is(const char *t)
{
    static uint16_t px[104 * 28];
    static uint8_t want[104 * 28];
    FILE *fp = fopen(PR_DUMP, "rb");
    int ok = fp && fread(px, 2, 104 * 28, fp) == 104 * 28, n = (int)strlen(t), x = (104 - (n * 12 - 2)) / 2;
    if (fp) fclose(fp);
    if (!ok) return 0;
    memset(want, 0, sizeof want);
    for (; *t; t++, x += 12) for (int r = 0; r < 14; r++) for (int k = 0; k < 10; k++)
        if (xz_pixel_font_row((unsigned char)*t, (unsigned)r / 2) & (16 >> k / 2)) want[(7 + r) * 104 + x + k] = 1;
    for (int y = 1; y < 27; y++) for (int i = 1; i < 103; i++) if ((px[y * 104 + i] != px[105]) != want[y * 104 + i]) return 0;
    return 1;
}
static int pr_wait(const char *t, int ms) { for (; ms > 0; ms -= 40) { if (pr_text_is(t)) return 1; usleep(40000); } return 0; }
static int pr_log(const char *pat, int ms)
{
    char c[300];
    snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat);
    for (;; ms -= 100) { if (system(c) == 0) return 1; if (ms <= 0) return 0; usleep(100000); }
}
static void pr_key(unsigned id, unsigned ch, unsigned op)
{
    static uint8_t b[40];
    memset(b, 0, sizeof b); b[8] = id & 0xff; b[9] = (uint8_t)(id >> 8); b[10] = (uint8_t)ch; b[11] = (uint8_t)op;
    ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, b);
}
/* SHIFT on deck 1, or on both, with MENU; how many of MENU's two events the player got */
static int pr_shift_menu(int both)
{
    pr_key(0x4103, 1, 0); if (both) pr_key(0x4103, 2, 0);
    int c = g_onkey_calls;
    pr_key(0x020a, 0, 0); pr_key(0x020a, 0, 2);
    c = g_onkey_calls - c;
    if (both) pr_key(0x4103, 2, 2);
    pr_key(0x4103, 1, 2);
    return c;
}
static int pr_shift_back(int hold)      /* -> how much of BACK the player got: all of it */
{
    pr_key(0x4103, 1, 0);
    int c = g_onkey_calls;
    pr_key(0x4207, 0, 0); if (hold) pr_key(0x4207, 0, 1);
    pr_key(0x4207, 0, 2);
    c = g_onkey_calls - c;
    pr_key(0x4103, 1, 2);
    return c;
}
static void pr_load(int d, unsigned id) { BKIND(d) = 2; BID(d) = id; BREC(d) = 18; }
/* deck 2 on deck 1's beat, ms ahead of it, 8 beats back in the track */
static void pr_place(double ms) { jf_put(1, jf_now_pos(0) - 8 * 18900 + (long)(ms * 44.1), 0); }

static void pr_sites(void)                                          /* the five calls for the screen's numbers */
{
    static const uint32_t P[] = { 0xf8000, 0xf9000, 0xde000, 0xdf000, 0x136000, 0x1e2a000 };        /* the last: deck load records */
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) map_page(P[i]);
    stub(0xdefa0, (void *)pr_tempobpm); stub(0x136bf0, (void *)pr_valid); stub(0xdfae8, (void *)pr_bfx);
    for (int i = 0; i < 5; i++) {
        uint32_t w[3] = { 0xe92d4010, pr_bl(i), 0xe8bd8010 };      /* push {r4, lr}; bl; pop {r4, pc} */
        memcpy((void *)(uintptr_t)(PR_SITE[i] - 4), w, sizeof w); __builtin___clear_cache((char *)(uintptr_t)(PR_SITE[i] - 4), (char *)(uintptr_t)(PR_SITE[i] + 8));
    }
}
static void pr_calls(void)                                          /* after jf_setup */
{
    jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)pr_getpos);
    jf_tramp(0x5bbe4, 0xe590005c, 0xe3500000, 0, (void *)pr_issync);
    stub(0x5b51c, (void *)pr_qbpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
}

#if __has_include("harness_cdjview.c")
/* `practice_panel`: the line, the cover and the result on the PLAY screen, and the line in CDJ View (panel.c). CDJ View's
 * fake player: which screen is up, warnings, the plane. What they say is Studio's sim-practice.test.js; here: the right
 * size and place, and that they make way. */
static int pp_box(int w, int h, int x, int y) { return (int)ffb_var.xres == w && (int)ffb_var.yres == h && ffb_x == x && ffb_y == y && ffb_blank == FB_BLANK_UNBLANK; }
static int pp_line(void) { return pp_box(536, 18, 132, 142); }
static int pp_cover(void) { return pp_box(536, 268, 132, 18); }
static int pp_result(void) { return pp_box(512, 104, 146, 168); }
static int pp_amber(void)                                          /* BEATMATCHING at the left of CDJ View's last line */
{
    static uint16_t px[CV_N];
    int n = 0;
    cv_snap(px);
    for (int y = 459; y < 480; y++) for (int x = 4; x < 140; x++) n += px[y * 800 + x] == (uint16_t)((255 >> 3) << 11 | (190 >> 2) << 5);
    return cv_up() && n > 100;
}
static int practice_panel_mode(void)
{
    fails = 0;
    pr_sites(); cv_setup(); pr_calls();
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);                  /* the PLAY screen is up */
    jf_noise = 1; jf_play2 = 0; jf_rate2 = 44.1 * 1.03;
    jf_put(0, 20 * 18900, 0); jf_put(1, 8 * 18900, 0);
    cv_cfg("double", "splash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    CV(CV_LOG("PRACTICE ready: off") && cv_up(), "PP1 practice not set: ready but off, and CDJ View has the screen");
    cv_cfg("double", "practice = 2\nsplash = off\n"); cv_play(1300); CV(CV_LOG("PRACTICE on, level 2"), "PP2 practice = 2: it runs");
    CV(pp_amber() && !CV_LOG("CDJVIEW_HIDDEN practice"), "PP3 CDJ View stays, its last line is practice's");
    { int n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(300); mk_key(0x4206, 1, 4, -1); cv_play(300);
      CV(CV_LOG("SETTING practice = 3") && CV_LOG("SETTING practice = 2") && !CV_LOG("SETTING cdjview_zoom") && g_onkey_calls == n && pp_amber(), "PP3b the knob is the level there, not the zoom, and the player does not get it"); }
    { static uint16_t a[CV_N], b[CV_N]; int n = g_onkey_calls, joke, still; cv_snap(a); mk_key(0x410a, 2, 0, 0); mk_key(0x410a, 2, 2, 0); cv_play(300); cv_snap(b); joke = cv_differ(a, b, 140, 459, 420, 20, 1); still = g_onkey_calls - n;
      CV(joke > 100 && !still && CV_LOG("PRACTICE SYNC on deck 2: kept from the player"), "PP3f SYNC: the player does not get it, the line has a word for it"); cv_play(3000); cv_snap(b); CV(cv_differ(a, b, 140, 459, 420, 20, 1) == 0, "PP3g for a moment only");
      pr_sync[1] = 1; cv_play(300); mk_key(0x410a, 2, 0, 0); pr_sync[1] = 0; cv_play(300); mk_key(0x410a, 2, 2, 0); CV(g_onkey_calls == n + 2, "PP3h a deck whose SYNC is on: the press that switches it off is the player's, and so is letting go"); cv_play(300); }
    pr_shift_back(0); cv_play(1900);
    CV(CV_LOG("PRACTICE off after") && CV_LOG("SETTING practice = off") && cv_up() && !pp_amber(), "PP3c SHIFT + BACK ends practice first, CDJ View stays");
    pr_shift_back(0); cv_play(1000);
    CV(cv_boot(), "PP3d the next SHIFT + BACK leaves CDJ View");
    cv_cfg("off", "practice = off\nsplash = off\n"); cv_play(1300); cv_cfg("off", "practice = 2\nsplash = off\n"); cv_play(1500);
    CV(pp_line(), "PP3e on the player's own screen: the line is between its waveforms");
    cv_screen(1, 0); cv_play(300);
    CV(!pp_line(), "PP4 a browse list: the line is gone within 0.3 s");
    cv_play(1000);
    CV(pp_box(104, 28, 695, 208), "PP5 and the small readout says it meanwhile");
    cv_screen(0, 0); cv_play(400);
    CV(pp_line(), "PP6 the PLAY screen again: so is the line");
    { int n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(200); mk_key(0x4206, 1, 4, 1); cv_play(200); mk_key(0x4206, 1, 4, -1); cv_play(200); mk_key(0x4206, 1, 4, -1); cv_play(200);
      CV(CV_LOG("SETTING practice = 3") && CV_LOG("SETTING practice = 4") && CV_LOG("SETTING practice = 2") && g_onkey_calls == n && pp_line(), "PP6b the knob: level 3, 4, and back to 2, kept from the player, the session goes on");
      cv_screen(1, 0); cv_play(300); mk_key(0x4206, 1, 4, 1); cv_play(200);
      CV(g_onkey_calls == n + 1, "PP6c a browse list: the knob is the player's"); cv_screen(0, 0); cv_play(400); }
    pr_place(0); jf_play2 = 1; cv_play(1000);
    CV(CV_LOG("PRACTICE round: level 2") && pp_cover() && pr_all(PR_NONE), "PP7 deck 2 starts: the cover is over both waveforms, the numbers are blank");
    W32(CV_MSG_STATUS) = 201; cv_play(250);
    CV(!pp_cover(), "PP8 a warning over the whole screen: away");
    W32(CV_MSG_STATUS) = 0; cv_play(400);
    CV(pp_cover(), "PP9 the warning is gone: back, the same round");
    W32(CV_MSG_DECK(0)) = 8; cv_play(250);
    CV(!pp_cover(), "PP10 a text over deck 1: away");
    W32(CV_MSG_DECK(0)) = 0; cv_play(400);
    CV(pp_cover() && !CV_LOG("PRACTICE void"), "PP11 back, the round goes on");
    mk_key(0x4206, 1, 4, 1); cv_play(300);
    CV(!CV_LOG("PRACTICE void") && !system("test $(grep -c 'SETTING practice = 3' /dev/shm/extendrr/extendrr.log) -eq 4") && pp_cover(), "PP11b the knob during a round: chosen for the next one, this one goes on");
    pr_stall = 1; cv_play(2500);
    CV(!pp_cover() && !pp_line() && pr_all(PR_REAL), "PP12 the practice thread hangs: box and blanking are gone by themselves");
    pr_stall = 0; cv_play(500);
    CV(pp_cover(), "PP13 it goes on: back");
    jf_rate2 = 44.1; pr_place(2); for (int i = 0; i < 60 && !pp_result(); i++) cv_play(500);
    printf("INFO done %d, plane %dx%d at %d,%d blank %d, numbers %d\n", CV_LOG("PRACTICE done: level 2"), (int)ffb_var.xres, (int)ffb_var.yres, ffb_x, ffb_y, ffb_blank, pr_all(PR_REAL));
    CV(CV_LOG("PRACTICE done: level 2") && pp_result() && pr_all(PR_REAL), "PP13b on the beat to the end: the result in its small box, the numbers are back");
    cv_play(13000); CV(pp_result(), "PP13c 13 s later it is still there");
    { int n = g_onkey_calls, k = system("exit $(grep -c -E 'PRACTICE off after|MENU_OPEN|BRW_OPEN' /dev/shm/extendrr/extendrr.log)"); mk_key(0x4207, 0, 0, 0); cv_play(60); mk_key(0x4207, 0, 2, 0); cv_play(400);
      CV(pp_line() && g_onkey_calls == n && system("exit $(grep -c -E 'PRACTICE off after|MENU_OPEN|BRW_OPEN' /dev/shm/extendrr/extendrr.log)") == k, "PP13d BACK takes it away, the line alone; the player gets nothing and nothing else opens"); }
    pr_shift_menu(0); cv_play(600);
    CV(CV_LOG("MENU_OPEN \\(SHIFT \\+ MENU\\)") && !system("test $(grep -c 'PRACTICE off after' /dev/shm/extendrr/extendrr.log) -eq 1"), "PP14 SHIFT + MENU opens the MODS menu, the session goes on");
    pr_shift_menu(0); cv_play(600); pr_shift_back(0); cv_play(2500);
    CV(CV_LOG("SETTING practice = off"), "PP14b SHIFT + BACK ends it, and the menu says OFF");
    CV(!system("test $(grep -c 'PRACTICE off after' /dev/shm/extendrr/extendrr.log) -eq 2") && cv_boot() && pr_all(PR_REAL), "PP15 the session is over: nothing of it stays, the numbers are back");
    { int n = g_onkey_calls; mk_key(0x410a, 2, 0, 0); mk_key(0x410a, 2, 2, 0); CV(g_onkey_calls == n + 2, "PP16 no session: SYNC is the player's"); }
#if __has_include("../src/mods/visual/visual.c")
    jf_play2 = 0; cv_cfg("off", "practice = off\nsplash = off\n"); cv_play(1000); cv_cfg("off", "view = vj view\nvj_picture = tunnel\npractice = 2\nsplash = off\n"); cv_play(3000);
    CV(CV_LOG("CDJVIEW_SHOWN visualiser") && pp_amber(), "PP17 VJ View: it stays, its last line is practice's"); pr_shift_back(0); cv_play(2500); CV(cv_up() && !pp_amber(), "PP18 SHIFT + BACK ends practice, VJ View stays");
    pr_shift_back(0); cv_play(1000);
#endif
    if (fails) system("grep -E 'PRACTICE|MENU|PANEL|CDJVIEW|READOUT' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-220 | sed 's/^/    | /'");
    CV(CV_LOG("CORE_READY") && CV_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#else
static int practice_panel_mode(void) { return 2; }                 /* CDJ View is not in this source: no box */
#endif

static int practice_mode(const char *mode)
{
    if (!strcmp(mode, "practice_panel")) return practice_panel_mode();
    int fails = 0, refused = !strcmp(mode, "practice_refused"), off = !strcmp(mode, "practice_off");
    pr_sites();
    if (refused) W32(0xf8420) = 0xe1a00000;                         /* the fourth call is not the known one */
    jf_setup(0, 0);
    pr_calls();
    jf_noise = 1; jf_play2 = 0; jf_rate2 = 44.1 * 1.03;
    jf_put(0, 20 * 18900, 0); jf_put(1, 8 * 18900, 0);              /* inside the 400 beats of the grid */
    unlink(PR_DUMP);
    SETCFG(off ? "rrfx = on\nbrowse = off\nmenu_dump = " PR_DUMP "\n" : "rrfx = on\nbrowse = off\npractice = 1\nmenu_dump = " PR_DUMP "\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(700000);
    if (off) {                                                      /* always there, and takes its setting while it runs */
        MCHECK(pr_log("PRACTICE ready: off", 0) && pr_log("MODULE practice READY", 0) && pr_all(PR_REAL), "PO1 not mentioned in ExtendRR.txt: ready but off, every number as the player has it");
        pr_shift_menu(1);
        MCHECK(pr_log("MENU_OPEN \\(SHIFT \\+ MENU\\)", 1000) && !pr_log("PRACTICE on", 0), "PO2 both SHIFT + MENU opens the MODS menu, as without the module");
        pr_shift_menu(0); usleep(300000);
        SETCFG("rrfx = on\nbrowse = off\npractice = 3\nmenu_dump = " PR_DUMP "\n"); usleep(600000);
        pr_load(0, 11); pr_load(1, 12);
        MCHECK(pr_log("PRACTICE on, level 3", 1500), "PO3 practice = 3 while the player runs: a session at level 3");
        MCHECK(pr_wait("START D2", 5000) && pr_all(PR_NONE), "PO4 START D2, all five numbers answer none");
        SETCFG("rrfx = on\nbrowse = off\npractice = 5\nmenu_dump = " PR_DUMP "\n");
        MCHECK(pr_wait("LEVEL 5", 5000), "PO5 practice = 5 between two rounds: LEVEL 5");
        SETCFG("rrfx = on\nbrowse = off\npractice = off\nmenu_dump = " PR_DUMP "\n");
        MCHECK(pr_log("PRACTICE ends: switched off", 1500) && pr_all(PR_REAL) && pr_wait("BPM BACK", 1000), "PO6 practice = off: the session ends, the numbers are back");
        MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
        return fails ? 1 : 0;
    }
    if (refused) {
        int same = 1;
        for (int i = 0; i < 5; i++) same &= W32(PR_SITE[i]) == (i == 3 ? 0xe1a00000 : pr_bl(i));
        MCHECK(pr_log("PRACTICE refused: the call at 0xf8420 is not stock", 0) && pr_log("MODULE practice REFUSED", 0), "PR1 one of the five calls is not stock: refused, logged");
        MCHECK(same, "PR2 none of the five calls was changed");
        pr_shift_menu(1);
        MCHECK(pr_log("MENU_OPEN \\(SHIFT \\+ MENU\\)", 1000) && !pr_log("PRACTICE on", 0), "PR3 both SHIFT + MENU opens the MODS menu, as without the module");
        MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
        return fails ? 1 : 0;
    }
    int hooked = 1; for (int i = 0; i < 5; i++) hooked &= W32(PR_SITE[i]) != pr_bl(i);
    MCHECK(pr_log("PRACTICE ready: on", 0) && hooked, "P1 practice = 1: ready, the five calls go through the module");
    MCHECK(pr_all(PR_REAL), "P2 no track loaded: every number as the player has it, the deck number arrives");
    pr_load(0, 11); BREC(1) = 1;
    MCHECK(pr_log("PRACTICE on, level 1", 3000), "P3 and it runs from power-on");
    MCHECK(pr_wait("LOAD D2", 4000) && pr_all(PR_REAL) && !pr_log("MENU_OPEN", 0), "P4 deck 2 empty: LOAD D2, nothing hidden, no MODS menu");
    pr_load(1, 12);
    MCHECK(pr_wait("START D2", 5000) && pr_all(PR_NONE), "P5 deck 2 loaded, 3 % faster: START D2, all five numbers answer none");
    MCHECK(pr_wait("LEVEL 1", 3000), "P6 and LEVEL 1 in turn");
    pr_place(0); jf_play2 = 1;
    MCHECK(pr_log("PRACTICE round: level 1, deck 2 against deck 1, \\+[23][0-9]{4} ppm", 1000) && pr_wait("SLOWER", 4000), "P7 deck 2 starts: the round is on, SLOWER");
    jf_rate2 = 44.1; pr_place(28);
    MCHECK(pr_wait("NUDGE <", 4000), "P8 tempo right, 28 ms ahead: NUDGE <");
    pr_place(2);
    MCHECK(pr_wait("HOLD 12", 9000) && pr_all(PR_NONE), "P9 on the beat: locked, the countdown runs, still hidden");
    MCHECK(pr_log("PRACTICE done: level 1, (9[0-9]|100) points", 9000) && pr_all(PR_REAL), "P10 16 beats later: done, 90 points or more, the numbers are back");
    MCHECK(pr_wait("OFF 2MS", 12000) || pr_wait("OFF 3MS", 12000), "P11 the result pages: the worst beat, 2 or 3 ms (placed at 2)");
    system("grep 'PRACTICE done' /dev/shm/extendrr/extendrr.log | cut -c1-500 | sed 's/^/    | /'");
    jf_play2 = 0; jf_rate2 = 44.1 * 0.98; jf_put(0, 20 * 18900, 0);
    MCHECK(pr_wait("START D2", 9000), "P12 deck 2 stopped: ready for the next round");
    pr_place(0); jf_play2 = 1;
    MCHECK(pr_wait("FASTER", 4000) && pr_all(PR_NONE), "P13 the next round, 2 % slow: FASTER");
    pr_stall = 1; usleep(1000000); int early = pr_all(PR_NONE); usleep(1000000); int late = pr_all(PR_REAL); pr_stall = 0;
    MCHECK(early && late, "P14 the practice thread hangs in the engine: the numbers are back within 2 s by themselves");
    usleep(300000);
    MCHECK(pr_all(PR_NONE), "P15 it goes on: hidden again, the same round");
    pr_sync[1] = 1;
    MCHECK(pr_log("PRACTICE void: SYNC", 1000) && pr_all(PR_REAL) && pr_wait("SYNC ON", 4000), "P16 SYNC on deck 2: void, the numbers are back, SYNC ON");
    jf_play2 = 0; pr_sync[1] = 0; jf_rate2 = 44.1;
    MCHECK(pr_wait("SHUFFLE", 8000), "P17 SYNC off, same tempo as before: SHUFFLE");
    jf_rate2 = 44.1 * 1.02;
    MCHECK(pr_wait("START D2", 5000) && pr_all(PR_NONE), "P18 slider moved: ready");
    MCHECK(pr_shift_back(1) == 3 && pr_all(PR_REAL), "P19 SHIFT + BACK, held or not: the player gets it as always, the numbers are back at once");
    usleep(700000); MCHECK(!pr_log("MENU_OPEN", 0), "P19b and no MODS menu, however long it is held");
    MCHECK(pr_log("PRACTICE off after [0-9]+ s: 1 rounds", 1000) && pr_wait("BPM BACK", 1000) && pr_log("SETTING practice = off", 0), "P20 the session is over, BPM BACK, and the menu says OFF");
    usleep(2000000);
    MCHECK(pr_log("readouts so far", 0) && pr_all(PR_REAL), "P21 the readout is gone");
    MCHECK(!system("test $(grep -c 'PRACTICE on, level' /dev/shm/extendrr/extendrr.log) -eq 1"), "P23 and it does not start again by itself");
    MCHECK(jf_set_calls == 0, "P24 the module never moved a deck");
    if (fails) system("grep -E 'PRACTICE|MENU|READOUT' /dev/shm/extendrr/extendrr.log | cut -c1-420 | sed 's/^/    | /'");
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
