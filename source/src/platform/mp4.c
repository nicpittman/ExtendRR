/* mp4.c -- ExtendRR platform: where the AAC frames of an .m4a or .mp4 song are. See mp4.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An MP4 file is boxes in boxes: a length, four letters, what is in it. The sound track's stbl box has the lengths of all frames (stsz),
 * how many frames each piece of the file holds (stsc), and where the pieces begin (stco). Each of the three is gone through once, from
 * its beginning to its end, one after the other: Preview reads the file in small pieces from a slow stick.
 */
#include <string.h>
#include <sys/mman.h>
#include "mp4.h"

struct in { uint32_t size; mp4_get get; void *who; int wait; };
struct box { uint32_t at, end; };                /* what is in it */
enum { BOXES = 200, TRACKS = 16, FRAMES_MOST = 4000000 };      /* 25 hours */

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static const uint8_t *bytes(struct in *i, uint32_t at, uint32_t want, uint32_t end)       /* they have to lie before `end`, or there are none */
{
    if (end > i->size || at > end || want > end - at) return NULL;
    const uint8_t *p = i->get(i->who, at, want);
    if (!p) i->wait = 1;
    return p;
}
/* The nth box of that name between two places: 1 = found */
static int find(struct in *i, struct box in, const char *name, int nth, struct box *out)
{
    for (int k = 0; k < BOXES && in.at < in.end; k++) {
        const uint8_t *p = bytes(i, in.at, 8, in.end); uint32_t len, head = 8;
        if (!p) return 0;
        const int is = !memcmp(p + 4, name, 4);
        len = be32(p);
        if (len == 1) {                                                    /* its length has 64 bits */
            if (!(p = bytes(i, in.at + 8, 8, in.end)) || be32(p)) return 0;
            len = be32(p + 4); head = 16;
        } else if (!len) len = in.end - in.at;                             /* as far as it goes */
        if (len < head || len > in.end - in.at) return 0;
        if (is && !nth--) { *out = (struct box){ in.at + head, in.at + len }; return 1; }
        in.at += len;
    }
    return 0;
}
static int path(struct in *i, struct box in, const char *const *names, struct box *out)
{
    for (; *names; names++) { if (!find(i, in, *names, 0, out)) return 0; in = *out; }
    return 1;
}
/* A descriptor of the esds box: a tag, its length in one to four bytes. The place goes on to what is in it */
static int tag(struct in *i, struct box *b, int want)
{
    const uint8_t *p = bytes(i, b->at, 1, b->end); uint32_t len = 0;
    if (!p || p[0] != want) return 0;
    b->at++;
    for (int k = 0; k < 4; k++) {
        if (!(p = bytes(i, b->at++, 1, b->end))) return 0;
        len = len << 7 | (p[0] & 127);
        if (!(p[0] & 128)) { if (len > b->end - b->at) return 0; b->end = b->at + len; return 1; }
    }
    return 0;
}
/* The decoder's own two bytes: AAC-LC, the rate, the channels, 1024 to a frame */
static int config(struct in *i, struct box b, struct mp4_song *s)
{
    const uint8_t *p;
    b.at += 4;
    if (!tag(i, &b, 3) || !(p = bytes(i, b.at, 3, b.end))) return 0;
    const int more = p[2]; b.at += 3;
    if (more & 0x80) b.at += 2;
    if (more & 0x40) { if (!(p = bytes(i, b.at, 1, b.end))) return 0; b.at += 1u + p[0]; }
    if (more & 0x20) b.at += 2;
    if (!tag(i, &b, 4) || !(p = bytes(i, b.at, 13, b.end)) || (p[0] != 0x40 && p[0] != 0x67)) return 0;
    b.at += 13;
    if (!tag(i, &b, 5) || !(p = bytes(i, b.at, 2, b.end))) return 0;
    const int kind = p[0] >> 3, rate = (p[0] & 7) << 1 | p[1] >> 7, ch = p[1] >> 3 & 15, shorter = p[1] >> 2 & 1;
    if (kind != 2 || (rate != 3 && rate != 4) || (ch != 1 && ch != 2) || shorter) return 0;
    s->rate = rate == 3 ? 48000 : 44100; s->ch = ch;
    return 1;
}
static int is_aac(struct in *i, struct box stbl, struct mp4_song *s)
{
    struct box b, e; const uint8_t *p;
    if (!find(i, stbl, "stsd", 0, &b)) return 0;
    b.at += 8;                                   /* what all have in common, and how many there are */
    if (!find(i, b, "mp4a", 0, &e) || !(p = bytes(i, e.at, 28, e.end))) return 0;
    const int version = p[8] << 8 | p[9];        /* QuickTime's own have more numbers here */
    e.at += version == 1 ? 44 : version == 2 ? 64 : 28;
    if (find(i, e, "esds", 0, &b)) return config(i, b, s);
    return !i->wait && find(i, e, "wave", 0, &b) && find(i, b, "esds", 0, &e) && config(i, e, s);
}

