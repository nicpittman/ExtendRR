/* gain.c -- ExtendRR: trim helper and auto gain. How loud the next song is beside the one that is heard.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * trim_helper = show: only when the deck that comes in is clearly too loud or too quiet (FAR): "DECK 2: TRIM -4 DB" stands in the last line of
 *               CDJ View, counted with both TRIM knobs as they are, until it is near or the deck is heard. While a hand turns that knob, and
 *               AWAKE_MS after, it counts all the way to TRIM OK.
 *             = auto: besides, a song gets a correction of its own to one loudness for all, - 6 to + 4 dB, once: when it is known how loud it is
 *               and nothing of its deck is heard. Never while it is. The TRIM knob works on top of it as ever.
 * How loud a song is comes from the waveform that is in memory anyway (loud.h). The correction goes in where the channel reads its deck's
 * sound, before TRIM (as an extra deck does, ../decks/xd_out.c): no value of the player is written, and headphones, meter and a recording
 * have it like the room. Off, all mods off, another song: back to the song as it is.
 */
#include <stdio.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "../wave/wave.h"
#include "gain.h"
#include "gain_dsp.h"
#include "loud.h"
#include "../automix/fade.h"
#include "../decks/decks.h"

XRR_MAY_LACK(xrr_fade_init);               /* ../automix/fade.c: the hook in the channel */
XRR_MAY_LACK(xd_seat);                    /* ../decks/xd_out.c: an extra deck is in this deck's place */

static struct gain_ch g_ch[2] = { { 1, 1, 0, { 0 } }, { 1, 1, 0, { 0 } } };
static int g_hook;                               /* 1 = the correction can go in, -1 = not on this player */
enum { OFF, SHOW, AUTO };
static struct { uint32_t gen; int lufs, gain, trim, open; } g_song[2] = { { 0, LOUD_NONE, 0, LOUD_NONE, 0 }, { 0, LOUD_NONE, 0, LOUD_NONE, 0 } };   /* the poll thread's. gain: dB x 100. open: AUTO has not looked at it */
static volatile int g_say = -1, g_say_db;        /* deck, dB x 100 */

/* ------------------------------- audio thread ---------------------------- */
uint32_t xrr_gain_in(uint32_t nr, int n)
{
    if (nr > 1 || n != GAIN_MOST || __atomic_load_n(&g_hook, __ATOMIC_RELAXED) != 1 || (xd_seat && xd_seat((int)nr))) return 0;
    uint32_t entry = U32(MIXCH_ROUTE + 4 * nr, 0), sound = entry ? U32(entry, ROUTE_SOUND) : 0;
    if (!sound) return 0;
    const float *own = (const float *)(uintptr_t)sound, *is = gain_run(&g_ch[nr], own, n);
    if (is == own) return 0;
    U32(entry, ROUTE_SOUND) = (uint32_t)(uintptr_t)is;
    return sound;
}
void xrr_gain_out(uint32_t nr, uint32_t sound) { U32(U32(MIXCH_ROUTE + 4 * nr, 0), ROUTE_SOUND) = sound; }

