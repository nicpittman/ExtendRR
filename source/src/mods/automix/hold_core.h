/* hold_core.h -- ExtendRR: keep one mixer control of the player at its value while the hand moves the real one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No address and no clock in here, so the tests run it as it is (tests/host_hold_test.c).
 * PASS  the player gets every movement (nothing of ours in between)
 * HELD  the movement is only noted, the player keeps its value
 * WAIT  released: still noted only, until the hand meets the value the player holds; then PASS
 * BACK  given up: the audio thread moves the player's value to the hand's in small steps through the player's own
 *       setter, then PASS
 * TOUCH given up while nobody has a hand on it (All mods off, our thread stopped, whoever borrowed it is gone): the
 *       player keeps its value, so nothing changes in the sound. The first movement makes it BACK: from there it goes
 *       to the hand, sliding. A control that did nothing until it met its value would seem broken: no picture says so then
 * Threads: hold_event the player's key thread; hold_start, hold_release, hold_drop one thread of ours; hold_tick audio. */
#ifndef HOLD_CORE_H
#define HOLD_CORE_H
enum { HOLD_PASS, HOLD_HELD, HOLD_WAIT, HOLD_BACK, HOLD_TOUCH };
#define HOLD_NEAR  0.003f                        /* "the same place": 3 of 1023 steps, under one step of the EQ and TRIM tables */
#define HOLD_STIR  0.015f                        /* a control wavers by itself: less than that is no hand */
#define HOLD_LEASE (2 * 44100)                   /* samples without a sign of life */
#define HOLD_SPEED (1.0f / 44100)                /* the way back: the whole travel in one second */
#define HOLD_UNSEEN 0x7fc00000u                  /* hand: no movement seen yet, so it is where the player has it */
typedef struct { unsigned state, hand, held, from; } hold_ctl;           /* float bits: the hand; what the player has; where the hand was when it became TOUCH */
static inline unsigned hold_bits(float v) { union { float f; unsigned u; } x = { .f = v }; return x.u; }
static inline float hold_val(unsigned u) { union { unsigned u; float f; } x = { .u = u }; return x.f; }
#define H_GET(p) __atomic_load_n(&(p), __ATOMIC_SEQ_CST)
#define H_PUT(p, v) __atomic_store_n(&(p), (v), __ATOMIC_SEQ_CST)
static inline int hold_cas(hold_ctl *c, unsigned from, unsigned to) { return __atomic_compare_exchange_n(&c->state, &from, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }

/* a movement: 1 = the player gets it. was = the hand's place before it. */
static inline int hold_event(hold_ctl *c, float v)
{
    float was = hold_val(H_GET(c->hand)); H_PUT(c->hand, hold_bits(v));                  /* first the hand, then the state: see hold_tick */
    unsigned s = H_GET(c->state);
    if (s == HOLD_PASS) return 1;
    if (s == HOLD_TOUCH) { float by = v - hold_val(H_GET(c->from)); if (by > HOLD_STIR || by < -HOLD_STIR) hold_cas(c, HOLD_TOUCH, HOLD_BACK); return 0; }
    if (s != HOLD_WAIT) return 0;
    float h = hold_val(H_GET(c->held)), d = v - h;
    int met = (d <= HOLD_NEAR && d >= -HOLD_NEAR) || (was < h && v > h) || (was > h && v < h);
    return met && hold_cas(c, HOLD_WAIT, HOLD_PASS);
}
static inline void hold_start(hold_ctl *c, float now)                    /* now = what the player holds */
{
    unsigned none = HOLD_UNSEEN;
    __atomic_compare_exchange_n(&c->hand, &none, hold_bits(now), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    if (hold_cas(c, HOLD_PASS, HOLD_HELD)) { H_PUT(c->held, hold_bits(now)); return; }
    hold_cas(c, HOLD_WAIT, HOLD_HELD); hold_cas(c, HOLD_BACK, HOLD_HELD); hold_cas(c, HOLD_TOUCH, HOLD_HELD);
}
static inline void hold_release(hold_ctl *c, float now)                  /* now = what the player holds */
{
    if (H_GET(c->state) != HOLD_HELD) return;
    H_PUT(c->held, hold_bits(now)); float d = hold_val(H_GET(c->hand)) - now;
    hold_cas(c, HOLD_HELD, d <= HOLD_NEAR && d >= -HOLD_NEAR ? HOLD_BACK : HOLD_WAIT);     /* BACK: at once there, and a movement right now is not lost */
}
static inline void hold_drop(hold_ctl *c) { if (!hold_cas(c, HOLD_HELD, HOLD_BACK) && !hold_cas(c, HOLD_WAIT, HOLD_BACK)) hold_cas(c, HOLD_TOUCH, HOLD_BACK); }
static inline void hold_ease(hold_ctl *c, float now)                     /* now = what the player holds */
{
    unsigned s = H_GET(c->state), h = H_GET(c->hand); float d = hold_val(h) - now;
    if (s != HOLD_HELD && s != HOLD_WAIT) return;
    H_PUT(c->from, h);
    hold_cas(c, s, d <= HOLD_NEAR && d >= -HOLD_NEAR ? HOLD_BACK : HOLD_TOUCH);
}
/* the audio thread, before the player's block of n samples; now = what the player holds. 1 = set *to. */
static inline int hold_tick(hold_ctl *c, float now, int n, float *to)
{
    if (H_GET(c->state) != HOLD_BACK) return 0;
    float h = hold_val(H_GET(c->hand)), step = HOLD_SPEED * (float)n, d = h - now;
    if (hold_bits(now) == hold_bits(h)) {
        /* There, since the block before: nothing is written after the state says PASS, so a movement that goes to the
         * player is never overwritten. One that saw BACK is not lost: it wrote the hand before it read the state, we
         * write the state before we read the hand again, so at least one of the two sees the other. */
        if (hold_cas(c, HOLD_BACK, HOLD_PASS) && H_GET(c->hand) != hold_bits(h)) hold_cas(c, HOLD_PASS, HOLD_BACK);
        return 0;
    }
    *to = d > step ? now + step : d < -step ? now - step : h;
    return 1;
}
#endif
