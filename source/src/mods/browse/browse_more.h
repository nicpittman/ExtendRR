/* browse_more.h -- ExtendRR: a library's comments, covers and HISTORY lists, for a version whose browse_int.h
 * has none yet (it says BRW_LIB_MORE when it has; then browse.h has xrr_browse_cover too). Then every song is without, and there are no lists.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSE_MORE_H
#define BROWSE_MORE_H
#include "browse_int.h"
#ifndef BRW_LIB_MORE
int xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap);      /* cover.c */
#endif
/* the stick's HISTORY lists: how many, the highest number first; under g_lib_mx */
#ifdef BRW_LIB_MORE
static inline uint32_t brw_hist_lists(const struct lib *l, const struct grp **h, const uint32_t **trk) { *h = l->hist; *trk = l->hist_trk; return l->nh; }
#else
static inline const char *brw_comment(const struct lib *l, const struct trk *t) { (void)l; (void)t; return ""; }
static inline const char *brw_cover(const struct lib *l, const struct trk *t) { (void)l; (void)t; return ""; }
static inline const char *brw_hist_name(const struct lib *l, const struct grp *h) { (void)l; (void)h; return ""; }
static inline uint32_t brw_hist_lists(const struct lib *l, const struct grp **h, const uint32_t **trk) { (void)l; *h = NULL; *trk = NULL; return 0; }
#endif
#endif
