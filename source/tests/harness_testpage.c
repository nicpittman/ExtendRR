/* harness_testpage.c -- ExtendRR bench: harness modes `testpage`, `testpage_profile`, `testpage_savings`, `testpage_ends`, `testpage_all`,
 * `testpage_nosound` and `testpage_refused` (src/mods/tests, src/mods/profile), through the real menu with the player's keys. Included by harness.c after
 * harness_fullcheck.c: two decks and the PLAY screen of harness_cdjview.c, the sound of harness_prof.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); fflush(stdout); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define TP_STICK "/dev/shm/extendrr/cmedia/usb1/sda"
#define TP_BASE "splash = off\nmenu_rows = on\ntests_scale = 60\nprofile_scale = 60\nheadroom_step_ms = 1000\ndecktest_scale = 60\nreverb_rest = on\nscreen_rest = on\nwave_quick = on\n"
#define TP_CPU "busy0=[0-9]+\\.[0-9] user0=[0-9.]+ system0=[0-9.]+ irq0=[0-9.]+ soft0=[0-9.]+"

static struct { volatile int hold, stop, master; } tp;   /* the sound: ms it stays away once; the end of the mixer is there too (testpage_savings) */
static void dq_page(uintptr_t a);
static void gqs_att(void *self, float *lr, int n);
static void *tp_audio(void *arg)                 /* two outputs in turn, as the player's sound thread */
{
    typedef long (*wr)(uint32_t, uint32_t, uint32_t); typedef void (*f4)(uint32_t, uint32_t, uint32_t, uint32_t);
    (void)arg;
    for (int i = 0; !tp.stop; i++) {
        if (tp.hold) { usleep((unsigned)tp.hold * 1000); tp.hold = 0; }
        ((wr)(uintptr_t)0x34d130)(1, 2, 64); ((wr)(uintptr_t)0x34d26c)(3, 4, 64);
        if (tp.master) { static uint8_t talk[16]; float sum[128]; memset(sum, 0, sizeof sum); ((void (*)(void *, float *, int))(uintptr_t)0x76298)(talk, sum, 64); }
        if (i % 25 == 0) ((f4)(uintptr_t)W32(0x4c4388))(7, 8, 9, 10);
        usleep(1451);
    }
    return NULL;
}
static void *tp_screen(void *arg) { (void)arg; while (!tp.stop) cv_play(200); return NULL; }
static void tp_songs(int a, int b) { cv_stat[0][1] = a ? 2 : 3; cv_stat[1][1] = b ? 2 : 3; }
static int tp_wait(const char *pat, int ms) { return hr_wait(pat, ms); }
static int tp_count(const char *pat) { return fc_count(pat); }
static int tp_press(unsigned id) { int n = g_onkey_calls; mk_key(id, 0, 0, 0); usleep(20000); mk_key(id, 0, 2, 0); usleep(20000); return g_onkey_calls - n; }      /* -> how much of it the player got */
static int tp_mine(void)                 /* PLAY is the player's, and BACK but under CDJ View: there it would open the player's list unseen (menu.c back_key). PUSH is CDJ View's while that is up */
{
    int view = cv_up(), back = tp_press(0x4207), play = tp_press(0x4101), ok = (back == 2 || (view && !back)) && play == 2;
    if (!ok) printf("     the player got %d of BACK and %d of PLAY, view %d, plane %u x %u\n", back, play, view, ffb_var.xres, ffb_var.yres);
    return ok;
}
static void tp_clear(void) { system("> /dev/shm/extendrr/extendrr.log"); }
static int tp_page(const char *row)              /* the first list, or the second one behind "One test at a time" */
{
    static const char *const FIRST[] = { "Quick check", "Full check, hands off", "Full hands-on", "Controls", "Hardware check", "One test at a time", "Live log", "Terminal", "Look inside" };
    for (unsigned i = 0; i < sizeof FIRST / sizeof *FIRST; i++) if (!strcmp(row, FIRST[i])) return mk_open() && mk_row("Tests", row);
    if (!mk_open() || !mk_row("Tests", "One test at a time")) return 0;
    mk_press(0x4206);
    return mk_walk(row);
}
static int tp_begin(const char *row, int turns)  /* its card, a choice, and PUSH */
{
    int ok = tp_page(row);
    mk_press(0x4206); ok &= !strcmp(mr.row, "card 1");
    for (int i = 0; i < turns; i++) mk_turn(1);
    mk_press(0x4206); usleep(200000); mr_read(0);
    return ok && !mr.open;
}
static int tp_threads(void) { int n = 0; char p[80], b[40]; struct dirent *e; DIR *d = opendir("/proc/self/task"); while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && !strncmp(b, "xrr-profile", 11)) n++; fclose(f); } if (d) closedir(d); return n; }
static void tp_rest(void) { for (int i = 0; i < 60 && tp_threads(); i++) usleep(100000); usleep(700000); }
static int tp_own(void)                          /* the DJ's own screen is back: what each key said last */
{
    return system("L=/dev/shm/extendrr/extendrr.log; for k in view:'cdj view' cdjview_layout:single vj_picture:aurora; do s=$(grep \"SETTING ${k%%:*} = \" $L | tail -1); [ -z \"$s\" ] || echo \"$s\" | grep -q \"= ${k#*:}\" || exit 1; done") == 0;
}

