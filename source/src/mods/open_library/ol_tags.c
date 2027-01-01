/* ol_tags.c -- ExtendRR, Open Library: title and artist out of a song's own file. See ol_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ID3v2.2, 2.3, 2.4 and ID3v1 (MP3; also in a chunk of WAV and AIFF), the names in a WAV's LIST and an AIFF's own, the comments of FLAC, the list
 * of an .m4a. Written from the formats' public descriptions. The file is somebody else's data: every length is checked, every walk has an end, and
 * what does not fit is passed over. A cover is not read, only jumped.
 */
#include <string.h>
#include "ol_int.h"

#define be32(p) ls_be(p, 4)
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static uint32_t seven(const uint8_t *p) { return (uint32_t)(p[0] & 127) << 21 | (uint32_t)(p[1] & 127) << 14 | (uint32_t)(p[2] & 127) << 7 | (p[3] & 127); }
#define TAKE 512u                                /* so much of a text is looked at */

/* ---- text ---- */
static size_t put(char *o, size_t n, uint32_t c) /* one letter more, if there is room for all of it */
{
    static const uint8_t FIRST[] = { 0, 0, 0xc0, 0xe0, 0xf0 };
    char b[4]; size_t k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if (n + k >= OL_TEXT || c > 0x10ffff || (c >= 0xd800 && c < 0xe000)) return n;
    if (k == 1) b[0] = c < 32 || c == 127 ? ' ' : (char)c;
    else { for (size_t i = k - 1; i; i--, c >>= 6) b[i] = (char)(0x80 | (c & 63)); b[0] = (char)(FIRST[k] | c); }
    memcpy(o + n, b, k);
    return n + k;
}
static uint32_t utf8(const uint8_t *p, uint32_t n, uint32_t *used)       /* one letter; what is not UTF-8 counts as Latin-1 */
{
    const uint8_t c = p[0]; const uint32_t k = c < 0xc2 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : c < 0xf5 ? 4 : 1; uint32_t v = k == 1 ? c : c & (0x7fu >> k);
    *used = 1;
    if (k > n) return c;
    for (uint32_t i = 1; i < k; i++) { if ((p[i] & 0xc0) != 0x80) return c; v = v << 6 | (p[i] & 63); }
    *used = k;
    return v;
}
enum { LATIN, UTF16, UTF16BE, UTF8 };            /* ID3's own numbers */
static void text(char *o, const uint8_t *p, uint32_t n, int as)          /* only if there is none yet */
{
    size_t k = 0; int big = as == UTF16BE; uint32_t used;
    if (o[0]) return;
    if (as == UTF16 || as == UTF16BE) {
        if (n >= 2 && ((p[0] == 0xff && p[1] == 0xfe) || (p[0] == 0xfe && p[1] == 0xff))) { big = p[0] == 0xfe; p += 2; n -= 2; }
        for (; n >= 2; p += 2, n -= 2) {
            uint32_t c = big ? (uint32_t)p[0] << 8 | p[1] : (uint32_t)p[1] << 8 | p[0];
            if (!c) break;
            if (c >= 0xd800 && c < 0xdc00 && n >= 4) { const uint32_t d = big ? (uint32_t)p[2] << 8 | p[3] : (uint32_t)p[3] << 8 | p[2];
                if (d >= 0xdc00 && d < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (d - 0xdc00); p += 2; n -= 2; } }
            k = put(o, k, c);
        }
    } else for (; n && *p; p += used, n -= used) { uint32_t c = *p; used = 1; if (as == UTF8) c = utf8(p, n, &used); k = put(o, k, c); }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
    for (k = 0; o[k] == ' '; k++) ;
    if (k) memmove(o, o + k, strlen(o + k) + 1);
}

/* ---- where the bytes come from: the file, or a piece of it that was put right first ---- */
struct from { struct ls_file *f; const uint8_t *b; uint32_t at, n; };    /* n bytes, from `at` in the file or from b */
static const uint8_t *get(const struct from *s, uint32_t at, uint32_t want)
{
    uint32_t have; const uint8_t *p;
    if (at > s->n || want > s->n - at) return NULL;
    if (s->b) return s->b + at;
    p = ls_file_get(s->f, s->at + at, want, &have);
    return p && have >= want ? p : NULL;
}

