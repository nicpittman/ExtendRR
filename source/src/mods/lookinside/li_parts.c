/* li_parts.c -- ExtendRR: Look inside, which parts a file has (see li_parts.h). Pure.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * These files are all built alike: a short head with a name of four letters and a length, then so many bytes, then the next head. So
 * one step from head to head is enough, and what is in between is not read.
 */
#include <stdio.h>
#include <string.h>
#include "li_parts.h"

struct names { const char id[5]; const char *is; };
static const struct names WAVE[] = { { "fmt ", "kind of sound" }, { "data", "the sound" }, { "LIST", "title, artist" }, { "id3 ", "title, cover" }, { "ID3 ", "title, cover" }, { "JUNK", "empty room" }, { "PAD ", "empty room" }, { "FLLR", "empty room" },
    { "bext", "notes of a studio" }, { "cue ", "marks" }, { "smpl", "loops" }, { "fact", "how long" }, { "PEAK", "how loud" }, { "acid", "tempo" }, { "", 0 } };
static const struct names AIFF[] = { { "COMM", "kind of sound" }, { "SSND", "the sound" }, { "ID3 ", "title, cover" }, { "NAME", "title" }, { "AUTH", "artist" }, { "ANNO", "notes" }, { "MARK", "marks" }, { "INST", "loops" }, { "APPL", "of a program" }, { "FVER", "version" }, { "", 0 } };
static const struct names TAG[] = { { "TIT2", "title" }, { "TPE1", "artist" }, { "TALB", "album" }, { "TCON", "genre" }, { "TBPM", "tempo" }, { "TKEY", "key" }, { "TYER", "year" }, { "TDRC", "year" }, { "TRCK", "number" }, { "TPUB", "label" }, { "TLEN", "how long" }, { "TSSE", "made with" },
    { "TENC", "made with" }, { "APIC", "the cover" }, { "COMM", "notes" }, { "TXXX", "notes" }, { "PRIV", "of a program" }, { "GEOB", "of a program" }, { "UFID", "a number of it" }, { "", 0 } };
static const struct names ANLZ[] = { { "PPTH", "where the song is" }, { "PVBR", "places in an MP3" }, { "PQTZ", "beat grid" }, { "PQT2", "beat grid, finer" }, { "PCOB", "cues and loops" }, { "PCO2", "cues with names" }, { "PSSI", "phrases" }, { "PWAV", "small waveform" }, { "PWV2", "tiny waveform" },
    { "PWV3", "large waveform" }, { "PWV4", "small, in colour" }, { "PWV5", "large, in colour" }, { "PWV6", "small, three bands" }, { "PWV7", "large, three bands" }, { "PWVC", "three bands, how loud" }, { "", 0 } };

