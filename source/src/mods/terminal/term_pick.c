/* term_pick.c -- ExtendRR: typing in the terminal without a keyboard (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Under the line stands what can come next, as shells show it after TAB: first the commands, then what is really there, folder by
 * folder. TURN moves over it, PUSH takes it, BACK takes the last part away again. A word to look for is one of a few, or letter by letter.
 * Folders: "../" is always first and "[here]" is this one; PUSH on another goes in and shows what is in there. For cd and for a file the
 * cursor then stands on the first name, for ls on [here].
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "term.h"

enum { K_CMD, K_NAMES, K_WORDS, K_LETTERS, K_LINES, K_PARTS, K_TOPICS };      /* tt->p.kind */
static const char *const WORD[] = { "REFUSED", "WARN", "ERROR", "FAIL", "MODULE", "MENU", "CPU_", "MEM", "USB", "FULLCHECK", "BRW_", "CDJVIEW" };
#define N_WORD ((int)(sizeof WORD / sizeof *WORD))
static const char LETTER[] = "abcdefghijklmnopqrstuvwxyz0123456789_-. ";
#define ROWS 4                                   /* of choices */
static int g_was;                                /* the last command: the next one is chosen from there */

static int want(void) { return tt->n ? tt->cmd->arg[tt->n - 1] & ~A_MAY : 0; }
static int may(void)  { return tt->n && (tt->cmd->arg[tt->n - 1] & A_MAY); }
static void spec(int s) { tt->p.spec[tt->p.nspec++] = (uint8_t)s; }
static void count(int names) { tt->p.n = tt->p.nspec + names; }
static void grid(int longest)                    /* columns as wide as the longest name, but at least two of them */
{
    tt->p.wide = longest + 2 > TT_COLS / 2 ? TT_COLS / 2 : longest + 2;
    tt->p.per = TT_COLS / (tt->p.wide > 4 ? tt->p.wide : (tt->p.wide = 5));
}
static void top(void)
{
    int row = tt->p.cur / tt->p.per, first = tt->p.top;
    tt->p.top = row < first ? row : row >= first + ROWS ? row - ROWS + 1 : first;
}
static void ask_names(void)
{
    char path[LI_PATH];
    int fits = tt_where(tt->arg[tt->n], path);
    tt->p.nspec = tt->p.word = 0;
    if (!fits || strcmp(path, "/")) spec(TP_UP);
    if (want() == A_DIR) { if (!tt->p.find[0]) tt->p.cur = tt->p.nspec; spec(TP_HERE); }
    if (!tt->arg[tt->n][0]) {
        if (want() == A_FILE && strcmp(tt_cwd, XRR_DIR)) spec(TP_LOG);
        spec(TP_HOME); spec(TP_ROOT); spec(TP_MEDIA);
        if (want() == A_FILE && !tt->p.find[0]) snprintf(tt->p.find, sizeof tt->p.find, "%s", tt->fx.find);      /* where the explorer was, if it is in here */
    }
    count(0); grid(12);
    tt->p.wait = 1; tt->p.first = want() == A_FILE || tt->cmd->go == go_cd;
    if (!fits) { tt->p.wait = 0; tt->p.word = LI_TOO_DEEP; return; }
    tt->asked = 1;
    if (li_ask(LI_LIST, path, (uint32_t)tt_lists(path))) { tt->p.wait = 0; tt->p.word = LI_GONE; }
}
void tt_names(void)
{
    char b[80]; int most = 10, k = 0;
    const struct li_answer *a = &tt->names;
    if (!tt->p.wait || tt->p.kind != K_NAMES) return;
    tt->p.wait = 0; tt->p.word = a->word;
    for (int i = 0; !a->word && i < a->n; i++) {
        int type = li_type(a, i), len;
        if (type != LT_DIR && (type != LT_FILE || want() == A_DIR)) continue;
        if ((len = tt_plain(li_name(a, i), b, sizeof b) + (type == LT_DIR)) > most) most = len;
        if (tt->p.find[0] && !strcmp(li_name(a, i), tt->p.find)) { tt->p.cur = tt->p.nspec + k; tt->p.first = 0; }
        tt->p.idx[k++] = (uint16_t)i;
    }
    if (tt->p.first && k) tt->p.cur = tt->p.nspec;
    tt->p.find[0] = 0;
    count(k); grid(most);
    if (tt->p.cur >= tt->p.n) tt->p.cur = 0;
    top();
}
static void next_arg(void)                       /* tt->n is an argument: what can it be */
{
    tt->p.cur = tt->p.top = tt->p.nspec = tt->p.wait = tt->p.word = 0;
    if (want() == A_DIR || want() == A_FILE) { tt->p.kind = K_NAMES; ask_names(); return; }
    if (may()) spec(TP_ENTER);
    if (want() == A_WORD)        { tt->p.kind = K_WORDS; spec(TP_ABC); count(N_WORD); grid(12); }
    else if (want() == A_HIST)   { char b[160]; int k = 0; tt->p.kind = K_LINES; while (tt_history(k, b, sizeof b)) k++; count(k); tt->p.per = 1; tt->p.wide = TT_COLS; }
    else if (want() == A_MODULE) { tt->p.kind = K_PARTS; count(xrr_module_count()); grid(12); }
    else if (want() == A_TOPIC)  { tt->p.kind = K_TOPICS; count(1); grid(12); }
}
void tt_begin(void)
{
    memset(tt->arg, 0, sizeof tt->arg);
    memset(&tt->p, 0, sizeof tt->p);
    tt->n = 0; tt->cmd = NULL;
    tt->p.kind = K_CMD; count(tt_ncmds); grid(7);
    tt->p.cur = g_was < tt_ncmds ? g_was : 0; top();
}
static void taken(void)                          /* this argument is there */
{
    if (tt->n == 2 || !tt->cmd->arg[tt->n] || (tt->n && tt->arg[tt->n + 1][0])) { tt_run(); return; }      /* the last: tt_grep_in */
    tt->n++; next_arg();
}
static int longer(const char *more, const char *more2)       /* to the argument. 0 = no room */
{
    char *a = tt->arg[tt->n]; size_t n = strlen(a), k = strlen(more), k2 = strlen(more2);
    if (n + k + k2 >= LI_PATH) return 0;
    memcpy(a + n, more, k); memcpy(a + n + k, more2, k2 + 1);
    return 1;
}
void tt_grep_in(const char *path)
{
    tt_begin();
    for (tt->cmd = tt_cmds; tt->cmd->go != go_grep;) tt->cmd++;
    snprintf(tt->arg[2], LI_PATH, "%s", path);
    tt->n = 1; next_arg();
}
/* One folder up from what is typed: its last name goes, or one more "../" */
static void one_up(void)
{
    char *a = tt->arg[tt->n], *s; size_t n = strlen(a);
    while (n > 1 && a[n - 1] == '/') a[--n] = 0;
    s = strrchr(a, '/'); s = s ? s + 1 : a;
    if (!*s || !strcmp(s, "..") || !strcmp(s, "~")) { if (*s) longer("/", ""); longer("../", ""); return; }
    snprintf(tt->p.find, sizeof tt->p.find, "%s", s);
    *s = 0;
}
int tt_turn(int d, int fast)
{
    int n = tt->p.n, to = tt->p.cur + d * (!fast ? 1 : n > 80 ? tt->p.per * ROWS : tt->p.per);
    to = to < 0 ? 0 : to >= n ? n - 1 : to;
    tt->p.first = 0;
    if (to == tt->p.cur || n < 1) return 0;
    tt->p.cur = to; top();
    return 1;
}
int tt_push(void)
{
    int at = tt->p.cur, k = at - tt->p.nspec, s = k < 0 ? tt->p.spec[at] : TP_N;
    char *a = tt->arg[tt->n];
    if (at >= tt->p.n) return 0;
    if (s == TP_ENTER || s == TP_HERE) { if (tt->p.kind == K_LETTERS && !a[0] && !may()) return 0; taken(); return 1; }
    switch (tt->p.kind) {
    case K_CMD: g_was = k; tt->came = 0; tt->cmd = &tt_cmds[k]; taken(); return 1;
    case K_NAMES:
        if (s == TP_LOG) { snprintf(a, LI_PATH, "~/%s", strrchr(XRR_LOG, '/') + 1); taken(); return 1; }
        tt->p.find[0] = 0;
        if (s == TP_UP) one_up();
        else if (s < TP_N) snprintf(a, LI_PATH, "%s", s == TP_HOME ? "~/" : s == TP_ROOT ? "/" : rrp_media_root());
        if (s == TP_MEDIA && !longer("/", "")) return 0;
        if (s == TP_N) {
            int i = tt->p.idx[k], dir = li_type(&tt->names, i) == LT_DIR;
            if (!longer(li_name(&tt->names, i), dir ? "/" : "")) { tt->p.word = LI_TOO_DEEP; return 1; }
            if (!dir) { taken(); return 1; }
        }
        tt->p.cur = tt->p.top = 0; ask_names();
        return 1;
    case K_WORDS:
        if (s == TP_ABC) { tt->p.kind = K_LETTERS; tt->p.nspec = 0; spec(TP_ENTER); count((int)sizeof LETTER - 1); tt->p.wide = 6; tt->p.per = 13; tt->p.cur = 1; top(); return 1; }
        snprintf(a, LI_PATH, "%s", WORD[k]); taken(); return 1;
    case K_LETTERS: { char c[2] = { LETTER[k], 0 }; if (strlen(a) < 30) longer(c, ""); return 1; }
    case K_LINES: { char b[160]; if (!tt_history(k, b, sizeof b)) return 0; for (char *p = b; *p; p++) if (*p == '\x1f') *p = ' '; snprintf(a, LI_PATH, "%s", b); taken(); return 1; }
    case K_TOPICS: snprintf(a, LI_PATH, "keys"); taken(); return 1;
    default: { int st; snprintf(a, LI_PATH, "%s", xrr_module_state(k, &st)); taken(); return 1; }
    }
}
int tt_back(void)                              /* 0 = there is nothing left to take away */
{
    char *a = tt->arg[tt->n]; size_t n = strlen(a);
    if (!tt->n) { if (!tt->came) return 0; tt_files_again(); return 1; }
    if (tt->p.kind == K_LETTERS && n) { a[n - 1] = 0; return 1; }
    if (tt->p.kind == K_NAMES && n) {            /* one folder up, and the cursor on it */
        if (a[n - 1] == '/') a[n - 1] = 0;
        char *s = strrchr(a, '/');
        snprintf(tt->p.find, sizeof tt->p.find, "%s", s ? s + 1 : a);
        if (s) s[1] = 0; else a[0] = 0;
        tt->p.cur = tt->p.top = 0; ask_names();
        return 1;
    }
    if (tt->p.kind == K_LETTERS) { next_arg(); return 1; }
    if (tt->came && tt->n == 1 && tt->arg[2][0]) { tt_files_again(); return 1; }      /* tt_grep_in */
    a[0] = 0;
    if (tt->asked == 1) { li_forget(); tt->asked = 0; }
    if (--tt->n) { tt->arg[tt->n][0] = 0; next_arg(); } else tt_begin();
    return 1;
}
void tt_item(int i, char *out, size_t n, int *col)
{
    static const char *const SPEC[TP_N] = { "[Enter]", "[here]", "", "../", "~/", "/", "", "[abc...]" };
    int k = i - tt->p.nspec, s = k < 0 ? tt->p.spec[i] : TP_N, st;
    out[0] = 0; *col = TC_TEXT;
    if (i >= tt->p.n) return;
    if (s < TP_N) { *col = s == TP_ENTER || s == TP_HERE || s == TP_ABC ? TC_GREEN : s == TP_LOG ? TC_AMBER : TC_BLUE; snprintf(out, n, "%s%s", s == TP_LOG ? strrchr(XRR_LOG, '/') + 1 : s == TP_MEDIA ? rrp_media_root() : tt->p.kind == K_LETTERS ? "[ok]" : SPEC[s], s == TP_MEDIA ? "/" : ""); return; }
    switch (tt->p.kind) {
    case K_CMD: snprintf(out, n, "%s", tt_cmds[k].name); return;
    case K_TOPICS: snprintf(out, n, "keys"); return;
    case K_NAMES: {
        int j = tt->p.idx[k], dir = li_type(&tt->names, j) == LT_DIR;
        int len = tt_plain(li_name(&tt->names, j), out, n > 1 ? n - 1 : n);
        if (dir && n > 1) { out[len] = '/'; out[len + 1] = 0; *col = TC_BLUE; }
        return;
    }
    case K_WORDS: snprintf(out, n, "%s", WORD[k]); return;
    case K_LETTERS: snprintf(out, n, "%s", LETTER[k] == ' ' ? "' '" : (char[2]){ LETTER[k], 0 }); return;
    case K_LINES: tt_history(k, out, n); for (char *p = out; *p; p++) if (*p == '\x1f') *p = ' '; return;
    default: snprintf(out, n, "%s", xrr_module_state(k, &st)); *col = st < 0 ? TC_RED : st ? TC_TEXT : TC_DIM;
    }
}
/* The line under the choices */
void tt_help(char *out, size_t n)
{
    static const char *const WHY[] = { "", "The file is gone", "The system refuses access", "A link to another place. Links are not followed", "", "A system file. Not opened here", "Another kind of disk. Not opened here", "The file has just changed", "The name of this place is too long" };
    int k = tt->p.cur - tt->p.nspec, s = k < 0 && tt->p.cur < tt->p.n ? tt->p.spec[tt->p.cur] : TP_N;
    if (tt->p.word > 0 && tt->p.word < (int)(sizeof WHY / sizeof *WHY)) { snprintf(out, n, "%s", WHY[tt->p.word]); return; }
    if (tt->p.kind == K_CMD) { const struct tt_cmd *c = &tt_cmds[k < tt_ncmds ? k : 0]; snprintf(out, n, "%s%s%s: %s", c->name, c->form[0] ? " " : "", c->form, c->help); return; }
    if (tt->p.wait) { snprintf(out, n, "Reading the names"); return; }
    if (s == TP_ENTER) { snprintf(out, n, tt->p.kind == K_LETTERS ? "Use this word" : "Just so"); return; }
    if (s == TP_HERE) {
        char b[LI_PATH], t[LI_PATH]; size_t len;
        if (!tt_where(tt->arg[tt->n], b)) { out[0] = 0; return; }
        tt_plain(tt_short(b), t, sizeof t); len = strlen(t);
        snprintf(out, n, "%s %s%s", tt->cmd->go == go_cd ? "Stay in" : "This folder:", len > 55 ? "..." : "", len > 55 ? t + len - 55 : t); return;
    }
    if (tt->p.kind == K_NAMES && s == TP_N) {
        char b[TT_COLS + 1]; int all = tt->p.n - tt->p.nspec;
        if (tt->p.cur >= tt->p.n) { snprintf(out, n, "Empty folder"); return; }
        tt_plain(li_name(&tt->names, tt->p.idx[k]), b, all > 12 ? 60 : sizeof b);
        if (all > 12) snprintf(out, n, "%d of %d%s  %s", k + 1, all, tt->names.more || tt->names.all > tt->names.n ? ", and more" : "", b); else snprintf(out, n, "%s", b);
        return;
    }
    snprintf(out, n, "%s", s == TP_UP ? "One folder up" : s == TP_HOME ? "Home: what ExtendRR keeps in memory" : s == TP_ROOT ? "The system of the player" : s == TP_MEDIA ? "The sticks" : s == TP_LOG ? "The ExtendRR log"
             : s == TP_ABC ? "Another word, letter by letter" : tt->p.kind == K_WORDS ? "Lines with this word, in small or capital letters" : tt->p.kind == K_LINES ? "Run it again" : tt->p.kind == K_LETTERS ? "Add a letter. BACK deletes one" : tt->p.kind == K_TOPICS ? "The picture of the keys" : "This part of ExtendRR");
}
void tt_prompt(char *out, size_t n) { snprintf(out, n, "extendrr:%s$ ", tt_short(tt_cwd)); }
void tt_typed(char *out, size_t n)
{
    int k = snprintf(out, n, "%s", tt->cmd ? tt->cmd->name : "");
    for (int i = 1; tt->cmd && i <= 2 && (size_t)k < n; i++) if (tt->arg[i][0] || i == tt->n) k += snprintf(out + k, n - (size_t)k, " %s", tt->arg[i]);
}