/* the test mode, through the menu: one line of the file on the stick, and nothing else changes until power on (the modes themselves: harness_testmode.c) */
static void testpage_mode_row(void)
{
#define TP_FILE TP_STICK "/ExtendRR.txt"
    FILE *f = fopen(TP_FILE, "w"); if (f) { fputs("# test_profile = standard\r\ntest_profile = developer\r\nmods = on\r\n", f); fclose(f); }
    tp_clear(); int ok = tp_page("Test mode"); mk_press(0x4206); ok &= !strcmp(mr.row, "card 3"); mk_turn(-1); mr_read(300); ok &= !strcmp(mr.row, "card 2") && !PLOG("SETTING test_profile");
    MCHECK(ok, "TP40 Test mode opens on DEVELOPER; turning only looks");
    mk_press(0x4206); MCHECK(tp_wait("SAVELINE test_profile = support is in ", 9000) && mr.open, "TP41 PUSH: it is saved, and the menu stays");
    MCHECK(system("printf '# test_profile = standard\\r\\ntest_profile = support  \\r\\nmods = on\\r\\n' | cmp - " TP_FILE) == 0, "TP42 one value of the file has changed, not one byte more");
    mk_press(0x4207); MCHECK(!strcmp(mr.row, "Test mode") && mk_walk("Deck test") && mk_walk("Headroom test"), "TP43 until power off every test is there still"); mk_shut();
    unlink(TP_FILE); tp_clear(); ok = tp_page("Test mode"); mk_press(0x4206); mk_turn(-1); mk_press(0x4206);
    MCHECK(ok && tp_wait("SAVELINE .*NOT saved", 9000), "TP44 no such file on a stick: said, not made"); MCHECK(access(TP_FILE, F_OK) != 0, "TP45 and none is there"); mk_press(0x4207); mk_shut();
}

static void testpage_small(void)
{
    MCHECK(PLOG("MODULE tests READY") && PLOG("MODULE profile READY") && !PLOG("TESTS_|PROFILE_") && !tp_threads() && W32(0x34d138) == pf_bl(0x34d138, 0xe8c8), "TP1 off: ready, no line, no thread, no hook");
    MCHECK(mk_open() && mk_row("Tests", "Full check, hands off"), "TP2 More > Tests: the page");
    static const char *const R[] = { "Quick check", "Full hands-on", "Controls", "Hardware check", "One test at a time", "Look inside", "Terminal", "Live log" }, *const ONE[] = { "Headroom test", "Deck test", "Performance profile", "Find savings", "Stick speed", "Screen speed", "Sound path", "Lights", "Speed for stems", "3 and 4 deck demo", "Test mode" };
    int n = 0; for (unsigned i = 0; i < sizeof R / sizeof *R; i++) { int ok = mk_walk(R[i]); if (!ok) printf("     no line %s\n", R[i]); n += ok; }
    MCHECK(n == (int)(sizeof R / sizeof *R) && !mk_walk("Memory card"), "TP3 a line for each kind of check and each tool");
    mk_walk("One test at a time"); mk_press(0x4206); n = 0; for (unsigned i = 0; i < sizeof ONE / sizeof *ONE; i++) { int ok = mk_walk(ONE[i]); if (!ok) printf("     no line %s\n", ONE[i]); n += ok; }
    mk_press(0x4207); MCHECK(n == (int)(sizeof ONE / sizeof *ONE) && !strcmp(mr.row, "One test at a time"), "TP3b every test on its own, BACK goes to the first list");
    mk_walk("Look inside"); mk_press(0x4206); int in = !strcmp(mr.page, "Look inside"); mk_press(0x4207);
    MCHECK(in && !strcmp(mr.page, "Tests") && !strcmp(mr.row, "Look inside"), "TP4 a tool opens its page, BACK comes back to its line"); mk_press(0x4207);
    MCHECK(!strcmp(mr.page, "Logs and tests") && !strcmp(mr.row, "Tests"), "TP5 BACK: Tools, on its row"); mk_shut();

    MCHECK(tp_page("Stick speed"), "TP6 the stick's line"); mk_press(0x4206); in = !strcmp(mr.row, "card 1"); mk_press(0x4207);
    MCHECK(in && !strcmp(mr.row, "Stick speed") && !PLOG("TESTS start"), "TP7 PUSH opens its card, BACK closes it, nothing has begun");
    mk_press(0x4206); mk_press(0x4206); usleep(300000); mr_read(0);
    MCHECK(!mr.open && tp_wait("TESTS_RESULT Stick speed: (OK|LOOK AT THIS)\\. USB 1 ", 8000), "TP8 PUSH again: the menu closes, it runs, its result is in the log");
    MCHECK(tp_wait("TESTS_SAVED SAVED TO USB", 5000) && system("grep -q 'TESTS_RESULT Stick speed' " TP_STICK "/ExtendRR_LOG/saved_log-1.txt") == 0, "TP9 the log is on the stick by itself, with that line in it"); usleep(500000);
    { int a = tp_press(0x4207); usleep(500000); MCHECK(a == 0 && tp_mine(), "TP10 BACK closes the result and is kept; then the keys are the player's"); }
    MCHECK(tp_begin("Screen speed", 0) && tp_wait("TESTS_RESULT Screen speed: (OK|LOOK AT THIS)\\. .*[0-9]+\\.[0-9] frames per second", 6000) && PLOG("TESTS_SCREEN player [0-9.]+ a second"), "TP11 screen speed"); usleep(300000); tp_press(0x4207); usleep(600000);
    MCHECK(tp_begin("Sound path", 0) && tp_wait("TESTS_RESULT Sound path: (OK|LOOK AT THIS)\\. no gap", 6000) && PLOG("TESTS_SOUND [1-9][0-9]* writes, 0 dropouts"), "TP12 sound path: every block is counted"); usleep(300000); tp_press(0x4207); usleep(600000);
    MCHECK(tp_begin("Sound path", 0) && tp_wait("TESTS start Sound path", 2000) && (usleep(300000), tp_press(0x4207) == 0) && tp_wait("TEST_END Sound path: stopped with BACK, 0:[0-9]+ were left", 1500) && PLOG("TESTS_RESULT Sound path: not tested\\. stopped"), "TP13 BACK stops it, and is kept");
    usleep(600000); MCHECK(tp_mine(), "TP14 the next keys are the player's");
    pf_ret = -32; MCHECK(tp_begin("Sound path", 0) && tp_wait("TESTS_RESULT Sound path: LOOK AT THIS\\. the sound dropped out [1-9][0-9]* times?", 6000), "TP15 a sound that breaks off is seen"); pf_ret = 64; usleep(300000); tp_press(0x4207); usleep(600000);
    int lights = tp_begin("Lights", 0) && tp_wait("TESTS start Lights", 1500);
    if (PLOG("TESTS_RESULT Lights: not tested")) MCHECK(lights, "TP16 lights: this bench has no known ones, said so");
    else { usleep(3000000); MCHECK(lights && tp_press(0x4206) == 0 && tp_wait("TESTS_RESULT Lights: OK\\. all four lit up", 2000), "TP16 lights: all four in turn, and PUSH says yes"); }
    usleep(500000); tp_press(0x4207); usleep(500000);
    cv_cfg("single", TP_BASE "tests = lights\n"); usleep(900000);
    MCHECK(tp_count("TESTS start Lights") == 1, "TP17 the word in the file alone: it asks first"); tp_press(0x4207); usleep(500000); MCHECK(tp_mine(), "TP18 BACK: not now");
    int a, b; MCHECK(tp_begin("Controls", 0) && tp_wait("FULLCHECK_START", 2000) && !PLOG("HEADROOM run"), "TP19 Controls: Full check's keys alone"); usleep(400000);
    a = tp_press(0x4101); usleep(300000); b = tp_press(0x4207); MCHECK(a == 0 && b == 0 && tp_wait("TESTS_RESULT Controls: ", 3000), "TP20 PLAY is kept, BACK ends it, the page has the result"); usleep(4500000);
    MCHECK(tp_press(0x4101) == 2 && tp_mine(), "TP21 then the keys are the player's");
}

