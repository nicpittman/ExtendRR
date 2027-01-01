/* savings.h -- ExtendRR: the switches that spare the player work, together (savings.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SAVINGS_H
#define XRR_SAVINGS_H
#include <stddef.h>

/* One line in savings.c is all that a new one needs: the profile and "Find savings" measure what stands there (mods/profile/pf_ab.c) */
struct xrr_saving {
    const char *key;                             /* its setting, off or on */
    const char *module;                          /* the module that has to run for it */
    const char *name;                            /* for the result, up to 30 letters */
    const char *view, *more, *word;              /* where it shows: a word of the setting "view", and one more setting with its word (NULL: none; "*waveform": pf.h) */
    int (*works)(void);                          /* 1 = it spares something this moment; NULL = always when it is on */
    const char *needs;                           /* what to do when it does not */
};
extern const struct xrr_saving xrr_saving[];     /* in the order of the bits; key NULL ends them */
#define SV_ALL    255
int  xrr_savings_bit(const char *key);           /* 0 = no such one */
int  xrr_saving_there(int i);                    /* 0 = the player's code is not the one we know, or it is left out of this build */
int  xrr_savings_on(void);                       /* the bits of those that are switched on */
void xrr_savings_text(char *o, size_t n);        /* "reverb_rest=on screen_rest=refused wave_quick=off" */
#endif
