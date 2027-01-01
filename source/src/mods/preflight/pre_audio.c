/* pre_audio.c -- ExtendRR: Set Preflight, is this file a whole song this player can play?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing is decoded. It looks at the head of the file, at the sizes it gives, and at a few places in the middle, where an MP3, AAC
 * or FLAC has to have one frame after the other. So it finds what is missing, cut off, overwritten or of the wrong kind; not a single
 * wrong bit. What it is not sure of it does not report.
 * What the player plays is what its manual says: MP3 with 16 to 48 kHz, AAC (.m4a, .aac) without copy protection, WAV and AIFF
 * with 44.1 or 48 kHz and 16 or 24 bit. FLAC with the FLAC module of ExtendRR.
 */
#include <stdio.h>
#include <string.h>
#include "preflight.h"

#define HEAD_SEARCH (32 * 1024)                  /* where the first frame may begin, after the tags */
#define HOLE        (16 * 1024)                  /* so much without a frame is damage: 0.4 s of an MP3 with 320 kbit/s */
#define FLAC_FRAME  (64 * 1024)                  /* longer than a frame of FLAC is */
#define CHUNKS      64
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[1] << 8 | p[0]; }

void pre_time(char *o, size_t n, uint32_t ms) { ms = (ms + 500) / 1000; snprintf(o, n, "%u:%02u", ms / 60, ms % 60); }
#define SAY(o, r, ...) do { (o)->rule = r; snprintf((o)->why, sizeof (o)->why, __VA_ARGS__); } while (0)
static void cut(struct pre_sound *o, uint32_t at, uint32_t of)
{
    char a[16], b[16];
    pre_time(a, sizeof a, at); pre_time(b, sizeof b, of);
    if (of) SAY(o, PR_CUT, "It ends at about %s of %s", a, b); else SAY(o, PR_CUT, "Its end is missing");
}
static void hole(struct pre_sound *o, int64_t at, int64_t from, int64_t size, uint32_t secs)
{
    char a[16]; uint32_t ms = o->ms ? o->ms : secs * 1000;
    if (!ms || size <= from) { SAY(o, PR_DAMAGED, "A part in the middle has no sound data"); return; }
    pre_time(a, sizeof a, (uint32_t)((uint64_t)ms * (uint64_t)(at - from) / (uint64_t)(size - from)));
    SAY(o, PR_DAMAGED, "No sound data at about %s", a);
}

