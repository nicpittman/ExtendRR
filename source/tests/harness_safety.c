/* harness_safety.c -- ExtendRR bench: harness modes `safety_falls` and `safety_ends` (src/core/xrr_guard.c, xrr_last.c). Included by
 * harness_last.c. The library here is extendrr_faults.so: the same code, but xrr_guard.c built with -DXRR_FAULTS, which puts a fault
 * of a chosen kind into a chosen screen, on that screen's own thread, as ARM code.
 *
 * safety_falls: each kind of fault in each guarded screen. The screen goes, its keys and the player's screen are back, it does not
 * come again, and the sound (the player's master through a hook of ours, every 1.45 ms) goes on.
 * safety_ends: what is NOT caught. Each in a process of its own: it ends with the signal it would have ended with, and says where.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SF_LIB "./extendrr_faults.so"
enum { SF_ZERO = 1, SF_READ, SF_WRITE, SF_STACK, SF_HANG, SF_JUMP, SF_COPY, SF_LOCK, SF_ABORT };
static const char *const SF_KIND[] = { "", "a division by zero", "a wild read", "a wild write", "a full stack", "an endless loop", "a jump to nowhere", "memcpy from nowhere", "with a lock held", "abort()" };
static int (*sf_set)(const char *, int), (*sf_again)(void), (*sf_open)(void), (*sf_on)(void), (*sf_menu)(void), (*sf_lent)(void);

/* the sound: the longest time from one block to the next, and how many there were */
static volatile long sn_max, sn_n; static volatile int sn_fall;
static long sn_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }
static void *sn_audio(void *a)
{
    long was = sn_us(); (void)a;
    for (;;) {
        lz_block(); if (sn_fall == 1) { volatile int z = 0; sn_fall = 0; z = 1 % z; } if (sn_fall == 2) { sn_fall = 0; ((int (*)(const char *, int))ar_find("xrr_cfg_on"))((const char *)4, 0); }
        long now = sn_us(); if (now - was > sn_max) sn_max = now - was; was = now; sn_n++;
        usleep(1451);
    }
    return NULL;
}
/* a thread like it that never enters our library: how long the machine under the emulator kept everybody waiting */
static volatile long ct_max;
static void *ct_other(void *a) { long was = sn_us(); (void)a; for (;;) { long now = sn_us(); if (now - was > ct_max) ct_max = now - was; was = now; usleep(1451); } return NULL; }
static void sf_start(const char *more)
{
    pthread_t th, th2; char t[200]; snprintf(t, sizeof t, "instant_sample = on\nsplash = off\n%s", more);
    ar_lib = SF_LIB; lz_file(22050, 1, 16); cv_cfg("off", t);
    if (!dlopen(SF_LIB, RTLD_NOW)) { printf("FAIL dlopen %s\n", dlerror()); _exit(2); }
    sf_set = (int (*)(const char *, int))ar_find("xrr_fault_set"); sf_again = (int (*)(void))ar_find("xrr_fault_again"); sf_open = (int (*)(void))ar_find("xrr_arcade_open");
    sf_on = (int (*)(void))ar_find("xrr_arcade_on"); sf_menu = (int (*)(void))ar_find("xrr_page_open"); sf_lent = (int (*)(void))ar_find("xrr_cdjview_lent");
    if (!sf_set || !sf_again || !sf_open || !sf_on || !sf_menu || !sf_lent) { printf("FAIL a function is missing\n"); _exit(2); }
    pthread_create(&th, NULL, sn_audio, NULL); pthread_create(&th2, NULL, ct_other, NULL); cv_play(3000);
}
static int sf_count(const char *what, const char *file) { char c[300]; FILE *f; int n = 0; snprintf(c, sizeof c, "grep -cE '%s' %s 2>/dev/null", what, file); if ((f = popen(c, "r"))) { if (fscanf(f, "%d", &n) != 1) n = 0; pclose(f); } return n; }
/* The same without another process: a fork stops all threads of the emulated player for as long as it takes to copy it, and the sound is
 * being measured. Lines that begin with head ("" = any) and have a or b in them */
static int sf_lines(const char *file, const char *head, const char *a, const char *b)
{
    static char t[1 << 20]; int f = open(file, O_RDONLY), n = 0; ssize_t k, all = 0;
    if (f < 0) return 0;
    while (all < (ssize_t)sizeof t - 1 && (k = read(f, t + all, sizeof t - 1 - (size_t)all)) > 0) all += k;
    close(f); t[all] = 0;
    for (char *l = t, *e; *l; l = e) { e = strchr(l, '\n'); if (e) *e++ = 0; else e = l + strlen(l); n += !strncmp(l, head, strlen(head)) && (strstr(l, a) || strstr(l, b)); }
    return n;
}
#define SF_LOG "/dev/shm/extendrr/extendrr.log"

