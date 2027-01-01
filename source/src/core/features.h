/* features.h -- ExtendRR core: which features and tests there are, and which of them are left out (see features.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FEATURES_H
#define XRR_FEATURES_H
#include <stddef.h>

typedef struct { const char *name, *label, *modules, *keys, *needs, *what; } xrr_feature;
extern const xrr_feature xrr_features[];         /* the last one has no name and no modules: { 0 } */
int  xrr_features_count(void);

/* Which tests a profile brings (`test_profile` in ExtendRR.txt) */
typedef struct { int from; const char *modules, *keys, *what, *on; } xrr_profile_row;
extern const xrr_profile_row xrr_profile_rows[]; /* the last one has from = 0 */
/* 0 = standard, 1 = support, 2 = developer: the one this power-on began with. What is chosen meanwhile counts from the next. Any thread, no lock */
int  xrr_test_profile(void);
const char *xrr_test_profile_name(void);
/* "developer, settings 1a2b3c4d": for the first lines of a log and of a result, beside the build, so that nobody takes one for another's */
const char *xrr_test_head(void);
/* What a setting is while ExtendRR.txt says nothing about it: 1 = on, for this test mode wants it so; 0 = as always, only another one does; -1 = no test mode
 * has a word about it. The core asks (xrr_cfg) */
int  xrr_profile_on(const char *key);
/* 1 = this module or setting is not there because of the test mode; xrr_left_out and xrr_left_out_key say 1 for it too */
int  xrr_profile_lacks(const char *name);

/* The lines `leave_out` and `test_profile` of ExtendRR.txt, once, before the first module starts. */
void xrr_features_read(void);
/* 1 = this module belongs to a feature that is left out, or to a test the profile does not have: it is to be as if it had never been written. Any thread, no lock. */
int  xrr_left_out(const char *module);
/* 1 = this setting belongs to one of them without a module saying so (`keys` in the table) */
int  xrr_left_out_key(const char *key);
/* The features left out, "RR Arcade, Demo", for the page Info; empty = none. Returns how many. */
int  xrr_left_out_names(char *out, size_t n);

#endif
