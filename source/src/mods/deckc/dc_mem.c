/* dc_mem.c -- ExtendRR, deck 3: a song's memory cues out of rekordbox's analysis file. Pure.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The same tags as the hot cues (../decks/xd_cues.c, where the layout is), the entries whose number of a hot cue is 0. The caller has made sure
 * that the file is this song's. Nothing outside of n is read, a tag that does not fit ends it.
 */
#include <string.h>
#include "dc_song.h"

static uint32_t be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int put(int32_t *at, int have, int most, int32_t v)       /* in the order of the song, each place once */
{
    int i = have;
    while (i > 0 && at[i - 1] > v) i--;
    if ((i > 0 && at[i - 1] == v) || have >= most) return have;
    memmove(at + i + 1, at + i, (size_t)(have - i) * sizeof *at); at[i] = v;
    return have + 1;
}
int dc_mem_read(const uint8_t *f, uint32_t n, int32_t *at, int most)
{
    int have = 0;
    if (n < 12 || memcmp(f, "PMAI", 4)) return 0;
    for (int two = 1; two >= 0 && !have; two--) {
        uint32_t t = be(f + 4), least = two ? 28 : 40, first = two ? 20 : 24;
        for (int k = 0; t >= 12 && t <= n && n - t >= 24 && k < 64; k++) {
            uint32_t head = be(f + t + 4), all = be(f + t + 8), e = head;
            if (head < 12 || all < head || all > n - t) break;
            if (!memcmp(f + t, two ? "PCO2" : "PCOB", 4) && head >= first) while (all - e >= least) {
                const uint8_t *q = f + t + e; uint32_t size = be(q + 8), ms = be(q + (two ? 20 : 32));
                if (memcmp(q, two ? "PCP2" : "PCPT", 4) || size < least || size > all - e) break;
                if (!be(q + 12) && ms < 12u * 3600000u) have = put(at, have, most, (int32_t)(((uint64_t)ms * 44100 + 500) / 1000));
                e += size;
            }
            t += all;
        }
    }
    return have;
}
