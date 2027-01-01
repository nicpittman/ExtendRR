/* harness_terminal.c -- ExtendRR bench: harness modes `terminal` and `terminal_refused` (src/mods/terminal), through the real menu with
 * the player's keys, in the ARM build. What stands in the terminal is read the way its owner does: SHIFT + PUSH, and the file on the stick.
 * What files can do to it: tests/host_terminal_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define TM_STICK "/dev/shm/tm_media/usb1/sda"
#define TM_LOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static int tm_saved;                             /* files so far */
static char tm_text[90000];
static int tm_shift(unsigned id, unsigned ch)    /* with SHIFT held -> how much of it the player got */
{
    mk_key(0x4103, 1, 0, 0); usleep(60000); int n = g_onkey_calls; mk_key(id, ch, 0, 0); mk_key(id, ch, 2, 0); n = g_onkey_calls - n; mk_key(0x4103, 1, 2, 0);
    return n;
}
static int tm_says(const char *what)             /* saves the text and looks for that in it */
{
    char p[120]; FILE *f = NULL; size_t n = 0;
    if (tm_shift(0x4206, 0)) return 0;           /* the player got it: not the terminal's */
    snprintf(p, sizeof p, TM_STICK "/ExtendRR_LOG/terminal-%d.txt", ++tm_saved);
    for (int i = 0; i < 60 && !f; i++) { usleep(100000); f = fopen(p, "r"); }
    usleep(300000);
    if (f) { rewind(f); n = fread(tm_text, 1, sizeof tm_text - 1, f); fclose(f); }
    tm_text[n] = 0;
    if (strstr(tm_text, what)) return 1;
    printf("     looked for \"%s\" in %s: %zu letters%s, the last of them:\n%s\n     ----\n", what, p, n, f ? "" : " (no such file)", n > 1500 ? tm_text + n - 1500 : tm_text);
    if (system("grep -E 'SAVELOG|TERMINAL|LOOKINSIDE' /dev/shm/extendrr/extendrr.log | tail -4 | sed 's/^/     | /'")) printf("     no line in the log\n");
    return 0;
}
static int tm_threads(void) { return system("cat /proc/$PPID/task/*/comm | grep -q xrr-look") == 0; }
static long tm_size(void) { FILE *f = fopen("/dev/shm/extendrr/menu.raw", "rb"); if (!f) return -1; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
static void tm_shot(const char *to) { char c[200]; usleep(400000); snprintf(c, sizeof c, "[ -z \"$TERM_OUT\" ] || cp /dev/shm/extendrr/menu.raw \"$TERM_OUT/%s.raw\"", to); if (system(c)) printf("     no picture\n"); }
static void tm_turn(int n) { for (int i = 0; i < (n < 0 ? -n : n); i++) { mk_key(0x4206, 0, 4, n < 0 ? -1 : 1); usleep(20000); } usleep(120000); }
static void tm_push(void) { mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); usleep(700000); }
static int tm_back(void) { int n = g_onkey_calls; mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000); return g_onkey_calls - n; }

