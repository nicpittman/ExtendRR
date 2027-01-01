/* fingerprint.c -- ExtendRR: what this player is made of, in a few lines of the log, so that several players can be compared.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * At the top of every log file on the stick (log-N.txt and its parts, saved_log-N.txt): fp_sheet(). In the log itself when a check begins
 * (Quick, Full, Hardware), and once after the start with debug = on: fp_write(). How fast the parts are comes from the tests themselves;
 * studio/tools/compare-players.mjs puts both side by side. It only reads small files of the kernel (/proc, /sys) and the sizes of a few libraries.
 *
 * player=~a1b2 is a code that stays the same for one player: 16 bits of a hash of its network number. The number itself is never written. Not more
 * bits: the maker's half of such a number is known, and with 24 the other half could be counted back. With 16, 256 numbers share a code. A player that has no such number says player=none. */
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../ask/logusb.h"
#include "fingerprint.h"
#pragma weak xrr_stick_room_mb

#ifndef FP_ROOT
#define FP_ROOT ""
#endif
static int text(const char *path, char *o, size_t n)             /* one small file, its lines as one */
{
    const int f = open(path, O_RDONLY | O_CLOEXEC); size_t at = 0; ssize_t k;
    o[0] = 0;
    if (f < 0) return -1;
    while (at + 1 < n && (k = read(f, o + at, n - 1 - at)) > 0) at += (size_t)k;
    close(f);
    while (at && (o[at - 1] == '\n' || o[at - 1] == ' ')) at--;
    o[at] = 0;
    return at ? 0 : -1;
}
/* its size, -1 = not there. Without stat(): the headers of today ask for __stat64_time64, which the player's glibc does not have */
static long size_of(const char *path) { const int f = open(path, O_RDONLY | O_CLOEXEC); if (f < 0) return -1; const long n = (long)lseek(f, 0, SEEK_END); close(f); return n; }
static const char *of(const char *t, const char *key, char *o, size_t n)      /* "Key : value" of /proc, up to the end of the line */
{
    const char *p = strstr(t, key); size_t i = 0;
    if (p) for (p += strlen(key); *p == ' ' || *p == '\t' || *p == ':'; p++) {}
    while (p && *p && *p != '\n' && i + 1 < n) o[i++] = *p++;
    snprintf(o + i, n - i, "%s", i ? "" : "?");
    return o;
}
static uint32_t hash(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static void small(char *o, size_t n, const char *name, const char *path)      /* adds " name=value" */
{
    char v[64]; const size_t at = strlen(o);
    if (!text(path, v, sizeof v) && at < n) { for (char *c = v; *c; c++) if (*c == '\n' || *c == ' ') *c = ','; snprintf(o + at, n - at, " %s=%s", name, v); }
}
/* Where the lines go: into the log, or as text in front of a log file (menu/logusb.c, menu/savelog.c) */
struct sheet { char *b; size_t n, at; };
static void say(struct sheet *s, const char *fmt, ...)
{
    char l[420]; va_list a;
    va_start(a, fmt); vsnprintf(l, sizeof l, fmt, a); va_end(a);
    if (!s->b) { xrr_log("%s", l); return; }
    const size_t k = strlen(l) + 9;                                            /* "0 tid=0 " and the end of the line: a whole line or none */
    if (s->at + k < s->n) s->at += (size_t)snprintf(s->b + s->at, s->n - s->at, "0 tid=0 %s\n", l);
}
static void heat(struct sheet *s, const char *when)
{
    char v[24], kind[40];
    if (text(FP_ROOT "/sys/class/thermal/thermal_zone0/temp", v, sizeof v)) { say(s, "FINGERPRINT heat when=\"%s\" the player does not say", when); return; }
    text(FP_ROOT "/sys/class/thermal/thermal_zone0/type", kind, sizeof kind);
    const long t = atol(v); say(s, "FINGERPRINT heat when=\"%s\" c=%ld sensor=\"%s\"", when, t > 1000 ? t / 1000 : t, kind);         /* some say thousandths */
}
void fp_heat(const char *when) { struct sheet s = { 0 }; heat(&s, when); }

/* ---- what it stores on ---- */
static unsigned long number(const char *p, unsigned base)
{
    unsigned long v = 0;
    for (;; p++) { const unsigned d = *p >= '0' && *p <= '9' ? (unsigned)(*p - '0') : *p >= 'a' && *p <= 'f' ? (unsigned)(*p - 'a' + 10) : 99; if (d >= base) return v; v = v * base + d; }
}
/* The parts of the player's own flash, name=KB. Only the kernel's list of them: none is opened */
static void flash(struct sheet *s, char *t, size_t n)
{
    char l[300] = "";
    text(FP_ROOT "/proc/mtd", t, n);
    for (char *p = t; (p = strstr(p, "mtd")); p++) {
        char *size = strstr(p, ": "), *name = strchr(p, '"'), *end = name ? strchr(name + 1, '"') : NULL, *line = strchr(p, '\n'); const size_t at = strlen(l);
        if (!size || !end || (line && end > line)) continue;                 /* the line with the names of the columns */
        snprintf(l + at, sizeof l - at, " %.*s=%lu", (int)(end - name - 1), name + 1, number(size + 2, 16) / 1024); p = end;
    }
    say(s, "FINGERPRINT flash_kb%s", l[0] ? l : " the player does not say");
}
/* A stick: its maker, model and size and how it is connected. Never its serial number and never the name somebody gave it */
static void stick(struct sheet *s, const char *dev, const char *at, const char *kind)
{
    char base[60], p[160], up[40] = "", v[64], l[300] = ""; const char *part = strrchr(dev, '/') ? strrchr(dev, '/') + 1 : dev; int dir;
    if (strlen(part) > 16 || strspn(part, "abcdefghijklmnopqrstuvwxyz0123456789") != strlen(part)) return;
    snprintf(base, sizeof base, FP_ROOT "/sys/class/block/%s", part);
    snprintf(p, sizeof p, "%s/size", base); const unsigned long mb = text(p, v, sizeof v) ? 0 : number(v, 10) / 2048;
    snprintf(p, sizeof p, "%s/partition", base); const char *disk = text(p, v, sizeof v) ? "" : "/..";
    static const char *const OF[][2] = { { "maker", "vendor" }, { "model", "model" }, { "rev", "rev" } }, *const BUS[][2] = { { "usb", "version" }, { "speed", "speed" }, { "power", "bMaxPower" }, { "id", "idVendor" }, { "id2", "idProduct" } };
    for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s%s/device/%s", base, disk, OF[i][1]); small(l, sizeof l, OF[i][0], p); }
    for (int i = 0; i < 10; i++) {                                           /* up from the partition until the folder is that of the USB device */
        snprintf(p, sizeof p, "%s%s/idVendor", base, up);
        if (!text(p, v, sizeof v)) { for (int k = 0; k < 5; k++) { snprintf(p, sizeof p, "%s%s/%s", base, up, BUS[k][1]); small(l, sizeof l, BUS[k][0], p); } break; }
        memcpy(up + 3 * i, "/..", 4);
    }
    long room = -1, pdb = -1; int ours = -1;
    if (s->b) {                                                              /* only a thread that may wait for the stick asks the stick itself */
        snprintf(p, sizeof p, FP_ROOT "%.100s", at);
        if (xrr_stick_room_mb && (dir = open(p, O_RDONLY | O_DIRECTORY | O_CLOEXEC)) >= 0) { room = xrr_stick_room_mb(dir); close(dir); }
        snprintf(p, sizeof p, FP_ROOT "%.100s/ExtendRR.txt", at); ours = size_of(p) >= 0;
        snprintf(p, sizeof p, FP_ROOT "%.100s/PIONEER/rekordbox/export.pdb", at); pdb = size_of(p);
        if (pdb < 0) { snprintf(p, sizeof p, FP_ROOT "%.100s/.PIONEER/rekordbox/export.pdb", at); pdb = size_of(p); }
    }
    say(s, "FINGERPRINT stick=%c part=%s kind=%s mb=%lu free_mb=%ld ours=%d library_kb=%ld%s", at[10], part, kind, mb, room, ours, pdb < 0 ? pdb : pdb / 1024, l);
}
static void drives(struct sheet *s, char *t, size_t n)
{
    int sticks = 0, own = 0;
    text(FP_ROOT "/proc/mounts", t, n);
    for (char *p = t, *next; p && *p; p = next) {
        char *w[4] = { p }; int k = 1;
        if ((next = strchr(p, '\n'))) *next++ = 0;
        for (char *c = p; *c && k < 4; c++) if (*c == ' ') { *c = 0; w[k++] = c + 1; }
        if (k < 4) continue;
        if (!strncmp(w[1], "/media/usb", 10) && w[1][10]) { if (sticks++ < 4) stick(s, w[0], w[1], w[2]); }
        else if ((!strncmp(w[0], "/dev/", 5) || !strncmp(w[0], "ubi", 3) || !strcmp(w[1], "/")) && strcmp(w[0], "rootfs") && own++ < 6) say(s, "FINGERPRINT mount at=%.40s from=%.40s kind=%.16s way=%.2s", w[1], w[0], w[2], w[3]);
    }
    if (!sticks) say(s, "FINGERPRINT stick none");
}

/* ---- the sound's way out, and what is switched on ---- */
static void sound(struct sheet *s, char *t, size_t n)
{
    static const char *const K[] = { "format", "channels", "rate", "period_size", "buffer_size" }; char l[200] = "";
    if (!text(FP_ROOT "/proc/asound/card0/pcm0p/sub0/hw_params", t, n))
        for (int i = 0; i < 5; i++) { char v[24]; const size_t at = strlen(l); of(t, K[i], v, sizeof v); v[strcspn(v, " ")] = 0; snprintf(l + at, sizeof l - at, " %s=%s", K[i], v); }
    say(s, "FINGERPRINT sound%s", l[0] ? l : ": the player does not say");
}
static void setup(struct sheet *s)
{
    static const char *const K[] = { "test_profile", "view", "menu_style", "deckc", "deckc_decks", "keep_songs", "flac", "stems", "screen_off", "leave_out" }; char l[360] = "";
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) { char v[40]; const size_t at = strlen(l); if (xrr_cfg(K[i], v, sizeof v)) snprintf(l + at, sizeof l - at, " %s=\"%s\"", K[i], v); }
    say(s, "FINGERPRINT setup mods=%s%s", xrr_mods_on() ? "on" : "off", l);
}

