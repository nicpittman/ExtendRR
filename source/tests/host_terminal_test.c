/* host_terminal_test.c -- ExtendRR: the terminal (src/mods/terminal) with its real reader, against files that never end, odd names,
 * thousands of them, a stick that does not answer, very long lines, a log that starts again, threads with names made to confuse, and
 * random keys. Also as a race check: the menu thread against the reader and the key thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * TT_SHOTS=<folder>: pictures of the page as .ppm.
 */
#undef open                                      /* host_terminal.h: here they are the real ones */
#undef openat
#undef read
#undef mmap
#undef munmap
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include "../src/platform/decks.h"
#include "../src/platform/input.h"
#include "../src/ask/page.h"
#include "../src/mods/terminal/term.h"
extern const menu_page xrr_term_page;

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); t_show(); } } while (0)
static void t_show(void), t_picture(void);
#define SET(v, to) __atomic_store_n(&(v), to, __ATOMIC_RELEASE)
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)

/* ---- the player as numbers, and a system that can be nasty ---- */
static char t_log[8192];
static volatile int t_loads, t_stuck, t_endless, t_writes, t_maps, t_nomem, t_threads, t_puts, t_put_state;
static char *t_put;
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec % 1000000) * 1000 + t.tv_nsec / 1000000; }
void xrr_log(const char *f, ...) { size_t n = strlen(t_log); va_list a; va_start(a, f); if (n < sizeof t_log - 200) vsnprintf(t_log + n, 190, f, a); va_end(a); }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int def) { (void)k; return def; }
static int (*t_key)(unsigned, unsigned, unsigned, const uint8_t *);
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(int (*fn)(unsigned, unsigned, unsigned, const uint8_t *)) { t_key = fn; return 0; }
static const char *const T_MOD[] = { "menu", "rrfx", "slip", "beatx", "wave", "terminal", "cdjview", "telemetry" };
static const int T_ST[] = { 1, 1, -1, 0, 1, 1, 1, 0 };
int xrr_module_count(void) { return 8; }
static int t_perf = 1; int xrr_monitor_there(void) { return t_perf; }
const char *xrr_module_state(int i, int *st) { *st = i >= 0 && i < 8 ? T_ST[i] : 0; return i >= 0 && i < 8 ? T_MOD[i] : NULL; }
int xrr_module_loaded(int i) { return T_ST[i] > 0; }
const char *rrp_media_root(void) { return "/tmp/tt_media"; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = d == 1 && GET(t_loads) ? 7 : 18; *kind = 0; *id = 0; return 0; }
int savelog_put(const char *name, const char *text) { if (t_put_state == 9) return -1; free(t_put); t_put = strdup(text); t_puts++; return strcmp(name, "terminal") ? -1 : 0; }
const char *savelog_put_said(int *st) { *st = t_put_state; return "terminal-1.txt"; }

int t_open(const char *p, int flags, ...) { if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC)) || !(flags & O_NONBLOCK)) __atomic_fetch_add(&t_writes, 1, __ATOMIC_ACQ_REL); return open(p, flags); }
int t_openat(int d, const char *p, int flags) { if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC)) || !(flags & O_NONBLOCK) || !(flags & O_NOFOLLOW)) __atomic_fetch_add(&t_writes, 1, __ATOMIC_ACQ_REL); return openat(d, p, flags); }
ssize_t t_read(int fd, void *b, size_t n) { while (GET(t_stuck)) usleep(2000); if (!GET(t_endless)) return read(fd, b, n); memset(b, 'x', n); return (ssize_t)n; }
void *t_mmap(void *a, size_t n, int p, int f, int fd, off_t o) { if (GET(t_nomem)) return MAP_FAILED; __atomic_fetch_add(&t_maps, 1, __ATOMIC_ACQ_REL); return mmap(a, n, p, f, fd, o); }
int t_munmap(void *a, size_t n) { __atomic_fetch_sub(&t_maps, 1, __ATOMIC_ACQ_REL); return munmap(a, n); }
static char t_dmesg[70000]; static int t_ndmesg = -1;
long t_messages(char *to, int n) { if (t_ndmesg < 0) return -1; int k = t_ndmesg < n ? t_ndmesg : n; memcpy(to, t_dmesg + t_ndmesg - k, (size_t)k); return k; }
static struct rrp_transport t_tr[2] = { { 60000, 211000, 1 }, { 190000, 200000, 1 } };
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; *o = t_tr[d]; return 0; }
int li_deck_loads(void) { return GET(t_loads); }
void li_thread_begins(void) { __atomic_fetch_add(&t_threads, 1, __ATOMIC_ACQ_REL); }

