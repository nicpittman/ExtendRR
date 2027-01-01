/* songstart.c -- ExtendRR: a song you load waits at its first beat, or its first bar.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * song_start = first beat | first bar. The player's own AUTO CUE does it all; we only say where (rr108.h SS_CODE):
 *   sound()  the one call in which AUTO CUE asks for the first sound: its answer is moved on to the beat. A memory cue, a cue that came with the song
 *            and INSTANT DOUBLES never ask, so they win as always.
 *   With AUTO CUE off the player looks for nothing and a paused deck stands at 0:00. For that deck, and only for it:
 *   asks()   the screen's side hears "AUTO CUE is on", so that it neither starts nor pauses the new song,
 *   there()  and the thread that loads calls the player's AUTO CUE as if it were on.
 * A deck that starts the new song by itself (it plays, is empty, or stands at a cue point somebody set) does so from 0:00 as before.
 *
 * All of it before the deck counts as loaded, so the sound thread sees no more than with AUTO CUE. Nothing here is on the sound thread. The setting is read
 * by the poll, the hooks see one word. song_start = stock from the start: not one word of the player is changed; later: the hooks only pass on.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/playerset.h"
#include "songstart.h"

#define GONE   (-1)                              /* the player's answers: another load came */
#define BROKEN (-4)                              /* it cannot be decoded there */
#define PL8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define PL32(a) (*(volatile uint32_t *)(uintptr_t)(a))

static volatile int g_how;                       /* SS_STOCK: every hook passes on */
static volatile int g_wait[2];                   /* this deck's next song is to wait: the screen's side says it, the load takes it */
static int g_set[2];                             /* +0xf14 there is from us; the load's thread of that deck alone */
static int g_ready, g_refused;

int xrr_songstart(void) { return g_how; }

static uint32_t player_of(int d)                 /* 0 = none */
{
    uint32_t pe, v[2], p, vt;
    if (d < 0 || d > 1 || rrp_peek_word(PE_CELL, &pe) || !pe || rrp_peek(pe + PE_PLAYERS, v, sizeof v) || v[1] < v[0] || (v[1] - v[0]) / 4 <= (uint32_t)d) return 0;
    return rrp_peek_word(v[0] + 4u * (uint32_t)d, &p) || !p || rrp_peek_word(p, &vt) || vt != PLE_VTBL ? 0 : p;
}
static int deck_of(uint32_t player) { return player && player == player_of(0) ? 0 : player && player == player_of(1) ? 1 : -1; }

/* ---------------------------------- the first sound becomes the beat --------- */
static int beat(void *ctx, uint32_t i, struct bm_beat *b) { return rrp_peek((uint32_t)(uintptr_t)ctx + 8u * i, b, sizeof *b); }
static int32_t pick(uint32_t player, int32_t at, int how)
{
    uint32_t bp = CALL(uint32_t (*)(uint32_t), A_PL_BEATPOS)(player), v[2]; int32_t off;
    if (!bp || rrp_peek(bp + BP_BEATS, v, sizeof v) || rrp_peek(bp + BP_OFFSET, &off, 4) || v[1] < v[0]) return -1;
    struct bm_grid g = { .read = beat, .ctx = (void *)(uintptr_t)v[0], .n = (v[1] - v[0]) / 8u, .offset_ms = off };
    return ss_pick(&g, at, CALL(int32_t (*)(uint32_t), A_PL_TOTLEN)(player), how);
}
static int go(uint32_t ac, uint32_t reader, uint32_t at)              /* as AUTO CUE goes to a memory cue */
{
    CALL(void (*)(uint32_t, uint32_t), A_PR_JUMP)(reader, at);
    return CALL(int (*)(uint32_t, const uint32_t *), A_AC_WAITRING)(ac, &at);
}
static int sound(uint32_t ac, const int *level, uint32_t *place)
{
    int r = CALL(int (*)(uint32_t, const int *, uint32_t *), SS_SOUND_FN)(ac, level, place), how = g_how;
    if (r || !how) return r;
    uint32_t player = PL32(ac), reader = PL32(ac + 4), was = *place;
    int32_t at = PL32(reader) == PCMR_VTBL ? pick(player, (int32_t)was, how) : -1;
    if (at < 0) { xrr_log("SONGSTART deck %d: at its first sound, %u ms: no beat near it", deck_of(player) + 1, was / 441 * 10); return r; }
    if ((uint32_t)at == was) return r;
    r = go(ac, reader, (uint32_t)at);
    if (r == GONE) return r;
    if (r) { xrr_log("SONGSTART deck %d: the beat at %d ms cannot be decoded, back to the first sound", deck_of(player) + 1, at / 441 * 10); return go(ac, reader, was); }
    *place = (uint32_t)at;
    xrr_log("SONGSTART deck %d: at %d.%03d s, the first %s; the first sound is at %u.%03u s", deck_of(player) + 1, at / 44100, at % 44100 * 10 / 441, how == SS_BAR ? "bar" : "beat",
            was / 44100, was % 44100 * 10 / 441);
    return 0;
}

