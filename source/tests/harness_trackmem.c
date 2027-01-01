/* harness_trackmem.c -- ExtendRR bench: harness modes `trackmem` and `trackmem_refused` (src/mods/trackmem), through the real menu
 * with the player's keys. The power that goes in the middle of a save: tests/host_trackmem_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define TK_DIR "/dev/shm/tk_media/usb1/sda"
#define TK_REC(d) ((volatile uint8_t *)(uintptr_t)(0x1e291a4 + 0x1610 + (d) * 0x5c))
static void tk_load(int d, uint32_t id) { *(volatile uint32_t *)(TK_REC(d) + 12) = id; TK_REC(d)[9] = 2; *(volatile uint32_t *)TK_REC(d) = id ? 18 : 1; }
static int tk_log(const char *what, int ms) { char c[200]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", what); for (; ms > 0; ms -= 100) { if (!system(c)) return 1; usleep(100000); } return 0; }
static int trackmem_mode(const char *mode)
{
    int refused = !strcmp(mode, "trackmem_refused"); uint32_t s;
    fails = 0;
    cv_stock();                                                          /* the player's messages: without them `warnings` refuses, and the notes have no place */
    map_page(0x1e2a000); tk_load(0, 0); tk_load(1, 0);
    system("rm -rf /dev/shm/tk_media; mkdir -p " TK_DIR "/PIONEER/rekordbox; echo 'rrfx = on' > " TK_DIR "/ExtendRR.txt");
    make_pdb(TK_DIR "/PIONEER/rekordbox/export.pdb");
    system("cd /dev/shm/tk_media && find . -type f | xargs md5sum > /dev/shm/tk_sum");
    SETCFG(refused ? "rrfx = on\nsplash = off\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/tk_media\n"
                   : "rrfx = on\nsplash = off\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/tk_media\nwarnings = on\ntrack_memory = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(3000000);
    MCHECK(LI_LOG("CORE_READY") && LI_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    MCHECK(!LI_LOG("TRACKMEM"), "TK1 no song: it does not look at the stick");
    if (refused) {
        tk_load(0, 101); usleep(1500000); MCHECK(!LI_LOG("TRACKMEM"), "TKR1 off: a song loads and nothing is read");
        MCHECK(mk_open() && mk_row("More", "Track Memory"), "TKR2 the row is there"); mk_press(0x4206); MCHECK(!strcmp(mr.page, "Track Memory") && !strcmp(mr.row, "off") && !LI_LOG("TRACKMEM"), "TKR3 the page says that it is off");
        s = li_sum(); li_press(0x4206); MCHECK(li_until(s, 2000) != s && tk_log("TRACKMEM read: ok", 5000), "TKR4 PUSH: on, and now the stick is read"); mk_press(0x4207); mk_shut();
        MCHECK(!system("cd /dev/shm/tk_media && md5sum -c /dev/shm/tk_sum > /dev/null && [ $(find . -type f | wc -l) = 2 ]"), "TKR5 and nothing is written");
        goto done;
    }
    tk_load(0, 101); MCHECK(tk_log("TRACKMEM read: ok \\(1\\), 0 songs", 5000) && LI_LOG("TRACKMEM_CPU worker: "), "TK2 the first song: read once, at the lowest place; there is no file yet");
    MCHECK(mk_open() && mk_row("More", "Track Memory"), "TK3 a row"); mk_press(0x4206); MCHECK(!strcmp(mr.page, "Track Memory") && !strncmp(mr.row, "Song", 4), "TK4 PUSH: the page");
    mk_turn(1); mk_turn(1); s = li_sum(); int n = li_press(0x4206); for (int i = 0; i < 4; i++) mk_turn(1); n += li_press(0x4206); MCHECK(!n && li_until(s, 2000) != s, "TK5 Rating: PUSH, turn, PUSH, and none of it is the player's");
    MCHECK(!system("cd /dev/shm/tk_media && md5sum -c /dev/shm/tk_sum > /dev/null && [ $(find . -type f | wc -l) = 2 ]"), "TK6 nothing is written until Save");
    mk_turn(-1); li_press(0x4206); MCHECK(tk_log("TRACKMEM saved: ok \\(0\\), 1 songs", 5000), "TK7 Save");
    MCHECK(!system("grep -q 'stars 4' " TK_DIR "/ExtendRR_NOTES.txt && cd /dev/shm/tk_media && md5sum -c /dev/shm/tk_sum > /dev/null && [ $(find . -type f | wc -l) = 3 ]"), "TK8 one file of ours, and rekordbox's are as they were");
    mk_turn(1); li_press(0x4206); mk_turn(-1); li_press(0x4206); mk_turn(-1); li_press(0x4206); MCHECK(tk_log("TRACKMEM saved: ok \\(0\\), 1 songs", 3000), "TK9 saved again"); usleep(1500000);
    MCHECK(!system("grep -q 'stars 3' " TK_DIR "/ExtendRR_NOTES.txt && grep -q 'stars 4' " TK_DIR "/ExtendRR_NOTES.old && [ $(find /dev/shm/tk_media -type f | wc -l) = 4 ]"), "TK10 the one before is kept, and no temporary file");
    mk_press(0x4207); MCHECK(mr.open && !strcmp(mr.row, "Track Memory"), "TK11 BACK: all is saved, so it does not ask"); mk_shut();
    { int open_ = 0; char p[80], b[300]; struct dirent *e; DIR *d = opendir("/proc/self/fd"); while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/fd/%.12s", e->d_name); ssize_t k = readlink(p, b, sizeof b - 1); if (k > 0) { b[k] = 0; open_ += strstr(b, "ExtendRR_NOTES") != NULL || !strcmp(b, TK_DIR); } } if (d) closedir(d);
      MCHECK(!open_, "TK12 no file and no folder of the stick stays open"); }
    tk_load(0, 0); usleep(600000); tk_load(0, 101); MCHECK(!LI_LOG("TRACKMEM shows") && tk_log("TRACKMEM shows the notes of deck 1", 3000), "TK13 the song loads again: its notes show");
    SETKEY("warnings", "off"); usleep(700000); tk_load(0, 0); usleep(600000); tk_load(0, 101); MCHECK(tk_log("TRACKMEM the notes do not show: warnings = off", 3000), "TK14 warnings = off: they do not show, and the log says why");
done:
    system("grep -E 'TRACKMEM' /dev/shm/extendrr/extendrr.log | cut -c1-200 | head -8; rm -rf /dev/shm/tk_media /dev/shm/tk_sum");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
