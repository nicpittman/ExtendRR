/* term_text.c -- ExtendRR: the terminal's text: lines of cells, a letter and its colour in each (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "term.h"

static tt_cell *line_at(long nr) { return tt->line[nr % TT_KEEP]; }
static uint8_t *len_at(long nr) { return &tt->len[nr % TT_KEEP]; }

/* The next letter of a text as one of ours. 0 = nothing to see (the accent of a decomposed name, as Macs write them) */
static int next_letter(const unsigned char **t, const unsigned char *end)
{
    static const char FOLD[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";      /* 0xC0 .. 0xFF, as in ui.c */
    const unsigned char *p = *t; unsigned c = *p, more = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : 9, k = 1;
    *t = p + 1;
    if (more == 9) return '?';
    if (!more) return c < 32 || c == 127 ? '?' : (int)c;
    for (c &= 0x3fu >> more; k <= more && p + k < end && (p[k] & 0xc0) == 0x80; k++) c = c << 6 | (p[k] & 0x3f);
    if (k <= more) return '?';
    *t = p + k;
    if (c >= 0x300 && c < 0x370) return 0;
    if (c >= 0xc0 && c <= 0xff) return FOLD[c - 0xc0];
    return c == 0xa0 ? ' ' : c == 0x2010 || c == 0x2013 || c == 0x2014 ? '-' : c == 0x2018 || c == 0x2019 ? '\'' : c == 0x201c || c == 0x201d ? '"' : '?';
}
static void new_line(void)
{
    *len_at(tt->last) = (uint8_t)tt->at;
    tt->at = 0; tt->last++;
    if (tt->last - tt->first >= TT_KEEP) tt->first++;
    *len_at(tt->last) = 0;
    if (tt->up && tt->up < tt->last - tt->first) tt->up++;      /* who looks back stays where they are */
}
static void letter(int col, int ch)
{
    if (tt->at >= TT_COLS) new_line();
    line_at(tt->last)[tt->at++] = (tt_cell){ (uint8_t)ch, (uint8_t)col };
    *len_at(tt->last) = (uint8_t)tt->at;
}
void tt_say(int col, const char *fmt, ...)
{
    char b[1400]; va_list ap; int c;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    for (const unsigned char *p = (const unsigned char *)b, *e = p + strlen(b); p < e;)
        if (*p == '\n') { new_line(); p++; } else if ((c = next_letter(&p, e))) letter(col, c);
}
void tt_prose(int col, const char *fmt, ...)
{
    char b[1400]; va_list ap; char *p = b;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    while (*p) {
        size_t n = strcspn(p, " \n"); char end = p[n];
        p[n] = 0;
        if (tt->at && tt->at + (int)n > TT_COLS) new_line();
        tt_say(col, "%s", p);
        if (end == '\n') new_line(); else if (end && tt->at < TT_COLS) letter(col, ' ');
        if (!end) break;
        p += n + 1;
    }
}
void tt_name(int col, const char *name)
{
    int c;
    for (const unsigned char *p = (const unsigned char *)name, *e = p + strlen(name); p < e;) if ((c = next_letter(&p, e))) letter(col, c);
}
void tt_text(int col, const char *t, int n)
{
    int c;
    for (const unsigned char *p = (const unsigned char *)t, *e = p + n; p < e;) {
        if (*p == '\n') { new_line(); p++; }
        else if (*p == '\r') p++;
        else if (*p == '\t') { do letter(col, ' '); while (tt->at % 8 && tt->at < TT_COLS); p++; }
        else if ((c = next_letter(&p, e))) letter(col, c);
    }
}
int tt_line(const char *t, int n, int wide, tt_cell *out, int col)
{
    const unsigned char *p = (const unsigned char *)t, *e = p + n, *was; int at = 0, c;
    while (p < e) {
        was = p;
        if (*p == '\n') { p++; break; }
        if (*p == '\r') { p++; continue; }
        if (*p == '\t') { if (at >= wide) break; do { if (out) out[at] = (tt_cell){ ' ', (uint8_t)col }; } while (++at % 8 && at < wide); p++; continue; }
        if (!(c = next_letter(&p, e))) continue;
        if (at >= wide) { p = was; break; }
        if (out) out[at] = (tt_cell){ (uint8_t)c, (uint8_t)col };
        at++;
    }
    return (int)(p - (const unsigned char *)t);
}
int tt_plain(const char *t, char *out, size_t n)
{
    size_t k = 0; int c;
    for (const unsigned char *p = (const unsigned char *)t, *e = p + strlen(t); p < e && k + 1 < n;) if ((c = next_letter(&p, e))) out[k++] = (char)c;
    if (n) out[k] = 0;
    return (int)k;
}
void tt_pad(int to) { do letter(TC_TEXT, ' '); while (tt->at < to && tt->at < TT_COLS); }
void tt_fresh(void) { if (tt->at) new_line(); }
long tt_mark(void) { return tt->last; }
void tt_cut(long mark) { if (mark >= tt->first && mark <= tt->last) { tt->last = mark; tt->at = 0; *len_at(mark) = 0; } }
void tt_clear(void) { tt->first = ++tt->last; tt->at = tt->up = 0; *len_at(tt->last) = 0; }
long tt_end(void) { return tt->at ? tt->last : tt->last - 1; }
void tt_row(long nr, tt_cell out[TT_COLS])
{
    int n = nr < tt->first || nr > tt->last ? 0 : *len_at(nr);
    if (n) memcpy(out, line_at(nr), (size_t)n * sizeof *out);
    for (; n < TT_COLS; n++) out[n] = (tt_cell){ ' ', TC_TEXT };
}
size_t tt_all(char *out, size_t n)
{
    size_t k = 0;
    for (long nr = tt->first; nr <= tt_end(); nr++) {
        int len = *len_at(nr);
        while (len && line_at(nr)[len - 1].ch == ' ') len--;
        for (int i = 0; i <= len; i++, k++) if (out && k + 1 < n) out[k] = i < len ? (char)line_at(nr)[i].ch : '\n';
    }
    if (out && n) out[k < n ? k : n - 1] = 0;
    return k;
}

/* ---- numbers in words ---- */
const char *tt_kb(uint64_t kb)
{
    static char b[4][16]; static int k;
    char *o = b[k = (k + 1) % 4];
    if (kb < 1000) snprintf(o, 16, "%u KB", (unsigned)kb);
    else if (kb < 1000 * 1024) snprintf(o, 16, "%u.%u MB", (unsigned)(kb / 1024), (unsigned)(kb % 1024 * 10 / 1024));
    else snprintf(o, 16, "%u.%u GB", (unsigned)(kb / 1048576 % 1000000), (unsigned)(kb % 1048576 * 10 / 1048576));
    return o;
}
void tt_bar(int pc, int wide)
{
    char t[12]; int n = snprintf(t, sizeof t, "%d %%", pc), in = wide - 2, full = (pc > 100 ? 100 : pc < 0 ? 0 : pc) * in / 100;
    tt_say(TC_WHITE, "[");
    for (int i = 0; i < in; i++) { int w = i - (in - n); tt_say(w >= 0 ? TC_WHITE : pc >= 90 ? TC_RED : pc >= 70 ? TC_AMBER : TC_GREEN, "%c", w >= 0 ? t[w] : i < full ? '|' : ' '); }
    tt_say(TC_WHITE, "]");
}
