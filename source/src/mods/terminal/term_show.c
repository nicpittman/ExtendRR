/* term_show.c -- ExtendRR: the terminal's commands with numbers of the system: top, cpu, free, ps, df and so on (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The numbers come from term_sys.c and from Look inside's reader. A share is of one core, and of the speed the chip had just then.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/meminfo.h"
#include "../monitor/mon.h"
#include "term.h"

XRR_MAY_LACK(mon_heat);

static unsigned long number(const char *p) { unsigned long v = 0; while (*p == ' ') p++; while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned)(*p++ - '0'); return v; }
/* The parts of a line of term_sys.c, apart by tabs. Returns the next line, NULL = there is no line */
static char *parts(char *line, char *f[], int n)
{
    char *end = line ? strchr(line, '\n') : NULL;
    if (!end) return NULL;
    *end = 0;
    for (int i = 0; i < n; i++) { f[i] = line; char *t = strchr(line, '\t'); if (t) { *t = 0; line = t + 1; } else line = end; }
    return end + 1;
}
static const char *live(int f) { return li_live(&tt->a, f); }
static int live_once(int why)                    /* 1 = the numbers are there. (Else go on) */
{
    if (why == TS_START) return tt_ask(LI_LIVE, "", 0) ? -1 : 0;
    return why == TS_ANSWER;
}

