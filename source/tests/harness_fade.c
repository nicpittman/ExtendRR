/* harness_fade.c -- ExtendRR bench: harness modes `fade` and `fade_refused` (src/mods/automix/fade.c, as
 * Automix starts it when it is switched on). Included by harness.c just before main().
 *
 * Stand-in: MixerChannel::update behind its real first words, the vtable word, the other words fade.c
 * checks. Checks here: exactly one word of the player changes, as long as nothing is mixed every sample is
 * the player's own, every knob goes to the player, a changed word refuses. The sound is checked in
 * tests/host_fade_test.c, the hold in tests/host_hold_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static float fd_src[2][512], fd_buf[2][512]; static uint32_t fd_ch[2][0x230 / 4]; static volatile int fd_calls, fd_n;
static void fd_update(uint32_t *ch, int n) { int d = (int)ch[0x14 / 4]; memcpy(fd_buf[d], fd_src[d], 8 * (size_t)n); fd_calls++; fd_n = n; }
static void fd_page(uintptr_t a) { unsigned char v; if (syscall(SYS_mincore, (void *)(a & ~0xfffu), 4096, &v)) map_page(a); }        /* a page another stand-in uses stays */

/* the words of the player Automix asks for: RR Radio's, launch on the bar's and tempo glide's (also harness_automix.c) */
static void fd_words(void)
{
    static const uint32_t L[][2] = LAUNCH_WORDS, R[][2] = RADIO_WORDS, G[][2] = GLIDE_WORDS;
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) { fd_page(L[i][0]); W32(L[i][0]) = L[i][1]; }
    for (unsigned i = 0; i < sizeof R / sizeof *R; i++) { fd_page(R[i][0]); W32(R[i][0]) = R[i][1]; }
    for (unsigned i = 0; i < sizeof G / sizeof *G; i++) { fd_page(G[i][0]); W32(G[i][0]) = G[i][1]; }
}

static int fade_mode(const char *mode)
{
    static const uint32_t AT[] = { 0x79000, 0x77000, 0x55000, 0x54000, 0x3be000, 0x3c9000, 0x78000, 0x52000 }, W[][2] = { FADE_CODE };
    static uint32_t before[8][1024];
    int fails = 0, refused = !strcmp(mode, "fade_refused");
    for (int i = 0; i < 8; i++) fd_page(AT[i]);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    fd_words();
    static const uint32_t B[] = { 0xe59fc004, 0xe12fff3c, 0xe8bd8038 };                                /* ldr ip, =fd_update; blx ip; pop {r3, r4, r5, pc} */
    memcpy((void *)0x79b14, B, sizeof B); W32(0x79b20) = (uint32_t)(uintptr_t)fd_update;
    W32(0x3c9418) = 0x79b08;
    for (int d = 0; d < 2; d++) { fd_ch[d][0] = 0x3c9410; fd_ch[d][0x14 / 4] = (uint32_t)d; fd_ch[d][0x20 / 4] = (uint32_t)(uintptr_t)fd_buf[d]; }
    if (refused) W32(0x79334) = 0xe594c01c;
    __builtin___clear_cache((char *)0x79000, (char *)0x7a000);
    void (*up)(void *, int) = (void (*)(void *, int))(uintptr_t)W32(0x3c9418);
    fd_src[1][7] = .5f; up(fd_ch[1], 256);
    MCHECK(fd_calls == 1 && fd_n == 256 && fd_buf[1][7] == .5f, "F0 bench: the stand-in plays a block (before loading)");
    for (int i = 0; i < 8; i++) memcpy(before[i], (void *)(uintptr_t)AT[i], 4096);
    SETCFG("rrfx = on\nautomix_key = on\n");                         /* SHIFT + SYNC is ready, Automix itself is off */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1200000);
    int changed = 0, at = 0;
    for (int i = 0; i < 8; i++) for (int k = 0; k < 1024; k++) if (((volatile uint32_t *)(uintptr_t)AT[i])[k] != before[i][k]) { changed++; at = (int)AT[i] + 4 * k; }
    if (refused) {
        MCHECK(!changed && ALOG("FADE_REFUSED word 0x79334 is 0xe594c01c, not 0xe594c020") && !ALOG("FADE_READY"), "F1 one word is not stock: refused, nothing changed");
        MCHECK(ALOG("AUTOMIX_REFUSED no volume of its own") && !ALOG("AUTOMIX ready") && ALOG("MODULE rrfx ON") && ALOG("CORE_READY"), "F2 Automix stays away, the other modules load as usual");
    } else {
        MCHECK(changed == 1 && at == 0x3c9418 && ALOG("FADE_READY"), "F1 ready: exactly one word of the player is changed, MixerChannel::update in its vtable");
        up = (void (*)(void *, int))(uintptr_t)W32(0x3c9418); int ok = 1; unsigned r = 7; fd_calls = 0;
        for (int b = 0; b < 2000; b++) {
            int d = b & 1, n = 1 + b % 256;
            for (int i = 0; i < 2 * n; i++) { r = r * 1664525u + 1013904223u; memcpy(&fd_src[d][i], &r, 4); }
            up(fd_ch[d], n); ok &= !memcmp(fd_src[d], fd_buf[d], 8 * (size_t)n) && fd_n == n;
        }
        int got = 0; for (int k = 0; k < 1000; k++) {                    /* TRIM, HI, MID, LOW, fader of both decks */
            static const uint8_t ID[] = { 0x18, 0x19, 0x1a, 0x1b, 0x1d }; static uint8_t b[40]; float v = (float)(k % 101) / 100; int c0 = g_onkey_calls;
            b[8] = ID[k % 5]; b[9] = 0x50; b[10] = (uint8_t)(1 + (k & 1)); b[11] = 5; memcpy(b + 16, &v, 4);
            ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, b); got += g_onkey_calls == c0 + 1 && !memcmp(b + 16, &v, 4);
        }
        MCHECK(got == 1000, "F1c 1000 movements of fader, TRIM and EQ: each one reaches the player as it is");
        MCHECK(ok && fd_calls == 2000, "F2 2000 blocks with nothing mixed: the player's own function once each, every bit its own");
    }
    system("grep -E \"FADE|AUTOMIX\" /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
