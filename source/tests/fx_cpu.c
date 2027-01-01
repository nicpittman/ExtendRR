/* fx_cpu.c -- workload for counting what the FX page's effects cost (run by tools/fx_cpu.sh under qemu).
 * Usage: fx_cpu <case>. Runs WARM blocks of 64 frames, then COUNT more; every block starts with block_mark().
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
#include <stdlib.h>
#include <string.h>
#include "../src/mods/beatx/fx_rack.h"
#include "../src/mods/beatx/fx_list.h"

enum { WARM = 100, COUNT = 40 };
__attribute__((noinline)) void block_mark(void) { __asm__ volatile("" ::: "memory"); }

static const struct fx_def *named(const char *s) { for (int i = 0; i < FX_LIST_N; i++) if (!strcmp(FX_LIST[i].name, s)) return &FX_LIST[i]; return NULL; }

int main(int argc, char **argv)
{
    const char *c = argc > 1 ? argv[1] : "off";
    static struct fx_rack r;
    float *mem = calloc(FXP_N * FX_MEM, sizeof *mem), b[128];
    if (!mem) return 2;
    fx_rack_init(&r, mem, FXP_N);
    struct fx_beat at = { 0, 126.f, 1, 1 };
    struct fx_want w = { NULL, 1, .8f, .75f, 1 }, kept = { NULL, 1, .8f, .5f, 1 };
    w.fx = named(c);
    if (!strcmp(c, "both")) { w.fx = named("NOISE UP"); kept.fx = named("SPACE"); }
    if (!strcmp(c, "change") || !strcmp(c, "way")) w.fx = named("SPACE");
    if (!strcmp(c, "pattern")) w.fx = named("TRANS GATE");
    unsigned seed = 1;
    for (int k = 0; k < WARM + COUNT; k++) {
        if (k >= WARM) {                                                 /* the moment itself is inside the counted blocks */
            if (!strcmp(c, "pattern")) { w.pick = k / 8 % 12 < 5 ? k / 8 % 12 : 5; w.speed = k / 8 % 6; }        /* every pattern, then MANUAL at every speed */
            if (!strcmp(c, "change")) w.fx = named("NOISE UP");
            if (!strcmp(c, "way")) fx_rack_way(&r, 1, 1, 0);
        }
        for (int i = 0; i < 128; i++) { seed = seed * 1664525u + 1013904223u; b[i] = (float)(seed >> 9) / 4194304.f - 1.f; }
        block_mark();
        fx_rack_set(&r, FXP_KEYS, FXC_DECK1, &w); fx_rack_set(&r, FXP_KEPT, kept.fx ? FXC_DECK1 : FXC_NONE, &kept);
        fx_rack_run(&r, FXC_DECK1, &at, 44100.f, b, 64);
        block_mark();
        at.beats += 126. / 60 / 44100 * 64;
    }
    free(mem);
    return b[3] > 1e9f;
}
