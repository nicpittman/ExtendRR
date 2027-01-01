/* taglist_text.c -- ExtendRR: TAG LIST (taglist.h) as text and back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   ExtendRR TAG LIST 1 5f3a9c01 12         which kind of file, its version, which list, how often it was changed
 *   # ...                                 for people
 *   <sum> TAB USB1 TAB number TAB file TAB seconds TAB bpm x 10 TAB key TAB title TAB artist
 *   END 3 <sum>                           how many songs; the sum of all the text above
 *
 * Every line has a sum of its own, so one that is damaged costs one song and not the list. Without the last line, or when its sum is
 * another one, the file is not whole. A later version may change all but the first words and that last line. The numbers are read by hand: any bytes at all may come, and nothing reads past the end.
 */
#include "taglist.h"

#define FIRST TAG_FIRST
#define VERSION 1

static uint32_t sum(const char *p, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ (uint8_t)*p++) * 16777619u; return h; }
static int plain(int c) { return (unsigned char)c < 0x20 || c == 0x7f ? ' ' : c; }     /* a tab or a line's end in a title would be one of ours */

int brw_tag_alike(const struct xrr_played *a, const struct xrr_played *b)
{
    if (a->file != b->file) return 0;
#ifdef TAG_OTHER                                 /* mine_as_tags.h */
    if (TAG_OTHER(a, b)) return 0;
#endif
    if (a->id == b->id) return 1;
    if (a->at != b->at) return 0;
    for (size_t i = 0; i < sizeof a->title - 1; i++) {
        const char x = a->title[i], y = b->title[i];
        if (!x || !y) return x == y;
        if (plain(x) != plain(y)) return 0;
    }
    return 1;
}

static size_t text(char *to, const char *t, size_t cap)          /* cap: of the array it is in */
{
    size_t n = 0;
    for (; n < cap - 1 && t[n]; n++) to[n] = (char)plain(t[n]);
    return n;
}
size_t brw_tag_write(char *to, size_t cap, const tag_set *f)
{
    size_t at = (size_t)snprintf(to, cap, FIRST "%d %08x %u\n" TAG_ABOUT " The player writes it. Do not change it by hand: a line that was changed is left out.\n", VERSION, (unsigned)f->id, f->rev);
    for (int i = 0; i < f->n; i++) {
        const struct xrr_played *s = &f->song[i]; const size_t line = at;
        if (at + 480 > cap) return 0;            /* a line has at most 9 + 5 + 11 + 9 + 11 + 11 + 8 + 120 + 120 */
        at += 9 + (size_t)snprintf(to + at + 9, 80, "USB%d\t%u\t%08x\t%u\t%u\t", s->kind == 3 ? 2 : 1, (unsigned)s->id, (unsigned)s->file, (unsigned)s->at, s->bpm_x10);
        at += text(to + at, s->key, sizeof s->key); to[at++] = '\t';
        at += text(to + at, s->title, sizeof s->title); to[at++] = '\t';
        at += text(to + at, s->artist, sizeof s->artist);
        char h[12]; snprintf(h, sizeof h, "%08x\t", (unsigned)sum(to + line + 9, at - line - 9));
        memcpy(to + line, h, 9); to[at++] = '\n';
    }
    if (at + 40 > cap) return 0;
    return at + (size_t)snprintf(to + at, 40, "END %d %08x\n", f->n, (unsigned)sum(to, at));
}

/* a number up to the end of the line or a character that is none of it; 0 = there is none, or it is too large */
static int number(const char **p, const char *e, unsigned base, uint32_t *v)
{
    const char *q = *p; uint64_t n = 0;
    for (; q < e; q++) {
        const unsigned d = *q >= '0' && *q <= '9' ? (unsigned)(*q - '0') : *q >= 'a' && *q <= 'f' ? (unsigned)(*q - 'a' + 10) : 99;
        if (d >= base) break;
        if ((n = n * base + d) > 0xffffffffu) return 0;
    }
    if (q == *p) return 0;
    *p = q; *v = (uint32_t)n;
    return 1;
}
static int past(const char **p, const char *e, const char *what)
{
    const size_t n = strlen(what);
    if ((size_t)(e - *p) < n || memcmp(*p, what, n)) return 0;
    *p += n;
    return 1;
}
static int field(const char **p, const char *e, char *to, size_t cap)
{
    const char *q = *p; size_t n = 0;
    for (; q < e && *q != '\t'; q++) if (n < cap - 1) to[n++] = (char)plain(*q);
    to[n] = 0;
    *p = q < e ? q + 1 : q;
    return q < e;
}
static int song(const char *p, const char *e, struct xrr_played *s)
{
    uint32_t h, slot, bpm;
    memset(s, 0, sizeof *s);
    if (e - p < 10 || p[8] != '\t' || !number(&p, p + 8, 16, &h) || *p++ != '\t' || h != sum(p, (size_t)(e - p))) return 0;
    if (!past(&p, e, "USB") || !number(&p, e, 10, &slot) || slot < 1 || slot > 2 || !past(&p, e, "\t") || !number(&p, e, 10, &s->id) || !past(&p, e, "\t") || !number(&p, e, 16, &s->file) ||
        !past(&p, e, "\t") || !number(&p, e, 10, &s->at) || !past(&p, e, "\t") || !number(&p, e, 10, &bpm) || !past(&p, e, "\t")) return 0;
    s->kind = (uint8_t)(slot + 1); s->bpm_x10 = bpm;
    if (!field(&p, e, s->key, sizeof s->key) || !field(&p, e, s->title, sizeof s->title)) return 0;
    field(&p, e, s->artist, sizeof s->artist);
    return 1;
}
/* the first line; a file from before the name ExtendRR begins with the one it had then (OLD_NAME) */
static int first(const char **p, const char *e) { return past(p, e, FIRST) || (past(p, e, "RRMODX") && past(p, e, &FIRST[sizeof "ExtendRR" - 1])); }      /* OLD_NAME */
int brw_tag_read(const char *t, size_t n, tag_set *f)
{
    const char *p = t, *const end = t + n; uint32_t v = 0, id = 0, rev = 0, k, h = 0; int bad = 0, over = 0, later = 0;
    f->id = 0; f->rev = 0; f->sum = 0; f->n = f->whole = f->newer = f->known = 0;
    if (first(&p, end) && number(&p, end, 10, &v) && v > VERSION) later = 1;
    if (v == VERSION && past(&p, end, " ") && number(&p, end, 16, &id) && past(&p, end, " ") && number(&p, end, 10, &rev) && p < end && *p == '\n') { f->id = id; f->rev = rev; }
    else bad = 1;                                /* its songs may still be there */
    for (const char *line = t, *e; line < end; line = e + 1) {
        if (!(e = memchr(line, '\n', (size_t)(end - line)))) break;                /* half a line is none */
        p = line;
        if (over) { bad = 1; break; }            /* text behind the end */
        if (past(&p, e, "END ")) { over = number(&p, e, 10, &k) && past(&p, e, " ") && number(&p, e, 16, &h) && p == e && (later || k == (uint32_t)f->n) && h == sum(t, (size_t)(line - t)); if (!over) bad = 1; continue; }
        if (*line == '#' || line == t) continue;
        if (f->n >= TAG_MAX || !song(line, e, &f->song[f->n])) { bad = 1; continue; }
        f->n++;
    }
    if (later && over) { f->newer = 1; return f->n = 0; }        /* not: a damaged number */
    f->whole = over && !bad && id != 0;
    if (f->whole) f->sum = h;
    return f->n;
}
