/* fingerprint.h -- ExtendRR: which player is this? (fingerprint.c). All weak: a build without it writes none.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FINGERPRINT_H
#define XRR_FINGERPRINT_H
#include <stddef.h>
#include "../../ask/rows.h"          /* fp_sheet */
void fp_write(void) __attribute__((weak));                       /* poll thread: about ten lines FINGERPRINT into the log */
void fp_heat(const char *when) __attribute__((weak));            /* only how warm the processor is */
#endif