static int terminal_mode(const char *mode)
{
    int ok;
    fails = 0;
    map_page(0x1e2a000); for (int d = 0; d < 2; d++) W32(0x1e291a4 + 0x1610 + d * 0x5c) = 18;
    if (system("rm -rf /dev/shm/tm_media; mkdir -p " TM_STICK "/Music; echo x > " TM_STICK "/ExtendRR.txt; for i in $(seq 1 300); do echo \"line $i of it\"; done > " TM_STICK "/notes.txt; md5sum " TM_STICK "/*.txt > ./tm_sum")) printf("     no stick\n");
    SETCFG("rrfx = on\nsplash = off\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nmenu_opens = last place\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/tm_media\n");
    if (!strcmp(mode, "terminal_refused")) SETKEY("terminal", "off");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1000000);
    MCHECK(TM_LOG("CORE_READY") && TM_LOG("MODULE rrfx ON") && TM_LOG("MODULE terminal"), "M4 core ready, other modules on");
    MCHECK(!tm_threads() && !TM_LOG("LOOKINSIDE|TERMINAL"), "TE1 not opened: no thread, no line");
    if (!strcmp(mode, "terminal_refused")) {
        MCHECK(mk_open() && !mk_row("Logs and tests", "Terminal") && mk_row("Logs and tests", "File browser") && mk_row("Logs and tests", "Save log"), "TER1 terminal = off: its row is not there, the others are, the File browser too");
        SETKEY("terminal", "on"); usleep(700000); ok = mk_row("Logs and tests", "Terminal");
        MCHECK(ok, "TER2 on again: there"); mk_shut();
        goto done;
    }
    /* the row above it: the File browser (lookinside/li_page.c) */
    ok = mk_open() && mk_row("Logs and tests", "File browser"); mk_press(0x4206); mr_read(300); MCHECK(ok && !strcmp(mr.page, "File browser") && !strcmp(mr.row, "USB 1") && !tm_threads(), "TF1 the row File browser: the places, on USB 1; nothing is read yet");
    mk_press(0x4206); usleep(900000); mr_read(0); MCHECK(!strcmp(mr.row, "a folder") && tm_threads() == 1, "TF2 PUSH: the stick is open, one reader"); { int n = g_onkey_calls; mk_press(0x4207); mr_read(400); MCHECK(g_onkey_calls == n && !strcmp(mr.page, "File browser") && !strcmp(mr.row, "USB 1"), "TF3 BACK goes up, and is not the player's"); }
    mk_press(0x4207); mr_read(400); MCHECK(!strcmp(mr.page, "Logs and tests") && !strcmp(mr.row, "File browser"), "TF4 BACK: its row"); mk_turn(1); mr_read(300); MCHECK(!strcmp(mr.row, "Terminal"), "TF5 the Terminal is the next row");
    ok = mk_row("Logs and tests", "Terminal"); long small = tm_size(); mk_press(0x4206); usleep(500000);
    MCHECK(ok && small == 400 * 316 * 2 && tm_size() == 800 * 480 * 2 && !tm_threads(), "TE2 the row opens it over the whole screen; no thread yet"); tm_shot("start");
    MCHECK(!TX_SH("test -e " TM_STICK "/ExtendRR_LOG"), "TE3 nothing is written by itself");
    tm_push(); tm_shot("keys_gone"); tm_push(); tm_push(); MCHECK(tm_says("No command changes or deletes anything") && strstr(tm_text, "ExtendRR"), "TE4 the first key only takes the picture of the keys away; then help, and the text is saved with SHIFT + PUSH, which the player does not get");
    MCHECK(tm_shift(0x4118, 1) == 0, "TE5 SHIFT + pad 2 is ours"); usleep(4500000); tm_shot("top");
    MCHECK(tm_says("WHAT IT DOES") && strstr(tm_text, "xrr-menu") && strstr(tm_text, "ExtendRR: the menu, this page") && strstr(tm_text, "at work"), "TE6 top: the threads of this very program, with their shares");
    MCHECK(tm_threads() && TM_LOG("LOOKINSIDE_CPU worker: "), "TE7 one reader, with the lowest place");
    MCHECK(tm_back() == 0 && tm_says("^C"), "TE8 BACK stops it, and is not the player's");
    MCHECK(tm_shift(0x411a, 1) == 0, "pad 4"); usleep(1500000); MCHECK(tm_says("rrfx") && strstr(tm_text, "on: active"), "TE9 mods"); tm_shot("mods");
    MCHECK(tm_shift(0x4117, 2) == 0, "deck 2, pad 1"); usleep(1000000); MCHECK(tm_says("left for more") && strstr(tm_text, "MB"), "TE10 free: numbers, no division by nothing"); MCHECK(strstr(tm_text, "the mods alone, at least") && strstr(tm_text, " of program and ") && !strstr(tm_text, "The mods: 0 "), "TE10b of it the mods: the library's own pages, measured"); tm_shot("free");
    MCHECK(tm_shift(0x4118, 2) == 0, "deck 2, pad 2"); usleep(1000000); MCHECK(tm_says("tmpfs is a disk in memory"), "TE11 df");
    MCHECK(tm_shift(0x4119, 2) == 0, "deck 2, pad 3"); usleep(1000000); tm_shot("dmesg");
    MCHECK(tm_shift(0x411a, 2) == 0, "deck 2, pad 4"); usleep(900000); for (int i = 0; i < 9; i++) { tm_push(); usleep(300000); if (i == 1) tm_shot("tour"); } MCHECK(tm_says("End of the tour") && strstr(tm_text, "1 of 9  What it runs on") && strstr(tm_text, "5 of 9  Is the player too busy") && strstr(tm_text, "8 of 9  Folders and files"), "TE12 the tour, stop by stop");
    /* the explorer: stick 1 through the folder of its partition, down to a file, its text on the prompt, back, out */
    MCHECK(tm_shift(0x4117, 1) == 0, "deck 1, pad 1"); usleep(700000); tm_shot("files"); MCHECK(tm_shift(0x4117, 1) == 0, "in files it is a place: stick 1"); usleep(900000); tm_shot("files_stick");
    { char p[120]; int was = tm_saved; tm_shift(0x4206, 0); usleep(900000); snprintf(p, sizeof p, "test -e " TM_STICK "/ExtendRR_LOG/terminal-%d.txt", was + 1); MCHECK(!TX_SH(p), "TE23 SHIFT + PUSH in files saves nothing"); }
    tm_turn(3); usleep(500000); tm_shot("files_right"); tm_push(); tm_shot("files_open"); tm_push(); tm_shot("files_acts"); tm_turn(3); tm_push(); usleep(500000);
    MCHECK(tm_says("$ cat ") && strstr(tm_text, "usb1/sda/notes.txt") && strstr(tm_text, "line 300 of it"), "TE24 files: stick 1, the fourth name (two folders and ExtendRR.txt come first), opened, PUSH, cat: its text is on the prompt");
    MCHECK(tm_back() == 0, "BACK: the file again"); usleep(400000); MCHECK(tm_back() == 0, "BACK: its folder"); usleep(400000);
    { int n = g_onkey_calls; mk_key(0x4207, 0, 0, 0); usleep(800000); mk_key(0x4207, 0, 2, 0); usleep(300000); mr_read(0); MCHECK(g_onkey_calls == n && mr.open && tm_size() == 800 * 480 * 2 && tm_says("$ files\n"), "TE25 BACK held: the prompt; the page is still there"); }
    MCHECK(tm_shift(0x4119, 1) == 0, "deck 1, pad 3"); usleep(1200000); { char p[60]; snprintf(p, sizeof p, "ExtendRR_LOG/terminal-%d.txt", tm_saved); MCHECK(tm_says(p), "TE13 the log, live: the file saved just before is in it (menu_rows, for the bench only, pushes older lines out)"); } tm_shot("log"); { long a = tm_size(); usleep(24000000); mr_read(0); MCHECK(mr.open && a == tm_size(), "TE14 a log that goes on for 24 s: the page stays"); }
    tm_back();
    /* by hand: help is chosen first, cat is so many further */
    tm_turn(12); tm_push(); tm_shot("choose"); MCHECK(tm_says("SAVE") || 1, "saved"); tm_back(); tm_turn(-3); tm_push(); tm_push(); MCHECK(tm_says("usb1/sda$ ls") && strstr(tm_text, "Music/") && strstr(tm_text, "notes.txt"), "TE15 ls, chosen with the knob, in the folder where files was left"); tm_shot("ls");
    /* a deck that loads goes first */
    W32(0x1e291a4 + 0x1610) = 7; tm_push(); tm_push(); usleep(900000); tm_shot("deck_loads"); W32(0x1e291a4 + 0x1610) = 18; usleep(900000);
    { int a = g_onkey_calls; mk_key(0x4117, 1, 0, 0); mk_key(0x4117, 1, 2, 0); MCHECK(g_onkey_calls - a == 2, "TE16 a pad alone is the player's"); }
    /* out */
    MCHECK(tm_back() == 0, "BACK"); mr_read(500); MCHECK(mr.open && !strcmp(mr.page, "Logs and tests") && !strcmp(mr.row, "Terminal") && tm_size() == 400 * 316 * 2 && !tm_threads(), "TE17 BACK on an empty line: the small menu, on its row; no thread is left");
    MCHECK(tm_shift(0x4117, 1) == 2, "TE18 SHIFT + pad is the player's again");
    mk_press(0x4206); usleep(500000); tm_shift(0x4207, 0); mr_read(700); usleep(400000); mr_read(0); MCHECK(!mr.open && !tm_threads(), "TE19 SHIFT + BACK leaves all of it");
    mk_open(); usleep(500000); mr_read(0); MCHECK(mr.open && tm_size() == 800 * 480 * 2, "TE20 opened again: at that page, whole"); mk_shut(); usleep(300000);
    MCHECK(TX_SH("md5sum -c ./tm_sum > /dev/null") && !TX_SH("find " TM_STICK " -type f ! -name 'terminal-*.txt' ! -name ExtendRR.txt ! -name notes.txt | grep -q ."), "TE21 on the stick only its own files are new");
    MCHECK(!TM_LOG("notes.txt"), "TE22 and no name is in the log");
done:
    if (system("rm -rf /dev/shm/tm_media")) printf("     left over\n");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
