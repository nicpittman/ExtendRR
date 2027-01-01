/* dc_ladder.h -- ExtendRR, decks 3 and 4: it is too much at once. What goes first? Only the rule, numbers in and one step out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A bit of a warning rather than immediately pausing it, or an emergency loop; a pause only as the absolute last resort, for an unexpected
 * dropout during a set is not acceptable. And it should leave that loop by itself when all is well. So, for the processor (DL_POWER), each step only if the one
 * before was not enough:
 *  1 Work that nobody hears waits (DL_WAITS). The views' pictures do that by themselves before it comes to this (../decks/xd_power.c).
 *  2 A warning (DL_WARN): it names the deck that would be next. Nothing is heard yet. It goes by itself once it has been calm for DL_CALM_MS.
 *  3 Master Tempo goes where nobody misses it (DL_PLAIN): nobody hears the deck, or its tempo is within DL_SAME of the song's own.
 *  4 The emergency loop (DL_LOOP): the last bars once more, out of finished sound (../decks/xd_hold.c). First a deck the room does not hear, else deck 4 before
 *    deck 3. A deck in the loop costs next to nothing, so the other one loops too before anything is paused.
 *  5 Only if all of ours loop and it is still too much for two more looks, or the sound has a gap while they do: a pause (DL_PAUSE), with a fade, deck 4 first.
 * A gap was heard already (urgent): straight to 4. Then after DL_QUICK_MS the next one may come, for decks 1 and 2 are above everything.
 * The processor is full, but the sound shows no sign of it (DL_FULL): only the warning.
 * The way back (DL_ON): it was calm for a while and there is room for what the deck needs (in->room). The first time after DL_ON_MS; if that did not hold for
 * DL_AGAIN_MS, four times as long before the next try, up to DL_ON_MOST. So it does not go in and out. The song goes on at the end of a round (xd_hold.c); if it is too much again before that, it stays (DL_STAY).
 *
 * For memory (DL_MEMORY): a pause or a loop gives none back, so a deck that plays is never touched for it. A song that stands and that nobody needs is unloaded
 * (DL_UNLOAD), then what the loop keeps gets smaller (DL_LESS), then the warning says so, and no new song is taken (deckc.c).
 * Active, so never unloaded: it plays, its volume is up, it is in the headphones by the DJ's hand, under the hands, or was touched in the last minute.
 *
 * Decks 1 and 2 are not in here at all: nothing of theirs can be chosen.
 */
#ifndef XRR_DC_LADDER_H
#define XRR_DC_LADDER_H
#include <stdint.h>
#include <string.h>

enum { DL_POWER, DL_MEMORY };
enum { DL_NOTHING, DL_WAITS, DL_WARN, DL_PLAIN, DL_LOOP, DL_UNLOAD, DL_LESS, DL_PAUSE, DL_ON, DL_STAY };
enum { DL_CALM, DL_FULL, DL_NEAR, DL_MUCH };     /* what the guard says at this look: nothing; the processor is full; the sound comes closer to a gap than is good; it is too much */
enum { DL_SEE_MS = 1500, DL_QUICK_MS = 500, DL_CALM_MS = 3000, DL_IDLE_MS = 60000, DL_FADE_MS = 500, DL_SOON_MS = 60,           /* DL_SOON_MS: something was heard already, no time for a beat */
       DL_ON_MS = 4000, DL_AGAIN_MS = 120000, DL_LONG_MS = 300000 };
#ifndef DL_ON_MOST
#define DL_ON_MOST 60000                         /* the test of the whole deck has less, or it would take an hour */
#endif
/* % x 1000. 0.3 % is 5 cents. Two tones one after the other have to be about that far apart before a trained ear hears it at all, and in music that goes on it is
 * more: so Master Tempo that corrects less than this can go without anybody hearing its pitch change */
#define DL_SAME 300
struct dl_deck { uint8_t song, plays, heard, up, phones, hand, loops, cannot, plain; long touched; };        /* one of ours. heard: in the room now; up: its volume is up; loops: 1 = in the emergency loop, 2 = and on its way out;
                                                                                                    cannot: it has no loop to go into; plain: Master Tempo is on and nobody would miss it; touched: ms of the last key */
struct dl_in { long ms; uint8_t what, urgent, room; uint32_t bpm; struct dl_deck d[2]; };           /* what: DL_POWER or DL_MEMORY; urgent: heard already; room: there is as much left as a looping deck would need; bpm x 100 of the room, 0 = not known */
struct dl { long at, calm, on_at, wait; uint8_t waits, less, looks, warned; int8_t named; };        /* the last step; calm since; a deck went on by itself; how long it has to be calm; taken already: the first step, the smaller loop; looks since all loop; the warning is there: 1 + what, for that deck (-1 = none) */
struct dl_do { uint8_t step; int8_t deck; uint16_t fade_ms; };                           /* deck: 0 = deck 3, 1 = deck 4; fade_ms 0 = nobody hears it */

