/* find.c -- ExtendRR: the search of the song list, letters in and songs out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The first search on a stick writes the texts of all songs down once more, only in capitals, digits and single spaces, as
 * somebody would type them with a knob (letters.c brw_find_letter): about 100 bytes a song. Every letter then is one pass over that text.
 * No file is read. The copy goes when the stick is read again, and some time after the search was left (brw_find_drop).
 */
#include <stdlib.h>
#include <string.h>
#include "find.h"

#define FIELD '\n'                               /* before each text of a song; a 0 after its last one */
enum { F_TITLE, F_ARTIST, F_ALBUM, F_LABEL, F_COMMENT, F_FILE };
static struct { const struct lib *l; unsigned gen, nr; uint32_t n; char *t; size_t used, cap; uint32_t *at; uint8_t *score; } X;      /* l or nr: whose songs */
static uint32_t g_ti[FIND_KEEP];

char brw_find_char(int sym) { return (char)(sym < 0 || sym >= FIND_SYMS ? 0 : sym < 26 ? 'A' + sym : sym < 36 ? '0' + sym - 26 : ' '); }
static int sym_of(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= '0' && c <= '9' ? c - '0' + 26 : 36; }

void brw_find_drop(void) { free(X.t); free(X.at); free(X.score); memset(&X, 0, sizeof X); }