static void testpage_profile(void)
{
    static const char *const V[] = { "THE PLAYER ALONE", "THE PLAYER ALONE, OUR SAVINGS OFF", "THE PLAYER, 3-BAND WAVEFORM", "CDJ VIEW STACKED", "CDJ VIEW DOUBLE", "CDJ VIEW SINGLE", "CDJ VIEW VERTICAL", "VJ VIEW AURORA", "VJ VIEW LASERS" };
    char t[400]; int n = 0;
    MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_BEGIN form=1 build=\"v[^\"]+\" mods=on$", 3000) && !PLOG("PROFILE asks"), "PP1 from its card it begins at once");
    MCHECK(tp_wait("PROFILE_END how=\"done\" steps=([0-9]+) of=\\1 seconds=[0-9]+", 120000), "PP2 it runs to its end, every screen was measured"); usleep(300000);
    for (unsigned i = 0; i < sizeof V / sizeof *V; i++) { snprintf(t, sizeof t, "PROFILE_STEP nr=[0-9]+ name=\"%s\" s=[0-9]+\\.[0-9] " TP_CPU " .*mhz=[0-9]+ switches=[0-9]+ interrupts=[0-9]+ wants=[0-9.]+ stuck=[0-9.]+$", V[i]); int ok = tp_wait(t, 0); if (!ok) printf("     no line for %s\n", V[i]); n += ok; }
    MCHECK(n == (int)(sizeof V / sizeof *V), "PP3 a line for each screen");
    MCHECK(PLOG("PROFILE_SAVINGS reverb_rest=(on|refused) screen_rest=(on|refused) wave_quick=(on|refused) reverb_rests_now=[01]$") && PLOG("PROFILE_STEP nr=2 name=\"THE PLAYER ALONE, OUR SAVINGS OFF\"") && PLOG("PROFILE_SAVED name=\"the player alone\" busy0=-?[0-9]+\\.[0-9] busy1=-?[0-9]+\\.[0-9]$"), "PP3b which savings are on, and the player alone without them");
    MCHECK(PLOG("CDJVIEW_SHOWN stacked") && PLOG("CDJVIEW_SHOWN visualiser"), "PP4 they were really up");
    MCHECK(PLOG("PROFILE_SOUND nr=1 blocks=[1-9][0-9]* mean_us=[0-9]+ longest_us=[0-9]+ longest_at_ms=[0-9]+ gap_us=[1-9][0-9]* per_100us=[0-9,]+$") && PLOG("PROFILE_SCREEN nr=1 a_second=[1-9]") && PLOG("PROFILE_COLUMNS nr=[0-9]+ a_picture=[1-9]"), "PP5 the sound's blocks, the player's screen and its columns");
    MCHECK(PLOG("PROFILE_HOOK nr=[0-9]+ name=\"[^\"]*\" a_second=[0-9.]+ mean_us=[0-9]+ longest_us=[0-9]+ mb_s=[0-9]+$") && tp_count("PROFILE_HOOK nr=4 ") >= 3, "PP6 our own hooks and pictures");
    MCHECK(PLOG("PROFILE_THREAD nr=1 name=\"[^\"]+\" core=[0-9]+ share=[0-9.]+ user=[0-9.]+ system=[0-9.]+ slept=[0-9]+ forced=[0-9]+ place=-?[0-9]+$"), "PP7 the threads");
    MCHECK(PLOG("PROFILE_AREA name=\"ExtendRR\" kb=[1-9][0-9]* in_use_kb=[1-9]") && tp_count("PROFILE_BLOCK from=0x") >= 1 && tp_count("PROFILE_TASK name=") >= 5 && tp_count("PROFILE_PROCESS name=") >= 1 && PLOG("PROFILE_KERNEL threads=") && tp_count("PROFILE_LIB name=\"") >= 3, "PP7b once: who has the memory, every thread, every process, the libraries");
    /* pf_where.c looks at processors 0 and 1, all the player has. Beside other modes this one may be given a pair without them: then it fails here and passes alone */
    MCHECK(PLOG("PROFILE_WHERE screen=\"THE PLAYER ALONE\" name=") && PLOG("PROFILE_WHERE screen=\"CDJ VIEW STACKED\" name=") && PLOG("PROFILE_WHERE screen=\"VJ VIEW AURORA\" name=") && !PLOG("PROFILE_WHERE screen=\"CDJ VIEW DOUBLE"), "PP7c where the busy threads are, on three screens");
    MCHECK(tp_count("PROFILE_PIECE ") >= 5 && PLOG("PROFILE_PIECE name=\"[^\"]+\" least_ns=[0-9]+\\.[0-9] mean_ns=[0-9]+\\.[0-9] runs=[0-9]+ instructions=[1-9]") && tp_count("PROFILE_MEMORY kb=") == 4 && tp_count("PROFILE_COPY what=") == 2, "PP8 work of a known size, the memory");
    MCHECK(tp_count("PROFILE_EFFECT kind=color") == 12 && tp_count("PROFILE_EFFECT kind=page") >= 6, "PP9 every effect"); MCHECK(tp_count("PROFILE_EFFECT kind=groove") == 6, "PP9b and the groovebox's six pieces");
    MCHECK(PLOG("PROFILE_STICK usb=1 mb_s=[0-9]+\\.[0-9] longest_ms=[0-9]+ kb=[1-9]"), "PP10 the stick");
    MCHECK(tp_count("PROFILE_SUMMARY look=") >= 5 && PLOG("PROFILE_SUMMARY look=[01] text=\"Most work: .*, [0-9]+ % of processor [1-9][0-9]*\""), "PP11 the whole of it in plain words");          /* the computer this runs on has more than the player's two processors */
    MCHECK(tp_own() && system("grep 'SETTING profile = ' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q '= off'") == 0, "PP12 the DJ's own screen is back, the test is off");
    MCHECK(tp_wait("TESTS_SAVED SAVED TO USB: the log and profile-1.txt", 8000) && system("grep -q PROFILE_BEGIN " TP_STICK "/ExtendRR_LOG/profile-1.txt && grep -q PROFILE_END " TP_STICK "/ExtendRR_LOG/profile-1.txt && ! grep -q -i -E 'alpha|beta|\\.mp3|\\.wav' " TP_STICK "/ExtendRR_LOG/profile-1.txt") == 0, "PP13 on the stick as a file and in the log, no song in it");
    MCHECK(system("awk 'length > 384' " TP_STICK "/ExtendRR_LOG/profile-1.txt | grep -q .") != 0, "PP14 no line that is too long");
    MCHECK(tp_press(0x4206) == 0, "PP15 PUSH closes the result, kept from the player"); usleep(600000); MCHECK(tp_mine(), "PP16 closed: they are the player's"); tp_rest();
    MCHECK(!tp_threads() && PLOG("TESTS_RESULT Performance profile: (OK|LOOK AT THIS)\\. "), "PP17 its thread is gone, the page has the result");
    MCHECK(PLOG("PROFILE_CLOCK mhz=[1-9][0-9]* low=[0-9]+ high=[0-9]+ how=\"measured\" heat=\"not measured\"$") && PLOG("PROFILE_SYSTEM .*counters=\"not used\""), "PP18 the clock is measured, the heat and the processor's counters are not, and it says so");
    system("cp " TP_STICK "/ExtendRR_LOG/profile-1.txt ./testpage_profile.log; for w in 'SOUND nr=1 ' 'SCREEN nr=1 ' 'COLUMNS' 'WHERE' 'LIB' 'DEVICE' 'KERNEL' 'SYSTEM'; do grep -m 3 \"PROFILE_$w\" ./testpage_profile.log | cut -c1-260 | sed 's/^/INFO /'; done; wc -c ./testpage_profile.log");
}

