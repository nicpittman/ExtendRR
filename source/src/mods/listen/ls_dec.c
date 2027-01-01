/* ls_dec.c -- ExtendRR, LISTEN: from a place in a song's file to its sound. See ls_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The extra decks' decoder (../decks/xd_dec.c) knows every frame of a file that is in memory as a whole. Here nobody has read the file:
 * the place in it is worked out, and the sound begins at the next frame there.
 *   MP3         the player's own libmpg123 with a handle of its own. One bit rate: the place is right to a frame. More than one: by the
 *               table the encoder wrote at the beginning, right to a second or two
 *   AAC         the player's own decoder (../../platform/aac.h), by the table in the file: right to the sample. .m4a and .mp4
 *   FLAC        dr_flac, right to the sample
 *   WAV, AIFF   16, 24, 32 bit and float, right to the sample
 * 44100 and 48000 a second, as decks 1 and 2 take them. The file is somebody else's data: every length is checked, and what cannot be
 * a song of that kind is not played.
 */
#include <stdlib.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../decks/xd_read.h"
#include "ls_int.h"
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../../../third_party/dr_libs/dr_flac.h"

enum { MP3 = 1, FLAC, PCM, AAC };
#define RUN_UP 10u                               /* MP3 frames before the place: the first ones have not all their bits */
#define LOOK_FOR 262144u                         /* so far a first frame is looked for */
#define MPG_NEW_FORMAT (-11)
#define MPG_NEED_MORE  (-10)
#define be32(p) ls_be(p, 4)
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static const uint8_t *all_of(struct ls_dec *d, uint32_t at, uint32_t want)       /* these bytes, or NULL */
{
    uint32_t have; const uint8_t *p = ls_file_get(&d->f, at, want, &have);
    return p && have >= want ? p : NULL;
}
static uint32_t tag_size(const uint8_t *p) { return !memcmp(p, "ID3", 3) ? 10u + ((uint32_t)(p[6] & 127) << 21 | (uint32_t)(p[7] & 127) << 14 | (uint32_t)(p[8] & 127) << 7 | (p[9] & 127)) + (p[5] & 16 ? 10 : 0) : 0; }

