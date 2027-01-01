/* clip.h -- ExtendRR: films from the stick, for VJ View and for Rickroll.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * clip.c: which films there are, reading them, VJ View's film. clip_roll.c: Rickroll. Others ask weakly, so a build is whole without.
 */
#ifndef XRR_CLIP_H
#define XRR_CLIP_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/busy.h"          /* xrr_clip_count */
#include "../../ask/rows.h"          /* xrr_roll_key_on */
struct cdjv_state;

const char *xrr_clip_name(int i);          /* as vj_clip has it: small letters, at most 23 */

/* VJ View, on its own thread. The picture for this moment, 400 x 240, 0x00RRGGBB, good until xrr_clip_drawn(); NULL: *says is why */
const uint32_t *xrr_clip_picture(const struct cdjv_state *s, long now, const char **says);
void xrr_clip_drawn(void);
void xrr_clip_quiet(void);                 /* another picture shows, or none: no sound any more */

/* The menu's row of the films: which one (LV_CLIP) */
int  xrr_clip_now(void);
int  xrr_clip_choose(int i);

/* Rickroll (clip_roll.c), the menu's row and the sign on the screen */
int  xrr_roll_now(void);                   /* 0 off, 1 it is armed, or about to be, or runs; -2 no film */
int  xrr_roll_set(int on);
const char *xrr_roll_text(void);           /* OFF, LOADING, ARMED ... */
const char *xrr_roll_help(void);           /* what it has to say now, NULL = nothing */
#endif