static inline int dl_active(const struct dl_deck *d, long ms) { return d->song && (d->plays || d->up || d->phones || d->hand || ms - d->touched < DL_IDLE_MS); }
/* the next one that can give way: one that nobody hears, first the one that is not in the headphones, else deck 4. loops: among those that loop already */
static inline int dl_next(const struct dl_in *in, int loops)
{
    int x = -1;
    #define DL_CAN(k) (in->d[k].plays && (loops ? in->d[k].loops || in->d[k].cannot : !in->d[k].loops && !in->d[k].cannot))
    for (int k = 1; k >= 0; k--) if (DL_CAN(k) && !in->d[k].heard && (x < 0 || (in->d[x].phones && !in->d[k].phones))) x = k;
    return x >= 0 ? x : DL_CAN(1) ? 1 : DL_CAN(0) ? 0 : -1;
    #undef DL_CAN
}
static inline void dl_longer(struct dl *l, long ms) { if (l->on_at && ms - l->on_at < DL_AGAIN_MS) l->wait = l->wait * 4 > DL_ON_MOST ? DL_ON_MOST : l->wait * 4; l->on_at = 0; }          /* it went on too early */
/* bad: DL_CALM .. DL_MUCH at this look. waits: there is still work that could wait */
static inline struct dl_do dl_step(struct dl *l, const struct dl_in *in, int bad, int waits)
{
    struct dl_do o = { DL_NOTHING, -1, 0 }; const int all = dl_next(in, 0) < 0; int x;
    if (!l->wait) { l->wait = DL_ON_MS; l->named = -1; }
    if (bad == DL_CALM) {
        if (!l->calm) l->calm = in->ms;
        l->looks = 0;
        if (l->warned && in->ms - l->calm >= DL_CALM_MS) { l->warned = 0; l->named = -1; }
        if (l->at && in->ms - l->at > 4 * DL_SEE_MS) l->at = 0, l->waits = 0;
        if (l->on_at && in->ms - l->on_at > DL_LONG_MS) l->on_at = 0, l->wait = DL_ON_MS;
        x = in->d[0].loops == 1 ? 0 : in->d[1].loops == 1 && !in->d[0].loops ? 1 : -1;         /* deck 3 first, as it was the last to go in; deck 4 once deck 3 is out of it */
        if (x >= 0 && in->room && in->ms - l->calm >= l->wait) { l->on_at = l->calm = in->ms; o.step = DL_ON; o.deck = (int8_t)x; }
        return o;
    }
    l->calm = 0;
    if (in->what == DL_MEMORY) {
        if (l->at && in->ms - l->at < DL_SEE_MS) return o;
        l->at = in->ms;
        for (x = 1; x >= 0; x--) if (in->d[x].song && !dl_active(&in->d[x], in->ms)) { o.step = DL_UNLOAD; o.deck = (int8_t)x; return o; }
        if (!l->less) { l->less = 1; o.step = DL_LESS; return o; }
        if (l->warned != 1 + DL_MEMORY && (in->d[0].song || in->d[1].song)) { l->warned = 1 + DL_MEMORY; l->named = (int8_t)(in->d[1].song ? 1 : 0); o.step = DL_WARN; o.deck = l->named; }
        return o;
    }
    for (x = 0; x < 2 && bad > DL_FULL; x++) if (in->d[x].loops == 2) { dl_longer(l, in->ms); o.step = DL_STAY; o.deck = (int8_t)x; return o; }
    if (bad == DL_FULL) {
        x = dl_next(in, 0);
        if (x >= 0 && l->warned != 1 + DL_POWER) { l->warned = 1 + DL_POWER; l->named = (int8_t)x; o.step = DL_WARN; o.deck = (int8_t)x; }
        return o;
    }
    if (l->at && in->ms - l->at < (in->urgent ? DL_QUICK_MS : DL_SEE_MS)) return o;
    if (waits && !l->waits && !in->urgent) { l->waits = 1; l->at = in->ms; o.step = DL_WAITS; return o; }
    x = dl_next(in, 0);
    if (x >= 0) {
        const int named = l->warned == 1 + DL_POWER && l->named == x;
        o.deck = (int8_t)x; l->at = in->ms; l->looks = 0; l->warned = 1 + DL_POWER; l->named = (int8_t)x;
        if (!in->urgent && !named) { o.step = DL_WARN; return o; }
        for (int k = 1; k >= 0 && !in->urgent; k--) if (in->d[k].plays && !in->d[k].loops && in->d[k].plain) { o.step = DL_PLAIN; o.deck = (int8_t)k; return o; }
        dl_longer(l, in->ms); o.step = DL_LOOP;
        return o;
    }
    x = all ? dl_next(in, 1) : -1;
    if (x < 0 || bad < DL_MUCH || (++l->looks < 2 && !(in->urgent && in->d[x].loops))) return o;          /* close to a gap is no reason for a pause, and one gap is none for a deck that never had a loop to go into */
    l->at = in->ms; l->looks = 0; o.step = DL_PAUSE; o.deck = (int8_t)x;
    if (in->d[x].heard) { const uint32_t beat = in->bpm ? 6000000u / in->bpm : DL_FADE_MS; o.fade_ms = (uint16_t)(in->urgent ? DL_SOON_MS : beat < 300 ? 300 : beat > 800 ? 800 : beat); }
    return o;
}
#endif
