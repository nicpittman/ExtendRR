/* host_oldstick_test.c -- ExtendRR: a stick from before the name ExtendRR (src/platform/stick.h, with the real savelog.c and
 * arcade_file.c). ExtendRR.txt counts, RRMODS.txt when there is none. New files go to ExtendRR_LOG, saved scores are read from RRMODS_LOG
 * too, and nothing old is changed. A folder stands for the player's sticks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
static char w_dir[200], w_log[260];
const char *rrp_media_root(void) { return w_dir; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
#undef XRR_LOG
#define XRR_LOG w_log
#include "../src/mods/menu/savelog.c"
#include "../src/mods/arcade/arcade_file.c"

static int sh(const char *c) { char all[1200]; snprintf(all, sizeof all, "cd '%s' && %s", w_dir, c); return system(all) == 0; }
static int log_says(const char *w) { return h_nlog && strstr(h_log[(h_nlog - 1) % 256], w) != NULL; }
static const char *settings(void)        /* what clip.c, movies.c read: the settings file, and which stick */
{
    static char b[400]; char where[320] = ""; long n = savelog_read("ExtendRR.txt", b, 60, where, sizeof where);
    if (n < 0) { snprintf(b, sizeof b, "%ld", n); return b; }
    b[n] = 0; b[strcspn(b, "\n")] = 0; strcat(b, " "); strcat(b, where + strlen(w_dir) + 1); return b;
}
static const char *scores(void) { static char b[100]; int n = arcade_file_read(b, sizeof b - 1); b[n] = 0; b[strcspn(b, "\n")] = 0; return b; }
static int open_files(void) { int n = 0; for (int i = 3; i < 200; i++) n += fcntl(i, F_GETFD) >= 0; return n; }
static void sticks(const char *c) { sh("rm -rf usb1 usb2; mkdir -p usb1/sda1 usb2/sdb1"); if (*c && !sh(c)) CHECK(0, c); }

