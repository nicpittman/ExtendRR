/* dt_log.h -- ExtendRR, deck test: what it writes into the log.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DT_LOG_H
#define XRR_DT_LOG_H
#include "dt_controls.h"
#include "dt_measure.h"
#include "dt_plan.h"

void dt_log_limits(void);                                    /* the numbers it passes or fails by, before anything is measured */
void dt_log_part(const struct dt_part *p, const struct dt_measured *m, const char *extra);           /* extra: the songs of the extra decks, by format and stick */
void dt_log_results(const struct dt_plan *q);                /* DECKTEST_RESULT lines */
void dt_log_controls(const struct dt_controls *c, const int32_t raw[DT_CONTROLS][2]);
extern const char *const DT_WORD[5];                         /* "", "YES", "ONLY JUST", "NO", "NOT KNOWN" */
#endif
