/* host_pfwhere_test.c: what runs in the player and where its busy threads are (src/mods/profile/pf_mem.c, pf_where.c), read from a made-up
 * /proc. Names of songs that are mapped must never come out. Made for tools/test_host.sh.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later (see LICENSE). */
#include "../src/core/xrr.h"
#include "../src/mods/profile/pf.h"
#include <sys/stat.h>
#include <dirent.h>

static int g_n, g_bad;
#define CHECK(c, what) do { g_n++; if (!(c)) { g_bad++; printf("FAIL %s\n", what); } } while (0)
static char t_root[200], t_out[65536]; static size_t t_len; static long t_now; static int t_stop = -1, t_cores[16], t_nc; static unsigned long t_mask = 2;

int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "profile_root")) return 0; snprintf(o, n, "%s", t_root); return 1; }
long xrr_now_ms(void) { return t_now += 5; }
void xrr_log(const char *f, ...) { (void)f; }
unsigned long xrr_thread_affinity(void) { return t_mask; }
int xrr_thread_set_affinity(unsigned long m) { t_mask = m; if (t_nc < 16) t_cores[t_nc++] = (int)m; return 0; }
int pf_go_on(void) { return t_stop >= 0 && t_stop-- == 0; }
void pf_say(const char *f, ...) { char b[600]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a); CHECK(n < 380, "a line is not too long"); t_len += (size_t)snprintf(t_out + t_len, sizeof t_out - t_len, "%s\n", b); }

static void file(const char *name, const char *text)
{
    char p[400]; snprintf(p, sizeof p, "%s/proc/%s", t_root, name);
    for (char *c = p + strlen(t_root) + 1; (c = strchr(c, '/')); c++) { *c = 0; mkdir(p, 0755); *c = '/'; }
    FILE *f = fopen(p, "w"); if (!f) { perror(p); exit(1); } fputs(text, f); fclose(f);
}
static void task(int tid, const char *name, char state, int core, int prio, unsigned at)
{
    char p[60], b[500];
    snprintf(b, sizeof b, "%d (%s) %c 1 1 1 0 -1 64 0 0 0 0 700 80 0 0 20 0 9 0 50 200000000 45000 4294967295 32768 6000000 3200000000 3200000000 %u 0 0 0 0 0 0 0 -1 %d %d 1 0 0 0\n", tid, name, state, at, core, prio);
    snprintf(p, sizeof p, "self/task/%d/stat", tid); file(p, b);
    snprintf(p, sizeof p, "self/task/%d/wchan", tid); file(p, state == 'R' ? "0" : "poll_schedule_timeout");
}
static int says(const char *t) { return strstr(t_out, t) != NULL; }
static void fresh(void) { t_len = 0; t_out[0] = 0; }

