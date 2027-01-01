/* keysongs_list.h -- ExtendRR tests: the songs of keysongs.h, and what their sections are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * part: what it is, bars, kick, bass, hats, clap, pad, lead, voice, riser, roll, drone, flags.   IN FU BR BU OU; NO = any name is wrong.
 * What a DJ would say decides, not the rule: INTRO until bass and drums are both in, FULL with both, BREAK without the bass or
 * without the beat, BUILD when it grows towards the next FULL, OUTRO after the last FULL.
 */
#ifndef KEYSONGS_LIST_H
#define KEYSONGS_LIST_H
#include "keysongs.h"
#define K(p, s) ((p) | (s) << 4)
enum { IN_ = PHR_INTRO, FU = PHR_FULL, BR = PHR_BREAK, BU = PHR_BUILD, OU = PHR_OUTRO, NO = 0 };
#define SONG(name, ...) static const struct ks_part name[] = { __VA_ARGS__ }
#define F4 K_FOUR
SONG(house1, {IN_,16,F4,0,6}, {IN_,16,F4,0,7,6}, {FU,32,F4,B_OFF,7,6,3}, {BR,16,0,0,0,0,7}, {BU,8,0,0,3,0,7,0,0,8,7}, {FU,32,F4,B_OFF,7,6,4,5}, {BR,8,0,0,5,0,5}, {FU,16,F4,B_OFF,7,6,3}, {OU,16,F4,0,7,6}, {OU,8,F4,0,4});
SONG(house2, {IN_,32,F4,0,5}, {FU,48,F4,B_PLUCK,6,7,0,3}, {BR,24,0,0,4,0,6,0,6}, {FU,48,F4,B_PLUCK,6,7,4,4,5}, {OU,32,F4,0,6,5});
SONG(house_full, {FU,32,F4,B_ROLL,6,6}, {FU,16,F4,B_ROLL,7,6,4}, {BR,8,0,0,0,0,6,0,0,3}, {FU,40,F4,B_ROLL,7,6,4,4}, {FU,16,F4,B_ROLL,5});
SONG(house_vocal, {IN_,8,0,0,0,0,5}, {IN_,8,F4,0,5,0,5}, {FU,16,F4,B_PLUCK,6,5,3,0,8}, {FU,16,F4,B_PLUCK,8,7,5,6,8}, {BR,16,0,0,0,0,5,0,9}, {BU,8,0,0,4,0,6,0,5,9,9}, {FU,32,F4,B_PLUCK,8,7,5,6,8}, {BR,8,0,0,0,0,5,0,8}, {FU,16,F4,B_PLUCK,8,7,5,6}, {OU,16,F4,0,6,6});
SONG(techno1, {IN_,16,F4,0,0}, {IN_,16,F4,0,6}, {FU,64,F4,B_ROLL,7,4}, {BR,16,0,0,0,0,3,0,0,4}, {FU,64,F4,B_ROLL,8,5,0,3}, {OU,16,F4,0,6}, {OU,16,F4});
SONG(techno_drone, {IN_,16,F4,0,4}, {FU,48,F4,B_SUB,7,4}, {BR,16,0,0,0,0,4,0,0,0,0,9}, {BU,16,0,0,3,0,5,0,0,8,4,6}, {FU,48,F4,B_SUB,8,5,2}, {OU,16,F4,0,5});
SONG(techno_long, {IN_,32,F4,0,5}, {FU,96,F4,B_ROLL,7}, {BR,32,0,0,5,0,6}, {FU,96,F4,B_ROLL,7,5}, {OU,32,F4,0,5});
SONG(techno_rest, {IN_,16,F4,0,5}, {FU,64,F4,B_ROLL,6,5,0,0,0,0,0,0,F_REST}, {BR,16,0,0,4,0,5}, {FU,64,F4,B_ROLL,7,5,0,4,0,0,0,0,F_REST}, {OU,16,F4,0,5});
SONG(techno_gap, {IN_,16,F4,0,6,0,0,0,0,0,0,0,F_GAP}, {FU,32,F4,B_OFF,6,5,0,0,0,0,0,0,F_GAP}, {BR,16,0,0,3,0,6}, {BU,8,0,0,5,0,6,0,0,8,9,0,F_GAP}, {FU,32,F4,B_OFF,7,6,0,0,0,0,0,0,F_GAP}, {FU,32,F4,B_OFF,7,6,0,4,0,0,0,0,F_GAP}, {OU,16,F4,0,6});
SONG(tool, {IN_,8,0,0,6}, {FU,32,F4,0,6}, {BR,8,0,0,6,6}, {FU,32,F4,0,7,6}, {BR,8,0,0,0,7}, {FU,32,F4,0,7,6});
SONG(tool_plain, {FU,32,F4,0,6}, {FU,32,F4,0,7,6}, {FU,32,F4,0,5,6});
SONG(trance1, {IN_,16,F4,0,5}, {IN_,16,F4,0,7,5}, {FU,32,F4,B_OFF,7,6,0,4}, {BR,32,0,0,0,0,8,4}, {BU,16,0,0,3,0,8,6,0,8,8}, {FU,48,F4,B_OFF,8,7,6,8}, {OU,16,F4,0,7,6}, {OU,16,F4,0,5});
SONG(trance_double, {IN_,16,F4,0,6}, {FU,32,F4,B_ROLL,7,6}, {BR,16,0,0,0,0,7}, {BU,8,0,0,0,0,7,0,0,9,8}, {FU,32,F4,B_ROLL,7,6,4,6}, {BR,8,0,0,0,0,0,5}, {BR,24,0,0,0,0,8,6}, {BU,8,0,0,4,0,8,6,0,9,9}, {FU,32,F4,B_ROLL,8,6,6,8}, {OU,16,F4,0,6});
SONG(trance_upbuild, {IN_,32,F4,0,6}, {FU,32,F4,B_OFF,7,6,3}, {BU,32,0,0,4,0,9,7,0,6,0,0,F_UP}, {FU,48,F4,B_OFF,8,7,6,8}, {OU,32,F4,0,6,5});
SONG(edm1, {IN_,8,0,0,0,0,6,5}, {IN_,16,F4,0,6,6,4}, {BR,0}, {FU,16,F4,B_LONG,7,7,5,8}, {BR,16,0,0,0,0,6,0,8}, {BU,8,0,0,4,0,7,5,0,9,10,0,F_GAP}, {FU,16,F4,B_LONG,8,8,6,9}, {BR,16,0,0,0,0,6,0,8}, {BU,8,0,0,4,0,7,5,0,9,10,0,F_GAP}, {FU,32,F4,B_LONG,8,8,6,9}, {OU,8,0,0,0,0,5,4});
SONG(edm_trap, {IN_,8,0,0,0,0,6}, {IN_,8,0,0,5,0,6,0,6}, {BU,0}, {FU,16,K_HALF,B_SUB,8,7,0,7}, {BR,16,0,0,4,0,6,0,7}, {BU,8,0,0,4,0,6,0,0,9,10}, {FU,24,K_HALF,B_SUB,9,8,0,8}, {OU,8,0,0,3,0,5});
SONG(dnb1, {IN_,32,0,0,6,0,6}, {FU,64,K_BREAKS,B_LONG,8,8,0,4}, {BR,32,0,0,4,0,7,0,5}, {FU,64,K_BREAKS,B_LONG,8,8,0,6}, {OU,32,K_BREAKS,0,7,7});
SONG(dnb2, {IN_,16,0,0,0,0,7}, {IN_,16,K_BREAKS,0,6,6}, {FU,48,K_BREAKS,B_SUB,8,8}, {BR,16,0,0,0,0,7}, {BU,16,0,0,5,0,7,4,0,8,8}, {FU,48,K_BREAKS,B_SUB,8,8,3,5}, {OU,16,K_BREAKS,0,6,6});
SONG(hiphop, {IN_,4,0,0,0,0,6,5}, {FU,16,K_BREAKS,B_PLUCK,5,7,3,0,8}, {FU,8,K_BREAKS,B_PLUCK,6,7,5,5,8}, {FU,16,K_BREAKS,B_PLUCK,5,7,3,0,8}, {FU,8,K_BREAKS,B_PLUCK,6,7,5,5,8}, {BR,8,0,0,0,0,5,5,7}, {FU,16,K_BREAKS,B_PLUCK,6,7,5,5,8}, {OU,4,0,0,0,0,5,5});
SONG(pop, {IN_,4,0,0,0,0,6}, {FU,16,F4,K(B_PLUCK,7),4,5,3,0,8}, {FU,16,F4,B_PLUCK,7,8,6,5,9}, {FU,16,F4,K(B_PLUCK,7),4,5,3,0,8}, {FU,16,F4,B_PLUCK,7,8,6,5,9}, {BR,8,0,0,0,0,7,0,8}, {FU,24,F4,B_PLUCK,7,8,6,6,9}, {OU,4,0,0,0,0,6});
SONG(disco, {IN_,8,F4,0,7,6}, {FU,48,F4,B_ROLL,7,6,6,0,7}, {BR,16,F4,0,8,7}, {FU,48,F4,B_ROLL,7,6,6,4,7}, {FU,16,F4,B_ROLL,7,6,4,0,0,0,0,0,F_FADE});
SONG(fade, {IN_,16,F4,0,6}, {FU,64,F4,B_PLUCK,7,6,3}, {BR,16,0,0,0,0,6}, {FU,32,F4,B_PLUCK,7,6,5,4}, {OU,32,F4,B_PLUCK,7,6,5,4,0,0,0,0,F_FADE});
SONG(ambient, {NO,32,0,0,0,0,7}, {NO,32,0,0,0,0,8,4}, {NO,32,0,0,3,0,8,4}, {NO,32,0,0,0,0,6});
SONG(ambient_sub, {NO,32,0,0,0,0,6}, {NO,48,0,B_SUB,0,0,7}, {NO,16,0,0,0,0,7,4}, {NO,32,0,B_SUB,0,0,7});
SONG(ambient_beat, {IN_,48,0,0,0,0,7}, {FU,64,K(F4,5),K(B_LONG,6),4,0,7}, {OU,32,0,0,0,0,6});
SONG(nobass, {NO,16,0,0,6}, {NO,32,0,0,7,7,5,6}, {NO,16,0,0,0,0,6,5}, {NO,32,0,0,7,7,5,6,5});
SONG(piano, {IN_,16,0,0,0,0,9,7}, {FU,32,F4,B_LONG,6,6,8,6}, {BR,16,0,0,0,0,9,8}, {FU,32,F4,B_LONG,6,6,8,7}, {OU,16,F4,0,5,5,6});
SONG(afro, {IN_,16,K(F4,7),0,8,3}, {FU,64,K(F4,7),K(B_PLUCK,8),8,3,2}, {BR,16,0,0,8,5,4,0,5}, {FU,64,K(F4,7),K(B_PLUCK,8),8,4,3,3,4}, {OU,32,K(F4,7),0,8,3});
SONG(minimal, {IN_,32,F4,0,4}, {FU,64,F4,K(B_PLUCK,5),4,3}, {BR,8,0,0,5}, {FU,64,F4,K(B_PLUCK,5),5,4,0,2}, {OU,32,F4,0,4});
SONG(minimal_out, {IN_,16,F4,0,5}, {FU,64,F4,K(B_PLUCK,8),5,4}, {BR,16,F4,0,6,5}, {FU,48,F4,K(B_PLUCK,8),5,4,0,2}, {OU,16,F4,0,4});
SONG(dub, {IN_,16,K(F4,8),0,3,0,3}, {FU,64,K(F4,8),B_SUB,4,3,4}, {BR,32,0,0,3,0,6,0,0,2}, {FU,64,K(F4,8),B_SUB,4,3,4}, {OU,16,K(F4,8),0,4});
SONG(garage, {IN_,16,K_BREAKS,0,7,6}, {FU,32,K_BREAKS,B_LONG,7,7,3,0,7}, {BR,16,0,0,4,0,6,0,8}, {FU,48,K_BREAKS,B_LONG,8,7,4,3,7}, {OU,16,K_BREAKS,0,7,6});
SONG(shorts, {IN_,8,F4,0,5}, {FU,16,F4,B_OFF,6,6}, {BR,4,0,0,0,0,6}, {FU,16,F4,B_OFF,6,6,4}, {BR,4,0,0,0,0,0,0,8}, {FU,16,F4,B_OFF,7,6,4,4}, {OU,8,F4,0,5});
SONG(filterhouse, {IN_,16,F4,0,6,5}, {FU,32,F4,B_ROLL,6,6,6}, {BR,16,0,0,4,0,7,0,0,0,0,0}, {BU,16,0,0,5,4,8,5,0,7,6,0,F_UP}, {FU,32,F4,B_ROLL,7,6,7}, {OU,16,F4,0,5,5});
SONG(subbreak, {IN_,16,F4,0,6}, {FU,32,F4,B_LONG,7,6}, {BR,16,0,0,3,0,5,0,0,0,0,10}, {FU,32,F4,B_LONG,7,6,0,5}, {BR,16,0,B_LONG,0,0,5}, {FU,32,F4,B_LONG,7,6,3,5}, {OU,16,F4,0,6});
SONG(hard, {IN_,16,F4,0,7}, {FU,32,F4,B_OFF,8,8,0,6}, {BR,32,0,0,0,0,9,8,6}, {BU,8,0,0,0,0,8,8,0,9,10}, {FU,48,F4,B_OFF,9,8,5,10}, {OU,16,F4,0,7,7});
SONG(slow, {IN_,8,0,0,4,0,6}, {FU,32,K_HALF,B_SUB,5,6,5}, {BR,8,0,0,0,0,7,0,7}, {FU,32,K_HALF,B_SUB,6,7,5,4}, {OU,8,0,0,4,0,6});
SONG(noisebreak, {IN_,16,F4,0,6}, {FU,32,F4,B_ROLL,6,5}, {BU,16,0,0,0,0,2,0,0,10}, {FU,32,F4,B_ROLL,7,6,0,5}, {OU,16,F4,0,6});
SONG(downbreak, {IN_,16,F4,0,6}, {FU,32,F4,B_ROLL,6,5,5}, {BR,16,0,0,5,0,8,6,0,0,0,0,F_DOWN}, {FU,32,F4,B_ROLL,7,6,5,5}, {OU,16,F4,0,6});
SONG(endfull, {IN_,8,F4,0,6}, {FU,48,F4,B_OFF,7,6,3}, {BR,16,0,0,3,0,7}, {FU,64,F4,B_OFF,7,6,4,5});
SONG(late, {IN_,64,0,0,3,0,8,4}, {IN_,32,F4,0,5,0,7}, {FU,32,F4,B_OFF,7,6,6,6}, {OU,32,0,0,3,0,7});
SONG(reese, {IN_,16,K_BREAKS,0,6}, {FU,32,K_BREAKS,B_LONG,8,8}, {FU,32,K_BREAKS,B_SUB,8,8,0,4}, {BR,16,0,0,3,0,6,0,6}, {BU,8,0,0,5,0,6,0,0,9,9,0,F_GAP}, {FU,32,K_BREAKS,B_LONG,9,8,0,6}, {OU,16,K_BREAKS,0,7});
#define S_(p, bpm, gain, lead) { #p, bpm, gain, lead, p, (int)(sizeof p / sizeof *p) }
static const struct ks_song KS_LIST[] = {
    S_(house1, 1240, 8, 0), S_(house2, 1220, 10, 0), S_(house_full, 1260, 14, 1), S_(house_vocal, 1240, 12, 0), S_(techno1, 1300, 10, 0), S_(techno_drone, 1320, 10, 0),
    S_(techno_long, 1350, 9, 0), S_(techno_rest, 1290, 10, 2), S_(techno_gap, 1280, 11, 0), S_(tool, 1300, 9, 0), S_(tool_plain, 1280, 8, 0), S_(trance1, 1380, 12, 0),
    S_(trance_double, 1400, 12, 3), S_(trance_upbuild, 1360, 10, 0), S_(edm1, 1280, 18, 0), S_(edm_trap, 1500, 16, 0), S_(dnb1, 1740, 12, 0), S_(dnb2, 1720, 14, 1),
    S_(hiphop, 920, 10, 0), S_(pop, 1180, 16, 0), S_(disco, 1160, 5, 2), S_(fade, 1200, 8, 0), S_(ambient, 900, 8, 0), S_(ambient_sub, 1000, 8, 0), S_(ambient_beat, 1040, 7, 0),
    S_(nobass, 1200, 9, 0), S_(piano, 1230, 10, 0), S_(afro, 1210, 8, 0), S_(minimal, 1260, 7, 0), S_(minimal_out, 1270, 9, 0), S_(dub, 1180, 7, 0), S_(garage, 1320, 11, 0),
    S_(shorts, 1250, 10, 0), S_(filterhouse, 1240, 12, 0), S_(subbreak, 1280, 10, 0), S_(hard, 1500, 20, 0), S_(slow, 800, 8, 0), S_(noisebreak, 1300, 10, 0),
    S_(downbreak, 1280, 10, 0), S_(endfull, 1250, 10, 0), S_(late, 1220, 9, 0), S_(reese, 1740, 15, 0),
    S_(house1, 1240, 3, 0), S_(techno1, 1300, 25, 0), S_(trance1, 1380, 3, 1), S_(dnb1, 1740, 25, 0), S_(minimal, 1260, 25, 0), S_(subbreak, 1280, 3, 0),        /* the same, very quiet and very loud */
};
enum { KS_SONGS = (int)(sizeof KS_LIST / sizeof *KS_LIST) };
#endif
