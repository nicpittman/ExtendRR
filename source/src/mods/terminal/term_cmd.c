/* term_cmd.c -- ExtendRR: the terminal's commands: the list of them, how one runs, and the small ones (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A command is a function that is called again and again: when it starts, with the reader's answer, 25 times a second, and with the
 * knob. It never waits. A new one: a line in the table, which is also the order they are chosen in, and it may only read.
 */
#include "../../core/xrr.h"
#include "term.h"

static int go_help(int), go_history(int), go_clear(int), go_save(int), go_sudo(int), go_duck(int);

#define DIR_  { A_DIR | A_MAY }
#define FILE_ { A_FILE }
const struct tt_cmd tt_cmds[] = {
    { "help",    { A_TOPIC | A_MAY },  "[keys]",    "All commands. help keys: the first screen again", go_help, NULL },
    { "files",   { 0 },                "",          "Browse the folders and open files",              go_files, NULL },
    { "tour",    { 0 },                "",          "A guided tour of what runs in the player",    go_tour, "continue" },
    { "top",     { 0 },                "",          "What is using the processor, busiest first",   go_top, "other order" },
    { "log",     { A_WORD | A_MAY },   "[word]",    "The ExtendRR log, live. Add a word to filter it",   go_log, "pause" },
    { "mods",    { 0 },                "",          "Every part of ExtendRR: on, off or not running, and why",             go_mods, NULL },
    { "hooks",   { A_MODULE | A_MAY }, "[part]",    "Where ExtendRR changed the player's program, in memory only",     go_hooks, NULL },
    { "profile", { 0 },                "",          "The last results of the performance profile",                   go_profile, NULL },
    { "cpu",     { 0 },                "",          "How busy the two processor cores are, every second",               go_cpu, NULL },
    { "ls",      DIR_,                 "[folder]",  "What is in a folder",                                           go_ls, NULL },
    { "ll",      DIR_,                 "[folder]",  "The same with sizes and dates",                                 go_ll, NULL },
    { "cd",      DIR_,                 "[folder]",  "Go to a folder. PUSH: open. [here]: use this folder",              go_cd, NULL },
    { "cat",     FILE_,                "file",      "Show a text, at most its first 64 KB",                          go_cat, NULL },
    { "head",    FILE_,                "file",      "The first 20 lines of a text",                                  go_head, NULL },
    { "tail",    FILE_,                "file",      "The last 20 lines. The ExtendRR log continues live",               go_tail, "pause" },
    { "grep",    { A_WORD, A_FILE },   "word file", "Lines of a text that contain a word",                      go_grep, NULL },
    { "free",    { 0 },                "",          "What is using the memory, and how much is free",                      go_free, NULL },
    { "ps",      { 0 },                "",          "Every program that is running",                                       go_ps, NULL },
    { "df",      { 0 },                "",          "The disks, and how full they are",                              go_df, NULL },
    { "usb",     { 0 },                "",          "The sticks in USB 1 and USB 2",                                 go_usb, NULL },
    { "mount",   { 0 },                "",          "Where each disk is attached",                         go_mount, NULL },
    { "dmesg",   { 0 },                "",          "Messages from the system: sticks, drivers, errors",   go_dmesg, NULL },
    { "uptime",  { 0 },                "",          "How long the player has been on, and how busy it is",         go_uptime, NULL },
    { "temp",    { 0 },                "",          "The temperature of the player",                                      go_temp, NULL },
    { "version", { 0 },                "",          "ExtendRR, the firmware, the system",                              go_version, NULL },
    { "history", { A_HIST | A_MAY },   "[line]",    "The last commands, to run one again",                           go_history, NULL },
    { "save",    { 0 },                "",          "Save this text to ExtendRR_LOG on the stick",     go_save, NULL },
    { "clear",   { 0 },                "",          "Clear the screen",                                    go_clear, NULL },
    { "sudo",    { 0 },                "",          "For when you really mean it",                                   go_sudo, NULL },
    { "duck",    { 0 },                "",          "Tell it what is wrong",                                         go_duck, NULL },
};
const int tt_ncmds = (int)(sizeof tt_cmds / sizeof *tt_cmds);

/* ---- how one runs ---- */
#define HISTORY 8
static char g_hist[HISTORY][160]; static int g_nhist;      /* stays when the page is left: words apart by \x1f, the newest last */

