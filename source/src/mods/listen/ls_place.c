/* ls_place.c -- ExtendRR, LISTEN: where in the song to begin, and 8 bars on or back. See ls_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rekordbox's analysis lies in two files beside the song: the beats in the .DAT, its phrases in the .EXT. Of both only the heads and the
 * one part that is wanted are read, some 10 KB. With them it begins on the first beat of the first chorus (rekordbox calls a drop that
 * too); without phrases at two fifths of the song, on a beat that is a multiple of 8 bars; without beats just there.
 */
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../phrases/phrases.h"
#include "ls_int.h"

#define PARTS   40                               /* a file has about ten */
#define PART_MOST 262144u                        /* 32000 beats */
#define BEATS_8 32                               /* 8 bars */
#define END_MS  8000u                            /* never closer to the song's end */
#define NEAR    2                                /* beats: so soon after a place, back goes to the one before it */
#define be32(p) ls_be(p, 4)

#pragma weak phr_decode                          /* a build without the phrases */

/* The part `name` of that file, for free(); NULL = none, or not now */
static uint8_t *part(const char *path, const char *name, uint32_t *len, int (*may)(void))
{
    uint8_t h[12], *t = NULL;
    const int fd = may() ? open(path, O_RDONLY) : -1;
    if (fd < 0) return NULL;
    if (pread(fd, h, 12, 0) == 12 && !memcmp(h, "PMAI", 4)) {
        uint32_t at = be32(h + 4);
        for (int k = 0; k < PARTS && at >= 12 && at < 0x7fffffffu && pread(fd, h, 12, (off_t)at) == 12; k++) {
            const uint32_t all = be32(h + 8);
            if (all < 12 || all > 0x1000000u) break;
            if (memcmp(h, name, 4)) { at += all; continue; }
            if (all <= PART_MOST && may() && (t = malloc(all)) && pread(fd, t, all, (off_t)at) != (ssize_t)all) { free(t); t = NULL; }
            *len = all;
            break;
        }
    }
    close(fd);
    return t;
}
static void beats(struct ls_place *p, const uint8_t *t, uint32_t len)
{
    const uint32_t head = be32(t + 4), n = len >= 24 ? be32(t + 20) : 0; uint32_t last = 0;
    if (head < 24 || head > len || n < 2 || n > (len - head) / 8 || !(p->beat = malloc(n * sizeof *p->beat))) return;
    const int32_t by = (int16_t)ls_be(t + 18, 2);                                    /* what GRID ADJUST moved them by: the player adds it on decks 1 and 2 */
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = t + head + 8 * i; const uint32_t bar = ls_be(e, 2), ms = be32(e + 4);
        if (ms > 0x1fff0000u || (i && ms <= last)) { free(p->beat); p->beat = NULL; return; }                       /* time does not go back: damaged */
        const int32_t at = (int32_t)ms + by; last = ms;
        p->beat[i] = (uint32_t)(at < 0 ? 0 : at) << 3 | (bar <= 4 ? bar : 0);        /* one before the start stays, at 0: the phrases count the beats */
    }
    p->n = n;
}
static void chorus(struct ls_place *p, const uint8_t *t, uint32_t len)
{
    const char *why; const unsigned room = len / 24;
    struct xrr_phrases *o = malloc(sizeof *o + room * sizeof o->p[0]);
    if (o && !phr_decode(t, len, p->n, o, room, &why))
        for (unsigned i = 0; i < o->n && !p->chorus; i++) if (o->p[i].kind == PHR_CHORUS && o->p[i].beat < p->n) { p->from = o->p[i].beat; p->chorus = 1; }
    free(o);
}
void ls_place_read(struct ls_place *p, const char *dat, int (*may)(void))
{
    char ext[1024]; uint32_t len = 0; const size_t l = strlen(dat); uint8_t *t;
    if (l < 5 || l >= sizeof ext) return;
    if ((t = part(dat, "PQTZ", &len, may))) beats(p, t, len);
    free(t);
    if (!p->n || !phr_decode) return;
    memcpy(ext, dat, l + 1); memcpy(ext + l - 3, "EXT", 3);
    if ((t = part(ext, "PSSI", &len, may))) chorus(p, t, len);
    free(t);
}
void ls_place_free(struct ls_place *p) { free(p->beat); p->beat = NULL; p->n = 0; }

static uint32_t beat_ms(const struct ls_place *p, uint32_t i) { return p->beat[i] >> 3; }
static uint32_t beat_at(const struct ls_place *p, uint32_t ms)   /* the last one at or before it */
{
    uint32_t lo = 0, hi = p->n;
    while (hi - lo > 1) { const uint32_t m = (lo + hi) / 2; if (beat_ms(p, m) <= ms) lo = m; else hi = m; }
    return lo;
}
static uint32_t inside(const struct ls_place *p, uint32_t ms) { const uint32_t last = p->ms > END_MS ? p->ms - END_MS : 0; return ms > last ? last : ms; }

uint32_t ls_place_start(struct ls_place *p)
{
    const uint32_t want = (uint32_t)((uint64_t)p->ms * 2 / 5);
    if (p->chorus && beat_ms(p, p->from) < p->ms - p->ms / 8) return inside(p, beat_ms(p, p->from));
    p->chorus = 0;
    if (!p->n) return inside(p, want);
    uint32_t one = 0;
    while (one < 4 && one < p->n && (p->beat[one] & 7) != 1) one++;
    if (one == 4 || one == p->n) one = 0;
    const uint32_t at = beat_at(p, want);
    p->from = at <= one ? one : one + (at - one + BEATS_8 / 2) / BEATS_8 * BEATS_8;
    if (p->from >= p->n) p->from = at;
    return inside(p, beat_ms(p, p->from));
}
/* n > 0: the n-th place of 8 bars from here on. n < 0: back to the beginning of these 8 bars, or of the ones before. Counted from where it began */
uint32_t ls_place_step(const struct ls_place *p, uint32_t at, int n)
{
    if (!n) return at;
    if (!p->n) {
        const int64_t to = (int64_t)at + (int64_t)n * (p->ms / 20);
        return to < 0 ? 0 : inside(p, (uint32_t)to);
    }
    const int32_t on = (int32_t)beat_at(p, at + 20) - (int32_t)p->from;                /* 20 ms: a place may be a little less than its beat */
    int32_t k = on >= 0 ? on / BEATS_8 : -((-on + BEATS_8 - 1) / BEATS_8);
    k += n > 0 ? n : on - k * BEATS_8 > NEAR ? n + 1 : n;
    int32_t to = (int32_t)p->from + k * BEATS_8;
    if (to < 0) to = 0;
    if (to >= (int32_t)p->n) to = (int32_t)p->n - 1;
    return inside(p, beat_ms(p, (uint32_t)to));
}
