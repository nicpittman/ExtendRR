/* dc_tint.c -- ExtendRR, decks 3 and 4: the colours of a song's waveform as the player's own screen has them. Pure.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player takes them for decks 1 and 2 from rekordbox's ANLZ0000.EXT: PWV5, 150 entries a second, and PWV4, the whole song in small. This is the
 * same way from there to the heights and colours it draws (abi/rr108.h, WV_*; read in its code, CODE), so a song looks alike on any of the four.
 *   PWV5, 2 bytes: red 3 bits, green 3, blue 3, height 5, 2 not used. Height x 3 / 2 rows, the colours as the highest bits of an RGB565.
 *   PWV4, 6 bytes: two heights for how white it is, a third, then red, green, blue. The highest of the three makes the outer height and is full light, the
 *   blue one the inner height; the outer colour has 3/4 of the light. Of the columns that share one of the 300 the highest is taken. A quiet song is made
 *   as high as a loud one.
 */
#include <stdlib.h>
#include <string.h>
#include "../../abi/rr108.h"
#include "dc_song.h"
#include "ui/layered_wave_source.h"            /* XZ Mods, build/xz */

enum { MOST = 40 };                              /* the player's own scale for the whole song; drawn as 4/5 of it */
struct bar { unsigned out, in, c[3]; };          /* heights, and the inner colour, 0 .. 255 */

static struct bar bar_of(const uint8_t *e)
{
    struct bar b = { 0, 0, { e[3], e[4], e[5] } }; unsigned top = e[3] > e[4] ? e[3] : e[4]; if (e[5] > top) top = e[5];
    if (!(e[0] | e[1] | e[2] | top)) return b;
    for (int i = 0; i < 3 && top; i++) b.c[i] = b.c[i] * 255 / top;
    b.out = top * MOST / 127; b.in = e[5] * MOST / 127u;
    if (b.out > MOST) b.out = MOST; else if (!b.out) b.out = 1;
    if (b.in > MOST) b.in = MOST; else if (!b.in) b.in = 1;
    return b;
}
static void ink(uint8_t *o, const unsigned c[3], unsigned share)
{
    const unsigned r = c[0] * share / 100, g = c[1] * share / 100, b = c[2] * share / 100, v = r >> 3 << 11 | g >> 2 << 5 | b >> 3; o[0] = (uint8_t)(v >> 8); o[1] = (uint8_t)v;
}
static int whole(const uint8_t *e, uint32_t n, uint8_t *o)
{
    struct bar b[WV_WHOLE_N]; unsigned most = 0;
    if (n < WV_WHOLE_N) return 0;
    for (uint32_t i = 0; i < WV_WHOLE_N; i++) {
        uint32_t at = (n * 10 * i / WV_WHOLE_N + 5) / 10, end = (n * 10 * (i + 1) / WV_WHOLE_N + 5) / 10;
        if (at >= n) at = n - 1;
        b[i] = bar_of(e + at * 6);
        while (++at < end && at < n) { const struct bar x = bar_of(e + at * 6); if (x.out > b[i].out) b[i] = x; }
        if (b[i].out > most) most = b[i].out;
        if (b[i].in > most) most = b[i].in;
    }
    if (!most) return 0;
    for (int i = 0; i < WV_WHOLE_N; i++, o += 6) {
        unsigned out = b[i].out * MOST / most * 4 / 5, in = b[i].in * MOST / most * 4 / 5;
        if (out > WV_WHOLE_TOP) out = WV_WHOLE_TOP; else if (!out) out = 1;
        o[0] = (uint8_t)out; o[1] = (uint8_t)(in < out ? in : out); ink(o + 2, b[i].c, 75); ink(o + 4, b[i].c, 100);
        if (!(o[2] | o[3] | o[4] | o[5]) && b[i].out <= 1) o[2] = o[3] = 0xff;          /* silence is a thin white line */
    }
    return 1;
}
uint8_t *dc_tint_read(const uint8_t *f, size_t n, uint32_t *count, int *small)
{
    size_t at; uint32_t c, w; uint8_t *o; *small = 0;
    if (xz_anlz_section(f, n, "PWV5", 2, &at, &c) || !c || !(o = malloc((size_t)c * 3 + WV_WHOLE_N * 6))) return NULL;
    for (uint32_t i = 0; i < c; i++) {
        const unsigned v = (unsigned)f[at + i * 2] << 8 | f[at + i * 2 + 1], h = (v >> 2 & 31) * 3 / 2, ink565 = v >> 13 << 13 | (v >> 10 & 7) << 8 | (v >> 7 & 7) << 2;
        o[i * 3] = (uint8_t)(h > WV_TOP ? WV_TOP : h); o[i * 3 + 1] = (uint8_t)(ink565 >> 8); o[i * 3 + 2] = (uint8_t)ink565;
    }
    if (!xz_anlz_section(f, n, "PWV4", 6, &at, &w)) *small = whole(f + at, w, o + (size_t)c * 3);
    *count = c;
    return o;
}
