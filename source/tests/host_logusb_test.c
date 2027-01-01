/* host_logusb_test.c -- ExtendRR: the log that goes to the stick by itself (src/mods/menu/logusb.c with the real savelog.c). A folder
 * stands for the player's sticks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include <sys/stat.h>
static char w_dir[200], w_log[260], t_said[400];
static int w_err, w_after, w_n, w_short, t_on;           /* writes fail with this errno after so many; at most so many bytes at once */
static ssize_t w_write(int fd, const void *p, size_t n)
{
    int k = __atomic_add_fetch(&w_n, 1, __ATOMIC_RELAXED), e = __atomic_load_n(&w_err, __ATOMIC_RELAXED), m = __atomic_load_n(&w_short, __ATOMIC_RELAXED);
    if (e && k > w_after) { errno = e; return -1; }
    return write(fd, p, m && n > (size_t)m ? (size_t)m : n);
}
const char *rrp_media_root(void) { return w_dir; }
int xrr_cfg_on(const char *k, int d) { return !strcmp(k, "log_usb") ? t_on : d; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
#undef XRR_LOG
#define XRR_LOG w_log
#include "../src/platform/media.h"
int rrp_file_stat(const char *path, struct rrp_fst *o)
{
    struct stat k;
    if (stat(path, &k) || !S_ISREG(k.st_mode)) return -1;
    o->dev = k.st_dev; o->ino = k.st_ino; o->size = k.st_size; o->mtime = (uint32_t)k.st_mtime;
    return 0;
}
static int t_rec; int rrp_stock_records(void) { return t_rec; }
int rrp_media_kind(const char *dir) { return strstr(dir, "/usb2/") ? 3 : strstr(dir, "/usb1/") ? 2 : 0; }
static int t_lines;
static void line(const char *m) { FILE *f = fopen(w_log, "a"); fprintf(f, "%d tid=7 %s\n", 1000 + t_lines++, m); fclose(f); }
#include "../src/ask/warn.h"
static int t_says; static char t_words[40];
int xrr_warn_say(const struct xrr_warn *w) { t_says++; snprintf(t_words, sizeof t_words, "%s", w->words); return strlen(w->words) <= 28 && (!w->plain || strlen(w->plain) <= 62) && w->ms > 0 && strlen(w->id) <= 11; }
static int t_sheet; int fp_sheet(char *b, size_t n) { return t_sheet ? snprintf(b, n, "0 tid=0 FINGERPRINT sheet=2\n0 tid=0 FINGERPRINT player=~a1b2c3\n") : 0; }
#include "../src/mods/menu/savelog.c"
#undef DONE
#undef FAILED
#define copy lu_copy
#define write w_write
static long t_room = 4000; static int t_asked; static long t_free_mb(int dir) { t_asked++; return dir < 0 ? -1 : t_room; }
#define LOGUSB_ROOM t_free_mb
#include "../src/mods/menu/logusb.c"
#undef write

static int sh(const char *c) { char all[1200]; snprintf(all, sizeof all, "cd %s && %s", w_dir, c); return system(all) == 0; }
static void grow(int kb) { FILE *f = fopen(w_log, "a"); for (long n = 0; n < kb * 1024L;) n += fprintf(f, "%d tid=9 LINE number %d %.*s\n", 1000 + t_lines, t_lines, t_lines % 80, "................................................................................"), t_lines++; fclose(f); }
static void all(void) { for (int i = 0; i < 400 && step() == MORE_MS; i++) { } }
/* the parts, without what each one repeats, are the log */
static int same(const char *stick, int nr)
{
    char c[700]; snprintf(c, sizeof c, "D=%s/ExtendRR_LOG; cp $D/log-%d.txt whole; i=2; while [ -e $D/log-%d-part$i.txt ]; do grep -q \"^0 tid=0 LOGUSB_PART $i$\" $D/log-%d-part$i.txt || exit 1; "
        "head -1 the.log > a; head -1 $D/log-%d-part$i.txt | cmp -s - a || exit 1; sed '1,/LOGUSB_PART/d' $D/log-%d-part$i.txt >> whole; i=$((i+1)); done; cmp -s whole the.log", stick, nr, nr, nr, nr, nr);
    return sh(c);
}
static int open_files(void) { int n = 0; char l[40], t[400]; for (int i = 3; i < 200; i++) { snprintf(l, sizeof l, "/proc/self/fd/%d", i); ssize_t k = readlink(l, t, sizeof t - 1); if (k > 0) { t[k] = 0; n += strstr(t, w_dir) != NULL; } } return n; }

int main(void)
{
    snprintf(w_dir, sizeof w_dir, "/tmp/logusb-%d", (int)getpid()); snprintf(w_log, sizeof w_log, "%s/the.log", w_dir); mkdir(w_dir, 0755); (void)t_said;
    sh("mkdir -p usb1/sda usb2/sdb && echo x > usb2/sdb/ExtendRR.txt"); line("extendrr v1 loaded"); line("CORE_READY"); grow(20);
    CHECK(init() == 0 && !xrr_logusb_number(), "U1 off: nothing"); poll(); usleep(50000); CHECK(sh("! [ -e usb2/sdb/ExtendRR_LOG ]"), "U2 and no folder, no thread");
    all(); CHECK(same("usb2/sdb", 1) && sh("! [ -e usb1/sda/ExtendRR_LOG ]") && log_has("LOGUSB goes to ExtendRR_LOG/log-1.txt"), "U3 the first time: all of it, on the stick with ExtendRR.txt");
    CHECK(open_files() == 0, "U4 nothing on the stick stays open");
    int n = w_n; step(); CHECK(w_n == n, "U5 nothing new: the stick is left alone");
    sh("ls -i usb2/sdb/ExtendRR_LOG/log-1.txt > ino"); for (int i = 0; i < 30; i++) { grow(1); step(); } CHECK(same("usb2/sdb", 1) && sh("ls -i usb2/sdb/ExtendRR_LOG/log-1.txt | cmp -s - ino && [ $(ls usb2/sdb/ExtendRR_LOG | wc -l) -eq 1 ]"), "U6 what is new goes behind it, in the same file");
    { FILE *f = fopen(w_log, "a"); fputs("5 tid=1 half a li", f); fclose(f); } t_asked = 0; step(); CHECK(sh("! grep -q 'half a' usb2/sdb/ExtendRR_LOG/log-1.txt") && !t_asked, "U7 half a line waits, and the stick is left alone"); { FILE *f = fopen(w_log, "a"); fputs("ne\n", f); fclose(f); } step(); CHECK(same("usb2/sdb", 1), "U8 until it is whole");
    grow(3000); all(); CHECK(same("usb2/sdb", 1) && sh("cd usb2/sdb/ExtendRR_LOG && [ $(ls | wc -l) -ge 3 ] && for f in *; do [ $(wc -c < $f) -le 1048576 ] && grep -q '^1000 tid=7 extendrr v1 loaded$' $f || exit 1; done"), "U9 a long log: more files, none over 1 MB, each with the first lines, and not a line is lost");
    t_rec = 1; n = w_n; grow(5); CHECK(step() == 5000 && w_n == n && open_files() == 0, "U9b the player records to USB2: the log waits, nothing is written there"); t_rec = 0; all(); CHECK(same("usb2/sdb", 1), "U9c and has all of it after that");
    /* little room: a recording needs it more */
    t_room = 15; n = w_n; grow(4); CHECK(step() == 30000 && w_n == n && open_files() == 0 && log_has("LOGUSB not written: less than 16 MB left"), "U9d 15 MB free: nothing is written, and the log says it");
    step(); step(); CHECK(w_n == n && log_has("less than 16 MB") == 1, "U9e once"); t_room = 16; all(); CHECK(same("usb2/sdb", 1) && log_has("LOGUSB goes on"), "U9f 16 MB: it goes on, not a line is lost");
    /* the stick is full, then not */
    w_after = 1; w_n = 0; w_short = 700; w_err = ENOSPC; grow(8); step(); CHECK(log_has("LOGUSB not written: No space left"), "U10 the stick is full: said"); step(); w_err = 0; grow(8); all(); w_short = 0;
    CHECK(same("usb2/sdb", 1) && log_has("LOGUSB goes on"), "U11 there is room again: it goes on, no line twice, none lost");
    /* out, and another one in */
    CHECK(!t_says, "U11b nothing is said for a full stick: the log has it"); 
    sh("mv usb2/sdb away"); grow(5); CHECK(step() == 5000 && log_has("LOGUSB not written: no stick"), "U12 no stick: said"); grow(5); sh("mv away usb2/sdb"); all(); CHECK(same("usb2/sdb", 1), "U13 the same stick is back: the rest");
    CHECK(t_says == 2 && !strcmp(t_words, "LOG CONTINUES"), "U13b the screen says it once when the stick is out, once when it goes on");
    sh("mv usb2/sdb away; mkdir -p usb1/sda/ExtendRR_LOG; echo x > usb1/sda/ExtendRR.txt; echo old > usb1/sda/ExtendRR_LOG/log-1.txt"); grow(3); all();
    CHECK(same("usb1/sda", 2) && xrr_logusb_number() == 0 && sh("[ \"$(cat usb1/sda/ExtendRR_LOG/log-1.txt)\" = old ]"), "U14 another stick: all of it, under a free number; the old file there is not touched");
    /* the thread */
    SET(g_every, 60); t_on = 1; init(); poll(); poll(); CHECK(g_alive && xrr_logusb_number() == 2, "U15 on: the thread"); for (int i = 0; i < 20; i++) { grow(2); usleep(20000); } usleep(500000); CHECK(same("usb1/sda", 2), "U16 it keeps up by itself");
    SET(g_every, 60000); usleep(200000); grow(2); live(0); for (int i = 0; i < 100 && GET(g_alive); i++) usleep(20000); CHECK(!GET(g_alive) && same("usb1/sda", 2) && !xrr_logusb_number(), "U17 off: the last lines go out, the thread is gone");
    CHECK(open_files() == 0, "U18 and nothing is open");
    /* what this player is, at the top of each file */
    { const char *top = "for f in $(ls | grep -E '%s'); do [ \"$(head -2 $f | cut -c1-19 | uniq -c | tr -s ' ')\" = ' 2 0 tid=0 FINGERPRINT' ] && [ $(grep -c FINGERPRINT $f) = 2 ] || exit 1; grep -v FINGERPRINT $f > x; mv x $f; done"; char c[600], d[700];
      t_sheet = 1; memset(&F, 0, sizeof F); grow(1500); all(); snprintf(c, sizeof c, top, "^log-3"); snprintf(d, sizeof d, "cd usb1/sda/ExtendRR_LOG && [ -e log-3-part2.txt ] && %s", c); CHECK(sh(d), "U19 the player's sheet is the first of every part, once");
      CHECK(same("usb1/sda", 3), "U20 and after it the log, not a line lost"); CHECK(sh("for f in usb1/sda/ExtendRR_LOG/log-3*; do [ $(wc -c < $f) -le 1048576 ] || exit 1; done"), "U21 no part is longer for it");
      CHECK(save() == DONE && sh("f=usb1/sda/ExtendRR_LOG/saved_log-1.txt; [ \"$(head -1 $f)\" = '0 tid=0 FINGERPRINT sheet=2' ] && grep -v FINGERPRINT $f | cmp -s - the.log"), "U22 Save log has it too, then all of the log"); }
    sh("rm -rf usb1 usb2 away the.log whole a ino"); rmdir(w_dir);
    RESULT();
}