int main(void)
{
    snprintf(w_dir, sizeof w_dir, "/tmp/oldstick-%d", (int)getpid()); snprintf(w_log, sizeof w_log, "%s/the.log", w_dir); mkdir(w_dir, 0755); sh("echo a line > the.log");
    int before = open_files(); char where[320];

    sticks(""); CHECK(!strcmp(settings(), "-1") && savelog_stick(where, sizeof where) < 0 && save() == NO_STICK, "O1 neither file: no stick with the mods");
    CHECK(!*scores() && arcade_file_save("new\n", 4) < 0 && sh("[ -z \"$(ls usb1/sda1 usb2/sdb1 | grep RRMOD)\" ]"), "O2 nothing is read or written");
    CHECK(xrr_stick_is(-1) == 0 && xrr_stick_saved(-1, "scores.txt") == -1, "O3 no folder: no stick, no file");

    sticks("echo new > usb2/sdb1/ExtendRR.txt"); CHECK(!strcmp(settings(), "new usb2/sdb1"), "O4 ExtendRR.txt: that stick, those settings");
    CHECK(save() == DONE && sh("[ -s usb2/sdb1/ExtendRR_LOG/saved_log-1.txt ]"), "O5 the log goes to ExtendRR_LOG");

    sticks("echo old > usb2/sdb1/RRMODS.txt; mkdir usb2/sdb1/RRMODS_LOG; echo 900 > usb2/sdb1/RRMODS_LOG/scores.txt; ls -lR usb2/sdb1 > was");
    CHECK(!strcmp(settings(), "old usb2/sdb1"), "O6 only RRMODS.txt: that stick, those settings"); CHECK(!strcmp(scores(), "900"), "O7 and the scores that were saved there");
    CHECK(sh("ls -lR usb2/sdb1 | cmp -s - was"), "O8 reading changes nothing");
    CHECK(save() == DONE && !arcade_file_save("950\n", 4) && !strcmp(scores(), "950") && sh("[ -s usb2/sdb1/ExtendRR_LOG/saved_log-1.txt ]"), "O9 new logs and scores go to ExtendRR_LOG, and those scores count from now on");
    CHECK(sh("[ \"$(cat usb2/sdb1/RRMODS_LOG/scores.txt)\" = 900 ] && [ \"$(ls usb2/sdb1/RRMODS_LOG)\" = scores.txt ] && [ \"$(cat usb2/sdb1/RRMODS.txt)\" = old ] && ! [ -e usb2/sdb1/ExtendRR.txt ]"), "O10 the older files are as they were");

    sticks("echo old > usb2/sdb1/RRMODS.txt; echo new > usb2/sdb1/ExtendRR.txt; mkdir usb2/sdb1/RRMODS_LOG usb2/sdb1/ExtendRR_LOG; echo 900 > usb2/sdb1/RRMODS_LOG/scores.txt");
    CHECK(!strcmp(settings(), "new usb2/sdb1"), "O11 both on one stick: ExtendRR.txt counts"); CHECK(!strcmp(scores(), "900"), "O12 the new folder has no scores yet: the older ones");
    sh("echo 990 > usb2/sdb1/ExtendRR_LOG/scores.txt"); CHECK(!strcmp(scores(), "990"), "O13 both have some: the new folder's");

    for (int i = 0; i < 2; i++) {                 /* whichever the player lists first */
        sticks(i ? "echo old > usb1/sda1/RRMODS.txt; echo new > usb2/sdb1/ExtendRR.txt" : "echo new > usb1/sda1/ExtendRR.txt; echo old > usb2/sdb1/RRMODS.txt");
        CHECK(!strcmp(settings(), i ? "new usb2/sdb1" : "new usb1/sda1"), "O14 two sticks, an older one and a new one: the new one");
        CHECK(!arcade_file_save("5\n", 2) && sh(i ? "[ -e usb2/sdb1/ExtendRR_LOG/scores.txt ] && ! [ -e usb1/sda1/ExtendRR_LOG ]" : "[ -e usb1/sda1/ExtendRR_LOG/scores.txt ] && ! [ -e usb2/sdb1/ExtendRR_LOG ]"), "O15 and the scores go there");
    }
    sticks("echo old > usb1/sda1/RRMODS.txt; echo old > usb2/sdb1/RRMODS.txt"); CHECK(arcade_file_save("5\n", 2) < 0 && log_says("two sticks"), "O16 two older ones: no scores are written, as before");
    sticks("echo new > usb1/sda1/ExtendRR.txt; echo new > usb2/sdb1/ExtendRR.txt"); CHECK(arcade_file_save("5\n", 2) < 0 && log_says("two sticks"), "O17 two new ones: the same");

    sticks("mkdir flash; echo secret > flash/scores.txt; echo old > usb1/sda1/RRMODS.txt; ln -s ../../flash usb1/sda1/RRMODS_LOG"); CHECK(!*scores(), "O18 RRMODS_LOG is a link to somewhere else: not followed");
    sticks("ln -s ../../the.log usb1/sda1/ExtendRR.txt; echo old > usb2/sdb1/RRMODS.txt"); CHECK(!strcmp(settings(), "old usb2/sdb1"), "O19 ExtendRR.txt is a link: it does not count");
    CHECK(savelog_read("other.txt", where, 9, where + 20, 300) == -2, "O20 another file that is not there is not looked for under an older name");
    sticks("echo old > usb1/sda1/RRMODS.txt; echo mid > usb2/sdb1/RRMODX.txt; mkdir usb2/sdb1/RRMODX_LOG; echo 77 > usb2/sdb1/RRMODX_LOG/scores.txt");      /* OLD_NAME */
    CHECK(!strcmp(settings(), "mid usb2/sdb1") && !strcmp(scores(), "77"), "O22 the name in between, RRMODX: it goes before RRMODS, with what was saved there");      /* OLD_NAME */
    sticks("echo mid > usb1/sda1/RRMODX.txt; echo new > usb2/sdb1/ExtendRR.txt"); CHECK(!strcmp(settings(), "new usb2/sdb1"), "O23 and ExtendRR before both");      /* OLD_NAME */
    CHECK(open_files() == before, "O21 nothing stays open");
    sh("rm -rf usb1 usb2 flash was the.log"); rmdir(w_dir);
    RESULT();
}