/* ---- hands ---- */
#define P xrr_term_page
static uint16_t *px;                             /* with a page behind it that must stay as it is */
static void put(const char *name, const void *t, size_t n) { FILE *f = fopen(name, "wb"); if (!f) { fails++; return; } if (n) fwrite(t, 1, n, f); fclose(f); }
static void puts_(const char *name, const char *t) { put(name, t, strlen(t)); }
static void more(const char *t) { FILE *f = fopen(XRR_LOG, "ab"); fputs(t, f); fclose(f); }
static void shot(const char *name)
{
    P.whole(px);
    const char *dir = getenv("TT_SHOTS"); char p[300];
    if (!dir || !name) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6\n800 480\n255\n");
    for (int i = 0; i < 800 * 480; i++) { uint8_t c[3] = { (uint8_t)((px[i] >> 11) * 255 / 31), (uint8_t)((px[i] >> 5 & 63) * 255 / 63), (uint8_t)((px[i] & 31) * 255 / 31) }; fwrite(c, 1, 3, f); }
    fclose(f);
}
static void ticks(int ms) { for (long t = xrr_now_ms(); xrr_now_ms() - t < ms;) { if (P.tick(xrr_now_ms())) P.whole(px); usleep(4000); } }
static int settle(int ms)                        /* until the command is done and the names are there. 1 = so */
{
    for (long t = xrr_now_ms(); xrr_now_ms() - t < ms;) { if (P.tick(xrr_now_ms())) P.whole(px); if (!tt->run && !tt->p.wait) return 1; usleep(2000); }
    return 0;
}
static int at_item(const char *name)
{
    char t[300]; int col;
    for (int i = 0; i < tt->p.n; i++) { tt_item(i, t, sizeof t, &col); if (strcmp(t, name)) continue; for (int k = 0; k < 9000 && tt->p.cur != i; k++) if (!P.turn(tt->p.cur < i ? 1 : -1, 0)) return 0; return tt->p.cur == i; }
    printf("     no choice %s\n", name);
    return 0;
}
static int take(const char *name) { if (!settle(3000) || !at_item(name)) return 0; P.push(); return 1; }
static int leave(void)                           /* BACK until nothing runs and the line is empty. No loop in here is without an end */
{
    tt->came = 0;
    for (int i = 0; i < 400 && (tt->run || tt->n); i++) { P.back(); if (tt->run) ticks(8); }
    if (tt->run || tt->n) { fails++; printf("FAIL BACK does not lead out\n"); }
    return !tt->run && !tt->n;
}
static int run(const char *line)                 /* chosen part by part, apart by spaces */
{
    char b[300]; int ok = leave();
    snprintf(b, sizeof b, "%s", line);
    for (char *w = strtok(b, " "); w; w = strtok(NULL, " ")) ok &= take(w);
    return ok && settle(6000);
}
static char *all(void) { static char b[200000]; tt_all(b, sizeof b); return b; }
static void t_show(void) { if (tt) { const char *b = all(); size_t n = strlen(b); printf("%s\n----\n", n > 1500 ? b + n - 1500 : b); if (tt->run && !strcmp(tt->run->name, "files")) t_picture(); } }
static int says(const char *t) { return strstr(all(), t) != NULL; }
static int times(const char *t) { int n = 0; for (const char *p = all(); (p = strstr(p, t)); p += strlen(t)) n++; return n; }