/* stopped by each way, in each part: each time the keys, the screen and the thread are given back */
static int tp_back(const char *how) { tp_rest(); int k = tp_mine(), o = tp_own(), t = tp_threads(); if (!k || !o || t) printf("     after %s: keys %d, screen %d, threads %d\n", how, k, o, t); return k && o && !t; }
static void testpage_ends(void)
{
    static const char *const AT[] = { "PROFILE_BEGIN", "PROFILE_STEP nr=1 ", "PROFILE_STEP nr=3 ", "PROFILE_INTERRUPT|PROFILE_PIECE", "PROFILE_PIECE .*column|PROFILE_EFFECT", "PROFILE_EFFECT kind=page", "PROFILE_MEMORY", "PROFILE_COPY" };
    char t[160];
    for (unsigned i = 0; i < sizeof AT / sizeof *AT; i++) {
        tp_clear();
        int ok = tp_begin("Performance profile", 0) && tp_wait(AT[i], 90000), k = tp_press(0x4207), now_ = tp_press(0x4101);
        ok &= tp_wait("PROFILE_END how=\"(stopped|done)\"", 4000);
        snprintf(t, sizeof t, "PE%u BACK at %.30s: kept, the next key is the player's at once, everything is given back", i + 1, AT[i]);
        MCHECK(ok && k == 0 && now_ == 2 && tp_wait("TESTS_SAVED SAVED TO USB", 8000) && tp_back(AT[i]), t);
    }
    tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_STEP nr=3 ", 60000), "PE10 again"); tp_songs(1, 0);
    usleep(6000000); MCHECK(!PLOG("PROFILE_END") && !PLOG("PROFILE_PIECE"), "PE10b a deck stops: it waits, nothing ends");
    MCHECK(tp_wait("PROFILE_END how=\"no two songs\" steps=([3-9]|1[0-4]) ", 60000) && PLOG("PROFILE_PIECE") && PLOG("PROFILE_MEMORY") && tp_wait("TESTS_RESULT Performance profile: LOOK AT THIS\\. no two songs played", 3000), "PE11 nobody starts it again: the look at the screens ends, what needs no song is still measured"); usleep(400000); tp_press(0x4207); MCHECK(tp_back("a song ended"), "PE12 and all is given back");
    tp_songs(0, 0); tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_END how=\"no two songs\" steps=0 ", 60000), "PE13 no song at all: it waits, then measures only the rest"); usleep(400000); tp_press(0x4207); tp_songs(1, 1); MCHECK(tp_back("no song"), "PE14 and all is given back");
    tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_STEP nr=2 ", 60000), "PE15 again"); cv_load(1, 7, 303); usleep(1200000); { int n = tp_count("PROFILE_STEP "); usleep(1500000); int m = tp_count("PROFILE_STEP "); cv_load(1, 18, 303);
      MCHECK(m <= n + 1 && !PLOG("PROFILE_END") && tp_wait("PROFILE_STEP nr=4 ", 20000), "PE16 a deck loads: nothing is measured meanwhile, then it goes on"); }
    tp.hold = 4500; MCHECK(tp_wait("PROFILE_STOPPED [0-9]+ us between two blocks of the sound", 12000) && tp_wait("PROFILE_END how=\"sound came late\"", 5000), "PE17 the sound comes late: it ends at once"); usleep(400000); tp_press(0x4207); MCHECK(tp_back("late sound"), "PE18 and all is given back");
    tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_STEP nr=1 ", 60000), "PE19 again"); { int n = tp_press(0x8002); MCHECK(n == 2 && tp_wait("PROFILE_END how=\"stopped\"", 4000) && (usleep(3500000), !PLOG("TESTS_SAVED")) && tp_wait("TESTS_SAVED SAVED TO USB", 8000), "PE20 USB STOP is the player's, ends it, and nothing is written while that stick may be pulled; it is still in: saved a little later"); } MCHECK(tp_back("USB STOP"), "PE21 and all is given back");
    system("mv " TP_STICK "/ExtendRR.txt " TP_STICK "/away.txt"); tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_BEGIN", 3000), "PE22 no stick"); usleep(500000); tp_press(0x4207);
    MCHECK(tp_wait("TESTS_SAVED NOT SAVED: no stick with ExtendRR.txt", 6000) && tp_back("no stick"), "PE23 said so, and all is given back"); system("mv " TP_STICK "/away.txt " TP_STICK "/ExtendRR.txt");
    tp_clear(); MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_STEP nr=1 ", 60000), "PE24 again"); SETKEY("mods", "off"); MCHECK(tp_wait("PROFILE_END how=\"stopped\"", 4000), "PE25 All mods off ends it"); usleep(600000); SETKEY("mods", "on"); usleep(800000); MCHECK(tp_back("All mods off"), "PE26 and all is given back");
    cv_cfg("single", TP_BASE "profile = run\n"); tp_clear(); MCHECK(tp_wait("PROFILE asks", 3000) && !PLOG("PROFILE_BEGIN"), "PE27 started without the page: it asks"); usleep(400000); MCHECK(tp_press(0x4207) == 0 && tp_wait("PROFILE not started", 1500) && !PLOG("PROFILE_BEGIN") && tp_back("the question"), "PE28 BACK: not now");
}

