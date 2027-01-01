/* host_saveline_test.c -- ExtendRR: one setting kept in the DJ's own ExtendRR.txt (src/mods/menu/saveline.c with the real savelog.c). A folder
 * stands for the player's sticks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The text: a value that fits and one that does not, no line, no line end, CRLF, several lines, comments that name the key, a file longer than
 * what is read. After each of them everything else in the file is the same, byte for byte, and what the loader's own commands and the core's own
 * reader make of it has the new value. Then 600 files made by chance. The stick: none, full, write protected, pulled out in the middle, one that says
 * it wrote and did not, another one in its place, a recording, USB STOP, a knob that goes on. Run from the source folder (test_host.sh).
 */
#include "host.h"
#include <sys/stat.h>
static char w_dir[200], w_stick[300], w_file[360];
static int w_err, w_after, w_n, w_short, w_lies, w_swap;          /* pwrite fails with this errno after so many; so many bytes at once; it lies; another file takes the place */
static void swap(void);
static ssize_t w_write(int fd, const void *p, size_t n, off_t at)
{
    int k = __atomic_add_fetch(&w_n, 1, __ATOMIC_RELAXED);
    if (w_swap && k == 1) swap();
    if (w_err && k > w_after) { errno = w_err; return -1; }
    if (w_lies) return (ssize_t)n;
    return pwrite(fd, p, w_short && n > (size_t)w_short ? (size_t)w_short : n, at);
}
#define SL_WRITE w_write
#define posix_fadvise(a, b, c, d) 0
#define POSIX_FADV_DONTNEED 0
/* the settings in memory: the thread that saves looks at them too, after it has said that it is done */
static char t_cfg[24]; static int t_sets; static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; pthread_mutex_lock(&t_mx); snprintf(o, n, "%s", t_cfg); const int is = t_cfg[0] != 0; pthread_mutex_unlock(&t_mx); return is; }
int xrr_cfg_set(const char *k, const char *v) { (void)k; pthread_mutex_lock(&t_mx); t_sets++; snprintf(t_cfg, sizeof t_cfg, "%s", v); pthread_mutex_unlock(&t_mx); return 0; }
static int cfg_is(const char *v) { for (int i = 0; i < 400; i++) { char o[24]; xrr_cfg("", o, sizeof o); if (!strcmp(o, v)) return 1; usleep(5000); } return 0; }
static int sets(void) { pthread_mutex_lock(&t_mx); const int n = t_sets; pthread_mutex_unlock(&t_mx); return n; }
const char *rrp_media_root(void) { return w_dir; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
static int t_low; int xrr_thread_io_low(void) { t_low++; return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
#include "../src/platform/media.h"
int rrp_file_stat(const char *path, struct rrp_fst *o)            /* /proc/self/fd/N: a Mac has none */
{
    struct stat k; int fd;
    if (sscanf(path, "/proc/self/fd/%d", &fd) != 1 || fstat(fd, &k) || !S_ISREG(k.st_mode)) return -1;
    o->dev = k.st_dev; o->ino = k.st_ino; o->size = k.st_size; o->mtime = (uint32_t)k.st_mtime;
    return 0;
}
static int t_rec, t_asked; int rrp_stock_records(void) { __atomic_add_fetch(&t_asked, 1, __ATOMIC_RELAXED); return __atomic_load_n(&t_rec, __ATOMIC_RELAXED); }
int rrp_media_kind(const char *dir) { return strstr(dir, "/usb2/") ? 3 : strstr(dir, "/usb1/") ? 2 : 0; }
#include "../src/mods/menu/savelog.c"
#undef DONE
#undef FAILED
#include "../src/mods/menu/saveline.c"

static int sh(const char *c) { char all[1600]; snprintf(all, sizeof all, "cd %s && %s", w_dir, c); return system(all) == 0; }
static void put(const char *path, const char *b, size_t n) { FILE *f = fopen(path, "wb"); fwrite(b, 1, n, f); fclose(f); }
static size_t get(const char *path, char *b, size_t most) { FILE *f = fopen(path, "rb"); size_t n = f ? fread(b, 1, most, f) : 0; if (f) fclose(f); return n; }

#include "saveline_real.h"      /* made by tools/test_host.sh: the core's own reader, cfg_find of xrr_core.c, and SL_FILTER, the loader's own line of commands, both cut out of the source */
static int the_player(const char *b, size_t n, const char *key, char *out)     /* 1 = the player has a value for it */
{
    static char t[8192]; char p[400]; size_t k; snprintf(p, sizeof p, "%s/x.raw", w_dir); put(p, b, n);
    if (n > SL_MOST) return 0;                   /* the loader refuses it */
    if (!sh("CFG=x LC_ALL=C sh " SL_FILTER)) return -1;
    snprintf(p, sizeof p, "%s/x.tmp", w_dir); k = get(p, t, CORE); t[k] = 0;
    return cfg_find(t, key, out, 96);
}
static char big[SL_MOST + 4000];
/* one change of the text. want: 1 in its place, 2 a new line, 0 nothing, -1 refused */
static int one(const char *b, size_t n, const char *val, int want)
{
    struct sl_edit e; char out[96] = ""; size_t m, end; int r = sl_edit(b, n, "test_profile", val, &e), is = r <= 0 ? r : e.at == n ? 2 : 1;
    if (is != want) { printf("     it did %d, not %d\n", is, want); return 0; }
    if (r <= 0) return 1;
    memcpy(big, b, n); m = applied(big, n, &e); end = e.at + (size_t)e.len;
    if (memcmp(big, b, e.at) || (end < n && memcmp(big + end, b + end, n - end)) || m < n || (is == 1 && m != n)) { printf("     something else changed\n"); return 0; }
    if (is == 1 && (memchr(e.put, '\n', (size_t)e.len) || memchr(e.put, '#', (size_t)e.len))) { printf("     more than a value\n"); return 0; }
    if (the_player(big, m, "test_profile", out) != 1 || strcmp(out, val)) { printf("     the player reads \"%s\"\n", out); return 0; }
    return 1;
}
#define ONE(text, val, want) one(text, sizeof(text) - 1, val, want)
static int looks(const char *text, const char *val, const char *then) { struct sl_edit e; size_t n = strlen(text); if (sl_edit(text, n, "test_profile", val, &e) != 1) return 0; memcpy(big, text, n); n = applied(big, n, &e); big[n] = 0; if (strcmp(big, then)) { printf("     %s\n", big); return 0; } return 1; }

static void the_text(void)
{
    CHECK(ONE("a = 1\ntest_profile = standard\nb = 2\n", "support", 1) && looks("a = 1\ntest_profile = standard\nb = 2\n", "support", "a = 1\ntest_profile = support \nb = 2\n"), "T1 it fits: in its place, filled up with blanks");
    CHECK(looks("test_profile = standard\n", "developer", "test_profile =developer\n") && ONE("test_profile = standard\n", "developer", 1), "T2 one letter longer: the blank before it goes, the file stays as long as it was");
    CHECK(looks("test_profile = off\nb = 2\n", "developer", "test_profile = off\nb = 2\ntest_profile = developer\n") && ONE("test_profile = off\nb = 2\n", "developer", 2), "T3 it does not fit: a line behind the end, and the old one stays");
    CHECK(looks("a = 1\n", "support", "a = 1\ntest_profile = support  \n") && ONE("a = 1\n", "support", 2) && ONE("", "support", 2), "T4 no such line: one more, with room for the longest word");
    CHECK(looks("a = 1", "support", "a = 1\ntest_profile = support  \n") && ONE("a = 1", "support", 2) && ONE("# a = 1", "developer", 2), "T5 no line end at the end of the file: one before it");
    CHECK(looks("a = 1\r\ntest_profile = standard\r\nb = 2\r\n", "support", "a = 1\r\ntest_profile = support \r\nb = 2\r\n") && looks("a = 1\r\nb = 2", "support", "a = 1\r\nb = 2\r\ntest_profile = support  \r\n") && ONE("a = 1\r\ntest_profile = standard\r\nb = 2\r\n", "developer", 1), "T6 lines that end with CR and LF stay so");
    CHECK(looks("test_profile = standard\ntest_profile = support  \nb = 1\n", "developer", "test_profile = standard\ntest_profile = developer\nb = 1\n") && ONE("test_profile = standard\ntest_profile = support  \nb = 1\n", "developer", 1), "T7 two lines: the last one counts, so the last one changes");
    CHECK(looks("# test_profile = developer\nx = 1 # test_profile = support\ntest_profile = standard # test_profile = developer\n", "support", "# test_profile = developer\nx = 1 # test_profile = support\ntest_profile = support  # test_profile = developer\n"), "T8 comments that name it are left alone");
    CHECK(looks("# test_profile = developer\na = 1\n", "support", "# test_profile = developer\na = 1\ntest_profile = support  \n") && ONE("#test_profile = standard\n", "support", 2), "T9 only a comment names it: a new line");
    CHECK(looks("test_profile=standard#note\n", "developer", "test_profile=standard#note\ntest_profile = developer\n") && looks("test_profile=standard #note\n", "developer", "test_profile=developer#note\n") && ONE("test_profile=standard #note\n", "developer", 1), "T10 a note right behind the value: up to it and no further");
    CHECK(ONE("test_profile = standard\n", "standard", 0) && ONE("TEST_PROFILE = Standard\n", "standard", 0) && ONE("  Test_Profile\t=\tSUPPORT\t\n", "standard", 1) && ONE("\xef\xbb\xbftest_profile = standard\n", "support", 1), "T11 as it is already: nothing; capitals, tabs and a mark of Windows' editor are read as the player does");
    CHECK(ONE("my_test_profile = developer\ntest_profiles = developer\ntest = 1\n", "support", 2), "T12 other settings with a like name are others");
    CHECK(ONE("a = 1\rb = 2\r", "support", 2), "T13 a file with CR alone");
    /* longer than what counts */
    static char f[SL_MOST + 4000]; size_t n = 0;
    while (n < 60000) n += (size_t)sprintf(f + n, "# a long comment, as in the file we ship, that nobody needs to read on the player\n");
    CHECK(one(f, n, "support", 2), "T14 60 KB of comments: they do not count, so a line behind them does");
    { char want[80]; snprintf(want, sizeof want, "grep -q '| head -n %d >' src/loader/autoexec.in.sh", LINES); CHECK(!system(want), "T14a the loader and the menu count the same number of settings"); }
    n = 0; for (int i = 0; i < 240; i++) n += (size_t)sprintf(f + n, "k%d = 1\n", i);
    CHECK(one(f, n, "support", 2), "T14b 240 settings: a line behind them is read");
    n = 0; for (int i = 0; i < 260; i++) n += (size_t)sprintf(f + n, "k%d = 1\n", i);
    CHECK(one(f, n, "support", -1), "T15 260 settings: a line behind them would not be read, so none is written");
    n = 0; n += (size_t)sprintf(f + n, "test_profile = standard\n"); for (int i = 0; i < 260; i++) n += (size_t)sprintf(f + n, "k%d = 1\n", i); n += (size_t)sprintf(f + n, "test_profile = standard\n");
    CHECK(one(f, n, "support", 1) && !memcmp(big, "test_profile = support ", 23), "T16 one of them among those that count, one behind: the first is changed");
    n = 0; for (int i = 0; i < 90; i++) n += (size_t)sprintf(f + n, "key_number_%d = a value that is as long as this one is here and has no end to it at all\n", i);
    CHECK(n > XRR_CFG_BYTES && one(f, n, "support", -1), "T17 more bytes of settings than the core keeps: the same");
    memset(f, '#', SL_MOST - 20); f[SL_MOST - 21] = '\n'; CHECK(one(f, SL_MOST - 20, "developer", -1), "T18 a line more would make the file too long for the loader: refused"); CHECK(one(f, SL_MOST + 10, "developer", -1), "T19 it is too long already");
    static const char *const SHIP[] = { "config/ExtendRR.txt", "config/defaults.txt" }; int ok = 1;
    for (int i = 0; i < 2; i++) { FILE *s = fopen(SHIP[i], "rb"); n = s ? fread(f, 1, sizeof f, s) : 0; if (s) fclose(s); ok &= n > (i ? 10000 : 1000) && one(f, n, "support", 1) && one(f, n, "developer", 1) && one(f, n, "standard", 0); }
    CHECK(ok, "T20 the file we ship, and one with every setting in it: in its place, all of them");
    /* a setting that is not on the page: one line more, and when it is saved again, that line */
    { struct sl_edit e; char out[96] = ""; FILE *s = fopen(SHIP[0], "rb"); n = s ? fread(f, 1, sizeof f, s) : 0; if (s) fclose(s); f[n] = 0; ok = !strstr(f, "tempo_guard");
      for (int i = 0; i < 3; i++) { const char *v = i == 1 ? "60" : "30"; ok &= sl_edit(f, n, "tempo_guard", v, &e) == 1; n = applied(f, n, &e); f[n] = 0; ok &= the_player(f, n, "tempo_guard", out) == 1 && !strcmp(out, v); }
      const char *a = strstr(f, "tempo_guard"); ok &= a && !strstr(a + 1, "tempo_guard"); CHECK(ok, "T21 a setting that is not on the page: one new line, and never a second one"); }
}
static void by_chance(void)
{
    static const char *const PART[] = { "test_profile", "Test_Profile", " test_profile", "test_profile ", "=", "=", " = ", "standard", "support", "developer", "off", "\n", "\n", "\n", "\r\n", "\r", "#", " ", "\t", "a = 1\n", "\xc3\xa9", "", "x", "b=2\n", "test_profile = support\n", "test_profile = standard # test_profile = x\n" };
    static const char *const VAL[] = { "standard", "support", "developer" };
    int bad = 0, place = 0, more = 0, none = 0; srand(20261226);
    for (int i = 0; i < 600 && bad < 3; i++) {
        char b[2048]; size_t n = 0; int m = rand() % 14;
        for (int k = 0; k < m; k++) { int w = rand() % (int)(sizeof PART / sizeof *PART); if (w == 21) b[n++] = 0; else n += (size_t)sprintf(b + n, "%s", PART[w]); }
        const char *v = VAL[rand() % 3]; struct sl_edit e; int r = sl_edit(b, n, "test_profile", v, &e), want = r <= 0 ? r : e.at == n ? 2 : 1;
        char was[96] = ""; if (!r && (the_player(b, n, "test_profile", was) != 1 || strcmp(was, v))) { printf("     it said \"already\", the player reads \"%s\"\n", was); bad++; }
        if (r < 0 || !one(b, n, v, want)) { printf("     file %d, %s:\n", i, v); fwrite(b, 1, n, stdout); printf("\n     ----\n"); bad++; }
        place += want == 1; more += want == 2; none += !want;
    }
    printf("     %d in their place, %d new lines, %d as they were\n", place, more, none);
    CHECK(!bad && place > 20 && more > 150 && none > 8, "C1 600 files by chance: the loader's own commands and the core's reader find the new value, nothing else changed");
}

/* ---- the stick ---- */
static char s_was[400000]; static size_t s_n;
static void stick(const char *usb, const char *text) { sh("chmod -R u+w . ; rm -rf usb1 usb2"); snprintf(w_stick, sizeof w_stick, "%s/%s/sda1", w_dir, usb); snprintf(w_file, sizeof w_file, "%s/ExtendRR.txt", w_stick); char c[400]; snprintf(c, sizeof c, "mkdir -p %s/sda1", usb); sh(c); if (text) put(w_file, text, strlen(text)); }
static void swap(void) { char c[700]; snprintf(c, sizeof c, w_swap == 1 ? "rm -rf %s" : "mv %s/ExtendRR.txt %s/old && echo 'other = 1' > %s/ExtendRR.txt", w_stick, w_stick, w_stick); sh(c); }
static int reads(const char *want) { char b[2000]; size_t n = get(w_file, b, sizeof b - 1); b[n] = 0; if (strcmp(b, want)) { printf("     the file: %s\n", b); return 0; } return 1; }
static int wait_for(int st, int ms) { char t[104]; for (int i = 0; i < ms / 5; i++) { if (savelog_line_said(t, sizeof t) == st) return 1; usleep(5000); } printf("     it says %d: %s\n", savelog_line_said(t, sizeof t), t); return 0; }
static int says_(const char *w) { char t[104]; savelog_line_said(t, sizeof t); if (strstr(t, w)) return 1; printf("     %s\n", t); return 0; }
static int change(const char *v, const char *was) { xrr_cfg_set("", v); pthread_mutex_lock(&t_mx); t_sets = 0; pthread_mutex_unlock(&t_mx); w_n = 0; h_nlog = 0; return savelog_line("test_profile", v, was) == 0; }
static int fds(void) { int n = 0; for (int i = 3; i < 200; i++) n += fcntl(i, F_GETFD) >= 0; return n; }
static int threads_gone(void) { for (int i = 0; i < 400; i++) { pthread_mutex_lock(&g_mx); int a = L.alive; pthread_mutex_unlock(&g_mx); if (!a) return 1; usleep(5000); } return 0; }

static void the_stick(void)
{
    const char *OLD = "a = 1\ntest_profile = standard\nb = 2\n"; char t[104]; int had = fds();
    CHECK(savelog_line_said(t, sizeof t) == SL_NOTHING && !t[0], "S1 nothing was asked: it says nothing");
    stick("usb1", OLD); ino_t ino; struct stat k; stat(w_file, &k); ino = k.st_ino;
    CHECK(change("developer", "standard") && savelog_line_said(t, sizeof t) == SL_AT_WORK && says_("Leave the stick in") && wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile =developer\nb = 2\n") && t_low == 1, "S2 written, on a thread of its own with the lowest claim to the stick");
    stat(w_file, &k); CHECK(k.st_ino == ino && !sh("ls usb1/sda1 | grep -qv '^ExtendRR.txt$'") && log_has("is in ") && log_has("in its place") && !sets(), "S3 the same file, and no other one on the stick");
    CHECK(change("developer", "standard") && wait_for(SL_SAVED, 6000) && w_n == 0 && log_has("it was already"), "S4 as it is already: nothing is written");
    stick("usb2", "a = 1"); CHECK(change("support", "standard") && wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile = support  \n") && log_has("as a new line"), "S5 the other stick, no line and no line end");
    w_short = 3; stick("usb1", OLD); CHECK(change("support", "standard") && wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile = support \nb = 2\n") && w_n > 2, "S6 a stick that takes three bytes at a time"); w_short = 0;

    sh("rm -rf usb1 usb2"); CHECK(change("support", "standard") && wait_for(SL_NOT, 6000) && says_("insert the stick with ExtendRR.txt") && cfg_is("standard") && sets() == 1 && log_has("NOT saved"), "S7 no stick: it says so, and the row is back on what is on the stick");
    stick("usb1", NULL); CHECK(change("support", "standard") && wait_for(SL_NOT, 6000) && says_("insert the stick") && !sh("ls usb1/sda1 | grep -q ."), "S8 a stick without the file: none is made");
    stick("usb1", "a = 1\n"); w_err = ENOSPC; CHECK(change("support", "standard") && wait_for(SL_NOT, 6000) && says_("the stick is full") && reads("a = 1\n") && cfg_is("standard"), "S9 full: the file is as it was");
    w_short = 5; w_after = 1; CHECK(change("support", "standard") && wait_for(SL_NOT, 6000) && says_("the stick is full") && reads("a = 1\n"), "S10 full after five letters of the new line: they are taken away again");
    stick("usb1", OLD); w_err = EIO; CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("does not answer") && log_has("cannot be put back"), "S11 it fails in the middle of the value, and for good: said, and in the log"); w_err = w_short = w_after = 0;
    { char b[400], out[96] = ""; size_t n = get(w_file, b, sizeof b); int y = the_player(b, n, "test_profile", out); CHECK(y == 1 && strcmp(out, "support") && strcmp(out, "developer") && !memcmp(b, "a = 1\ntest_profile =", 20) && !memcmp(b + n - 7, "\nb = 2\n", 7), "S12 what is left there is no other mode, so it counts as standard, and the rest is whole"); }
    stick("usb1", OLD); chmod(w_file, 0444);
    if (geteuid()) CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("write protected") && reads(OLD), "S13 write protected"); chmod(w_file, 0644);
    w_lies = 1; CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("does not answer") && reads(OLD) && cfg_is("standard"), "S14 a stick that says it wrote and did not: read again, so it is known"); w_lies = 0;
    w_swap = 1; CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("Not saved"), "S15 pulled out while it is written"); stick("usb1", OLD);
    w_swap = 2; CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("Not saved") && reads("other = 1\n"), "S16 another file is in its place: that one is not touched, and it is not called saved"); w_swap = 0;
    stick("usb1", NULL); sh("echo 'x = 1' > real; ln -s ../../real usb1/sda1/ExtendRR.txt"); CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && sh("grep -qx 'x = 1' real"), "S17 a link is not followed");
    stick("usb1", NULL); { FILE *f = fopen(w_file, "wb"); for (int i = 0; i < 260; i++) fprintf(f, "k%d = 1\n", i); fclose(f); s_n = get(w_file, s_was, sizeof s_was); } CHECK(change("developer", "standard") && wait_for(SL_NOT, 6000) && says_("ExtendRR.txt is full") && get(w_file, big, sizeof big) == s_n && !memcmp(big, s_was, s_n), "S18 a file with more settings than are read: said, and not touched");
    stick("usb1", NULL); { char c[500]; snprintf(c, sizeof c, "echo 'a = 1' > %s/RRMODS.txt", w_stick); sh(c); snprintf(w_file, sizeof w_file, "%s/RRMODS.txt", w_stick); } CHECK(change("support", "standard") && wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile = support  \n"), "S19 a stick from before the name ExtendRR: its own file");

    /* a recording, USB STOP, a knob that goes on */
    stick("usb2", OLD); __atomic_store_n(&t_rec, 1, __ATOMIC_RELAXED); CHECK(change("support", "standard") && wait_for(SL_WAITS, 6000) && says_("when the recording ends"), "S20 the player records on that stick: it waits"); usleep(300000); CHECK(reads(OLD) && w_n == 0, "S21 and leaves it alone");
    CHECK(savelog_line("test_profile", "developer", "support") == 0 && wait_for(SL_WAITS, 6000), "S22 another choice meanwhile"); __atomic_store_n(&t_rec, 0, __ATOMIC_RELAXED); later(3000); CHECK(wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile =developer\nb = 2\n"), "S23 the recording ends: the last choice is saved");
    stick("usb1", OLD); __atomic_store_n(&t_rec, 1, __ATOMIC_RELAXED); CHECK(change("support", "standard") && wait_for(SL_SAVED, 6000), "S24 a recording on the other stick is no reason to wait"); __atomic_store_n(&t_rec, 0, __ATOMIC_RELAXED);
    stick("usb1", OLD); CHECK(change("support", "standard"), "S25"); savelog_line_usbstop(); usleep(1200000); CHECK(reads(OLD) && w_n == 0 && savelog_line_said(t, sizeof t) == SL_AT_WORK, "S25 USB STOP: nothing touches a stick for a while"); later(6000); CHECK(wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile = support \nb = 2\n"), "S26 it is still in: then it is written");
    stick("usb1", OLD); change("support", "standard"); savelog_line_usbstop(); sh("rm -rf usb1"); later(7000); CHECK(wait_for(SL_NOT, 6000) && says_("insert the stick") && cfg_is("standard"), "S27 it was pulled out: not saved, and the row says so");
    stick("usb1", OLD); change("support", "standard"); for (int i = 0; i < 20; i++) savelog_line("test_profile", i & 1 ? "support" : "standard", "x"); savelog_line("test_profile", "developer", "standard"); CHECK(wait_for(SL_SAVED, 6000) && reads("a = 1\ntest_profile =developer\nb = 2\n") && w_n == 1, "S28 the knob goes back and forth: one of them is written, the last, once");
    { char t[104]; stick("usb1", OLD); CHECK(savelog_line("tap_timing", "40, -90", "40, -90") == 0, "S31 asked"); char b[400] = ""; for (int i = 0; i < 1200 && !strstr(b, "-90 "); i++) { usleep(5000); b[get(w_file, b, sizeof b - 1)] = 0; } CHECK(reads("a = 1\ntest_profile = standard\nb = 2\ntap_timing = 40, -90  \n") && savelog_line_said(t, sizeof t) == SL_NOTHING && !t[0], "S31 what TAPRR learnt is written, and the row of Test mode says nothing about it"); usleep(300000); }
    { char t[104]; stick("usb1", OLD); CHECK(savelog_line("race_colours", "35", "35") == 0 && savelog_line_busy() == 1 && savelog_line_said(t, sizeof t) == SL_NOTHING, "S32 the cars' colours: busy, and Test mode hears nothing"); for (int i = 0; i < 1200 && savelog_line_busy(); i++) usleep(5000); CHECK(!savelog_line_busy() && reads("a = 1\ntest_profile = standard\nb = 2\nrace_colours = 35       \n"), "S32 written"); usleep(300000); }
    sh("rm -rf usb1"); change("support", "standard"); savelog_line("test_profile", "developer", "support"); CHECK(wait_for(SL_NOT, 6000) && cfg_is("standard"), "S29 two in one go, and no stick: back to the one before both");
    CHECK(threads_gone() && fds() == had, "S30 no thread and no open file is left");
}
int main(void)
{
    snprintf(w_dir, sizeof w_dir, "%s/saveline.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(w_dir)) { printf("no folder\n"); return 1; }
    the_text(); by_chance(); the_stick();
    char c[300]; snprintf(c, sizeof c, "chmod -R u+w %s; rm -rf %s", w_dir, w_dir); system(c);
    RESULT();
}
