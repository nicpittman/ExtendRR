/* arc_keys.c -- ExtendRR: RR Arcade, borrowing the keys (see arc_keys.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_small.h"
#include <string.h>
#include "arc_keys.h"
#include "../../platform/input.h"

#define KEY_PLAY 0x4101u                  /* ch 1/2 */
#define KEY_CUE  0x4102u
#define AT_STEP  12                       /* a turn's event: steps since the last one (int32), speed (float), count (int32) */
#define AT_SPEED 16
#define AT_COUNT 20

static int button(unsigned id)            /* 0 .. 5, or -1 */
{
    return id == KEY_PLAY ? 0 : id == KEY_CUE ? 1 : id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4 ? (int)(id - RRP_KEY_PAD1) + 2 : -1;
}
static int turn(struct arc_deck_keys *d, int on, uint8_t *key, struct arc_took *t)
{
    int32_t count, step; uint32_t speed;
    memcpy(&count, key + AT_COUNT, 4); memcpy(&step, key + AT_STEP, 4); memcpy(&speed, key + AT_SPEED, 4);
    if (d->seen) step = (int16_t)(uint16_t)((uint32_t)count - d->last);
    /* it stands still: the only moment it changes hands */
    if (!d->moving) { if (on && !d->player_touch) d->wheel = 1; else if (!on && !d->touch) d->wheel = 0; }
    d->seen = 1; d->last = (uint16_t)count; d->moving = (speed & 0x7fffffffu) != 0;
    if (d->wheel) {
        d->taken = (uint16_t)(d->taken + step);
        if (on || d->moving || d->touch) { t->jog = (int16_t)step; return 1; }
        d->wheel = 0;                     /* at rest again: the player gets this event, its count where the player left it */
    }
    if (d->taken) { count = (uint16_t)((uint32_t)count - d->taken); memcpy(key + AT_COUNT, &count, 4); }
    return 0;
}
int arc_keys_event(struct arc_keys *k, int on, unsigned id, unsigned ch, unsigned op, uint8_t *key, struct arc_took *t)
{
    *t = (struct arc_took){ 0, 0, 0, 0 };
    if (ch < 1 || ch > 2) return 0;
    struct arc_deck_keys *d = &k->deck[ch - 1]; int b = button(id);
    t->player = (uint8_t)(ch - 1);
    if (id == RRP_KEY_JOG) return op == RRP_OP_TURN ? turn(d, on, key, t) : 0;
    if (id == RRP_KEY_JOGTOUCH) {
        if (op == RRP_OP_DOWN && !on) d->wheel = 0;      /* touched after the game: this is meant for the song */
        int mine = rrp_press(&d->touch, op, on);
        if (!mine) d->player_touch = op == RRP_OP_DOWN || op == RRP_OP_HOLD;
        if (mine) { t->bit = ARC_TOUCH; t->how = op == RRP_OP_DOWN; }
        return mine;
    }
    if (b < 0 || !rrp_press(&d->own[b], op, on)) return 0;
    if (op == RRP_OP_DOWN || op == RRP_OP_UP || op == RRP_OP_CANCEL) { t->bit = (uint8_t)(1 << b); t->how = op == RRP_OP_DOWN; }
    return 1;
}
int arc_keys_idle(const struct arc_keys *k)
{
    for (int i = 0; i < 2; i++) {
        const struct arc_deck_keys *d = &k->deck[i];
        if (d->touch || (d->wheel && d->moving)) return 0;
        for (int b = 0; b < 6; b++) if (d->own[b]) return 0;
    }
    return 1;
}