int tt_history(int i, char *out, size_t n)
{
    if (i < 0 || i >= g_nhist) return 0;
    snprintf(out, n, "%s", g_hist[g_nhist - 1 - i]);
    return 1;
}
static void remember(void)
{
    char b[3 * LI_PATH + 8]; int n = snprintf(b, sizeof b, "%s", tt->cmd->name);
    for (int i = 1; i <= 2 && tt->arg[i][0]; i++) n += snprintf(b + n, sizeof b - (size_t)n, "\x1f%s", tt->arg[i]);
    if (n >= (int)sizeof g_hist[0] || (tt->cmd->arg[0] == (A_HIST | A_MAY) && tt->arg[1][0])) return;
    for (int i = 0; i < g_nhist; i++) if (!strcmp(g_hist[i], b)) { memmove(g_hist[i], g_hist[i + 1], sizeof g_hist[0] * (size_t)(g_nhist - 1 - i)); g_nhist--; break; }
    if (g_nhist == HISTORY) { memmove(g_hist[0], g_hist[1], sizeof g_hist[0] * (HISTORY - 1)); g_nhist--; }
    memcpy(g_hist[g_nhist++], b, (size_t)n + 1);
}
void tt_run(void)
{
    char typed[3 * LI_PATH + 8];
    tt_fresh();
    tt_say(TC_GREEN, "extendrr"); tt_say(TC_DIM, ":"); tt_name(TC_BLUE, tt_short(tt_cwd)); tt_say(TC_DIM, "$ ");
    tt_typed(typed, sizeof typed); tt_name(TC_WHITE, typed); tt_say(TC_TEXT, "\n");
    remember();
    tt->run = tt->cmd; tt->step = tt->turn = tt->count = tt->pause = tt->carry = tt->hit = 0; tt->since = 0; tt->nr = 0; tt->bytes = 0; tt->mark = tt_mark();
    tt->module[0] = tt->why[0] = 0; tt->up = 0; tt->began = xrr_now_ms();
    tt_after(tt->run->go(TS_START));
}
void tt_after(int goes_on)
{
    if (goes_on || !tt->run) return;
    if (tt->run->go == go_files) tt_files_leave();
    tt->run = NULL;
    loglive_close(tt->log); tt->log = NULL;
    if (tt->asked == 2) { li_forget(); tt->asked = 0; }
    tt_fresh();
    tt_begin();
}
void tt_stop(void) { if (!tt->run) return; if (tt->run->go != go_files) { tt_fresh(); tt_say(TC_DIM, "^C\n"); } tt_after(0); }
void tt_start(const char *line)
{
    size_t k = strcspn(line, "\x1f"); int c = 0;
    if (tt->run) tt_stop();
    while (c < tt_ncmds && (strncmp(tt_cmds[c].name, line, k) || tt_cmds[c].name[k])) c++;
    if (c == tt_ncmds) return;
    memset(tt->arg, 0, sizeof tt->arg);
    tt->cmd = &tt_cmds[c];
    for (int i = 1; i <= 2 && line[k]; i++) { line += k + 1; k = strcspn(line, "\x1f"); snprintf(tt->arg[i], sizeof tt->arg[i], "%.*s", (int)(k < LI_PATH ? k : LI_PATH - 1), line); }
    tt_run();
}

/* ---- the small ones ---- */
static int go_help(int why)
{
    static const char *const GROUP[][2] = {
        { "Look around", "files  ls  ll  cd  cat  head  tail  grep" }, { "The system", "top  cpu  free  ps  df  usb  mount  dmesg  uptime  temp" },
        { "ExtendRR", "log  mods  hooks  profile  version" }, { "This page", "tour  history  save  clear" } };
    (void)why;
    if (!strcmp(tt->arg[1], "keys")) { tt->keys = 1; return 0; }
    tt_prose(TC_AMBER, "The terminal is read-only. No command changes or deletes anything.\n");
    for (unsigned i = 0; i < sizeof GROUP / sizeof *GROUP; i++) { tt_say(TC_GREEN, "  %s", GROUP[i][0]); tt_pad(16); tt_say(TC_TEXT, "%s\n", GROUP[i][1]); }
    tt_prose(TC_DIM, "TURN: choose. PUSH: run. BACK: one step back. HOLD BACK: out. SHIFT + TURN: scroll. SHIFT + PUSH: save this text to the stick. help keys: the first screen again.\n");
    return 0;
}
static int go_history(int why)
{
    char b[160]; (void)why;
    for (int i = 0; tt->arg[1][0] && tt_history(i, b, sizeof b); i++) {
        for (char *p = b; *p; p++) if (*p == '\x1f') *p = ' ';
        if (!strcmp(b, tt->arg[1])) { tt_history(i, b, sizeof b); tt->run = NULL; tt_start(b); return 1; }      /* 1: that one runs now, or is done already */
    }
    for (int i = HISTORY - 1; i >= 0; i--) if (tt_history(i, b, sizeof b)) { tt_say(TC_DIM, "%3d  ", g_nhist - i); for (char *p = b; *p; p++) if (*p == '\x1f') *p = ' '; tt_name(TC_TEXT, b); tt_say(TC_TEXT, "\n"); }
    return 0;
}
static int go_clear(int why) { (void)why; tt_clear(); return 0; }
static int go_save(int why) { (void)why; tt_save(); return 0; }
static int go_sudo(int why)
{
    static int times; (void)why;
    tt_say(TC_TEXT, "%s\n", times++ % 2 ? "sudo: still no. Even root only reads here." : "sudo: you are not in the sudoers file. The duck has been told.");
    return 0;
}
static int go_duck(int why)
{
    static const char *const SAY[] = { "What did you expect to happen? And what happened?", "Is it plugged in?", "What changed since it last worked?", "Say it once more, slowly.", "Did you look into the log?" };
    static unsigned n; (void)why;
    tt_say(TC_AMBER, "      __\n  ___( o)>  "); tt_say(TC_WHITE, "%s\n", SAY[n++ % (sizeof SAY / sizeof *SAY)]);
    tt_say(TC_AMBER, "  \\ <_. )\n   `---'\n");
    return 0;
}
