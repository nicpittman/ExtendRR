/* harness_leaveout.c -- ExtendRR bench: harness modes `leaveout` and `leaveout_mix` (leave_out in ExtendRR.txt, src/core/features.c).
 * Included by harness.c after harness_cdjview.c and harness_arcade.c, whose player and keys it uses.
 *
 * With everything on, each feature is left out alone (leaveout), then all of them and groups by chance (leaveout_mix). Each time in a
 * process of its own, compared with the same player with nothing left out: what the library changed in the player's code and tables,
 * its threads, its memory, and which keys it keeps from the player. The menu itself: tests/host_features_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <setjmp.h>
static char lo_leave[1024], lo_prof[80] = "test_profile = developer";      /* the line as it stands in the settings; harness_testmode.c has others */
static const char *lo_logs = "debug = off\ncpu_log = off\nlog_usb = off\n";
static int lo_cfg(const char *key, char *out, size_t n)
{
    const char *v = !strcmp(key, "leave_out") ? lo_leave : !strcmp(key, "test_profile") && !strncmp(lo_prof, "test_profile = ", 15) ? lo_prof + 15 : "";
    snprintf(out, n, "%s", v); return v[0] != 0;
}
static void lo_log(const char *f, ...) { (void)f; }
#define xrr_cfg lo_cfg
#define xrr_log lo_log
#include "../src/core/features.c"
#undef xrr_cfg
#undef xrr_log

#define LO_FROM 0x8000u
#define LO_TO   0x4d0000u                        /* the player's code, its constants and its vtables */
#define LO_KEYS 80
enum { LO_MODS = XRR_MAX_MODULES };                          /* core/xrr.h XRR_MAX_MODULES */
struct lo_seen { int ran, nhook, threads, kb, core; uint32_t hook[900]; signed char kept[LO_KEYS]; char state[LO_MODS][12]; char who[400]; };
static struct lo_seen *lo_s;                     /* [0]: nothing left out; [1]: the one at hand. Shared with the child */
static uint8_t *lo_was; static uint8_t lo_map[(LO_TO - LO_FROM) >> 12];
static char lo_mod[LO_MODS][40]; static int lo_nmod;

static void lo_snapshot(void)
{
    alarm(0); lo_was = malloc(LO_TO - LO_FROM);
    for (uint32_t a = LO_FROM; a < LO_TO; a += 0x1000) {
        int p[2]; if (pipe(p)) exit(2);
        lo_map[(a - LO_FROM) >> 12] = write(p[1], (const void *)(uintptr_t)a, 4096) == 4096;
        close(p[0]); close(p[1]);
        if (lo_map[(a - LO_FROM) >> 12]) memcpy(lo_was + (a - LO_FROM), (const void *)(uintptr_t)a, 4096);
    }
}
/* every button, alone and with SHIFT; the menu it may open is closed again */
static sigjmp_buf lo_back; static volatile int lo_can; static pthread_t lo_me;
static void lo_keys(struct lo_seen *s)
{
    static const struct { uint16_t id; uint8_t ch; } K[] = { { 0x4101, 1 }, { 0x4102, 1 }, { 0x4124, 1 }, { 0x4125, 1 }, { 0x4107, 1 }, { 0x4108, 1 }, { 0x410a, 1 }, { 0x410d, 1 }, { 0x410e, 1 }, { 0x410f, 1 },
        { 0x4111, 1 }, { 0x4112, 1 }, { 0x4113, 1 }, { 0x4114, 1 }, { 0x4115, 1 }, { 0x4117, 1 }, { 0x4118, 1 }, { 0x4119, 1 }, { 0x411a, 1 }, { 0x430b, 1 }, { 0x4211, 1 }, { 0x4322, 1 },
        { 0x448b, 0 }, { 0x4491, 0 }, { 0x4492, 0 }, { 0x50a3, 1 }, { 0x50a4, 1 }, { 0x50a5, 1 }, { 0x50a6, 1 }, { 0x420b, 0 }, { 0x0209, 0 }, { 0x0205, 0 }, { 0x0208, 0 }, { 0x4207, 0 } };
    enum { N = sizeof K / sizeof *K }; _Static_assert(2 * N <= LO_KEYS, "a place for each");
    for (int sh = 0; sh < 2; sh++) for (int i = 0; i < N; i++) {
        if (sh) mk_key(0x4103, 1, 0, 0);
        lo_me = pthread_self(); lo_can = 1;      /* a mod took it and called a function of the player that has only its first words here */
        s->kept[sh * N + i] = sigsetjmp(lo_back, 1) ? 3 : (signed char)ar_kept(K[i].ch, K[i].id);
        lo_can = 0;
        if (sh) mk_key(0x4103, 1, 2, 0);
        if (K[i].id >= 0x0205 && K[i].id <= 0x0209) { usleep(250000); mk_key(0x0204, 0, 0, 0); mk_key(0x0204, 0, 2, 0); usleep(250000); }      /* a source button: whatever is open closes */
        if (sh && K[i].id >= 0x50a3 && K[i].id <= 0x50a6) { usleep(60000); cv_back(); usleep(60000); }
    }
}
/* a read of the player where this bench has nothing: an empty page. A crash in the child says where: the address, the library's place and the last lines of the log */
static void lo_crash(int sig, siginfo_t *si, void *uc)
{
    const ucontext_t *u = uc; FILE *f; char b[300];
    uintptr_t at = (uintptr_t)si->si_addr;
    if (lo_can && pthread_equal(pthread_self(), lo_me) && u->uc_mcontext.arm_pc < 0x4000000) siglongjmp(lo_back, 1);
    if (at >= 0x10000 && at < 0x40000000 && at != u->uc_mcontext.arm_pc) { map_page(at & ~0xfffu); return; }      /* a piece of the player this bench has not made: empty, so its words are not the known ones */
    printf("     CRASH signal %d at address %p, pc 0x%lx, lr 0x%lx\n", sig, si->si_addr, u->uc_mcontext.arm_pc, u->uc_mcontext.arm_lr);
    if ((f = fopen("/proc/self/maps", "r"))) { while (fgets(b, sizeof b, f)) if (strstr(b, "r-x") && strstr(b, XRR_LIB)) printf("     %s", b); fclose(f); }
    fflush(stdout); system("tail -6 /dev/shm/extendrr/extendrr.log | cut -c1-200"); _exit(9);
}
/* A module refuses with the address and the word it expects there (rr108.h). So the bench learns the player's words from the log: each
 * round puts in what was missed, until no more is said. Words only: nothing calls the functions they belong to */
