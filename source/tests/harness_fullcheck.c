/* harness_fullcheck.c -- ExtendRR bench: harness modes `fullcheck`, `fullcheck_ends`, `fullcheck_refused`, `fullcheck_noplane`
 * (src/mods/fullcheck). Included by harness.c after harness_decktest.c, whose two decks and tempo engine it uses.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <signal.h>
#include <ucontext.h>
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define FC_MEDIA "/dev/shm/fc_media"
#define FC_STICK FC_MEDIA "/usb1/sda"
#define FC_BASE "rrfx = on\nsplash = off\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = " FC_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\ndecktest_scale = 60\nheadroom_step_ms = 1000\nfullcheck_scale = 150\n"
#define FC_CFG(v) SETCFG(FC_BASE "fullcheck = " v "\n")
#define FC_RES(name, what) "FULLCHECK_RESULT " name ": " what

/* what the player's own onKey got */
static struct { volatile int n, ups; volatile int32_t count; volatile unsigned id; } fc_got;
static void fc_player(const uint8_t *k) { fc_got.n++; fc_got.id = *(const uint16_t *)(k + 8); if (fc_got.id == 0x4305) memcpy((void *)(uintptr_t)&fc_got.count, k + 20, 4); if (k[11] == 2) fc_got.ups++; }
static int fc_tap(unsigned id, unsigned ch) { int n = fc_got.n; mk_key(id, ch, 0, 0); usleep(20000); mk_key(id, ch, 2, 0); usleep(20000); return fc_got.n - n; }      /* -> how much of it the player got */
static int fc_knob(unsigned id, unsigned ch) { int n = fc_got.n; for (int v = 500; v <= 540; v += 10) mk_key(id, ch, 5, v); return fc_got.n - n; }
static int32_t fc_wheel[3];                      /* the wheel's own running count */
static int fc_jog(unsigned ch, int step, float speed)
{
    typedef int (*okf)(void *, void *);
    int n = fc_got.n; uint8_t k[40] = { 0 };
    fc_wheel[ch] = (uint16_t)(fc_wheel[ch] + step);
    k[8] = 0x05; k[9] = 0x43; k[10] = (uint8_t)ch; k[11] = 4; memcpy(k + 12, &step, 4); memcpy(k + 16, &speed, 4); memcpy(k + 20, &fc_wheel[ch], 4);
    ((okf)(uintptr_t)W32(0x4771d4))((void *)0x1234, k);
    return fc_got.n - n;
}
static int fc_count(const char *pat) { char c[300]; snprintf(c, sizeof c, "grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); FILE *p = popen(c, "r"); int n = 0; if (p) { if (fscanf(p, "%d", &n) != 1) n = -1; pclose(p); } return n; }
static int fc_last(const char *key, const char *val) { char c[300]; snprintf(c, sizeof c, "grep 'SETTING %s = ' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q '= %s'", key, val); return system(c) == 0; }
static void fc_sticks(void)
{
    system("rm -rf " FC_MEDIA "; mkdir -p " FC_STICK " " FC_MEDIA "/usb2/sdb1; echo 'rrfx = on' > " FC_STICK "/ExtendRR.txt; head -c 1500000 /dev/urandom > " FC_STICK "/autoexec.bin; echo small > " FC_MEDIA "/usb2/sdb1/readme.txt; find " FC_MEDIA " -type f | sort | xargs md5sum > ./fc_before");
}
static int fc_start(void)                        /* from off to PUSH: 1 = it runs */
{
    FC_CFG("off"); usleep(600000); system("> /dev/shm/extendrr/extendrr.log");
    FC_CFG("run"); if (!dt_wait("FULLCHECK asks", 3000)) return 0;
    usleep(300000);
    return fc_tap(0x4206, 0) == 0 && dt_wait("FULLCHECK_START", 2000);
}
static int fc_line(void) { struct stat s; return stat("/dev/shm/extendrr/menu.raw", &s) == 0 && s.st_size == 660 * 24 * 2; }      /* the picture that was drawn last is the line after a stopped check */
static int fc_mine(void)                 /* PLAY is the player's, and BACK and PUSH but under CDJ View, which keeps both */
{
    int view = cv_up(), back = fc_tap(0x4207, 0), push = fc_tap(0x4206, 0), play = fc_tap(0x4101, 1), ok = (back == 2 || (view && !back)) && (push == 2 || (view && !push)) && play == 2;
    if (!ok) printf("     the player got %d of BACK, %d of PUSH, %d of PLAY, view %d, plane %u x %u\n", back, push, play, view, ffb_var.xres, ffb_var.yres);
    return ok;
}
static void fc_rest(void) { usleep(1500000); }   /* until the two tests have seen that they are off */

/* every key of the unit once: how many of those that must be kept came through, and of those that must not were kept */
static int fc_all(int *kept_wrong)
{
    static const uint16_t DECK[] = { 0x410d, 0x410e, 0x410f, 0x4323, 0x4322, 0x4124, 0x4212, 0x4211, 0x4120, 0x411f, 0x4125, 0x4104, 0x410a, 0x4111, 0x4107, 0x4108, 0x4103, 0x4102, 0x4101, 0x4112, 0x4113, 0x4115, 0x4114, 0x4117, 0x4118, 0x4119, 0x411a, 0x5020, 0x4310 };
    static const uint16_t MIDDLE[] = { 0x0208, 0x0209, 0x0205, 0x020a, 0x0201, 0x0202, 0x0203, 0x0204, 0x430b, 0xc30c, 0x420e, 0x420b, 0x50a3, 0x50a4, 0x50a5, 0x50a6, 0x4491, 0x4492, 0x448b, 0x0401, 0x0409 };
    static const uint16_t STRIP[] = { 0x4109, 0x5018, 0x5019, 0x501a, 0x501b, 0x509c, 0x501d }, KNOB[] = { 0x6016, 0x4405, 0x4408, 0x4402, 0x4403, 0x0814, 0x0815, 0x448e }, SWITCH[] = { 0x6017, 0x0813, 0x448f, 0x4490, 0x4407 };
    int through = 0;
    *kept_wrong = 0;
    for (unsigned d = 1; d < 3; d++) {
        for (unsigned i = 0; i < sizeof DECK / 2; i++) { int n = fc_tap(DECK[i], d); if (n) printf("    %04x/%u came through\n", DECK[i], d); through += n; }
        for (unsigned i = 0; i < sizeof STRIP / 2; i++) *kept_wrong += fc_knob(STRIP[i], d) != 5;
        through += fc_tap(0x4306, d);
        for (int i = 0; i < 12; i++) through += fc_jog(d, i < 6 ? 9 : -5, 1.5f);
        fc_jog(d, 0, 0);
    }
    for (unsigned i = 0; i < sizeof MIDDLE / 2; i++) { int n = fc_tap(MIDDLE[i], 0); if (n) printf("    %04x came through\n", MIDDLE[i]); through += n; }
    for (unsigned i = 0; i < sizeof KNOB / 2; i++) *kept_wrong += fc_knob(KNOB[i], 0) != 5;
    for (unsigned i = 0; i < sizeof SWITCH / 2; i++) { int n = fc_got.n; mk_key(SWITCH[i], 0, 0, 1); *kept_wrong += fc_got.n - n != 1; }
    return through;
}

static int fullcheck_ends(void)
{
    /* it is stopped in each part, by each of the ways, and afterwards all is as it was */
    MCHECK(fc_start() && dt_wait("HEADROOM run: All mods on", 6000), "FE1 it runs, the headroom test began");
    usleep(300000); { int n = fc_tap(0x4207, 0); int now_ = fc_tap(0x4101, 1); MCHECK(n == 0 && now_ == 2 && dt_wait("FULLCHECK_END stopped with BACK: [0-9] good, [0-9] to look at, [0-9] not tested", 1500), "FE2 BACK in the headroom test: kept, the next key is the player's at once"); }
    MCHECK(dt_wait("FULLCHECK_SAVED SAVED TO USB$", 5000) && (usleep(400000), fc_line()) && system("grep -q 'FULLCHECK_END stopped with BACK' " FC_STICK "/ExtendRR_LOG/saved_log-1.txt") == 0, "FE2b the log went on the stick by itself, with its end in it, and a line says so");
    MCHECK(dt_wait("MENU_PANEL full check line hidden", 4500), "FE2c that line goes by itself");
    fc_rest(); MCHECK(PLOG("HEADROOM stopped") && !PLOG("HEADROOM_RESULT") && fc_last("fullcheck", "off") && fc_mine(), "FE3 and the headroom test has stopped too");
    MCHECK(system("test ! -e " FC_STICK "/ExtendRR_LOG/full_check-1.txt") == 0, "FE4 no result file for a check that was stopped");

    dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000);
    MCHECK(fc_start() && dt_wait("DECKTEST QUICK: starts", 60000), "FE5 again, up to the deck test"); usleep(400000);
    fc_tap(0x4207, 0); dt_wait("FULLCHECK_END stopped with BACK", 1500); fc_rest();
    for (int i = 0; i < 40 && dt_ours(); i++) usleep(50000);
    MCHECK(PLOG("DECKTEST_RESULT 4 DECKS: NOT KNOWN\\.") && W32(0x3c0600) == 0x55050 && !dt_ours() && fc_last("decktest", "off") && fc_mine(), "FE6 BACK in the deck test: its hook is out, its threads are gone, no box of its own stays");

    /* the keys' part: skip the rest with PUSH */
    MCHECK(fc_start() && dt_wait("HEADROOM run", 6000), "FE7 again"); usleep(400000); fc_tap(0x4206, 0);
    MCHECK(dt_wait(FC_RES("Sound", "NOT TESTED\\. skipped"), 1500) && dt_wait("DECKTEST QUICK: starts", 5000), "FE8 PUSH leaves out the headroom test"); usleep(400000); fc_tap(0x4206, 0);
    MCHECK(dt_wait(FC_RES("3 decks", "NOT TESTED\\. skipped"), 1500) && PLOG(FC_RES("4 decks", "NOT TESTED\\. skipped")), "FE9 and the deck test"); fc_rest();
    { int a = fc_tap(0x4101, 1); mk_key(0x4102, 1, 0, 0); int n = fc_got.n; fc_tap(0x4207, 0); mk_key(0x4102, 1, 2, 0); int b = fc_got.n - n, c = fc_tap(0x4102, 1);
      MCHECK(a == 0 && b == 0 && c == 2 && dt_wait("FULLCHECK_END stopped with BACK", 1500), "FE10 the keys: PLAY is kept; CUE held while BACK ends it: its release is kept too, the next CUE is the player's"); }
    fc_rest(); MCHECK(fc_mine() && PLOG("FULLCHECK_RESULT Keys: .*[0-9]+ of [0-9]+ answered") && fc_line(), "FE11 what was answered so far is in the log; no result page, the line about the file");

    MCHECK(fc_start(), "FE12 again"); usleep(500000); { int n = fc_tap(0x8002, 0); MCHECK(n == 2 && dt_wait("FULLCHECK_END stopped: USB STOP", 1500), "FE13 USB STOP is the player's, and ends it"); }
    { usleep(3500000); MCHECK(!PLOG("SAVELOG") && dt_wait("FULLCHECK_SAVED SAVED TO USB", 8000) && PLOG("TEST_END Full check: stopped: USB STOP, "), "FE13b nothing is written while that stick may be pulled; it is still in: saved a little later"); } fc_rest();
    system("mv " FC_STICK "/ExtendRR.txt " FC_STICK "/away.txt"); MCHECK(fc_start(), "FE13c again"); usleep(500000); fc_tap(0x4207, 0);
    MCHECK(dt_wait("FULLCHECK_SAVED NOT SAVED: no stick with ExtendRR.txt", 3000), "FE13d no stick: said so"); fc_rest(); system("mv " FC_STICK "/away.txt " FC_STICK "/ExtendRR.txt");
    MCHECK(fc_start(), "FE14 again"); usleep(500000); SETCFG(FC_BASE "mods = off\nfullcheck = run\n");
    MCHECK(dt_wait("FULLCHECK_END stopped: All mods are off", 2000), "FE15 All mods off ends it"); fc_rest(); MCHECK(fc_mine(), "FE16 and the keys are the player's");
    MCHECK(fc_start(), "FE17 again"); usleep(900000); dt_decks(0, 0, 800000, 2000); dt_decks(1, 0, 800000, 2000);
    usleep(5000000); MCHECK(!PLOG("FULLCHECK_END"), "FE18 both songs stop: that does not end it");
    MCHECK(dt_wait(FC_RES("4 decks", "NOT TESTED\\. it needs two songs that play"), 90000) && !PLOG("FULLCHECK_END"), "FE18b nobody starts them again: what needs them is left out, and it goes on with the keys"); usleep(700000);
    { int n = fc_tap(0x4207, 0); usleep(700000); MCHECK(n == 0 && dt_wait("FULLCHECK_END stopped with BACK", 1500), "FE19 BACK ends it"); fc_rest(); MCHECK(fc_mine(), "FE19b and the keys are the player's"); }
    dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000);
    FC_CFG("off"); usleep(600000); system("> /dev/shm/extendrr/extendrr.log"); FC_CFG("run"); dt_wait("FULLCHECK asks", 3000); usleep(300000);
    { int n = fc_tap(0x4207, 0); MCHECK(n == 0 && dt_wait("FULLCHECK not started", 1500) && !PLOG("FULLCHECK_START"), "FE20 BACK at the question: nothing begins"); } fc_rest(); MCHECK(fc_mine(), "FE21 and nothing stays");
    return 0;
}