/* ---------------------------------- AUTO CUE is off: a paused deck ----------- */
static int asks(void *engine, int d)             /* the screen's thread, at LOAD */
{
    int on = CALL(int (*)(void *, int), SS_ASKS_FN)(engine, d); uint32_t p;
    if (d < 0 || d > 1) return on;
    g_wait[d] = 0;
    if (on || !g_how || xrr_autoplay_get() == 1 || !(p = player_of(d))) return on;
    if ((!PL8(p + SS_PL_LOADED) && !PL8(p + SS_PL_LOADING)) || PL8(p + SS_PL_PLAY)) return on;       /* these start the song by themselves */
    if (PL8(p + SS_PL_ATCUE) && !PL8(p + SS_PL_AUTOSET)) return on;                                 /* so does one at somebody's cue point. At ours it waits */
    g_wait[d] = 1;
    return 1;
}
static void stand(uint32_t p, int d)
{
    uint32_t ac = PL32(p + SS_PL_AUTOCUE), reader = PL32(p + SS_PL_READER);
    if (PL8(p + SS_PL_DOUBLE) || PL8(p + SS_PL_GIVEN) || PL8(p + SS_PL_PLAY) || !ac) return;      /* PLAY came while it loaded: it plays from 0:00, as before */
    int level = (int)PL32(ac + SS_AC_LEVEL), r = CALL(int (*)(uint32_t, const int *), A_AC_SEARCH)(ac, &level);
    if (r == GONE) return;
    if (r) { CALL(void (*)(uint32_t, int32_t, int), A_PL_SETPOS)(p, 0, 0); xrr_log("SONGSTART deck %d: no cue (%d), at 0:00", d + 1, r); return; }
    if (PL8(p + SS_PL_PLAY)) {                    /* PLAY came just now: from there, and it is not stopped */
        uint32_t cue = CALL(uint32_t (*)(uint32_t, int), A_PR_GETCUE)(reader, 0);
        if (cue) CALL(void (*)(uint32_t, int32_t, int), A_PL_SETPOS)(p, (int32_t)PL32(cue + SS_CUE_AT), 0);
        return;
    }
    PL8(p + SS_PL_AUTOSET) = 1; g_set[d] = 1;     /* these two as eventLoadFile does after AUTO CUE */
    CALL(void (*)(uint32_t, int), A_PL_CUESTAND)(p, 1);
}
static int there(uint32_t reader, uint32_t track, int for_cue, int wait)         /* the deck's own thread, its song is read */
{
    int r = CALL(int (*)(uint32_t, uint32_t, int, int), SS_WAIT_FN)(reader, track, for_cue, wait), d = deck_of(track - SS_PL_TRACK);
    if (d < 0) return r;
    uint32_t p = track - SS_PL_TRACK;
    if (g_set[d]) { g_set[d] = 0; PL8(p + SS_PL_AUTOSET) = 0; }       /* with AUTO CUE off nobody else takes it back, and TRACK SEARCH looks at it */
    /* a load that was cut short by the next one leaves the mark: it is that one's by now */
    if (!r && __atomic_exchange_n(&g_wait[d], 0, __ATOMIC_ACQ_REL) && g_how) stand(p, d);
    return r;
}

/* ---------------------------------- the module ------------------------------ */
static int wanted(void)
{
    char v[16] = "";
    if (!xrr_mods_on() || !xrr_cfg("song_start", v, sizeof v)) return SS_STOCK;
    return !strcmp(v, "first beat") || !strcmp(v, "beat") ? SS_BEAT : !strcmp(v, "first bar") || !strcmp(v, "bar") ? SS_BAR : SS_STOCK;
}
static int words(void)
{
    static const uint32_t C[][2] = { SS_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w = 0;
        if (!rrp_peek_word(C[i][0], &w) && w == C[i][1]) continue;
        xrr_log("SONGSTART_REFUSED 0x%x holds %08x, expected %08x", (unsigned)C[i][0], (unsigned)w, (unsigned)C[i][1]);
        return 0;
    }
    return 1;
}
static int hooks(void)                           /* 1 = all three. In this order: each one alone changes nothing without the ones before it, and all pass on until g_how says otherwise */
{
    return !xrr_call_hook_plain(SS_SOUND_SITE, SS_SOUND_FN, (void *)sound) && !xrr_call_hook_plain(SS_WAIT_SITE, SS_WAIT_FN, (void *)there) &&
           !xrr_call_hook_plain(SS_ASKS_SITE, SS_ASKS_FN, (void *)asks);
}
static int start_init(void) { return words() ? 0 : -1; }
static void start_poll(void)
{
    int how = wanted();
    if (how && !g_ready && !g_refused) {
        if (hooks()) { g_ready = 1; xrr_log("SONGSTART ready"); } else { g_refused = 1; xrr_log("SONGSTART_REFUSED a call is not the known one"); }
    }
    if (!g_ready) how = SS_STOCK;
    if (how != g_how) { g_how = how; xrr_log("SONGSTART %s, from the next load", how == SS_BAR ? "at the first bar" : how == SS_BEAT ? "at the first beat" : "as stock"); }
}
static void start_live(int on) { (void)on; start_poll(); }
const xrr_module xrr_mod_songstart = { .name = "song_start", .init = start_init, .poll = start_poll, .dynamic = 1, .live = start_live };