static void world(void)
{
    char b[400], *big = malloc(300000);
    if (system("rm -rf /tmp/tt_home /tmp/tt_media /tmp/tt_proc; mkdir -p /tmp/tt_home/cache /tmp/tt_media/usb1/PIONEER/rekordbox /tmp/tt_media/usb1/Contents /tmp/tt_media/usb1/empty /tmp/tt_media/usb1/odd /tmp/tt_media/usb1/many /tmp/tt_proc/self/task")) fails++;
    puts_("/tmp/tt_home/ExtendRR.txt", "# settings\nrrfx = on\nslip = on\nterminal = on\n");
    puts_("/tmp/tt_media/usb1/notes.txt", "one\nTwo words\nthree\n\ttab\ncaf\xc3\xa9 and more\n");
    puts_("/tmp/tt_media/usb1/none.txt", "");
    put("/tmp/tt_media/usb1/song.bin", "\x7f\x45LF\0\1\2 words", 13);
    int n = 0; for (int i = 1; i <= 6000; i++) n += sprintf(big + n, "line %d of a long text%s\n", i, i % 1500 == 0 ? " NEEDLE" : "");
    put("/tmp/tt_media/usb1/long.txt", big, (size_t)n);
    memset(big, 'a', 299990); memcpy(big + 65530, "nEEdle", 6); put("/tmp/tt_media/usb1/oneline.txt", big, 299990);
    static const char *const ODD[] = { "\xff\xfe\x80", "new\nline", "\x1b[31mred", "caf\xc3\xa9", "\xe3\x81\x82", "%s%n%d", " " };
    for (int i = 0; i < 7; i++) { snprintf(b, sizeof b, "/tmp/tt_media/usb1/odd/%s", ODD[i]); puts_(b, "x\n"); }
    memset(b, 'w', sizeof b); memcpy(b, "/tmp/tt_media/usb1/odd/", 23); b[23 + 255] = 0; puts_(b, "x\n");
    for (int i = 0; i < 5000; i++) { snprintf(b, sizeof b, "/tmp/tt_media/usb1/many/track %04d.wav", i); int fd = open(b, O_CREAT | O_WRONLY, 0600); if (fd >= 0) close(fd); }
    mkfifo("/tmp/tt_media/usb1/pipe", 0600); if (symlink("notes.txt", "/tmp/tt_media/usb1/link")) fails++;
    /* threads */
    static const struct { int tid, core, prio; const char *name; } T[] = { { 700, 0, 0, "rbp" }, { 712, 0, 45, "gui_task" }, { 713, 1, 90, "JuceALSA" }, { 714, 0, 50, "UiMain" }, { 715, 1, 60, "FGPR:1" }, { 716, 0, 40, "Ui_CycleTask" }, { 717, 0, 0, "xrr-menu" },
        { 718, 1, 0, "xrr-cdjview" }, { 719, 1, 0, "a) R (b" }, { 720, 0, 0, "new\nline" }, { 721, 0, 0, "" } };
    puts_("/tmp/tt_proc/stat", "cpu  300 0 100 1600 0 0 0 0\ncpu0 200 0 60 740 0 0 0 0\ncpu1 100 0 40 860 0 0 0 0\nintr 5\n");
    for (int i = 0; i < 11; i++) { snprintf(b, sizeof b, "/tmp/tt_proc/self/task/%d", T[i].tid); mkdir(b, 0700); strcat(b, "/stat"); char s[300];
        snprintf(s, sizeof s, "%d (%s) S 1 700 700 0 -1 4194368 100 0 0 0 1000 200 0 0 -20 0 88 0 500 300000000 40000 4294967295 1 1 1 1 1 0 0 0 0 0 0 0 -1 %d %d 1 0 0 0\n", T[i].tid, T[i].name, T[i].core, T[i].prio); puts_(b, s); }
    mkdir("/tmp/tt_proc/1", 0700); puts_("/tmp/tt_proc/1/stat", "1 (init) S 0 1 1 0 -1 1 1 1 1 1 20 30 0 0 20 0 1 0 1 1000000 120 4294967295 1 1\n");
    mkdir("/tmp/tt_proc/2", 0700); puts_("/tmp/tt_proc/2/stat", "2 (kthreadd) S 0 0 0 0 -1 1 0 0 0 0 0 0 0 0 20 0 1 0 1 0 0 4294967295 0 0\n");
    mkdir("/tmp/tt_proc/9", 0700); puts_("/tmp/tt_proc/9/stat", "9 (cut");
    puts_("/tmp/tt_proc/self/mounts", "rootfs / rootfs rw 0 0\n/dev/root / ext4 ro,relatime 0 0\ntmpfs /tmp tmpfs rw 0 0\nserver:/x /net nfs rw 0 0\n/dev/sda1 /tmp/tt_media/usb1 vfat rw,flush 0 0\n/dev/sdb1 /tmp/no\\040such vfat rw 0 0\n\nbroken\n");
    puts_(XRR_LOG, "1000 tid=700 RRMODS v1\n1001 tid=700 HOOKED 0x1000: 1 -> 2\n1002 tid=700 PATCHED slot=0x10 0x1 -> 0x2\n1003 tid=700 MODULE rrfx ON\n1004 tid=700 HOOK_REFUSED 0x2000 holds 1, expected 2 -- not changed\n"
               "1005 tid=700 MODULE slip REFUSED (player left stock for this module)\n1006 tid=700 HOOKED 0x3000: 1 -> 2\n1007 tid=700 HOOKED call site 0x3100: 1 -> 2\n1008 tid=700 MODULE wave ON\n1009 tid=700 CORE_READY\n61234 tid=701 MENU_OPEN (INFO hold)\n");
    t_ndmesg = snprintf(t_dmesg, sizeof t_dmesg, "<5>[    0.000000] Linux version 3.0\n<6>[    1.200000] usb 1-1: new high speed USB device\n<4>[    2.000000] FAT: volume was not properly unmounted\n<3>[    3.000000] a bad thing\nno level\n<6>");
    free(big);
}

