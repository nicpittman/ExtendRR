/* gfx_read.c -- ExtendRR: what the player says about its graphics chip. Only reading, before anything is asked of the chip (see gfx.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The devices are not opened: only whether their names are there. Of /proc/cpuinfo only what kind of processor it is, never its number.
 */
#include <dirent.h>
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/peek.h"
#include "gfx.h"

static void words(const char *text, const char *key, char *o, size_t n)      /* "Revision : 61012" */
{
    const char *p = strstr(text, key); size_t i = 0;
    if (p) for (p += strlen(key); *p == ' ' || *p == '\t' || *p == ':'; p++) { }
    while (p && *p && *p != '\n' && i + 1 < n) { o[i++] = *p == '"' ? '\'' : *p; p++; }
    o[i] = 0;
}
static int text(const char *path, char *o, size_t n)
{
    const int fd = open(path, O_RDONLY); size_t at = 0; ssize_t k;
    if (fd < 0) { o[0] = 0; return -1; }
    while (at + 1 < n && (k = read(fd, o + at, n - 1 - at)) > 0) at += (size_t)k;
    close(fd); o[at] = 0;
    return 0;
}
static void processor(void)
{
    char t[2048], rev[24], what[48];
    if (text("/proc/cpuinfo", t, sizeof t)) { xrr_log("GFXTEST_CHIP the player does not say which"); return; }
    words(t, "\nRevision", rev, sizeof rev); words(t, "\nHardware", what, sizeof what);
    xrr_log("GFXTEST_CHIP revision=\"%s\" hardware=\"%s\" so=\"%s\"", rev, what, !strncmp(rev, "61", 2) ? "DualLite: 3D part GC880, 512 KB second cache" : !strncmp(rev, "63", 2) ? "Dual or Quad: 3D part GC2000, 1 MB second cache" : "not known");
}
static void devices(void)
{
    static const char *const D[] = { "/dev/galcore", "/dev/pxp_device", "/dev/mxc_ipu", "/dev/mxc_vpu" };
    char t[160] = ""; size_t at = 0;
    for (unsigned i = 0; i < sizeof D / sizeof *D; i++) at += (size_t)snprintf(t + at, sizeof t - at, " %s=%s", D[i] + 5, access(D[i], F_OK) ? "no" : "yes");
    xrr_log("GFXTEST_DEVICES%s", t);
}
static void directfb(void)
{
    uint32_t card = 0, driver = 0, may = 0, can[5] = { 0 }, gal_to = 0; const uint32_t base = rrp_chip_mapped(DFB_LIB_NAME, 0, NULL), gal = rrp_chip_mapped("/libdirectfb_gal.so", 0, &gal_to);
    if (!base || rrp_peek_word(base + DFB_CARD, &card) || !card || rrp_peek_word(card + 0x10, &driver) || rrp_peek_word(card + 0x94, &may) || rrp_peek(card + 0x1c, can, sizeof can)) {
        xrr_log("GFXTEST_DIRECTFB cannot be read here (library %s)", base ? "loaded" : "not loaded"); return;
    }
    xrr_log("GFXTEST_DIRECTFB driver=\"%s\" used=%s abilities=%08x,%08x,%08x,%08x,%08x", gal && driver >= gal && driver < gal_to ? "started" : "another one", may ? "yes" : "no",
            (unsigned)can[0], (unsigned)can[1], (unsigned)can[2], (unsigned)can[3], (unsigned)can[4]);
}
void gfx_interrupts(const char *when)
{
    char t[8192], *row, *end; int n = 0;
    if (text("/proc/interrupts", t, sizeof t)) return;
    for (row = t; row && *row; row = end ? end + 1 : NULL) {
        end = strchr(row, '\n');
        if (end) *end = 0;
        if (!strstr(row, "galcore")) continue;
        while (*row == ' ') row++;
        xrr_log("GFXTEST_INTERRUPTS %s: %.100s", when, row); n++;
    }
    if (!n) xrr_log("GFXTEST_INTERRUPTS %s: the chip has no line", when);
}
/* What there is to work with, for whoever wants to give the chip something to do: which libraries are on the player (nothing is loaded), what
 * the chip's driver was started with, the layers of the screen, the clock, and what the processor's own fast unit can do */
static void one_word(char *t) { for (; *t; t++) if (*t == '\n') *t = *(t + 1) ? ' ' : 0; }
static void libraries(void)
{
    static const char *const DIRS[] = { "/usr/lib", "/lib" }, *const L[] = { "libEGL", "libGLES", "libGL.", "libOpenCL", "libOpenVG", "libg2d", "libGAL", "libGLSLC", "libVSC", "libVIVANTE", "libvpu", "libipu", "libdirectfb", "libfslvpu", "libpxp" };
    char t[600] = ""; size_t at = 0; int n = 0;
    for (int d = 0; d < 2; d++) {
        DIR *o = opendir(DIRS[d]); struct dirent *e;
        while (o && (e = readdir(o))) for (unsigned i = 0; i < sizeof L / sizeof *L; i++) if (!strncmp(e->d_name, L[i], strlen(L[i])) && strstr(e->d_name, ".so")) {
            n++; if (at < sizeof t - 80) at += (size_t)snprintf(t + at, sizeof t - at, " %.60s", e->d_name);
        }
        if (o) closedir(o);
    }
    xrr_log("HW_FACT libraries=%d:%s", n, t);
}
static void small_files(const char *what, const char *dir, const char *only)      /* every little file of a folder in one line: name=value */
{
    char t[500] = "", path[200], v[80]; size_t at = 0; DIR *o = opendir(dir); struct dirent *e;
    while (o && (e = readdir(o)) && at < sizeof t - 120) {
        if (e->d_name[0] == '.' || (only && !strstr(only, e->d_name))) continue;
        snprintf(path, sizeof path, "%s/%.60s", dir, e->d_name);
        if (text(path, v, sizeof v) || !v[0]) continue;
        one_word(v); at += (size_t)snprintf(t + at, sizeof t - at, " %.40s=%.60s", e->d_name, v);
    }
    if (o) closedir(o);
    xrr_log("HW_FACT %s:%s", what, t[0] ? t : " not said");
}
static void to_work_with(void)
{
    char t[2048], v[200], path[60];
    if (!text("/proc/cpuinfo", t, sizeof t)) { words(t, "\nFeatures", v, sizeof v); xrr_log("HW_FACT processor features=\"%s\"", v); }
    if (!text("/proc/version", t, sizeof t)) { one_word(t); xrr_log("HW_FACT kernel %.90s", t); }
    libraries();
    small_files("driver of the chip", "/sys/module/galcore/parameters", NULL);
    small_files("clock of the processor", "/sys/devices/system/cpu/cpu0/cpufreq", "scaling_cur_freq scaling_max_freq scaling_min_freq scaling_governor");
    for (int i = 0; i < 5; i++) { snprintf(path, sizeof path, "/sys/class/graphics/fb%d", i); if (!access(path, F_OK)) { snprintf(v, sizeof v, "screen layer %d", i); small_files(v, path, "name virtual_size bits_per_pixel stride mode fsl_disp_property"); } }
}
void gfx_read(void) { processor(); devices(); to_work_with(); directfb(); gfx_interrupts("before"); }