/* ---- ID3 ---- */
static uint32_t plain(uint8_t *o, const uint8_t *p, uint32_t n)          /* without the zeros that were put in after each 0xff */
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { o[k++] = p[i]; if (p[i] == 0xff && i + 1 < n && !p[i + 1]) i++; }
    return k;
}
static void id3_frames(const struct from *s, uint32_t at, int ver, struct ol_tags *o)
{
    const uint32_t head = ver == 2 ? 6 : 10;
    for (int i = 0; i < 400 && (!o->title[0] || !o->artist[0]); i++) {
        const uint8_t *p = get(s, at, head); uint8_t b[TAKE], c[TAKE];
        if (!p || !p[0]) return;
        const uint32_t len = ver == 2 ? ls_be(p + 3, 3) : ver == 4 ? seven(p + 4) : be32(p + 4);
        const int title = !memcmp(p, ver == 2 ? "TT2" : "TIT2", ver == 2 ? 3 : 4), artist = !memcmp(p, ver == 2 ? "TP1" : "TPE1", ver == 2 ? 3 : 4), how = ver == 2 ? 0 : p[9];
        at += head;
        if (len > s->n - at) return;
        const int closed = ver == 3 ? how & 0xc0 : ver == 4 ? how & 0x0c : 0;                /* packed or locked */
        uint32_t skip = ver == 3 ? (how & 0x20 ? 1 : 0) : ver == 4 ? (how & 0x40 ? 1u : 0u) + (how & 1 ? 4u : 0u) : 0;
        if ((title || artist) && !closed && len > skip + 1) {
            uint32_t n = len - skip < TAKE ? len - skip : TAKE;
            if (!(p = get(s, at + skip, n))) return;
            memcpy(b, p, n); p = b;
            if (ver == 4 && how & 2) { n = plain(c, b, n); p = c; }
            if (n > 1) text(title ? o->title : o->artist, p + 1, n - 1, p[0] > 3 ? LATIN : p[0]);
        }
        at += len;
    }
}
static uint32_t id3v2(struct ls_file *f, uint32_t at, struct ol_tags *o)         /* how long it is, 0 = there is none */
{
    uint8_t raw[8192], b[8192]; uint32_t have, from = 0; const uint8_t *p = ls_file_get(f, at, 20, &have);
    if (!p || have < 20 || memcmp(p, "ID3", 3) || p[3] < 2 || p[3] > 4) return 0;
    const int ver = p[3], how = p[5]; const uint32_t n = seven(p + 6), all = 10 + n + (how & 16 ? 10 : 0);
    if (n > f->size - at - 10) return 0;
    struct from s = { f, NULL, at + 10, n };
    if (how & 128 && ver < 4) {                  /* the lengths in it are those of before: put right in one go, as far as it fits */
        uint32_t k = n < sizeof raw ? n : sizeof raw;
        if (!(p = ls_file_get(f, at + 10, k, &have)) || have < k) return 0;
        memcpy(raw, p, k); s = (struct from){ f, b, 0, plain(b, raw, k) };
    }
    if (how & 64 && ver > 2) { if (!(p = get(&s, 0, 4))) return 0; from = ver == 4 ? seven(p) : 4 + (be32(p) < n ? be32(p) : n); }
    if (!(how & 64 && ver == 2) && from < s.n) id3_frames(&s, from, ver, o);
    return all;
}
static void id3v1(struct ls_file *f, struct ol_tags *o)
{
    uint32_t have; const uint8_t *p = f->size > 128 ? ls_file_get(f, f->size - 128, 128, &have) : NULL;
    if (p && have >= 128 && !memcmp(p, "TAG", 3)) { text(o->title, p + 3, 30, LATIN); text(o->artist, p + 33, 30, LATIN); }
}

/* ---- WAV and AIFF: chunks ---- */
static void some(struct ls_file *f, uint32_t at, uint32_t len, int as, char *o)
{
    uint32_t have; const uint8_t *p;
    if (len > TAKE) len = TAKE;
    if (len && (p = ls_file_get(f, at, len, &have)) && have >= len) text(o, p, len, as);
}
static void chunks(struct ls_file *f, int aiff, struct ol_tags *o)
{
    uint32_t at = 12, have; const uint8_t *p; struct ol_tags own = { "", "" };       /* ID3 goes first: it knows its letters */
    for (int i = 0; i < 200 && (p = ls_file_get(f, at, 12, &have)) && have >= 8; i++) {
        const uint32_t len = aiff ? be32(p + 4) : le32(p + 4); uint8_t id[4]; memcpy(id, p, 4);
        const int list = !aiff && have >= 12 && !memcmp(p, "LIST", 4) && !memcmp(p + 8, "INFO", 4);
        if (len > f->size - at - 8) break;
        if (!memcmp(id, "id3 ", 4) || !memcmp(id, "ID3 ", 4)) id3v2(f, at + 8, o);
        else if (aiff && !memcmp(id, "NAME", 4)) some(f, at + 8, len, UTF8, own.title);
        else if (aiff && !memcmp(id, "AUTH", 4)) some(f, at + 8, len, UTF8, own.artist);
        else if (list) for (uint32_t in = 4, k = 0; k < 64 && in + 8 <= len && (p = ls_file_get(f, at + 8 + in, 8, &have)) && have >= 8; k++) {
            const uint32_t n = le32(p + 4); const int title = !memcmp(p, "INAM", 4), artist = !memcmp(p, "IART", 4);
            if (n > len - in - 8) break;
            if (title || artist) some(f, at + 8 + in + 8, n, UTF8, title ? own.title : own.artist);
            in += 8 + n + (n & 1);
        }
        if (len >= f->size - at - 9) break;
        at += 8 + len + (len & 1);
    }
    if (!o->title[0]) strcpy(o->title, own.title);
    if (!o->artist[0]) strcpy(o->artist, own.artist);
}