/* ---- MP3 and AAC: frames ---- */
enum { F_MP3 = 1, F_MP2, F_AAC };
struct frame { int kind, version, rate, kbps, mono, len, vary; };      /* version: 3 = MPEG 1, 2 = MPEG 2, 0 = MPEG 2.5; vary: the next two have another bit rate */
static int frame(const uint8_t *h, struct frame *f)      /* six bytes; how long it is, 0 = no frame */
{
    static const uint16_t K1[15] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, K2[15] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
                          K12[15] = { 0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384 };
    static const uint16_t R[3] = { 44100, 48000, 32000 };
    static const uint32_t A[13] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
    if (h[0] != 0xff || (h[1] & 0xe0) != 0xe0) return 0;
    int layer = h[1] >> 1 & 3, v = h[1] >> 3 & 3, b = h[2] >> 4, r = h[2] >> 2 & 3;
    if (!layer) {                                /* AAC with ADTS heads */
        int a = h[2] >> 2 & 15;
        if ((h[1] & 0xf0) != 0xf0 || a > 12) return 0;
        *f = (struct frame){ F_AAC, v & 1, (int)A[a], 0, 0, (h[3] & 3) << 11 | h[4] << 3 | h[5] >> 5, 0 };
        return f->len > 7 ? f->len : 0;
    }
    if (layer == 3 || v == 1 || !b || b == 15 || r == 3) return 0;
    f->kind = layer == 1 ? F_MP3 : F_MP2; f->version = v; f->rate = R[r] >> (v == 3 ? 0 : v == 2 ? 1 : 2);
    f->kbps = layer == 1 ? (v == 3 ? K1 : K2)[b] : (v == 3 ? K12 : K2)[b]; f->mono = h[3] >> 6 == 3; f->vary = 0;
    f->len = (layer == 1 && v != 3 ? 72 : 144) * f->kbps * 1000 / f->rate + (h[2] >> 1 & 1);
    return f->len;
}
/* The first place from at on, in the next most bytes, where three frames of a kind follow each other; -1 = none, or s->bad. like: only such ones */
static int64_t frames(struct pre_src *s, int64_t at, int most, const struct frame *like, struct frame *o)
{
    uint8_t h[6]; struct frame f, g;
    for (int64_t end = at + most; at < end && at + 6 <= s->size; at++) {
        if (pre_get(s, at, h, 1)) return -1;
        if (h[0] != 0xff) continue;
        if (pre_get(s, at, h, 6)) return -1;
        if (!frame(h, &f) || (like && (f.kind != like->kind || f.rate != like->rate || f.version != like->version))) continue;
        int64_t next = at + f.len; int n = 1;
        for (; n < 3 && next + 6 <= s->size; n++) {
            if (pre_get(s, next, h, 6)) return -1;
            if (!frame(h, &g) || g.kind != f.kind || g.rate != f.rate || g.version != f.version) break;
            next += g.len; f.vary |= g.kbps != f.kbps;
        }
        if (n < 3 && (next + 6 <= s->size || n < 2)) continue;       /* fewer only at the very end of the file */
        *o = f;
        return at;
    }
    return -1;
}
static void mpeg(struct pre_src *s, int64_t from, uint32_t secs, struct pre_sound *o)
{
    uint8_t h[160], x[24]; struct frame f, g; int64_t at = frames(s, from, HEAD_SEARCH, NULL, &f), avail, want = 0; int same = 1;
    if (s->bad) return;
    if (at < 0) {
        int zero = !pre_get(s, 0, h, sizeof h);
        for (unsigned i = 0; i < sizeof h; i++) if (h[i]) zero = 0;
        if (zero) SAY(o, PR_DAMAGED, "The file starts with empty data"); else SAY(o, PR_DAMAGED, "The player does not know this file type");
        return;
    }
    if (f.kind == F_MP2) { SAY(o, PR_KIND, "MP2, not MP3"); return; }
    if (f.kind == F_MP3 ? f.version == 0 : f.rate > 48000 || f.rate < 16000) { SAY(o, PR_KIND, "%s with %d.%d kHz", f.kind == F_MP3 ? "MP3" : "AAC", f.rate / 1000, f.rate / 100 % 10); return; }
    avail = s->size - at;
    if (f.kind == F_MP3) {                       /* the first frame may say how many there are, and how many bytes */
        int side = f.version == 3 ? (f.mono ? 17 : 32) : f.mono ? 9 : 17; uint32_t n = 0;
        if (!pre_get(s, at + 4 + side, x, 16) && (!memcmp(x, "Xing", 4) || !memcmp(x, "Info", 4))) {
            uint32_t has = be32(x + 4);
            if (has & 1) n = be32(x + 8);
            if (has & 2) want = be32(x + (has & 1 ? 12 : 8));
        } else if (!s->bad && !pre_get(s, at + 36, x, 18) && !memcmp(x, "VBRI", 4)) { want = be32(x + 10); n = be32(x + 14); }
        if (s->bad) return;
        if (n && n < 20000000u) o->ms = (uint32_t)((uint64_t)n * (f.version == 3 ? 1152 : 576) * 1000 / (unsigned)f.rate);
        if (want > avail + avail / 100 + 8192) { cut(o, (uint32_t)((uint64_t)(o->ms ? o->ms : secs * 1000) * (uint64_t)avail / (uint64_t)want), o->ms ? o->ms : secs * 1000); return; }
    }
    if (avail > 8 * HOLE) for (int i = 1; i < 10; i += 2) {      /* 10, 30, 50, 70 and 90 % */
        int64_t p = at + avail / 10 * i;
        if (frames(s, p, HOLE, &f, &g) < 0) { if (!s->bad) hole(o, p, at, s->size, secs); return; }
        same &= g.kbps == f.kbps && !g.vary;
    }
    if (f.kind != F_MP3 || !same || want || o->ms || avail <= 8 * HOLE) return;
    uint32_t ms = (uint32_t)((uint64_t)avail * 8 / (unsigned)f.kbps);            /* the same bit rate everywhere: its size is its length */
    if (secs && secs * 1000ull > ms + ms / 50ull + 3000) cut(o, ms, secs * 1000); else o->ms = ms;
}

