/* launch_core.c -- ExtendRR: launch on the bar, when to start. See launch_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "launch_core.h"

static int64_t beat_us(uint32_t bpm_x100) { return 6000000000LL / bpm_x100; }
static int usable(const struct ln_sample *s) { return s->ok && s->playing && s->bar >= 1 && s->bar <= 4 && s->bpm_x100 >= 2000 && s->bpm_x100 <= 60000; }
static int64_t until(int64_t target, const struct ln_sample *s) { return (target - s->beat_q16) * beat_us(s->bpm_x100) / 65536; }

int ln_aim(struct ln_wait *w, const struct ln_sample *s, int lead_us)
{
    int moved = w->moved;
    if (!usable(s)) return -1;
    memset(w, 0, sizeof *w);
    w->lead_us = lead_us; w->moved = moved;
    int64_t beat = s->beat_q16 >> 16;                            /* the beat it is in; the next "one" is 5 - bar beats on */
    w->target = (beat + 5 - (int64_t)s->bar) * 65536;
    if (until(w->target, s) < lead_us + LN_MIN_US) w->target += 4 * 65536;
    w->last = s->beat_q16; w->seen_us = s->now_us;
    return 0;
}

int ln_step(struct ln_wait *w, const struct ln_sample *s, int64_t *left_us, int *beats)
{
    if (usable(s)) {
        int64_t by = s->beat_q16 - w->last, most = (s->now_us - w->seen_us) * 65536 / beat_us(s->bpm_x100) + 65536 / 4;
        if (by < -65536 / 8 || by > most) {                      /* it looped or jumped: its next bar from there */
            w->moved++;
            if (ln_aim(w, s, w->lead_us)) return LN_LOST;
        }
        w->last = s->beat_q16; w->seen_us = s->now_us;
        w->soon[w->n++ % LN_KEEP] = s->now_us + until(w->target, s);
    } else if ((s->ok && !s->playing) || s->now_us - w->seen_us > LN_BLIND_US) return LN_LOST;
    if (!w->n) { *left_us = LN_MIN_US; *beats = 4; return LN_WAIT; }
    int64_t at = w->soon[0];
    for (uint32_t i = 1; i < w->n && i < LN_KEEP; i++) if (w->soon[i] < at) at = w->soon[i];
    int64_t to_bar = w->target - w->last;
    *left_us = at - w->lead_us - s->now_us;
    *beats = to_bar <= 0 ? 1 : (int)((to_bar + 65535) / 65536);
    return *left_us <= 0 ? LN_GO : LN_WAIT;
}
