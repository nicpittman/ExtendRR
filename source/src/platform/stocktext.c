/* stocktext.c -- ExtendRR platform: the player's words and blues, ready to take (see stocktext.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stddef.h>
#include "../abi/rr108.h"
#include "stocktext.h"

#define X(WHAT, NUMBER, AT, CHARS, SUM, HOW) { STX_##WHAT, HOW, NUMBER, CHARS, AT, SUM }
#define STX_ENTRY(...) X(__VA_ARGS__),
const struct stx stx_list[] = { STX_LIST(STX_ENTRY) };
#undef X
enum { N = sizeof stx_list / sizeof *stx_list };
const int stx_n = N;
#define STX_SIZE(WHAT, NUMBER, AT, CHARS, SUM, HOW) + CHARS + 1
char stx_pool[1 STX_LIST(STX_SIZE)];
const unsigned stx_room = sizeof stx_pool;
uint16_t stx_where[N];

const char *rrp_stock_words(int what, int number)
{
    for (int i = 0; i < N; i++) if (stx_list[i].number == number && stx_list[i].what == what) return stx_where[i] ? stx_pool + stx_where[i] : NULL;
    return NULL;
}

/* Ours: a dark blue to a pale one, in even steps */
uint16_t rrp_stock_blue[3][8] = {
    { 0x0a12, 0x0af6, 0x0bda, 0x0cdf, 0x3d7f, 0x6e1f, 0x9ebf, 0xcf5f },
    { 0x0a4f, 0x0af1, 0x0b93, 0x0c36, 0x2c76, 0x54d7, 0x7d37, 0xa598 },
    { 0x1314, 0x13d6, 0x14ba, 0x159e, 0x45fe, 0x767f, 0xa6ff, 0xd77f },
};