/* ----------------------------------- MP3 --------------------------------- */
#define SAME 0xfffe0c00u                         /* what all frames of a song have in common: version, layer, rate */
/* A layer III header -> the frame's bytes, 0 = it is none (as in ../decks/xd_dec.c) */
static uint32_t mp3_head(uint32_t h, uint32_t *rate, int *spf, uint32_t *kbit)
{
    static const uint16_t BR1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 }, BR2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
    static const uint16_t RATE[4] = { 44100, 48000, 32000, 0 };
    int ver = h >> 19 & 3, r = h >> 10 & 3, b = h >> 12 & 15;
    if (h >> 21 != 0x7ff || ver == 1 || (h >> 17 & 3) != 1 || r == 3 || !b || b == 15) return 0;
    *rate = RATE[r] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2); *spf = ver == 3 ? 1152 : 576; *kbit = ver == 3 ? BR1[b] : BR2[b];
    return (uint32_t)(*spf / 8) * *kbit * 1000 / *rate + (h >> 9 & 1);
}
/* The first frame from `at` on that has another one behind it: 0 = found, its place in *at */
static int mp3_next(struct ls_dec *d, uint32_t *at, uint32_t most)
{
    uint32_t rate, kbit, have; int spf;
    for (uint32_t end = *at + most; *at < end; ) {
        const uint8_t *p = ls_file_get(&d->f, *at, 4096, &have);
        if (!p || have < 8) return -1;
        for (uint32_t i = 0; i + 4 <= have && i < 1024; i++, ++*at) {
            if (p[i] != 0xff) continue;
            uint32_t h = be32(p + i), len = d->head && ((h ^ d->head) & SAME) ? 0 : mp3_head(h, &rate, &spf, &kbit);
            if (!len) continue;
            if (i + len + 4 <= have ? !((be32(p + i + len) ^ h) & SAME) : *at + len + 4 > d->f.size) return 0;
        }
    }
    return -1;
}
/* The encoder's own frame: how many frames and bytes there are, and where in the bytes each hundredth of the time begins */
static void mp3_table(struct ls_dec *d, uint32_t len, uint32_t h, uint32_t *frames)
{
    const uint8_t *f = all_of(d, d->first, len < 200 ? len : 200); const int lsf = (h >> 19 & 3) != 3, side = (h >> 6 & 3) == 3 ? (lsf ? 9 : 17) : lsf ? 17 : 32;
    if (!f || len < 136u + (unsigned)side) return;
    f += 4 + side;
    if (memcmp(f, "Info", 4) && memcmp(f, "Xing", 4)) return;
    const uint32_t has = be32(f + 4); const int one = f[0] == 'I'; const uint8_t *q = f + 8;
    if (has & 1) { *frames = be32(q); q += 4; }
    if (has & 2) { d->vbytes = be32(q); q += 4; }
    if (!one) d->flen = 0;
    if (has & 4 && !one && len >= (uint32_t)(q - f) + 104u + (unsigned)side) { memcpy(d->table, q, 100); d->toc = 1; for (int i = 1; i < 100; i++) if (q[i] < q[i - 1]) d->toc = 0; }
    d->first += len;
}
static int mp3_open(struct ls_dec *d, uint32_t secs)
{
    uint32_t kbit = 0, len, frames = 0; int err = 0;
    if (!xd_mp3_known()) return LS_NO_FORMAT;
    if (mp3_next(d, &d->first, LOOK_FOR)) return LS_NO_FORMAT;
    const uint8_t *p = all_of(d, d->first, 4);
    if (!p) return LS_NO_FORMAT;
    d->head = be32(p); len = mp3_head(d->head, &d->rate, &d->spf, &kbit);
    if (d->rate != LS_RATE && d->rate != 48000) return LS_NO_FORMAT;
    d->flen = (float)(d->spf / 8 * (int)kbit * 1000) / (float)d->rate;
    mp3_table(d, len, d->head, &frames);
    const uint32_t bytes = d->f.size - d->first, lib = (uint32_t)((uint64_t)secs * d->rate / (uint32_t)d->spf);
    if (!d->vbytes || d->vbytes > bytes) d->vbytes = bytes;
    if (!frames || frames > bytes / 24) frames = d->flen > 0 ? (uint32_t)((float)bytes / d->flen) : lib;
    if (d->flen > 0 && lib > 100 && (frames > lib + lib / 20 || frames < lib - lib / 20)) { d->flen = 0; frames = lib; }     /* not one bit rate after all: the library knows how long it is */
    if (!frames) return LS_NO_FORMAT;
    d->frames = frames * (uint32_t)d->spf;
    CALL(int (*)(void), PLT_MPG_INIT)();
    void *h = CALL(void *(*)(const char *, int *), PLT_MPG_NEW)(NULL, &err);
    if (!h) return LS_NO_MEMORY;
    d->lib = h;
    if (CALL(int (*)(void *, int, long, double), PLT_MPG_PARAM)(h, 1, 768 | 32, 0) || CALL(int (*)(void *, int, long, double), PLT_MPG_PARAM)(h, 15, -1, 0) ||
        CALL(int (*)(void *), PLT_MPG_FORMAT0)(h) || CALL(int (*)(void *, long, int, int), PLT_MPG_FORMAT)(h, (long)d->rate, 2, 0xd0)) return LS_NO_FORMAT;
    return 0;
}
static int mp3_seek(struct ls_dec *d, uint32_t ms)
{
    const uint32_t all = d->frames / (uint32_t)d->spf; uint32_t k = (uint32_t)((uint64_t)ms * d->rate / 1000 / (uint32_t)d->spf), up;
    if (k >= all) k = all - 1;
    up = k > RUN_UP ? k - RUN_UP : 0;
    double by;
    if (d->flen > 0) by = (double)up * d->flen;
    else if (d->toc) {
        const double at = 100.0 * up / all; const int i = at >= 99 ? 99 : (int)at; const double a = d->table[i], b = i < 99 ? d->table[i + 1] : 256;
        by = (a + (b - a) * (at - i)) / 256 * d->vbytes;
    } else by = (double)up / all * d->vbytes;
    d->pos = d->first + (uint32_t)by;
    if (up && d->flen > 0) d->pos -= d->pos - d->first > 2 ? 2 : 0;      /* the place is worked out, the frame may begin a byte before it */
    d->drop = (int)(k - up); d->bad = 0;
    if (mp3_next(d, &d->pos, 32768)) return -1;
    return CALL(int (*)(void *), PLT_MPG_OPEN_FEED)(d->lib) ? -1 : 0;
}
static int mp3_read(struct ls_dec *d, int16_t *out)
{
    const size_t want = (size_t)d->spf * 4;
    for (int turns = 0; turns < 400; turns++) {
        int64_t num = 0; uint8_t *au = NULL; size_t by = 0;
        const int rc = CALL(int (*)(void *, int64_t *, uint8_t **, size_t *), PLT_MPG_DECODE)(d->lib, &num, &au, &by);
        if (rc == MPG_NEW_FORMAT) continue;
        if (rc == MPG_NEED_MORE) {
            uint32_t rate, kbit, len = 0; int spf; const uint8_t *p = all_of(d, d->pos, 4);
            if (!p) return d->f.stop ? -1 : 0;
            if (!((be32(p) ^ d->head) & SAME)) len = mp3_head(be32(p), &rate, &spf, &kbit);
            if (!len) { if (mp3_next(d, &d->pos, 32768)) return d->f.stop ? -1 : 0; continue; }      /* something between the frames, or the tags at the end */
            if (!(p = all_of(d, d->pos, len))) return d->f.stop ? -1 : 0;
            if (CALL(int (*)(void *, const uint8_t *, size_t), PLT_MPG_FEED)(d->lib, p, len)) return -1;
            d->pos += len;
            continue;
        }
        if (rc != 0) { if (++d->bad > 40) return -1; continue; }
        if (d->drop > 0) { d->drop--; continue; }
        if (!au || !by) continue;
        if (by > want) by = want;
        memcpy(out, au, by);
        return (int)(by / 4);
    }
    return -1;
}

