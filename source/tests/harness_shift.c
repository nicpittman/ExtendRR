/* harness_shift.c -- ExtendRR bench: a held SHIFT and SHIFT + the browse knob (src/mods/menu/shift.c), mode `shift`. Uses
 * harness_cdjview.c's stand-ins, included before it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint8_t sh_pcc[0x100] __attribute__((aligned(8)));
static uint32_t sh_vt[4], sh_list[2];
static void sh_down(void) { mk_key(0x4103, 1, 0, 0); }
static void sh_up(void) { mk_key(0x4103, 1, 2, 0); }
static int sh_n(const char *what)          /* so many lines of the log start with it */
{
    char c[160], t[16] = ""; snprintf(c, sizeof c, "grep -c -E '%s' /dev/shm/extendrr/extendrr.log", what);
    FILE *f = popen(c, "r"); if (f) { if (!fgets(t, sizeof t, f)) t[0] = 0; pclose(f); }
    int n = 0; for (char *p = t; *p >= '0' && *p <= '9'; p++) n = n * 10 + *p - '0';
    return n;
}
static int sh_kept(int d)                  /* SHIFT + turn, SHIFT stays down: 1 = the player did not get the turn */
{
    sh_down(); cv_play(250); int n0 = g_onkey_calls; mk_key(0x4206, 1, 4, d); return g_onkey_calls == n0;
}
/* the player's power manager as it is on the unit, with the PcController that says whether a computer has the player */
static void sh_computer(int on)
{
    map_page(0x478000); W32(0x478eb0 + 12) = 0x24318c;
    sh_vt[2] = 0x2627d8; *(uint32_t *)(sh_pcc + 0x44) = (uint32_t)(uintptr_t)sh_vt; sh_pcc[0x69] = (uint8_t)on;
    sh_list[0] = (uint32_t)(uintptr_t)sh_vt; sh_list[1] = (uint32_t)(uintptr_t)(sh_pcc + 0x44);          /* the first: something else */
    g_pm_obj[0x68 / 4] = (uint32_t)(uintptr_t)sh_list; g_pm_obj[0x70 / 4] = 2; g_pm_obj[0x6c / 4] = 8; g_pm_obj[0] = 0x478eb0;
}

