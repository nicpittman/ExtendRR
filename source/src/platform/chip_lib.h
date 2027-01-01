/* chip_lib.h -- ExtendRR platform: the player's library for its graphics chip (libg2d.so.0.8), as the player has it loaded.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For the thread that asks the chip (chip.c) and for the test of it (mods/gfxtest). Words and places of the functions: G2D_CODE in abi/rr108.h.
 * A handle belongs to the thread that opened it, and finish() waits without an end. So: never on a thread that anybody waits for.
 */
#ifndef RRP_CHIP_LIB_H
#define RRP_CHIP_LIB_H
#include <stddef.h>
#include <stdint.h>

/* stride, width, height: in dots, not in bytes */
struct g2d_surface { int32_t format; int32_t planes[3]; int32_t left, top, right, bottom, stride, width, height, blend, alpha, colour, turn; };
struct g2d_buf { void *handle, *at; int32_t chip, size; };                  /* chip: its address there. On a 64-bit computer (host tests) only the names count */
_Static_assert(sizeof(struct g2d_surface) == 60, "as the library has it");
enum { G2D_565 = 0, G2D_RGBA = 1 };          /* RGBA: bytes R G B A, as the player has its covers */
struct rrp_chip_lib {
    int  (*open)(void **handle);
    int  (*close)(void *handle);
    int  (*make_current)(void *handle, int part);
    int  (*blit)(void *handle, struct g2d_surface *from, struct g2d_surface *to);
    int  (*finish)(void *handle);
    struct g2d_buf *(*alloc)(int bytes, int cached);
    int  (*free)(struct g2d_buf *b);
    int  (*clear)(void *handle, struct g2d_surface *where);
    int  (*cache_op)(struct g2d_buf *b, int what);
};
int rrp_chip_lib(struct rrp_chip_lib *o, char *why, size_t n);              /* 0 = found, and every function is the one we know. Else why, in words */
uint32_t rrp_chip_mapped(const char *name, int end, uint32_t *to);          /* where a file of that name begins in the player's memory, 0 = nowhere. end: the name ends there */
#endif