enum { P_CDJ, P_ARCADE, P_VJ, P_DEMO, P_MENU, P_LIST, PLACES_ };
static const struct { const char *name, *says, *more; } SF_AT[PLACES_] = {
    { "CDJ View", "CDJ View", "view = cdj view\n" }, { "arcade", "PONGRR", "" }, { "visualiser", "VJ VIEW", "view = vj view\n" }, { "demo", "THE DEMO", "demo = start\n" }, { "menu", "THE MODS MENU", "" }, { "list", "THE MODS LIST", "browser = mods\n" } };
static void sf_cfg(int p, int on) { char t[200]; snprintf(t, sizeof t, "instant_sample = on\nsplash = off\n%s", on || p == P_LIST ? SF_AT[p].more : ""); cv_cfg("off", t); }
static void sf_tap(unsigned id) { mk_key(id, 0, 0, 0); mk_key(id, 0, 2, 0); }
static int sf_bring(int p, int patient)                       /* that screen, by hand. 1 = it is there */
{
    sf_cfg(p, 1);
    if (p == P_ARCADE) sf_open(); else if (p == P_MENU) cv_menu(); else if (p == P_LIST) { cv_play(700); cv_screen(1, 0); sf_tap(0x0208); }
    cv_play(1300); int up = 0;
    for (int i = 0; i < 40 && !up; i++) { up = p == P_MENU || p == P_LIST ? sf_menu() : cv_up() && (p != P_ARCADE || sf_on()) && (p != P_DEMO || sf_lent()); if (!up && !patient) break; if (!up) cv_play(100); }      /* patient: the machine may be busy */
    return up;
}
static int sf_keys(int p)                        /* the player has the keys that screen would take */
{
    return p == P_MENU || p == P_LIST ? ar_kept(0, 0x4206) == 0 && ar_kept(0, 0x4207) == 0 : ar_all(0);
}
static int sf_one(int p, int kind)
{
    char t[260]; int ok = sf_bring(p, 1), up = ok, c0 = sf_lines(LN_CRASH, "====", "CRASH", "HANGS"), l0 = sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: "); long rate, gap0;
    sn_max = sn_n = 0; cv_play(800); gap0 = sn_max; rate = sn_n;
    sn_max = sn_n = ct_max = 0; sf_set(SF_AT[p].name, kind);
    for (int i = 0; i < 1500 && sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: ") == l0; i++) { cv_play(40); /* a busy machine gives the idle thread little time, and a hang is counted in its own */ if (p == P_MENU || p == P_LIST) mk_key(0x4206, 0, 4, 1); }
    cv_play(700); long gap = sn_max, n = sn_n, other = ct_max; (void)rate;
    int caught = sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: ") == l0 + 1, note = sf_lines(LN_CRASH, "====", "CRASH", "HANGS") == c0 + 1;
    int box = ffb_var.xres == 440 && ffb_var.yres == 104 && ffb_blank == FB_BLANK_UNBLANK, gone = !sf_menu() && !sf_on() && !sf_lent();
    int first = ar_kept(0, 0x4207) == 2; cv_play(500);
    int stock = cv_boot(), keys = sf_keys(p); if (p == P_LIST) cv_screen(0, 0);
    int no = !sf_bring(p, 0) && !(p == P_LIST || p == P_MENU ? sf_menu() : cv_up());                              /* asked for again: it stays off */
    if (p == P_LIST) { cv_screen(0, 0); }
    ok = up && caught && note && box && gone && first && stock && keys && no && gap < other + 20000;
    snprintf(t, sizeof t, "SF %s, %s: off, said, keys back, stays off; longest gap in the sound %ld.%ld ms (a thread that has nothing to do with it: %ld.%ld; before: %ld.%ld)", SF_AT[p].name, SF_KIND[kind], gap / 1000, gap / 100 % 10, other / 1000, other / 100 % 10, gap0 / 1000, gap0 / 100 % 10);
    CV(ok, t);
    if (!ok) printf("INFO up %d caught %d note %d box %d gone %d BACK closes it %d stock %d keys %d stays off %d, %ld blocks\n", up, caught, note, box, gone, first, stock, keys, no, n);
    sf_cfg(p, 0); if (p == P_ARCADE || p == P_VJ || p == P_DEMO || p == P_CDJ) { cv_shift_back(0); } else if (sf_menu()) { cv_back(); cv_back(); }
    cv_play(900); sf_again(); cv_play(700);
    return ok;
}
static void sf_ready(void)
{
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); lz_player();
    system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt; rm -rf " LZ_STICK "/ExtendRR_LOG");
}
static int safety_falls(void)
{
    int bad = 0; const char *only = getenv("SF_PLACE");
    fails = 0; sf_ready();
    for (int p = 0; p < PLACES_; p++) {
        if (only && atoi(only) != p) continue;
        for (int one = p == P_LIST, k0 = SF_ZERO; k0 <= (one ? SF_COPY : SF_ZERO); k0++) {      /* the list stays off for good: each kind in a process of its own */
            fflush(stdout); pid_t c = fork(); int st = 0;
            if (!c) { alarm(400); sf_start(""); for (int k = k0; k <= (one ? k0 : SF_COPY); k++) sf_one(p, k); fflush(stdout); _exit(fails ? 1 : 0); }
            waitpid(c, &st, 0); if (st) bad++;
            if (WIFSIGNALED(st)) printf("FAIL SF %s: the process ended with signal %d\n", SF_AT[p].name, WTERMSIG(st));
        }
    }
    fails = bad;
    system("grep -hE '^====.*CAUGHT' " LN_CRASH " | cut -c1-330 | sed 's/^/    | /' | head -60");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

/* ---- not caught ---- */
static volatile int sf_wild;
static long sf_getpos(void *pe, int ch) { if (sf_wild) { sf_wild = 0; *(volatile int *)(uintptr_t)(16 + sf_wild) = 1; } return f_getpos(pe, ch); }
static void sf_lock(void) { sf_set("CDJ View", SF_LOCK); } static void sf_abort(void) { sf_set("CDJ View", SF_ABORT); }
static void sf_sound(void) { sn_fall = 1; } static void sf_hook(void) { sn_fall = 2; } static void sf_player(void) { sf_wild = 1; }
static void sf_second(void) { sf_set("CDJ View", SF_ZERO); cv_play(1500); cv_menu(); cv_play(700); sf_set("menu", SF_READ); mk_key(0x4206, 0, 4, 1); }
static void sf_sent(void) { kill(getpid(), SIGSEGV); }
static int safety_ends(void)
{
    static const struct { const char *what, *says; void (*go)(void); int sig; } E[] = {
        { "a lock of ours is held", "NOT CAUGHT, it holds a lock, in CDJ View", sf_lock, SIGFPE },
        { "abort()", "NOT CAUGHT, the program gave up by itself, in CDJ View", sf_abort, SIGABRT },
        { "in the player's code, on the view's thread", "NOT CAUGHT, not in a guarded screen of ours", sf_player, SIGSEGV },
        { "the sound thread divides by zero", "NOT CAUGHT, not in a guarded screen of ours", sf_sound, SIGFPE },
        { "our code on the sound thread reads nowhere", "NOT CAUGHT, not in a guarded screen of ours", sf_hook, SIGSEGV },
        { "a second one after one that was caught", "NOT CAUGHT, the second one, in menu", sf_second, SIGSEGV },
        { "a signal from outside", "NOT CAUGHT, (not in a guarded screen of ours|sent by another program)", sf_sent, SIGSEGV } };
    fails = 0; sf_ready(); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)sf_getpos);
    for (unsigned i = 0; i < sizeof E / sizeof *E; i++) {
        char t[200], line[160]; snprintf(line, sizeof line, "^====.*%s", E[i].says); int n0 = sf_count(line, LN_CRASH), st = 0; fflush(stdout); pid_t c = fork();
        if (!c) { alarm(60); sf_start("view = cdj view\n"); if (!cv_up()) _exit(7); E[i].go(); cv_play(4000); _exit(9); }
        waitpid(c, &st, 0);
        int sig = WIFSIGNALED(st) ? WTERMSIG(st) : 0, n = sf_count(line, LN_CRASH) - n0;
        snprintf(t, sizeof t, "SE %s: ends with signal %d as without us, and the stick has the line", E[i].what, E[i].sig); CV(sig == E[i].sig && n == 1, t);
        if (sig != E[i].sig || n != 1) printf("INFO signal %d, exit %d, %d lines\n", sig, WIFEXITED(st) ? WEXITSTATUS(st) : -1, n);
    }
    system("grep -hE '^====.*CRASH' " LN_CRASH " | cut -c1-330 | sed 's/^/    | /' | head -20");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