/* ---------------------------------- FLAC --------------------------------- */
static size_t fl_read(void *u, void *b, size_t n)
{
    struct ls_dec *d = u; size_t got = 0; uint32_t have;
    while (got < n) {
        const uint8_t *p = ls_file_get(&d->f, d->pos, n - got < 4096 ? (uint32_t)(n - got) : 4096, &have);
        if (!p) break;
        if (have > n - got) have = (uint32_t)(n - got);
        memcpy((uint8_t *)b + got, p, have); got += have; d->pos += have;
    }
    return got;
}
static drflac_bool32 fl_seek(void *u, int off, drflac_seek_origin o)
{
    struct ls_dec *d = u; int64_t to = (int64_t)off + (o == DRFLAC_SEEK_CUR ? (int64_t)d->pos : o == DRFLAC_SEEK_END ? (int64_t)d->f.size : 0);
    if (to < 0 || to > d->f.size) return 0;
    d->pos = (uint32_t)to;
    return 1;
}
static drflac_bool32 fl_tell(void *u, drflac_int64 *at) { *at = ((struct ls_dec *)u)->pos; return 1; }
static int flac_open(struct ls_dec *d)
{
    d->pos = 0;
    drflac *f = drflac_open(fl_read, fl_seek, fl_tell, d, NULL);
    if (!f) return LS_NO_FORMAT;
    d->lib = f; d->rate = f->sampleRate; d->ch = f->channels; d->frames = f->totalPCMFrameCount < 0x7fffffff ? (uint32_t)f->totalPCMFrameCount : 0;
    return (d->rate != LS_RATE && d->rate != 48000) || d->ch < 1 || d->ch > 2 || !d->frames ? LS_NO_FORMAT : 0;
}
static int flac_read(struct ls_dec *d, int16_t *out)
{
    const int k = (int)drflac_read_pcm_frames_s16(d->lib, LS_MOST, out);
    if (k <= 0) return d->f.stop ? -1 : 0;
    if (d->ch == 1) for (int i = k - 1; i >= 0; i--) out[2 * i + 1] = out[2 * i] = out[i];
    return k;
}