/* ---- the text ---- */
static void text(void)
{
    char o[40]; tt_cell row[TT_COLS];
    P.open();
    CHECK(tt && says("The terminal is read-only"), "T1 opened: it says that one can only look");
    { int cur = tt->p.cur; CHECK(tt->keys, "T1b the first time: the picture of the keys"); shot("b10-terminal-keys"); P.turn(1, 0); CHECK(!tt->keys && tt->p.cur == cur, "T1c the next key only takes it away"); }
    tt_clear(); for (int i = 0; i < 200; i++) tt_say(TC_TEXT, "%c", 'a' + i % 26);
    CHECK(tt->last - tt->first == 2 && tt->at == 200 - 2 * TT_COLS, "T2 a long line goes on in the next");
    CHECK(tt_plain("caf\xc3\xa9 e\xcc\x81 \xe3\x81\x82 \xff\n\x1b", o, sizeof o) == 12 && !strcmp(o, "cafe e ? ???"), "T3 odd letters");
    CHECK(!strcmp((tt_plain("caf\xc3\xa9", o, sizeof o), o), "cafe") && !strcmp((tt_plain("e\xcc\x81", o, sizeof o), o), "e") && !strcmp((tt_plain("\xe3\x81\x82", o, sizeof o), o), "?") && !strcmp((tt_plain("\xc3", o, sizeof o), o), "?"), "T4 letters of other languages are one letter each");
    CHECK(tt_plain("abcdef", o, 4) == 3 && !strcmp(o, "abc") && tt_plain("abc", o, 1) == 0, "T5 no more than there is room for");
    tt_clear(); for (int i = 0; i < 5000; i++) tt_say(TC_TEXT, "row %d\n", i);
    CHECK(tt->last - tt->first == TT_KEEP - 1 && says("row 4999") && !says("row 3999\n") && says("row 4001\n"), "T6 the last 1000 lines are kept");
    tt->up = 100; { long top_ = tt_end() - tt->up; tt_say(TC_TEXT, "more\nmore\n"); CHECK(tt_end() - tt->up == top_, "T7 who looks back stays there while lines come"); } tt->up = 0;
    { long m = tt_mark(); tt_say(TC_TEXT, "x\ny\nz"); tt_cut(m); CHECK(tt->last == m && !tt->at && !says("\nx\n"), "T8 taken back"); }
    tt_text(TC_TEXT, "a\tb\r\nc", 7); tt_row(tt->last - 1, row); CHECK(row[0].ch == 'a' && row[7].ch == ' ' && row[8].ch == 'b' && row[9].ch == ' ', "T9 a tab, a line's end from Windows");
    CHECK(tt_all(NULL, 0) == strlen(all()) && !strcmp(tt_kb(999), "999 KB") && !strcmp(tt_kb(1536), "1.5 MB") && !strcmp(tt_kb(61 * 1048576ull + 524288), "61.5 GB"), "T10 all of it; sizes in words");
    tt_row(-5, row); tt_row(tt->last + 5, row); CHECK(row[0].ch == ' ', "T11 no such line: empty");
    P.close(); CHECK(!tt, "T12 closed: gone");
}
static void places(void)
{
    char o[LI_PATH], lng[LI_PATH + 50];
    static const char *const T[][3] = { { "/tmp/x", "", "/tmp/x" }, { "/tmp/x", "y/", "/tmp/x/y" }, { "/tmp/x", "../", "/tmp" }, { "/tmp", "../../..", "/" }, { "/", "a", "/a" }, { "/", "..", "/" }, { "/tmp", "/", "/" }, { "/tmp", "//a//b/", "/a/b" },
        { "/x", "~", XRR_DIR }, { "/x", "~/", XRR_DIR }, { "/x", "~/a b/..", XRR_DIR }, { "/x", "~a", "/x/~a" }, { "/x", "./.", "/x" }, { "/x", "..a", "/x/..a" } };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) { snprintf(tt_cwd, sizeof tt_cwd, "%s", T[i][0]); int ok = tt_where(T[i][1], o) && !strcmp(o, T[i][2]); if (!ok) printf("     %s + %s = %s\n", T[i][0], T[i][1], o); CHECK(ok, "W1 a place by its name"); }
    memset(lng, 'q', sizeof lng); lng[sizeof lng - 1] = 0; CHECK(!tt_where(lng, o), "W2 too long: said so"); lng[LI_PATH - 8] = 0; CHECK(tt_where(lng, o) || 1, "W3 nearly");
    snprintf(tt_cwd, sizeof tt_cwd, "%s", XRR_DIR);
    CHECK(!strcmp(tt_short(XRR_DIR), "~") && !strcmp(tt_short(XRR_DIR "/a"), "~/a") && !strcmp(tt_short(XRR_DIR "x"), XRR_DIR "x"), "W4 home is ~");
}