static void lines(struct sheet *s)
{
    static const char *const LIB[] = { "/lib/libc-2.13.so", "/usr/lib/libGAL.so", "/usr/lib/libg2d.so", "/usr/lib/libOpenCL.so", "/usr/lib/directfb-1.4-0/gfxdrivers/libdirectfb_gal.so" };
    char t[4096], v[96], w[48], x[24], l[300]; char code[12] = "none";
    if (!text(FP_ROOT "/sys/class/net/eth0/address", v, sizeof v) && strcmp(v, "00:00:00:00:00:00")) { char s[128]; snprintf(s, sizeof s, "ExtendRR player %s", v); snprintf(code, sizeof code, "~%04x", (unsigned)(hash(s) & 0xffffu)); }
    say(s, "FINGERPRINT player=%s build=%s", code, XRR_BUILD);
    text(FP_ROOT "/proc/cpuinfo", t, sizeof t); int cores = 0; for (const char *p = t; (p = strstr(p, "processor\t")); p++) cores++;
    of(t, "Revision", v, sizeof v);
    say(s, "FINGERPRINT processor revision=\"%s\" part=%s step=%s cores=%d board=\"%s\"", v, of(t, "CPU part", x, sizeof x), of(t, "CPU revision", w, sizeof w), cores, of(t, "Hardware", l, 60));
    l[0] = 0;
#define CLOCK FP_ROOT "/sys/devices/system/cpu/cpu0/cpufreq/"
    small(l, sizeof l, "now_khz", CLOCK "scaling_cur_freq"); small(l, sizeof l, "least_khz", CLOCK "cpuinfo_min_freq"); small(l, sizeof l, "most_khz", CLOCK "cpuinfo_max_freq"); small(l, sizeof l, "rule", CLOCK "scaling_governor");
    small(l, sizeof l, "steps", CLOCK "scaling_available_frequencies"); say(s, "FINGERPRINT clock%s", l[0] ? l : " the player does not say");
    heat(s, "at rest or not, now");
    text(FP_ROOT "/proc/meminfo", t, sizeof t); of(t, "MemTotal", v, sizeof v); of(t, "MemFree", w, sizeof w); say(s, "FINGERPRINT memory total=\"%s\" free=\"%s\" for_the_chip=\"%s\"", v, w, of(t, "SwapTotal", x, sizeof x)[0] == '0' ? "own part" : "?");
    text(FP_ROOT "/proc/version", t, sizeof t); snprintf(l, sizeof l, "%s", t); if (strstr(l, " (")) *strstr(l, " (") = 0;
    text(FP_ROOT "/tmp/smdj.rev", v, sizeof v); for (char *c = v; *c; c++) if (*c == '\n') *c = ' ';
    say(s, "FINGERPRINT firmware release=\"%.60s\" kernel=\"%.80s\" kernel_code=%08x", v, l, (unsigned)hash(t));      /* the code is made of its whole line: compiler, number and day */
    l[0] = 0;
    for (unsigned i = 0; i < sizeof LIB / sizeof *LIB; i++) { char p[160]; const size_t at = strlen(l); snprintf(p, sizeof p, FP_ROOT "%s", LIB[i]); snprintf(l + at, sizeof l - at, " %s=%ld", strrchr(LIB[i], '/') + 1, size_of(p)); }
    say(s, "FINGERPRINT sizes%s", l);
    l[0] = 0; small(l, sizeof l, "version", FP_ROOT "/sys/module/galcore/version"); small(l, sizeof l, "source", FP_ROOT "/sys/module/galcore/srcversion");
    small(l, sizeof l, "clock_step", FP_ROOT "/sys/bus/platform/drivers/galcore/gpu3DMinClock"); small(l, sizeof l, "contiguous", FP_ROOT "/sys/module/galcore/parameters/contiguousSize");
    say(s, "FINGERPRINT graphics driver%s", l[0] ? l : ": the player does not say");
    for (int i = 0; i < 5; i++) {
        char p[100]; l[0] = 0;
#define LAYER(name, file) snprintf(p, sizeof p, FP_ROOT "/sys/class/graphics/fb%d/" file, i); small(l, sizeof l, name, p)
        LAYER("name", "name"); LAYER("size", "virtual_size"); LAYER("bits", "bits_per_pixel"); LAYER("line", "stride"); LAYER("mode", "mode");
        if (l[0]) say(s, "FINGERPRINT layer=%d%s", i, l);
    }
    flash(s, t, sizeof t); drives(s, t, sizeof t); sound(s, t, sizeof t); setup(s);
    text(FP_ROOT "/proc/uptime", v, sizeof v); say(s, "FINGERPRINT up_s=%ld build=%s", atol(v), XRR_BUILD);
}
void fp_write(void) { struct sheet s = { 0 }; lines(&s); }
int fp_sheet(char *b, size_t n)
{
    struct sheet s = { b, n, 0 };
    if (!n) return 0;
    b[0] = 0; say(&s, "FINGERPRINT sheet=2: this player, when this file was begun. The log itself follows");
    lines(&s);
    return (int)s.at;
}