/* "Find savings": all of it, then BACK, a song that ends, a late sound, USB STOP and no stick in the middle of its parts. The numbers mean nothing here */
static int tp_mods(void) { return system("s=$(grep 'SETTING mods = ' /dev/shm/extendrr/extendrr.log | tail -1); [ -z \"$s\" ] || echo \"$s\" | grep -q '= on'") == 0; }
static int tp_given(const char *how) { int b = tp_back(how), m = tp_mods(); if (!m) printf("     after %s: All mods is off\n", how); return b && m; }
static void testpage_savings(void)
{
    static const char *const L[] = { "C0", "C2", "C4", "C5", "C8", "C10", "C0end" }; char t[300]; int n = 0;
    MCHECK(tp_begin("Find savings", 0) && tp_wait("PROFILE_BEGIN form=1 kind=savings build=\"v[^\"]+\" mods=on parts=switches,sound,load,facts", 3000) && !PLOG("FIND_SAVINGS asks"), "TV1 from its card it begins at once, with all parts");
    MCHECK(tp_wait("PROFILE_END how=\"done\" steps=([0-9]+) of=\\1 seconds=[0-9]+", 150000), "TV2 it runs to its end"); usleep(300000);
    MCHECK(tp_count("PROFILE_QUARTER key=screen_rest nr=[1-4] on=[01] same_place=[01] busy0=") == 4 && tp_count("PROFILE_QUARTER key=wave_quick nr=[1-4] ") == 4 && tp_count("PROFILE_SAVING key=") == 3 && PLOG("PROFILE_SAVING key=screen_rest name=\"Pause hidden screen\" how=\"measured\" gain0=-?[0-9.]+ gain1="), "TV3 the savings on, off, off, on");
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) { snprintf(t, sizeof t, "PROFILE_LOAD nr=\"%s\" name=\"[^\"]+\" is=([12] busy0=|0 why=\")", L[i]); int ok = tp_wait(t, 0); if (!ok) printf("     no line for %s\n", L[i]); n += ok; }
    MCHECK(n == (int)(sizeof L / sizeof *L) && PLOG("PROFILE_LOAD nr=\"C0\" name=\"the player alone\" is=1 ") && PLOG("PROFILE_LOAD nr=\"C0end\" name=\"the player alone\" is=1 ") && PLOG("PROFILE_YARDSTICK first_us="), "TV4 each load has its line, the player alone first and last");
    MCHECK(PLOG("SETTING mods = off") && tp_mods(), "TV5 All mods was off for the player alone, and is on again");
    MCHECK(PLOG("PROFILE_NEAR of=\"C0\" from_us=[0-9]+ step_us=25 blocks=[0-9,]+$") && tp_count("PROFILE_LONG nr=") == 10 && PLOG("PROFILE_COST clock_ns=[1-9][0-9]* readings_a_block=[1-9]") && PLOG("PROFILE_WAITED longest_us=[0-9]+"), "TV6 blocks in steps of 25 us, the ten longest, and what the counting costs");
    MCHECK(PLOG("PROFILE_FACT name=\"processor\" part=\"") && PLOG("PROFILE_FACT name=\"second cache\"") && PLOG("PROFILE_CACHE read128_ns=[0-9.]+ read384_ns=[0-9.]+ read768_ns=[0-9.]+$") && PLOG("PROFILE_FACT name=\"temperature\" how=\"not measured\"") && PLOG("PROFILE_FACT name=\"songs\" deck1="), "TV7 the small questions");
    MCHECK(tp_count("PROFILE_SUMMARY look=") >= 4 && PLOG("PROFILE_SUMMARY look=[01] text=\"Pause hidden screen: ") && PLOG("PROFILE_SUMMARY look=[01] text=\"Longest block: "), "TV8 the page");
    MCHECK(tp_own() && tp_wait("TESTS_SAVED SAVED TO USB: the log and savings-1.txt", 8000) && system("f=" TP_STICK "/ExtendRR_LOG/savings-1.txt; grep -q PROFILE_END $f && ! grep -q -i -E 'alpha|beta|serial' $f && ! awk 'length > 384' $f | grep -q .") == 0, "TV9 the DJ's own screen is back; on the stick as a file, no song in it, no line too long");
    MCHECK(tp_press(0x4206) == 0, "TV10 PUSH closes the result"); usleep(600000); MCHECK(tp_given("the end"), "TV11 and all is given back");
    system("cp " TP_STICK "/ExtendRR_LOG/savings-1.txt ./testpage_savings.log; grep -E 'AGAIN|QUARTER|SAVING|FACT|CACHE|LONG nr=1 |COST|WAITED|MOST|YARD|SUMMARY|LOAD|AFTER|READING' ./testpage_savings.log | cut -c1-260 | sed 's/^/INFO /'; wc -c ./testpage_savings.log");

    static const char *const AT[] = { "PROFILE_BEGIN", "PROFILE_FACT name=.songs", "PROFILE_QUARTER key=screen_rest nr=2 ", "PROFILE_QUARTER key=wave_quick nr=1 ", "PROFILE_LOAD nr=.C0. ", "PROFILE_LOAD nr=.C4. ", "PROFILE_LOAD nr=.C10. " };
    for (unsigned i = 0; i < sizeof AT / sizeof *AT; i++) {
        tp_clear();
        int ok = tp_begin("Find savings", 0) && tp_wait(AT[i], 90000), k; usleep(i % 3 * 200000); k = tp_press(0x4207);
        ok &= tp_wait("PROFILE_END how=\"(stopped|done)\"", 4000);
        snprintf(t, sizeof t, "TW%u BACK at %.40s: kept, it ends, everything is as before", i + 1, AT[i]); MCHECK(ok && k == 0 && tp_wait("TESTS_SAVED SAVED TO USB", 8000) && tp_given(AT[i]), t);
    }
    tp_clear(); MCHECK(tp_begin("Find savings", 0) && tp_wait("PROFILE_QUARTER key=screen_rest nr=2 ", 60000), "TW10 again"); tp_songs(1, 0); usleep(1500000); n = tp_count("PROFILE_QUARTER key=screen_rest"); tp_songs(1, 1);
    MCHECK(n <= 3 && tp_wait("PROFILE_SAVING key=screen_rest .* how=\"measured\"", 30000) && tp_count("PROFILE_QUARTER key=screen_rest nr=1 ") >= 1, "TW11 a song ends: nothing is measured meanwhile, then it goes on"); if (!PLOG("PROFILE_SAVING key=screen_rest .* how=\"measured\"")) system("grep -E 'PROFILE_|TEST_SONGS' /dev/shm/extendrr/extendrr.log | cut -c1-170 | sed 's/^/     /' | tail -30");
    tp.hold = 4500; MCHECK(tp_wait("PROFILE_STOPPED [0-9]+ us between two blocks of the sound", 12000) && tp_wait("PROFILE_END how=\"sound came late\"", 5000), "TW12 the sound comes late: it ends at once"); usleep(400000); tp_press(0x4207); MCHECK(tp_given("late sound"), "TW13 and all is given back");
    tp_clear(); MCHECK(tp_begin("Find savings", 0) && tp_wait("PROFILE_LOAD nr=.C0. ", 90000), "TW14 again"); tp.hold = 4500; MCHECK(tp_wait("PROFILE_LOAD nr=.C2. name=.CDJ View. is=2 ", 20000) && tp_wait("PROFILE_LOAD nr=.C4. .* is=0 why=.The sound got tight before", 3000) && tp_wait("PROFILE_LOAD nr=.C0end. .* is=1 ", 20000) && tp_wait("PROFILE_END how=.done.", 5000) && PLOG("Load test: the sound got tight at C2"), "TW15 in the load test it takes the load away, says where, and measures the player alone once more"); if (!PLOG("Load test: the sound got tight at C2")) system("grep -E 'PROFILE_LOAD|PROFILE_AGAIN|PROFILE_END|SUMMARY|STOPPED' /dev/shm/extendrr/extendrr.log | cut -c1-170 | sed 's/^/     /' | tail -30"); usleep(400000); tp_press(0x4207); MCHECK(tp_given("a tight sound"), "TW16 and all is given back");
    tp_clear(); MCHECK(tp_begin("Find savings", 1) && tp_wait("PROFILE_BEGIN .* parts=switches$", 3000) && tp_wait("PROFILE_QUARTER", 30000), "TW17 the savings alone"); { int k = tp_press(0x8002); MCHECK(k == 2 && tp_wait("PROFILE_END how=\"stopped\"", 4000) && tp_wait("TESTS_SAVED SAVED TO USB", 12000) && tp_given("USB STOP"), "TW18 USB STOP is the player's and ends it"); }
    system("mv " TP_STICK "/ExtendRR.txt " TP_STICK "/away.txt"); tp_clear(); MCHECK(tp_begin("Find savings", 0) && tp_wait("PROFILE_BEGIN", 3000), "TW19 the stick is pulled"); usleep(900000); tp_press(0x4207);
    MCHECK(tp_wait("TESTS_SAVED NOT SAVED: no stick with ExtendRR.txt", 6000) && tp_given("no stick"), "TW20 said so, and all is given back"); system("mv " TP_STICK "/away.txt " TP_STICK "/ExtendRR.txt");
    tp_clear(); MCHECK(tp_begin("Find savings", 0) && tp_wait("PROFILE_LOAD nr=.C2. ", 90000), "TW21 again"); SETKEY("mods", "off"); MCHECK(tp_wait("PROFILE_END how=\"stopped\"", 4000), "TW22 the DJ switches All mods off: it ends"); usleep(600000); SETKEY("mods", "on"); usleep(800000); MCHECK(tp_given("All mods off"), "TW23 and all is given back");
    cv_cfg("single", TP_BASE "gfxtest = off\nfind_savings = all\n"); tp_clear(); MCHECK(tp_wait("FIND_SAVINGS asks", 3000) && !PLOG("PROFILE_BEGIN"), "TW24 started without the page: it asks"); usleep(400000); MCHECK(tp_press(0x4207) == 0 && tp_wait("PROFILE not started", 1500) && !PLOG("PROFILE_BEGIN") && tp_given("the question"), "TW25 BACK: not now");
}