static int lo_short;
/* A function of which only the first words are here ends right behind them and says 0, should a mod call it */
static void lo_end(uint32_t a)
{
    if (W32(a) >> 16 != 0xe92d) a -= 4;
    if (W32(a) >> 16 != 0xe92d) return;
    uint32_t e = a + 8, back = 0xe8bd8000u | (W32(a) & 0xbfff), sub = W32(a + 4) >> 12 == 0xe24dd ? 0xe28dd000u | (W32(a + 4) & 0xfff) : 0xe3a00000u;
    if (W32(e) && W32(e + 8) != back) return;      /* more of it is here */
    if (!W32(a + 4)) W32(a + 4) = 0xe1a00000u;
    W32(e) = sub; W32(e + 4) = 0xe3a00000u; W32(e + 8) = back;
}
static int lo_put(uint32_t a, uint32_t w)
{
    int p[2], there; uint32_t is = 0;
    if (a < 0x8000 || a >= 0x4000000 || (a & 3)) return 0;
    if (pipe(p)) exit(2);
    there = write(p[1], (const void *)(uintptr_t)a, 4) == 4; if (there && read(p[0], &is, 4) != 4) exit(2);
    close(p[0]); close(p[1]);
    if (!there) map_page(a & ~0xfffu);
    if (there && is == w) return 0;
    if (is == 0xe51ff004u) {                      /* a stand-in of this bench (a jump) is there: the player's words before it, then what they did undone, then the jump */
        uint32_t to = W32(a + 4);
        if (w >> 16 != 0xe92d || W32(a + 8) || W32(a + 12) || W32(a + 16)) return 0;
        W32(a + 4) = 0xe1a00000u; W32(a + 8) = 0xe8bd0000u | (w & 0xffff); W32(a + 12) = 0xe51ff004u; W32(a + 16) = to;
    } else if (is && is != 0xe1a00000u) return 0;      /* something else of this bench: it stays, and the module that asks is refused */
    W32(a) = w;
    if (is != 0xe51ff004u && a < 0x39f000u) lo_end(a);
    __builtin___clear_cache((char *)(uintptr_t)a, (char *)(uintptr_t)a + 24); return 1;
}
static int lo_learn(void)
{
    char b[600]; int n = 0; unsigned a, w0, w1, h0, h1; FILE *f = fopen("/dev/shm/extendrr/extendrr.log", "r"); if (!f) return 0;
    while (fgets(b, sizeof b, f)) {
        const char *r = strstr(b, "REFUSED"), *no; if (!r) r = strstr(b, " refused:");
        if (r && (no = strstr(r, "0x")) && (strstr(r, "cannot be read") || strstr(r, "unreadable")) && sscanf(no, "%x", &a) == 1 && a < 0x4000000) { n += lo_put(a & ~3u, 0xe1a00000u); continue; }
        const char *p = r ? strstr(r, "0x") : NULL, *q = p ? strstr(p, "expected ") : NULL;
        if (p && !q && (q = strstr(p, ", not "))) q += 6 - 9;
        if (!q || sscanf(p, "%x", &a) != 1) continue;
        int k = sscanf(q + 9, "%x %x", &w0, &w1), two = (p = strstr(p, "holds ")) && sscanf(p + 6, "%8x %8x", &h0, &h1) == 2;
        if (k >= 1) n += lo_put(a, w0);
        if (k == 2 && two) n += lo_put(a + 4, w1);
    }
    fclose(f); return n;
}
static void lo_child(struct lo_seen *s)
{
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = lo_crash; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGILL, &sa, NULL);
    char *log = malloc(600 * 1024), b[2048]; int fd, n; FILE *f; DIR *d; struct dirent *e;
    unlink("/dev/shm/extendrr/extendrr.log");
    snprintf(b, sizeof b, "rrfx = on\nwave = on\nwave_overview = off\nwave_media = /dev/shm/extendrr/cmedia\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nmenu_fb = " FAKEFB1 "\n"
             "splash = off\nview = player\ncolorfx = on\nfxtime = on\nbeatx = on\nfx_page = on\nparameter = on\nfxeq = on\nslip = on\njump = on\nstems = on\nflac = on\nscreen = on\nplayhead = left\n"
             "mixer = on\nset_list = on\nkeys = camelot\nbar_numbers = on\ngate_cue = on\nhotcue_protect = on\nlaunch_bar = on\ntempo_glide = 16\ntempo_guard = 30\npad_lights = beat\ntempo_ranges = 4,8,16,50\n"
             "telemetry = on\ninstant_sample = on\nautoplay = on\njog_adjust = low\nobserve = on\nprof = on\n%s%s\n%s%s\n", lo_logs, lo_prof, lo_leave[0] ? "leave_out = " : "", lo_leave);
    SETCFG(b);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); _exit(2); }
    if (lo_short) { usleep(600000); s->ran = s->core = 1; fflush(stdout); _exit(0); }
    cv_play(1600);
    for (uint32_t a = LO_FROM; a < LO_TO; a += 4) if (lo_map[(a - LO_FROM) >> 12] && *(volatile uint32_t *)(uintptr_t)a != *(uint32_t *)(lo_was + (a - LO_FROM)) && s->nhook < 900) s->hook[s->nhook++] = a;
    if ((d = opendir("/proc/self/task"))) {
        while ((e = readdir(d))) if (e->d_name[0] != '.') {
            char p[300], nm[32] = ""; s->threads++;
            snprintf(p, sizeof p, "/proc/self/task/%s/comm", e->d_name);
            if ((f = fopen(p, "r"))) { if (fgets(nm, sizeof nm, f)) nm[strcspn(nm, "\n")] = 0; fclose(f); }
            n = (int)strlen(s->who); snprintf(s->who + n, sizeof s->who - (size_t)n, " %s", nm);
        }
        closedir(d);
    }
    if ((f = fopen("/proc/self/maps", "r"))) {      /* what can be written and has no file: heap, stacks, blocks */
        while (fgets(b, sizeof b, f)) { unsigned long lo, hi; char r[8]; if (sscanf(b, "%lx-%lx %7s", &lo, &hi, r) == 3 && r[1] == 'w' && lo > 0x40000000ul && !strchr(b, '/')) s->kb += (int)((hi - lo) >> 10); }
        fclose(f);
    }
    lo_keys(s);
    if ((fd = open("/dev/shm/extendrr/extendrr.log", O_RDONLY)) < 0) _exit(3);
    n = (int)read(fd, log, 600 * 1024 - 1); close(fd); log[n > 0 ? n : 0] = 0;
    for (int m = 0; m < lo_nmod; m++) {
        char w[64]; snprintf(w, sizeof w, "MODULE %s ", lo_mod[m]);
        const char *p = strstr(log, w); if (p) snprintf(s->state[m], sizeof s->state[m], "%.*s", (int)strcspn(p + strlen(w), "\n("), p + strlen(w));
    }
    s->core = strstr(log, "CORE_READY") != NULL && !strstr(log, "KEYS_FULL");
    s->ran = 1; fflush(stdout); _exit(0);
}
static int lo_run(struct lo_seen *s)
{
    int st = 0; memset(s, 0, sizeof *s); fflush(stdout);
    pid_t c = fork();
    if (!c) { alarm(120); lo_child(s); }
    waitpid(c, &st, 0);
    if (!s->ran || st) printf("     (%s)\n", lo_leave), printf("     it did not run to its end: status %x\n", (unsigned)st);
    return s->ran && !st && s->core;
}
static int lo_has(const struct lo_seen *s, uint32_t a) { for (int i = 0; i < s->nhook; i++) if (s->hook[i] == a) return 1; return 0; }
/* this group against nothing left out; 0 = as it should be */
static int lo_check(void)
{
    const struct lo_seen *a = &lo_s[0], *b = &lo_s[1]; int bad = 0, more = 0, keys = 0;
    xrr_features_read();
    for (int m = 0; m < lo_nmod; m++) {
        int out = xrr_left_out(lo_mod[m]);
        if (out ? strncmp(b->state[m], "LEFT OUT", 8) != 0 : strcmp(a->state[m], b->state[m]) != 0) { printf("     module %s: %s, before %s\n", lo_mod[m], b->state[m], a->state[m]); bad++; }
    }
    /* without FX EQ the observer of the probes listens to the mic knobs itself: meant so (observe.c) */
    int mic = xrr_left_out("fxeq") && !xrr_left_out("observe");
#define LO_MIC(a) (mic && ((a) == MIC_SLOT_TRIM || (a) == MIC_SLOT_EQHI || (a) == MIC_SLOT_EQLOW || (a) == MIC_SLOT_ENABLE))
    for (int i = 0; i < b->nhook; i++) if (!lo_has(a, b->hook[i]) && !LO_MIC(b->hook[i])) { if (!more++) printf("     0x%x is changed, before it was not\n", (unsigned)b->hook[i]); }
    for (int i = 0; i < LO_KEYS; i++) if (b->kept[i] > a->kept[i]) { printf("     key %d: %d kept, before %d\n", i, b->kept[i], a->kept[i]); keys++; }
    if (b->threads > a->threads) { printf("     %d threads, before %d:%s\n", b->threads, a->threads, b->who); bad++; }
    if (b->kb > a->kb + 256) { printf("     %d KB, before %d\n", b->kb, a->kb); bad++; }
    return bad + more + keys;
}
static int lo_kept(const struct lo_seen *s) { int n = 0; for (int i = 0; i < LO_KEYS; i++) n += s->kept[i] > 0; return n; }

