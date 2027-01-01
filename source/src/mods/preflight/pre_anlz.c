/* pre_anlz.c -- ExtendRR: Set Preflight, what rekordbox wrote about a song: the beat grid and the cues.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ANLZ0000.DAT and .EXT: "PMAI", the length of that head, then tags: four letters, the length of the tag's head, its whole length,
 * all numbers big-endian. Read here:
 *   PQTZ  the grid: how many beats at +20, then 8 bytes for each: which of the four, BPM x 100, when (ms).
 *   PCOB  cues and loops: how many at +18, then a PCPT for each: hot cue at +12 (0 = memory), kind at +28 (2 = loop), ms +32, end +36.
 *   PCO2  the same, newer: how many at +16, then a PCP2 for each: hot cue +12, kind +16, ms +20, end +24.
 */
#include <string.h>
#include "preflight.h"

#define TAGS     64
#define CUES     256                             /* of one tag; the player keeps far fewer */
#define BEATS    400000u
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }

void pre_src_new(struct pre_src *s, int64_t size, int (*block)(void *, int64_t, uint8_t *, int), void *u)
{
    s->size = size; s->block = block; s->u = u; s->bad = 0; s->have = -1; s->got = 0;
}
int pre_get(struct pre_src *s, int64_t at, void *b, int n)
{
    uint8_t *o = b;
    if (at < 0 || n < 0 || at > s->size - n) return -1;
    while (n > 0) {
        int64_t base = at - at % PRE_BLOCK; int in = (int)(at - base), k;
        if (s->bad) return -1;
        if (s->have != base) {
            int want = s->size - base < PRE_BLOCK ? (int)(s->size - base) : PRE_BLOCK;
            s->have = -1;
            if (s->block(s->u, base, s->buf, want)) { s->bad = 1; return -1; }
            s->have = base; s->got = want;
        }
        k = s->got - in < n ? s->got - in : n;
        memcpy(o, s->buf + in, (size_t)k);
        o += k; at += k; n -= k;
    }
    return 0;
}

static void cue(struct pre_marks *o, uint32_t hot, int loop, uint32_t ms, uint32_t end)
{
    if (hot > 8 || ms == 0xffffffffu) return;
    if (!o->cues++ || ms > o->last.ms) o->last = (struct pre_cue){ ms, (uint8_t)hot, (uint8_t)loop };
    if (loop && end != 0xffffffffu && end > o->last_loop.ms) o->last_loop = (struct pre_cue){ end, (uint8_t)hot, 1 };
}
static int cues(struct pre_src *s, int64_t at, uint32_t head, uint32_t len, int newer, struct pre_marks *o)      /* -1 = not as it should be */
{
    uint8_t h[40]; uint32_t n, pos = head;
    if (head < 20 || pre_get(s, at, h, 20)) return -1;
    n = be16(h + (newer ? 16 : 18));
    for (uint32_t i = 0; i < n && i < CUES; i++) {
        uint32_t least = newer ? 28 : 40, size;
        if (pos > len || len - pos < least || pre_get(s, at + pos, h, (int)least) || memcmp(h, newer ? "PCP2" : "PCPT", 4) || (size = be32(h + 8)) < least || size > len - pos) return -1;
        if (newer) cue(o, be32(h + 12), h[16] == 2, be32(h + 20), be32(h + 24));
        else cue(o, be32(h + 12), h[28] == 2, be32(h + 32), be32(h + 36));
        pos += size;
    }
    return 0;
}
static int grid(struct pre_src *s, int64_t at, uint32_t head, uint32_t len, struct pre_marks *o)
{
    uint8_t h[24], e[8]; uint32_t n;
    if (head < 24 || pre_get(s, at, h, 24)) return -1;
    n = be32(h + 20);
    if (n > (len - head) / 8 || n > BEATS) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (pre_get(s, at + head + 8 * (int64_t)i, e, 8)) return -1;
        uint32_t bpm = be16(e + 2);
        if (!i || bpm < o->lo) o->lo = bpm;
        if (!i || bpm > o->hi) o->hi = bpm;
    }
    o->beats = n;
    return 0;
}
void pre_anlz(struct pre_src *s, struct pre_marks *o)
{
    uint8_t h[12]; int64_t at;
    if (pre_get(s, 0, h, 12) || memcmp(h, "PMAI", 4) || (at = be32(h + 4)) < 12) { o->bad = 1; return; }
    for (int k = 0; k < TAGS && at + 12 <= s->size; k++) {
        uint32_t head, len;
        if (pre_get(s, at, h, 12)) { o->bad = 1; return; }
        head = be32(h + 4); len = be32(h + 8);
        if (head < 12 || len < head || len > s->size - at) { o->bad = 1; return; }       /* the file is cut off, or no longer what it was */
        if (!memcmp(h, "PQTZ", 4)) o->bad |= grid(s, at, head, len, o) != 0;
        else if (!memcmp(h, "PCOB", 4)) o->bad |= cues(s, at, head, len, 0, o) != 0;
        else if (!memcmp(h, "PCO2", 4)) o->bad |= cues(s, at, head, len, 1, o) != 0;
        if (o->bad) return;
        at += len;
    }
}