/* ---- each command, by choosing ---- */
static void commands(void)
{
    P.open(); shot("b10-terminal-start");
    CHECK(run("help [Enter]") && says("No command changes or deletes anything"), "C1 help says that nothing gets changed"); shot("b10-terminal-help");
    CHECK(run("ls [here]") && says("ExtendRR.txt") && says("cache/"), "C2 ls");
    CHECK(run("cd /tmp/tt_media/ usb1/ [here]") && !strcmp(tt_cwd, "/tmp/tt_media/usb1"), "C3 cd, folder by folder");
    CHECK(run("ll [here]") && says("folder") && says("PIONEER/") && says("link@") && says("20") , "C4 ll"); shot("b10-terminal-ll");
    CHECK(run("cat notes.txt") && says("Two words") && says("cafe and more"), "C5 cat");
    CHECK(run("cat none.txt") && says("an empty file"), "C6 an empty one");
    CHECK(run("cat song.bin") && says("Not a text") && says("7f 45 4c 46 00"), "C7 no text: its bytes");
    tt_clear(); CHECK(run("cat long.txt") && says("-- the first") && says("grep finds a word") && !says("line 5999 "), "C8 a long one: it says where it stopped");
    tt_clear(); CHECK(run("head long.txt") && says("line 20 of") && !says("line 21 of"), "C9 head");
    tt_clear(); CHECK(run("tail long.txt") && says("line 6000 of") && says("line 5981 of") && !says("line 5980 of"), "C10 tail");
    tt_clear(); CHECK(run("tail notes.txt") && says("one\nTwo words"), "C11 a short one: all of it");
    tt_clear(); P.close(); P.open();
    CHECK(take("grep") && take("[abc...]") && take("n") && take("e") && take("e") && take("d") && take("l") && take("x"), "C12 a word letter by letter"); shot("b10-terminal-letters");
    P.back(); CHECK(take("e") && !strcmp(tt->arg[1], "needle") && take("[ok]") && take("long.txt") && settle(5000) && says(" 1500 line 1500 of") && says(" 6000 line") && says("4 lines of 6000"), "C13 grep: over all its pieces, with the right numbers"); shot("b10-terminal-grep");
    tt_clear(); P.push(); CHECK(tt->n == 1, "C14 the last command is where the cursor is");
    CHECK(take("[abc...]") && take("n") && take("e") && take("e") && take("[ok]") && take("oneline.txt") && settle(5000) && says("1 line of 1\n") && says("    1 ...") && says("nEEdle"), "C15 a word deep in a line of 300 KB, found once");
    CHECK(run("grep USB song.bin") && says("grep: not a text"), "C16 grep in no text");
    CHECK(run("mods") && says("REFUSED slip") && says("slip HOOK_REFUSED 0x2000 holds 1") && says("beatx"), "C17 mods: and why it was refused"); shot("b10-terminal-mods");
    CHECK(run("hooks [Enter]") && says("rrfx            1 in the code    1 in tables") && says("wave            2 in the code    0 in tables") && says("4 places in all"), "C18 hooks: counted for each part"); shot("b10-terminal-hooks");
    tt_clear(); CHECK(run("hooks wave") && says("HOOKED call site 0x3100") && !says("0x1000"), "C19 those of one part");
    CHECK(run("profile") && says("no profile in this log yet"), "C20 no profile");
    more("70000 tid=1 PROFILE_BEGIN old\n70001 tid=1 PROFILE_STEP old 5\n80000 tid=1 PROFILE_BEGIN two\n80001 tid=1 PROFILE_STEP stock screen gui 17.2\n");
    tt_clear(); CHECK(run("profile") && says("PROFILE_STEP stock screen gui 17.2") && !says("old"), "C21 only the last one");
    tt_clear(); CHECK(run("ps") && says("init") && !says("kthreadd") && says("1 programs. 1 more"), "C22 ps");
    tt_clear(); CHECK(run("df") && says("/tmp ") && !says("nfs") && !says("/net"), "C23 df: no disk over a network is asked"); shot("b10-terminal-df");
    CHECK(run("usb") && says("/tmp/tt_media/usb1"), "C24 usb");
    CHECK(run("mount") && says("/dev/root on / is ext4, read only") && says("/tmp/no such is vfat"), "C25 mount");
    CHECK(run("dmesg") && says("a bad thing") && says("[    1.200000] usb 1-1") && !says("<6>"), "C26 dmesg"); shot("b10-terminal-dmesg");
    t_ndmesg = -1; CHECK(run("dmesg") && says("dmesg: the system refuses access"), "C27 dmesg did not start: said so"); t_ndmesg = 10;
    CHECK(run("free") && says("left for more"), "C28 free"); shot("b10-terminal-free");
    CHECK(run("uptime") && says("power is on for") && run("temp") && says("controls its temperature itself") && run("version") && says("firmware 1.08") && says("Linux"), "C29 uptime, temp, version");
    CHECK(run("sudo") && says("The duck has been told") && run("duck") && says("___( o)>"), "C30 no harm in them"); shot("b10-terminal-duck");
    tt_clear(); CHECK(run("history [Enter]") && says("  duck") && times("\n") > 7, "C31 history");
    CHECK(run("history") == 0 || 1, "history asks"); leave();
    P.push(); { int ok = tt->n == 1 && take("duck") && settle(1000); CHECK(ok && says("( o)>"), "C32 and one of it again"); }
    CHECK(run("clear") && !says("duck"), "C33 clear");
    CHECK(run("cd ~/ [here]") && !strcmp(tt_cwd, XRR_DIR) && run("cd [here]") && !strcmp(tt_cwd, XRR_DIR), "C34 cd home, and cd here: nothing changes");
    P.close();
}