/* ---- FLAC ---- */
static int word(const uint8_t *p, const char *w) { for (; *w; w++, p++) if ((*p | 32) != *w) return 0; return *p == '='; }
static void flac(struct ls_file *f, uint32_t at, struct ol_tags *o)
{
    uint32_t have; const uint8_t *p;
    for (int i = 0; i < 128 && (p = ls_file_get(f, at, 4, &have)) && have >= 4; i++) {
        const int last = p[0] & 128, kind = p[0] & 127; const uint32_t len = ls_be(p + 1, 3), end = at + 4 + len;
        if (len > f->size - at - 4) return;
        if (kind == 4) {
            uint32_t in = at + 4;
            if (len < 8 || !(p = ls_file_get(f, in, 4, &have)) || have < 4 || le32(p) > len - 8) return;
            in += 4 + le32(p);
            if (!(p = ls_file_get(f, in, 4, &have)) || have < 4) return;
            uint32_t n = le32(p); in += 4;
            for (uint32_t k = 0; k < n && k < 1000 && end - in >= 4; k++) {
                if (!(p = ls_file_get(f, in, 4, &have)) || have < 4) return;
                const uint32_t c = le32(p); in += 4;
                if (c > end - in) return;
                if (c > 7 && (p = ls_file_get(f, in, c < TAKE ? c : TAKE, &have)) && have > 7) {
                    const uint32_t t = c < have ? c < TAKE ? c : TAKE : have < TAKE ? have : TAKE;
                    if (word(p, "title")) text(o->title, p + 6, t - 6, UTF8); else if (word(p, "artist")) text(o->artist, p + 7, t - 7, UTF8);
                }
                in += c;
            }
            return;
        }
        if (last) return;
        at = end;
    }
}

/* ---- .m4a and .mp4: moov, udta, meta, ilst, the two names, data ---- */
static int box(struct ls_file *f, uint32_t *at, uint32_t end, const char *want, uint32_t *to)     /* the next one of that name: *at behind its head, *to its end. 0 */
{
    uint32_t have; const uint8_t *p;
    for (int i = 0; i < 500 && end - *at >= 8; i++) {
        if (!(p = ls_file_get(f, *at, 8, &have)) || have < 8) return -1;
        uint32_t len = be32(p), head = 8; const int found = !memcmp(p + 4, want, 4);
        if (len == 1) {                          /* a length of 64 bits: the sound's may have one */
            if (!(p = ls_file_get(f, *at + 8, 8, &have)) || have < 8 || be32(p)) return -1;
            len = be32(p + 4); head = 16;
        }
        if (len < head || len > end - *at) return -1;
        if (found) { *to = *at + len; *at += head; return 0; }
        *at += len;
    }
    return -1;
}
static void m4a(struct ls_file *f, struct ol_tags *o)
{
    static const char *const WAY[] = { "moov", "udta", "meta", "ilst" }, *const NAME[] = { "\251nam", "\251ART" };
    uint32_t at = 0, end = f->size, to, have; const uint8_t *p;
    for (int i = 0; i < 4; i++) {
        if (box(f, &at, end, WAY[i], &to)) return;
        end = to;
        if (i == 2) { if (end - at < 4) return; at += 4; }    /* meta has a version first */
    }
    for (int i = 0; i < 2; i++) {
        uint32_t in = at, e2, e3;
        if (box(f, &in, end, NAME[i], &e2) || box(f, &in, e2, "data", &e3) || e3 - in < 9) continue;
        const uint32_t n = e3 - in - 8 < TAKE ? e3 - in - 8 : TAKE;
        if ((p = ls_file_get(f, in + 8, n, &have)) && have >= n) text(i ? o->artist : o->title, p, n, UTF8);
    }
}

void ol_tags_read(struct ls_file *f, struct ol_tags *o)
{
    uint32_t have, at = 0, n; const uint8_t *p = ls_file_get(f, 0, 12, &have);
    memset(o, 0, sizeof *o);
    if (!p || have < 12) return;
    if ((!memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4)) || (!memcmp(p, "FORM", 4) && !memcmp(p + 8, "AIF", 3))) { chunks(f, p[0] == 'F', o); return; }
    if (!memcmp(p + 4, "ftyp", 4)) { m4a(f, o); return; }
    for (int i = 0; i < 4 && at < f->size - 20 && (n = id3v2(f, at, o)); i++) { if (n >= f->size - at) return; at += n; }
    if ((p = ls_file_get(f, at, 4, &have)) && have >= 4 && !memcmp(p, "fLaC", 4)) flac(f, at + 4, o);
    else id3v1(f, o);
}
