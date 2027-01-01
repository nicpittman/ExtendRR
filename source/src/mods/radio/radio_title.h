/* radio_title.h -- ExtendRR: one song under several names. Pure code, for radio_pick.c only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "03 - Song (Extended Mix).mp3", "Song [Original Mix]" and "Song feat. Somebody" are one song, in a version of it; so they
 * get the same number. "Song (Somebody Remix)" is another one: its number differs, its letters (pairs) are those of the song.
 * What stands in brackets counts only as a version if all of its words say so (WHICH): "(Part 2)" stays a part of the name.
 */
#ifndef XRR_RADIO_TITLE_H
#define XRR_RADIO_TITLE_H
#include <stdint.h>
#include <string.h>

#define T_MAX 200
enum { WHICH = 1,                                /* says which version it is */
    MADE = 2,                                    /* with somebody's name beside it: that one's remix */
    WITH = 4,                                    /* what follows it, at the front of brackets, is not the name of the song */
    LAST = 8,                                    /* a name without brackets ends with it: "Song Extended Mix" */
    FEAT = 16 };                                 /* what follows it is not the name, wherever it stands */
static const struct { char word[13]; uint8_t is; } WORD[] = {        /* in the order of the letters: they are looked up in halves */
    { "12", WHICH }, { "320", WHICH }, { "320kbps", WHICH }, { "7", WHICH }, { "a", WHICH }, { "acapella", WHICH }, { "acappella", WHICH }, { "album", WHICH },
    { "audio", WHICH }, { "bonus", WHICH }, { "bootleg", MADE }, { "clean", WHICH }, { "club", WHICH }, { "copy", WHICH }, { "cut", MADE }, { "dirty", WHICH },
    { "dj", WHICH }, { "dl", WHICH }, { "download", WHICH }, { "dub", WHICH | MADE }, { "edit", WHICH | MADE | LAST }, { "explicit", WHICH }, { "extended", WHICH },
    { "feat", WITH | FEAT }, { "featuring", WITH | FEAT }, { "final", WHICH }, { "flip", MADE }, { "free", WHICH }, { "ft", WITH | FEAT }, { "full", WHICH },
    { "hd", WHICH }, { "hq", WHICH }, { "inch", WHICH }, { "instrumental", WHICH }, { "intro", WHICH }, { "kbps", WHICH }, { "live", WHICH | WITH }, { "long", WHICH },
    { "lyric", WHICH }, { "lyrics", WHICH }, { "main", WHICH }, { "mashup", MADE }, { "master", WHICH }, { "mix", WHICH | MADE | LAST }, { "mono", WHICH },
    { "mp3", WHICH }, { "official", WHICH }, { "original", WHICH }, { "outro", WHICH }, { "premiere", WHICH }, { "preview", WHICH }, { "prod", WITH }, { "promo", WHICH },
    { "quality", WHICH }, { "radio", WHICH }, { "re", MADE }, { "reedit", MADE }, { "refix", MADE }, { "remake", MADE }, { "remaster", WHICH | LAST },
    { "remastered", WHICH | LAST }, { "remix", WHICH | MADE | LAST }, { "remixed", MADE }, { "rework", MADE }, { "rmx", WHICH | MADE | LAST }, { "short", WHICH },
    { "single", WHICH }, { "stereo", WHICH }, { "the", WHICH }, { "track", WHICH }, { "version", WHICH | MADE | LAST }, { "video", WHICH }, { "vip", WHICH | MADE },
    { "vocal", WHICH }, { "wav", WHICH }, { "with", WITH },
};
#define WORDS ((int)(sizeof WORD / sizeof *WORD))
static const char NO_NAME[] = "intro|outro|untitled|unknown|track|audiotrack|interlude|skit|id|idid|newtrack|recording|bonustrack|hiddentrack|test|loop|title|unknowntitle|notitle|audio|song";

