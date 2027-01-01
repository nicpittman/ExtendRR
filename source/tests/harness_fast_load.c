/* harness_fast_load.c -- ExtendRR bench: harness modes `fast_load` and `fast_load_refused` (src/mods/fast_load).
 * Included by harness.c. The four places of the player's reader stand at their own addresses with the known words around them (rr108.h FL_CODE), the
 * reader in r4 as there, and the player's way to nanosleep leads to fld_sleep(), which only counts. The words between are the bench's own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int fld_slept, fld_wrong; static const uint32_t FLD_AT[] = { FL_SITES };
static int fld_sleep(const void *ts, void *rem) { fld_slept++; if (ts != (const void *)0x4b5fd8 || rem) fld_wrong++; return 0; }
static uint32_t fld_piece(uint32_t site, uint32_t reader)          /* one piece: from the word before the call to the one after it. -> what the player has in r0 then: its reader */
{
    register uint32_t r0 __asm__("r0") = 0x4b5fd8, r1 __asm__("r1") = 0, r4 __asm__("r4") = reader; const uint32_t from = site - 4;
    __asm__ volatile("blx %3" : "+r"(r0), "+r"(r1), "+r"(r4) : "r"(from) : "r2", "r3", "r5", "ip", "lr", "cc", "memory");
    if (r4 != reader) fld_wrong++;
    return r0;
}
static int fld_run(uint32_t reader, int n) { fld_slept = 0; for (int i = 0; i < n; i++) if (fld_piece(FLD_AT[i & 3], reader) != reader) fld_wrong++; return fld_slept; }
static int fast_load_mode(int refused)
{
    static const struct { uint32_t at, w; } C[] = { FL_CODE }; static uint8_t pl[2][0x1000] __attribute__((aligned(8))); static uint32_t rd[2][64], pe[16], list[2], was[2][1024]; int fails = 0;
    static const uint32_t PAGE[] = { 0xe000, 0x3a000, 0x3b000, 0x88000, 0x4b5000, PE_CELL & ~0xfffu }; const char *const ON = "rrfx = on\nbrowse = off\nsplash = off\nfast_load = on\n", *const OFF = "rrfx = on\nbrowse = off\nsplash = off\n";
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) up_page(PAGE[i]);
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i].at) = C[i].w;
    for (int i = 0; i < 4; i++) { W32(FLD_AT[i] - 4) = 0xe1a0500e; W32(FLD_AT[i] + 8) = 0xe12fff15; }          /* mov r5, lr ... bx r5 */
    W32(0x4b5924) = (uint32_t)(uintptr_t)fld_sleep;                                                          /* where FL_SLEEP_FN goes */
    for (int d = 0; d < 2; d++) { list[d] = (uint32_t)(uintptr_t)pl[d]; W32(pl[d]) = PLE_VTBL; W32(pl[d] + PLAYER_PCMREADER) = (uint32_t)(uintptr_t)rd[d]; rd[d][0] = PCMR_VPTR; rd[d][PCMR_AHEAD / 4] = 768000; }
    W32((char *)pe + PE_PLAYERS) = (uint32_t)(uintptr_t)list; W32((char *)pe + PE_PLAYERS + 4) = (uint32_t)(uintptr_t)(list + 2); W32(PE_CELL) = (uint32_t)(uintptr_t)pe;
    if (refused) W32(0x3ad34) ^= 1;                    /* one of them that fld_piece() does not run */
    __builtin___clear_cache((char *)0x3a000, (char *)0x3c000); __builtin___clear_cache((char *)0xe000, (char *)0xf000);
    memcpy(was[0], (void *)0x3a000, 4096); memcpy(was[1], (void *)0xe000, 4096);
    const uint32_t R0 = (uint32_t)(uintptr_t)rd[0], R1 = (uint32_t)(uintptr_t)rd[1];
#define FLD(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define FLD_SAME() (!memcmp(was[0], (void *)0x3a000, 4096) && !memcmp(was[1], (void *)0xe000, 4096))
    SETCFG(OFF);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1500000); pl[0][SS_PL_LOADING] = 1;
    MCHECK(FLD("CORE_READY") && !FLD("FASTLOAD ready") && FLD_SAME() && fld_run(R0, 400) == 400, "FL1 as delivered: not one word is changed, and a load has every pause");
    SETCFG(ON); usleep(1800000);
    if (refused) {
        MCHECK(FLD("FASTLOAD_REFUSED 0x3ad34 holds") && FLD_SAME(), "FL2 one word that is not the known one: refused, the log says which, nothing is changed");
        MCHECK(fld_run(R0, 400) == 400 && !fld_wrong, "FL3 and a load has every pause");
    } else {
        MCHECK(FLD("FASTLOAD on: ") && !FLD("FASTLOAD_REFUSED") && !FLD_SAME(), "FL2 on while it runs: the known program, it starts");
        int n = fld_run(R0, 400); MCHECK(n == 100 && !fld_wrong, "FL3 deck 1 loads: one pause in four at the four places, and the player has its reader and its stack as before"); printf("INFO %d pauses in 400 pieces, wrong %d\n", n, fld_wrong);
        MCHECK(fld_run(R1, 400) == 400, "FL4 deck 2 does not load: every pause"); MCHECK(fld_run(0x1234, 400) == 400, "FL4 nor any other reader");
        pl[0][SS_PL_LOADING] = 0; pl[0][SS_PL_LOADED] = pl[0][SS_PL_PLAY] = 1; MCHECK(fld_run(R0, 400) == 400, "FL5 loaded, and it plays: every pause"); usleep(700000); MCHECK(FLD("FASTLOAD deck 1: 400 pieces while it loaded, 300 pauses left out, 0 kept"), "FL6 one line says what was done");
        pl[1][SS_PL_LOADING] = 1; MCHECK(fld_run(R1, 400) == 100, "FL7 deck 2 loads beside it"); rd[0][PCMR_AHEAD / 4] = 200000; MCHECK(fld_run(R1, 400) == 400, "FL8 deck 1 plays with less than 5 s ahead: the load has every pause");
        rd[0][PCMR_AHEAD / 4] = 768000; SETCFG(OFF); usleep(1800000); MCHECK(FLD("FASTLOAD off: ") && fld_run(R1, 400) == 400 && !fld_wrong, "FL9 off again while it runs: every pause, from the next one on");
    }
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