/* a crash says where: the log's end, and the place in the library */
static void fc_crash(int sig, siginfo_t *si, void *u)
{
    const struct sigcontext *m = (const struct sigcontext *)&((ucontext_t *)u)->uc_mcontext;
    static char c[200]; Dl_info i = { 0 }, l = { 0 };
    dladdr((void *)(uintptr_t)m->arm_pc, &i); dladdr((void *)(uintptr_t)m->arm_lr, &l);
    printf("FAIL FCX signal %d at address %p, pc %08lx = %s+0x%lx, lr %s+0x%lx\n", sig, si->si_addr, m->arm_pc, i.dli_fname ? i.dli_fname : "?", m->arm_pc - (unsigned long)(uintptr_t)i.dli_fbase, l.dli_fname ? l.dli_fname : "?", m->arm_lr - (unsigned long)(uintptr_t)l.dli_fbase);
    fflush(stdout); snprintf(c, sizeof c, "tail -12 /dev/shm/extendrr/extendrr.log | cut -c1-300 | sed 's/^/    | /'"); if (system(c)) {} _exit(3);
}
static int fullcheck_mode(const char *mode)
{
    struct sigaction sa = { .sa_sigaction = fc_crash, .sa_flags = SA_SIGINFO | SA_NODEFER };
    sigaction(SIGSEGV, &sa, NULL);
    pthread_t th;
    int refused = !strcmp(mode, "fullcheck_refused"), noplane = !strcmp(mode, "fullcheck_noplane"), ends = !strcmp(mode, "fullcheck_ends"), wrong = 0;
    fails = 0;
    pf_setup(); dt_player(); fc_sticks(); g_onkey_extra = fc_player;
    if (refused) W32(0x4771d4) = 0x2ee001;       /* another one already has the player's key function */
    if (noplane) SETCFG("rrfx = on\nsplash = off\nmenu_fb = /dev/shm/no_such_plane\n"); else FC_CFG("off");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    if (refused) {
        MCHECK(PLOG("FULLCHECK_REFUSED it could not hear the keys") && PLOG("MODULE fullcheck REFUSED") && W32(0x4771d4) == 0x2ee001, "FCR1 the key function is not the known one: refused, left as it is");
        FC_CFG("run"); usleep(900000);
        MCHECK(!PLOG("FULLCHECK asks") && !PLOG("FULLCHECK_START"), "FCR2 and it cannot be started");
        goto done;
    }
    dt.on = 1; pthread_create(&th, NULL, dt_audio, NULL); pthread_create(&th, NULL, hr_audio, NULL);
    if (noplane) {
        SETCFG("rrfx = on\nsplash = off\nmenu_fb = /dev/shm/no_such_plane\nfullcheck = run\n");
        MCHECK(dt_wait("FULLCHECK not started: it needs the menu.s place on the screen", 4000) && !PLOG("FULLCHECK_START"), "FCP1 no place for a box: not started, and said so"); fc_rest();
        MCHECK(fc_mine() && fc_last("fullcheck", "off"), "FCP2 the keys are the player's");
        goto done;
    }
    MCHECK(PLOG("MODULE fullcheck READY") && !PLOG("FULLCHECK") && fc_mine(), "FC1 off: ready, no line, every key is the player's");
    if (ends) { fullcheck_ends(); goto done; }

    dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000); usleep(300000);          /* two songs play */
    FC_CFG("run");
    MCHECK(dt_wait("FULLCHECK asks", 3000) && !PLOG("FULLCHECK_START"), "FC2 it asks first"); usleep(600000);
    MCHECK(fc_tap(0x4101, 1) == 2 && !PLOG("FULLCHECK_START"), "FC3 PLAY is the player's while it asks");
    MCHECK(fc_tap(0x4206, 0) == 0 && dt_wait("FULLCHECK_START", 1500), "FC4 PUSH starts it, kept from the player");
    MCHECK(PLOG(FC_RES("Mods", "(GOOD\\. all [0-9]+ started|LOOK AT THIS\\. [0-9]+ did not start: )")) && PLOG(FC_RES("Memory", "(GOOD|LOOK AT THIS)\\. [0-9]+ MB free")), "FC5 the mods and the memory");
    MCHECK(dt_wait("FULLCHECK_STICK usb1 [0-9]+\\.[0-9] MB/s, slowest 64 KB [0-9]+ ms, 14[0-9][0-9] KB read", 5000) && PLOG(FC_RES("Stick", "(GOOD|LOOK AT THIS)\\. USB 1 ")) && !PLOG("FULLCHECK_STICK usb2"), "FC6 the stick with a file that is big enough, read once");
    MCHECK(dt_wait("HEADROOM run: All mods on", 3000) && dt_wait("HEADROOM_RESULT", 30000) && dt_wait(FC_RES("Sound", "(GOOD|LOOK AT THIS)\\. "), 1500), "FC7 the headroom test runs without a second question, and its result is taken");
    dt_decks(0, 0, 800000, 2000); dt_decks(1, 0, 800000, 2000);
    MCHECK(dt_wait("DECKTEST asks", 2000) && (usleep(2000000), !PLOG("DECKTEST QUICK: starts")), "FC8 both stop: the deck test waits for two songs");
    dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000);
    MCHECK(dt_wait("DECKTEST QUICK: starts", 3000) && dt_wait("DECKTEST_RESULT 4 DECKS: ", 60000) && dt_wait(FC_RES("4 decks", ""), 1500) && PLOG(FC_RES("3 decks", "(GOOD\\. (yes, |[1-5] of [1-5] parts passed)|LOOK AT THIS\\. |NOT TESTED\\. )")), "FC9 they play: it begins by itself, both answers are taken");
    for (int i = 0; i < 40 && dt_ours(); i++) usleep(50000);
    system("grep -E 'DECKTEST (QUICK|asks|not)|DECKTEST_(PART|RESULT)|FULLCHECK_RESULT [34] decks' /dev/shm/extendrr/extendrr.log | cut -c1-170 | sed 's/^/     | /'");
    MCHECK(W32(0x3c0600) == 0x55050 && !dt_ours(), "FC10 its hook is out, its threads are gone"); usleep(700000);
    { int32_t before; fc_got.count = 0; fc_wheel[1] = 0;
      int t = fc_all(&wrong);
      MCHECK(t == 0, "FC11 every button, pad and wheel is kept from the player"); MCHECK(wrong == 0, "FC12 every knob, fader and switch goes through");
      MCHECK(fc_tap(0x0999, 0) == 0 && fc_knob(0x0998, 0) == 5, "FC13 a number nobody knows: the button is kept, the knob goes through");
      mk_key(0x4206, 0, 4, 1); usleep(400000); before = fc_got.n; mk_key(0x4206, 0, 0, 0); usleep(400000); mk_key(0x4206, 0, 2, 0); usleep(400000);      /* as long as a hand does: the next key is asked for meanwhile, and must not be left out */
      MCHECK(fc_got.n == before && fc_tap(0x4207, 0) == 0 && dt_wait("FULLCHECK_END done", 2000), "FC14 turn, push, and BACK as the last one: done, and that BACK is no stop"); }
    MCHECK(PLOG(FC_RES("Keys", "GOOD\\. all 113 answered")), "FC15 all of them have answered");
    MCHECK(PLOG("FULLCHECK_SEEN DECK 1, .*PLAY 4101/1/0") && PLOG("FULLCHECK_SEEN MIXER, .*CROSSFADER 6016/0/5") && PLOG("FULLCHECK_NEW a key nobody knows: id=0x0999 ch=0 op=0"), "FC16 the numbers nobody had seen yet are written down");
    MCHECK(dt_wait("SAVELOG wrote .*/ExtendRR_LOG/full_check-1.txt", 3000) && system("grep -q 'Full check, done' " FC_STICK "/ExtendRR_LOG/full_check-1.txt && grep -q '^Keys .*GOOD .*all 113 answered' " FC_STICK "/ExtendRR_LOG/full_check-1.txt && ! grep -q -E 'one.wav|two.wav' " FC_STICK "/ExtendRR_LOG/full_check-1.txt") == 0, "FC17 the page as a text on the stick, no song in it");
    MCHECK(system("md5sum -c ./fc_before > /dev/null") == 0, "FC18 nothing else on the sticks has changed");
    MCHECK(dt_wait("FULLCHECK_SAVED SAVED TO USB: the log and full_check-1.txt", 5000) && system("grep -q 'FULLCHECK_RESULT Keys' " FC_STICK "/ExtendRR_LOG/saved_log-1.txt && grep -q 'SAVELOG wrote .*full_check-1.txt' " FC_STICK "/ExtendRR_LOG/saved_log-1.txt") == 0, "FC18b and the log beside it, after it");
    usleep(600000); { int n = fc_tap(0x4207, 0); usleep(800000); MCHECK(n == 0 && fc_mine(), "FC19 BACK closes the page, then all keys are the player's"); }
    { int n = 0; int32_t was; fc_jog(1, 0, 0); was = fc_got.count; n = fc_jog(1, 7, 1.f); MCHECK(n == 1 && (uint16_t)(fc_got.count - was) == 7 && (uint16_t)fc_got.count != (uint16_t)fc_wheel[1], "FC20 the wheel is the player's again, and its count goes on without a jump"); }
    MCHECK(fc_last("fullcheck", "off") && fc_last("headroom", "off") && fc_last("decktest", "off") && fc_count("FULLCHECK_START") == 1, "FC21 everything is off again, and it does not start by itself");

    /* a second one: nobody presses anything */
    MCHECK(fc_start() && dt_wait("DECKTEST QUICK: starts", 25000), "FC22 again"); usleep(300000); fc_tap(0x4206, 0); fc_rest(); usleep(300000);
    fc_tap(0x4101, 1); mk_key(0x4206, 0, 0, 0); usleep(1300000); mk_key(0x4206, 0, 2, 0);
    MCHECK(dt_wait("FULLCHECK_END nobody pressed a key any more", 14000) && PLOG(FC_RES("Keys", "LOOK AT THIS\\. 2 of 113 answered")) && PLOG("FULLCHECK_KEYS_OPEN 29 skipped, 82 not reached: DECK 1: LOOP IN"), "FC23 PUSH held leaves out a page; then nobody presses anything: it ends by itself and names what is open");
    MCHECK(dt_wait("full_check-2.txt", 3000) && system("grep -q 'Not answered' " FC_STICK "/ExtendRR_LOG/full_check-2.txt") == 0, "FC24 a new file"); usleep(400000);
    { int n = fc_tap(0x4310, 1); usleep(800000); MCHECK(n == 2 && fc_mine(), "FC25 LOAD goes to the player, and closes the page"); }
done:
    dt.on = 0;
    system("grep -E 'FULLCHECK|SAVELOG|MODULE fullcheck' /dev/shm/extendrr/extendrr.log | cut -c1-420 | sed 's/^/    | /'; cat " FC_STICK "/ExtendRR_LOG/full_check-1.txt 2>/dev/null | sed 's/^/    > /'; rm -rf " FC_MEDIA " " DT_STICK);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
#undef PLOG