static uint32_t le(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t be(const unsigned char *p) { return p[3] | (uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24; }
static uint32_t low7(const unsigned char *p) { return (uint32_t)(p[0] & 127) << 21 | (uint32_t)(p[1] & 127) << 14 | (uint32_t)(p[2] & 127) << 7 | (p[3] & 127); }

struct walk { li_get get; void *who; uint32_t size; struct li_part *out; int n, max; };
static void add(struct walk *w, uint64_t at, uint64_t len, const char *name, const char *is)
{
    if (w->n >= w->max || at >= w->size || !len) return;
    struct li_part *p = &w->out[w->n++];
    p->at = (uint32_t)at; p->len = (uint32_t)(len > w->size - at ? w->size - at : len);
    snprintf(p->name, sizeof p->name, is ? "%s: %s" : "%s", name, is ? is : "");
}
static void add_id(struct walk *w, uint64_t at, uint64_t len, const unsigned char *id, const struct names *of)
{
    char t[5]; int k = 4;
    for (int i = 0; i < 4; i++) t[i] = id[i] > 32 && id[i] < 127 ? (char)id[i] : ' ';
    for (t[4] = 0; k && t[k - 1] == ' '; k--) t[k - 1] = 0;
    while (of->id[0] && memcmp(of->id, id, 4)) of++;
    add(w, at, len, t[0] ? t : "?", of->id[0] ? of->is : NULL);
}
static int has(struct walk *w, uint64_t at, unsigned char *h, int n) { return at + (uint64_t)n <= w->size && w->get(w->who, (uint32_t)at, h, n) == n; }

static void chunks(struct walk *w, uint32_t (*num)(const unsigned char *), const struct names *of)      /* WAV and AIFF differ in the order of a number's bytes */
{
    unsigned char h[8];
    for (uint64_t at = 12; w->n < w->max && has(w, at, h, 8);) {
        uint32_t len = num(h + 4);
        add_id(w, at, 8 + (uint64_t)len, h, of);
        at += 8 + (uint64_t)len + (len & 1);
    }
}
static void flac(struct walk *w)
{
    static const char *const KIND[7] = { "kind of sound", "empty room", "of a program", "places in it", "title, artist", "the CD it is from", "the cover" };
    unsigned char h[4]; uint64_t at = 4; char t[12];
    while (w->n < w->max - 1 && has(w, at, h, 4)) {
        uint32_t len = 4 + ((uint32_t)h[1] << 16 | (uint32_t)h[2] << 8 | h[3]); int kind = h[0] & 127;
        snprintf(t, sizeof t, "block %d", kind);
        add(w, at, len, t, kind < 7 ? KIND[kind] : NULL);
        at += len;
        if (h[0] & 128) { add(w, at, w->size, "the sound", NULL); return; }
    }
}
static void mp3(struct walk *w, const unsigned char *p)      /* p: the first 12 bytes */
{
    uint32_t end = 0; unsigned char h[10]; int old;
    if (!memcmp(p, "ID3", 3)) {
        end = 10 + low7(p + 6); if (end > w->size) end = w->size;
        add(w, 0, 10, "ID3", "title, artist, cover");
        uint64_t at = 10;
        while (p[3] >= 3 && w->n < w->max - 3 && at + 10 < end && has(w, at, h, 10)) {
            uint32_t len = p[3] == 4 ? low7(h + 4) : be(h + 4);
            if (h[0] < '0' || h[0] > 'Z' || !len || at + 10 + len > end) break;      /* no name: the rest is empty */
            add_id(w, at, 10 + (uint64_t)len, h, TAG);
            at += 10 + (uint64_t)len;
        }
        if (at < end) add(w, at, end - at, p[3] < 3 ? "old tag format" : "empty room", NULL);
    }
    old = w->size > 128 && has(w, w->size - 128, h, 3) && !memcmp(h, "TAG", 3);
    if (end < w->size) add(w, end, w->size - end - (old ? 128 : 0), "the sound", NULL);
    if (old) add(w, w->size - 128, 128, "TAG", "title, old format");
}
static void analysis(struct walk *w, const unsigned char *p)
{
    unsigned char h[12]; uint64_t at = be(p + 4);
    if (at < 12 || at > 4096) return;
    add(w, 0, at, "PMAI", "the head");
    while (w->n < w->max && has(w, at, h, 12)) {
        uint32_t all = be(h + 8);
        if (all < 12) return;
        add_id(w, at, all, h, ANLZ);
        at += all;
    }
}
int li_parts(li_get get, void *who, int64_t size, struct li_part *out, int max)
{
    unsigned char p[12];
    struct walk w = { get, who, size > 0xffffffffll ? 0xffffffffu : (uint32_t)(size > 0 ? size : 0), out, 0, max };
    if (max < 4 || !has(&w, 0, p, 12)) return 0;
    if (!memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4)) { add(&w, 0, 12, "RIFF", "the head"); chunks(&w, le, WAVE); }
    else if (!memcmp(p, "FORM", 4) && !memcmp(p + 8, "AIF", 3)) { add(&w, 0, 12, "FORM", "the head"); chunks(&w, be, AIFF); }
    else if (!memcmp(p, "fLaC", 4)) { add(&w, 0, 4, "fLaC", "the head"); flac(&w); }
    else if (!memcmp(p, "PMAI", 4)) analysis(&w, p);
    else if (!memcmp(p, "ID3", 3) || (p[0] == 0xff && (p[1] & 0xe6) == 0xe2)) mp3(&w, p);
    return w.n;
}
