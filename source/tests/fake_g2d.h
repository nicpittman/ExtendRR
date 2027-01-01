/* fake_g2d.h -- ExtendRR tests: a stand-in for the library of the player's graphics chip (src/mods/gfxtest), for the host test and, as
 * a file with the player's name, for the bench. It does the work with the processor and can be told to go wrong. It says NOTHING about how
 * fast the chip is.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef FAKE_G2D_H
#define FAKE_G2D_H
enum { FG_WORKS, FG_NO_MEMORY, FG_WRONG, FG_SLOW, FG_HANGS, FG_HANGS_COVERS, FG_SPILLS, FG_NOT_OPEN, FG_REFUSES, FG_LATE, FG_HALF, FG_NO_END };
/* FG_HANGS_COVERS: only the second handle. FG_LATE: as FG_HANGS, and the copy itself lands only when it is let go; FG_HALF: its second half. FG_NO_END: the wait says no, and the copy lands when it is let go */
struct fake_g2d {
    _Atomic int how, after;                     /* after: so many waits go well first */
    _Atomic int let_go;                         /* 1 = what hangs comes back after all */
    _Atomic int calls, opens, closes, allocs, frees, held, most;                /* held, most: bytes */
    _Atomic int foreign;                        /* a handle used by a thread that did not open it */
    _Atomic int hung, later;                    /* waits that hang; calls that came after one did */
    _Atomic int landed;                         /* late copies that were made after all */
    _Atomic int outside;                        /* pictures that do not lie in their memory */
};
extern struct fake_g2d fake_g2d;
void fake_g2d_plane(unsigned at, unsigned bytes, void *mem);      /* one more piece of memory that the chip reaches: the screen */
#endif
