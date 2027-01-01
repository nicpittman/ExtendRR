/* sleep_touch.h -- ExtendRR: was that a hand? For Auto screen off (sleep.c). Pure, tests/host_sleep_test.c runs it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player tells every knob and fader whose raw value is another one than before, also by a single step and with nobody there. For its
 * own screen saver each of those is a key: one such step an hour, and its 100 minutes with a song loaded are never over. (One player, alone
 * for 10 hours of a night: not one step from 20 knobs and faders. The TEMPO sliders were not counted there.) Here a knob or fader counts
 * once it is SL_FAR away from where it stood when it last counted, and a jog wheel once it has turned SL_WHEEL steps in all
 * one way. Buttons, pads, the touch of a wheel and each step of the big knob always count.
 */
#ifndef XRR_SLEEP_TOUCH_H
#define XRR_SLEEP_TOUCH_H
#include "../../platform/input.h"

enum { SL_FAR = 8, SL_FAR_TEMPO = 128, SL_WHEEL = 3, SL_KNOBS = 64 };         /* of 1024 steps; the TEMPO slider has 16384 */
struct sl_touch { struct { unsigned who; int at; } k[SL_KNOBS]; int wheel[3]; };

/* any two numbers: what a key brings is the player's, and nobody promises that it is small */
static inline int sl_far(int a, int b, int far) { const long long d = (long long)a - b; return d >= far || d <= -far; }
/* one key event, v is the number at its byte 12. 1 = a hand. One thread */
static inline int sl_hand(struct sl_touch *t, unsigned id, unsigned ch, unsigned op, int v)
{
    if (id == 0x8001u) return 0;                 /* the player leaves it out as well (rr108.h) */
    if (op == RRP_OP_TURN && id == RRP_KEY_JOG) {
        int *w = &t->wheel[ch < 3 ? ch : 0];
        if (sl_far(v, 0, SL_WHEEL)) { *w = 0; return 1; }
        if (!sl_far(*w += v, 0, SL_WHEEL)) return 0;
        *w = 0; return 1;
    }
    if (op == RRP_OP_TURN) return v != 0;
    if (op != RRP_OP_ANALOG) return 1;
    const unsigned who = id | ch << 16; unsigned i = 0;
    while (i < SL_KNOBS && t->k[i].who && t->k[i].who != who) i++;
    if (i == SL_KNOBS) return 1;                 /* more of them than the player has: each step counts, as for the player */
    if (!t->k[i].who) { t->k[i].who = who; t->k[i].at = v; return 0; }        /* where it stood before is not known: a hand goes on turning */
    if (!sl_far(v, t->k[i].at, id == RRP_KEY_TEMPO ? SL_FAR_TEMPO : SL_FAR)) return 0;
    t->k[i].at = v; return 1;
}
#endif