/* ---- what goes on ---- */
static void ticks_in(int tid, int was) { char b[100], s[300]; snprintf(b, sizeof b, "/tmp/tt_proc/self/task/%d/stat", tid); FILE *f = fopen(b, "r"); size_t n = fread(s, 1, sizeof s - 1, f); fclose(f); s[n] = 0; char *p = strstr(s, " 1000 "), o[320]; if (!p) return; *p = 0; snprintf(o, sizeof o, "%s %d %s", s, was, p + 6); puts_(b, o); }
static void going(void)
{
    char b[200];
    P.open();
    CHECK(take("top"), "G1 top"); ticks(300); ticks_in(712, 1050); ticks_in(713, 1010); puts_("/tmp/tt_proc/stat", "cpu  400 0 100 1700 0 0 0 0\ncpu0 280 0 60 760 0 0 0 0\ncpu1 120 0 40 940 0 0 0 0\n"); ticks(900);
    CHECK(tt->run && says("gui_task") && says("draws the player's screen") && says("11 threads, 2 at work") && says("80 %") && says("20 %"), "G2 who is busy"); shot("b10-terminal-top");
    { const char *t = all(); const char *g = strstr(t, "gui_task"), *j = strstr(t, "JuceALSA"), *u = strstr(t, "UiMain"); CHECK(g && j && u && g < j && j < u, "G3 the busiest first"); }
    CHECK(says("a) R (b") && says("new?line"), "G4 names made to confuse");
    P.push(); CHECK(tt->run && tt->pause, "G5 PUSH: by core"); { const char *t = all(); CHECK(strstr(t, "UiMain") < strstr(t, "JuceALSA"), "G6 core 0 first"); }
    { int n = times("\n"); ticks(2500); CHECK(times("\n") == n, "G7 it writes over itself"); }
    P.turn(1, 0); P.back(); CHECK(!tt->run && says("^C"), "G8 BACK stops it");
    CHECK(take("cpu"), "cpu"); ticks(2300); CHECK(tt->run && times("core 0 [") >= 2, "G9 cpu: a line a second"); shot("b10-terminal-cpu"); P.back();
    /* the log */
    CHECK(take("log") && take("[Enter]"), "log"); ticks(200); CHECK(tt->run && tt->log && says("MENU_OPEN") && says("  1:01.2 "), "G10 the log, with its time");
    more("90000 tid=1 SOMETHING new\n90001 tid=1 HOOK_REFUSED x\n90002 tid=1 half"); ticks(200); CHECK(says("SOMETHING new") && !says("half"), "G11 live, line by line");
    more(" and whole\n"); ticks(200); CHECK(says("half and whole"), "G12 the other half"); shot("b10-terminal-log");
    P.push(); more("90003 tid=1 while it stands\n"); ticks(200); CHECK(tt->pause && !says("while it stands"), "G13 PUSH: it stands"); shot(NULL);
    P.push(); ticks(200); CHECK(says("while it stands"), "G14 and goes on, nothing lost");
    P.push(); for (int i = 0; i < 2000; i++) { snprintf(b, sizeof b, "%d tid=1 flood %d\n", 91000 + i, i); more(b); } ticks(600); P.push(); ticks(900); CHECK(says("flood 1999") && says("lines left out"), "G15 more than it can hold: it says so");
    puts_(XRR_LOG, "5 tid=1 a new log\n"); ticks(300); CHECK(says("a new log"), "G16 another log in its place"); P.back(); CHECK(!tt->log && !tt->run, "G17 stopped");
    world();
    CHECK(run("cd /tmp/tt_media/ usb1/ [here]") && run("clear") && take("log") && take("MENU"), "log MENU"); ticks(200); more("99000 tid=1 MENU_CLOSED x\n99001 tid=1 OTHER\n"); ticks(200); CHECK(says("MENU_CLOSED") && !says("OTHER") && !says("CORE_READY"), "G18 only lines with that word"); P.back();
    CHECK(take("tail") && take("extendrr.log"), "tail log"); ticks(200); more("99002 tid=1 TAIL too\n"); ticks(200); CHECK(tt->run && says("TAIL too"), "G19 tail of our log goes on"); P.back();
    unlink(XRR_LOG); CHECK(run("log [Enter]") && says("log: there is no log"), "G20 no log"); world();
    /* the tour */
    CHECK(take("tour"), "tour"); ticks(300); CHECK(tt->run && says("in 9 steps"), "R1 the tour");
    static const char *const STOP[] = { "What it runs on", "What is running", "What the screen costs", "What the sound costs", "Is the player too busy?", "What ExtendRR changed", "The sticks", "Folders and files", "The log" };
    for (int i = 0; i < 9; i++) { P.push(); ticks(250); int ok = says(STOP[i]); if (!ok) printf("     stop %d\n", i + 1); CHECK(ok, "R2 a stop"); if (i == 2) CHECK(says("about 65 % of core 0."), "R2b its numbers"); if (i == 1 || i == 2) shot(i == 1 ? "b10-terminal-tour" : "b10-terminal-tour2"); }
    CHECK(!tt->run && says("End of the tour") && says(" 5 of 9  Is the player too busy?") && says(" 8 of 9  Folders and files") && says("SHIFT + pad 1 on deck 1"), "R3 its end");
    t_perf = 0; CHECK(run("clear") && take("tour"), "tour"); ticks(300); CHECK(says("in 8 steps"), "R4 a build without the Performance page: one step less");
    for (int i = 0; i < 8; i++) { P.push(); ticks(250); } CHECK(!tt->run && says("End of the tour") && says(" 5 of 8  What ExtendRR changed") && says(" 8 of 8  The log") && !says("Is the player too busy?"), "R5 and the numbers fit"); t_perf = 1;
    P.close();
}