static void testpage_all(void)
{
    tp_songs(0, 0);
    MCHECK(tp_begin("Full check, hands off", 0) && tp_wait("TESTS start all", 3000), "PA1 it begins from its card");
    MCHECK(tp_wait("TESTS_RESULT Stick speed: ", 8000) && tp_wait("TESTS_RESULT Screen speed: ", 8000) && tp_wait("TESTS_RESULT Sound path: ", 8000), "PA2 the small ones, one after the other");
    MCHECK(!PLOG("HEADROOM run"), "PA3 no song yet: the headroom test waits"); tp_songs(1, 1);
    MCHECK(tp_wait("TESTS_RESULT Headroom test: (OK|LOOK AT THIS)\\. [0-9]+ % of the processor and [0-9]+ MB of memory are free", 60000) && !PLOG("HEADROOM asks.*\\n.*HEADROOM asks"), "PA4 songs play: the headroom test runs, its result is taken");
    MCHECK(tp_wait("TESTS_RESULT Deck test: ", 60000), "PA5 the deck test, or plainly why not");
    MCHECK(tp_wait("TESTS_RESULT Performance profile: (OK|LOOK AT THIS)\\. ", 120000) && PLOG("PROFILE_END how=\"done\"") && !PLOG("PROFILE asks"), "PA6 the profile, without a question");
    MCHECK(tp_wait("TEST_END Run all: done", 4000) && tp_wait("TESTS_SAVED SAVED TO USB", 6000), "PA7 all done, saved"); usleep(500000);
    MCHECK(tp_press(0x4207) == 0, "PA8 BACK closes the result"); tp_rest(); MCHECK(tp_mine() && tp_own() && !tp_threads(), "PA9 and all is given back");
    for (int i = 0; i < 3; i++) {                /* BACK in one of its tests ends all of it */
        static const char *const IN[] = { "TESTS_RESULT Stick speed", "HEADROOM run", "PROFILE_STEP nr=1 " }; char t[90];
        tp_clear(); int ok = tp_begin("Full check, hands off", 0) && tp_wait(IN[i], 90000); usleep(300000); int k = tp_press(0x4207);
        snprintf(t, sizeof t, "PA%d BACK at %s: all of it ends", 10 + i, IN[i]);
        ok &= k == 0 && tp_wait("TEST_END Run all: stopped ", 5000); tp_rest(); int n = tp_count("TESTS_RESULT"); usleep(1500000);
        MCHECK(ok && tp_mine() && tp_own() && !tp_threads() && tp_count("TESTS_RESULT") == n && system("for k in headroom decktest profile tests; do s=$(grep \"SETTING $k = \" /dev/shm/extendrr/extendrr.log | tail -1); [ -z \"$s\" ] || echo \"$s\" | grep -q '= off' || exit 1; done") == 0, t);
    }
}

