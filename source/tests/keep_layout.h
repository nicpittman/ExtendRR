/* keep_layout.h -- ExtendRR bench: how the player leaves a loaded song behind, for the tests that play the player themselves.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * NOT from src/abi/rr108.h, and on purpose not the same names: a test that fills the player's objects with our own numbers cannot see that one
 * of them is wrong. These are what the player's own load leaves there, seen in the running program: `keepreal.sh TREE layout` loads a song
 * with it and compares. Whoever changes a number here runs that. */
#ifndef KEEP_LAYOUT_H
#define KEEP_LAYOUT_H
#define KL_PAGE_VT     0x3a7778u                 /* PageBufferedInputStream */
#define KL_LOCAL_VT    0x3a7698u                 /* LocalInputStream */
#define KL_PAGE_SOURCE 0x58
#define KL_PAGE_TRACK  0x68                      /* its copy of the engine's track info: the path first, then */
#define KL_TRACK_NODE  0x318                     /* u8, 0 = this player */
#define KL_TRACK_KIND  0x319                     /* u8, the stick: 2 = USB1, 3 = USB2 */
#define KL_TRACK_LIST  0x31a                     /* u8, 1 = from the library */
#define KL_TRACK_ID    0x31c                     /* u32 */
#define KL_TRACK_FROM  0x320                     /* s32, 0 = a file */
#endif