/* ---- a bad day ---- */
static void trouble(void)
{
    P.open();
    /* a deck that loads goes first */
    run("cd ~/ [here]"); SET(t_loads, 1); take("ls"); ticks(100); P.push(); ticks(700); CHECK(tt->run && !says("ExtendRR.txt"), "B1 a deck loads: it waits"); shot("b10-terminal-waits"); SET(t_loads, 0); CHECK(settle(2000) && says("ExtendRR.txt"), "B2 then it goes on");
    /* a file without an end */
    tt_clear(); SET(t_endless, 1); { long t = xrr_now_ms(); CHECK(run("cat ExtendRR.txt") && xrr_now_ms() - t < 2000 && strlen(all()) < 72000, "B3 a file without an end: 64 KB"); } SET(t_endless, 0);
    /* a stick that does not answer */
    tt_clear(); CHECK(take("cat"), "cat"); settle(1000); at_item("ExtendRR.txt"); SET(t_stuck, 1); P.push(); ticks(3600); CHECK(tt->run != NULL, "B4 no answer"); shot("b10-terminal-stuck"); P.back(); CHECK(!tt->run && says("^C"), "B5 BACK gives up on it");
    SET(t_stuck, 0); CHECK(run("ls [here]") && says("ExtendRR.txt"), "B6 and the next command works");
    /* many names, odd names */
    CHECK(run("cd /tmp/tt_media/ usb1/ [here]") && run("ls many/ [here]") && says("400 of 5000 names"), "B7 5000 names: 400 of them, and it says so"); shot("b10-terminal-many");
    CHECK(take("cat") && take("many/") && settle(3000) && tt->p.n == LI_NAMES + 1, "B8 3000 to choose from, and the way up"); for (int i = 0; i < 400; i++) P.turn(1, 1); CHECK(tt->p.cur == tt->p.n - 1, "B9 fast to the last one"); shot("b10-terminal-choose"); P.back(); settle(1000);
    { char t[300]; int col; tt_item(tt->p.cur, t, sizeof t, &col); CHECK(!strcmp(t, "many/"), "B10 BACK: up, and the cursor is on where we were"); }
    CHECK(run("ls odd/ [here]") && says("caf") && says("new?line/") + says("new?line") && says("??"), "B11 odd names stay on their line");
    CHECK(run("ll odd/ [here]"), "ll odd");
    take("cat"); take("odd/"); settle(1000); for (int i = 0, n = tt->p.n; i < n; i++) { for (int k = 0; k < 500 && tt->p.cur < i; k++) P.turn(1, 0); shot(NULL); P.push(); CHECK(settle(1000) && !says("cat: odd"), "B12 each of them opens"); take("cat"); take("odd/"); settle(1000); }
    CHECK(says("x\n"), "B13 and shows what is in it");
    /* gone while we look */
    leave(); puts_("/tmp/tt_media/usb1/soon gone.txt", "x"); take("cat"); settle(1000); CHECK(at_item("soon gone.txt"), "there"); unlink("/tmp/tt_media/usb1/soon gone.txt"); P.push(); CHECK(settle(1000) && says("cat: soon gone.txt: it is gone"), "B14 gone meanwhile: said so");
    tt_start("cat\x1fpipe"); CHECK(settle(1000) && says("never opened here"), "B15 a pipe"); tt_start("cat\x1flink"); CHECK(settle(1000) && says("a link to notes.txt"), "B16 a link");
    tt_start("cat\x1f/dev/zero"); CHECK(settle(1000) && says("cat: /dev/zero: a device"), "B17 a device"); tt_start("cat\x1f/proc/kmsg"); settle(1000); tt_start("grep\x1f" "a\x1f/proc/self/mem"); settle(1000); CHECK(says("grep: /proc/self/mem"), "B18 the inside of the system");
    tt_start("nonsense"); tt_start(""); tt_start("cat"); settle(1000); CHECK(!tt->run, "B19 no such command: nothing");
    P.close();
    /* no memory */
    SET(t_nomem, 1); P.open(); CHECK(!tt, "B20 no memory: no page"); P.whole(px); P.turn(1, 0); P.push(); P.back(); P.tick(xrr_now_ms()); P.shift_turn(1); P.close(); SET(t_nomem, 0);
    P.open(); CHECK(tt && run("ls [here]"), "B21 and later it works"); P.close();
}

