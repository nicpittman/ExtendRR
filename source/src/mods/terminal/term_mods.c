/* term_mods.c -- ExtendRR: the terminal's commands about ExtendRR itself: log, mods, hooks, profile, and the tour (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All but the tour read our own log (loglive.h), which is in the player's memory.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "term.h"
#include "../../ask/rows.h"

static int follow(const char *word)              /* the log from here on. 0 = there is none */
{
    tt->log = loglive_open(word);
    if (!tt->log) tt_say(TC_AMBER, "%s: there is no log\n", tt->run->name);
    return tt->log != NULL;
}
static int starts(const char *t, const char *with) { return !strncmp(t, with, strlen(with)); }

/* ---- log, and tail of it ---- */
#define FIRST 60                                 /* lines of what is there already */
#define AT_ONCE 60
static int colour(const char *w)
{
    static const char *const BAD[] = { "REFUSED", "FAIL", "ERROR", "CRASH", "FATAL" }, *const WARN[] = { "WARN", "SLOW", "UNDERRUN", "LATE", "STUCK" };
    for (unsigned i = 0; i < 5; i++) if (strstr(w, BAD[i])) return TC_RED;
    for (unsigned i = 0; i < 5; i++) if (strstr(w, WARN[i])) return TC_AMBER;
    return TC_TEXT;
}
static void log_line(long nr, const char *word)
{
    long ms; const char *w = loglive_split(loglive_line(tt->log, nr), &ms, NULL);
    if (ms >= 0) tt_say(TC_DIM, "%3ld:%02ld.%01ld ", ms / 60000, ms / 1000 % 60, ms / 100 % 10);
    if (word[0]) tt_match(colour(w), w, word); else tt_text(colour(w), w, (int)strlen(w));
    tt_say(TC_TEXT, "\n");
}
int go_log(int why)
{
    const char *word = tt->run->go == go_log ? tt->arg[1] : ""; long behind;
    if (why == TS_START) return follow(word);
    if (why == TS_PUSH) { tt->pause = !tt->pause; return 1; }
    if (why != TS_TICK) return 1;
    loglive_poll(tt->log, &behind);
    long first = loglive_first(tt->log), last = loglive_last(tt->log);
    if (behind > 0 || tt->pause) return 1;       /* it reads on, and holds the newest 320 */
    if (!tt->step) { tt->step = 1; tt->nr = last - FIRST > first ? last - FIRST : first; if (tt->nr > last) tt_say(TC_DIM, "no new lines yet\n"); }
    if (tt->nr < first) { tt_say(TC_DIM, "... %ld lines left out ...\n", first - tt->nr); tt->nr = first; }
    for (int i = 0; i < AT_ONCE && tt->nr <= last; i++) log_line(tt->nr++, word);
    return 1;
}