static int in_words(const char *w, size_t n, const char *words)      /* words: divided by '|' */
{
    for (; *words; words += *words == '|') { size_t k = strcspn(words, "|"); if (k == n && !memcmp(w, words, n)) return 1; words += k; }
    return 0;
}
static int what_is(const char *w, size_t n)      /* its bits in WORD, 0 = just a word */
{
    if (n > 12) return 0;
    for (int lo = 0, hi = WORDS; lo < hi; ) {
        int m = (lo + hi) / 2, d = strncmp(w, WORD[m].word, n);
        if (!d) d = -(WORD[m].word[n] != 0);
        if (!d) return WORD[m].is;
        if (d < 0) hi = m; else lo = m + 1;
    }
    return 0;
}
/* small letters without accents, words divided by one space; '(' ')' brackets, '|' a dash between spaces, and with `list` what divides artists */
static void plain(char o[T_MAX], const char *s, size_t len, int list)
{
    static const char FOLD[] = "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy";       /* U+00C0 .. U+00FF */
    size_t n = 1; o[0] = ' ';
    for (size_t i = 0; i < len && s[i] && n < T_MAX - 3; i++) {
        unsigned char c = (unsigned char)s[i], next = i + 1 < len ? (unsigned char)s[i + 1] : 0; char mark = 0;
        if (c == 0xc3 && next >= 0x80 && next < 0xc0) { c = (unsigned char)FOLD[next - 0x80]; i++; }
        else if (c == 0xe2 && next == 0x80 && i + 2 < len) {         /* dashes and quotation marks */
            c = (unsigned char)s[i + 2]; i += 2;
            if (c == 0x98 || c == 0x99) continue;
            c = c == 0x93 || c == 0x94 ? '-' : ' '; next = i + 1 < len ? (unsigned char)s[i + 1] : 0;
        } else if (c >= 'A' && c <= 'Z') c += 32;
        if (c == '\'' || c == '`') continue;
        if (c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { o[n++] = (char)c; continue; }
        if (c == '(' || c == '[' || c == '{') mark = '('; else if (c == ')' || c == ']' || c == '}') mark = ')';
        else if ((c == '-' && o[n - 1] == ' ' && (next == ' ' || !next)) || (list && (c == ',' || c == ';' || c == '/'))) mark = '|';
        else if (c == '.' && o[n - 1] != ' ' && ((next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z'))) { o[n++] = '.'; continue; }      /* a web address */
        if (o[n - 1] != ' ') o[n++] = ' ';
        if (mark) { o[n++] = mark; o[n++] = ' '; }
    }
    if (o[n - 1] != ' ') o[n++] = ' ';
    o[n] = 0;
}
static int a_site(const char *w, size_t n)       /* www.songs.com, songs.net */
{
    const char *dot = NULL;
    for (size_t i = 0; i < n; i++) if (w[i] == '.') dot = w + i;
    return dot && (!strncmp(w, "www.", 4) || in_words(dot + 1, n - (size_t)(dot + 1 - w), "com|net|org|ru|io|co|info|biz|me|fm|to|cc|eu|uk|de|xyz"));
}
static uint32_t t_hash(uint32_t h, const char *w, size_t n) { for (size_t i = 0; i < n; i++) if (w[i] != ' ' && w[i] != '.') h = (h ^ (unsigned char)w[i]) * 16777619u; return h; }
#define T_H0 2166136261u
static uint32_t first_artist(const char *artist, uint32_t *bare)     /* "A feat. B", "A, B" are A; bare: without DJ, The. 0 = none */
{
    char t[T_MAX]; const char *w = t + 1; uint32_t h = T_H0; *bare = T_H0;
    plain(t, artist, strlen(artist), 1);
    for (size_t n; (n = strcspn(w, " ")); w += n + 1) {
        const int is = what_is(w, n);
        if (*w == '|' || *w == '(' || (h != T_H0 && is & FEAT)) break;
        h = t_hash(h, w, n);
        if (!(is & WHICH)) *bare = t_hash(*bare, w, n);
    }
    return h == T_H0 ? 0 : h;
}
static size_t without_number(const char *s)      /* "03 - ", "3. ", "03 " at the front: how many letters of it are no name */
{
    size_t i = strspn(s, " "), d = strspn(s + i, "0123456789"), at = i + d, to;
    if (!d || d > 3) return 0;
    to = at + strspn(s + at, " ");
    if ((s[at] == '.' || s[at] == ')' || s[at] == '_') && !(s[at + 1] >= '0' && s[at + 1] <= '9')) to = at + 1;
    else if (s[to] == '-' && s[to + 1] == ' ') to++;
    else if (!(d == 2 && s[i] == '0' && s[at] == ' ')) return 0;
    to += strspn(s + to, " ");
    return s[to] ? to : 0;
}
static size_t last_word(const char *t, size_t n) { size_t k = n ? n - 1 : 0; while (k && t[k - 1] != ' ') k--; return k; }      /* where it begins; a space ends it */
/* *tune: the song's number, in whatever version, 0 = its name says nothing. *pairs: which pairs of letters its name has, by
 * 32 bits; those of a remix are the song's */
static void read_title(const char *title, const char *artist, uint32_t *tune, uint32_t *pairs)
{
    char t[T_MAX], name[T_MAX]; size_t len, n = 0, whole = 0; uint32_t by = 0, own, who = first_artist(artist, &own), h; const char *end;
    *tune = *pairs = 0;
    title += without_number(title); len = strlen(title);
    if ((end = strrchr(title, '.')) && end > title && strlen(end) < 6) { char e[8]; size_t k = 0; for (const char *p = end + 1; *p && k < 7; p++) e[k++] = *p >= 'A' && *p <= 'Z' ? *p + 32 : *p; if (in_words(e, k, "mp3|wav|flac|aif|aiff|m4a|aac|ogg|mp4|alac")) len = (size_t)(end - title); }
    plain(t, title, len, 0);
    if (strchr(t, '|')) {                        /* "Artist - Song": a file that nobody gave a name to */
        const char *bar = strchr(t, '|'); char front[T_MAX]; size_t k = (size_t)(bar - t); uint32_t its;
        memcpy(front, t, k); front[k] = 0;
        h = first_artist(front, &its);
        if (h && (!who || h == who) && bar[1] && bar[2]) { size_t rest = strlen(bar + 1) + 1; who = h; own = its; memmove(t, bar + 1, rest); }
    }
    /* group by group: the name itself, what is in brackets, what follows a dash */
    for (const char *p = t + 1, *q; *p; p = *q ? q + 2 : q) {
        size_t which = 0, others = 0, made = 0; const size_t at = n; int first = 1, off = 0; uint32_t them = T_H0;
        for (q = p; *q && !strchr("()|", *q); q += strcspn(q, " ") + 1) {
            const size_t k = strcspn(q, " "); const int is = what_is(q, k);
            if (whole ? first && is & WITH : !first && is & FEAT) off = 1;
            first = 0;
            if (off || a_site(q, k)) continue;
            if (is & WHICH) which++; else if (strspn(q, "0123456789") < k) others++, them = t_hash(them, q, k);
            made += (is & MADE) != 0;
            if (n + k + 1 < T_MAX) { memcpy(name + n, q, k); n += k; name[n++] = ' '; }
        }
        if (!whole) {                            /* the name: "Song Extended Mix" is "Song" */
            size_t k = last_word(name, n);
            if (others && k && what_is(name + k, n - 1 - k) & LAST) for (n = k; (k = last_word(name, n)) && what_is(name + k, n - 1 - k) & WHICH; ) n = k;
            whole = n;
        } else if (off || (which && !others)) n = at;        /* a version */
        else if (made) { n = at; if (them != own) by = them; }          /* somebody's remix; the artist's own is a version */
    }
    if (n && name[n - 1] == ' ') n--;
    h = t_hash(T_H0, name, n);
    for (size_t i = 0, last = 0; i < n; i++) if (name[i] != ' ' && name[i] != '.') { if (last) *pairs |= 1u << ((((uint32_t)last * 31u + (unsigned char)name[i]) * 2654435761u) >> 27); last = (unsigned char)name[i]; }
    while (n && ((name[n - 1] >= '0' && name[n - 1] <= '9') || name[n - 1] == ' ')) n--;       /* "Track 01", "Untitled 3", "17" */
    char bare[T_MAX]; size_t k = 0; for (size_t i = 0; i < n; i++) if (name[i] != ' ') bare[k++] = name[i];
    if (in_words(bare, k, NO_NAME) || (!k && !who) || h == T_H0) return;
    *tune = (((h * 31u ^ by) * 31u) ^ who) | 1u;
}
#endif
