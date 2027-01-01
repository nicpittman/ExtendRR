/* asleep_keys.h -- ExtendRR asleep: when do both SHIFT keys wake it? No player, no clock, no call in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The gesture is the one that switches all mods off and on, by the same rule (src/mods/menu/bothshift_rule.h): both held for half a second and
 * nothing else touched meanwhile. One thing is different: there it acts while they are still held, here it waits until BOTH are let go. The
 * watcher has no thread of its own, only the key thread, and ExtendRR never sees a release without its press then. */
#ifndef EXTENDRR_ASLEEP_KEYS_H
#define EXTENDRR_ASLEEP_KEYS_H
#include <stdint.h>
#include "../mods/menu/bothshift_rule.h"

struct asleep_keys { volatile int side[3]; int spoilt, counts, enough; uint32_t since; };

/* Does the next word need the time? Only on a SHIFT, and while both are held */
static inline int asleep_clock(const struct asleep_keys *k, unsigned id) { return id == RRP_KEY_SHIFT || k->counts; }
/* One word of one key. 1 = that was it: they were held long enough, and the last one has just been let go */
static inline int asleep_key(struct asleep_keys *k, unsigned id, unsigned ch, unsigned op, uint32_t now)
{
    if (k->counts && now - k->since >= BOTH_HOLD_MS) k->enough = 1;      /* all mods would be off by now: what comes after does not matter */
    const int c = both_counts(k->side, &k->spoilt, id, ch, op);
    if (c && !k->counts) k->since = now;
    k->counts = c;
    if (!k->enough || k->side[1] || k->side[2]) return 0;
    k->enough = 0;
    return 1;
}
#endif
