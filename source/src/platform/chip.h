/* chip.h -- ExtendRR platform: the player's graphics chip (its 2D part, i.MX6) does one job for us: it copies the finished picture to the screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The only caller is display.c, which owns the plane. A view that wants it asks display.h (rrp_fb1_far). Setting: graphics_chip.
 *
 *   chip_lib.c     finds the library in the running player, and makes sure that it is the one we have read
 *   chip_screen.c  THE ONE PLACE where an address on the screen comes from: rows of our own plane, or none
 *   chip.c         the one thread that asks, its deadline, the proof before the first picture, the setting, the log lines CHIP_
 *
 * THE DOUBLE. One picture in the chip's memory, laid out as the plane: 800 x 480, 16 bit, no gap between two rows. It has no cache: write it
 * front to back, and do not read it (all of it takes 9 to 11 ms, MEASURED). The only order that ever writes on the screen is
 * "these rows of the double, to the same place on the plane".
 *
 * THE LATE ORDER. The library cannot take an order back, and its wait has no end. An order without an answer may still be carried out, at any time.
 * So from the deadline on rrp_chip_owes() says 1, and display.c writes everything into the double first and then on the plane. Whenever
 * the order lands, it writes what the plane shows at that moment: never an older picture. The chip is not asked again until power off.
 */
#ifndef RRP_CHIP_H
#define RRP_CHIP_H
#include <stddef.h>
#include <stdint.h>
#include "chip_lib.h"

#define CHIP_W 800
#define CHIP_H 480
#define CHIP_DOTS (CHIP_W * CHIP_H)
#define CHIP_BEGIN_MS 15                     /* so long for our own thread to begin. Else the processor draws this one: nothing is on its way */
#define CHIP_WAIT_MS 40                      /* the deadline, a picture lasts 50. As a rule 1.2 ms (MEASURED), and a cover of the player's may be before us */

/* ---- chip_screen.c: our plane as the kernel reports it. Numbers in, numbers out, any thread ---- */
struct rrp_chip_screen {                     /* read anew for each picture, never kept (display.c) */
    uint32_t at, bytes, line;                /* smem_start, smem_len, line_length: bytes */
    uint32_t w, h, all_w, all_h, x, y, bits, nonstd;         /* xres, yres, the two virtual ones, xoffset, yoffset */
    uint32_t red, green, blue;               /* offset x 256 + length; all three 0 = the driver says nothing */
};
const char *rrp_chip_screen_no(const struct rrp_chip_screen *s);            /* NULL = the one kind of plane that we give to the chip. Else why not */
int  rrp_chip_screen_same(const struct rrp_chip_screen *a, const struct rrp_chip_screen *b);
struct g2d_surface rrp_chip_rows(uint32_t at, int from, int to);            /* rows from .. to - 1 of a picture as the double, which begins at this address of the chip's */
/* The last look, right before the library is called: does every dot of o lie in these bytes? 1 = yes. at: the chip's address of the first one */
int  rrp_chip_inside(const struct g2d_surface *o, uint32_t at, uint32_t bytes);

/* ---- chip.c ---- */
/* The double, NULL = not now: the setting is off, it is not ready yet (the first call starts it, 20 to 100 ms), or the chip is off until power off.
 * The view's thread. Its owner gives it back when his picture goes; it is freed once nothing may still use it, or never */
uint16_t *rrp_chip_double(void);
void rrp_chip_double_back(void);
enum { CHIP_DONE, CHIP_NO, CHIP_LATE };      /* NO: nothing more will be written. LATE: it may still be, see above */
/* Rows from .. to - 1 of the double onto the plane. The caller holds the plane's lock; returns after CHIP_WAIT_MS at the latest */
int  rrp_chip_copy(const struct rrp_chip_screen *s, int from, int to);
/* Before the first copy, and whenever the plane has changed: does the chip see on it what the processor sees there (fb)? It only reads the plane, and writes in
 * the double. 1 = proved, 0 = not with this picture (hardly anything on it), or not now, -1 = no, and never. As above */
int  rrp_chip_prove(const struct rrp_chip_screen *s, const uint16_t *fb);
void rrp_chip_count(int by_chip, uint32_t own_us);                          /* for the log: a whole picture of the view, and what it took of its thread's own time */
uint32_t rrp_chip_own_us(void);              /* the calling thread's own time so far; only differences count */
#endif
