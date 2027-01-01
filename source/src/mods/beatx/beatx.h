/* beatx.h -- ExtendRR: public interface of the extra Beat FX module (src/mods/beatx).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_BEATX_H
#define XRR_BEATX_H
#include <stddef.h>
#include <stdint.h>

/* 0 none, 1 Backspin, 2 Rev Roll, 3 the song passes (only the FX page sets that). <0 = n/a. */
enum { XRR_BEATX_BACKSPIN = 1, XRR_BEATX_REVROLL, XRR_BEATX_THROUGH, XRR_BEATX_WAITS = 0x100 };
int   xrr_beatx_info(int *x);
int   xrr_beatx_set(int x);
const char *xrr_beatx_name(int x);

/* For the FX page (fx_play.c; what each is: the head of beatx.c). ready: once, its memory is there from then on and the last seconds
 * are kept all the time; -1 = no extra Beat FX here. memory: bytes. page: x while the player stands on TRANS, 0 = none; name: what
 * CDJ View calls 3. way: x now, on any type, until FX is switched on the next time; ms: how long a spin takes */
int      xrr_beatx_ready(void);
unsigned xrr_beatx_memory(void);
void     xrr_beatx_page(int x, const char *name);
void     xrr_beatx_way(int x, unsigned ms);       /* | XRR_BEATX_WAITS: FX is OFF and goes on in a moment, it begins then. 0: not after all */
void     xrr_beatx_hold(int held);               /* a spin as a way out: 1 = quiet after its end, 0 = the song is back there, to the block */
int      xrr_beatx_way_over(void);               /* 1 = the spin of the last way out has ended, and the song is back */
void     xrr_beatx_leave(void);                  /* what plays in the player's place goes: the song within 8 ms, then FX OFF. Takes 12 ms: poll or page thread */
/* The FX page (fx_play.c) */
void xrr_fxpage_open(void);                      /* for a key that another mod took: key thread only */
int  xrr_fxpage_up(void);                        /* it is on the screen. Any thread */
int  xrr_fxpage_decks(void);                     /* the same, and CDJ View and VJ View put both decks above it */
#endif