/* ---- threads ---- */
const char *tt_thread_does(const char *name)
{
    /* what is known from the player's program; a question mark: only its name says so */
    static const char *const T[][2] = {
        { "gui_task", "draws the player's screen" }, { "JuceALSA", "the sound" }, { "FGPR:", "Master Tempo of a deck" }, { "PcmReader", "a song, ready to be played?" }, { "UiMain", "the keys" },
        { "Ui_CycleTask", "times and names on the screen" }, { "DBSMain", "the library of songs?" }, { "DBSA_Task_USB", "the library on a stick?" },
        { "xrr-menu", "ExtendRR: the menu, this page" }, { "xrr-look", "ExtendRR: reads for this page" }, { "xrr-cdjview", "ExtendRR: CDJ View, VJ View" }, { "xrr-brw", "ExtendRR: its song list" }, { "xrr-mem", "ExtendRR: watches the memory" },
        { "xrr-tele", "ExtendRR: its log" }, { "xrr-wave", "ExtendRR: 3-band waveforms" }, { "xrr-cover", "ExtendRR: covers" }, { "xrr-pads", "ExtendRR: lights of the pads" }, { "xrr", "ExtendRR" } };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strncmp(name, T[i][0], strlen(T[i][0]))) return T[i][1];
    return "";
}
struct row { int tid, core, share; unsigned long prio; char name[20], state; };      /* share: tenths of a percent */
static struct row g_row[TT_THREADS];             /* menu thread */
static int g_core[2], g_rows;
static void sort(int by_core)
{
    for (int i = 1; i < g_rows; i++) {
        struct row r = g_row[i]; int at = i;
        for (; at > 0 && (by_core && g_row[at - 1].core != r.core ? g_row[at - 1].core > r.core : g_row[at - 1].share < r.share); at--) g_row[at] = g_row[at - 1];
        g_row[at] = r;
    }
}
/* tt->a against what it was the last time. Returns how many threads; g_row has them, the busiest first */
int tt_threads(int by_core)
{
    char *f[6], *p = tt->a.text; int n = 0; long now, took;
    static struct { int tid; unsigned long t; } is[TT_THREADS];
    if (!(p = parts(p, f, 1))) return 0;
    now = (long)number(f[0] + 4); took = tt->was_ms ? now - tt->was_ms : 0;
    for (int k = -1; p && !strncmp(p, "cpu", 3); k++) {      /* the first is both together */
        struct li_cpu c; char b[200], *e = strchr(p, '\n');
        snprintf(b, sizeof b, "\n%.*s", e ? (int)(e - p) : 0, p);
        if (k >= 0 && k < 2 && li_cpu(b, k, &c)) { g_core[k] = li_percent(&tt->cpu[k], &c); tt->cpu[k] = c; }
        if (!e) return 0;
        p = e + 1;
    }
    while (n < TT_THREADS && (p = parts(p, f, 6))) {
        struct row r = { (int)number(f[0]), (int)number(f[1]), 0, number(f[4]), "", f[3][0] };
        unsigned long t = number(f[2]);
        snprintf(r.name, sizeof r.name, "%s", f[5]);
        for (int i = 0; i < tt->nwas && took > 0; i++) if (tt->was[i].tid == r.tid) { r.share = (int)((t - tt->was[i].t) * 10000 / (unsigned long)took); break; }      /* ticks of 10 ms */
        if (r.share > 1000) r.share = 1000;
        is[n].tid = r.tid; is[n].t = t;
        g_row[n++] = r;
    }
    memcpy(tt->was, is, sizeof is); tt->nwas = g_rows = n; tt->was_ms = now;
    sort(by_core);
    return n;
}
void tt_thread_line(int i)
{
    const struct row *r = &g_row[i];
    tt_say(TC_DIM, "%5d   %d  ", r->tid, r->core);
    tt_say(r->share >= 500 ? TC_RED : r->share >= 100 ? TC_AMBER : r->share ? TC_TEXT : TC_DIM, "%3d.%d %%  ", r->share / 10, r->share % 10);
    if (r->prio) tt_say(TC_DIM, "%3lu  ", r->prio); else tt_say(TC_DIM, "  -  ");
    tt_name(r->share ? TC_WHITE : TC_TEXT, r->name); tt_pad(42);
    tt_say(!strncmp(r->name, "xrr", 3) ? TC_GREEN : TC_DIM, "%.36s\n", tt_thread_does(r->name));
}
int tt_thread_share(const char *name)            /* all whose name begins so, tenths of a percent */
{
    int sum = 0;
    for (int i = 0; i < tt->nwas; i++) if (!strncmp(g_row[i].name, name, strlen(name))) sum += g_row[i].share;
    return sum;
}
#define ROWS 19
static void top_show(void)
{
    int busy = 0, n = g_rows;
    for (int i = 0; i < n; i++) busy += g_row[i].share > 0;
    if (tt->turn > n - ROWS) tt->turn = n - ROWS;
    if (tt->turn < 0) tt->turn = 0;
    tt_cut(tt->mark);
    for (int k = 0; k < 2; k++) { tt_say(TC_TEXT, "core %d ", k); tt_bar(g_core[k] < 0 ? 0 : g_core[k], 18); tt_say(TC_TEXT, "   "); }
    tt_say(TC_DIM, "%d threads, %d at work\n", n, busy);
    tt_say(TC_BAR + TC_GREEN, "  TID CORE  SHARE  PRIO  NAME             WHAT IT DOES (? = a guess)"); while (tt->at < TT_COLS) tt_say(TC_BAR + TC_GREEN, " ");
    tt_say(TC_TEXT, "\n");
    for (int i = tt->turn; i < n && i < tt->turn + ROWS; i++) tt_thread_line(i);
}
int go_top(int why)                              /* step 1: there are shares to show; pause: one core after the other */
{
    if (why == TS_START) { tt->nwas = 0; tt->was_ms = 0; tt_say(TC_DIM, "Measuring\n"); return !tt_ask(LI_SYS, "", LS_THREADS); }
    if (why == TS_PUSH) { tt->pause = !tt->pause; tt->turn = 0; sort(tt->pause); }
    if ((why == TS_PUSH || why == TS_TURN) && tt->step) top_show();
    if (why == TS_TICK && tt->since && tt->asked != 2 && xrr_now_ms() - tt->since >= (tt->step ? 2000 : 700)) return !tt_ask(LI_SYS, "", LS_THREADS);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    tt->step = tt->was_ms > 0;
    tt_threads(tt->pause);
    tt->since = xrr_now_ms();
    if (tt->step) top_show();
    return 1;
}
int go_ps(int why)
{
    char *f[5], *p = tt->a.text; int own = 0, n = 0;
    if (why == TS_START) return !tt_ask(LI_SYS, "", LS_PROCS);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    tt_say(TC_BAR + TC_GREEN, "  PID    MEMORY  CORE TIME  NAME                                                \n");
    while ((p = parts(p, f, 5))) {
        unsigned long kb = number(f[3]), s = number(f[2]) / 100;
        n++;
        if (!kb) { own++; continue; }            /* a part of the system itself */
        tt_say(TC_DIM, "%5s  ", f[0]); tt_say(TC_TEXT, "%8s  %4lu:%02lu:%02lu  ", tt_kb(kb), s / 3600, s / 60 % 60, s % 60); tt_name(TC_WHITE, f[4]); tt_say(TC_TEXT, "\n");
    }
    tt_say(TC_DIM, "%d programs. %d more are parts of the system itself\n", n - own, own);
    return 0;
}