/* ---- WAV and AIFF: chunks ---- */
static void pcm(struct pre_src *s, const char *name, uint32_t rate, uint32_t ch, uint32_t bits, int64_t at, int64_t len, struct pre_sound *o)
{
    int64_t avail = s->size - at; uint32_t each = ch * ((bits + 7) / 8) * rate;
    if (rate != 44100 && rate != 48000) { SAY(o, PR_KIND, "%s with %u.%u kHz", name, rate / 1000, rate / 100 % 10); return; }
    if (bits != 16 && bits != 24) { SAY(o, PR_KIND, "%s with %u bit", name, bits); return; }
    if (ch < 1 || ch > 2) { SAY(o, PR_KIND, "%s with %u channels", name, ch); return; }
    if (len <= 0) { SAY(o, PR_DAMAGED, "The file header has no length"); return; }
    o->ms = (uint32_t)(len * 1000 / each);
    if (len - avail > each / 2) cut(o, (uint32_t)((avail > 0 ? avail : 0) * 1000 / each), o->ms);
}
static void wav(struct pre_src *s, struct pre_sound *o)
{
    uint8_t h[40]; uint32_t tag = 0, ch = 0, rate = 0, bits = 0; int64_t at = 12;
    for (int k = 0; k < CHUNKS && !pre_get(s, at, h, 8); k++) {
        uint32_t len = le32(h + 4);
        if (!memcmp(h, "fmt ", 4) && len >= 16 && !pre_get(s, at + 8, h, 16)) {
            tag = le16(h); ch = le16(h + 2); rate = le32(h + 4); bits = le16(h + 14);
            if (tag == 0xfffe && len >= 26 && !pre_get(s, at + 32, h, 2)) tag = le16(h);
        } else if (!memcmp(h, "data", 4)) {
            if (!rate) break;
            if (tag != 1) SAY(o, PR_KIND, tag == 3 ? "WAV with 32 bit float" : "WAV with packed sound inside");
            else pcm(s, "WAV", rate, ch, bits, at + 8, len == 0xffffffffu ? 0 : len, o);
            return;
        }
        if (s->bad) return;
        at += 8 + (int64_t)len + (len & 1);
    }
    if (!s->bad) SAY(o, PR_DAMAGED, "The file has no sound");
}
static void aiff(struct pre_src *s, int packed, struct pre_sound *o)
{
    uint8_t h[24]; uint32_t ch = 0, bits = 0, rate = 0, n = 0; int64_t at = 12;
    for (int k = 0; k < CHUNKS && !pre_get(s, at, h, 8); k++) {
        uint32_t len = be32(h + 4);
        if (!memcmp(h, "COMM", 4) && len >= 18 && !pre_get(s, at + 8, h, packed && len >= 22 ? 22 : 18)) {
            int e = (int)(be16(h + 8) & 0x7fff) - 16383;     /* the rate is an 80-bit number */
            ch = be16(h); n = be32(h + 2); bits = be16(h + 6); rate = e >= 0 && e < 32 ? be32(h + 10) >> (31 - e) : 0;
            if (packed && len >= 22 && memcmp(h + 18, "NONE", 4) && memcmp(h + 18, "sowt", 4)) { SAY(o, PR_KIND, "AIFF with packed sound inside"); return; }
        } else if (!memcmp(h, "SSND", 4)) {
            if (!rate) break;
            pcm(s, "AIFF", rate, ch, bits, at + 16, (int64_t)n * ch * ((bits + 7) / 8), o);
            return;
        }
        if (s->bad) return;
        at += 8 + (int64_t)len + (len & 1);
    }
    if (!s->bad) SAY(o, PR_DAMAGED, "The file has no sound");
}

