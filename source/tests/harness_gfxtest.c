/* harness_gfxtest.c -- ExtendRR bench: harness modes `gfxtest`, `gfxtest_all`, `gfxtest_slow`, `gfxtest_hang` and `gfxtest_refused` (src/mods/gfxtest),
 * through the real menu with the player's keys. Included by harness.c after harness_screenrest.c and harness_testpage.c, whose sound, songs and
 * page it uses.
 *
 * The graphics chip is a library of our own with the player's name (tests/fake_g2d.c), loaded as the player has its own. So this shows that the
 * test finds it, uses it by its rules and gets away from it. It shows NOTHING about how fast a chip is.
 *
 * gx_gui is the player's screen task: 20 times a second it draws into two windows and goes through the real call of the update. The stand-in
 * for that puts the picture into a file, where the test finds it as the picture memory.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "fake_g2d.h"
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); fflush(stdout); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define GX_FB "/dev/shm/gx_fb"
#define GX_BASE "screen_rest = off\nsplash = off\nmenu_rows = on\ntests_scale = 60\nbrowse_fb0 = " GX_FB "\ngfxtest_scale = 60\n"
static struct fake_g2d *gxf;
static volatile int gx_stop, gx_rounds, gx_sound;
static uint16_t gx_pic[800 * 480];
static int gx_fd = -1;
static uint32_t gx_win[4][64];                   /* three windows: background, waveform, clock */
static int32_t gx_edge[4] = { 0, 0, 800, 480 };
static void gx_box(volatile uint32_t *b, int x0, int y0, int x1, int y1) { b[0] = (uint32_t)x0; b[1] = (uint32_t)y0; b[2] = (uint32_t)x1; b[3] = (uint32_t)y1; }
#define GX_L ((volatile uint32_t *)(uintptr_t)GW_LAYER)
static void gx_update(uint32_t r0)               /* the player's DS_GR_UpdateScreen: the rows round all that changed go into the picture memory */
{
    (void)r0; usleep(3000);
    const int y0 = (int)GX_L[0x38 / 4], y1 = (int)GX_L[0x40 / 4];
    if (y1 > y0 && pwrite(gx_fd, gx_pic + y0 * 800, (size_t)(y1 - y0) * 1600, y0 * 1600) < 0) { }
    gx_box(GX_L + 0x34 / 4, 0, 0, 0, 0); for (int i = 0; i < 3; i++) gx_box(gx_win[i] + 0x40 / 4, 0, 0, 0, 0);
}
static void *gx_gui(void *a)
{
    (void)a;
    for (int n = 1; !gx_stop; n++) {             /* the waveform: its box is the window, 48 of its 100 rows are other ones; the clock: 4 x 4 dots */
        for (int i = 112 * 800; i < 160 * 800; i++) gx_pic[i] ^= 1;
        for (int y = 16; y < 20; y++) for (int x = 704; x < 708; x++) gx_pic[y * 800 + x] = (uint16_t)n;
        gx_box(gx_win[1] + 0x40 / 4, 0, 0, 800, 100); gx_box(gx_win[2] + 0x40 / 4, 0, 0, 80, 32); gx_box(GX_L + 0x34 / 4, 0, 8, 800, 200);
        ((void (*)(void))(uintptr_t)0x145b4c)(); gx_rounds++;
        usleep(40000);
    }
    return NULL;
}
static void gx_player(int refused)               /* after pf_setup() */
{
    static const uint32_t W[][2] = GW_WORDS; static const int XY[3][4] = { { 0, 0, 800, 480 }, { 0, 100, 800, 100 }, { 700, 8, 80, 32 } }; static int32_t size[3][4];
    static const uint32_t PAGES[] = { 0x157000, 0x15a000, 0x16e3000, 0x16e4000 };
    for (unsigned i = 0; i < sizeof PAGES / sizeof *PAGES; i++) { unsigned char is; if (mincore((void *)(uintptr_t)PAGES[i], 4096, &is)) map_page(PAGES[i]); }
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    if (refused) W32(0x15ab48) ^= 1;
    __builtin___clear_cache((char *)0x157000, (char *)0x158000); __builtin___clear_cache((char *)0x15a000, (char *)0x15b000);
    stub(0x15736c, gx_update);
    for (int i = 0; i < 3; i++) {
        uint32_t *w = gx_win[i]; size[i][2] = XY[i][2]; size[i][3] = XY[i][3];
        w[1] = 8 | (i == 2); w[0x10 / 4] = 255; w[0x50 / 4] = (uint32_t)(uintptr_t)size[i]; w[0x54 / 4] = (uint32_t)XY[i][0]; w[0x58 / 4] = (uint32_t)XY[i][1]; w[0x84 / 4] = i < 2 ? (uint32_t)(uintptr_t)gx_win[i + 1] : 0;
    }
    GX_L[0x44 / 4] = (uint32_t)(uintptr_t)gx_edge; GX_L[0x70 / 4] = (uint32_t)(uintptr_t)gx_win[0]; GX_L[0] = 0x40000000;
    gx_fd = open(GX_FB, O_RDWR | O_CREAT | O_TRUNC, 0600); if (pwrite(gx_fd, gx_pic, sizeof gx_pic, 0) < 0) { }
}
static int gx_library(void)
{
    void *l = dlopen("./libg2d.so.0.8", RTLD_NOW); if (!l) printf("     %s\n", dlerror());
    gxf = l ? dlsym(l, "fake_g2d") : NULL; return gxf != NULL;
}
static void gx_log(void) { system("grep -E 'GFXTEST|TEST_END|TESTS_RESULT|TESTSONGS' /dev/shm/extendrr/extendrr.log | cut -c1-300 | sed 's/^/    | /' | tail -40"); fflush(stdout); }
static void gx_new(int how, int after) { gx_log(); gxf->calls = gxf->opens = gxf->closes = gxf->allocs = gxf->frees = gxf->most = gxf->foreign = gxf->outside = 0; gxf->after = after; gxf->how = how; tp_clear(); }
static int gx_back(void) { int ok = gxf->opens == gxf->closes && gxf->allocs == gxf->frees && !gxf->held && !gxf->foreign && !gxf->outside; if (!ok) printf("     opened %d closed %d, memory %d given back %d, foreign %d, outside %d\n", gxf->opens, gxf->closes, gxf->allocs, gxf->frees, gxf->foreign, gxf->outside); return ok; }
static int gx_ask(void) { return tp_begin("Graphics chip", 0) && tp_wait("GFXTEST asks", 2000) && (usleep(400000), gxf->calls == 0) && tp_press(0x4206) == 0; }        /* its card, its question, PUSH */
static void gx_close(void) { usleep(600000); tp_press(0x4207); usleep(700000); }
static int gx_lines(const char *pat) { return tp_count(pat); }
static void gx_shot(const char *name)            /* the box as it is, as testleft has its own (PIC lines) */
{
    usleep(400000); lf_p.px = lf_two[0]; lf_p.w = (int)ffb_var.xres; lf_p.h = (int)ffb_var.yres; cv_snap(lf_two[0]); lf_pic(name);
}

