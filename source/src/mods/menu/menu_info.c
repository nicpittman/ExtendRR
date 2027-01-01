/* menu_info.c -- ExtendRR: the numbers and the list of modules on the page Info. Menu thread only.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../rrfx/rrfx.h"
#include "../colorfx/colorfx.h"
#include "../wave/wave.h"
#include "../../ask/view.h"
#include "../../core/features.h"
#include "cpu_words.h"
#include "../../ask/tree.h"
#include "../../platform/meminfo.h"
#include "menu_in.h"

XRR_MAY_LACK(xrr_test_profile);       /* core/features.h */
XRR_MAY_LACK(xrr_test_profile_name);

/* info page numbers; lines 1 (the modules) and 5 (see-through) are the look's own words */
char mn_info[N_INFO][48];
menu_mod mn_imod[XRR_MAX_MODULES];
int mn_nimod;
long mn_cpu_ms, mn_cpu_n; static unsigned long g_cpu_ticks; int mn_cpu_part = -1;
unsigned long mn_num(const char **p)
{
    unsigned long v = 0;
    while (**p == ' ') (*p)++;
    while (**p >= '0' && **p <= '9') v = v * 10 + (unsigned)(*(*p)++ - '0');
    return v;
}
static int readfile(const char *path, char *buf, size_t n)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    ssize_t r = read(fd, buf, n - 1);
    close(fd);
    buf[r > 0 ? r : 0] = 0;
    return r > 0 ? 0 : -1;
}
/* modules for finding faults: on Info only while they run */
static int only_watches(const char *nm)
{
    static const char *const W[] = { "observe", "ledtest", "prof", "pmwatch", "stemprobe", "slipprobe", "gfxtest", "inject_audit" };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!strcmp(nm, W[i])) return 1;
    return 0;
}
/* A to Z, large and small letters alike; what was refused stays above them all */
static void info_sort(void)
{
    for (int i = 1; i < mn_nimod; i++) {
        const menu_mod m = mn_imod[i]; int k = i;
        while (k > 0 && ((mn_imod[k - 1].st < 0) == (m.st < 0) ? strcasecmp(mn_imod[k - 1].name, m.name) > 0 : m.st < 0)) { mn_imod[k] = mn_imod[k - 1]; k--; }
        mn_imod[k] = m;
    }
}
void mn_info_update(int first)
{
    char buf[1024];
    snprintf(mn_info[0], sizeof mn_info[0], XRR_PRODUCT " %s%s%.12s", XRR_BUILD, xrr_test_profile && xrr_test_profile() ? ", " : "", xrr_test_profile && xrr_test_profile() ? xrr_test_profile_name() : "");
    int n = 0;
    for (int i = 0; i < 2 * xrr_module_count() && n < XRR_MAX_MODULES; i++) {      /* once for those that are refused, then for the others */
        int st; const char *nm = xrr_module_state(i % xrr_module_count(), &st);
        if (!nm || (st < 0) != (i < xrr_module_count()) || (st == 0 && only_watches(nm))) continue;
        int a, b2, c;                                     /* live state where the module has one */
        if (!strcmp(nm, "rrfx") && st > 0 && xrr_rrfx_info(&a, &c) == 0) st = c;
        if (!strcmp(nm, "colorfx") && st >= 0) st = xrr_cfx_info(&a, &b2, &c) == 0 && c;
        if (!strcmp(nm, "cdjview") && st >= 0) st = xrr_cdjview_info(&c) == 0 && c && c != 3;
        if (!strcmp(nm, "visualiser") && st >= 0) st = xrr_cdjview_info(&c) == 0 && c == 3;
        if (!strcmp(nm, "wave") && st >= 0) st = xrr_wave_info(&c) == 0 && c;
        mn_imod[n].name = set_module(nm); mn_imod[n++].st = (signed char)(st > 0 ? 1 : st < 0 ? -1 : 0);
    }
    mn_nimod = n; info_sort();
    /* rbp CPU: utime + stime of this process (all threads) */
    if (readfile("/proc/self/stat", buf, sizeof buf) == 0) {
        const char *p = strrchr(buf, ')');
        if (p) {
            p++;
            for (int f = 3; f <= 13 && *p; f++) { while (*p == ' ') p++; while (*p && *p != ' ') p++; }
            unsigned long t = mn_num(&p); t += mn_num(&p);
            long now = xrr_now_ms();
            if (!first && now > mn_cpu_ms) {
                mn_cpu_n = sysconf(_SC_NPROCESSORS_ONLN);
                mn_cpu_part = cpu_part(t - g_cpu_ticks, sysconf(_SC_CLK_TCK), now - mn_cpu_ms, mn_cpu_n);
                cpu_short(mn_info[2], sizeof mn_info[2], mn_cpu_part, mn_cpu_n);
            } else { mn_cpu_part = -1; snprintf(mn_info[2], sizeof mn_info[2], "Player CPU ..."); }
            g_cpu_ticks = t; mn_cpu_ms = now;
        }
    }
    if (readfile("/proc/loadavg", buf, sizeof buf) == 0) {
        char *e = buf; for (int k = 0; k < 3 && *e; k++) { while (*e && *e != ' ') e++; if (*e && k < 2) e++; }
        *e = 0;
        snprintf(mn_info[3], sizeof mn_info[3], "Load %.30s", buf);
    }
    if (readfile("/proc/meminfo", buf, sizeof buf) == 0) {
        snprintf(mn_info[4], sizeof mn_info[4], "RAM %lu MB free", rrp_mem_left_mb(buf, NULL));      /* the same sum as the Headroom box */
    }
}
