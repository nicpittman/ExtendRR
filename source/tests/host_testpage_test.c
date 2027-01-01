/* host_testpage_test.c -- ExtendRR: what the performance profile reads (src/mods/profile/pf_proc.c): every source missing, empty,
 * cut off at every letter, odd or without an end; and the numbers of a real two-core Linux 3.0 text.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
static char t_root[200];
int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "profile_root") || !t_root[0]) return 0; snprintf(o, n, "%s", t_root); return 1; }
#include "../src/mods/profile/pf_proc.c"

static const char STAT[] = "cpu  100 5 50 800 10 2 3 0 0 0\ncpu0 60 5 30 390 10 2 3 0 0 0\ncpu1 40 0 20 410 0 0 0 0 0 0\nintr 123456 1 2 3\nctxt 98765\nbtime 1\nprocesses 100\nprocs_running 3\nprocs_blocked 1\n";
static const char TASK[] = "412 (gui (task) x) R 1 2 3 0 -1 64 10 0 0 0 777 88 0 0 -61 0 40 0 5 1000 20 4294967295 0 0 0 0 0 0 0 0 0 0 0 0 -1 1 60 2 0 0 0\n";
static const char SCHED[] = "gui_task (412, #threads: 60)\n---------\nse.exec_start                      :       5000.123456\nse.sum_exec_runtime                :      81234.056789\nse.nr_migrations   :  4\nnr_switches                        :                 900\nnr_voluntary_switches              :                 800\nnr_involuntary_switches            :                 100\nprio                               :                   39\n";
static const char IRQS[] = "           CPU0       CPU1       \n 29:    1000200     999300       GIC  twd\n 34:       5012          0       GIC  sdma \"x\"\nIPI0:         12         34  Rescheduling interrupts\nErr:          0\n\n  no colon here\n";
static void put(const char *path, const char *t, size_t n)
{
    char p[400], c[500]; snprintf(p, sizeof p, "%s%s", t_root, path); snprintf(c, sizeof c, "mkdir -p \"$(dirname '%s')\"", p); if (system(c)) return;
    FILE *f = fopen(p, "wb"); if (!f) return; if (n) fwrite(t, 1, n, f); fclose(f);
}
#define PUT(path, t) put(path, t, strlen(t))

static int same(const struct pf_task *a, const struct pf_task *b) { return !memcmp(a, b, sizeof *a); }
int main(void)
{
    struct pf_cores c; struct pf_task t[8], one; struct pf_irq q[8]; char b[300]; int ok;
    snprintf(t_root, sizeof t_root, "/tmp/tp_host_%d", (int)getpid()); mkdir(t_root, 0700);
    /* nothing there at all */
    CHECK(pf_read("/proc/stat", b, sizeof b) == -1 && !b[0] && !pf_tasks(t, 8) && pf_number("/proc/none", -7) == -7, "T1 no file: said so, nothing guessed");
    CHECK(!pf_stat("", &c) && !c.n && !pf_irqs("", q, 8) && !pf_task_stat("", &one), "T3 empty texts");
    /* real ones */
    CHECK(pf_stat(STAT, &c) && c.n == 2 && c.user[0] == 65 && c.sys[0] == 30 && c.idle[0] == 400 && c.irq[0] == 2 && c.soft[0] == 3 && c.all[0] == 500 && c.all[1] == 470 && c.switches == 98765 && c.interrupts == 123456 && c.wants == 3 && c.stuck == 1, "T4 both cores");
    CHECK(pf_task_stat(TASK, &one) && one.tid == 412 && !strcmp(one.name, "gui (task) x") && one.state == 'R' && one.user == 777 && one.sys == 88 && one.core == 1 && one.prio == 60, "T5 a thread, with brackets in its name");
    pf_task_more(SCHED, &one); CHECK(one.us == 81234056 && one.free_ == 800 && one.forced == 100, "T6 its time to the microsecond, and its switches");
    memset(&one, 0, sizeof one); pf_task_more("Name: x\nvoluntary_ctxt_switches:\t7\nnonvoluntary_ctxt_switches:\t9\n", &one); CHECK(!one.us && one.free_ == 7 && one.forced == 9, "T7 another kernel's text for the same");
    CHECK(pf_irqs(IRQS, q, 8) == 4 && !strcmp(q[0].id, "29") && q[0].n[0] == 1000200 && q[0].n[1] == 999300 && !strcmp(q[0].what, "GIC twd") && !strchr(q[1].what, '"') && !strcmp(q[2].id, "IPI0") && q[2].n[1] == 34, "T8 interrupts");
    CHECK(pf_irqs(IRQS, q, 2) == 2, "T9 no more than there is room for");
    /* cut off at every letter: never past the end (the memory checker looks on), and never a wrong thread */
    ok = 1;
    for (size_t i = 0; i < sizeof STAT; i++) { char *p = strndup(STAT, i); pf_stat(p, &c); free(p); }
    for (size_t i = 0; i < sizeof TASK; i++) { char *p = strndup(TASK, i); if (pf_task_stat(p, &one)) ok &= one.tid == 412 && one.user <= 777; free(p); }
    for (size_t i = 0; i < sizeof SCHED; i++) { char *p = strndup(SCHED, i); pf_task_more(p, &one); pf_word(p, "prio", b, sizeof b); free(p); }
    for (size_t i = 0; i < sizeof IRQS; i++) { char *p = strndup(IRQS, i); ok &= pf_irqs(p, q, 8) <= 4; free(p); }
    CHECK(ok, "T10 every text cut off at every letter");
    static const char *const ODD[] = { "cpu0", "cpu0 ", "cpu0 x y z\n", "cpu0 99999999999999999999999999 1 1 1\n", "cpu0 -5 1\n", "\n\n\n", "intr\nctxt\n", "CPU0", "CPU0\n:\n", "CPU0\n12345678901: 1\n", "1 ()", "1 ( ) ", "0 (x) S 1", "1 )x( S 1", "7 (x) S", "se.sum_exec_runtime", "se.sum_exec_runtime :", "se.sum_exec_runtime : .", "\xff\xfe\xfd(\xff) \xff" };
    for (unsigned i = 0; i < sizeof ODD / sizeof *ODD; i++) { char *p = strdup(ODD[i]); pf_stat(p, &c); pf_irqs(p, q, 8); pf_task_stat(p, &one); pf_task_more(p, &one); pf_word(p, "CPU0", b, 4); free(p); }
    srand(5); for (int r = 0; r < 20000; r++) { char p[300]; const char *from = r % 4 == 0 ? STAT : r % 4 == 1 ? TASK : r % 4 == 2 ? SCHED : IRQS; snprintf(p, sizeof p, "%s", from); for (int i = 0; i < 6; i++) p[rand() % strlen(p)] = (char)(1 + rand() % 255); pf_stat(p, &c); pf_irqs(p, q, 8); pf_task_stat(p, &one); pf_task_more(p, &one); }
    CHECK(1, "T11 odd texts and 20,000 with wrong letters in them");
    /* files */
    PUT("/proc/self/task/412/stat", TASK); PUT("/proc/self/task/412/sched", SCHED); PUT("/proc/self/task/413/stat", "413 (b) S 1 2 3 0 -1 64 10 0 0 0 5 6 0 0 20 0 40 0 5 1000 20 0 0 0 0 0 0 0 0 0 0 0 0 0 -1 0 0 0 0\n"); PUT("/proc/self/task/413/status", "voluntary_ctxt_switches:\t3\n");
    PUT("/proc/self/task/414/stat", ""); PUT("/proc/self/task/abc/stat", TASK); PUT("/proc/self/task/12345678901234/stat", TASK);
    int n = pf_tasks(t, 8), g = -1, h = -1; for (int i = 0; i < n; i++) { if (t[i].tid == 412) g = i; if (t[i].tid == 413) h = i; }
    CHECK(n == 2 && g >= 0 && h >= 0 && t[g].us == 81234056 && !t[h].us && t[h].free_ == 3 && t[h].core == 0, "T12 threads from a folder: one that has just ended and other names are left out");
    CHECK(pf_tasks(t, 1) == 1, "T13 more threads than there is room for");
    /* only /proc: whatever else is asked for is refused before anything is opened (a driver's file may switch something on) */
    PUT("/sys/class/thermal/thermal_zone0/temp", "57\n"); PUT("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", "996000\n"); PUT("/dev/x", "1\n"); PUT("/proc/self/x", "5\n");
    static const char *const NOT[] = { "/sys/class/thermal/thermal_zone0/temp", "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", "/dev/x", "/proc/../sys/class/thermal/thermal_zone0/temp", "/proc/self/../../dev/x", "/proc", "", "proc/self/x" };
    ok = 1; for (unsigned i = 0; i < sizeof NOT / sizeof *NOT; i++) { snprintf(b, sizeof b, "old"); ok &= pf_read(NOT[i], b, sizeof b) == -1 && !b[0]; }
    CHECK(ok && pf_number("/proc/self/x", 0) == 5, "T14 nothing outside /proc is opened, by no way round either");
    PUT("/proc/n", "-1\n"); int minus = pf_number("/proc/n", 9) == -1; PUT("/proc/n", "99999999999\n"); CHECK(minus && pf_number("/proc/n", 9) == 9, "T19 a number below zero, and one that is too big");
    /* things that are no file: a folder, a pipe nobody writes to */
    char p[400]; snprintf(p, sizeof p, "%s/proc/pipe", t_root); mkfifo(p, 0600); snprintf(p, sizeof p, "%s/proc/dir", t_root); mkdir(p, 0700);
    CHECK(pf_read("/proc/pipe", b, sizeof b) <= 0 && pf_read("/proc/dir", b, sizeof b) == -1 && !b[0], "T20 a pipe does not hold it up, a folder is no text");
    char big[5000]; memset(big, 'x', sizeof big); put("/proc/big", big, sizeof big); CHECK(pf_read("/proc/big", b, sizeof b) == (int)sizeof b - 1 && strlen(b) == sizeof b - 1, "T21 a long file: what fits");
    pf_word("Processor\t: ARMv7 \"x\" (v7l)\nHardware : y\n", "Processor", b, sizeof b); CHECK(!strcmp(b, "ARMv7 ?x? (v7l)"), "T22 a word, without quotes"); pf_word("Processor\n", "Processor", b, sizeof b); CHECK(!b[0], "T23 no colon: nothing");
    (void)same; snprintf(p, sizeof p, "rm -rf '%s'", t_root); if (system(p)) {}
    RESULT();
}
