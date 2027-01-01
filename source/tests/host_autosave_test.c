/* host_autosave_test.c -- ExtendRR: a test's result on the stick (src/mods/menu/savenow.c with the real savelog.c), and the log and
 * telemetry that are saved by themselves while nothing plays (src/mods/telemetry/autosave.c). A folder stands for the player's sticks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
static char w_dir[200], w_log[260], w_cfg[16] = "";
static int w_err, w_after, w_n, w_slow;                 /* writes fail with this errno after so many; or each takes so long */
static ssize_t w_write(int fd, const void *p, size_t n)
{
    int k = __atomic_add_fetch(&w_n, 1, __ATOMIC_RELAXED), e = __atomic_load_n(&w_err, __ATOMIC_RELAXED), s = __atomic_load_n(&w_slow, __ATOMIC_RELAXED);
    if (s) usleep((unsigned)s);
    if (e && k > w_after) { errno = e; return -1; }
    return write(fd, p, n);
}
const char *rrp_media_root(void) { return w_dir; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { return !strcmp(k, "log_autosave") && w_cfg[0] ? !strcmp(w_cfg, "on") : d; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
#undef XRR_LOG
#define XRR_LOG w_log
#define write w_write
#include <sys/stat.h>
#include "../src/platform/media.h"
int rrp_file_stat(const char *path, struct rrp_fst *o)     /* media.c's is a call of the player's own kernel */
{
    struct stat k;
    if (stat(path, &k) || !S_ISREG(k.st_mode)) return -1;
    o->dev = k.st_dev; o->ino = k.st_ino; o->size = k.st_size; o->mtime = (uint32_t)k.st_mtime;
    return 0;
}
#include "../src/mods/menu/savelog.c"
#undef DONE
#undef FAILED
#define g_mx now_mx
#define g_st now_st
#include "../src/mods/menu/savenow.c"
#undef g_mx
#undef g_st
#define worker auto_worker
#define save auto_save
#define head auto_head
#include "../src/mods/telemetry/autosave.c"
#undef worker
#undef save
#undef head
#undef write
/* the telemetry: a file with a count */
static int w_tele, w_over;
static int tele(int dir, const char *name)
{
    int fd = openat(dir, name, O_WRONLY | O_CREAT | O_TRUNC, 0644); char b[40];
    if (fd < 0) return -1;
    int n = snprintf(b, sizeof b, "take %d", __atomic_add_fetch(&w_tele, 1, __ATOMIC_RELAXED)), bad = w_write(fd, b, (size_t)n) != n, e = errno;
    close(fd); if (bad) unlinkat(dir, name, 0);
    errno = e; return bad ? -1 : 1;
}
int xrr_tele_save(int dir) { static int n; char t[40]; snprintf(t, sizeof t, "session-%d.rrt", ++n); return tele(dir, t); }
int xrr_tele_save_over(int dir, const char *name, const volatile int *halt) { char t[60]; snprintf(t, sizeof t, "%s.rrt", name); w_over++; if (__atomic_load_n(halt, __ATOMIC_RELAXED)) { errno = ECANCELED; return -1; } return tele(dir, t); }

static int g_fail, g_pass;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); if (ok) g_pass++; else g_fail++; }
static int sh(const char *fmt, ...) { char c[900], f[1000]; va_list a; va_start(a, fmt); vsnprintf(c, sizeof c, fmt, a); va_end(a); snprintf(f, sizeof f, "cd '%s' && { %s; }", w_dir, c); return system(f) == 0; }
static int now_done(void) { for (int i = 0; i < 400 && xrr_save_state() == 1; i++) usleep(10000); return xrr_save_state(); }
static void grow(int lines) { FILE *f = fopen(w_log, "a"); static int n; while (lines--) fprintf(f, "%d tid=1 LINE of the log, number %d\n", 1000 + n, n), n++; fclose(f); }
static long w_t = 1000000;
static int busy_now(void) { return __atomic_load_n(&g_busy, __ATOMIC_ACQUIRE) == 1; }
static void rest(long ms, int plays, unsigned act, unsigned news)      /* so much time goes by, a round every 250 ms */
{
    for (long e = w_t + ms; w_t < e;) { w_t += 250; xrr_autosave_poll(w_t, plays, act, news); if (!w_slow) while (busy_now()) usleep(1000); }
}
int main(void)
{
    snprintf(w_dir, sizeof w_dir, "/tmp/xrr_autosave_XXXXXX"); if (!mkdtemp(w_dir)) return 2;
    snprintf(w_log, sizeof w_log, "%s/the.log", w_dir); grow(200);
    /* ---- the call of the tests ---- */
    check(!xrr_save_state() && !xrr_save_said()[0], "S0 nobody asked: nothing is said");
    check(xrr_save_now("TEST") == 0 && now_done() == -1 && !strcmp(xrr_save_said(), "NOT SAVED: NO STICK WITH ExtendRR.TXT"), "S1 no stick with the mods: said plainly");
    sh("mkdir -p usb1/sda usb2/sdb && echo x > usb2/sdb/ExtendRR.txt");
    check(xrr_save_now("TEST") == 0 && !strcmp(xrr_save_said(), "SAVING TO USB") && now_done() == 2 && !strcmp(xrr_save_said(), "SAVED TO USB"), "S2 SAVING TO USB, then SAVED TO USB");
    check(sh("cmp -s the.log usb2/sdb/ExtendRR_LOG/saved_log-1.txt && test -s usb2/sdb/ExtendRR_LOG/session-1.rrt && ! ls usb1/sda/ExtendRR_LOG 2>/dev/null"), "S3 log and telemetry, both on the stick with the mods, the log byte for byte");
    w_slow = 3000; xrr_save_now("ONE"); usleep(20000); grow(50); xrr_save_now("TWO"); xrr_save_now("THREE"); int a = now_done(); w_slow = 0;
    check(a == 2 && sh("f=$(ls -t usb2/sdb/ExtendRR_LOG/saved_log-*.txt | head -1); grep -q 'number 249$' $f; test $(ls usb2/sdb/ExtendRR_LOG/saved_log-*.txt | wc -l) -eq 3"), "S4 two more while one is written: one more file, with everything in it");
    static const struct { int e; const char *t; } W[] = { { ENOSPC, "NOT SAVED: THE STICK IS FULL" }, { EROFS, "NOT SAVED: THE STICK IS WRITE PROTECTED" }, { EIO, "NOT SAVED: THE STICK DOES NOT ANSWER" } };
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) {
        char t[90]; w_n = 0; w_after = k; w_err = W[i].e; xrr_save_now("TEST"); int r = now_done(); w_err = 0;
        snprintf(t, sizeof t, "S5 write %d fails: %s", k + 1, W[i].t);
        check(r == -1 && !strcmp(xrr_save_said(), W[i].t) && strlen(W[i].t) <= 44, t);
    }
    check(sh("for f in usb2/sdb/ExtendRR_LOG/saved_log-*.txt; do n=$(wc -c < $f); head -c $n the.log | cmp -s - $f || exit 1; [ $n -gt 5000 ] || exit 1; done"), "S6 no half log is left");
    sh("cd usb2/sdb/ExtendRR_LOG && for i in $(seq 1 99); do [ -e saved_log-$i.txt ] || echo old > saved_log-$i.txt; done");
    check(xrr_save_now("TEST") == 0 && now_done() == -1 && !strcmp(xrr_save_said(), "NOT SAVED: 99 LOGS ARE ON THE STICK"), "S7 all numbers are taken");
    sh("rm -r usb2/sdb/ExtendRR_LOG");
    /* ---- by itself ---- */
    #define L "usb2/sdb/ExtendRR_LOG/"
    rest(29000, 0, 1, 10); check(!sh("test -e " L), "A1 29 s of quiet: nothing yet");
    rest(1500, 0, 1, 10); check(sh("test $(ls " L " | tr '\\n' ' ' | sed 's/ /,/g') = auto_log-1.txt,auto_session-1.rrt, && cmp -s the.log " L "auto_log-1.txt"), "A2 30 s: the log and the telemetry, one file each");
    int n = w_over; rest(400000, 0, 1, 11); check(w_over == n, "A3 nothing new: nothing is written, however long it stands");
    grow(10); rest(10000, 0, 1, 11); check(w_over == n, "A4 a few lines of the log are not worth it");
    rest(60000, 0, 1, 12); check(w_over == n + 1 && sh("test $(ls " L " | wc -l) -eq 2 && cmp -s the.log " L "auto_log-1.txt"), "A5 something new: the same two files, replaced");
    rest(240000, 0, 1, 20); check(w_over == n + 1, "A6 more, but the last was 4 minutes ago"); rest(70000, 0, 1, 20); check(w_over == n + 2, "A7 after 5 minutes it comes");
    rest(900000, 1, 1, 90); check(w_over == n + 2, "A8 a deck plays for 15 minutes: never");
    rest(29000, 0, 1, 90); check(w_over == n + 2, "A9 it stopped 29 s ago: not yet");
    for (int i = 0; i < 40; i++) rest(10000, 0, 2 + (unsigned)i, 91); check(w_over == n + 2, "A10 a key, or a song that is loaded, every 10 s: not in between");
    rest(31000, 0, 41, 91); check(w_over == n + 3, "A11 and then it is");
    /* given up in the middle */
    grow(12000); sh("cp " L "auto_log-1.txt was"); w_slow = 4000; rest(301000, 0, 41, 130); int b = busy_now(); xrr_autosave_halt(); for (int i = 0; i < 300 && busy_now(); i++) usleep(1000);
    check(b && !busy_now() && sh("cmp -s was " L "auto_log-1.txt && ! ls " L "*.tmp 2>/dev/null"), "A12 a key while it writes: it ends at once, the older file is whole, no half one"); w_slow = 0;
    rest(31000, 0, 42, 130); check(sh("cmp -s the.log " L "auto_log-1.txt"), "A13 30 s later it is made good");
    w_err = ENOSPC; w_n = 0; w_after = 2; grow(100); sh("cp " L "auto_log-1.txt was"); rest(301000, 0, 42, 140); w_err = 0;
    check(sh("cmp -s was " L "auto_log-1.txt && ! ls " L "*.tmp 2>/dev/null") && log_has("AUTOSAVE not done: No space"), "A14 the stick is full: the older file stays whole");
    /* another stick, on which somebody else's number 1 is */
    sh("mv usb2/sdb/ExtendRR_LOG kept; mkdir usb2/sdb/ExtendRR_LOG; seq 1 2000 > " L "auto_log-1.txt; echo t > " L "auto_session-2.rrt; cp " L "auto_log-1.txt other; echo half > " L "auto_log-3.tmp");
    rest(301000, 0, 42, 150); check(sh("cmp -s other " L "auto_log-1.txt && test \"$(cat " L "auto_session-2.rrt)\" = t && cmp -s the.log " L "auto_log-3.txt && test -s " L "auto_session-3.rrt && ! ls " L "*.tmp 2>/dev/null"), "A15 another stick: the first number nobody has, a half file of a power cut goes");
    snprintf(w_cfg, sizeof w_cfg, "off"); n = w_over; rest(900000, 0, 42, 999); check(w_over == n, "A16 log_autosave = off: never"); w_cfg[0] = 0;
    sh("rm usb2/sdb/ExtendRR.txt"); rest(301000, 0, 42, 1000); check(w_over == n && log_has("AUTOSAVE not done: no stick"), "A17 no stick with the mods: said once in the log");
    char c[260]; snprintf(c, sizeof c, "rm -r '%s'", w_dir); if (system(c)) {}
    printf("\nRESULT %s (%d checks, %d failures)\n", g_fail ? "FAIL" : "ALL_PASS", g_pass + g_fail, g_fail);
    return g_fail != 0;
}
