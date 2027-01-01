/* harness_injaudit.c -- ExtendRR bench: harness mode `injaudit` (src/mods/injaudit), through the real menu with the player's keys. Included by
 * harness.c after harness_gfxtest.c; decks, sound and page of harness_testpage.c. The kernel's numbers of a thread are this computer's here, so what the
 * audit says about the main thread means nothing: that part is proven in an emulated ARM computer. The files, the changed words and the box are real.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); fflush(stdout); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define IJ_BASE TP_BASE "inject_audit_scale = 40\n"
static uint8_t ij_was[0x4ad000 - 0x8000]; static uint8_t ij_have[(0x4ad000 - 0x8000) / 4096 + 1];
static int ij_page(uint32_t a, uint8_t *b)       /* 0 = that page is there, read without a fault. Both calls again after a signal, and in as many pieces as they like */
{
    int fd[2], rc = 0; size_t got = 0; if (pipe(fd)) return 1;
    while (got < 4096) { ssize_t k = write(fd[1], (void *)(uintptr_t)(a + got), 4096 - got); if (k < 0 && errno == EINTR) continue; if (k <= 0) { rc = 1; break; }
        for (ssize_t r = 0, l; r < k; r += l) { l = read(fd[0], b + got + r, (size_t)(k - r)); if (l < 0 && errno == EINTR) l = 0; else if (l <= 0) { rc = 1; break; } } if (rc) break; got += (size_t)k; }
    close(fd[0]); close(fd[1]); return rc;
}
/* the player's code and its tables, byte for byte: kept once, then compared. How many words are other ones now, and which (the first eight are printed) */
static int ij_changed(int keep)
{
    static uint8_t b[4096]; int bad = 0;
    for (uint32_t a = 0x8000, n = 0; a < 0x4ad000; a += 4096, n++) {
        const int there = !ij_page(a, b);
        if (keep) { ij_have[n] = (uint8_t)there; if (there) memcpy(ij_was + (a - 0x8000), b, 4096); continue; }
        if (there != ij_have[n]) { if (bad++ < 8) printf("     page %08x: %s\n", (unsigned)a, there ? "it was not there before" : "it cannot be read now"); continue; }
        for (int i = 0; there && i < 4096; i += 4) if (memcmp(b + i, ij_was + (a - 0x8000) + i, 4) && bad++ < 8) printf("     word %08x: %08x, it was %08x\n", (unsigned)(a + (uint32_t)i), *(unsigned *)(void *)(b + i), *(unsigned *)(void *)(ij_was + (a - 0x8000) + i));
    }
    return bad;
}
/* open files, by name: other parts open one for a moment (the load of the processors, the log). One that stays is in every look for two seconds.
 * Pipes are counted apart: src/platform/peek.c opens its second, third and fourth when so many threads read at once for the first time, and keeps them.
 * With those of keys.c and wave.c there are never more than six. An audit that left one behind would be over that within the 20 of IJ14 */
