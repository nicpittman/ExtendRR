/* harness_testmode.c -- ExtendRR bench: harness mode `testmode` (test_profile in ExtendRR.txt, src/core/features.c).
 * Included by harness.c after harness_leaveout.c, whose player, fingers and counting it uses.
 *
 * The whole library starts four times more, each in a process of its own: support, standard, a word that is none, no line at all. Compared with
 * developer: its modules are not started, the others are as before, it has fewer threads and changed words of the player's code, and it keeps no
 * key more. Then the logs of developer, which are on without a line, and with leave_out beside it. The rows of the menu: tests/host_testmode_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int tm_out(void) { int n = 0; for (int m = 0; m < lo_nmod; m++) n += !strncmp(lo_s[1].state[m], "LEFT OUT", 8); return n; }
static int tm_log(const char *pat) { char c[300]; snprintf(c, sizeof c, "grep -qE '%s' /dev/shm/extendrr/extendrr.log", pat); return system(c) == 0; }
static int testmode_mode(void)
{
    static const struct { const char *line, *log; int out; } M[] = {
        { "test_profile = support", "TEST_PROFILE support, settings [0-9a-f]{8}$", 10 },
        { "test_profile = standard", "TEST_PROFILE standard, settings [0-9a-f]{8}$", 13 },
        { "test_profile = developr", "TEST_PROFILE there is no .developr.", 13 },
        { "my_test_profile = developer", "TEST_PROFILE standard, settings [0-9a-f]{8}$", 13 },      /* another setting: there is no line */
    };
    int words = 0, k, rounds = 0; struct lo_seen dev;
    fails = 0;
    cv_setup(); cv_mixer(1); psm_standins(); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    lo_s = mmap(NULL, 2 * sizeof *lo_s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (int i = 0; i < xrr_features_count(); i++) for (const char *p = xrr_features[i].modules; *p; ) { size_t l = strcspn(p, "|"); if (lo_nmod < LO_MODS) snprintf(lo_mod[lo_nmod++], 40, "%.*s", (int)l, p); p += l + (p[l] != 0); }
    static const uint32_t W[][3] = { TELE_CODE, REC_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) for (int j = 0; j < 2; j++) words += lo_put(W[i][0] + 4 * j, W[i][1 + j]);
    for (lo_short = 1; rounds < 120 && lo_run(&lo_s[0]) && (k = lo_learn()) > 0; rounds++) words += k;
    lo_short = 0; lo_snapshot();
    MCHECK(lo_run(&lo_s[0]) && tm_log("TEST_PROFILE developer, settings [0-9a-f]{8}$") && !tm_log("LEFT OUT"), "TM1 developer: everything starts that can start here, and the log says which mode");
    dev = lo_s[0]; printf("     developer: %d words, %d threads, %d KB, %d presses kept\n", dev.nhook, dev.threads, dev.kb, lo_kept(&dev));
    int sup = 0;
    for (unsigned i = 0; i < sizeof M / sizeof *M; i++) {
        snprintf(lo_prof, sizeof lo_prof, "%s", M[i].line);
        int ran = lo_run(&lo_s[1]), said = tm_log(M[i].log), bad = lo_check(), out = tm_out();
        printf("     %-28s %d modules not there, %d words, %d threads (%s), %d KB, %d presses kept\n", M[i].line, out, lo_s[1].nhook, lo_s[1].threads, lo_s[1].who, lo_s[1].kb, lo_kept(&lo_s[1]));
        MCHECK(ran && said, "TM2 it starts, and the log says which mode");
        MCHECK(!bad && out == M[i].out, "TM3 the modules it does not have are not started, the others are as in developer");
        if (!i) sup = lo_s[1].nhook; else MCHECK(lo_s[1].nhook < dev.nhook && lo_s[1].nhook <= sup && lo_s[1].threads <= dev.threads, "TM4 standard: fewer changed words of the player's code than in developer, no thread more");
    }
    snprintf(lo_prof, sizeof lo_prof, "test_profile = support"); snprintf(lo_leave, sizeof lo_leave, "headroom test, arcade");
    { int ran = lo_run(&lo_s[1]), bad = lo_check(); MCHECK(ran && !bad && tm_out() > M[0].out, "TM5 support with leave_out: both count"); }
    lo_leave[0] = 0; lo_logs = "";
    { int off = lo_run(&lo_s[1]) && !tm_log("DEBUG_KEYLOG ON|MODULE log_usb ON"); snprintf(lo_prof, sizeof lo_prof, "test_profile = developer");
      MCHECK(off && lo_run(&lo_s[1]) && tm_log("DEBUG_KEYLOG ON") && tm_log("MODULE log_usb ON") && tm_log("MODULE gfxtest ON"), "TM6 no line about the logs and the graphics chip: off with support, on with developer"); }
    lo_logs = "debug = off\nlog_usb = off\n";
    MCHECK(lo_run(&lo_s[1]) && !tm_log("DEBUG_KEYLOG ON|MODULE log_usb ON"), "TM7 a line that says off counts, with developer too");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