/* ---- M4A: boxes in boxes ---- */
struct box { int64_t at, end; int cut; };        /* what is in it; cut: it says that it is longer than what is around it */
static int box(struct pre_src *s, int64_t from, int64_t to, const char *name, int nth, struct box *o)    /* the nth of that name between from and to */
{
    uint8_t h[16];
    for (int k = 0; k < 4 * CHUNKS && from + 8 <= to; k++) {
        if (pre_get(s, from, h, 8)) return 0;
        int64_t len = be32(h); int head = 8;
        if (len == 1) { if (pre_get(s, from, h, 16) || be32(h + 8) > 0xffff) return 0; len = (int64_t)be32(h + 8) << 32 | be32(h + 12); head = 16; }
        else if (!len) len = to - from;
        if (len < head) return 0;
        if (!memcmp(h + 4, name, 4) && !nth--) { *o = (struct box){ from + head, from + len > to ? to : from + len, from + len > to }; return 1; }
        from += len;
    }
    return 0;
}
static void m4a(struct pre_src *s, uint32_t secs, struct pre_sound *o)
{
    static const char *const IN[] = { "mdia", "minf", "stbl", "stsd" };
    struct box moov, mdat, b; uint8_t h[24]; int other = 0;
    int has = box(s, 0, s->size, "moov", 0, &moov), data = !s->bad && box(s, 0, s->size, "mdat", 0, &mdat);
    if (s->bad) return;
    if (data && mdat.cut && !has) { cut(o, 0, 0); return; }
    if (!has || !data) { SAY(o, PR_DAMAGED, has ? "The file has no sound" : "The table of contents is missing"); return; }
    if (moov.cut) { cut(o, 0, 0); return; }
    if (box(s, moov.at, moov.end, "mvhd", 0, &b) && !pre_get(s, b.at, h, 24) && !h[0] && be32(h + 12)) o->ms = (uint32_t)((uint64_t)be32(h + 16) * 1000 / be32(h + 12));
    for (int t = 0; t < 8 && box(s, moov.at, moov.end, "trak", t, &b); t++) {
        int i = 0;
        for (; i < 4 && box(s, b.at, b.end, IN[i], 0, &b); i++) ;
        if (s->bad) return;
        if (i < 4 || pre_get(s, b.at, h, 16)) continue;
        if (!memcmp(h + 12, "alac", 4)) { SAY(o, PR_KIND, "Apple Lossless (ALAC)"); return; }
        if (!memcmp(h + 12, "drms", 4)) { SAY(o, PR_KIND, "A copy-protected song"); return; }
        if (!memcmp(h + 12, "mp4a", 4)) {
            if (mdat.cut) { uint32_t ms = o->ms ? o->ms : secs * 1000; int64_t whole; if (pre_get(s, mdat.at - 8, h, 8)) return; whole = be32(h); cut(o, whole > 8 ? (uint32_t)((uint64_t)ms * (uint64_t)(mdat.end - mdat.at) / (uint64_t)(whole - 8)) : 0, whole > 8 ? ms : 0); }
            return;
        }
        other = 1;
    }
    if (!s->bad) SAY(o, other ? PR_KIND : PR_DAMAGED, other ? "The file has no AAC sound" : "The file has no sound");
}

