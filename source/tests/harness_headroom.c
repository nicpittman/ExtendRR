/* harness_headroom.c -- ExtendRR bench: harness modes `headroom` and `headroom_refused` (src/mods/headroom).
 * Included by harness.c after harness_prof.c, whose audio write sites and PLAY screen it uses.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void *hr_audio(void *arg)
{
    typedef long (*wr)(uint32_t, uint32_t, uint32_t);
    typedef void (*f4)(uint32_t, uint32_t, uint32_t, uint32_t);
    (void)arg;
    for (int i = 0;; i++) { ((wr)(uintptr_t)0x34d130)(1, 2, 256); if (i % 10 == 0) ((f4)(uintptr_t)W32(0x4c4388))(7, 8, 9, 10); usleep(5000); }
    return NULL;
}
static int hr_wait(const char *pat, int ms) { char c[400]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); for (;; ms -= 100) { if (system(c) == 0) return 1; if (ms <= 0) return 0; usleep(100000); } }
static int hr_threads(void) { int n = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; while (d && (e = readdir(d))) n += e->d_name[0] != '.'; if (d) closedir(d); return n; }
#define HR_LINE "cpu0 idle [0-9]+ % \\(busiest second [0-9]+ %\\), cpu1 idle [0-9]+ % \\([0-9]+ %\\); memory [1-9][0-9]* MB left \\([0-9]+ MB free, the rest is file cache\\); "
static int hr_press(unsigned id) { int n = g_onkey_calls; mk_key(id, 1, 0, 0); mk_key(id, 1, 2, 0); return g_onkey_calls - n; }      /* -> how much of it the player got */
#if __has_include("harness_cdjview.c")
/* `headroom_tour`: with CDJ View and the visualiser in the build, on CDJ View's fake player */
static void cv_setup(void); static void cv_screen(int i, int menu); static void cv_play(int ms); static void cv_cfg(const char *view, const char *more);
static int headroom_tour_mode(void)
{
    static const char *const S[] = { "as set", "cdj view = stacked", "cdj view = double", "cdj view = single", "cdj view = vertical", "vj view = aurora", "vj view = lasers", "vj view = pulsar", "vj view = kaleido", "vj view = tunnel", "vj view = terrain", "vj view = swarm", "vj view = ring", "vj view = wormhole", "vj view = vortex", "vj view = julia" };
    enum { NS = sizeof S / sizeof *S, MSG_STATUS = 0x1e16ae8 };
    char t[340];
    fails = 0;
    pf_setup(); cv_setup();
    W32(0x39f8820) = 0x4c437c; cv_screen(0, 0);                     /* the PLAY screen is up */
    cv_cfg("single", "headroom = run\nheadroom_step_ms = 1500\nsplash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    for (int i = 0; i < 20 && !PLOG("HEADROOM asks"); i++) cv_play(500);
    cv_play(1500);
    MCHECK(!PLOG("HEADROOM run") && ffb_blank == FB_BLANK_UNBLANK, "HT0a it asks first: a box, nothing measured");
    MCHECK(hr_press(0x4206) == 0 && hr_wait("HEADROOM run: All mods on", 1500), "HT0b PUSH starts it, and is kept from the player");
    /* the player has something to say, or a list is up: no box over it, the keys are the player's, and the test waits */
    cv_play(1200); W32(MSG_STATUS) = 201; cv_play(700);
    { int n = hr_press(0x4207), up = ffb_var.xres == 660 && ffb_var.yres == 264 && ffb_blank == FB_BLANK_UNBLANK; W32(MSG_STATUS) = 0; cv_play(700);
      MCHECK(n == 2 && !up && !PLOG("HEADROOM stopped"), "HT0c a warning: the box is away and BACK is the player's; the test is still on"); }
    MCHECK(PLOG("HEADROOM run") && !PLOG("SAVE_NOW"), "HT0e nothing is saved while it runs");
    cv_screen(1, 0); cv_play(4000); { int n = hr_press(0x4206); int done = !system("test $(grep -c 'HEADROOM [a-z].* s: cpu0' /dev/shm/extendrr/extendrr.log) -le 1"); cv_screen(0, 0);
      MCHECK(n == 2 && done, "HT0d a browse list for 4 s: PUSH is the player's, and nothing is measured meanwhile"); }
    for (int i = 0; i < 70 && !PLOG("HEADROOM_RESULT"); i++) cv_play(500);
    for (int i = 0; i < NS; i++) { snprintf(t, sizeof t, "HEADROOM %s, [0-9]+ s: " HR_LINE, S[i]); int ok = hr_wait(t, 0); snprintf(t, sizeof t, "HT%d measured: %s", i + 1, S[i]); MCHECK(ok, t); }
    MCHECK(PLOG("CDJVIEW_SHOWN single") && PLOG("CDJVIEW_SET double") && PLOG("CDJVIEW_SHOWN visualiser") && PLOG("VISUALISER aurora"), "HT9b they were really on the screen");
    MCHECK(PLOG("HEADROOM_RESULT left at the busiest second: cpu0 [0-9]+ % \\([a-z =]+\\)"), "HT10 the result names the screen that leaves the least");
    cv_play(1500);
    MCHECK(hr_press(0x4206) == 0, "HT11 PUSH closes the result, kept from the player"); cv_play(600);
    for (int i = 0; i < 6 && !(ffb_var.xres == 800 && ffb_blank == FB_BLANK_UNBLANK); i++) cv_play(500);
    MCHECK(hr_press(0x4207) == 0 && ffb_var.xres != 660, "HT12 the box is gone, and BACK does not reach the player's screen under CDJ View either");
    MCHECK(PLOG("SAVE_NOW HEADROOM") && (PLOG("SAVELOG no stick with ExtendRR.txt") || PLOG("SAVELOG wrote")), "HT13 the result saved itself, or the log says why not");
    MCHECK(system("grep 'SETTING view' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'view = cdj view' && grep 'SETTING cdjview_layout' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'layout = single'") == 0 && ffb_var.xres == 800 && ffb_blank == FB_BLANK_UNBLANK, "HT11 afterwards: the DJ's own screen is back");
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    system("grep -E 'HEADROOM|SAVE' /dev/shm/extendrr/extendrr.log | cut -c1-330 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#else
static int headroom_tour_mode(void) { return 2; }                  /* no other screens in this source */
#endif
static int headroom_mode(const char *mode)
{
    if (!strcmp(mode, "headroom_tour")) return headroom_tour_mode();
    pthread_t th;
    int refused = !strcmp(mode, "headroom_refused");
    fails = 0;
    pf_setup();
    if (refused) W32(0x34d274) = 0xe1a00000u;                       /* the second write site is not the known call */
    SETCFG(refused ? "rrfx = on\nheadroom = run\nheadroom_step_ms = 1500\n" : "rrfx = on\nheadroom_step_ms = 1500\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    if (refused) {
        if (hr_wait("HEADROOM asks", 1500)) hr_press(0x4206);
        MCHECK(hr_wait("HEADROOM run: All mods on; the audio writes cannot be counted here", 1500), "HRR1 a write site is not stock: said in the log");
        MCHECK(hr_wait("HEADROOM as set, [0-9]+ s: " HR_LINE "audio not counted", 4000) && hr_wait("HEADROOM_RESULT left at the busiest second", 30000), "HRR2 processor and memory are measured all the same");
        MCHECK(W32(0x34d138) == pf_bl(0x34d138, 0xe8c8) && W32(0x34d274) == 0xe1a00000u, "HRR3 both write sites are as they were");
        goto done;
    }
    MCHECK(PLOG("MODULE headroom READY") && W32(0x34d138) == pf_bl(0x34d138, 0xe8c8) && !PLOG("HEADROOM "), "HR1 off: ready, no hook, no line");
    pthread_create(&th, NULL, hr_audio, NULL); usleep(200000);
    int before = hr_threads();
    SETCFG("rrfx = on\nmods = off\nheadroom = log\nheadroom_step_ms = 1500\n");
    MCHECK(hr_wait("HEADROOM log: All mods OFF$", 1500) && hr_wait("HEADROOM log, [0-9]+ s: " HR_LINE "0 dropouts in [1-9][0-9]* audio writes, longest gap [0-9.]+ ms; PLAY screen ([1-9]|[1-9][0-9])\\.[0-9] pictures a second$", 4000),
           "HR2 log, with All mods off: both cores, memory, dropouts, gap and pictures");
    MCHECK(hr_threads() == before, "HR3 no thread of its own");
    SETCFG("rrfx = on\nmods = off\nheadroom = run\nheadroom_step_ms = 1500\n");
    if (hr_wait("HEADROOM asks", 1500)) hr_press(0x4206);
    MCHECK(hr_wait("HEADROOM_RESULT left at the busiest second: cpu0 [0-9]+ % \\(as set\\), cpu1 [0-9]+ % \\(as set\\); memory [1-9][0-9]* MB left", 6000) && !PLOG("SETTING view"), "HR4 run with All mods off: the screen as it is, the result, no other setting touched");
    MCHECK(hr_wait("SETTING headroom = off", 500), "HR5 it is off again");
    usleep(1500000);
    MCHECK(system("[ $(grep -c 'HEADROOM run' /dev/shm/extendrr/extendrr.log) = 1 ]") == 0, "HR6 the file still says run: it does not start again by itself");
    pf_pcm = 0; usleep(50000);
    MCHECK(pf_pcm == 1 && pf_buf == 2 && pf_frames == 256, "HR7 the audio writes arrive unchanged");
done:
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    system("grep -E 'HEADROOM' /dev/shm/extendrr/extendrr.log | cut -c1-330 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