/* ----------------------------------- AAC --------------------------------- */
static const uint8_t *m4a_bytes(void *who, uint32_t at, uint32_t want) { return all_of(who, at, want); }
static int m4a_open(struct ls_dec *d)
{
    const int rc = mp4_open(&d->mp4, d->f.size, m4a_bytes, d);
    if (rc != MP4_OK) return rc == MP4_NO_MEMORY ? LS_NO_MEMORY : LS_NO_FORMAT;
    if (aac_open(&d->aac, d->mp4.rate, d->mp4.ch)) return LS_NO_FORMAT;
    d->rate = d->mp4.rate; d->ch = d->mp4.ch; d->frames = d->mp4.n * AAC_FRAME;
    return 0;
}
static int m4a_read(struct ls_dec *d, int16_t *out)
{
    if (d->pos >= d->mp4.n) return 0;
    if (aac_read(&d->aac, &d->mp4, d->pos, m4a_bytes, d, out)) return -1;
    const int skip = d->drop, k = AAC_FRAME - skip;
    d->pos++; d->drop = 0;
    if (skip) memmove(out, out + 2 * skip, (size_t)k * 4);
    return k;
}

/* -------------------------------- WAV, AIFF ------------------------------ */
static int pcm_open(struct ls_dec *d)
{
    const uint8_t *c = all_of(d, 0, 12); int kind = 0; uint32_t at = 12, frames = 0, bytes = 0;
    if (!c) return LS_NO_FORMAT;
    const int aiff = c[0] == 'F', aifc = aiff && c[11] == 'C';
    d->big = aiff;
    for (int chunks = 0; chunks < 200 && !bytes; chunks++) {
        uint32_t have; c = ls_file_get(&d->f, at, 40, &have);
        if (!c || have < 8) return LS_NO_FORMAT;
        const uint32_t len = aiff ? be32(c + 4) : le32(c + 4);
        if (!aiff && !memcmp(c, "fmt ", 4) && have >= 24) {
            kind = c[8] | c[9] << 8; d->ch = c[10]; d->rate = le32(c + 12); d->bits = c[22];
            if (kind == 0xfffe && len >= 26 && have >= 34) kind = c[32] | c[33] << 8;
        } else if (aiff && !memcmp(c, "COMM", 4) && have >= 26) {
            const uint32_t e = (uint32_t)(c[16] & 127) << 8 | c[17], m = be32(c + 18);   /* 80 bit float */
            kind = 1; d->ch = c[9]; frames = be32(c + 10); d->bits = c[15]; d->rate = e >= 16383 && e < 16383 + 32 ? m >> (31 - (e - 16383)) : 0;
            if (aifc && len >= 22 && have >= 30) { if (!memcmp(c + 26, "sowt", 4)) d->big = 0; else if (memcmp(c + 26, "NONE", 4)) return LS_NO_FORMAT; }
        } else if (!memcmp(c, aiff ? "SSND" : "data", 4)) {
            const uint32_t skip = 8 + (aiff ? 8 + (have >= 12 ? be32(c + 8) : 0) : 0);
            if (skip > d->f.size - at) return LS_NO_FORMAT;
            d->first = at + skip; bytes = d->f.size - d->first;
            if (len < bytes) bytes = len;
            break;
        }
        if (len > d->f.size - at) return LS_NO_FORMAT;
        at += 8 + len + (len & 1);
    }
    d->flt = kind == 3;
    if (!bytes || (kind != 1 && kind != 3) || d->ch < 1 || d->ch > 2 || (d->rate != LS_RATE && d->rate != 48000) || (d->bits != 16 && d->bits != 24 && d->bits != 32) || (d->flt && d->bits != 32)) return LS_NO_FORMAT;
    bytes /= (uint32_t)(d->ch * d->bits / 8);
    d->frames = frames && frames < bytes ? frames : bytes;
    return d->frames ? 0 : LS_NO_FORMAT;
}
static int16_t pcm_one(const struct ls_dec *d, const uint8_t *s)
{
    uint32_t v = 0; const int by = d->bits / 8;
    for (int i = 0; i < by; i++) v = v << 8 | s[d->big ? i : by - 1 - i];
    if (!d->flt) return (int16_t)(v >> (d->bits - 16));
    float f; memcpy(&f, &v, 4);
    return f >= 1.f ? 32767 : f > -1.f ? (int16_t)(f * 32767.f) : f <= -1.f ? -32767 : 0;        /* one that is no number: silence */
}
static int pcm_read(struct ls_dec *d, int16_t *out)
{
    const uint32_t by = (uint32_t)d->bits / 8, one = by * (uint32_t)d->ch; uint32_t n = d->frames - d->pos, have;
    if (d->pos >= d->frames) return 0;
    if (n > LS_MOST) n = LS_MOST;
    const uint8_t *s = ls_file_get(&d->f, d->first + d->pos * one, n * one, &have);
    if (!s) return d->f.stop ? -1 : 0;
    if (n > have / one) n = have / one;
    for (uint32_t i = 0; i < n; i++, s += one) { out[2 * i] = pcm_one(d, s); out[2 * i + 1] = d->ch == 2 ? pcm_one(d, s + by) : out[2 * i]; }
    d->pos += n;
    return (int)n;
}