int main(void)
{
    snprintf(t_root, sizeof t_root, "%s/pfwhere.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(t_root)) return 2;
    file("self/maps",
        "00008000-004b5000 r-xp 00000000 00:0c 11 /root/pdj/rbp\n"
        "004b5000-004d5000 rw-p 004a5000 00:0c 11 /root/pdj/rbp\n"
        "004d5000-03a00000 rw-p 00000000 00:00 0 \n"
        "03a00000-04000000 rw-p 00000000 00:00 0 [heap]\n"
        "30000000-31000000 rw-p 00000000 00:00 0 \n"
        "31000000-31001000 ---p 00000000 00:00 0 \n"
        "31001000-31801000 rw-p 00000000 00:00 0 \n"
        "40000000-40100000 r-xp 00000000 00:0c 12 /usr/lib/libGAL.so\n"
        "40100000-40110000 rw-p 00100000 00:0c 12 /usr/lib/libGAL.so\n"
        "41000000-41200000 rw-s 00000000 00:05 13 /dev/fb0\n"
        "42000000-42400000 r-xp 00000000 00:10 14 /dev/shm/extendrr/extendrr_v1.so\n"
        "43000000-43100000 r--s 00000000 08:01 15 /media/usb1/sda1/Contents/A Secret Song.mp3\n");
    file("meminfo", "MemTotal:         509000 kB\nMemFree:          200000 kB\nCached:            60000 kB\n"); file("uptime", "1234.56 2000.00\n");
    file("1/stat", "1 (init) S 0 1 1 0 -1 0 0 0 0 0 10 20 0 0 20 0 1 0 1 2000000 250 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n");
    file("31/stat", "31 (kswapd0) S 2 0 0 0 -1 0 0 0 0 0 0 900 0 0 20 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n");
    file("32/stat", "32 (kthread) S 2 0 0 0 -1 0 0 0 0 0 0 1 0 0 20 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n");
    task(100, "JuceALSA", 'R', 1, 99, 0x34d123); task(101, "gui_task", 'R', 0, 24, 0x157390); task(102, "Juce MIDI Input", 'S', 1, 0, 0x40001000);
    pf_inventory();
    CHECK(says("PROFILE_MEMINFO name=\"MemTotal\" is=\"509000 kB\""), "M1 the system's memory");
    CHECK(says("PROFILE_AREA name=\"the player's program\" kb=4788 in_use_kb=0 blocks=1"), "M2 the program");
    CHECK(says("PROFILE_AREA name=\"the player's fixed storage\" kb=54572 in_use_kb=0 blocks=2"), "M3 its data and the zeros behind it");
    CHECK(says("PROFILE_AREA name=\"asked for while running\" kb=16384 in_use_kb=0 blocks=1") && says("PROFILE_BLOCK from=0x30000000 kb=16384"), "M4 a block it asked for");
    CHECK(says("PROFILE_AREA name=\"stacks of threads\" kb=8192 in_use_kb=0 blocks=1"), "M5 what lies behind a guard page is a stack");
    CHECK(says("PROFILE_AREA name=\"ExtendRR\" kb=4096") && says("PROFILE_AREA name=\"libraries\" kb=1088"), "M6 ours, and the libraries");
    CHECK(says("PROFILE_LIB name=\"libGAL.so\" from=0x40000000 kb=1024") && says("PROFILE_DEVICE name=\"/dev/fb0\" from=0x41000000 kb=2048"), "M7 a library by its name, a device");
    CHECK(says("name=\"other files\"") && !says("Secret") && !says("media"), "M8 no name of a song comes out");
    CHECK(says("PROFILE_TASK name=\"JuceALSA\" id=100 core=1 place=99 state=\"R\" user_ms=7000 system_ms=800 slept=0 forced=0 waits_in=\"0\" at=0x0034d123") && says("name=\"Juce MIDI Input\" id=102 core=1 place=0 state=\"S\"") && says("waits_in=\"poll_schedule_timeout\""), "M9 every thread, what it waits for and where it is");
    CHECK(says("PROFILE_PROCESS name=\"init\" id=1 mb=0.9 user_ms=100 system_ms=200") && says("name=\"kswapd0\" id=31 mb=0.0") && !says("kthread") && says("PROFILE_KERNEL threads=2 ms=9010 uptime_s=1234"), "M10 everything else that runs; the kernel's idle threads only counted");

    struct pf_task t[8]; int n = pf_tasks(t, 8); fresh(); t_mask = 2; t_nc = 0;
    CHECK(n == 3, "W1 three threads");
    CHECK(!pf_where("CDJ VIEW STACKED", t, n, 1000), "W2 it runs to its end");
    CHECK(says("PROFILE_WHERE screen=\"CDJ VIEW STACKED\" name=\"JuceALSA\" core=1 looks=") && says("at=\"0x34d100:") && says("name=\"gui_task\" core=0") && says("at=\"0x157380:"), "W3 where the two are that run");
    { const char *p = strstr(t_out, "name=\"Juce MIDI Input\""); CHECK(p && strstr(p, "ran=0 others=0 part=1 at=\"\""), "W4 the one that sleeps was never seen at work"); }
    CHECK(says("is=\"last way into the kernel, not time spent\""), "W4b it says itself that this is no time");
    CHECK(t_nc == 3 && t_cores[0] == 1 && t_cores[1] == 2 && t_cores[2] == 2 && t_mask == 2, "W5 it looks from the other core, then goes back to where it was");
    fresh(); t_stop = 3; CHECK(pf_where("X", t, n, 1000) && !says("PROFILE_WHERE") && t_mask == 2, "W6 stopped: nothing is said, and it is back on its core");
    t_stop = -1; fresh(); file("self/task/100/stat", "100 (JuceALSA) R"); file("self/task/101/stat", ""); CHECK(!pf_where("X", t, n, 200) && !says("0x"), "W7 a damaged line is no place");
    char c[300]; snprintf(c, sizeof c, "rm -rf '%s'", t_root); if (system(c)) return 2;
    printf("RESULT %s (%d checks, %d failures)\n", g_bad ? "FAIL" : "ALL_PASS", g_n, g_bad);
    return g_bad != 0;
}
