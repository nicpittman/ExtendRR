/* tempo_table.h -- ExtendRR: custom tempo ranges, the parts that need no player: reading the
 * setting, building the step table, the sync comparison. Used by tempo.c and its tests.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TEMPO_TABLE_H
#define XRR_TEMPO_TABLE_H
#include <stdint.h>

#define TT_ROWS 4                                /* the player's RANGE button has exactly 4 positions */
#define TT_MIN  1                                /* percent */
#define TT_MAX  100                              /* the player clamps the tempo to +-100 % itself */

/* one row as the player's Tempo code reads it (16 bytes) */
typedef struct { int32_t range, step; double inv; } tt_row;   /* percent, 0.01 %, 1 / step */
typedef struct {
    tt_row row[TT_ROWS];
    double lo[TT_ROWS], hi[TT_ROWS];             /* 1 - range, 1 + range as BPM factors */
} __attribute__((aligned(8))) tt_ranges;

enum { TT_OK = 0, TT_SYNTAX, TT_COUNT, TT_LIMIT, TT_ORDER };
static inline const char *tt_why(int r)
{
    switch (r) {
    case TT_COUNT: return "there must be exactly 4";
    case TT_LIMIT: return "each must be 1 to 100";
    case TT_ORDER: return "each must be larger than the one before";
    default:       return "only whole numbers with commas between them";
    }
}

/* "4,8,16,50" -> r[4]. Spaces around a number are fine, anything else is refused. The order matters:
 * SYNC and takeover look for "the next larger range" by counting rows up. */
static inline int tt_parse(const char *s, int r[TT_ROWS])
{
    int n = 0, v[TT_ROWS];
    for (;;) {
        int x = 0, digits = 0;
        while (*s == ' ') s++;
        for (; *s >= '0' && *s <= '9'; s++, digits++) if (x <= TT_MAX) x = x * 10 + (*s - '0');
        while (*s == ' ') s++;
        if (!digits || (*s && *s != ',')) return TT_SYNTAX;
        if (n == TT_ROWS) return TT_COUNT;
        if (x < TT_MIN || x > TT_MAX) return TT_LIMIT;
        if (n && x <= v[n - 1]) return TT_ORDER;
        v[n++] = x;
        if (!*s) break;
        s++;
    }
    if (n != TT_ROWS) return TT_COUNT;
    for (int i = 0; i < TT_ROWS; i++) r[i] = v[i];
    return TT_OK;
}

/* One range of the DJ's own among r: it takes the place of the nearest one, of two as near the larger. The four stay
 * rising, as nothing lies between the two. */
static inline void tt_own(int r[TT_ROWS], int own)
{
    int k = 0;
    for (int i = 1; i < TT_ROWS; i++) if ((r[i] > own ? r[i] - own : own - r[i]) <= (r[k] > own ? r[k] - own : own - r[k])) k = i;
    r[k] = own;
}

/* Tempo step in 0.01 % for a range: the finest of 1, 2, 5, 10, 20, 50 that gives at most 320 steps
 * from the slider's centre to its end. 320 is what the player's own +-16 row asks of the slider,
 * so no row is finer than it can be. Gives the player's own steps for 6, 10, 16 and 100. All six
 * divide 100, so the slider's end is exactly the range. */
static inline int tt_step(int range)
{
    static const int S[] = { 1, 2, 5, 10, 20, 50 };
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) if (range * 100 <= 320 * S[i]) return S[i];
    return 50;
}

static inline void tt_build(tt_ranges *t, const int r[TT_ROWS])
{
    for (int i = 0; i < TT_ROWS; i++) {
        t->row[i].range = r[i];
        t->row[i].step = tt_step(r[i]);
        t->row[i].inv = 1.0 / t->row[i].step;    /* nearest double, as the player's 0.5, 0.2, 0.02 */
        t->lo[i] = (100 - r[i]) / 100.0;         /* nearest double, as the player's 0.94, 1.06, ... */
        t->hi[i] = (100 + r[i]) / 100.0;
    }
}

/* BpmSync::compareBpm for these rows: 4, 3, 2, 1 = the master's BPM is within row 0, 1, 2, 3 of
 * the track's own BPM, 0 = in none of them. */
static inline int tt_compare(const tt_ranges *t, double track, double master)
{
    for (int i = 0; i < TT_ROWS; i++)
        if (!(t->lo[i] * track > master) && t->hi[i] * track >= master) return TT_ROWS - i;
    return 0;
}

/* The player's UI names the four rows 6, 10, 16, 100 (also in the saved settings). -1: none of them. */
static inline int tt_row_of(int label) { return label == 6 ? 0 : label == 10 ? 1 : label == 16 ? 2 : label == 100 ? 3 : -1; }

#endif
