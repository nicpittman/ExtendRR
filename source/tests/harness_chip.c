/* harness_chip.c -- ExtendRR bench: harness modes `vjchip`, `vjchip_refused` and `vjchip_hang` (src/platform/chip.c): the graphics chip copies VJ View
 * to the screen, through the real menu, settings and views. Included by harness.c after harness_visual.c and harness_gfxtest.c.
 *
 * The chip is the stand-in of gfxtest (tests/fake_g2d.c), and the plane's address is one that only the stand-in knows. It shows NOTHING about how fast a
 * chip is, nor what the real one does to the real plane. What is attacked in all ways: tests/host_chip_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define VC_AT 0x4a800000u
static int vc_calls(int ms) { const int n = gxf->calls; cv_play(ms); return gxf->calls - n; }
static int vc_until(const char *pat, int ms) { char c[300]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); for (; ms > 0; ms -= 200) { if (!system(c)) return 1; cv_play(200); } return 0; }
static int vc_moves(void) { static uint16_t a[CV_N], b[CV_N]; cv_snap(a); cv_play(500); cv_snap(b); return cv_up() && cv_differ(a, b, 0, 0, 800, 360, 1) > 5000; }
static int vc_plane(void)                    /* the stand-in reaches the picture memory by its address, as the chip does */
{
    void *l = dlopen("./libg2d.so.0.8", RTLD_NOW); void (*tell)(unsigned, unsigned, void *) = l ? (void (*)(unsigned, unsigned, void *))dlsym(l, "fake_g2d_plane") : NULL;
    const int fd = open(FAKEFB1, O_RDWR); void *m = mmap(NULL, 768000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd);
    if (!tell || m == MAP_FAILED) return 0;
    tell(VC_AT, 768000, m); ffb_fix.smem_start = VC_AT; return 1;
}
#define VC_VJ "view = vj view\nvj_picture = tunnel\nvj_tracks = off\n"
static int vjchip_mode(const char *mode)
{
    const int refused = !strcmp(mode, "vjchip_refused"), hang = !strcmp(mode, "vjchip_hang");
    fails = 0; cv_setup(); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    cv_cfg("off", refused ? VC_VJ : "view = cdj view\n");
    CV(refused || (gx_library() && vc_plane()), "VC0 bench: the stand-in for the library is loaded, and it knows the plane");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (refused) {
        CV(CV_LOG("CHIP on: ") && vc_until("CHIP_OFF The library of the graphics chip is not loaded: the processor draws, until power off", 3000), "VCR1 the player has no such library: said once");
        CV(vc_moves(), "VCR2 and VJ View goes on by the processor"); cv_menu(); cv_play(500); cv_back(); cv_play(700); CV(vc_moves(), "VCR3 also after the menu");
        CV(!system("test $(grep -c CHIP_OFF /dev/shm/extendrr/extendrr.log) = 1") && !CV_LOG("CHIP_PICTURES"), "VCR4 one line, no more questions"); goto done;
    }
    CV(cv_up() && !gxf->calls && !thread_named("xrr-chip"), "VC1 CDJ View does not ask the chip, and there is no thread for it");
    cv_cfg("off", VC_VJ);
    CV(vc_until("CHIP_READY after", 5000) && vc_until("CHIP_SCREEN proved: 32 of 32 rows", 8000), "VC2 VJ View: the test picture came out right, and the chip sees our screen");
    CV(vc_calls(1000) >= 10 && vc_moves(), "VC3 it copies, and the picture moves");
    if (hang) {
        gxf->after = 0; gxf->how = FG_LATE; CV(vc_until("CHIP_OFF late with a picture: the processor draws, until power off", 3000), "VCH1 an order is late: said"); const int n = gxf->calls;
        CV(vc_moves() && gxf->calls == n, "VCH2 the picture goes on by the processor, the chip is not asked again"); CV(vc_until("CHIP_DEAD no answer to g2d_finish for", 6000), "VCH3 and the log says what does not answer");
        cv_menu(); cv_play(700); static uint16_t a[CV_N], b[CV_N]; const int box = ffb_var.xres == 800 ? cv_up() : 1; gxf->let_go = 1; cv_play(700); CV(box && gxf->landed == 1 && CV_LOG("CHIP_LATE its answer came after"), "VCH4 the menu is open, and the lost order lands");
        cv_back(); cv_play(900); CV(vc_moves(), "VCH5 the menu goes, VJ View is as before"); cv_cfg("off", "view = cdj view\n"); cv_play(1500); cv_snap(a); cv_play(100); cv_snap(b);
        CV(cv_up() && !gxf->foreign && !gxf->outside && gxf->held == 0, "VCH6 CDJ View; the chip's memory went back after its answer, not before"); goto done;
    }
    cv_menu(); cv_play(700); CV(vc_calls(800) == 0, "VC4 the menu lies over it: the processor draws, the chip rests"); cv_back(); cv_play(900); CV(vc_calls(1000) >= 10 && vc_moves(), "VC5 the menu goes: the chip again");
    mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700); CV(vc_calls(800) == 0, "VC6 INFO's panel on the picture: the processor"); mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(900); CV(vc_calls(1000) >= 10, "VC6 and without it the chip");
    cv_cfg("off", VC_VJ "graphics_chip = off\n"); cv_play(1500); CV(CV_LOG("CHIP off: the processor does all of it") && vc_calls(800) == 0 && vc_moves(), "VC7 switched off while it shows"); cv_cfg("off", VC_VJ); cv_play(1500); CV(vc_calls(1000) >= 10, "VC7 and on");
    cv_screen(1, 0); cv_play(900); CV(cv_boot() && vc_calls(500) == 0, "VC8 the player's list: the plane is the player's again, and nobody asks the chip"); cv_screen(0, 0); cv_play(1500); CV(vc_calls(1000) >= 10 && vc_moves(), "VC8 back");
    cv_cfg("off", "view = cdj view\n"); cv_play(1800); CV(cv_up() && vc_calls(500) == 0 && gxf->held == 0 && gxf->allocs == gxf->frees, "VC9 CDJ View takes its place: the chip's memory is given back");
    cv_cfg("off", VC_VJ); cv_play(2500); CV(vc_calls(1000) >= 10, "VC10 VJ View once more"); cv_cfg("off", VC_VJ "mods = off\n"); cv_play(2500); CV(cv_boot() && vc_calls(500) == 0 && gxf->held == 0, "VC10 all mods off: the player's screen, all given back");
    cv_cfg("off", VC_VJ); cv_play(31000); CV(vc_until("CHIP_PICTURES s=[0-9]+ by_chip=[1-9][0-9]* by_processor=[0-9]+ chip_us=[0-9]+ longest_us=[0-9]+ thread_us=[0-9]+ view_us=[0-9]+", 4000), "VC11 on again, and a line with the numbers");
    CV(!gxf->foreign && !gxf->outside && !CV_LOG("CHIP_OFF|CHIP_LATE|CHIP_DEAD"), "VC12 one thread, inside its memory, never late here");
done:
    CV(!CV_LOG("CRASH|SIGSEGV|CDJVIEW_FELL"), "VC30 nothing crashed");
    system("grep -E 'CHIP|MODULE graphics' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -14 | sed 's/^/     /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