static int shift_mode(void)
{
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    cv_cfg("off", "");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    int n0 = g_onkey_calls, up;
    sh_down(); cv_play(350); up = cv_boot(); cv_play(700);
    CV(up && !cv_boot() && !cv_up() && sh_n("SHIFT_SHEET [0-9]+ keys$") == 1, "SH1 SHIFT held: nothing for a moment, then the sheet");
    sh_up(); cv_play(300); CV(cv_boot() && g_onkey_calls == n0 + 2, "SH2 let go: it is gone, and the player had both ends of SHIFT");
    n0 = g_onkey_calls; up = sh_kept(1); cv_play(300); CV(up && !cv_boot() && !cv_up(), "SH3 SHIFT + turn: the box with the screens, and the player's zoom stays");
    sh_up(); cv_play(1500); CV(cv_up() && sh_n("SHIFT_SCREEN CDJ VIEW rc=0") == 1 && g_onkey_calls == n0 + 2, "SH4 let go: CDJ VIEW is up");
    for (int i = 0; i < 4; i++) { if (!i) sh_kept(1); else mk_key(0x4206, 1, 4, 1); cv_play(60); }
    sh_up(); cv_play(1500); CV(cv_up() && sh_n("SHIFT_SCREEN VJ VIEW rc=0") == 1, "SH5 on to the end: VJ VIEW");
    for (int i = 0; i < 4; i++) { if (!i) sh_kept(-1); else mk_key(0x4206, 1, 4, -1); cv_play(60); }
    sh_up(); cv_play(1500); CV(cv_boot() && sh_n("SHIFT_SCREEN STOCK rc=0") == 1, "SH6 back to the other end: the player's own screen");
    cv_screen(1, 0); cv_play(300); up = sh_kept(1); sh_up(); cv_play(400); CV(!up && cv_boot(), "SH7 in the player's list the turn is the player's");
    cv_screen(0, 0); cv_play(300);

    /* whose the knob is: a mod's question first, then the view's; the settings line leaves turning to the view */
    cv_cfg("double", "slip = off\n"); cv_play(1500); CV(cv_up(), "SH13 CDJ VIEW, for the knob");
    static uint16_t a[CV_N], b[CV_N]; jf_play = jf_play2 = 0; cv_play(6500); cv_snap(a);
    SETKEY("headroom", "run"); for (int i = 0; i < 10 && !sh_n("HEADROOM asks"); i++) cv_play(500);
    cv_play(900); cv_snap(b); CV(sh_n("HEADROOM asks") == 1 && cv_differ(a, b, 180, 165, 440, 150, 1) > 20000, "SH14 over the view the headroom test asks");
    n0 = g_onkey_calls; mk_key(0x4206, 1, 4, 1); mk_push(); cv_play(900); CV(sh_n("HEADROOM run") == 1 && sh_n("CDJVIEW_QUICK") == 0 && g_onkey_calls >= n0, "SH15 PUSH is its answer: it runs, and no quick line opened");
    cv_back(); cv_play(900); CV(sh_n("HEADROOM stopped with BACK") == 1 && cv_up(), "SH16 BACK stops it: the view is back");
    cv_play(6500); cv_snap(a); sh_down(); mk_push(); sh_up(); cv_play(400); cv_snap(b); CV(cv_differ(a, b, 0, 456, 800, 24, 1) > 500, "SH17 SHIFT + PUSH: the quick line is in the last line");
    n0 = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(300); mk_key(0x4206, 1, 4, -1); cv_play(300); mk_push(); cv_play(500); cv_snap(b);      /* it stops at the ends: one of the two changes it */
    int quick = sh_n("CDJVIEW_QUICK"); printf("INFO quick %d zoom %d keys %d\n", quick, sh_n("SETTING cdjview_zoom"), g_onkey_calls - n0);
    CV(quick >= 1 && sh_n("SETTING cdjview_zoom") == 0 && g_onkey_calls == n0, "SH18 while it is there the turn changes its value and nothing zooms, PUSH takes the next setting, the player hears nothing");
    cv_back(); cv_play(400); mk_key(0x4206, 1, 4, -1); cv_play(4000); cv_snap(b); printf("INFO zoom %d, foot %d\n", sh_n("SETTING cdjview_zoom"), cv_differ(a, b, 0, 458, 800, 22, 1)); CV(sh_n("SETTING cdjview_zoom") == 1 && sh_n("CDJVIEW_QUICK") == quick && cv_up() && cv_differ(a, b, 0, 458, 800, 22, 1) < 500, "SH19 BACK closes it, and the turn zooms again");
    cv_cfg("off", ""); cv_play(1500); CV(cv_boot(), "SH20 the player's own screen again");

    sh_computer(1);
    n0 = g_onkey_calls; int sheets = sh_n("SHIFT_SHEET"), took = sh_n("SHIFT_SCREEN");
    up = sh_kept(1); cv_play(100); mk_key(0x4206, 1, 4, 1); sh_up(); cv_play(800);
    CV(!up && g_onkey_calls == n0 + 4 && cv_boot() && sh_n("SHIFT_SCREEN") == took, "SH8 a computer has the player: SHIFT + turn goes there, no box");
    n0 = g_onkey_calls; sh_down(); cv_play(1200); up = cv_boot(); mk_key(0x0209, 0, 0, 0); mk_key(0x0209, 0, 2, 0); sh_up(); cv_play(500);
    CV(up && cv_boot() && g_onkey_calls == n0 + 4 && sh_n("SHIFT_SHEET") == sheets, "SH9 no sheet either, and SHIFT + TAG LIST is the computer's");
    cv_menu(); cv_play(500); CV(!cv_boot(), "SH10 SHIFT + MENU still opens the MODS menu, so there is always a way in"); cv_menu(); cv_play(400);
    sh_computer(0);
    sh_down(); cv_play(1000); CV(!cv_boot() && sh_n("SHIFT_SHEET") == sheets + 1, "SH11 the computer is gone: the sheet is back"); sh_up(); cv_play(300);
    CV(cv_boot() && sh_n("CRASH|SIGSEGV") == 0, "SH12 and nothing is left over");
    system("grep -E 'SHIFT_' /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
