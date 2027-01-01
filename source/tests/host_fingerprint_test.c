/* host_fingerprint_test.c -- ExtendRR: which player is this (src/mods/tests/fingerprint.c), on a small copy of the kernel's files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define FP_ROOT "fp_root"
#include "../src/mods/tests/fingerprint.c"
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>
static char t_log[16384]; static size_t t_at; static int checks, fails;
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); t_at += (size_t)vsnprintf(t_log + t_at, sizeof t_log - t_at, f, a); t_at += (size_t)snprintf(t_log + t_at, sizeof t_log - t_at, "\n"); va_end(a); }
int xrr_cfg(const char *k, char *v, size_t n) { if (strcmp(k, "view")) return 0; snprintf(v, n, "cdj view"); return 1; }
int xrr_mods_on(void) { return 1; }
long xrr_stick_room_mb(int dir) { return dir < 0 ? -1 : 12000; }
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %s\n%s", what, t_log); } } while (0)
static void put(const char *path, const char *words)
{
    char d[200]; snprintf(d, sizeof d, "fp_root%s", path);
    for (char *s = d + 1; (s = strchr(s, '/')); s++) { *s = 0; mkdir(d, 0700); *s = '/'; }
    FILE *f = fopen(d, "w"); if (f) { fputs(words, f); fclose(f); }
}
static void again(void) { t_at = 0; t_log[0] = 0; fp_write(); }
int main(void)
{
    char dir[] = "/tmp/fpXXXXXX", code[16] = ""; if (!mkdtemp(dir) || chdir(dir)) return 1;
    again(); CHECK(strstr(t_log, "FINGERPRINT player=none") && strstr(t_log, "the player does not say") && !strstr(t_log, "(null)"), "F1 nothing can be read: it says so and goes on");
    put("/sys/class/net/eth0/address", "00:11:22:AA:bb:cc\n");
    put("/proc/cpuinfo", "Processor\t: ARMv7 Processor rev 10 (v7l)\nprocessor\t: 0\nprocessor\t: 1\n\nCPU part\t: 0xc09\nCPU revision\t: 10\n\nHardware\t: A board\nRevision\t: 63515\nSerial\t\t: 1234567890abcdef\n");
    put("/proc/meminfo", "MemTotal:         497236 kB\nMemFree:          192524 kB\nSwapTotal:             0 kB\n"); put("/proc/version", "Linux version 3.0.101-x (somebody@somewhere) (gcc 4.6) #1 SMP Mon\n");
    put("/sys/class/thermal/thermal_zone0/temp", "52000\n"); put("/sys/class/thermal/thermal_zone0/type", "imx\n"); put("/sys/class/graphics/fb1/name", "DISP3 FG\n"); put("/sys/class/graphics/fb1/virtual_size", "800,960\n"); put("/tmp/smdj.rev", "1.08\n"); put("/proc/uptime", "123.45 200.00\n");
    again(); const char *p = strstr(t_log, "player=~"); if (p) snprintf(code, sizeof code, "%.5s", p + 7);
    CHECK(p && strspn(code + 1, "0123456789abcdef") == 4 && code[5] == 0 && p[12] == ' ', "F2 a code of four signs");
    CHECK(!strstr(t_log, "00:11") && !strstr(t_log, "bb:cc") && !strstr(t_log, "1234567890") && !strstr(t_log, "somebody"), "F3 the numbers it is made of, the serial and the maker's name are nowhere");
    CHECK(strstr(t_log, "revision=\"63515\" part=0xc09 step=10 cores=2 board=\"A board\""), "F4 the processor");
    CHECK(strstr(t_log, "c=52 sensor=\"imx\"") && strstr(t_log, "total=\"497236 kB\" free=\"192524 kB\"") && strstr(t_log, "layer=1 name=DISP3,FG size=800,960") && strstr(t_log, "release=\"1.08\" kernel=\"Linux version 3.0.101-x\"") && strstr(t_log, "up_s=123 "), "F5 heat, memory, screen, firmware, time");
    again(); CHECK(strstr(t_log, code), "F6 the same player, the same code"); put("/sys/class/net/eth0/address", "00:11:22:aa:bb:cd\n"); again(); CHECK(!strstr(t_log, code), "F7 another player, another code");
    put("/sys/class/thermal/thermal_zone0/temp", "47\n"); t_at = 0; fp_heat("after"); CHECK(strstr(t_log, "when=\"after\" c=47"), "F8 whole degrees are taken as they are");
    /* what it stores on */
    again(); CHECK(strstr(t_log, "FINGERPRINT stick none") && strstr(t_log, "flash_kb the player does not say") && strstr(t_log, "sound: the player does not say") && strstr(t_log, "setup mods=on view=\"cdj view\""), "F10 no stick and no flash to be read: it says so");
    put("/proc/mtd", "dev:    size   erasesize  name\nmtd0: 00080000 00020000 \"boot\"\nmtd6: 00a00000 00020000 \"settings\"\n");
    put("/proc/mounts", "rootfs / rootfs rw 0 0\n/dev/root / cramfs ro,relatime 0 0\nproc /proc proc rw 0 0\n/dev/sda1 /media/usb1/sda1 vfat rw,nodev 0 0\n/dev/../x /media/usb2/x vfat rw 0 0\n");
    put("/proc/asound/card0/pcm0p/sub0/hw_params", "access: MMAP_INTERLEAVED\nformat: S24_LE\nchannels: 6\nrate: 44100 (44100/1)\nperiod_size: 64\nbuffer_size: 256\n");
    #define USB "/sys/devices/usb1/1-1/1-1.2"
    #define DISK USB "/1-1.2:1.0/host0/target0:0:0/0:0:0:0"
    put(USB "/idVendor", "0781\n"); put(USB "/idProduct", "5583\n"); put(USB "/speed", "480\n"); put(USB "/version", " 2.10\n"); put(USB "/bMaxPower", "224mA\n"); put(USB "/serial", "SECRET4C53\n");
    put(DISK "/vendor", "Maker   \n"); put(DISK "/model", "Small Fast      \n"); put(DISK "/rev", "1.00\n"); put(DISK "/block/sda/sda1/size", "60063744\n"); put(DISK "/block/sda/sda1/partition", "1\n"); put("/sys/class/block/x", "");
    remove("fp_root/sys/class/block/sda1"); CHECK(!symlink("../../devices/usb1/1-1/1-1.2/1-1.2:1.0/host0/target0:0:0/0:0:0:0/block/sda/sda1", "fp_root/sys/class/block/sda1") && !symlink("../../../0:0:0:0", "fp_root" DISK "/block/sda/device"), "F11 the links");
    put("/media/usb1/sda1/ExtendRR.txt", "x"); put("/media/usb1/sda1/PIONEER/rekordbox/export.pdb", "x");
    again(); CHECK(strstr(t_log, "flash_kb boot=512 settings=10240") && strstr(t_log, "mount at=/ from=/dev/root kind=cramfs way=ro") && strstr(t_log, "sound format=S24_LE channels=6 rate=44100 period_size=64 buffer_size=256"), "F12 flash, the player's own disk and the sound");
    CHECK(strstr(t_log, "stick=1 part=sda1 kind=vfat mb=29328 free_mb=-1 ours=-1 library_kb=-1 maker=Maker model=Small,Fast rev=1.00 usb=,2.10 speed=480 power=224mA id=0781 id2=5583") || strstr(t_log, "usb=2.10 speed=480 power=224mA id=0781 id2=5583"), "F13 the stick; into the log without asking the stick itself");
    CHECK(!strstr(t_log, "SECRET") && !strstr(t_log, "/../"), "F14 not its serial number, and a name that is none is left out");
    static char b[6000]; const int k = fp_sheet(b, sizeof b), all = k; int whole = 1; for (char *q = b; *q; q = strchr(q, '\n') + 1) { whole &= !strncmp(q, "0 tid=0 FINGERPRINT ", 20) && strchr(q, '\n'); if (!strchr(q, '\n')) break; }
    CHECK(k > 900 && k == (int)strlen(b) && whole && b[k - 1] == '\n' && strstr(b, "sheet=2") && strstr(b, "free_mb=12000 ours=1 library_kb=0"), "F15 the sheet: whole lines of the log's own shape, and here the stick is asked");
    char small[300]; memset(small, 'x', sizeof small); const int f = fp_sheet(small, 200); CHECK(f < 200 && (!f || small[f - 1] == '\n') && small[200] == 'x' && all < 5000, "F16 too little room: whole lines, never past the end");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
