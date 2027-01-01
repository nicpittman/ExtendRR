/* harness_mtlight.c -- ExtendRR bench: harness mode `mtlight_refused`: Light Master Tempo where the player's Master Tempo is not the known one.
 * Included by harness.c. The player's own functions are not in this repository, so here they are always other ones. The library itself on ARM: its
 * setting, its first look at the program, and that not a word of that program is changed. What it does with the known program: host test
 * mtlight, and the comparison with the player's own engine, which is kept outside.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int mtlight_mode(void)
{
    static const struct { uint32_t site, callee; } C[] = { MTL_CALLS }; static uint32_t was[2][1024]; int fails = 0;
    up_page(0x95000); for (uint32_t a = 0xb2000; a <= 0xb7000; a += 4096) up_page(a);
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i].site) = 0xeb000000u | (((C[i].callee - C[i].site - 8) >> 2) & 0xffffffu);
    memcpy(was[0], (void *)0x95000, 4096); memcpy(was[1], (void *)0xb2000, 4096);
#define ML(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1200000); MCHECK(ML("CORE_READY") && !ML("MTLIGHT"), "ML1 as delivered: it does not look at anything");
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmtlight = on\n"); usleep(1500000);
    MCHECK(ML("MTLIGHT 0xb4fec is not what was expected") && ML("MTLIGHT off until power off: another program"), "ML2 on, with another program: refused, and the log says why");
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmtlight = off\n"); usleep(900000); SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmtlight = on\n"); usleep(1500000);
    MCHECK(system("[ $(grep -c 'MTLIGHT off until' /dev/shm/extendrr/extendrr.log) = 1 ]") == 0, "ML3 off and on again: it stays off, and does not ask twice");
    MCHECK(!memcmp(was[0], (void *)0x95000, 4096) && !memcmp(was[1], (void *)0xb2000, 4096), "ML4 not a word of the player's Master Tempo is changed");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
