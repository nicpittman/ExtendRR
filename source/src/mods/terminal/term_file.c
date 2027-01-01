/* term_file.c -- ExtendRR: the terminal's commands that look at files: ls, ll, cd, cat, head, tail, grep (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * None of them opens a file: Look inside's reader does (li_read.c), with its list of what is never opened, and its limits.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "term.h"

#define SHOWN 400                                /* names of one folder; there are 1000 lines */
#define LINES 20                                 /* head, tail */
#define HITS  200                                /* grep */
#define MOST  (8 * 1024 * 1024)

char tt_cwd[LI_PATH] = XRR_DIR;

/* ---- names of places ---- */
int tt_where(const char *t, char out[LI_PATH])
{
    size_t n = 0;
    if (*t == '/') out[0] = 0;
    else if (*t == '~' && (!t[1] || t[1] == '/')) { snprintf(out, LI_PATH, "%s", XRR_DIR); t++; }
    else snprintf(out, LI_PATH, "%s", tt_cwd);
    n = strlen(out);
    while (n && out[n - 1] == '/') out[--n] = 0;
    while (*t) {
        size_t k = strcspn(t, "/");
        if (k == 2 && t[0] == '.' && t[1] == '.') { while (n && out[n - 1] != '/') n--; if (n) n--; out[n] = 0; }
        else if (k && !(k == 1 && t[0] == '.')) {
            if (n + k + 2 > LI_PATH) return 0;
            out[n++] = '/'; memcpy(out + n, t, k); n += k; out[n] = 0;
        }
        t += k; while (*t == '/') t++;
    }
    if (!n) { out[0] = '/'; out[1] = 0; }
    return 1;
}
int tt_lists(const char *path) { return !strcmp(path, XRR_DIR) || !strcmp(path, rrp_media_root()); }
const char *tt_short(const char *path)
{
    static char b[LI_PATH]; size_t n = strlen(XRR_DIR);
    if (strncmp(path, XRR_DIR, n) || (path[n] && path[n] != '/')) return path;
    snprintf(b, sizeof b, "~%.*s", LI_PATH - 2, path + n);
    return b;
}
int tt_failed(const char *name)
{
    static const char *const WHY[] = { "", "it is gone", "the system refuses access", "a link to ", "a device or a pipe. These are never opened here", "a system file. Reading it can change something",
                                       "another kind of disk. Reading it can slow down the player", "the file has just changed. Try again", "the name is too long" };
    const struct li_answer *a = &tt->a; char b[TT_COLS];
    if (!a->word) return 0;
    tt_plain(name, b, sizeof b);
    tt_say(TC_RED, "%s: %s%s%s", tt->run ? tt->run->name : "", b, b[0] ? ": " : "", WHY[a->word > 0 && a->word < (int)(sizeof WHY / sizeof *WHY) ? a->word : LI_CANNOT]);
    if (a->word == LI_IS_LINK) { if (a->what != LI_LIST && a->text[0]) tt_name(TC_RED, a->text); else tt_say(TC_RED, "another place"); tt_say(TC_RED, ". Links are not followed here"); }
    tt_say(TC_RED, "\n");
    return 1;
}
static int ask(int what, uint32_t at)            /* about the first argument */
{
    if (!tt_where(tt->arg[1], tt->path)) { tt_say(TC_RED, "%s: the name is too long\n", tt->run->name); return 0; }
    return !tt_ask(what, tt->path, what == LI_LIST ? at | (uint32_t)tt_lists(tt->path) : at);
}

