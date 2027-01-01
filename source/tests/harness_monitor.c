/* harness_monitor.c -- ExtendRR bench: harness modes `monitor` and `monitor_refused` (src/mods/monitor), through the real menu with the
 * player's keys, in the ARM build: the Performance page, the line over the player's screen and over CDJ View, the sound that breaks off.
 * Included by harness.c after harness_testpage.c, whose sound and keys it uses. What the numbers mean: tests/host_monitor_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); fflush(stdout); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static void *mo_audio(void *arg) { syscall(SYS_prctl, 15 /* PR_SET_NAME */, "JuceALSA", 0, 0, 0); return tp_audio(arg); }
static int mo_line(void) { return ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres == 792 && ffb_var.yres == 24 && ffb_x == 4 && ffb_y == 456; }
static int mo_until(int want, int ms)
{
    for (; ms > 0 && mo_line() != want; ms -= 50) usleep(50000);
    if (mo_line() != want) printf("     plane %u x %u at %d,%d, blank %d\n", ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_blank);
    return mo_line() == want;
}
static int mo_hooked(void) { return W32(0x34d138) != pf_bl(0x34d138, 0xe8c8); }
static void mo_shot(const char *to)              /* what the plane shows, into the results: as wide as its line, two bytes a dot */
{
    static uint16_t px[CV_N]; char p[200]; FILE *f; const char *dir = getenv("TERM_OUT");
    if (!dir || !ffb_fix.line_length || ffb_var.xres < 792) return;
    snprintf(p, sizeof p, "%s/%s-%u.raw", dir, to, ffb_var.yres); cv_snap(px);
    if ((f = fopen(p, "wb"))) { fwrite(px, 2, ffb_fix.line_length / 2 * ffb_var.yres, f); fclose(f); }
}
/* the last 24 lines of CDJ View: how many letters are light there, on how much of one ground */
static int mo_same; static unsigned mo_ground;
static int mo_over(void)
{
    static uint16_t px[CV_N]; int same = 0, w = (int)ffb_fix.line_length / 2;
    if (!cv_up()) return 0;
    cv_snap(px); const uint16_t *p = px + 470 * w; uint16_t bg = p[8];
    for (int x = 4; x < 796; x++) same += p[x] == bg;
    mo_same = same; mo_ground = bg;
    return bg != 0 && same > 400;                /* CDJ View's own ground there is 0. A long message ("70 times") leaves 466 */
}
static int monitor_mode(const char *mode)
{
    pthread_t th; int refused = !strcmp(mode, "monitor_refused");
    fails = 0;
    pf_setup(); cv_setup(); W32(0x4c4388) = 0x1f6474u; W32(0x4c438c) = 0x1f7b74u; W32(0x39f8820) = 0x4c437c; cv_screen(0, 0); pf_ret = 64;
    if (refused) W32(0x34d274) = 0xe1a00000u;    /* the second write site is not the known call */
    cv_cfg("off", TP_BASE);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    pthread_create(&th, NULL, mo_audio, NULL); pthread_create(&th, NULL, tp_screen, NULL); usleep(2500000);
    MCHECK(!mo_hooked() && !PLOG("MONITOR") && !mo_line(), "MO1 off and no page: nothing is hooked, said or shown");
    int ok = mk_open() && mk_row("Logs and tests", "Performance"); mk_press(0x4206);
    MCHECK(ok && !strcmp(mr.page, "Performance"), "MO2 the row opens the page"); usleep(4500000); mr_read(300); mo_shot("monitor");
    MCHECK(mr.open && !strcmp(mr.page, "Performance"), "MO3 it is still there after some readings");
    if (refused) MCHECK(!mo_hooked() && W32(0x34d274) == 0xe1a00000u, "MOR1 the sound's code is not the known one: nothing is hooked, the page shows the rest");
    else MCHECK(mo_hooked(), "MO4 the sound's blocks are counted, on code that was checked");
    mk_press(0x4206); usleep(300000); MCHECK(PLOG("SETTING monitor = on") && !mo_line(), "MO5 PUSH: the line is on, and waits while the menu is open");
    mk_press(0x4207); mr_read(300); if (strcmp(mr.page, "Speed") || strcmp(mr.row, "Performance")) printf("     page '%s', row '%s'\n", mr.page, mr.row); MCHECK(!strcmp(mr.page, "Speed") && !strcmp(mr.row, "Performance"), "MO6 BACK: its row, on the page Performance of the main menu (Speed is its name inside)"); mk_shut();
    MCHECK(mo_until(1, 4000), "MO7 the menu is closed: one line at the bottom, 792 x 24"); mo_shot("monitor_line");
    MCHECK(tp_press(0x4207) == 2 && tp_press(0x4101) == 2 && tp_press(0x4206) == 2, "MO8 no key is taken for it"); usleep(3000000); MCHECK(mo_line(), "MO9 it stays");
    if (!refused) {
        pf_ret = -32; usleep(60000); pf_ret = 64;
        MCHECK(tp_wait("MONITOR Sound dropped out", 3500) && mo_line(), "MO10 the sound breaks off: the line and the log say so"); usleep(1500000); mo_shot("monitor_bad");
        cv_cfg("single", TP_BASE "monitor = on\n"); int up = 0; for (int i = 0; i < 40 && !(up = mo_over()); i++) usleep(250000); if (!up) printf("     view %d, plane %u x %u at %d,%d, ground %04x on %d of 792\n", cv_up(), ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, mo_ground, mo_same);
        MCHECK(up, "MO11 it lies over the last line of CDJ View too"); cv_cfg("off", TP_BASE "monitor = on\n"); MCHECK(mo_until(1, 6000), "MO12 and over the player's screen again");
        mk_open(); usleep(400000); MCHECK(!mo_line(), "MO13 the menu goes before it"); mk_shut(); MCHECK(mo_until(1, 4000), "MO14 then it is back");
        SETKEY("mods", "off"); MCHECK(mo_until(0, 3000), "MO15 All mods off: away"); usleep(500000); SETKEY("mods", "on"); MCHECK(mo_until(1, 6000), "MO16 and back");
    } else MCHECK(!PLOG("MONITOR Sound dropped out"), "MOR2 what cannot be counted is not claimed");
    SETKEY("monitor", "sign"); int small = 0; for (int i = 0; i < 300 && !(small = ffb_var.xres == 40 && ffb_var.yres == 24 && ffb_blank == FB_BLANK_UNBLANK && ffb_y == 456); i++) usleep(50000); MCHECK(small || refused, "MO16b SIGN: once all is well only the small one in the corner");
    SETKEY("monitor", "off"); MCHECK(mo_until(0, 3000), "MO17 off: away"); usleep(1500000); MCHECK(!mo_line() && !PLOG("CRASH|SIGSEGV"), "MO18 it stays away, nothing crashed");
    tp.stop = 1;
    system("grep -E 'MONITOR|monitor' /dev/shm/extendrr/extendrr.log | cut -c1-390 | sed 's/^/    | /' | tail -20");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
#undef PLOG
