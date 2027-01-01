/* harness_observe.c -- ExtendRR bench: harness mode `observe_release`: the ExtendRR.txt of this version, cleaned up as
 * autoexec.sh does it, plus "observe = on". Mode `observe` (harness.c) has the module alone. Included by harness.c.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <signal.h>
#include <ucontext.h>
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif
#define OBLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static int ob_config(char *b, size_t n)          /* 1 = read; build.sh runs a mode in build/test or in a copy two folders below */
{
    FILE *f = popen("cat ../../config/ExtendRR.txt ../../../../config/ExtendRR.txt 2>/dev/null | tr -d '\\r' | sed 's/#.*//' | grep '='", "r");
    size_t got = f ? fread(b, 1, n - 40, f) : 0; b[got] = 0; if (f) pclose(f);
    return got && got < n - 40;
}
static void ob_key(unsigned id, unsigned ch, unsigned op)
{
    uint8_t k[40] = { 0 }; k[8] = (uint8_t)id; k[9] = (uint8_t)(id >> 8); k[10] = (uint8_t)ch; k[11] = (uint8_t)op;
    ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))(0, k);
}
/* Every mod is on here, and this fake player has only the pages the other modes needed. What a mod reads elsewhere in the
 * player's own range is 0, so that mod refuses. A jump to there, or an address outside, is a crash: say which mod it was. */
static int ob_pages;
static void ob_crash(int sig, siginfo_t *i, void *uc)
{
    uint32_t at = (uint32_t)(uintptr_t)i->si_addr;
    if (at >= 0x10000 && at < 0x1900000 && at != ((ucontext_t *)uc)->uc_mcontext.arm_pc) { map_page(at & ~0xfffu); ob_pages++; return; }
    printf("FAIL signal %d at address %p, code at 0x%lx, called from 0x%lx\n", sig, i->si_addr, (unsigned long)((ucontext_t *)uc)->uc_mcontext.arm_pc, (unsigned long)((ucontext_t *)uc)->uc_mcontext.arm_lr);
    fflush(stdout); system("tail -12 /dev/shm/extendrr/extendrr.log | cut -c1-200; grep -h extendrr /proc/$PPID/maps | head -4"); _exit(1);
}
static int observe_release_mode(void)
{
    struct sigaction sa = { 0 }; sa.sa_sigaction = ob_crash; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL);
    static char cfg[4096];
    int read = ob_config(cfg, sizeof cfg);
    MCHECK(read && !strstr(cfg, "fxeq") && !strstr(cfg, "observe"), "OR1 the ExtendRR.txt of this version: one page, without a line for FX EQ or observe");
    static const uint32_t FX[12][2] = { {0x3c3e98,0x6d2d0},{0x3c3fe8,0x6ec84},{0x3c5110,0x70360},{0x3c51f0,0x712c8},{0x3c53b8,0x7197c},      /* what FX EQ asks for (mode fxeq); no sound here */
        {0x3ca830,0x98474},{0x3ca8f8,0x98f80},{0x3ca9a0,0x99c00},{0x3d29c0,0x9d05c},{0x3d2ad0,0x9ea10},{0x3d2b70,0x9f5b4},{0x3d3058,0xa0c04} };
    for (int i = 0; i < 12; i++) W32(FX[i][0] + 16) = FX[i][1];
    char *as = strstr(cfg, "test_profile = standard"); MCHECK(as != NULL, "OR1b it comes in the test mode STANDARD, where observe is not there: DEVELOPER for this look");
    if (as) { memmove(as, as + strlen("test_profile = standard"), strlen(as + strlen("test_profile = standard")) + 1); strcat(cfg, "\ntest_profile = developer\n"); }
    strcat(cfg, "observe = on\n#as shipped\n"); SETCFG(cfg);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    for (int i = 0; i < 100 && !OBLOG("CORE_READY"); i++) usleep(100000);
    MCHECK(OBLOG("CORE_READY") && OBLOG("MODULE observe ON$") && OBLOG("MODULE fxeq ON$"), "OR2 both run: FX EQ because we ship it on");
    MCHECK(OBLOG("OBS watch-only: keys, screen setup$") && OBLOG("OBS the mic knobs and switch are with FX EQ") && W32(0x477960) == 0x2c504c && !OBLOG("PATCH_GROUP_REFUSED MicInnards"),
           "OR3 observe leaves the mic to FX EQ, says so, and that is no refusal");
    static const unsigned KEY[][2] = { { 0x4217, 1 }, { 0x4217, 2 }, { 0x420e, 0 } };       /* any three: one on each deck, one of the browser that no mod takes */
    int c0 = g_onkey_calls;
    for (int i = 0; i < 3; i++) { ob_key(KEY[i][0], KEY[i][1], 0); ob_key(KEY[i][0], KEY[i][1], 2); }
    for (int i = 0; i < 50; i++) { ob_key(0x4999, 1, 5); usleep(10000); }                       /* half a second of turning */
    usleep(300000);
    MCHECK(OBLOG("OBS_KEY id=0x4217 ch=1 op=0 ") && OBLOG("OBS_KEY id=0x4217 ch=2 op=2 ") && OBLOG("OBS_KEY id=0x420e ch=0 op=0 ") && g_onkey_calls == c0 + 56, "OR4 the keys are in the log, and the player gets them all");
    MCHECK(system("test $(grep -c 'OBS_KEY id=0x4999' /dev/shm/extendrr/extendrr.log) -eq 1") == 0, "OR5 a knob that turns: one line a second, not fifty");
    typedef void (*micf)(void *, uint32_t);
    float v = 0.9f; uint32_t b; memcpy(&b, &v, 4); int m0 = g_mic_calls;
    ((micf)(uintptr_t)W32(0x47795c))(0, 0); usleep(400000);                                     /* the MIC switch to OFF: the knob is FX EQ's */
    ((micf)(uintptr_t)W32(0x477964))(0, b); usleep(1500000);
    MCHECK(g_mic_calls == m0 + 2 && OBLOG("FXEQ knob"), "OR6 a mic EQ knob: the player has it, FX EQ's own line shows it");
    printf("     %d pages of the player added\n", ob_pages);
    system("grep -E 'REFUSED|FAIL|MODULE .* (OFF|REFUSED)|SPLASH' /dev/shm/extendrr/extendrr.log | head -40 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
