/* fake_g2d_arm.S -- ExtendRR bench: the doors of fake_g2d.c, each where the player's library has it and with its first two words
 * (src/abi/rr108.h, G2D_CODE): a push and a move that change nothing of the caller's. Behind them the push is taken back. Its own code:
 * nothing of the player's library is in here. build.sh puts it at 0x1800.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
    .syntax unified
    .arm
    .text
    .macro DOOR at first second back to
    .org \at - 0x1800
    .word \first, \second, \back
    b \to
    .endm
    DOOR 0x19ec 0xe92d45f0 0xe3a04000 0xe8bd45f0 fake_open
    DOOR 0x1dd0 0xe92d4070 0xe2504000 0xe8bd4070 fake_make_current
    DOOR 0x1eac 0xe92d4ff0 0xe2504000 0xe8bd4ff0 fake_clear
    DOOR 0x2688 0xe92d4ff0 0xe2505000 0xe8bd4ff0 fake_blit
    DOOR 0x4168 0xe92d4030 0xe3a03001 0xe8bd4030 fake_finish
    DOOR 0x4260 0xe92d4038 0xe2504000 0xe8bd4038 fake_close
    DOOR 0x42ec 0xe92d4030 0xe3500000 0xe8bd4030 fake_cache_op
    DOOR 0x4414 0xe92d40f0 0xe3a0c001 0xe8bd40f0 fake_alloc
    DOOR 0x4590 0xe92d4070 0xe2505000 0xe8bd4070 fake_free
    .org 0x5000 - 0x1800
    .section .note.GNU-stack,"",%progbits
