/* fishing_fish.c -- ExtendRR: RR Arcade, FISHRR: who lives in the pond.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every fish does what its name says: when it bites (bites), how it pulls (way) and where it is found.
 */
#include "fishing.h"

const char *const fi_waters[5] = { "Dub Lagoon", "Disco Reef", "Deep Sea House", "Techno Trench", "Drum & Bass Rapids" };
const char *const fi_baits[FI_BAITS] = { "KICK", "SNARE", "HAT", "ACID" };

#define EVERY 0x1111                      /* on each beat */
#define OFF   0x4444                      /* between the beats */
#define ONE   0x0001
#define HALF  0x0101
#define BACK  0x1010

const struct fi_kind fi_kinds[FK_KINDS] = {
/*   name, line                                                                    small  big   bites  flags               water                     way        common  kick snare hat acid  pull stam speed  Hz x 10  tries */
[FK_SNAPPER]  = { "Phat Snapper", "It is not heavy. It is heavily compressed.",                             60,  420, HALF,  0,                  FI_ANY,                   FW_PLAIN,  30, { 40, 70, 30, 20 }, 52,  5, 26, 18000, 1 },
[FK_HAT]      = { "Hi-Hatfish", "Tss.",                                                4,   40, OFF,   0,                  FI_ANY,                   FW_TICK,   26, {  5, 20, 90, 20 }, 26,  3, 52, 80000, 2 },
[FK_KICK]     = { "Kick Drumfish", "Every one sounds the same.",                      90,  520, EVERY, 0,                  FI_ANY & ~FI_RAPIDS,      FW_KICK,   24, { 90, 20,  5, 10 }, 56,  6, 22,   600, 1 },
[FK_FLOUNDER] = { "Flounder on the Floor", "Four bites to the bar.",                  70,  380, EVERY, FF_BED,             FI_REEF | FI_HOUSE | FI_TRENCH, FW_KICK, 28, { 80, 40, 30, 20 }, 46,  6, 16,   500, 4 },
[FK_PLAICE]   = { "Plaice Holder", "Keeps your place at the bar.",       10,   60, HALF,  FF_BED | FF_TUNED,             FI_ANY,                   FW_PLAIN,  18, { 40, 40, 40, 40 }, 24,  2, 18,  4400, 2 },
[FK_CRAB]     = { "Clipping Crab", "Too loud. Not sorry.",                            80,  300, BACK,  FF_BED,             FI_HOUSE | FI_TRENCH | FI_RAPIDS, FW_CLIP, 14, { 50, 60, 20, 40 }, 62,  6, 12,   380, 2 },
[FK_EEL]      = { "Sidechain Eel", "Ducks on every kick.",                           120,  560, OFF,   0,                  FI_REEF | FI_HOUSE | FI_TRENCH, FW_DUCK, 18, { 70, 10, 40, 40 }, 66,  8, 30,  1100, 2 },
[FK_WHITE]    = { "White Label Whiting", "Track ID?",                                       40,  240, ONE,   0,                  FI_ANY,                   FW_PLAIN,  14, { 30, 50, 50, 30 }, 40,  5, 30, 30000, 1 },
[FK_BSIDE]    = { "B-Side Bream", "Better than the A-side.",                         110,  480, BACK,  0,                  FI_LAGOON | FI_REEF | FI_HOUSE, FW_PLAIN, 14, { 40, 60, 40, 10 }, 50,  7, 24,  7000, 1 },
[FK_LOOP]     = { "Loop Pike", "You have met before. Four beats ago.",               150,  700, HALF,  0,                  FI_HOUSE | FI_TRENCH,     FW_LOOP,   12, { 40, 40, 40, 40 }, 64,  8, 34,  5000, 2 },
[FK_CHUB]     = { "Echo Chub", "Chub. Chub. Chub.",                                   60,  340, 0x0111, 0,                 FI_LAGOON | FI_REEF,      FW_ECHO,   26, { 40, 70, 20, 30 }, 58,  6, 22,  9000, 3 },
[FK_MULLET]   = { "Disco Mullet", "Business in front. Disco behind.",                 60,  300, EVERY, 0,                  FI_REEF,                  FW_PLAIN,  34, { 50, 40, 80, 10 }, 42,  5, 34, 12000, 2 },
[FK_TENCH]    = { "Tunnel Tench", "Has not left since Friday.",                      260,  900, HALF,  0,                  FI_TRENCH,                FW_STEADY, 22, { 80, 20, 40, 60 }, 46, 18, 20,   900, 2 },
[FK_HALIBUT]  = { "Halftime Halibut", "Twice the size, half the hurry.",             240,  860, ONE,   FF_BED,             FI_RAPIDS | FI_LAGOON,    FW_HALF,   16, { 80, 50, 10, 20 }, 70,  9, 14,   700, 2 },
[FK_BRILL]    = { "Amen Brill", "Six seconds long. Used everywhere.",                 60,  320, FI_AMEN, 0,                FI_RAPIDS,                FW_BREAK,  34, { 50, 90, 50, 20 }, 54,  5, 46, 25000, 3 },
[FK_ACID]     = { "Acid Basslet", "Squelches when landed.",                           30,  303, 0x4949, FF_TUNED,                 FI_HOUSE | FI_TRENCH,     FW_ACID,   16, {  5,  5, 10, 95 }, 56,  6, 38,  3030, 2 },
[FK_DETUNA]   = { "Detuna", "437 Hz. So close.",                                     400, 1200, HALF,  FF_RARE | FF_TUNED,            FI_ANY,                   FW_WOBBLE,  6, { 50, 40, 30, 60 }, 70, 10, 44,  4370, 1 },
[FK_CARP]     = { "A Carpella", "No backing track.",                                 200,  640, ONE,   FF_RARE | FF_QUIET, FI_ANY,                   FW_PLAIN,   7, { 20, 60, 60, 20 }, 48,  8, 20, 15000, 2 },
[FK_COD]      = { "Cod Save the Rave", "Fins in the air.",                           300,  940, EVERY, FF_RARE | FF_DROP,  FI_ANY,                   FW_RAVE,    8, { 80, 60, 60, 80 }, 68,  9, 40, 50000, 2 },
[FK_SWORD]    = { "Sync Swordfish", "Follows the master. That is you.",              350, 1100, ONE,   FF_RARE,            FI_ANY & ~FI_LAGOON,      FW_SYNC,    6, { 60, 60, 60, 30 }, 60,  9, 50, 20000, 1 },
[FK_RAY]      = { "Reverb Ray", "The first one is real.",                            300,  980, EVERY, FF_RARE | FF_REVERB, FI_ANY & ~FI_RAPIDS,     FW_ECHO,    7, { 40, 80, 40, 30 }, 60,  9, 22,  3500, 1 },
[FK_DUBPLATE] = { "Dubplate Skate", "Only one was ever pressed.",                    500, 1010, HALF,  FF_RARE | FF_BED | FF_ONCE, FI_LAGOON | FI_RAPIDS | FI_HOUSE, FW_HALF, 5, { 90, 30, 10, 20 }, 72, 10, 18,   450, 2 },
[FK_DRUM]     = { "Drum", "Never seen without Bass.",                                140,  460, HALF,  FF_RARE,  FI_RAPIDS | FI_TRENCH,    FW_PAIR,   12, { 60, 90, 30, 10 }, 52,  7, 40,  1800, 2 },
[FK_BASS]     = { "Bass", "Rhymes with face. Also with grass.",                                240,  780, HALF,  0,                  0,                        FW_PAIR,    0, { 90, 60, 10, 30 }, 60,  7, 40,   800, 2 },
[FK_WOBBLE]   = { "Legendary Wobblefish", "Very loud.",                    8000, 9800, ONE,   FF_TUNED,                  0,                        FW_WOBBLE,  0, { 70, 50, 30, 95 }, 92, 26, 30,   412, 9 },
[FK_SUB]      = { "Sub Bass", "You do not hear it. Your neighbours do.",                                     0,    0, 0,     FF_TUNED,                  0,                        FW_DEAD,    0, { 99,  0,  0,  0 }, 99, 99,  6,   300, 0 },
[FK_USB]      = { "Unlabelled USB stick", "7,000 songs. All called Track 01.",         2,    3, HALF,  FF_JUNK,            FI_ANY,                   FW_DEAD,    5, { 20, 20, 20, 20 },  6,  1,  5,  6000, 9 },
[FK_PHONE]    = { "Somebody's phone", "Asked for a request. Released.",           18,   22, HALF,  FF_JUNK,            FI_ANY,                   FW_DEAD,    5, { 20, 20, 20, 20 },  8,  1,  5,  2500, 9 },
[FK_JACK]     = { "Headphone adapter", "So that is where it went.",                    1,    2, HALF,  FF_JUNK | FF_ONCE,  FI_ANY,                   FW_DEAD,    3, { 20, 20, 20, 20 },  5,  1,  4,  1500, 9 },
[FK_PLUG]     = { "One earplug", "The other one is in use. Good.",                     1,    1, HALF,  FF_JUNK,            FI_ANY,                   FW_DEAD,    3, { 20, 20, 20, 20 },  4,  1,  6, 40000, 9 },
[FK_BAND]     = { "Festival wristband", "2019. Still closed.",                         1,    1, HALF,  FF_JUNK | FF_ONCE,  FI_ANY,                   FW_DEAD,    3, { 20, 20, 20, 20 },  5,  1,  5, 60000, 9 },
[FK_HUM]      = { "Ground Loop", "50 Hz. Nobody knows where from.",           90,  120, HALF,  FF_JUNK | FF_TUNED, FI_ANY,                   FW_LOOP,    8, { 40, 20, 20, 30 }, 20,  2,  6,   500, 9 },
[FK_BIN]      = { "Bass Bin", "At the bottom. Where else.",                         900, 1400, HALF,  FF_JUNK | FF_ONCE,  FI_ANY,                   FW_STEADY,  7, { 50, 20, 10, 20 }, 70,  8,  3,   400, 9 },
[FK_TOP]      = { "Your top end", "Lost at a festival in 2009.",                      1,    1, HALF,  FF_JUNK | FF_ONCE | FF_TUNED, FI_ANY,         FW_TICK,    4, {  5, 10, 60, 10 },  4,  1,  9, 158000, 9 },
};
