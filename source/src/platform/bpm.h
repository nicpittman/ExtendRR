/* bpm.h -- ExtendRR platform: a tempo as text, with one decimal, rounded as the player's PLAY screen rounds it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * snprintf(t, sizeof t, BPM1_F, BPM1(x100)): 12197 is "122.0". Where it was cut off it was 121.9 beside a 122.0 on the next screen.
 */
#ifndef RRP_BPM_H
#define RRP_BPM_H
#define BPM1_F "%u.%u"
#define BPM1(x100) (((unsigned)(x100) + 5) / 100 % 1000), (((unsigned)(x100) + 5) / 10 % 10)
#endif
