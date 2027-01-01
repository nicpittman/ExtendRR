/* kart_gear.c -- ExtendRR: RR Arcade, RACERR: four gears, and who changes them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The kart changes by itself, always. PAD 4 and PAD 3 do it by hand, and a hand can be better: up in the green gives a
 * push, down after a slip or from the grass gives the pull back at once, where the kart itself takes half a second.
 * Up too early, and it is weak for a while.
 */
#define FK_SMALL
#include "kart.h"

/* thousandths of full speed: from where to where each gear pulls. The green is the last tenth of it */
static const int16_t FROM[KA_GEARS + 1] = { 0, 0, 210, 430, 660 }, TO[KA_GEARS + 1] = { 0, 300, 540, 790, 1000 };
#define GREEN 90                          /* so much below the end of a gear */
#define SLEEPY 500                        /* ms the kart waits before it goes down */
#define BY_HAND 1300                      /* ms it leaves a gear alone that a hand has chosen */
#define PUSH 90                           /* ms of boost: it pulls three times as hard for so long */

static int32_t share(const struct ka_kart *k, int32_t base) { return k->v * 10 / (base / 100 + 1); }
int32_t ka_revs(const struct ka_kart *k, int32_t base)
{
    int g = k->gear ? k->gear : 1; return fk_clamp((share(k, base) - FROM[g]) * 1000 / (TO[g] - FROM[g]), 0, 1100);
}
int ka_green(const struct ka_kart *k, int32_t base) { return k->gear && k->gear < KA_GEARS && share(k, base) >= TO[k->gear] - GREEN; }
int32_t ka_gears(struct ka_kart *k, int up, int down, int32_t base)
{
    int32_t v = share(k, base); int hand = 0;
    if (!k->gear) k->gear = 1;
    k->gear_t = (int16_t)fk_clamp(k->gear_t + ARC_STEP_MS, 0, 30000);
    if (up && k->gear < KA_GEARS) {
        if (ka_green(k, base) && k->spin <= 0 && k->slow <= 0) { if (k->boost < PUSH) k->boost = PUSH; k->say = KS_SHIFT; k->say_t = 0; }
        k->gear++; hand = 1;
    } else if (down && k->gear > 1 && v < TO[k->gear - 1]) { k->gear--; hand = 1; }      /* never so far down that the engine would hold the kart back */
    if (hand) { k->gear_t = 0; k->by_hand = 1; }
    if (k->gear_t > BY_HAND) k->by_hand = 0;
    if (k->gear < KA_GEARS && v >= TO[k->gear]) { k->gear++; k->gear_t = 0; k->by_hand = 0; }
    if (v >= FROM[k->gear] || k->gear == 1) { k->low_t = 0; return 100; }
    k->low_t = (int16_t)(k->low_t + ARC_STEP_MS);
    if (!k->by_hand && k->low_t >= SLEEPY) { while (k->gear > 1 && v < FROM[k->gear]) k->gear--; k->gear_t = 0; k->low_t = 0; return 100; }
    return 45;
}