static void gfxtest_works(void)
{
    MCHECK(PLOG("MODULE gfxtest ON") && PLOG("GFXTEST_READY") && !gxf->calls && !tp_threads() && W32(0x145b54) == pf_bl(0x145b54, 0x15736c), "GX1 ON: two lines on the page, nothing else: no hook, no thread, no call to the chip");
    tp_songs(1, 1);
    MCHECK(tp_begin("Screen work", 0) && tp_wait("GFXTEST_END part=screen how=2 ", 20000), "GX2 Screen work: it runs and ends by itself"); gx_shot("screen-result");
    MCHECK(PLOG("GFXTEST_SCREEN screen=\"PLAY\" seconds=[0-9]+ pictures=[0-9]+\\.[0-9] copies=3\\.0 dots=236[0-9]{3} see_through=2560 box=153600 known=1651[0-9]{2} blocks=7[67][0-9]{3} changed=384[0-9]{2} compared=[1-9]"), "GX3 what is copied today, what would be with each window's own box, what would be if only what changed were");
    MCHECK(PLOG("GFXTEST_SAVING screen=\"PLAY\" copy_us=[0-9]+ wall_us=[0-9]{4,} points=[0-9.]+ own_boxes=[0-9.]+ changed_blocks=[0-9.]+") && PLOG("TESTS_RESULT Screen work: OK\\. copies take") && PLOG("TEST_END Screen work: done"), "GX4 and what each would save, in the log and on the page");
    gx_close(); MCHECK(tp_mine() && !tp_threads() && tp_own(), "GX5 BACK closes it, the keys are the player's, the DJ's own screen is back");

    gx_new(FG_WORKS, 0); MCHECK(gx_ask(), "GX6 Graphics chip: it asks first, and until PUSH the chip is not asked"); usleep(1500000);
    MCHECK(!gxf->calls && !PLOG("GFXTEST_STEP"), "GX7 the decks play: it waits for both to stop"); gx_shot("chip-stop-decks");
    tp_songs(0, 0); MCHECK(tp_wait("GFXTEST_END part=chip how=2 good=8 of=8", 60000), "GX8 both stopped: all eight steps, every picture right");
    MCHECK(gx_lines("GFXTEST_STEP nr=[0-9] .*is=\"good\"") == 7 && PLOG("GFXTEST_BACK is=\"good\"") && PLOG("GFXTEST_WINDOWS windows=3 see_through=1 dots=236160 from=\"a picture while playing\""), "GX9 each has its line; the windows are those of Screen work, with their places and their order");
    MCHECK(PLOG("GFXTEST_CHIP ") && PLOG("GFXTEST_DEVICES galcore=") && PLOG("GFXTEST_DIRECTFB") && PLOG("GFXTEST_INTERRUPTS before") && PLOG("GFXTEST_INTERRUPTS after"), "GX10 what the player says of its chip was read");
    usleep(800000); gx_shot("chip-two-songs"); tp_songs(1, 1);
    MCHECK(tp_wait("GFXTEST_END part=songs how=2", 60000) && gx_lines("GFXTEST_LOAD nr=[0-3] ") == 4 && PLOG("GFXTEST_COVERS made=[1-9][0-9]* is=\"good\""), "GX11 then with two songs: without the chip, 20, 30, and covers beside them"); gx_shot("chip-result");
    MCHECK(gx_back() && gxf->most < 4 << 20 && gxf->most > 1 << 20, "GX12 all its memory is given back, never over 4 MB");
    MCHECK(tp_wait("TEST_END Graphics chip: done", 3000) && PLOG("TESTS_RESULT Graphics chip: OK\\. copy: chip"), "GX13 the page has the result"); gx_close(); MCHECK(tp_mine(), "GX14 then the keys are the player's");

    tp_songs(0, 0); gx_new(FG_NO_MEMORY, 1); MCHECK(gx_ask() && tp_wait("TESTS_RESULT Graphics chip: LOOK AT THIS\\. The graphics chip has no memory left", 20000) && gx_back() && !PLOG("part=songs"), "GX15 no memory: said so, given back, no songs after it"); gx_shot("chip-no-memory"); gx_close();
    gx_new(FG_WRONG, 0); MCHECK(gx_ask() && tp_wait("TESTS_RESULT Graphics chip: LOOK AT THIS\\. Copy, one by one: the picture was wrong", 60000) && gx_back() && !PLOG("part=songs"), "GX16 one dot is wrong: seen, no songs after it"); gx_shot("chip-wrong"); gx_close();
    gx_new(FG_WORKS, 0); tp_songs(1, 0); MCHECK(gx_ask() && (usleep(900000), tp_press(0x4207) == 0) && tp_wait("TEST_END Graphics chip: stopped with BACK", 4000) && gx_back(), "GX17 BACK while it waits: stopped, and BACK is not the player's"); usleep(4500000); MCHECK(tp_mine(), "GX18 then it is");
}
static void gfxtest_slow(void)
{
    tp_songs(0, 0); gx_new(FG_SLOW, 0);
    MCHECK(gx_ask() && tp_wait("GFXTEST_STEP nr=3 .*is=\"good\"", 40000) && PLOG("GFXTEST_STEP nr=1 .*chip_us=1[0-9]{5} .*free=(100|[5-9][0-9])") && !PLOG("GFXTEST_DEAD"), "GS1 a chip that takes 120 ms for one picture: measured, fewer at once, not taken for dead, the core is free meanwhile"); gx_shot("chip-runs");
    MCHECK(tp_press(0x4207) == 0 && tp_wait("TEST_END Graphics chip: stopped with BACK", 5000) && !PLOG("GFXTEST_DEAD"), "GS2 BACK in the middle of a step: stopped");
    usleep(1000000); MCHECK(gx_back(), "GS3 and all is given back"); usleep(4000000); MCHECK(tp_mine(), "GS4 then the keys are the player's");
}
static void gfxtest_hang(void)
{
    tp_songs(0, 0); gx_new(FG_HANGS, 22);
    MCHECK(gx_ask(), "GH1 it begins"); for (int i = 0; i < 400 && !gxf->hung; i++) usleep(50000);
    tp_songs(1, 1); const int s = pf_wr_n, r = gx_rounds, calls = gxf->calls; const long t = jf_ms();
    MCHECK(gxf->hung == 1 && tp_wait("GFXTEST_DEAD no answer for 2000 ms call=\"g2d_finish\" what=\"Copy, 10 at once\"", 4000), "GH2 the chip does not answer: seen, and the log has what was asked"); const long ms = jf_ms() - t;
    usleep(1500000); const long all = jf_ms() - t; const int ds = pf_wr_n - s, dr = gx_rounds - r; printf("     seen after %ld ms; in %ld ms %d blocks of sound and %d pictures of the player's\n", ms, all, ds, dr);
    MCHECK(ds > all / 12 && dr > all / 200, "GH3 the sound and the player's screen went on all the time"); gx_shot("chip-dead");
    MCHECK(tp_wait("TESTS_RESULT Graphics chip: LOOK AT THIS\\. The graphics chip does not answer", 3000), "GH4 the page says so"); gx_close();
    MCHECK(tp_mine(), "GH5 BACK closes the box, the keys are the player's: menu and keys work on");
    tp_clear(); MCHECK(tp_begin("Graphics chip", 0) && tp_wait("TESTS_RESULT Graphics chip: LOOK AT THIS\\. The graphics chip does not answer", 4000) && !PLOG("GFXTEST asks"), "GH6 once more: it says the same at once, without a question"); gx_close();
    MCHECK(gxf->calls == calls && !gxf->later && gxf->held > 0, "GH7 the chip was not asked again, and what it may still write to was not given back");
    tp_songs(1, 1); MCHECK(tp_begin("Screen work", 0) && tp_wait("GFXTEST_END part=screen how=2 ", 20000), "GH8 Screen work does not need it: it runs"); gx_close();
    gxf->let_go = 1; usleep(1500000); MCHECK(gxf->calls == calls && !PLOG("CRASH|SIGSEGV"), "GH9 the answer comes after all: nobody goes on with it");
}
/* "Find savings", ALL, as the test mode DEVELOPER has it: with the graphics chip in it. That part comes first, with both decks still, and asks */
static int ga_start(void) { return tp_begin("Find savings", 0) && tp_wait("FIND_SAVINGS asks", 3000) && (usleep(400000), !PLOG("PROFILE_BEGIN") && !gxf->calls); }
static void ga_log(void) { system("grep -E 'PROFILE_(BEGIN|GRAPHICS|LOAD|SAVING |STOPPED|END)|TEST_END|TESTS_(RESULT|SAVED)' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/     /' | tail -40"); fflush(stdout); }
static void gfxtest_all(void)
{
    tp_songs(0, 0); gx_new(FG_WORKS, 0);
    MCHECK(ga_start(), "GA1 ALL has the graphics chip in it: it asks first, and until PUSH nothing begins"); gx_shot("all-asks");
    MCHECK(tp_press(0x4206) == 0 && tp_wait("PROFILE_BEGIN form=1 kind=savings .* parts=switches,sound,load,facts,graphics", 4000), "GA2 PUSH: it begins, with all five parts");
    MCHECK(tp_wait("PROFILE_GRAPHICS part=.The graphics chip, off screen. is=.done.", 60000) && !PLOG("PROFILE_(QUARTER|LOAD)"), "GA3 the chip first, both decks still"); usleep(800000); gx_shot("all-two-songs"); tp_songs(1, 1);
    MCHECK(tp_wait("PROFILE_GRAPHICS part=.The stock screen. is=.done.", 60000) && tp_wait("PROFILE_GRAPHICS part=.The graphics chip, songs play. is=.done.", 90000), "GA4 two songs play: the player's screen, and the chip beside them");
    MCHECK(tp_wait("PROFILE_END how=.done.", 240000) && tp_count("PROFILE_SAVING key=") == 3 && PLOG("PROFILE_LOAD nr=.C0. ") && PLOG("PROFILE_LOAD nr=.C0end. "), "GA5 then all the rest, to its end");
    MCHECK(gx_back() && tp_wait("TESTS_SAVED SAVED TO USB", 12000), "GA6 the chip has everything back, the log is on the stick"); ga_log(); gx_close(); tp_rest(); MCHECK(tp_mine() && tp_own() && !tp_threads(), "GA7 BACK closes the result: the keys are the player's, the DJ's own screen is back, no thread is left");

    tp_songs(0, 0); gx_new(FG_WORKS, 0); MCHECK(ga_start() && tp_press(0x4206) == 0 && tp_wait("GFXTEST_STEP nr=1 ", 30000) && tp_press(0x4207) == 0 && tp_wait("PROFILE_END how=.stopped.", 8000), "GA8 again, BACK while the chip works: all of it ends");
    usleep(4500000); tp_rest(); MCHECK(gx_back() && tp_mine() && tp_own() && !tp_threads(), "GA9 and all is given back");

    gx_new(FG_WRONG, 0); MCHECK(ga_start() && tp_press(0x4206) == 0 && tp_wait("PROFILE_GRAPHICS part=.The graphics chip, off screen. is=.not clean.", 60000), "GA10 again, one dot is wrong: said so"); tp_songs(1, 1);
    MCHECK(tp_wait("PROFILE_SAVING key=screen_rest ", 90000) && !PLOG("PROFILE_GRAPHICS part=.The graphics chip, songs play"), "GA11 it is not used beside songs, and the rest goes on"); tp_press(0x4207); usleep(4500000); tp_rest(); MCHECK(gx_back() && tp_mine() && !tp_threads(), "GA12 and all is given back");
}
static int gfxtest_mode(const char *mode)
{
    struct sigaction sa = { .sa_sigaction = fc_crash, .sa_flags = SA_SIGINFO | SA_NODEFER };
    sigaction(SIGSEGV, &sa, NULL);
    pthread_t th; const int refused = !strcmp(mode, "gfxtest_refused");
    fails = 0;
    pf_setup(); cv_setup(); W32(0x4c4388) = 0x1f6474u; W32(0x4c438c) = 0x1f7b74u; W32(0x39f8820) = 0x4c437c; cv_screen(0, 0); hm_stock(1); pf_ret = 64; gx_player(refused);
    if (!strcmp(mode, "gfxtest_all")) {          /* the load test runs at the end of the mixer: as in testpage_savings */
        dq_page(0x76298); dq_page(0x55158); W32(0x55158) = 0xeb00844eu; uint32_t *w = (uint32_t *)0x76298;
        w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); tp.master = 1;
        static const uint32_t TC[][2] = { XD_TEMPO_CODE }; for (unsigned i = 0; i < sizeof TC / sizeof *TC; i++) dq_page(TC[i][0]); dq_page(A_MASTERCH_UPDATE);
    }
    system("echo 'rrfx = on' > " TP_STICK "/ExtendRR.txt; head -c 100000 /dev/urandom > " TP_STICK "/autoexec.bin");
    cv_cfg("single", !strcmp(mode, "gfxtest_all") ? TP_BASE "browse_fb0 = " GX_FB "\ngfxtest_scale = 60\n" : refused ? GX_BASE "gfxtest = off\n" : strcmp(mode, "gfxtest") ? GX_BASE "gfxtest = on\n" : GX_BASE);      /* the test mode developer has it on without a line */
    if (!refused) MCHECK(gx_library(), "GX0 bench: the stand-in for the library is loaded, as the player has its own");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000); MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    pthread_create(&th, NULL, tp_audio, NULL); pthread_create(&th, NULL, tp_screen, NULL); pthread_create(&th, NULL, gx_gui, NULL); usleep(800000);
    if (refused) {
        MCHECK(tp_page("Stick speed") && !mk_walk("Graphics chip") && !mk_walk("Screen work"), "GR1 off in the settings: the page has no such lines, in the test mode developer too"); mk_shut();
        cv_cfg("single", GX_BASE "gfxtest = on\n"); usleep(1500000);
        tp_songs(1, 1); tp_clear(); const uint32_t site = W32(0x145b54); tp_begin("Screen work", 0);      /* the box with the answer is there at once, which this takes for the menu */
        MCHECK(tp_wait("GFXTEST_REFUSED 0x15ab48 holds e5944085, expected e5944084", 5000) && tp_wait("TESTS_RESULT Screen work: not tested\\. This player.s screen cannot be read", 3000) && W32(0x145b54) == site, "GR2 the player's screen code is another: refused with the address, and it is not touched"); gx_close();
        tp_songs(0, 0); tp_clear();
        MCHECK(tp_begin("Graphics chip", 0) && tp_wait("GFXTEST asks", 2000) && tp_press(0x4206) == 0 && tp_wait("TESTS_RESULT Graphics chip: LOOK AT THIS\\. The library of the graphics chip is not loaded", 6000), "GR3 the library is not there: said so, and that is all"); gx_close();
        MCHECK(gx_library(), "GR4 bench: now it is, with another word in one function");
        {   Dl_info in; dladdr(gxf, &in); uint32_t *w = (uint32_t *)((char *)in.dli_fbase + 0x2688); mprotect((void *)((uintptr_t)w & ~4095u), 4096, PROT_READ | PROT_WRITE | PROT_EXEC); w[1] ^= 1; __builtin___clear_cache((char *)w, (char *)(w + 2)); }
        tp_clear(); MCHECK(gx_ask() && tp_wait("CHIP_REFUSED the library at 0x[0-9a-f]+: function 3 holds e92d4ff0 e2505001, expected e92d4ff0 e2505000", 6000) && tp_wait("LOOK AT THIS\\. The library of the graphics chip is another one", 3000) && !gxf->calls, "GR5 another library: refused with the words, not one call"); gx_close();
        MCHECK(tp_mine(), "GR6 the keys are the player's");
    } else if (!strcmp(mode, "gfxtest_slow")) gfxtest_slow();
    else if (!strcmp(mode, "gfxtest_hang")) gfxtest_hang();
    else if (!strcmp(mode, "gfxtest_all")) gfxtest_all();
    else gfxtest_works();
    MCHECK(!PLOG("CRASH|SIGSEGV"), "GX30 nothing crashed");
    gx_stop = tp.stop = 1;
    gx_log();
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
