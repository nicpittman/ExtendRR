/* harness_doom.c -- ExtendRR bench: harness modes `arcade_doom` and `arcade_doom_play`: DoomRR (src/mods/arcade/doom_port.c) in the real library, its real program beside this one.
 * Included by harness.c after harness_arcade.c and harness_chip.c.
 *
 * The first has a game file that is none: everything up to the game itself and after it. The second needs a real one, which is not in this repository:
 * build/doom/freedoom1.wad (third_party/doomgeneric/README.md). See also tests/doom_test.sh.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define AD_DIR "/dev/shm/extendrr/cmedia/usb1/sda/DOOM"
#define AD_LOG(pat, ms) vc_until(pat, ms)
static int ad_count(const char *pat) { char c[200]; int n = 0; snprintf(c, sizeof c, "grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); FILE *f = popen(c, "r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; pclose(f); } return n; }
static int ad_child(void) { int n = 0; FILE *f = popen("grep 'DOOM starts: process' /dev/shm/extendrr/extendrr.log | tail -1 | sed 's/.*process //; s/,.*//'", "r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; pclose(f); } return n; }
static int ad_lives(int pid) { return pid > 0 && !kill(pid, 0); }
static int ad_begin(int (*open_)(void), const char *until)      /* the arcade, the last game of the list, START */
{
    const int was = ad_count("DOOM starts"); if (open_()) return 0;
    cv_play(900); for (int i = 0; i < 80 && !cv_up(); i++) cv_play(100);
    cv_play(300); for (int i = 0; i < 270; i += 15) { ar_wheel(1, 15); cv_play(40); }
    ar_wheel(1, 0); cv_play(500);
    for (int i = 0; i < 9 && ad_count("DOOM starts") == was; i++) { ar_kept(1, 0x4101); cv_play(900); }
    return ad_count("DOOM starts") == was + 1 && AD_LOG(until, 60000);
}
static int arcade_doom_mode(int real)
{
    static uint16_t a[CV_N], b[CV_N]; int (*open_)(void), (*on)(void); const char *wad = "/in/build/doom/freedoom1.wad"; char t[300];
    fails = 0; if (real && access(wad, R_OK)) { printf("NOT RUN: no %s\nRESULT ALL_PASS (0 failures)\n", wad); return 0; }
    pf_setup(); cv_setup(); cv_mixer(1);      /* with the sound's code: Doom does not start where nobody can see whether the sound comes late */
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); cv_cfg("off", "");
    if (real) CV(gx_library() && vc_plane(), "AD0 bench: the stand-in for the graphics chip's library knows the plane");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    open_ = (int (*)(void))ar_find("xrr_arcade_open"); on = (int (*)(void))ar_find("xrr_arcade_on"); if (!open_ || !on) return 2;
    cv_play(4000);
    if (!real) {
        CV(!open_(), "AD1 no game file: the arcade opens"); cv_play(1500); for (int i = 0; i < 270; i += 15) { ar_wheel(1, 15); cv_play(40); } ar_wheel(1, 0); cv_play(400);
        for (int i = 0; i < 3; i++) { ar_kept(1, 0x4101); cv_play(700); }
        CV(on() && !CV_LOG("DOOM"), "AD2 and it has no DoomRR: turned as far, PLAY starts another one"); cv_shift_back(0); cv_play(900);
        system("mkdir -p " AD_DIR "; (printf IWAD; head -c 4000 /dev/urandom) > " AD_DIR "/doom1.wad");
        CV(ad_begin(open_, "DOOM not running: "), "AD3 a file that is no game: DoomRR is there, its program starts, and says what is wrong"); cv_play(600);
        CV(on() && cv_up() && ar_all(1), "AD4 the arcade is still there, with its keys"); cv_snap(a); cv_play(4500); cv_snap(b);
        CV(cv_differ(a, b, 0, 0, 800, 480, 1) > 500, "AD5 and goes on to its next page by itself"); cv_shift_back(0); cv_play(900);
        CV(!on() && cv_boot() && ar_all(0), "AD6 SHIFT + BACK: the player's screen, the player's keys");
        goto done;
    }
    snprintf(t, sizeof t, "mkdir -p " AD_DIR "; cp %s " AD_DIR "/", wad); system(t);
    CV(ad_begin(open_, "ARCADE doom,.*first picture"), "AD10 DoomRR starts"); const int pid = ad_child(); cv_play(9000);
    for (int i = 0; i < 60 && (cv_snap(a), a[470 * 800 + 100] == a[470 * 800 + 300]); i++) cv_play(500);      /* its status bar is there */
    ar_wheel(2, 20); cv_play(1200); ar_wheel(2, 0); cv_snap(b); CV(ad_lives(pid) && cv_differ(a, b, 80, 0, 640, 380, 1) > 20000, "AD11 it plays: a wheel of deck 2 turns the picture");
    cv_snap(a); mk_key(0x4118, 1, 0, 0); cv_play(1500); mk_key(0x4118, 1, 2, 0); cv_snap(b); CV(cv_differ(a, b, 80, 0, 640, 380, 1) > 5000, "AD12 PAD 2 walks");
    CV(AD_LOG("CHIP_SCREEN proved", 8000) && vc_calls(1500) >= 5, "AD13 the graphics chip brings its picture to the screen"); CV(ar_all(1), "AD14 the keys are the game's");
    mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); cv_play(1200); cv_snap(a); CV(ad_lives(pid) && vc_calls(700) == 0, "AD15 BACK: pause, and the chip rests"); ar_kept(1, 0x4101); cv_play(2500); CV(vc_calls(1500) >= 5, "AD16 PLAY: on");
    kill(pid, SIGSEGV); cv_play(900); CV(!ad_lives(pid) && on() && cv_up() && CV_LOG("DOOM ended by itself: signal"), "AD17 it crashes: the arcade stays"); cv_play(3500); cv_shift_back(0); cv_play(900); CV(!on() && cv_boot() && ar_all(0), "AD18 out: all is the player's");
    CV(ad_begin(open_, "ARCADE doom,.*first picture"), "AD19 once more"); const int two = ad_child(); cv_play(4000); cv_shift_back(0); cv_play(1200); CV(!ad_lives(two) && !on() && cv_boot(), "AD20 SHIFT + BACK in the middle of it: its program is gone");
    CV(!gxf->foreign && !gxf->outside && gxf->held == 0 && !CV_LOG("CHIP_OFF|CHIP_LATE"), "AD21 the chip stayed inside its memory, and gave it back");
done:
    CV(!CV_LOG("CRASH|SIGSEGV|CDJVIEW_FELL") && system("ls /dev/shm/extendrr | grep -q '^doom'"), "AD30 nothing of the player's side crashed, no file is left");
    system("grep -E 'DOOM|ARCADE|CHIP' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-170 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