static int lengths(struct in *i, struct box b, struct mp4_song *s)
{
    const uint8_t *p = bytes(i, b.at, 12, b.end);
    if (!p) return 0;
    const uint32_t all = be32(p + 4), n = be32(p + 8);
    b.at += 12;
    if (!n || n > FRAMES_MOST || n > i->size / (all ? all : 4) || (!all && n > (b.end - b.at) / 4)) return 0;
    void *m = mmap(NULL, n * sizeof *s->f, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) return -1;
    s->f = m; s->room = n * sizeof *s->f; s->n = n;
    for (uint32_t k = 0; k < n; k++) {
        if (!all && !(p = bytes(i, b.at + 4 * k, 4, b.end))) return 0;
        s->f[k].len = all ? all : be32(p);
    }
    return 1;
}
/* f[].at is the number of the piece the frame is in, for now. A song has fewer frames than the table says if the pieces hold fewer */
static int pieces(struct in *i, struct box b, uint32_t there, struct mp4_song *s)
{
    const uint8_t *p = bytes(i, b.at, 8, b.end); uint32_t k = 0;
    if (!p) return 0;
    const uint32_t rows = be32(p + 4);
    b.at += 8;
    if (!rows || rows > (b.end - b.at) / 12) return 0;
    for (uint32_t r = 0; r < rows && k < s->n; r++) {
        const int last = r + 1 == rows;
        if (!(p = bytes(i, b.at + 12 * r, last ? 8 : 16, b.end))) return 0;
        const uint32_t first = be32(p), each = be32(p + 4), next = last ? there + 1 : be32(p + 12);
        if (!first || !each || next < first || next > there + 1) return 0;
        for (uint32_t c = first; c < next && k < s->n; c++) for (uint32_t j = 0; j < each && k < s->n; j++) s->f[k++].at = c - 1;
    }
    s->n = k;
    return k > 0;
}
static int places(struct in *i, struct box b, int wide, struct mp4_song *s)
{
    uint32_t piece = UINT32_MAX, at = 0, k = 0; const uint8_t *p;
    for (; k < s->n; k++) {
        struct mp4_frame *f = &s->f[k];
        if (f->at != piece) {
            piece = f->at;
            if (!(p = bytes(i, b.at + 8 + piece * (wide ? 8u : 4u), wide ? 8 : 4, b.end))) return 0;
            if (wide && be32(p)) break;
            at = be32(p + (wide ? 4 : 0));
        }
        if (at > i->size || f->len > i->size - at) break;                  /* the file was cut off: as far as it goes */
        f->at = at; at += f->len;
    }
    s->n = k;
    return k > 0;
}

int mp4_open(struct mp4_song *s, uint32_t size, mp4_get get, void *who)
{
    static const char *const STBL[] = { "mdia", "minf", "stbl", NULL };
    struct in i = { size, get, who, 0 }; struct box moov, trak, stbl, len, in, at; const uint8_t *p; int rc = 0, wide = 0;
    memset(s, 0, sizeof *s);
    if (!find(&i, (struct box){ 0, size }, "moov", 0, &moov)) return i.wait ? MP4_WAIT : MP4_OTHER;
    for (int t = 0; t < TRACKS && !i.wait && find(&i, moov, "trak", t, &trak); t++) {
        if (!path(&i, trak, STBL, &stbl) || !is_aac(&i, stbl, s)) continue;
        if (!find(&i, stbl, "stsz", 0, &len) || !find(&i, stbl, "stsc", 0, &in)) break;
        if (!find(&i, stbl, "stco", 0, &at)) { if (i.wait || !find(&i, stbl, "co64", 0, &at)) break; wide = 1; }
        if (!(p = bytes(&i, at.at, 8, at.end))) break;
        const uint32_t there = be32(p + 4);
        if (!there || there > (at.end - at.at - 8) / (wide ? 8 : 4)) break;
        if ((rc = lengths(&i, len, s)) > 0) rc = pieces(&i, in, there, s) && places(&i, at, wide, s);
        break;
    }
    if (rc > 0) return MP4_OK;
    mp4_close(s);
    return i.wait ? MP4_WAIT : rc < 0 ? MP4_NO_MEMORY : MP4_OTHER;
}
void mp4_close(struct mp4_song *s)
{
    if (s->f) munmap(s->f, s->room);
    memset(s, 0, sizeof *s);
}