static int testpage_mode(const char *mode)
{
    struct sigaction sa = { .sa_sigaction = fc_crash, .sa_flags = SA_SIGINFO | SA_NODEFER };
    sigaction(SIGSEGV, &sa, NULL);
    pthread_t th; int refused = !strcmp(mode, "testpage_refused"), nosound = !strcmp(mode, "testpage_nosound");
    fails = 0;
    pf_setup(); cv_setup(); W32(0x4c4388) = 0x1f6474u; W32(0x4c438c) = 0x1f7b74u;      /* cv_setup gives that page anew */
    W32(0x39f8820) = 0x4c437c; cv_screen(0, 0); pf_ret = 64;
    system("echo 'rrfx = on' > " TP_STICK "/ExtendRR.txt; head -c 1500000 /dev/urandom > " TP_STICK "/autoexec.bin");
    if (!strcmp(mode, "testpage_savings")) {     /* the load test runs at the end of the mixer: as in harness_groove.c */
        dq_page(0x76298); dq_page(0x55158); W32(0x55158) = 0xeb00844eu; uint32_t *w = (uint32_t *)0x76298;
        w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); tp.master = 1;
        static const uint32_t TC[][2] = { XD_TEMPO_CODE }; for (unsigned i = 0; i < sizeof TC / sizeof *TC; i++) dq_page(TC[i][0]); dq_page(A_MASTERCH_UPDATE);      /* there, but not the known code: Deck 3 is refused, and the test has to say so */
    }
    if (refused) W32(0x4771d4) = 0x2ee001;       /* another one already has the player's key function */
    if (nosound) W32(0x34d274) = 0xe1a00000u;    /* the second write site is not the known call */
    cv_cfg("single", refused ? TP_BASE "tests = all\nprofile = run\n" : !strcmp(mode, "testpage_savings") ? TP_BASE "gfxtest = off\n" : TP_BASE);      /* with the graphics chip in it "all" asks first: harness_gfxtest.c */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    pthread_create(&th, NULL, tp_audio, NULL); pthread_create(&th, NULL, tp_screen, NULL); usleep(800000);
    if (refused) {
        usleep(1000000);
        MCHECK(PLOG("TESTS_REFUSED it could not hear the keys") && PLOG("PROFILE_REFUSED it could not hear the keys") && PLOG("MODULE tests REFUSED") && PLOG("MODULE profile REFUSED"), "TR1 the key function is not the known one: both refused");
        MCHECK(!PLOG("TESTS start|TESTS_RESULT|PROFILE_BEGIN|PROFILE asks") && W32(0x4771d4) == 0x2ee001 && W32(0x34d138) == pf_bl(0x34d138, 0xe8c8) && !tp_threads(), "TR2 nothing starts, nothing is touched");
    } else if (nosound) {
        MCHECK(tp_begin("Sound path", 0) && tp_wait("TESTS_RESULT Sound path: not tested\\. the sound cannot be measured on this player", 4000), "TN1 the sound cannot be counted: said so"); usleep(400000); tp_press(0x4207); usleep(600000);
        MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_END how=\"done\"", 120000) && !PLOG("PROFILE_SOUND") && PLOG("PROFILE_STEP nr=1 ") && W32(0x34d274) == 0xe1a00000u && W32(0x34d138) == pf_bl(0x34d138, 0xe8c8), "TN2 the profile measures all the rest");
        usleep(400000); tp_press(0x4207); tp_rest(); MCHECK(tp_mine() && !tp_threads(), "TN3 and all is given back");
    } else if (!strcmp(mode, "testpage_profile")) testpage_profile();
    else if (!strcmp(mode, "testpage_savings")) testpage_savings();
    else if (!strcmp(mode, "testpage_ends")) testpage_ends();
    else if (!strcmp(mode, "testpage_all")) testpage_all();
    else { testpage_small(); testpage_mode_row(); }
    tp.stop = 1;
    system("grep -E 'TESTS|PROFILE' /dev/shm/extendrr/extendrr.log | cut -c1-390 | sed 's/^/    | /' | tail -150");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
#undef PLOG
