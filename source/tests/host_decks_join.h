/* host_decks_join.h -- ExtendRR: an extra deck's own channel in the master (decks/xd_join.c), for tests/host_decks_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Block by block against the stand-in of the player's mixer: what the master adds up, what is left in deck 1's channel after it,
 * and that nothing is changed at all while the fader is at zero.
 */
static int sum_is_own(void) { for (int i = 0; i < 64; i++) if (t_sum[i].l != t_out[0][i].l + t_out[1][i].l || t_sum[i].r != t_out[0][i].r + t_out[1][i].r) return 0; return 1; }
static int decks_own(void) { return is(t_pre[0], t_own[0]) && is(t_pre[1], t_own[1]) && is(t_out[0], t_own[0]) && is(t_out[1], t_own[1]); }     /* with both faders up */
static float sum_off(float g)                       /* the farthest the master is from both decks + g x deck C */
{
    float most = 0;
    for (int i = 0; i < 64; i++) { float a = fabsf(t_sum[i].l - (t_out[0][i].l + t_out[1][i].l + g * g_c[i].l)), b = fabsf(t_sum[i].r - (t_out[0][i].r + t_out[1][i].r + g * g_c[i].r)); if (a > most) most = a; if (b > most) most = b; }
    return most;
}
static void fits_at_all(void)                       /* random blocks, random tops */
{
    static xd_f2 c[XD_BLOCK], d[XD_BLOCK], to[XD_BLOCK]; int bad = 0, over = 0, cut = 0;
    for (int n = 0; n < 20000; n++) {
        float top = 0.28f + (float)(rnd() % 1000) / 1388.f, lc = (float)(rnd() % 1000) / 1000.f, ld = (float)(rnd() % 1500) / 1000.f;
        for (int i = 0; i < XD_BLOCK; i++) { c[i] = (xd_f2){ lc * ((float)(rnd() % 2001) / 1000.f - 1), lc * ((float)(rnd() % 2001) / 1000.f - 1) }; d[i] = (xd_f2){ ld * ((float)(rnd() % 2001) / 1000.f - 1), ld * ((float)(rnd() % 2001) / 1000.f - 1) }; }
        float f = fits(c, d, top); if (!(f >= 0.25f && f <= 1.f)) bad++;
        memcpy(to, d, sizeof to); add(to, c, d, top);
        for (int i = 0; i < 2 * XD_BLOCK; i++) {
            float x = (&c[0].l)[i], y = (&d[0].l)[i], s = (&to[0].l)[i], lim = fabsf(y) > top ? fabsf(y) : top;
            if (fabsf(s) > lim * 1.000001f) over++;
            if (f > 0.25f && fabsf(y) < top * 0.98f && fabsf(y + f * x) > top * 1.0001f) bad++;
            if (f == 1.f && fabsf(y) < top * 0.98f && s != y + x && fabsf(s - (y + x)) > 1e-6f) cut++;
        }
    }
    if (bad || over || cut) printf("     %d samples do not fit with what fits() said, %d go over, %d were cut without need\n", bad, over, cut);
    CHECK(!bad && !over && !cut, "J1 20000 random blocks: the sum never goes over the top, or over what two decks had there already; where it all fits, nothing is taken (but where the decks fill the last 50th themselves)");
}
static void in_the_master(void)
{
    static const xd_f2 none[XD_BLOCK]; int ok, k, least; float g, was, most;
    fits_at_all();
    t_fader[0] = t_fader[1] = 1; t_plays[0] = t_plays[1] = 1; t_cue[0] = t_cue[1] = 0;
    CHECK(xd_start(1) == XD_OK && xd_out(0, XD_MIX) == XD_W_OFF, "J2 without the way in nothing can be sent there");
    g_word = 2; CHECK(xd_ways(XD_MIX) == XD_W_OFF && xd_ways_in() == 0, "J2 the player's code is another one: refused"); g_word = 1;
    CHECK(xd_ways(XD_PHONES | XD_MIX) == XD_OK && g_in == 2 && t_slot[1] == t_channel && xd_out(0, XD_MIX | XD_DECK1) == XD_W_RANGE && xd_out(0, XD_DECK1) == XD_W_OFF, "J2 headphones and master: the channels' update stays the player's, a deck's place is refused");
    xd_load_path(0, g_path[0]); for (k = 0; k < 600 && state(0) != XD_READY; k++) { t_round(64); usleep(5000); }
    CHECK(state(0) == XD_READY && xd_out(0, XD_MIX | XD_PHONES) == XD_OK, "J3 a song is there"); xd_play(0, 1); blocks(8);
    ok = 1; for (k = 0; k < 300; k++) { blocks(1); ok &= sum_is_own() && decks_own() && !is(g_c, none); } CHECK(ok && !xd_join_heard(), "J3 it plays with its fader at zero: the master is both decks, bit for bit");
    xd_fader(0, 1); ok = 1; was = 0; most = 0;
    for (k = 0; k < 100; k++) { blocks(1); float x = (t_sum[63].r - t_out[0][63].r - t_out[1][63].r) / (STRIP_GAIN * g_c[63].r), y = (t_sum[63].l - t_out[0][63].l - t_out[1][63].l) / (STRIP_GAIN * g_c[63].l); g = g_c[63].l > 0.1f ? y : g_c[63].r > 0.1f ? x : was; if (g < was - 0.001f) ok = 0; if (g - was > most) most = g - was; was = g; ok &= decks_own(); }
    printf("     its fader opens to %.4f, %.3f in one block at most\n", (double)was, (double)most);
    CHECK(ok && most < 0.13f && fabsf(was - 1) < 0.001f, "J4 fader up: it comes in without a step, and as loud as a deck with TRIM in the middle");
    ok = 1; for (k = 0; k < 300; k++) { blocks(1); ok &= sum_off(STRIP_GAIN) < 1e-6f && decks_own(); } CHECK(ok && xd_squeezed(0) == 1000, "J4 the master is all three, deck 1's channel has its own sound back every time, nothing was turned down");
    ok = 1; for (k = 0; k < 50; k++) { blocks(1); for (int s = 0; s < XD_BLOCK; s++) if (t_ears[s].l != g_c[s].l * STRIP_GAIN) ok = 0; } CHECK(ok, "J4 the headphones have it before its fader, as before");
    xd_fader(0, 0.5f); blocks(100); CHECK(sum_off(0.5f * STRIP_GAIN) < 1e-6f, "J5 half way: half");
    t_loud = -1.5f; t_knob[4] = t_knob[5] = 1.2f; xd_fader(0, 1); ok = 1; least = 1000;
    for (k = 0; k < 600; k++) { blocks(1); for (int s = 0; s < XD_BLOCK; s++) { float a[2] = { t_out[0][s].l + t_out[1][s].l, t_out[0][s].r + t_out[1][s].r }, b[2] = { t_sum[s].l, t_sum[s].r }; for (int c = 0; c < 2; c++) { float lim = fabsf(a[c]) > 1 / 1.2f ? fabsf(a[c]) : 1 / 1.2f; if (fabsf(b[c]) > lim * 1.00001f) ok = 0; } } ok &= decks_own(); int q = xd_squeezed(0); if (q < least) least = q; }
    printf("     three loud ones: deck C is turned down to %d of 1000\n", least);
    CHECK(ok && least < 900 && least >= 250, "J6 too loud together: only deck C is turned down, the sum stays whole, decks 1 and 2 have every bit of theirs");
    t_loud = 1; t_knob[4] = t_knob[5] = 1; blocks(3000); (void)xd_squeezed(0); blocks(50); CHECK(xd_squeezed(0) == 1000 && sum_off(STRIP_GAIN) < 1e-6f, "J6 quieter again: all of it is back");
    U32(t_chan[1], 0) = 5; t_wrong = 1; blocks(1); CHECK(sum_is_own() && decks_own(), "J7 a channel is not the known kind: nothing is added"); t_wrong = 0; blocks(100);
    CHECK(xd_load_path(0, g_path[1]) == XD_OK, "J8 LOAD while the room hears it is the rule's to refuse; the engine stops it"); for (k = 0; k < 600 && state(0) != XD_READY; k++) { t_round(64); usleep(5000); }
    for (k = 0; k < 100; k++) t_round(64);
    CHECK(!xd_join_heard(), "J8 and its fader went to zero with that"); xd_play(0, 1); blocks(8); ok = 1; for (k = 0; k < 100; k++) { blocks(1); ok &= sum_is_own(); } CHECK(ok && state(0) == XD_PLAYING, "J8 the new song plays, and the room hears nothing of it");
    xd_fader(0, 1); blocks(100); CHECK(xd_join_heard() && xd_start(0) == XD_W_BUSY && xd_count() == 0, "J9 off while the room hears it: it fades out first");
    for (k = 0; k < 100; k++) t_round(64); CHECK(!xd_join_heard() && sum_is_own() && xd_start(0) == XD_OK && !g_in && t_slot[0] == t_update && t_slot[2] == t_phones, "J9 then all hooks are out, and the master is as it was");
    for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
}
