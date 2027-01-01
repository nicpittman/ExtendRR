/* harness_preflight.c -- ExtendRR bench: harness modes `preflight` and `preflight_refused` (src/mods/preflight), through the real
 * menu with the player's keys, over the bench library. What it finds in which file: tests/host_preflight_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define PF_DIR "/dev/shm/pf_media/usb1/sda"
#define PF_REC(d) W32(0x1e291a4 + 0x1610 + (d) * 0x5c)
static int pf_threads(void)
{
    int n = 0; char p[80], b[40]; struct dirent *e; DIR *d = opendir("/proc/self/task");
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && !strncmp(b, "xrr-preflight", 13)) n++; fclose(f); }
    if (d) closedir(d);
    return n;
}
static int pf_until(int threads, int ms) { while (pf_threads() != threads && (ms -= 50) > 0) usleep(50000); return pf_threads() == threads; }
static int preflight_mode(const char *mode)
{
    int refused = !strcmp(mode, "preflight_refused"); uint32_t first, s; char cfg[400];
    fails = 0;
    map_page(0x1e2a000); for (int d = 0; d < 2; d++) PF_REC(d) = 1;
    system("rm -rf /dev/shm/pf_media; mkdir -p " PF_DIR "/PIONEER/rekordbox " PF_DIR "/Contents; head -c 200000 /dev/zero > '" PF_DIR "/Contents/Alpha Night.mp3'");
    make_pdb(PF_DIR "/PIONEER/rekordbox/export.pdb");
    { uint8_t h[44] = "RIFF"; memcpy(h + 8, "WAVEfmt ", 8); p32(h, 4, 17463636); p32(h, 16, 16); p16(h, 20, 1); p16(h, 22, 2); p32(h, 24, 44100); p32(h, 28, 176400); p16(h, 32, 4); p16(h, 34, 16); memcpy(h + 36, "data", 4); p32(h, 40, 17463600);      /* 99 s, and half of them there */
      FILE *f = fopen(PF_DIR "/Contents/beta.wav", "wb"); if (!f) return 2; fwrite(h, 1, 44, f); fclose(f); system("head -c 8731800 /dev/zero >> " PF_DIR "/Contents/beta.wav; ls -lRn --time-style=full-iso /dev/shm/pf_media > /dev/shm/pf_before"); }
    snprintf(cfg, sizeof cfg, "rrfx = on\nsplash = off\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nmenu_opens = last place\nbrowse = %s\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/pf_media\n", refused ? "off" : "on");
    SETCFG(cfg);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(3000000);
    MCHECK(LI_LOG("CORE_READY") && LI_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    MCHECK(mk_open() && mk_row("More", "Set Preflight") && !pf_threads() && !LI_LOG("PREFLIGHT"), "PF1 a row; until it is asked no thread and no line");
    mk_press(0x4206); s = li_sum(); MCHECK(!strcmp(mr.page, "Set Preflight") && s && !strcmp(mr.row, "off"), "PF2 PUSH: the page; it is off as delivered and says so");
    li_press(0x4206); first = li_until(s, 2000); MCHECK(first != s && LI_LOG("PREFLIGHT switched on") && !pf_threads(), "PF2b PUSH: on, and nothing has started yet");
    if (refused) {
        s = first; li_press(0x4206); MCHECK(li_sum() == s && !pf_threads(), "PFR1 the library is not read: nothing to choose, nothing starts");
        mk_press(0x4207); MCHECK(mr.open && !strcmp(mr.row, "Set Preflight"), "PFR2 BACK: the row; the menu goes on"); mk_shut();
        goto done;
    }
    PF_REC(0) = 7; int n = li_press(0x4206); MCHECK(!n && pf_until(1, 2000), "PF3 PUSH: one thread, and the key is not the player's"); usleep(1500000);
    MCHECK(LI_LOG("PREFLIGHT_CPU worker: ") && !LI_LOG("PREFLIGHT USB1"), "PF4 the lowest place; while a deck loads it waits");
    li_press(0x4207); MCHECK(pf_until(0, 2000) && li_sum() == first, "PF5 BACK: stopped at once, the first list again");
    li_press(0x4206); usleep(300000); mk_shut(); MCHECK(!mr.open && pf_until(1, 500), "PF6 the menu closed: it stays"); PF_REC(0) = 1;
    MCHECK(pf_until(0, 20000) && LI_LOG("PREFLIGHT USB1 all: DO NOT USE, 4 of 4 songs, 4 do not play"), "PF7 the deck has loaded: it goes on to its end");
    mk_open(); usleep(500000); MCHECK(!strcmp(mr.page, "Set Preflight") && (s = li_sum()) != first, "PF8 opened again: the result");
    mk_turn(1); MCHECK(li_sum() != s, "PF9 down to the first song"); s = li_sum(); li_press(0x4206); MCHECK(li_until(s, 2000) != s, "PF10 PUSH: what to do"); li_press(0x4207); MCHECK(li_until(0, 500) == s, "PF11 BACK");
    li_press(0x4207); mk_press(0x4207); MCHECK(mr.open && !strcmp(mr.row, "Set Preflight"), "PF12 BACK, BACK: the row"); mk_shut();
    MCHECK(!system("ls -lRn --time-style=full-iso /dev/shm/pf_media | cmp -s - /dev/shm/pf_before"), "PF13 the stick is as it was: every name, size and time");
done:
    system("grep -E 'PREFLIGHT' /dev/shm/extendrr/extendrr.log | cut -c1-200 | head -5; rm -rf /dev/shm/pf_media /dev/shm/pf_before");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