/* ---- FLAC ---- */
struct flac { uint32_t block, rate, ch, bits; uint64_t total; };
static int flac_frame(const uint8_t *h, int n, uint64_t *first, const struct flac *f)    /* the head of a frame: how many samples are in it, 0 = none */
{
    if (n < 6 || h[0] != 0xff || (h[1] & 0xfe) != 0xf8) return 0;
    uint32_t b = h[2] >> 4, r = h[2] & 15, c = h[3] >> 4, len = 0; int at = 4, more = 0; uint64_t v = h[4];
    if (!b || r == 15 || c > 10 || (h[3] & 1) || (h[3] >> 1 & 7) == 3 || (h[3] >> 1 & 7) == 7) return 0;
    if (v >= 0xfe) { if (v != 0xfe) return 0; more = 6; v = 0; } else if (v >= 0xc0) { while (h[4] << (more + 1) & 0x80) more++; v &= 0x3fu >> more; } else if (v >= 0x80) return 0;
    for (at = 5; more > 0; more--) { if (at >= n || (h[at] & 0xc0) != 0x80) return 0; v = v << 6 | (h[at++] & 63); }
    if (at + 5 > n) return 0;
    if (b == 1) len = 192; else if (b <= 5) len = 576u << (b - 2); else if (b == 6) len = h[at++] + 1u; else if (b == 7) { len = be16(h + at) + 1; at += 2; } else len = 256u << (b - 8);
    if (r == 12) at++; else if (r > 12) at += 2;
    uint8_t crc = 0;
    for (int i = 0; i < at; i++) { crc ^= h[i]; for (int k = 0; k < 8; k++) crc = (uint8_t)(crc & 0x80 ? crc << 1 ^ 7 : crc << 1); }
    if (crc != h[at]) return 0;
    *first = h[1] & 1 ? v : v * f->block;
    return (int)len;
}
/* The first frame from at on, in the next FLAC_FRAME bytes; or the last one. 1 = found: *end = the sample after it */
static int flac_find(struct pre_src *s, int64_t at, int last, const struct flac *f, uint64_t *end)
{
    uint8_t h[16]; uint64_t first; int found = 0;
    for (int64_t to = at + FLAC_FRAME; at < to && at + 6 <= s->size; at++) {
        if (pre_get(s, at, h, 1)) return 0;
        if (h[0] != 0xff) continue;
        int n = s->size - at < 16 ? (int)(s->size - at) : 16, len;
        if (pre_get(s, at, h, n)) return 0;
        if (!(len = flac_frame(h, n, &first, f)) || (f->total && first >= f->total)) continue;
        *end = first + (unsigned)len; found = 1;
        if (!last) break;
    }
    return found;
}
static void flac(struct pre_src *s, int64_t from, uint32_t secs, struct pre_sound *o)
{
    uint8_t h[18]; struct flac f; int64_t at; uint64_t end = 0;
    if (pre_get(s, from + 4, h, 4) || (h[0] & 0x7f) || pre_get(s, from + 8, h, 18)) { if (!s->bad) SAY(o, PR_DAMAGED, "The file header is incomplete"); return; }
    f.block = be16(h); f.rate = be32(h + 10) >> 12; f.ch = (h[12] >> 1 & 7) + 1u; f.bits = ((h[12] & 1u) << 4 | h[13] >> 4) + 1u; f.total = (uint64_t)(h[13] & 15) << 32 | be32(h + 14);
    if (!f.rate) { SAY(o, PR_DAMAGED, "The file header is incomplete"); return; }
    o->ms = (uint32_t)(f.total * 1000 / f.rate);
    at = from + 4;
    for (int k = 0; ; k++) {                     /* past the texts and covers */
        if (k == 2 * CHUNKS || pre_get(s, at, h, 4)) { if (!s->bad) { if (at >= s->size) cut(o, 0, 0); else SAY(o, PR_DAMAGED, "The file header is incomplete"); } return; }
        at += 4 + (int64_t)(be32(h) & 0xffffff);
        if (h[0] & 0x80) break;
    }
    if (at >= s->size) { cut(o, 0, o->ms); return; }
    if (!flac_find(s, at, 0, &f, &end)) { if (!s->bad) SAY(o, PR_DAMAGED, "The start has no sound data"); return; }
    if (s->size - at > 8 * FLAC_FRAME) for (int i = 1; i < 4; i++) {
        int64_t p = at + (s->size - at) / 4 * i;
        if (!flac_find(s, p, 0, &f, &end)) { if (!s->bad) hole(o, p, at, s->size, secs); return; }
    }
    if (!f.total || !flac_find(s, s->size - at > FLAC_FRAME ? s->size - FLAC_FRAME : at, 1, &f, &end)) { if (!s->bad && f.total) SAY(o, PR_DAMAGED, "The end has no sound data"); return; }
    if (end + f.rate < f.total) cut(o, (uint32_t)(end * 1000 / f.rate), o->ms);
}

void pre_audio(struct pre_src *s, uint32_t secs, int plays_flac, struct pre_sound *o)
{
    static const uint8_t WMA[4] = { 0x30, 0x26, 0xb2, 0x75 };
    uint8_t h[12]; int64_t at = 0;
    o->rule = PR_N; o->why[0] = 0; o->ms = 0;
    if (s->size <= 0) { SAY(o, PR_EMPTY, "0 bytes"); return; }
    if (pre_get(s, 0, h, 12)) { if (!s->bad) SAY(o, PR_DAMAGED, "The file has only %d bytes", (int)s->size); return; }
    for (int k = 0; k < 4 && !memcmp(h, "ID3", 3); k++) {        /* its texts and cover, before the music */
        at += 10 + ((int64_t)(h[6] & 127) << 21 | (h[7] & 127) << 14 | (h[8] & 127) << 7 | (h[9] & 127)) + (h[5] & 16 ? 10 : 0);
        if (pre_get(s, at, h, 12)) { if (!s->bad) SAY(o, PR_CUT, "The file ends before the sound starts"); return; }
    }
    if (!memcmp(h, "fLaC", 4)) { if (plays_flac) flac(s, at, secs, o); else SAY(o, PR_FLAC_OFF, "FLAC"); }
    else if (!at && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4)) wav(s, o);
    else if (!at && !memcmp(h, "FORM", 4) && !memcmp(h + 8, "AIF", 3)) aiff(s, h[11] == 'C', o);
    else if (!at && !memcmp(h + 4, "ftyp", 4)) m4a(s, secs, o);
    else if (!at && !memcmp(h, "OggS", 4)) SAY(o, PR_KIND, "OGG");
    else if (!at && !memcmp(h, WMA, 4)) SAY(o, PR_KIND, "WMA");
    else if (!at && !memcmp(h, "RF64", 4)) SAY(o, PR_KIND, "A long WAV (RF64)");
    else mpeg(s, at, secs, o);
}
