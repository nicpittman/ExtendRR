/* dt_steps.c -- ExtendRR, deck test: the two parts that need the DJ's hands. One thing to do at a time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Which step is asked for comes from what is seen on the player, not from what was asked: a DJ who is faster, or takes the other deck, is
 * never sent back. Each step waits STEP_MS from the last thing that moved, and says how long. What counts for the test is as it was: the clicks
 * in the list, a song loaded, both decks play, or both effects on for as long as the part is. "Turn it down" and "bring it up" only guide.
 *
 * The song list hides every box of ours. So there the step stands in the strip of the warnings (our list), or as a thin line (the player's).
 */
#include "decktest_int.h"
#include "../../ask/warn.h"
#include "../../ask/playerset.h"
#include "../../ask/menu.h"
#include <string.h>

XRR_MAY_LACK(xrr_load_locked);       /* ask/menu.h */
XRR_MAY_LACK(xrr_menu_list_open);
#pragma weak xrr_warn_say
#pragma weak xrr_warn_done

#define STEP_MS  75000
#define DONE_MS  2000                            /* so long the last tick is seen */
#define LEAST_MS 15000                           /* the song list part takes at least so long */
#define CLICKS   15
#define DOWN     60                              /* of 1000: a fader that is down, and one that is up */
#define UP       600
static struct { int x, low, ticks, turned; long since, done; } S;

void dt_steps_begin(long now) { memset(&S, 0, sizeof S); S.x = -1; S.since = now; }
static void says(const char *head, const char *text) { snprintf(dt_s.head, sizeof dt_s.head, "%s", head); snprintf(dt_s.text, sizeof dt_s.text, "%s", text); }
static int step(long now, int ticks, int moved, int n)        /* the first that is not done; 1 = it was waited for too long */
{
    if (ticks != S.ticks || moved != S.turned) { S.ticks = ticks; S.turned = moved; S.since = now; }
    dt_s.steps = n; dt_s.ticks = ticks; dt_s.step = 0;
    while (dt_s.step < n && ticks >> dt_s.step & 1) dt_s.step++;
    long left = dt_ms(STEP_MS) - (now - S.since);
    dt_s.waits = 1; dt_s.left_s = left > 0 ? (int32_t)((left * 1000 / dt_scale + 999) / 1000) : 0;
    dt_s.count[0] = 0; dt_s.good = 0;
    return left <= 0;
}
static int finished(long now, const char *text)               /* 1 = the tick was seen */
{
    if (!S.done) S.done = now;
    dt_s.step = dt_s.steps; dt_s.ticks = (1 << dt_s.steps) - 1; dt_s.good = 1; dt_s.waits = 0; dt_s.left_s = 0; dt_s.count[0] = 0;
    says("Done", text);
    return now - S.done >= dt_ms(DONE_MS);
}
int dt_steps_list(long now, long played, const struct dt_did *g, const struct dt_side s[2], const char **why)
{
    char t[48]; int f, plays = s[0].playing && s[1].playing, ticks, late, locked;
    if (S.done) return finished(now, "The next part follows.");
    if (S.x < 0) S.x = s[0].left_ms >= 0 && s[0].left_ms + 20000 < s[1].left_ms ? 0 : 1;        /* the song that ends first, else deck 2 */
    if (g->loads) S.x = g->on;                   /* it went on the other one: just as good */
    f = dt_fader(S.x); S.low |= f < DOWN;
    ticks = (g->turned >= CLICKS) | (S.low || g->loads) << 1 | (g->loads > 0) << 2 | (g->loads && plays) << 3 | (g->loads && plays && (f < 0 || f >= UP)) << 4;
    late = step(now, ticks, g->turned, 5);
    locked = xrr_load_locked && xrr_load_locked() == 1 && s[S.x].playing;
    switch (dt_s.step) {
    case 0:
        says(dt_covered() ? "Turn BROWSE" : "Open the song list", dt_covered() ? "Scroll through the songs." : "Press BROWSE.");
        snprintf(dt_s.count, sizeof dt_s.count, "%d of %d", g->turned, CLICKS);
        break;
    case 1: snprintf(t, sizeof t, "Turn DECK %d down", S.x + 1); says(t, "Use its channel fader."); break;
    case 2:
        snprintf(t, sizeof t, locked ? "Stop DECK %d" : "Load any song on DECK %d", S.x + 1);
        says(t, locked ? "LOAD LOCK is on: a deck that plays takes no song." : S.x ? "Pick a song in the list. Press LOAD 2." : "Pick a song in the list. Press LOAD 1.");
        break;
    case 3: snprintf(t, sizeof t, s[S.x].state == DT_NO_TEMPO ? "Press MASTER TEMPO on DECK %d" : "Press PLAY on DECK %d", S.x + 1); says(t, s[S.x].state == DT_NO_TEMPO ? "It is off, and this test needs it." : s[S.x].sync ? "The player may say SYNC OFF. That is fine." : "Both decks have to play."); break;
    case 4: snprintf(t, sizeof t, "Bring DECK %d up", S.x + 1); says(t, "Use its channel fader."); break;
    default:
        if (now - played >= dt_ms(LEAST_MS)) return finished(now, "The next part follows.");
        says("Hands off", "Both songs play on."); dt_s.waits = 0;
        snprintf(dt_s.count, sizeof dt_s.count, "%d s", (int)((dt_ms(LEAST_MS) - (now - played)) / dt_scale) + 1);
        return 0;
    }
    if (!late) return 0;
    if (dt_s.step == 4) return 1;                /* all that counts is there */
    *why = dt_s.step == 0 ? "the song list was not scrolled" : dt_s.step < 3 ? "no song was loaded" : "the new song did not play";
    return 0;
}
int dt_steps_fx(long now, int fx, long left, const char **why)
{
    if (S.done || left <= 0) return finished(now, "You can switch both off again.");
    int late = step(now, (fx & 1) | (fx >> 2 & 1) << 1 | (fx >> 1 & 1) << 2, 0, 4);         /* the button first: without it the knob does nothing */
    if (dt_s.step == 0) says("Switch a BEAT FX on", "Press BEAT FX ON/OFF.");
    else if (dt_s.step == 1) says("Press a COLOR FX button", "FILTER, PITCH, DUB ECHO or NOISE.");
    else if (dt_s.step == 2) says("Turn a COLOR knob", "All the way to one side.");
    else {
        says("Leave both effects on", ""); dt_s.waits = 0; S.since = now;
        snprintf(dt_s.count, sizeof dt_s.count, "%d s", (int)(left / dt_scale) + 1);
        return 0;
    }
    if (late) *why = !(fx & 1) ? "no Beat FX was on" : "no Color FX was on";
    return 0;
}

/* the step over our own list; NULL = away */
void dt_steps_strip(const char *head)
{
    static int up; char words[29]; int i = 0;
    if (head && xrr_menu_list_open && xrr_menu_list_open() && xrr_warn_say) {
        for (; head[i] && i < 28; i++) words[i] = head[i] >= 'a' && head[i] <= 'z' ? (char)(head[i] - 32) : head[i];
        words[i] = 0;
        char plain[63]; snprintf(plain, sizeof plain, "%s%s%s", dt_s.count, dt_s.count[0] ? ". " : "", dt_s.text);
        up |= xrr_warn_say(&(struct xrr_warn){ "deck test", XRR_WARN_ATTENTION, 0, words, plain, 0 });
    } else if (up) { up = 0; xrr_warn_done("deck test"); }
}