/* ----------------------------------- all --------------------------------- */
int ls_dec_open(struct ls_dec *d, const char *path, uint32_t secs, int (*may)(void))
{
    int why = 0; uint32_t tag;
    memset(d, 0, sizeof *d);
    if (ls_file_open(&d->f, path, may)) return LS_NO_FILE;
    const uint8_t *p = all_of(d, 0, 64);
    for (int i = 0; p && i < 4 && (tag = tag_size(p)); i++) { if (tag > d->f.size - d->first - 64) { p = NULL; break; } d->first += tag; p = all_of(d, d->first, 64); }
    if (!p) why = LS_NO_FORMAT;
    else if (!memcmp(p, "fLaC", 4)) { d->kind = FLAC; why = flac_open(d); }
    else if (!d->first && ((!memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4)) || (!memcmp(p, "FORM", 4) && !memcmp(p + 8, "AIF", 3)))) { d->kind = PCM; why = pcm_open(d); }
    else if (!d->first && !memcmp(p + 4, "ftyp", 4)) { d->kind = AAC; why = m4a_open(d); }
    else { d->kind = MP3; why = mp3_open(d, secs); }
    if (d->f.stop) why = d->f.stop == 2 ? LS_NO_STICK : LS_NOT_NOW;
    if (!why) d->ms = (uint32_t)((uint64_t)d->frames * 1000 / d->rate);
    else ls_dec_close(d);
    return why;
}
void ls_dec_close(struct ls_dec *d)
{
    if (d->lib && d->kind == MP3) CALL(void (*)(void *), PLT_MPG_DELETE)(d->lib);
    if (d->lib && d->kind == FLAC) drflac_close(d->lib);
    aac_close(&d->aac); mp4_close(&d->mp4);
    d->lib = NULL;
    ls_file_close(&d->f);
}
int ls_dec_seek(struct ls_dec *d, uint32_t ms)
{
    if (d->kind == MP3) return mp3_seek(d, ms);
    uint32_t at = (uint32_t)((uint64_t)ms * d->rate / 1000);
    if (at >= d->frames) at = d->frames - 1;
    if (d->kind == FLAC) return drflac_seek_to_pcm_frame(d->lib, at) && !d->f.stop ? 0 : -1;
    if (d->kind == AAC) { d->pos = at / AAC_FRAME; d->drop = (int)(at % AAC_FRAME); }
    else d->pos = at;
    return 0;
}
int ls_dec_read(struct ls_dec *d, int16_t *out)
{
    return d->f.stop ? -1 : d->kind == MP3 ? mp3_read(d, out) : d->kind == FLAC ? flac_read(d, out) : d->kind == AAC ? m4a_read(d, out) : pcm_read(d, out);
}