/* -------------------------------- our thread ------------------------------ */
static int wanted(void)
{
    char v[8];
    return !xrr_mods_on() || !xrr_cfg("trim_helper", v, sizeof v) ? OFF : !strcmp(v, "auto") ? AUTO : !strcmp(v, "show") || !strcmp(v, "on") ? SHOW : OFF;
}
static void hook(void)
{
    static const uint32_t W[][2] = { MIXCH_CODE };
    if (g_hook) return;
    int ok = xrr_fade_init && !xrr_fade_init();
    for (unsigned i = 0; ok && i < sizeof W / sizeof *W; i++) { uint32_t w = 0; ok = !rrp_peek_word(W[i][0], &w) && w == W[i][1]; }
    if (!ok) xrr_log("TRIM_REFUSED the channel is not the player's own: AUTO only shows what to turn");
    __atomic_store_n(&g_hook, ok ? 1 : -1, __ATOMIC_RELEASE);
}
static void correct(int d, int db, int ms)       /* dB x 100 */
{
    if (g_song[d].gain == db) return;
    g_song[d].gain = db; gain_to(&g_ch[d], db ? cfx_exp2((float)db / 602.06f) : 1.0f, ms);
}
static void look(int d, int how, int heard)
{
    struct xrr_wave_bands w;
    if (xrr_wave_hold(d, &w)) {                  /* no song, or not read yet: whatever comes now starts as it is */
        if (g_song[d].gen) { g_song[d].gen = 0; g_song[d].lufs = LOUD_NONE; }
        if (!heard) correct(d, 0, 20);
        return;
    }
    if (w.gen != g_song[d].gen || g_song[d].lufs == LOUD_NONE) {
        int first = w.gen != g_song[d].gen;
        g_song[d].gen = w.gen; g_song[d].lufs = first ? loud_of(w.bands, w.count) : LOUD_NONE; g_song[d].open = 1;
        if (first && !heard) correct(d, 0, 20);
        if (first && g_song[d].lufs != LOUD_NONE) xrr_log("TRIM deck %d: this song is at %d.%d LUFS", d + 1, g_song[d].lufs / 100, (g_song[d].lufs < 0 ? -g_song[d].lufs : g_song[d].lufs) / 10 % 10);
    }
    xrr_wave_release();
    if (how != AUTO || !g_song[d].open || g_song[d].lufs == LOUD_NONE) return;
    g_song[d].open = 0;                          /* once for each song: heard already, it stays as it is */
    if (heard || g_hook != 1) { xrr_log("TRIM deck %d: %s, it stays as it is", d + 1, heard ? "heard already" : "no way in"); return; }
    int db = LOUD_COMMON - g_song[d].lufs; db = db > 400 ? 400 : db < -600 ? -600 : db;
    correct(d, db, 300); xrr_log("TRIM deck %d: %s%d.%d dB by itself", d + 1, db < 0 ? "-" : "+", (db < 0 ? -db : db) / 100, (db < 0 ? -db : db) / 10 % 10);
}
static void says(int d, int db)                  /* the short word, where no view has the line; and when the knob arrives */
{
    static int said_d = -1, was; char t[16];
    if (d < 0) { if (said_d >= 0 && was > LOUD_OK) was = 0; said_d = -1; return; }
    int off = db > 0 ? db : -db;
    if (off <= LOUD_OK) { if (said_d == d && was > LOUD_OK) xrr_say_deck(d, "TRIM OK"); }
    else if (said_d != d || was <= LOUD_OK) { snprintf(t, sizeof t, "TRIM %+d DB", (db + (db > 0 ? 50 : -50)) / 100); xrr_say_deck(d, t); }
    said_d = d; was = off;
}
#define FAR      300                             /* dB x 100: a smaller difference is not worth a message */
#define FAR_GONE 250                             /* and a message goes below this, so that it does not flicker */
#define AWAKE_MS 4000
static int turned(int d, int trim, long now)     /* that deck's TRIM moved a moment ago. The first value read is no turn */
{
    static int rest[2] = { LOUD_NONE, LOUD_NONE }; static long at[2];
    if (trim == LOUD_NONE || rest[d] == LOUD_NONE) { rest[d] = trim; at[d] = 0; }
    else if (trim - rest[d] > 20 || rest[d] - trim > 20) { rest[d] = trim; at[d] = now | 1; }      /* 0.2 dB: a resting knob trembles less */
    return at[d] && now - at[d] < AWAKE_MS;
}
static void gain_poll(void)
{
    static int far; const long now = xrr_now_ms(); int awake[2];
    static int was; int how = wanted(), who = -1, db = LOUD_NONE; struct loud_deck k[2];
    if (how == OFF) { if (was) { for (int d = 0; d < 2; d++) { correct(d, 0, 1000); g_song[d].gen = 0; g_song[d].lufs = LOUD_NONE; } __atomic_store_n(&g_say, -1, __ATOMIC_RELEASE); says(-1, 0); } was = OFF; return; }
    if (how == AUTO) hook();
    if (how == SHOW && was == AUTO) for (int d = 0; d < 2; d++) correct(d, 0, 1000);
    if (how == AUTO && was != AUTO) for (int d = 0; d < 2; d++) g_song[d].open = 1;
    was = how;
    for (int d = 0; d < 2; d++) {
        struct rrp_mix m = { 0 }; float trim = 0;
        int mix = !rrp_deck_mix(d, &m), run = rrp_deck_may_play(d), open = !mix || m.level > 0;      /* not known = as if it were heard */
        k[d].heard = (uint8_t)(run && mix && m.level > 40); k[d].silent = (uint8_t)!(run && open);
        look(d, how, !k[d].silent);
        k[d].lufs = g_song[d].lufs == LOUD_NONE ? LOUD_NONE : g_song[d].lufs + g_song[d].gain;
        k[d].trim = rrp_deck_trim(d, &trim) ? LOUD_NONE : loud_db(trim); awake[d] = turned(d, k[d].trim, now);
    }
    db = loud_ask(k, &who); if (db != LOUD_NONE && !awake[who]) { const int off = db < 0 ? -db : db; if (off < (far == who + 1 ? FAR_GONE : FAR)) db = LOUD_NONE; }
    far = db == LOUD_NONE ? 0 : who + 1;
    __atomic_store_n(&g_say_db, db, __ATOMIC_RELAXED);
    __atomic_store_n(&g_say, db == LOUD_NONE ? -1 : who, __ATOMIC_RELEASE);
    says(db == LOUD_NONE ? -1 : who, db);
}
int xrr_gain_says(char *t, size_t cap)
{
    int d = __atomic_load_n(&g_say, __ATOMIC_ACQUIRE), db = __atomic_load_n(&g_say_db, __ATOMIC_RELAXED);
    if (d < 0 || (db <= LOUD_OK && db >= -LOUD_OK)) return -1;
    snprintf(t, cap, "TRIM %+d DB", (db + (db > 0 ? 50 : -50)) / 100);
    return d;
}

static int gain_init(void) { return xrr_wave_reader(); }
static void gain_live(int on) { (void)on; gain_poll(); }
const xrr_module xrr_mod_trim_helper = { .name = "trim_helper", .init = gain_init, .poll = gain_poll, .dynamic = 1, .live = gain_live };
