/* xd_cues.c -- ExtendRR, extra decks: a song's hot cues and saved loops out of rekordbox's analysis file. See xd_hop.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The layout is the published one (Deep Symmetry's analysis of the rekordbox export). ANLZ0000.EXT has all eight in PCO2 tags (20
 * bytes, then PCP2 entries: +12 which hot cue, 0 = a memory cue, +16 1 = a cue, 2 = a loop, +20 ms, +24 the loop's end), as phrases.c
 * reads their names. The older PCOB tags of ANLZ0000.DAT (24 bytes, then PCPT entries: +12, +28, +32, +36) have A, B and C.
 * The caller has made sure that the file is this song's. It is somebody else's data: nothing outside of n is read, a tag that does
 * not fit ends it, and an entry that makes no sense is left out.
 */
#include "xd_int.h"

static uint32_t be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
#define DAY (24u * 3600000u)
static int32_t frames(uint32_t ms) { return (int32_t)(((uint64_t)ms * XD_RATE + 500) / 1000 & 0x7fffffff); }       /* a day is 3.8e9 frames: only what passes HALF_DAY comes here */
#define HALF_DAY (DAY / 2)
static int entries(const uint8_t *t, uint32_t len, int two, struct xd_cue *c)
{
    uint32_t at = be(t + 4), least = two ? 28 : 40; int n = 0;
    if (at < (two ? 20u : 24u) || at > len) return 0;
    while (len - at >= least) {
        const uint8_t *e = t + at; uint32_t size = be(e + 8), hot = be(e + 12), ms = be(e + (two ? 20 : 32)), end = be(e + (two ? 24 : 36));
        if (memcmp(e, two ? "PCP2" : "PCPT", 4) || size < least || size > len - at) break;
        at += size;
        if (hot < 1 || hot > XD_CUES || ms >= HALF_DAY || c[hot - 1].set) continue;
        struct xd_cue *q = &c[hot - 1]; int loop = e[two ? 16 : 28] == 2 && end > ms && end < HALF_DAY;
        *q = (struct xd_cue){ .at = frames(ms), .end = loop ? frames(end) : 0, .set = 1 }; n++;
        if (two && size >= 44) { uint32_t text = be(e + 40); if (text <= size - 44 && size - 44 - text >= 4) memcpy(q->rgb, e + 44 + text + 1, 3); }
    }
    return n;
}
int xd_cues_read(const uint8_t *f, uint32_t n, struct xd_cue c[XD_CUES])
{
    int have = 0;
    memset(c, 0, XD_CUES * sizeof *c);
    if (n < 12 || memcmp(f, "PMAI", 4)) return 0;
    for (int two = 1; two >= 0; two--)           /* the older tags only add what the newer ones do not have */
        for (uint32_t at = be(f + 4), k = 0; at >= 12 && at <= n && n - at >= 24 && k < 64; k++) {
            uint32_t head = be(f + at + 4), all = be(f + at + 8);
            if (head < 12 || all < head || all > n - at) break;
            if (!memcmp(f + at, two ? "PCO2" : "PCOB", 4)) have += entries(f + at, all, two, c);
            at += all;
        }
    return have;
}