/* What lets the player rest belongs to the core, each with its own switch (reverb_rest, stock_covered, screen_rest). Every place by name: one more, and LO5 says so */
static int lo_rests(uint32_t a)
{
    static const uint32_t R[] = { OP_ADDR, VT_BE_PITCH + 16, VT_BE_REVERB + 16, VT_BE_ROLL + 16, VT_BE_SPIRAL + 16, VT_BE_TRANS + 16, VT_BE_DELAY + 16, VT_BE_ECHO + 16, VT_BE_FLANGER + 16, SR_SITE, SU_SITE };
    for (unsigned i = 0; i < sizeof R / sizeof *R; i++) if (R[i] == a) return 1;
    return 0;
}
static int lo_others(const struct lo_seen *s) { int n = 0; for (int i = 0; i < s->nhook; i++) n += !lo_rests(s->hook[i]); return n; }

static int leaveout_mode(const char *mode)
{
    int n = xrr_features_count(), bad = 0, ran = 1, mix = !strcmp(mode, "leaveout_mix"), part = 1, of = 1;      /* leaveout_2of4: every fourth feature, from the second on */
    if (!mix && sscanf(mode, "leaveout_%dof%d", &part, &of) == 2 && (part < 1 || of < part)) { printf("no such part\n"); return 1; }
    fails = 0;
    cv_setup(); cv_mixer(1); psm_standins(); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    lo_s = mmap(NULL, 2 * sizeof *lo_s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (int i = 0; i < n; i++) for (const char *p = xrr_features[i].modules; *p; ) { size_t l = strcspn(p, "|"); if (lo_nmod < LO_MODS) snprintf(lo_mod[lo_nmod++], 40, "%.*s", (int)l, p); p += l + (p[l] != 0); }
    static const uint32_t W[][3] = { TELE_CODE, REC_CODE };      /* two that do not say what they miss */
    int rounds = 0, words = 0, k;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) for (int j = 0; j < 2; j++) words += lo_put(W[i][0] + 4 * j, W[i][1 + j]);
    for (lo_short = 1; rounds < 120 && lo_run(&lo_s[0]) && (k = lo_learn()) > 0; rounds++) words += k;
    lo_short = 0; printf("     %d of the player's words put in, in %d rounds\n", words, rounds);
    lo_snapshot();
    int ok = lo_run(&lo_s[0]); fflush(stdout);
    system("grep REFUSED /dev/shm/extendrr/extendrr.log | grep -v ' MODULE ' | cut -c1-170 | sed 's/^/     /'");
    int on = 0, off = 0, refused = 0;
    for (int m = 0; m < lo_nmod; m++) { const char *s = lo_s[0].state[m]; on += !strncmp(s, "ON", 2) || !strncmp(s, "READY", 5); refused += !strncmp(s, "REFUSED", 7); off += !strncmp(s, "OFF", 3); if (strncmp(s, "ON", 2) && strncmp(s, "READY", 5)) printf("     %s: %s\n", lo_mod[m], s); }
    printf("     nothing left out: %d modules run, %d refused, %d off; %d words changed, %d threads, %d KB, %d of %d key presses kept\n", on, refused, off, lo_s[0].nhook, lo_s[0].threads, lo_s[0].kb, lo_kept(&lo_s[0]), LO_KEYS);
    MCHECK(ok && on >= 30 && lo_s[0].nhook > 20, "LO1 nothing left out: everything starts that can start here");
    if (!mix) {
        for (int i = part; i < n; i += of) {
            snprintf(lo_leave, sizeof lo_leave, "%s", xrr_features[i].name);
            ran &= lo_run(&lo_s[1]); int b = lo_check(); bad += b;
            printf("     without %-16s %3d words, %2d threads, %5d KB, %2d presses kept%s\n", xrr_features[i].name, lo_s[1].nhook, lo_s[1].threads, lo_s[1].kb, lo_kept(&lo_s[1]), b ? "   <-- LOOK" : "");
        }
        MCHECK(ran, "LO2 each feature left out alone: the rest starts");
        MCHECK(!bad, "LO3 its modules are not started, the others are as before, and nothing is changed or kept that was not before");
    } else {
        for (int i = 1; i < n; i++) { size_t l = strlen(lo_leave); snprintf(lo_leave + l, sizeof lo_leave - l, "%s%s", l ? ", " : "", xrr_features[i].name); }
        ran = lo_run(&lo_s[1]); bad = lo_check();
        printf("     without all of them: %d words, %d threads (%s), %d KB, %d presses kept\n", lo_s[1].nhook, lo_s[1].threads, lo_s[1].who, lo_s[1].kb, lo_kept(&lo_s[1]));
        for (int i = 0; i < lo_s[1].nhook; i++) printf("     0x%x%s\n", (unsigned)lo_s[1].hook[i], lo_rests(lo_s[1].hook[i]) ? " (rest)" : "");
        MCHECK(ran && !bad, "LO4 all of them left out: the menu alone runs");
        MCHECK(lo_others(&lo_s[1]) <= 1 && lo_kept(&lo_s[1]) <= 2, "LO5 ... with no more than the core's own places: the keys, and what lets the player rest; and no key kept but the menu's own");
        srand(20261224); ran = 1; bad = 0;
        for (int r = 0; r < 16; r++) {
            lo_leave[0] = 0;
            for (int i = 1; i < n; i++) if (rand() % (2 + r % 4) == 0) { size_t l = strlen(lo_leave); snprintf(lo_leave + l, sizeof lo_leave - l, "%s%s", l ? "," : "", xrr_features[i].name); }
            ran &= lo_run(&lo_s[1]); int b = lo_check(); bad += b;
            printf("     group %2d: %3d words, %2d threads, %5d KB%s%s\n", r + 1, lo_s[1].nhook, lo_s[1].threads, lo_s[1].kb, b ? "   <-- LOOK " : "", b ? lo_leave : "");
        }
        MCHECK(ran && !bad, "LO6 16 groups by chance: the same");
    }
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