#define IJ_PIPES (2 * 6)
static int ij_npipes;
static int ij_fds(void)
{
    int n = 0; char at[300], to[64]; struct dirent *e; DIR *d = opendir("/proc/self/fd"); ij_npipes = 0;
    while (d && (e = readdir(d))) {
        snprintf(at, sizeof at, "/proc/self/fd/%s", e->d_name); const ssize_t l = readlink(at, to, sizeof to);
        if (l > 5 && !memcmp(to, "pipe:", 5)) ij_npipes++; else n++;
    }
    if (d) closedir(d);
    return n;
}
static int ij_fds_rest(int most)
{
    int n = 0;
    for (int i = 0; i < 40; i++) { if ((n = ij_fds()) <= most && ij_npipes <= IJ_PIPES) return 1; usleep(50000); }
    printf("     %d open files, %d before; %d ends of pipes, at most %d\n", n, most, ij_npipes, IJ_PIPES);
    system("ls -l /proc/$PPID/fd | sed 's/^.* -> /     /' | sort | uniq -c"); return 0;
}
static int ij_thread(void) { return system("cat /proc/$PPID/task/*/comm | grep -q xrr-audit") == 0; }
static int injaudit_mode(void)
{
    struct sigaction sa = { .sa_sigaction = fc_crash, .sa_flags = SA_SIGINFO | SA_NODEFER };
    sigaction(SIGSEGV, &sa, NULL);
    pthread_t th, sc; fails = 0;
    pf_setup(); cv_setup(); W32(0x4c4388) = 0x1f6474u; W32(0x4c438c) = 0x1f7b74u; W32(0x39f8820) = 0x4c437c; cv_screen(0, 0); pf_ret = 64;
    system("echo 'rrfx = on' > " TP_STICK "/ExtendRR.txt; mkdir -p " TP_STICK "/ExtendRR_LOG/attempt-1 " TP_STICK "/ExtendRR_LOG/attempt-2");
    {   FILE *f = fopen(TP_STICK "/ExtendRR_LOG/attempt-1/log.txt", "w"); fprintf(f, "UPTIME=31.20\nSETTING rrfx = on\nRBP_PID=%d\nRBP_START=1412\nINJECTING=x.so\nRBP_INJECT=at_a_system_call tries=2 r7=162\nRBP_INJECT=held_ms=117\nRESULT=INJECT_OK handle=0\nINJECTOR_RC=0\n", (int)getpid()); fclose(f);
        f = fopen(TP_STICK "/ExtendRR_LOG/attempt-2/log.txt", "w"); fprintf(f, "RBP_PID=%d\nUILIB=ALREADY_LOADED\n", (int)getpid()); fclose(f); }      /* the stick was put in again since */
    cv_cfg("single", IJ_BASE);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000); MCHECK(PLOG("CORE_READY") && PLOG("MODULE inject_audit READY"), "IJ0 core ready");
    MCHECK(!PLOG("INJECT_AUDIT") && !ij_thread() && tp_page("Stick speed") && !mk_walk("Injector audit"), "IJ1 off, as delivered: no line on the page, no thread, not a word"); mk_shut();
    tp_songs(0, 0); pthread_create(&th, NULL, tp_audio, NULL); pthread_create(&sc, NULL, tp_screen, NULL);
    cv_cfg("single", IJ_BASE "inject_audit = auto\n");
    usleep(5000000);  /* longer than the old 90 s delay at scale 40 */
    MCHECK(!ij_thread() && !PLOG("INJECT_AUDIT begins"), "IJ2 the old automatic setting never starts the audit");
    cv_cfg("single", IJ_BASE "inject_audit = run\n");
    usleep(900000);
    MCHECK(!ij_thread() && !PLOG("INJECT_AUDIT begins"), "IJ3 an unarmed run setting cannot start the audit");
    cv_cfg("single", IJ_BASE "inject_audit = on\n");
    usleep(900000);
    MCHECK(tp_page("Stick speed") && mk_walk("Injector audit"), "IJ4 explicit opt-in offers the standalone test");
    mk_shut();
    cv_cfg("single", IJ_BASE "inject_audit = run\n");
    usleep(900000);
    MCHECK(!ij_thread() && !PLOG("INJECT_AUDIT begins") && tp_mine(), "IJ5 a run without a menu request is ignored");

    ij_changed(1); const int fds = ij_fds();
    tp_clear(); MCHECK(tp_begin("Injector audit", 0) && tp_wait("INJECT_AUDIT begins, from the Tests page", 3000), "IJ6 its line on the page starts the whole one"); usleep(1500000);
    MCHECK(tp_press(0x4206) == 0 && ij_thread() && !PLOG("TESTS_RESULT|TEST_END"), "IJ7 the box is up, it works, and no result is told before there is one"); tp_songs(1, 1);
    MCHECK(tp_wait("INJECT_AUDIT RESULT ", 90000) && PLOG("IA_MAIN scene=\"both decks stopped\" looks=[1-9]") && PLOG("IA_MAIN scene=\"two songs play\" looks=[1-9]"), "IJ8 it saw both decks stopped, and two songs");
    MCHECK(tp_wait("TESTS_RESULT Injector audit: .*(places changed|stack left)", 3000) && PLOG("TEST_END Injector audit: ") && tp_wait("TESTS_SAVED SAVED TO USB", 8000), "IJ9 its result is on the page, the log on the stick");
    MCHECK(PLOG("IA_START from attempt-1") && PLOG("IA_START RBP_INJECT=at_a_system_call tries=2 r7=162") && PLOG("the start held the player 117 ms, tries 2"), "IJ9b what the injector said at the start, from the loader's log of this very start");
    MCHECK(!ij_changed(0), "IJ10 not one byte of the player's code and tables is another one"); MCHECK(ij_fds_rest(fds), "IJ10b no file stays open"); MCHECK(!ij_thread(), "IJ10c its thread is gone"); usleep(500000);
    tp_press(0x4207); usleep(500000); MCHECK(tp_mine(), "IJ11 BACK closes the result; then the keys are the player's");

    tp_clear(); const int again = tp_begin("Injector audit", 0); tp_wait("INJECT_AUDIT begins", 3000); usleep(1500000);     /* as in IJ7: BACK is the box's once the box is up */
    const int view = cv_up(), kept = tp_press(0x4207); mr_read(0); printf("     begin %d, view %d, the player got %d, menu open %d page %s row %s\n", again, view, kept, mr.open, mr.page, mr.row);
    MCHECK(again && kept == 0 && tp_wait("INJECT_AUDIT RESULT no answer: stopped", 3000) && tp_wait("TEST_END Injector audit: stopped with BACK", 2000), "IJ12 BACK in the middle: it is over at once, and says no answer"); usleep(5000000);
    MCHECK(tp_mine() && !ij_thread(), "IJ13 then the keys are the player's");

    /* The player failed after the worker had finished, while its controller still owned the songs and the result.
     * Exercise the whole cycle, not only ia_read.c. Every repeat must return the caller's controls and its files. */
    int rounds = 0, clean = 1;
    for (int i = 0; i < 20; i++) {
        tp_clear(); const int began = tp_begin("Injector audit", 0);
        const int done = tp_wait("TEST_END Injector audit: ", 90000) && tp_wait("TESTS_SAVED SAVED TO USB", 8000);
        const int saved = PLOG("TEST_END Injector audit: ");
        tp_press(0x4207); usleep(500000);
        const int back = tp_mine(), before = ij_fds();
        const int gone = !ij_thread(), bytes = !ij_changed(0), fds = ij_fds_rest(before);
        if (began && done && saved && back && gone && bytes && fds) rounds++;
        else { clean = 0; printf("     audit repeat %d: began %d done %d saved %d back %d gone %d bytes %d fds %d\n", i + 1, began, done, saved, back, gone, bytes, fds); break; }
    }
    MCHECK(clean && rounds == 20, "IJ14 20 consecutive full audits return the poll caller, its controls and its files");
    MCHECK(!PLOG("CRASH|SIGSEGV|SIGILL"), "IJ15 nothing crashed");
    tp.stop = 1; pthread_join(th, NULL); pthread_join(sc, NULL);
    system("grep -E 'INJECT_AUDIT|IA_' /dev/shm/extendrr/extendrr.log " TP_STICK "/ExtendRR_LOG/saved_log-1.txt | cut -c1-330 | sed 's/^/    | /' | tail -90");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
