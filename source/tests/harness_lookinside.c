/* harness_lookinside.c -- ExtendRR bench: harness modes `look_inside` and `look_inside_refused` (src/mods/lookinside), through the
 * real menu with the player's keys. What a file system can do to the reader: tests/host_lookinside_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define LI_DIR "/dev/shm/li_root"
#define LI_LOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static uint32_t li_sum(void)                     /* the menu's picture */
{
    static uint8_t b[400 * 316 * 2 + 16]; uint32_t s = 2166136261u;
    usleep(250000);
    int fd = open("/dev/shm/extendrr/menu.raw", O_RDONLY); ssize_t n = fd < 0 ? 0 : read(fd, b, sizeof b); if (fd >= 0) close(fd);
    for (ssize_t i = 0; i < n; i++) s = (s ^ b[i]) * 16777619u;
    return n > 0 ? s : 0;
}
static uint32_t li_until(uint32_t not_, int ms) { uint32_t s; do s = li_sum(); while (s == not_ && (ms -= 250) > 0); return s; }     /* the next picture that is another one */
static int li_press(unsigned id) { int n = g_onkey_calls; mk_key(id, 0, 0, 0); mk_key(id, 0, 2, 0); return g_onkey_calls - n; }
static int li_threads(int *files)                /* readers that are there; files under LI_DIR that somebody holds open */
{
    int n = 0; char p[80], b[300]; struct dirent *e; DIR *d = opendir("/proc/self/task");
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && !strncmp(b, "xrr-look", 8)) n++; fclose(f); }
    if (d) closedir(d);
    *files = 0; d = opendir("/proc/self/fd");
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/fd/%.12s", e->d_name); ssize_t k = readlink(p, b, sizeof b - 1); if (k > 0) { b[k] = 0; *files += !strncmp(b, LI_DIR, strlen(LI_DIR)); } }
    if (d) closedir(d);
    return n;
}
static int look_inside_mode(const char *mode)
{
    int refused = !strcmp(mode, "look_inside_refused"), files, ok, n; uint32_t start, list, sub, text, page2, s;
    fails = 0;
    map_page(0x1e2a000); for (int d = 0; d < 2; d++) W32(0x1e291a4 + 0x1610 + d * 0x5c) = 18;
    system("rm -rf " LI_DIR " /dev/shm/li_media; mkdir -p " LI_DIR "/etc " LI_DIR "/var; for i in $(seq 1 200); do echo \"line $i of a long text\"; done > " LI_DIR "/etc/secret_name.txt; echo x > " LI_DIR "/zz; mkfifo " LI_DIR "/pipe; ln -s / " LI_DIR "/link; find " LI_DIR " -type f | sort | xargs md5sum > ./li_before; ls -laR " LI_DIR " > ./li_ls");
    if (refused) system("rm -rf " LI_DIR "; echo no folder > " LI_DIR);
    SETCFG("rrfx = on\nsplash = off\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nmenu_opens = last place\nlook_root = " LI_DIR "\nbrowse_media = /dev/shm/li_media\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1000000);
    MCHECK(LI_LOG("CORE_READY") && LI_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    MCHECK(!li_threads(&files) && !LI_LOG("LOOKINSIDE"), "LK1 not opened: no thread, no line");
    ok = mk_open() && mk_row("Tests", "Look inside"); mk_press(0x4206); start = li_sum();
    MCHECK(ok && !strcmp(mr.page, "Look inside") && start && !li_threads(&files), "LK2 the line on Tests opens it; the places alone read nothing");
    for (int i = 0; i < 3; i++) mk_turn(1);
    s = li_sum(); n = li_press(0x4206); list = li_until(s, 4000);
    if (refused) {
        MCHECK(n == 0 && list != s && mr.open, "LKR1 the place cannot be read: a page says so");
        li_press(0x4207); MCHECK(li_until(list, 2000) == s, "LKR2 BACK: the places again"); mk_turn(-1); s = li_sum(); li_press(0x4206); MCHECK(li_until(s, 4000) != s, "LKR3 no sticks either: said so"); li_press(0x4207);
        mk_press(0x4207); MCHECK(mr.open && !strcmp(mr.page, "Tests") && !strcmp(mr.row, "Look inside"), "LKR4 the menu goes on as before");
        ok = mk_row("Effects", "Mic curve") || mk_row("Display", "Splash"); mk_shut(); usleep(300000); MCHECK(ok && !mr.open && !li_threads(&files), "LKR5 other rows work; closed, no thread is left");
        goto done;
    }
    list = li_until(s, 1000); usleep(400000); list = li_sum();      /* not "Reading" */
    MCHECK(n == 0 && list != s && li_threads(&files) == 1 && !files, "LK3 PUSH: the folder; one reader, and no file stays open");
    MCHECK(LI_LOG("LOOKINSIDE_CPU worker: "), "LK4 the reader has the lowest place");
    li_press(0x4206); usleep(500000); sub = li_sum(); li_press(0x4206); usleep(500000); text = li_sum(); mk_turn(1); usleep(300000); page2 = li_sum();
    MCHECK(sub != list && text != sub && page2 != text, "LK5 a folder in it, a text, one line on");
    mk_turn(-1); usleep(200000); MCHECK(li_sum() == text, "LK6 and back to its start: the same picture");
    li_press(0x4207); usleep(500000); ok = li_sum() == sub;      /* with what is in the thing under the cursor, which comes a moment later */
    li_press(0x4207); usleep(500000); MCHECK(ok && li_sum() == list, "LK7 BACK, BACK: up, with the cursor where it was");
    MCHECK(li_press(0x4207) == 0 && li_sum() != list && mr.open, "LK8 the places again; BACK is not the player's");
    /* a deck that loads goes first */
    W32(0x1e291a4 + 0x1610) = 7; s = li_sum(); li_press(0x4206); usleep(1200000); { uint32_t held = li_sum(); W32(0x1e291a4 + 0x1610) = 18; usleep(700000); MCHECK(held != list && held != s && li_sum() == list, "LK9 a deck loads: it waits and says so; then the folder comes"); }
    { int a = g_onkey_calls; mk_key(0x4108, 1, 0, 0); mk_key(0x4108, 1, 2, 0); MCHECK(g_onkey_calls - a == 2, "LK10 a key it does not use is the player's"); usleep(300000); mr_read(0); if (!mr.open) mk_open(); }
    MCHECK(mr.open && !strcmp(mr.page, "Look inside"), "LK11 still there, or opened again where it was left");
    usleep(500000); li_press(0x4206); usleep(500000); li_press(0x4206); usleep(500000); MCHECK(li_sum() == text, "LK11b the text once more"); usleep(24000000); MCHECK((mr_read(0), mr.open), "LK12 somebody reads a page for 24 s: the menu stays");
    /* SHIFT + BACK: out of all of it */
    mr_read(0); mk_key(0x4103, 1, 0, 0); n = li_press(0x4207); mk_key(0x4103, 1, 2, 0); mr_read(700); usleep(400000);
    MCHECK(n == 0 && !mr.open && !li_threads(&files) && !files, "LK13 SHIFT + BACK leaves the menu: no thread and no file is left");
    mk_open(); usleep(500000); MCHECK(mr.open && !strcmp(mr.page, "Look inside") && li_threads(&files) == 1, "LK14 opened again: at that page");
    SETKEY("mods", "off"); usleep(900000); mk_shut(); mk_open(); for (int i = 0; i < 20 && strcmp(mr.page, "MODS"); i++) mr_read(250);
    MCHECK(!strcmp(mr.page, "MODS") && !li_threads(&files), "LK15 All mods off: not there"); mk_shut(); SETKEY("mods", "on"); usleep(700000);
    MCHECK(system("md5sum -c ./li_before > /dev/null && ls -laR " LI_DIR " | cmp -s - ./li_ls") == 0, "LK16 nothing in the folders has changed");
    MCHECK(!LI_LOG("secret_name|li_root/"), "LK17 and no name is in the log");
done:
    system("grep -E 'LOOKINSIDE' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sort | uniq -c | head -5; rm -rf " LI_DIR);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
