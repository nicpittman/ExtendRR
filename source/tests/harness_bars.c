/* harness_bars.c -- ExtendRR bench: bar numbers on the player's waveforms (src/mods/bars). Included by harness.c.
 *   bars          on, off and on again while a fake PLAY screen draws; no picture, no track
 *   bars_off      no setting: every byte of the code page stays stock
 *   bars_refused  one word is not stock: refused, nothing changed
 *
 * The fake ends as ui_PLAYMODE_Set does: the picture's address at sp + 0x64, then the stock ldr and bl to DS_GR_UnlockWindow.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif
#define BNLOG(pat) (system("grep -q -E -- \"" pat "\" /dev/shm/extendrr/extendrr.log") == 0)
static uint16_t bn_px[536 * 268];
static uint8_t bn_beat[2][9000];
static uint32_t bn_own[2], bn_rec[2][0x2ee20 / 4];
static volatile int bn_unlocks; static void *volatile bn_win; static volatile long bn_lit;
static long bn_count(void) { long n = 0; for (int i = 0; i < 536 * 268; i++) n += bn_px[i] != 0; return n; }
static int bn_unlock(void *w) { bn_unlocks++; bn_win = w; bn_lit = bn_count(); return 77; }       /* what the screen gets */
static int bn_frame(void *px) { memset(bn_px, 0, sizeof bn_px); bn_lit = -1; return ((int (*)(void *))(uintptr_t)0x1f6b00)(px); }
static int bn_wait(const char *pat, int ms)
{ char t[200]; snprintf(t, sizeof t, "grep -q -E -- \"%s\" /dev/shm/extendrr/extendrr.log", pat); for (; ms > 0; ms -= 100) { if (!system(t)) return 1; usleep(100000); } return 0; }
static int bars_mode(const char *mode)
{
    static const uint32_t WORDS[][2] = { { 0x1f7084, 0xe521600c }, { 0x1f708c, 0xe59d3064 }, { 0x1f70a8, 0xe5843044 }, { 0x1f70e4, 0xedd48a06 }, { 0x1f70ec, 0xed948a0e },
        { 0x1f797c, 0xe597300c }, { 0x1f78f8, 0xe596302c }, { 0x1f7970, 0xe5953064 }, { 0x1f78ec, 0xe5953120 }, { 0x1f7900, 0xe3530f43 },
        { 0x1f7420, 0xe59400b8 }, { 0x1f7428, 0xeafffdb0 }, { 0x1f4aec, 0xe30e9e14 }, { 0x1f4af0, 0xe3409002 }, { 0x1f4b08, 0xe7986009 }, { 0x1f4b0c, 0xe7d66002 },
        { 0x1f6af0, 0xe28dd084 }, { 0x1f6af4, 0xe8bd8ff0 },                                                        /* add sp, #132; pop {r4-r11, pc} */
        { 0x1f6b00, 0xe92d4ff0 }, { 0x1f6b04, 0xe24dd084 }, { 0x1f6b08, 0xe30a4e70 }, { 0x1f6b0c, 0xe3404171 },    /* push; sub sp; r4 = 0x171ae70 */
        { 0x1f6b10, 0xe58d0064 }, { 0x1f6b14, 0xea000241 } };                                                      /* str r0, [sp, #0x64]; b 0x1f7420 */
    static uint8_t page[2][4096];
    static const uint32_t PAGES[] = { 0x1f4000, 0x1f6000, 0x1f7000, 0x156000, 0x171a000, 0x171b000, 0x1e6f000 };
    int off = !strcmp(mode, "bars_off"), refused = !strcmp(mode, "bars_refused");
    fails = 0;
    for (unsigned i = 0; i < sizeof PAGES / sizeof *PAGES; i++) map_page(PAGES[i]);
    for (unsigned i = 0; i < sizeof WORDS / sizeof *WORDS; i++) W32(WORDS[i][0]) = WORDS[i][1];
    W32(0x1f7424) = 0xeb000000u | (((0x1565e8 - 0x1f7424 - 8) >> 2) & 0xffffff);
    stub(0x1565e8, bn_unlock);
    if (refused) W32(0x1f70a8) = 0xe5843048;
    __builtin___clear_cache((char *)0x1f4000, (char *)0x1f8000); __builtin___clear_cache((char *)0x156000, (char *)0x157000);
    for (int d = 0; d < 2; d++) {
        float zoom = d ? 2 : 1;
        for (int i = 20, k = 0; i < 9000; i += 75, k++) bn_beat[d][i] = (uint8_t)(k % 4 + 1);
        bn_rec[d][0] = 9000; bn_rec[d][0x2ee14 / 4] = (uint32_t)(uintptr_t)bn_beat[d]; bn_own[d] = (uint32_t)(uintptr_t)bn_rec[d];
        W32(0x171ae70 + d * 32 + 4) = (uint32_t)(uintptr_t)&bn_own[d]; W32(0x171ae70 + d * 32 + 0xc) = 1000; memcpy((void *)(uintptr_t)(0x171ae70 + d * 32 + 0x18), &zoom, 4);
    }
    W32(0x171ae70 + 0x44) = (uint32_t)(uintptr_t)bn_px; W32(0x171ae70 + 0xb8) = 0x1234;
    memcpy(page[0], (void *)0x1f7000, 4096); memcpy(page[1], (void *)0x1f6000, 4096);
    SETCFG(off || refused ? off ? "splash = off\n" : "splash = off\nbar_numbers = on\n" : "splash = off\nbar_numbers = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    if (off || refused) {
        usleep(900000);
        MCHECK(refused ? BNLOG("BARS_REFUSED 0x1f70a8 holds e5843048, expected e5843044") : !BNLOG("BARS"), refused ? "BN1 a word that is not stock: refused, with its address" : "BN1 no setting: nothing said");
        MCHECK(!memcmp(page[0], (void *)0x1f7000, 4096) && !memcmp(page[1], (void *)0x1f6000, 4096), "BN2 the player's code is as it was");
        MCHECK(bn_frame(bn_px) == 77 && bn_lit == 0 && bn_unlocks == 1, "BN3 its screen draws on without us");
        printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS"); return fails != 0;
    }
    MCHECK(bn_wait("BARS on", 3000), "BN1 on");
    MCHECK(bn_frame(bn_px) == 77 && bn_unlocks == 1 && bn_win == (void *)0x1234, "BN2 the player's unlock runs once, with its window, and its answer comes back");
    MCHECK(bn_lit > 300, "BN3 numbers and lines were in the picture before it was unlocked");
    int a = 0, b = 0, c = 0;
    for (int i = 0; i < 536 * 268; i++) if (bn_px[i]) { int y = i / 536; if (y < 117) a++; else if (y >= 136 && y < 253) b++; else c++; }
    MCHECK(a > 100 && b > 100 && !c, "BN4 both decks, each in its own rows");
    /* deck 1: position 1000, playhead 268: column c shows entry c + 732; the first bar of the track is at 20, then every 300: 920 is column 188 */
    MCHECK(bn_px[60 * 536 + 188] && !bn_px[60 * 536 + 187] && !bn_px[60 * 536 + 189] && bn_px[60 * 536 + 488], "BN5 the line is where the player's beat table says");
    mprotect((void *)0x1f7000, 4096, PROT_READ | PROT_WRITE | PROT_EXEC);    /* the hook left the page read-only, as on the player */
    W32(0x1f7900) = 0xe3530090; bn_frame(bn_px);                             /* Playhead LEFT: cmp r3, #144 */
    MCHECK(bn_px[60 * 536 + 64] && !bn_px[60 * 536 + 188], "BN6 it follows the playhead's column");
    W32(0x1f7900) = 0xe3530f43; W32(0x1e6fe9c) = 3; W32(0x171ae70 + 0xc) = 100; bn_frame(bn_px);
    MCHECK(bn_px[60 * 536 + 388] && !bn_px[60 * 536 + 387], "BN7 and the time before the start of the track");
    W32(0x1e6fe9c) = 0; W32(0x171ae70 + 0xc) = 1000; bn_frame(NULL);
    MCHECK(bn_lit == 0 && bn_unlocks == 4, "BN8 the player got no picture: nothing is drawn, the unlock still runs");
    bn_rec[0][0] = 0; bn_rec[1][0x2ee14 / 4] = 0; bn_frame(bn_px);
    MCHECK(bn_lit == 0, "BN9 no track, or one without its beats: nothing is drawn");
    bn_rec[0][0] = 9000; bn_rec[1][0x2ee14 / 4] = (uint32_t)(uintptr_t)bn_beat[1];
    SETCFG("splash = off\nbar_numbers = off\n");
    MCHECK(bn_wait("BARS off", 4000) && bn_frame(bn_px) == 77 && bn_lit == 0, "BN10 off again while it runs: the player's own picture");
    SETCFG("splash = off\nbar_numbers = on\n#\n"); usleep(1500000); bn_frame(bn_px);
    MCHECK(bn_lit > 300 && !BNLOG("BARS_REFUSED"), "BN11 and on");
    printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS");
    return fails != 0;
}
