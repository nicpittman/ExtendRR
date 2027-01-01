/* visual_bytes.c -- the visualiser's cost in memory: how many bytes a picture moves in and out of the small, fast memory.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Counting instructions flatters a picture that reads and writes a lot: on the player memory is slow. Here the compiler
 * calls a function for every load and store of the renderer (clang, -fsanitize-coverage), and a model of two caches says
 * which of them leave the processor: 32 KB, 4 ways, and behind it 256 KB, 8 ways, lines of 32 bytes. Neither the player's
 * own work beside it nor reading ahead is in it: for comparing pictures with one another, not for times. tools/visual_bytes.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#undef memcpy
#undef memset
#include "visual_demo.h"
#include "../src/ask/visual_draw.h"

struct cache { int sets, ways; uint64_t in, out; struct { uint32_t tag; uint32_t used; uint8_t dirty; } line[1024][8]; } g_l1 = { .sets = 256, .ways = 4 }, g_l2 = { .sets = 1024, .ways = 8 };
static uint32_t g_clock; static uint64_t g_loads, g_stores; static int g_on;
static int touch(struct cache *c, uint32_t line, int write, uint32_t *gone)          /* 1 = it was not there; gone: a changed line that had to leave, or 0 */
{
    int s = (int)(line % (uint32_t)c->sets), old = 0; *gone = 0; g_clock++;
    for (int w = 0; w < c->ways; w++) { if (c->line[s][w].tag == line) { c->line[s][w].used = g_clock; c->line[s][w].dirty |= (uint8_t)write; return 0; } if (c->line[s][w].used < c->line[s][old].used) old = w; }
    if (c->line[s][old].dirty) { *gone = c->line[s][old].tag; c->out += 32; }
    c->line[s][old].tag = line; c->line[s][old].used = g_clock; c->line[s][old].dirty = (uint8_t)write; c->in += 32; return 1;
}
static void at(const void *p, size_t n, int write)
{
    if (!g_on) return;
    for (uintptr_t a = (uintptr_t)p >> 5, e = ((uintptr_t)p + (n ? n - 1 : 0)) >> 5; a <= e; a++) {
        uint32_t gone, away; if (touch(&g_l1, (uint32_t)a, write, &gone)) touch(&g_l2, (uint32_t)a, 0, &away);
        if (gone) touch(&g_l2, gone, 1, &away);
    }
    *(write ? &g_stores : &g_loads) += n;
}
void *count_memcpy(void *to, const void *from, size_t n) { at(from, n, 0); at(to, n, 1); return memcpy(to, from, n); }
void *count_memset(void *to, int v, size_t n) { at(to, n, 1); return memset(to, v, n); }
#define CB(n) void __sanitizer_cov_load##n(void *p) { at(p, n, 0); } void __sanitizer_cov_store##n(void *p) { at(p, n, 1); }
CB(1) CB(2) CB(4) CB(8) CB(16)
void __sanitizer_cov_trace_pc_guard(uint32_t *g) { (void)g; }
void __sanitizer_cov_trace_pc_guard_init(uint32_t *a, uint32_t *b) { (void)a; (void)b; }

static struct demo g_t[2]; static struct vis_canvas g_c;
int main(void)
{
    dm_both(g_t); printf("%-12s %28s   %28s\n", "", "one deck: past 32 KB, 256 KB", "two decks: past 32 KB, 256 KB");
    for (int s = 1; s <= VIS_IDLE; s++) {
        printf("%-12s", vis_scene_name(s));
        for (int mix = 0; mix < (s == VIS_IDLE ? 1 : 2); mix++) {
            enum { N = 20 }; vis_reset(&g_c); g_on = 0; g_loads = g_stores = 0;
            for (int i = 0; i <= 100 + N; i++) {
                double at = (44.0 * 240 / 124 + 1 + i * 0.05) * DEMO_HZ, other = at - 32.0 * 240 / 124 * DEMO_HZ; struct vis_state v; memset(&v, 0, sizeof v);
                dm_deck(&v.deck[0], &g_t[0], at, s != VIS_IDLE, 1, 1); dm_deck(&v.deck[1], &g_t[1], other, mix, 2, 1); v.now_ms = 1000u + (uint32_t)i * 50u; v.scene = (uint8_t)(s == VIS_IDLE ? 0 : s); v.seed = 5;
                if (i == 100) g_on = 1;                       /* this one fills the caches */
                if (i == 101) g_l1.in = g_l1.out = g_l2.in = g_l2.out = 0;
                vis_draw(&v, &g_c);
            }
            printf("   %8.2f MB  %8.2f MB       ", (double)(g_l1.in + g_l1.out) / N / 1e6, (double)(g_l2.in + g_l2.out) / N / 1e6);
        }
        printf("\n");
    }
    return 0;
}