/* one text, as it is typed; returns how long it is */
static size_t typed(char *o, const char *u8, size_t cap)
{
    char a[LETTERS_ROOM(256)]; size_t n = strlen(u8), k = 0;
    n = brw_font_text(a, sizeof a, u8, n > 256 ? 256 : n);
    for (size_t i = 0; i < n && k + 1 < cap; i++) {
        int c = brw_find_letter((unsigned char)a[i]);
        if (c && (c != ' ' || (k && o[k - 1] != ' '))) o[k++] = (char)c;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
    return k;
}
/* the songs of l, or with l NULL those of in */
static int build(const struct lib *l, const struct brw_in *in, uint32_t n, unsigned nr, unsigned gen)
{
    static const struct trk NONE;                /* its stick is out, or has it no more: it stays, without a text */
    if (X.l == l && X.nr == nr && X.n == n && X.gen == gen && X.t) return 0;
    brw_find_drop();
    X.at = malloc(((size_t)n + 1) * sizeof *X.at); X.score = malloc((size_t)n + 1);
    if (!X.at || !X.score) { brw_find_drop(); return -1; }
    const int all_of = l != NULL;
    for (uint32_t i = 0; i < n; i++) {
        if (!all_of) l = brw_lib_of(in[i].kind);
        const int ti = all_of ? (int)i : l ? brw_lib_find(l, in[i].id) : -1;
        const struct trk *t = ti < 0 ? &NONE : &l->t[ti];
        char b[6][LETTERS_ROOM(256) + 1]; size_t len[6], all = 1;
        const char *pool = ti < 0 ? "" : l->pool, *file = strrchr(pool + t->path, '/'); char name[260];
        snprintf(name, sizeof name, "%s", file ? file + 1 : "");
        { char *dot = strrchr(name, '.'); if (dot) *dot = 0; }
        const char *u[6] = { pool + t->title, pool + t->artist, pool + t->album, pool + t->label, ti < 0 ? "" : brw_comment(l, t), name };
        for (int k = 0; k < 6; k++) len[k] = typed(b[k], u[k], sizeof b[k]);
        if (len[F_TITLE] && len[F_FILE] && strstr(b[F_FILE], b[F_TITLE])) len[F_FILE] = 0;               /* it says nothing new */
        for (int k = 0; k < 6; k++) all += len[k] + 1;
        if (X.used + all > X.cap) {
            size_t c = X.cap ? X.cap * 2 : (size_t)n * 100 + 4096;
            while (c < X.used + all) c *= 2;
            char *p = realloc(X.t, c);
            if (!p) { brw_find_drop(); return -1; }
            X.t = p; X.cap = c;
        }
        X.at[i] = (uint32_t)X.used;
        for (int k = 0; k < 6; k++) { X.t[X.used++] = FIELD; memcpy(X.t + X.used, b[k], len[k]); X.used += len[k]; }
        X.t[X.used++] = 0;
    }
    X.l = all_of ? l : NULL; X.gen = gen; X.nr = nr; X.n = n;
    return 0;
}

#define NOWHERE 99
/* how well a word at p fits: field = the text it is in, first = it begins that text */
static int worth(int field, int first, int start)
{
    if (first && field <= F_ARTIST) return field;
    if (start) return field == F_TITLE ? 2 : field == F_ARTIST ? 3 : 4;
    return field <= F_ARTIST ? 6 : 8;
}
/* the best place of the word w[0..n) in the song's text t; with next: marks what stands behind it, everywhere (next), and where a
 * word begins with it (good) */
static int look(const char *t, const char *w, size_t n, uint64_t *next, uint64_t *good)
{
    int best = NOWHERE, field = -1;
    for (const char *p = t; *p; p++) {
        if (*p == FIELD) { field++; continue; }
        const int first = p[-1] == FIELD, start = first || p[-1] == ' ';
        if (n ? *p != *w || strncmp(p, w, n) : !start) continue;
        const int k = worth(field, first, start);
        if (k < best) best = k;
        if (!next) { if (best < 2) break; continue; }
        const char c = p[n];
        if (c && c != FIELD && !(c == ' ' && !n)) { const uint64_t bit = 1ull << sym_of(c); *next |= bit; if (start) *good |= bit; }
    }
    return best;
}

static int answer(const char *q, const uint32_t *order, struct brw_find *o)      /* from X. order: how equal ones stand, NULL = as they are */
{
    const char *w[FIND_MOST]; size_t len[FIND_MOST]; int nw = 0;
    uint32_t most[FIND_SYMS] = { 0 }, bucket[17] = { 0 };
    for (const char *p = q; ; ) {                /* its words; the last one may still be empty */
        const char *e = strchr(p, ' ');
        w[nw] = p; len[nw] = e ? (size_t)(e - p) : strlen(p);
        if (!e || nw == FIND_MOST - 1) { nw++; break; }
        if (len[nw]) nw++;
        p = e + 1;
    }
    for (uint32_t i = 0; i < X.n; i++) {
        const char *t = X.t + X.at[i]; int sum = 0; uint64_t next = 0, good = 0;
        for (int k = 0; k < nw - 1 && sum < NOWHERE; k++) sum += look(t, w[k], len[k], NULL, NULL);
        if (sum < NOWHERE) sum += look(t, w[nw - 1], len[nw - 1], &next, &good);
        X.score[i] = (uint8_t)(sum >= NOWHERE ? 255 : sum > 15 ? 15 : sum);
        if (sum >= NOWHERE) continue;
        bucket[X.score[i] + 1]++; o->found++; o->can |= next;
        for (int s = 0; good >> s; s++) most[s] += (uint32_t)(good >> s & 1);
    }
    if (*q && len[nw - 1] && o->found) o->can |= 1ull << 36;                     /* one more word */
    else o->can &= ~(1ull << 36);
    if (strlen(q) >= FIND_MOST) o->can = 0;
    for (int s = 0; s < 36; s++) if (o->can >> s & 1 && (o->likely < 0 || most[s] > most[o->likely])) o->likely = s;
    if (!*q) { o->found = 0; return 0; }
    for (int b = 0; b < 16; b++) bucket[b + 1] += bucket[b];                     /* where the songs with this score begin */
    for (uint32_t i = 0; i < X.n; i++) {
        const uint32_t ti = order ? order[i] : i;
        if (X.score[ti] == 255) continue;
        const uint32_t at = bucket[X.score[ti]]++;
        if (at < FIND_KEEP) g_ti[at] = ti;
    }
    o->n = o->found < FIND_KEEP ? o->found : FIND_KEEP;
    return 0;
}
int brw_find(const struct lib *l, unsigned gen, const char *q, struct brw_find *o)
{
    *o = (struct brw_find){ .ti = g_ti, .likely = -1 };
    return build(l, NULL, l->n, 0, gen) ? -1 : answer(q, l->by_title, o);
}
int brw_find_in(const struct brw_in *in, uint32_t n, unsigned nr, unsigned gen, const char *q, struct brw_find *o)
{
    *o = (struct brw_find){ .ti = g_ti, .likely = -1 };
    return build(NULL, in, n, nr, gen) ? -1 : answer(q, NULL, o);
}
