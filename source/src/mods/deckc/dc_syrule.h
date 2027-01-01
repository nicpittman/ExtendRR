/* dc_syrule.h -- ExtendRR: SYNC, one rule for decks 1 to 4, and its one line in the log.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rule is the player's own, which decks 1 and 2 have already (READ: the key hands setSyncOn the opposite of isSyncOn, rr108.h; the lights:
 * ui::Player::checkLedStat). Nothing of the player's is changed for it; decks 3 and 4 do the same:
 *   1. SYNC is a switch. Dark: a tap switches it on, tempo and beat of the MASTER at once. Lit or flashing: a tap switches it off, the tempo stays.
 *   2. The light: dark = off. Steady = on. Flashing = on, but its beats are not on the MASTER's now, or there is no MASTER to be with. Decks 3 and
 *      4 flash only after two seconds of that (DC_BESIDE_MS), with the sentence that says it: they are brought onto the beat, and that takes a moment.
 *   3. It stays as it was left: over PLAY, CUE and the next song. While it is on, the deck comes back to the MASTER by itself, whichever deck that is.
 *   4. The word SYNC on the screen is there while the light is not dark.
 *   5. MASTER leads. Decks 3 and 4 are never the MASTER, so theirs stays dark.
 * What only an extra deck has, because the TEMPO slider under the hand belongs to deck 1: moving it takes the tempo and switches SYNC off, for this song.
 * deckc_sync = to the beat is what test15 did: every tap goes onto the beat, only the slider switches it off.
 *
 * Up to test15 a tap on deck 3 never switched it off, PLAY switched it on again, and the word on the screen meant something else than the light.
 */
#ifndef XRR_DC_SYRULE_H
#define XRR_DC_SYRULE_H
#include <stdio.h>
#include <string.h>
#include "dc_sync.h"

enum dc_syoff { SY_ON, SY_START, SY_SLIDER, SY_KEY };              /* struct deckc.own: who switched it off. START: this PLAY only, QUANTIZE is off; SLIDER: until the next song; KEY: until it is tapped */

/* What the light is: 0 dark, 1 steady, 2 it flashes (enum dc_sy). stands: it does not play, or CUE holds it */
static inline int sy_light(int off, int stands, int time)
{
    if (off > SY_START || (off && !stands)) return 0;
    return stands || time == DC_T_IN || time == DC_T_BEAT ? 1 : 2;
}
static inline int sy_tap_ends(int as_player, int light) { return as_player && light; }       /* 1 = this tap switches it off */

/* ---- the log: one line for a change that has stood for two looks, about half a second ---- */
struct sy_seen { int8_t is, next; uint8_t known; };
static inline int sy_news(struct sy_seen *s, int now)
{
    if (!s->known) { s->known = 1; s->is = s->next = (int8_t)now; return 0; }
    if (now == s->is || now != s->next) { s->next = (int8_t)now; return 0; }
    s->is = (int8_t)now;
    return 1;
}
struct sy_says { int deck, light, off, master, time, ms; };        /* deck and master from 1, 0 = none; light as above; time: enum dc_time, NONE = not to be read */
static inline void sy_line(char *o, size_t n, const struct sy_says *s)
{
    static const char *const BY[] = { "", " (QUANTIZE is off)", " (the TEMPO slider)", " (the button)" };
    char with[40] = "no MASTER", at[48] = "";
    if (s->master) snprintf(with, sizeof with, "MASTER is deck %d", s->master);
    if (s->master == s->deck) snprintf(with, sizeof with, "it is the MASTER");
    else if (s->master && s->time == DC_T_TEMPO) snprintf(at, sizeof at, ", at another tempo");
    else if (s->master && s->time != DC_T_NONE) snprintf(at, sizeof at, ", its beats %+d ms from the MASTER's", s->ms);
    snprintf(o, n, "SYNC deck %d: %s%s; %s%s", s->deck, !s->light ? "off" : s->light == 1 ? "on" : "on, flashes", !s->light && s->off > 0 && s->off < 4 ? BY[s->off] : "", with, at);
}
#endif