/* ---- mods, hooks: from the start of the log. What a part changed and why it was refused stands before its line MODULE ---- */
static const char *module_line(const char *w, char *name, size_t n)      /* "MODULE slip ON" -> its state, and its name */
{
    if (!starts(w, "MODULE ")) return NULL;
    size_t k = strcspn(w + 7, " ");
    snprintf(name, n, "%.*s", (int)k, w + 7);
    return w[7 + k] ? w + 8 + k : w + 7 + k;
}
static int each_line(void (*fn)(const char *w))  /* 1 = there is more to come */
{
    long behind;
    loglive_poll(tt->log, &behind);
    if (!tt->nr) tt->nr = loglive_first(tt->log);
    for (; tt->nr <= loglive_last(tt->log); tt->nr++) fn(loglive_split(loglive_line(tt->log, tt->nr), NULL, NULL));
    return behind > 0;
}
static void why_refused(const char *w)
{
    char name[32]; const char *st = module_line(w, name, sizeof name);
    if (!st) { if (strstr(w, "REFUSED")) snprintf(tt->why, sizeof tt->why, "%s", w); return; }
    if (starts(st, "REFUSED")) { tt_say(TC_RED, "%s ", name); tt_prose(TC_TEXT, "%s\n", tt->why[0] ? tt->why : "no reason given"); tt->count++; }
    tt->why[0] = 0;
}
int go_mods(int why)
{
    int st, n = xrr_module_count(), bad = 0, rows = (n + 3) / 4;
    if (why == TS_TICK) { if (each_line(why_refused)) return 1; if (!tt->count) tt_say(TC_DIM, "the log has no reason\n"); return 0; }
    if (why != TS_START) return 1;
    for (int i = 0; i < n; i++) { xrr_module_state(i, &st); bad += st < 0; }
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < 4 && r + c * rows < n; c++) {
            const char *name = xrr_module_state(r + c * rows, &st); int loaded = xrr_module_loaded(r + c * rows);
            if (c) tt_pad(c * 20);
            tt_say(st < 0 ? TC_RED : st ? TC_GREEN : TC_DIM, "%-8s", st < 0 ? "REFUSED" : st ? "on" : loaded ? "ready" : "off");
            tt_say(st ? TC_TEXT : TC_DIM, "%.11s", name);
        }
        tt_say(TC_TEXT, "\n");
    }
    tt_say(TC_DIM, "on: active. ready: started, not switched on. off: not started.\n");
    if (!bad) return 0;
    tt_say(TC_RED, "%d refused. The player uses its stock function there:\n", bad);
    return follow(" tid=");                      /* every line */
}
static void hook_line(const char *w)
{
    char name[32]; const char *st = module_line(w, name, sizeof name), *one = tt->arg[1];
    if (!st) {
        int code = starts(w, "HOOKED "), slot = starts(w, "PATCHED ");
        if (!code && !slot) return;
        tt->count += code; tt->carry += slot; tt->bytes++;
        if (!one[0]) return;                     /* one part's: its lines are taken back when they turn out to be another's */
        tt_say(TC_DIM, "  "); tt_text(TC_TEXT, w, (int)strlen(w)); tt_say(TC_TEXT, "\n");
        return;
    }
    if (one[0] && strcmp(one, name)) tt_cut(tt->mark);
    else if (tt->count + tt->carry || one[0]) {
        tt->step++;
        tt_name(TC_GREEN, name); tt_pad(14); tt_say(TC_TEXT, "%3d in the code  %3d in tables   ", tt->count, tt->carry); tt_text(TC_DIM, st, (int)strcspn(st, "(")); tt_say(TC_TEXT, "\n");
        tt->mark = tt_mark();
    }
    tt->count = tt->carry = 0;
}
int go_hooks(int why)
{
    if (why == TS_START) return follow(" tid=");
    if (why != TS_TICK) return 1;
    if (each_line(hook_line)) return 1;
    if (tt->count + tt->carry) { tt_cut(tt->mark); tt_say(TC_DIM, "and %d later, while running\n", tt->count + tt->carry); }
    if (!tt->step) tt_say(TC_DIM, tt->arg[1][0] ? "no changes\n" : "no changes\n");
    else if (!tt->arg[1][0]) tt_prose(TC_DIM, "%d places in all, in memory only. After power off, the player program is stock again.\n", (int)tt->bytes);
    return 0;
}

/* ---- profile ---- */
static void profile_line(const char *w)
{
    if (!starts(w, "PROFILE_")) return;
    if (starts(w, "PROFILE_BEGIN")) tt_cut(tt->mark);        /* only the last run */
    tt->count++;
    size_t k = strcspn(w, " ");
    tt_text(TC_GREEN, w, (int)k); tt_text(colour(w), w + k, (int)strlen(w + k)); tt_say(TC_TEXT, "\n");
}
int go_profile(int why)
{
    if (why == TS_START) return follow("PROFILE_");
    if (why != TS_TICK) return 1;
    if (each_line(profile_line)) return 1;
    if (!tt->count) tt_say(TC_TEXT, "no profile in this log yet. MENU > Advanced > Tests makes one.\n");
    return 0;
}

