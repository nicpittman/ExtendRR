/* arcade_gfx_test.c -- ExtendRR: RR Arcade, the drawing kit: any numbers at all, and NEON draws what plain C draws.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Prints a number for each picture of random shapes: tests/arcade_test.sh arm compares those of a build with -DARC_PLAIN.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_int.h"

static uint32_t g_r = 1;
static float f(float lo, float hi) { static const float ODD[] = { NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 0, -0.f, 1e-30f, 70000, -70000 }; if (!(arc_rand(&g_r) % 60)) return ODD[arc_rand(&g_r) % 10]; return lo + (hi - lo) * (float)(arc_rand(&g_r) >> 8) / 16777216; }
static int n(int lo, int hi) { return lo + (int)(arc_rand(&g_r) % (uint32_t)(hi - lo + 1)); }
static void paint(struct arc_canvas *c, int arg) { arc_disc(c, 10, 9, 8, (uint32_t)arg * 7919u, 255); arc_line(c, 0, 0, 20, 18, 2, 0xffffff, 200); arc_glow(c, 10, 9, 9, 9, 0xff8000, 90); }
static void shape(struct arc_canvas *c)
{
    float p[2 * ARC_POLY_MAX + 8]; int k = n(-1, ARC_POLY_MAX), a = n(-20, 300); uint32_t col = arc_rand(&g_r); float x = f(-60, 460), y = f(-60, 300);
    for (int i = 0; i < 2 * ARC_POLY_MAX + 8; i++) p[i] = f(-40, 440);
    switch (n(0, 23)) {
    case 0: arc_rect(c, x, y, f(-5, 90), f(-5, 90), col, a); break; case 1: arc_round(c, x, y, f(0, 90), f(0, 60), f(0, 20), col, a); break; case 2: arc_disc(c, x, y, f(0, 40), col, a); break;
    case 3: arc_oval(c, x, y, f(0, 60), f(0, 30), col, a); break; case 4: arc_ring(c, x, y, f(0, 50), f(0, 8), col, a); break; case 5: arc_hoop(c, x, y, f(0, 60), f(0, 30), f(0, 5), col, a); break;
    case 6: arc_arc(c, x, y, f(0, 50), f(0, 8), f(-2, 2), f(-2, 3), col, a); break; case 7: arc_line(c, x, y, f(0, 400), f(0, 240), f(0, 9), col, a); break; case 8: arc_poly(c, p, k > 12 ? k % 9 : k, col, a); break;
    case 9: arc_ribbon(c, p, n(-1, 70), f(0, 9), f(0, 9), col, a); break; case 10: case 11: arc_disc(c, x, y, f(0, 30), col, a); break;
    case 12: arc_card(c, x, y, f(0, 90), f(0, 70), f(0, 9), col, ~col, a); break; case 13: arc_glow(c, x, y, f(0, 120), f(0, 90), col, a); break; case 14: arc_shadow(c, x, y, f(0, 80), f(0, 60), col, a); break;
    case 15: arc_neon(c, x, y, f(0, 400), f(0, 240), f(0, 4), f(0, 7), col, a); break; case 16: arc_put(c, arc_sprite(c, (uint32_t)n(0, 5), 20, 18, paint, n(1, 5)), x, y, a, n(0, 3)); break;
    case 17: case 18: arc_put_zoom(c, arc_sprite(c, (uint32_t)n(0, 5), 20, 18, paint, n(1, 5)), x, y, f(0, 9), a, n(0, 3)); break; case 19: arc_text(c, x, y, n(-1, 6), n(0, 2), "Night Ferry \xc3\xa9 178", col, a); break;
    case 20: arc_word(c, x, y, f(0, 60), n(0, 2), "ABC 0123: GO!", col, a, f(-.3f, .3f)); break; case 21: arc_clip(c, x, y, f(0, 300), f(0, 200)); break; case 22: arc_unclip(c); break;
    default: arc_poly(c, p, 3, col, a);
    }
}
int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 300; size_t bytes = arc_canvas_bytes(); uint8_t *mem = malloc(bytes); struct arc_canvas *c = (struct arc_canvas *)(void *)mem;
    memset(mem, 0xa5, bytes); arc_canvas_clear(c);
    for (int i = 0; i < rounds; i++) {
        g_r = (uint32_t)i * 7919u + 3; if (i % 50 == 0) arc_canvas_clear(c);
        arc_canvas_begin(c, i & 1); arc_ground(c, arc_rand(&g_r), arc_rand(&g_r)); for (int k = 0; k < 30; k++) shape(c);
        arc_canvas_end(c);
        uint32_t h = 1; const uint16_t *px = arc_canvas_px(c); for (int k = 0; k < ARC_PX_W * ARC_PX_H; k++) h = (h ^ px[k]) * 16777619u;
        printf("%08x%c", h, i % 8 == 7 ? '\n' : ' ');
    }
    printf("\nPASS G1 %d pictures of any numbers\n", rounds);
    free(mem);
    return 0;
}
