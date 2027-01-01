/* host_dchands_test.c -- ExtendRR: host test of src/mods/deckc/dc_hands.h: the left side's fader and knobs as deck 3's own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/mods/deckc/dc_hands.h"

static struct dc_hands h; static float at[LH_N];
static int to(int i, float v) { at[i] = v; return lh_look(&h, at); }
static int slide(int i, float v)                 /* a hand: 50 looks on the way. -> the largest step of deck 3's value */
{
    float from = at[i], big = 0, was = h.c[i].val;
    for (int k = 1; k <= 50; k++) { to(i, from + (v - from) * (float)k / 50); float d = fabsf(h.c[i].val - was); if (d > big) big = d; was = h.c[i].val; }
    return (int)(big * 1000);
}
int main(void)
{
    char m[200]; int ok;
    lh_init(&h); for (int i = 0; i < LH_N; i++) at[i] = i == LH_FADER ? .7f : i == LH_TRIM ? .38f : .5f;
    CHECK(h.c[LH_FADER].val == 0 && h.c[LH_LOW].val == .5f && !h.on && !lh_waits(&h, LH_FADER), "DH1 deck 3's strip begins with the fader down and the knobs in the middle; nothing waits while the hands are elsewhere");
    ok = !to(LH_FADER, .2f) && !to(LH_LOW, .1f) && h.c[LH_FADER].val == 0 && h.c[LH_LOW].val == .5f; CHECK(ok, "DH2 the hands are on deck 1: its fader and knobs do nothing to deck 3");
    at[LH_FADER] = .7f; at[LH_LOW] = .5f; lh_take(&h, LH_ALL, at);
    CHECK(h.c[LH_FADER].val == 0 && lh_waits(&h, LH_FADER) && !lh_up(&h.c[LH_FADER]) && !lh_waits(&h, LH_LOW) && lh_waits(&h, LH_TRIM) && lh_up(&h.c[LH_TRIM]), "DH3 the hands come: the fader stands at 700, so it waits, and the way is down; LOW is where its value is and works at once; TRIM waits, to the right");
    slide(LH_FADER, 1); ok = h.c[LH_FADER].val == 0; slide(LH_FADER, .1f); ok &= h.c[LH_FADER].val == 0; CHECK(ok, "DH4 up and down again and again, but never down to the end: silent");
    slide(LH_FADER, 0); ok = !lh_waits(&h, LH_FADER); int big = slide(LH_FADER, .8f);
    snprintf(m, sizeof m, "DH5 down once, then up: deck 3 comes in, the largest step is %d of 1000", big); CHECK(ok && h.c[LH_FADER].val == .8f && big < 40, m);
    CHECK(to(LH_LOW, 0) == 1 << LH_LOW && h.c[LH_LOW].val == 0 && !to(LH_LOW, .01f) && h.c[LH_LOW].val == .01f, "DH6 LOW 1 is its bass; a knob that wavers is followed, but not told to anybody");
    lh_take(&h, 0, at); ok = !h.on && h.c[LH_FADER].val == .8f && h.c[LH_LOW].val == .01f; slide(LH_FADER, 0); slide(LH_LOW, 1); ok &= h.c[LH_FADER].val == .8f && h.c[LH_LOW].val == .01f;
    CHECK(ok, "DH7 the hands go: its values stay, whatever the hands do for deck 1 then");
    lh_take(&h, LH_ALL, at); ok = h.c[LH_FADER].val == .8f && lh_waits(&h, LH_FADER) && lh_up(&h.c[LH_FADER]); slide(LH_FADER, .7f); ok &= h.c[LH_FADER].val == .8f; big = slide(LH_FADER, 1);
    snprintf(m, sizeof m, "DH8 they come back: it waits until the hand meets 800, then it follows, the largest step is %d of 1000", big); CHECK(ok && h.c[LH_FADER].val == 1 && big < 40, m);
    h.c[LH_FADER].val = .6f; h.c[LH_FADER].live = 0; h.c[LH_FADER].hand = .2f; to(LH_FADER, .5f); ok = h.c[LH_FADER].val == .6f; to(LH_FADER, .9f); ok &= h.c[LH_FADER].val == .9f;
    CHECK(ok, "DH9 a flick across the value counts as meeting it");
    lh_shut(&h); ok = h.c[LH_FADER].val == 0 && lh_waits(&h, LH_FADER); to(LH_FADER, .95f); ok &= h.c[LH_FADER].val == 0; to(LH_FADER, .02f); ok &= !lh_waits(&h, LH_FADER); CHECK(ok, "DH10 shut while the hand is up: silent, and from the bottom again");
    h.c[LH_LOW].val = .3f; h.c[LH_LOW].live = 1; h.c[LH_HI].live = 0; h.c[LH_HI].val = .9f; lh_song(&h);
    CHECK(h.c[LH_LOW].val == .3f && h.c[LH_HI].val == .5f && h.c[LH_FADER].val == 0, "DH11 another song: a knob in the hand stays where it is, one that nobody has is in the middle, the fader is shut");
    lh_take(&h, 0, at); lh_take(&h, LH_KNOBS, at); ok = !lh_waits(&h, LH_FADER); to(LH_FADER, 0); to(LH_FADER, .9f); ok &= h.c[LH_FADER].val == 0 && !(h.on >> LH_FADER & 1); CHECK(ok, "DH12 the knobs only: FADER 1 stays deck 1's");
    lh_set(&h, LH_LOW, .75f); ok = h.c[LH_LOW].val == .75f && lh_waits(&h, LH_LOW); to(LH_LOW, .75f); ok &= !lh_waits(&h, LH_LOW); CHECK(ok, "DH13 MIC EQ LOW has set the same value: LOW 1 has to meet it again");
    at[LH_MID] = NAN; ok = !lh_look(&h, at); at[LH_MID] = 7; ok &= !lh_look(&h, at) && h.c[LH_MID].val == .5f; at[LH_MID] = -1; lh_take(&h, 0, at); lh_take(&h, LH_ALL, at); ok &= lh_waits(&h, LH_MID) && h.c[LH_MID].val == .5f; CHECK(ok, "DH14 a place that is none is no hand");
    float was = 0; ok = lh_volume(0) == 0 && lh_volume(LH_DOWN) == 0 && lh_volume(1) == 1 && lh_volume(1 - LH_DOWN + .001f) == 1 && lh_volume(.5f) > .4f && lh_volume(.5f) < .52f;
    for (int k = 0; k <= 1000; k++) { float v = lh_volume((float)k / 1000); ok &= v >= was && v - was < .002f; was = v; } CHECK(ok, "DH15 the volume: silent at the bottom, full at the top, about half in the middle, never a step");
    /* the order in the log of the last evening: PLAY six times and FADER 1 swung between its ends again and again */
    lh_init(&h); at[LH_FADER] = 1; lh_take(&h, LH_ALL, at); int heard = 0; for (int k = 0; k < 6; k++) { slide(LH_FADER, .028f); slide(LH_FADER, 1); heard += lh_volume(h.c[LH_FADER].val) == 1; }
    CHECK(heard == 6, "DH16 FADER 1 swung as in the log: the first swing brings deck 3 in");
    RESULT();
}