/* ---- the tour ---- */
enum { T_HELLO, T_MACHINE, T_WORK, T_SCREEN, T_SOUND, T_BUSY, T_MODS, T_STICKS, T_FILES, T_LOG, T_END };
XRR_MAY_LACK(xrr_monitor_there);      /* ../monitor/mon.h */
static int no_busy(void) { return !xrr_monitor_there || !xrr_monitor_there(); }      /* 1 = no Performance page in this build: that stop is left out */
static void stop_at(const char *title) { tt_say(TC_BAR + TC_CYAN, " %d of %d  %s ", tt->step - (tt->step > T_BUSY && no_busy()), T_END - 1 - no_busy(), title); tt_say(TC_TEXT, "\n"); }
static void share_line(const char *name, const char *what)
{
    int s = tt_thread_share(name);
    tt_say(TC_WHITE, "  %-12s", name); tt_say(TC_DIM, "%-32s", what); tt_bar((s + 5) / 10, 26); tt_say(TC_TEXT, "\n");
}
static int tour_show(void)                       /* the answer for this stop is there, or it needs none */
{
    int st, on = 0, n = 0; long behind; char *p = tt->a.text; size_t k = strlen(rrp_media_root());
    switch (tt->step) {
    case T_MACHINE: {
        const char *m = li_live(&tt->a, LV_MEMINFO);
        stop_at("What it runs on");
        tt_prose(TC_TEXT, "A Linux computer with two cores and %s of memory. One program, rbp, does everything: sound, screen, buttons and sticks. ExtendRR runs inside that program.\n", tt_kb(li_kb(m, "MemTotal:")));
        tt_say(TC_DIM, "See also: free, uptime, version, ps\n");
        break; }
    case T_WORK:
        n = tt_threads(0);
        stop_at("What is running");
        tt_prose(TC_TEXT, "The program has %d threads. The busiest since the last stop:\n", n);
        for (int i = 0; i < n && i < 6; i++) tt_thread_line(i);
        tt_say(TC_DIM, "See also: top, cpu\n");
        break;
    case T_SCREEN:
        tt_threads(0);
        stop_at("What the screen costs");
        share_line("gui_task", "the stock screen"); share_line("xrr-cdjview", "CDJ View and VJ View"); share_line("xrr-menu", "this menu");
        tt_prose(TC_TEXT, "gui_task draws the waveforms column by column. Measured on a player with two songs: about 65 %% of core 0.\n");
        break;
    case T_SOUND:
        tt_threads(0);
        stop_at("What the sound costs");
        share_line("JuceALSA", "mixes and plays"); share_line("FGPR:", "Master Tempo, one for each deck");
        tt_prose(TC_TEXT, "The sound has priority over everything else. A late block is an audible gap, so ExtendRR never waits, reads or draws in the sound threads.\n");
        break;
    case T_BUSY:
        stop_at("Is the player too busy?");
        tt_prose(TC_TEXT, "The page Performance answers that in one sentence while you play: fine, or what to switch off. Below it: both cores, the spare time of the sound and the memory. White is what " XRR_PRODUCT " takes. PUSH there shows the sentence as one line on every screen.\n");
        tt_say(TC_DIM, "It is in the same menu group: Logs and tests, Performance\n");
        break;
    case T_MODS:
        for (int i = 0; i < xrr_module_count(); i++) { xrr_module_state(i, &st); on += st > 0; }
        stop_at("What ExtendRR changed");
        tt_prose(TC_TEXT, "%d parts are on. Each adds temporary hooks to the program in memory. If a place is not as expected, that part is refused and the stock function stays. ExtendRR writes nothing to the flash memory of the player.\n", on);
        tt_say(TC_DIM, "See also: mods, hooks\n");
        break;
    case T_STICKS:
        stop_at("The sticks");
        for (char *e; (e = strchr(p, '\n')); p = e + 1) { char *where = strchr(p, '\t'); if (where && where < e && !strncmp(where + 1, rrp_media_root(), k) && where[1 + k] == '/') { n++; tt_say(TC_WHITE, "  %.*s\n", (int)strcspn(where + 1, "\t"), where + 1); } }
        tt_prose(TC_TEXT, "The player mounts them in %s. The rekordbox library is in the folder PIONEER. ExtendRR is a few files next to it.\n", rrp_media_root());
        if (!n) tt_say(TC_DIM, "No stick is plugged in.\n");
        tt_say(TC_DIM, "See also: usb, df, ls\n");
        break;
    case T_FILES:
        stop_at("Folders and files");
        tt_prose(TC_TEXT, "files shows the folders of the sticks and of the player: the folder on the left, the selected item on the right. TURN: move. PUSH: open. BACK: one level up. Read-only.\n");
        tt_say(TC_DIM, "SHIFT + pad 1 on deck 1 opens it too\n");
        break;
    case T_LOG:
        stop_at("The log");
        tt_say(TC_TEXT, "ExtendRR writes a log. The last lines:\n");
        if (!tt->log && !(tt->log = loglive_open(""))) break;
        for (int i = 0; i < 16; i++) { loglive_poll(tt->log, &behind); if (behind <= 0) break; }
        for (long i = loglive_last(tt->log) - 4; i <= loglive_last(tt->log); i++) if (i >= loglive_first(tt->log)) log_line(i, "");
        tt_say(TC_DIM, "See also: log, tail, grep\n");
        tt_say(TC_GREEN, "End of the tour. Choose any command to see more.\n");
        return 0;
    }
    return 1;
}
int go_tour(int why)
{
    if (why == TS_START) {
        tt->nwas = 0; tt->was_ms = 0;
        tt_say(TC_TEXT, "A tour of the player in %d steps. PUSH: next. BACK: end.\n", T_END - 1 - no_busy());
        return !tt_ask(LI_SYS, "", LS_THREADS);  /* to count from */
    }
    if (why == TS_ANSWER) {
        if (tt->a.what == LI_LIVE || tt->step) { if (tt_failed("")) return 0; return tour_show(); }
        tt_threads(0);
        return 1;
    }
    if (why != TS_PUSH || tt->asked == 2) return 1;
    if (++tt->step == T_BUSY && no_busy()) tt->step++;
    if (tt->step == T_BUSY || tt->step == T_MODS || tt->step == T_FILES || tt->step == T_LOG) return tour_show();
    return !tt_ask(tt->step == T_MACHINE ? LI_LIVE : LI_SYS, "", tt->step == T_MACHINE ? 0 : tt->step == T_STICKS ? LS_DISKS : LS_THREADS);
}