/* ---- cores, memory, time ---- */
static void clock_of(unsigned long s) { tt_say(TC_DIM, "%3lu:%02lu:%02lu  ", s / 3600, s / 60 % 60, s % 60); }
int go_cpu(int why)
{
    if (why == TS_START) { memset(tt->cpu, 0, sizeof tt->cpu); tt_say(TC_DIM, "A line every second. BACK stops it\n"); }
    if (why == TS_START || (why == TS_TICK && tt->asked != 2 && xrr_now_ms() - tt->since >= 1000)) { tt->since = xrr_now_ms(); return !tt_ask(LI_LIVE, "", 0); }
    if (why != TS_ANSWER) return 1;
    int pc[2] = { -1, -1 };
    for (int k = 0; k < 2; k++) { struct li_cpu c; if (li_cpu(live(LV_STAT), k, &c)) { pc[k] = li_percent(&tt->cpu[k], &c); tt->cpu[k] = c; } }
    if (pc[0] < 0) return 1;
    clock_of(number(live(LV_UPTIME)));
    for (int k = 0; k < 2 && pc[k] >= 0; k++) { tt_say(TC_TEXT, "  core %d ", k); tt_bar(pc[k], 23); }
    tt_say(TC_TEXT, "\n");
    return 1;
}
static void mem_line(const char *what, unsigned long kb, unsigned long all, int col)
{
    tt_say(TC_TEXT, "%-34s %8s  ", what, tt_kb(kb));
    int n = all ? (int)((uint64_t)kb * 30 / all) : 0;
    for (int i = 0; i < 30; i++) tt_say(i < n ? col : TC_DIM, "%c", i < n ? '#' : '.');
    tt_say(TC_TEXT, "\n");
}
int go_free(int why)
{
    int r = live_once(why);
    if (r < 1) return r + 1;
    const char *m = live(LV_MEMINFO), *own = live(LV_OWN);
    unsigned long all = li_kb(m, "MemTotal:"), shm = li_kb(m, "Shmem:"), cache = li_kb(m, "Cached:") + li_kb(m, "Buffers:"), left = rrp_mem_left_mb(m, NULL) * 1024;
    if (!all) { tt_say(TC_RED, "free: cannot be read\n"); return 0; }
    mem_line("left for more", left, all, left < 40 * 1024 ? TC_RED : TC_GREEN);
    mem_line("the player and the mods", li_kb(live(LV_STATUS), "VmRSS:"), all, TC_CYAN);
    if (li_kb(own, "Sum:")) mem_line("the mods alone, at least", li_kb(own, "Sum:"), all, TC_WHITE);
    mem_line("files kept to read them faster", cache > shm ? cache - shm : 0, all, TC_BLUE);
    mem_line("files in the memory, also of ExtendRR", shm, all, TC_BLUE);
    tt_say(TC_DIM, "%s in all. The kept files are released when the memory is needed.\n", tt_kb(all));
    if (li_kb(own, "Sum:")) {
        tt_say(TC_DIM, "The mods: %s of program and ", tt_kb(li_kb(own, "Program:"))); tt_say(TC_DIM, "%s of fixed memory that is really used.\n", tt_kb(li_kb(own, "Fixed:")));
        tt_prose(TC_DIM, "Memory for pictures, lists and sounds is not included: it is mixed with the memory of the stock program.\n");
    }
    return 0;
}
int go_uptime(int why)
{
    int r = live_once(why), n = 0;
    if (r < 1) return r + 1;
    unsigned long s = number(live(LV_UPTIME)); const char *l = live(LV_LOAD);
    while (l[n] && l[n] != '/' && n < 40) n++;
    tt_say(TC_TEXT, "power is on for %lu h %02lu min %02lu s\n", s / 3600, s / 60 % 60, s % 60);
    if (l[0]) tt_say(TC_TEXT, "load %.*s   (how many threads wanted to run: in the last 1, 5, 15 minutes)\n", (int)strcspn(l, "/") > 14 ? 14 : (int)strcspn(l, "/"), l);
    return 0;
}
int go_temp(int why)
{
    (void)why; const int c = mon_heat ? mon_heat() : -1;
    if (c > 0) tt_say(TC_TEXT, "%d C, from the sensor in the processor\n", c);
    tt_prose(TC_TEXT, c > 0 ? "The player controls its temperature itself.\n" : "The player does not say how warm it is. It controls its temperature itself.\n");
    return 0;
}