/* ---- ls, ll, cd ---- */
static int kind_col(int type) { return type == LT_DIR ? TC_BLUE : type == LT_LINK ? TC_CYAN : type == LT_FILE ? TC_TEXT : TC_AMBER; }
static const char *kind_end(int type) { return type == LT_DIR ? "/" : type == LT_LINK ? "@" : type == LT_FILE ? "" : "="; }
static void rest(int shown)
{
    const struct li_answer *a = &tt->a;
    if (!a->n) tt_say(TC_DIM, "empty\n");
    else if (shown < a->n || a->more || a->all > a->n) tt_say(TC_DIM, "%d of %d%s names\n", shown, a->all, a->more ? " or more" : "");
}
int go_ls(int why)
{
    const struct li_answer *a = &tt->a; char b[256]; int wide = 8, n = a->n < SHOWN ? a->n : SHOWN;
    if (why == TS_START) return ask(LI_LIST, 0);
    if (why != TS_ANSWER) return 1;
    if (tt_failed(tt->arg[1])) return 0;
    for (int i = 0; i < n; i++) { int w = tt_plain(li_name(a, i), b, sizeof b) + 3; if (w > wide) wide = w; }
    int per = wide > TT_COLS ? 1 : (TT_COLS + 2) / wide, rows = (n + per - 1) / per;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < per && r + c * rows < n; c++) {      /* down, then across, as ls does */
            int i = r + c * rows, type = li_type(a, i);
            if (c) tt_pad(c * wide);
            tt_name(kind_col(type), li_name(a, i)); tt_say(TC_DIM, "%s", kind_end(type));
        }
        tt_say(TC_TEXT, "\n");
    }
    rest(n);
    return 0;
}
int go_ll(int why)
{
    const struct li_answer *a = &tt->a; char date[60];
    if (why == TS_START) return ask(LI_LIST, LI_SIZES);
    if (why != TS_ANSWER) return 1;
    if (tt_failed(tt->arg[1])) return 0;
    for (int i = 0; i < a->nst; i++) {
        int type = li_type(a, i);
        if (type == LT_FILE) tt_say(TC_TEXT, "%10s  ", a->st[i].size < 10000 ? (snprintf(date, sizeof date, "%d", (int)a->st[i].size), date) : tt_kb((uint64_t)a->st[i].size / 1024));
        else tt_say(TC_DIM, "%10s  ", type == LT_DIR ? "folder" : type == LT_LINK ? "link" : "no file");
        if (a->st[i].mtime) li_date(a->st[i].mtime, date, sizeof date); else date[0] = 0;
        tt_say(TC_DIM, "%16s  ", date);
        tt_name(kind_col(type), li_name(a, i)); tt_say(TC_DIM, "%s\n", kind_end(type));
    }
    rest(a->nst);
    return 0;
}
int go_cd(int why)
{
    if (why == TS_START) { if (!tt->arg[1][0]) { snprintf(tt_cwd, sizeof tt_cwd, "%s", XRR_DIR); return 0; } return ask(LI_LIST, 0); }
    if (why != TS_ANSWER) return 1;
    if (!tt_failed(tt->arg[1])) snprintf(tt_cwd, sizeof tt_cwd, "%s", tt->path);
    return 0;
}

/* ---- cat, head, tail ---- */
static void bytes(void)                          /* no text: how it begins */
{
    const struct li_answer *a = &tt->a;
    tt_say(TC_AMBER, "Not a text. Its first bytes, of %s:\n", tt_kb(a->size > 0 ? (uint64_t)a->size / 1024 : 0));
    for (int r = 0; r < 8 && r * 16 < a->got; r++) {
        tt_say(TC_DIM, "%04x  ", r * 16);
        for (int i = r * 16; i < r * 16 + 16; i++) if (i < a->got) tt_say(TC_TEXT, "%02x ", (unsigned char)a->text[i]); else tt_say(TC_TEXT, "   ");
        tt_say(TC_TEXT, " ");
        for (int i = r * 16; i < r * 16 + 16 && i < a->got; i++) { unsigned char c = (unsigned char)a->text[i]; tt_say(TC_AMBER, "%c", c >= 32 && c < 127 ? c : '.'); }
        tt_say(TC_TEXT, "\n");
    }
}
static int is_text(void)                         /* tt->a; else it was said why not */
{
    if (tt_failed(tt->arg[1])) return 0;
    if (tt->a.binary) { bytes(); return 0; }
    if (!tt->a.got && !tt->a.at) { tt_say(TC_DIM, "an empty file\n"); return 0; }
    return 1;
}
int go_cat(int why)
{
    const struct li_answer *a = &tt->a; int n = 0, lines = 0;
    if (why == TS_START) return ask(LI_LONG, 0);
    if (why != TS_ANSWER) return 1;
    if (!is_text()) return 0;
    for (int w = 0; n < a->got && lines < TT_KEEP - 40; n++) if (a->text[n] == '\n' || ++w == TT_COLS) { lines++; w = 0; }
    tt_text(TC_TEXT, a->text, n); tt_fresh();
    if (n < a->got || !a->end) { tt_say(TC_AMBER, "-- the first %d KB", n / 1024); if (a->size > 0) tt_say(TC_AMBER, " of %s", tt_kb((uint64_t)a->size / 1024)); tt_say(TC_AMBER, ". tail shows the end, grep finds a word --\n"); }
    return 0;
}
int go_head(int why)
{
    const struct li_answer *a = &tt->a; int n = 0;
    if (why == TS_START) return ask(LI_LONG, 0);
    if (why != TS_ANSWER) return 1;
    if (!is_text()) return 0;
    for (int l = 0; n < a->got && l < LINES; n++) l += a->text[n] == '\n';
    tt_text(TC_TEXT, a->text, n); tt_fresh();
    return 0;
}
int go_tail(int why)
{
    const struct li_answer *a = &tt->a; int n = a->got;
    if (tt->log) return go_log(why);
    if (why == TS_START) {
        if (tt_where(tt->arg[1], tt->path) && !strcmp(tt->path, XRR_LOG)) return go_log(why);      /* our own is followed */
        return ask(LI_LONG, LI_END);
    }
    if (why != TS_ANSWER) return 1;
    if (!is_text()) return 0;
    for (int l = a->got && a->text[a->got - 1] == '\n' ? -1 : 0; n > 0; n--) if (a->text[n - 1] == '\n' && ++l == LINES) break;
    tt_text(TC_TEXT, a->text + n, a->got - n); tt_fresh();
    return 0;
}