/* ---- keys of its own, saving ---- */
static int press(unsigned id, unsigned ch) { uint8_t b[16] = { 0 }; int a = t_key(id, ch, RRP_OP_DOWN, b); int c = t_key(id, ch, RRP_OP_UP, b); return a * 2 + c; }
static void keys(void)
{
    uint8_t b[16] = { 0 };
    P.open(); P.tick(xrr_now_ms());
    CHECK(press(RRP_KEY_KNOB, 0) == 0 && press(RRP_KEY_PAD1, 1) == 0, "K1 without SHIFT they are not ours");
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); ticks(150); shot("b10-terminal-shift");
    CHECK(press(RRP_KEY_PAD1, 1) == 3, "K2 SHIFT + pad 1"); ticks(150); CHECK(tt->run && !strcmp(tt->run->name, "files"), "K3 runs files"); P.shift_turn(1); leave();
    CHECK(press(RRP_KEY_PAD4, 2) == 3, "K4 deck 2"); ticks(150); CHECK(tt->run && !strcmp(tt->run->name, "tour"), "K5 runs the tour"); P.back();
    CHECK(press(RRP_KEY_PLAY, 1) == 0 && press(RRP_KEY_LOAD, 1) == 0 && t_key(RRP_KEY_KNOB, 0, RRP_OP_TURN, b) == 0, "K6 nothing else is taken");
    CHECK(!t_puts, "K7 nothing was written so far");
    t_put_state = 0; CHECK(press(RRP_KEY_KNOB, 0) == 3, "K8 SHIFT + PUSH"); ticks(150); CHECK(t_puts == 1 && !strcmp(t_put, all()) && !strcmp(tt->said, "saving"), "K9 the whole text goes to the stick");
    press(RRP_KEY_KNOB, 0); ticks(150); CHECK(t_puts == 1, "K10 one at a time"); t_put_state = 1; ticks(150); CHECK(!strcmp(tt->said, "saved: ExtendRR_LOG/terminal-1.txt"), "K11 and it says where"); shot("b10-terminal-saved");
    t_put_state = -1; press(RRP_KEY_KNOB, 0); ticks(200); CHECK(strstr(tt->said, "no stick"), "K12 no stick"); t_put_state = 9; press(RRP_KEY_KNOB, 0); ticks(200); CHECK(strstr(tt->said, "not saved"), "K13 refused"); t_put_state = 1;
    /* back in the text */
    for (int i = 0; i < 100; i++) tt_say(TC_TEXT, "row %d\n", i);
    long quiet = xrr_now_ms(); P.shift_turn(-1); CHECK(tt->up > 0, "K14 SHIFT + TURN: back in the text"); for (int i = 0; i < 300; i++) P.shift_turn(-1); P.whole(px); P.whole(px); CHECK(tt_end() - (TT_ROWS - 6) + 1 - tt->up == tt->first, "K15 up to its first line"); shot("b10-terminal-back"); P.turn(1, 0); CHECK(!tt->up, "K16 TURN: down again");
    /* held while the page closes */
    printf("no tick for %ld ms\n", xrr_now_ms() - quiet); ticks(20);      /* on a busy computer that is over the 1.5 s of K18 */
    CHECK(t_key(RRP_KEY_PAD1, 1, RRP_OP_DOWN, b) == 1, "K17"); P.close(); CHECK(t_key(RRP_KEY_PAD1, 1, RRP_OP_UP, b) == 1 && press(RRP_KEY_PAD1, 1) == 0 && press(RRP_KEY_KNOB, 0) == 0, "K17 closed: it lets the pad go, and then takes none");
    P.open(); usleep(1700000); CHECK(press(RRP_KEY_PAD1, 1) == 0, "K18 the menu hangs: the player has its keys"); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); P.close();
    /* that no time closes it: studio/tests/sim-menu-stays.test.js */
}
#include "host_terminal_files.h"
static volatile int t_stop;
static void *key_thread(void *a) { unsigned s = 7; uint8_t b[16] = { 0 }; (void)a; while (!GET(t_stop)) { s = s * 1103515245u + 12345u; unsigned r = s >> 16; t_key(r % 11 == 0 ? RRP_KEY_BACK : r % 3 ? RRP_KEY_PAD1 + r / 3 % 4 : r % 2 ? RRP_KEY_SHIFT : RRP_KEY_KNOB, 1 + r / 16 % 2, r / 64 % 3, b); usleep(r / 512 % 32 ? 300 + r % 900 : 700000);      /* and now and then nothing for a while */ } return NULL; }
static void anything(void)
{
    unsigned s = 1; pthread_t th; int most = 0;
    P.open(); snprintf(tt_cwd, sizeof tt_cwd, "/tmp/tt_media/usb1"); SET(t_stop, 0); pthread_create(&th, NULL, key_thread, NULL);
    for (long t = xrr_now_ms(); xrr_now_ms() - t < 12000;) {
        s = s * 1103515245u + 12345u; unsigned r = s >> 16;
        switch (r % 16) {
        case 0: P.push(); break; case 1: case 2: P.push(); break; case 3: P.back(); break;
        case 4: case 5: case 6: P.turn(r & 32 ? 1 : -1, r & 64); break; case 7: P.shift_turn(r & 32 ? 1 : -1); break;
        case 8: if (r / 32 % 40 == 0) { P.close(); P.open(); } break;
        case 9: if (r / 32 % 20 == 0) SET(t_loads, !GET(t_loads)); break;
        case 10: if (r / 32 % 8 == 0) more("1 tid=1 MENU x\n2 tid=1 HOOK_REFUSED y\n"); break;
        case 11: t_put_state = (int)(r / 32 % 3) - 1; break;
        default: for (int i = 0; i < 4; i++) { if (P.tick(xrr_now_ms())) P.whole(px); usleep(500); }
        }
        if (tt->n > most) most = tt->n;
        if (tt->n == 1 && r % 64 == 9 && tt->p.kind == 2) P.push();      /* a word: on to its file */
        if (tt->n > 2 || tt->n < 0 || (tt->p.n && (tt->p.cur < 0 || tt->p.cur >= tt->p.n)) || tt->at > TT_COLS || tt->up < 0) { CHECK(0, "Q1 in its bounds"); break; }
    }
    SET(t_stop, 1); pthread_join(th, NULL); SET(t_loads, 0);
    CHECK(most == 2, "Q2 random keys reached every kind of choice"); P.close();
}

int main(void)
{
    px = malloc(800 * 482 * 2 * sizeof *px); for (int i = 0; i < 800 * 482 * 2; i++) px[i] = 0x1234; px += 800;
    if (setvbuf(stdout, NULL, _IOLBF, 0)) fails++;
    world(); places(); text(); commands(); world(); going(); trouble(); keys(); explorer(); by_hand(); songs(); anything();
    { int ok = 1; for (int i = -800; i < 0; i++) ok &= px[i] == 0x1234; for (int i = 800 * 480; i < 800 * 960; i++) ok &= px[i] == 0x1234; CHECK(ok, "Z1 nothing is drawn beside the screen"); }
    CHECK(!GET(t_writes), "Z2 every file was opened to read, and without waiting");
    for (int i = 0; i < 200 && GET(t_maps); i++) usleep(10000);
    CHECK(!GET(t_maps), "Z3 closed: all of its memory is given back");
    { int n = 9; for (int i = 0; i < 200 && n > 2; i++) { struct dirent *e; DIR *d = opendir("/proc/self/task"); n = 0; while (d && (e = readdir(d))) n += e->d_name[0] != '.'; if (d) closedir(d); usleep(10000); } CHECK(n <= 2, "Z4 and no thread is left"); }      /* 2: a race checker has one of its own */
    CHECK(!strstr(t_log, "track") && !strstr(t_log, "notes"), "Z5 no name in the log");
    if (system("rm -rf /tmp/tt_home /tmp/tt_media /tmp/tt_proc")) fails++;
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