/* ---- disks ---- */
static int disk_lines(int sticks)                /* returns how many */
{
    char *f[5], *p = tt->a.text; int n = 0; const char *root = rrp_media_root(); size_t k = strlen(root);
    while ((p = parts(p, f, 5))) {
        unsigned long all = number(f[3]), left = number(f[4]); char b[TT_COLS];
        if (sticks && (strncmp(f[1], root, k) || f[1][k] != '/')) continue;
        int pc = all ? 100 - (int)((uint64_t)left * 100 / all) : 0;
        tt_plain(f[1], b, sizeof b); tt_say(TC_WHITE, "%-24.40s ", b);
        tt_say(TC_DIM, "%-8.8s ", f[2]); tt_say(TC_TEXT, "%8s ", tt_kb(all)); tt_say(TC_TEXT, "%8s left ", tt_kb(left)); tt_bar(pc, 20);
        tt_say(TC_TEXT, "\n"); n++;
    }
    return n;
}
int go_df(int why)
{
    if (why == TS_START) return !tt_ask(LI_SYS, "", LS_DISKS);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    disk_lines(0);
    tt_prose(TC_DIM, "tmpfs is a disk in memory. ExtendRR runs from a tmpfs, and its files are gone after power off.\n");
    return 0;
}
int go_usb(int why)
{
    if (why == TS_START) return !tt_ask(LI_SYS, "", LS_DISKS);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    if (!disk_lines(1)) tt_say(TC_TEXT, "no stick is plugged in\n");
    return 0;
}
static char *spaces(char *t)                     /* a space in a name is written \040 there */
{
    char *o = t;
    for (char *s = t; *s; s++) if (!strncmp(s, "\\040", 4)) { *o++ = ' '; s += 3; } else *o++ = *s;
    *o = 0;
    return t;
}
int go_mount(int why)
{
    char *p = tt->a.text;
    if (why == TS_START) return !tt_ask(LI_SYS, "", LS_MOUNTS);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    for (char *e; (e = strchr(p, '\n')); p = e + 1) {
        char *w[4]; int n = 0; *e = 0;
        for (char *q = p; n < 4 && q; n++) { w[n] = q; if ((q = strchr(q, ' '))) *q++ = 0; }
        if (n < 4) continue;
        tt_name(TC_TEXT, spaces(w[0])); tt_say(TC_DIM, " on "); tt_name(TC_WHITE, spaces(w[1])); tt_say(TC_DIM, " is "); tt_name(TC_TEXT, w[2]);
        tt_say(!strncmp(w[3], "ro", 2) && (!w[3][2] || w[3][2] == ',') ? TC_GREEN : TC_DIM, !strncmp(w[3], "ro", 2) && (!w[3][2] || w[3][2] == ',') ? ", read only\n" : "\n");
    }
    return 0;
}

/* ---- what it says and what it is ---- */
#define LAST 300                                 /* lines of dmesg */
int go_dmesg(int why)
{
    const struct li_answer *a = &tt->a; int n = a->got;
    if (why == TS_START) return !tt_ask(LI_SYS, "", LS_MESSAGES);
    if (why != TS_ANSWER) return 1;
    if (tt_failed("")) return 0;
    for (int l = -1; n > 0; n--) if (a->text[n - 1] == '\n' && ++l == LAST) break;
    if (!n && a->got >= LI_LONG_CHUNK - 1) n += (int)strcspn(a->text, "\n") + 1;      /* it began in the middle of a line */
    while (n < a->got) {
        int e = n, level = 6;
        while (e < a->got && a->text[e] != '\n') e++;
        if (e - n >= 3 && a->text[n] == '<' && a->text[n + 2] == '>') { level = a->text[n + 1] - '0'; n += 3; }      /* "<4>[   12.345678] ..." */
        tt_text(level >= 0 && level <= 3 ? TC_RED : level == 4 ? TC_AMBER : TC_TEXT, a->text + n, e - n); tt_say(TC_TEXT, "\n");
        n = e + 1;
    }
    return 0;
}
int go_version(int why)
{
    const struct li_answer *a = &tt->a; int on = 0, st;
    if (why == TS_START) return !tt_ask(LI_FILE, "/proc/version", 0);
    if (why != TS_ANSWER) return 1;
    for (int i = 0; i < xrr_module_count(); i++) { xrr_module_state(i, &st); on += st > 0; }
    tt_say(TC_GREEN, "ExtendRR  "); tt_say(TC_TEXT, "%s, %d of its %d parts are on\n", XRR_VERSION, on, xrr_module_count());
    tt_say(TC_GREEN, "player  "); tt_say(TC_TEXT, "Pioneer XDJ-RR, firmware 1.08\n");
    tt_say(TC_GREEN, "system  "); if (a->word) tt_say(TC_DIM, "not known\n"); else { tt_text(TC_TEXT, a->text, a->got < 300 ? a->got : 300); tt_fresh(); }
    return 0;
}
