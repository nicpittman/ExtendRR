/* host_dcrun_clock.h -- ExtendRR tests: the clock of host_dcrun_test.c, which begins again as the player's does.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the player xd_us() has 32 bits and begins again 35.8 minutes after power-on. Here too, some seconds after the start of
 * the test, so whoever keeps or compares it instead of xd_clock() is found on every computer. */
#define T_WRAP 2147483648LL
static int64_t t_mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
static int64_t t_from;
static void clock_before(int ms) { __atomic_store_n(&t_from, T_WRAP - (int64_t)ms * 1000 - t_mono(), __ATOMIC_SEQ_CST); }
int64_t xd_clock(void) { return t_mono() + __atomic_load_n(&t_from, __ATOMIC_SEQ_CST); }
long xd_us(void) { return (long)(int32_t)(uint32_t)xd_clock(); }
static void later(long ms) { __atomic_add_fetch(&t_from, (int64_t)ms * 1000, __ATOMIC_SEQ_CST); }     /* for everybody at once */
long xrr_now_ms(void) { return (long)(xd_clock() / 1000); }