/* ---- grep ---- */
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int found(const char *t, const char *word)            /* where, -1 = not in it */
{
    for (int k = 0; t[k]; k++) { int i = 0; while (word[i] && low((unsigned char)t[k + i]) == low((unsigned char)word[i])) i++; if (!word[i]) return k; }
    return -1;
}
void tt_match(int col, const char *line, const char *word)   /* the line with the word in red. A long one: what is around the word */
{
    int at = found(line, word), n = (int)strlen(line), w = (int)strlen(word), from = at > 90 ? at - 60 : 0, to = n - from > 230 ? from + 230 : n;
    if (at < 0) at = to, w = 0;
    while (from && from < at && ((unsigned char)line[from] & 0xc0) == 0x80) from++;
    if (to < at + w) to = at + w;
    if (from) tt_say(TC_DIM, "...");
    tt_text(col, line + from, at - from); tt_text(TC_RED, line + at, w); tt_text(col, line + at + w, to - at - w);
    if (to < n) tt_say(TC_DIM, "...");
}
static void one_line(int whole)                  /* whole 0: a piece of a very long line, more of it comes. A line is shown once */
{
    int n = tt->carry, keep = (int)strlen(tt->arg[1]) - 1;
    tt->part[n] = 0;
    if (!tt->hit && tt->count < HITS && found(tt->part, tt->arg[1]) >= 0) {
        tt->hit = 1; tt->count++;
        tt_say(TC_GREEN, "%5ld ", tt->nr + 1); tt_match(TC_TEXT, tt->part, tt->arg[1]); tt_say(TC_TEXT, "\n");
    }
    if (whole) { tt->nr++; tt->carry = tt->hit = 0; return; }
    keep = keep < 0 ? 0 : keep > n / 2 ? n / 2 : keep;       /* the word may lie across two pieces */
    memmove(tt->part, tt->part + n - keep, (size_t)keep); tt->carry = keep;
}
int go_grep(int why)
{
    const struct li_answer *a = &tt->a;
    if (why == TS_START) {
        if (!tt_where(tt->arg[2], tt->path)) { tt_say(TC_RED, "grep: the name is too long\n"); return 0; }
        return !tt_ask(LI_LONG, tt->path, 0);
    }
    if (why != TS_ANSWER) return 1;
    if (tt_failed(tt->arg[2])) return 0;
    if (a->binary && !tt->bytes) { tt_say(TC_AMBER, "grep: not a text\n"); return 0; }
    for (int i = 0; i < a->got; i++) {
        if (a->text[i] == '\n') { one_line(1); continue; }
        if (tt->carry == (int)sizeof tt->part - 1) one_line(0);
        tt->part[tt->carry++] = a->text[i];
    }
    tt->bytes += a->got;
    if (!a->end && a->got && tt->count < HITS && tt->bytes < MOST) return !tt_ask(LI_LONG, tt->path, (uint32_t)tt->bytes);
    if (tt->carry) one_line(1);
    tt_say(TC_DIM, "%d line%s of %ld%s\n", tt->count, tt->count == 1 ? "" : "s", tt->nr, a->end ? "" : tt->count >= HITS ? ". Stopped after the first results" : ". Stopped: the file is very long");
    return 0;
}
