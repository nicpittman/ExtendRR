/* gro_clock.c -- ExtendRR: the groovebox: where in the song's beats this block is. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No clock of its own to drift: in every block the song's position is looked up on its grid, and ours is pulled there. So tempo,
 * nudges and bends are followed by themselves. A song that jumps by whole 16ths (loops, beat jumps) does not take the rhythm with
 * it: it goes on, and
 *   the beat is off after the jump, and stays so for most of a beat: ours goes there at once;
 *   only the bar is off: ours takes the song's bar at a bar's end, once the song went on for a bar without a jump.
 * A song that stops, crawls, races or goes backwards does not run. Sound thread: plain sums.
 */
#include <string.h>
#include "gro_int.h"

#define LOOK  32                          /* blocks, 46 ms: with Master Tempo the position goes in small jumps */
#define PULL  50                          /* blocks to take most of a difference away: 72 ms */
#define JUMP  1500                        /* samples in one block: from here on a jump and not a hand on the jog wheel */

void gro_clock_stop(struct gro_clock *c) { memset(c, 0, sizeof *c); }
static int64_t nearest(int64_t x, int64_t unit)
{
    int64_t y = x + unit / 2, m = y % unit;
    return y - (m < 0 ? m + unit : m);
}
/* the song's own movement: 1 = as a song that plays */
static int moves(struct gro_clock *c, int32_t pos, int32_t want)
{
    int32_t by = c->n ? pos - c->last : want, *old = &c->d[c->n / 2 % 16];
    if (by < -JUMP || by > JUMP) by = want; else if (by < 0) by = 0;
    if (c->n % 2 == 0) { c->sum -= *old; *old = 0; }                  /* pairs of blocks: 16 places for 32 */
    *old += by; c->sum += by; c->last = pos; c->n++;
    if (c->n == 1u << 30) c->n = LOOK;
    int64_t all = (int64_t)want * (LOOK - (c->n & 1));
    return c->n >= LOOK && (int64_t)c->sum * 10 >= all * 4 && c->sum * (int64_t)10 <= all * 18;
}
int gro_clock_block(struct gro_clock *c, const struct gro_line *l, int32_t pos, int plays, int64_t *q, int64_t *dq)
{
    if (!l->ok || !plays || l->speed <= 0 || l->qpf <= 0) { gro_clock_stop(c); return 0; }
    int32_t want = (int32_t)((int64_t)GRO_BLOCK * l->speed >> 16);
    int64_t is = l->q + ((int64_t)pos - l->late - l->pos) * l->qpf - l->one * GRO_BEAT, on = ((int64_t)GRO_BLOCK * l->speed * l->qpf) >> 16;
    if (!moves(c, pos, want < 1 ? 1 : want)) { c->runs = c->good = 0; return 0; }
    if (!c->runs) { if (++c->good < LOOK / 4) return 0; c->runs = 1; c->q = is; c->r = 0; c->since = 0; }
    int64_t off = is - c->q, r = nearest(off, GRO_STEP), pull = (off - r) / PULL;
    if (r != c->r) { c->r = r; c->since = 0; } else if (c->since < 1u << 30) c->since++;
    if (r) {
        int64_t went = (int64_t)c->since * on, beat = r - nearest(r, GRO_BEAT), bar = c->q % (4 * GRO_BEAT);
        if (beat && went > GRO_BEAT * 4 / 5) { c->q += beat; c->r -= beat; }
        else if (went > 4 * GRO_BEAT && bar >= 0 && bar < 2 * on) { c->q += r; c->r = 0; }
    }
    if (pull > on / 2) pull = on / 2;
    if (pull < -on / 2) pull = -on / 2;
    *q = c->q; *dq = on + pull; c->q += *dq;
    return 1;
}
