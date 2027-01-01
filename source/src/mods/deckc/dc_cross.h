/* dc_cross.h -- ExtendRR, deck C: the crossfader as its volume. Readings in, a volume out; nothing of the player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With its curve switch at THRU the crossfader does nothing to decks 1 and 2. Then it is deck C's fader: one end is silent, the
 * other is as loud as a deck. A crossfader that is not used rests somewhere in the middle, so it does NOTHING until it has been at
 * the silent end once, and after every song that comes onto deck C, and whenever the switch was not at THRU, it has to go there
 * again. So a song always begins from nothing, and a blind shove to that end always takes it out.
 * Whether the player knows the crossfader's place before it was moved for the first time is not known. So if the first move of all is
 * a leap, the place before it was not a real one, and it has to go to the silent end after that.
 */
#ifndef XRR_DC_CROSS_H
#define XRR_DC_CROSS_H
#include <stdint.h>

#define DC_XF_END   20           /* so near to an end, of 1000, is the end */

enum dc_xf { DC_XF_NOT_THRU, DC_XF_LOCKED, DC_XF_OPEN };             /* it is decks 1 and 2's; not at the silent end yet; it works */
struct dc_cross { uint8_t open, moved, seen, right; int last; };       /* all 0 at the start */
void  dc_cross_close(struct dc_cross *c);                            /* another song: from the silent end again */
/* where: 0 = left .. 1000 = right, below 0 = not to be read; right: the silent end is the right one. -> enum dc_xf, *volume 0 .. 1 */
int   dc_cross_step(struct dc_cross *c, int where, int thru, int right, float *volume);
#endif
