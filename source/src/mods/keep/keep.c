/* keep.c -- ExtendRR: a song that is loaded stays in memory, so its stick may go.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * keep_songs = on: the file of each deck's song is copied into memory in the background, a piece at a time and only while no deck and
 * no Deck 3 needs the stick, and no film. The deck reads the copy, whatever the format: it is the file, not the sound. When the stick is pulled or
 * stopped with USB STOP, the deck plays on, its cues and loops too, instead of the few beats of the stock EMERGENCY LOOP. One that only stands keeps its
 * song at USB STOP when all of it is here.
 *
 * Who gets how much (plan): a deck that plays its whole song, MASTER first, else the one that plays longer. A deck that only stands gets
 * what it needs for its first half minute, and all the rest when no deck that plays wants it: the first to give back. In which order: what
 * each deck needs at once, then 8 MB on for each, then the rest of one after the other (kp_wants). One that has stopped keeps what it has. A
 * song goes out of memory as soon as its deck lets go of it. When there is more room than all that needs, a long song gets it, and gives it back
 * as soon as another deck wants it. Of a song that is not here as a whole the places its hot cues lead to come before what is far ahead.
 * What a deck does when its song is not all here is in keep_rescue.c. A stick that comes back is read again (kp_look_back). While the
 * player records, which it does to USB2 and nowhere else, a song of USB2 is not copied: the recording has that stick. When the copying looks
 * like trouble for a deck, it ends by itself (keep_limit.c). Whenever
 * something is not certain (another program version, no place for a loop) the player does what it always did.
 *
 *   keep_songs = off / on     off: nothing is hooked, nothing is in memory. Switched off later: the memory goes back, except the song
 *                             of a deck whose stick is gone, until another one is loaded
 *   rescue_says  = clear / sign only / silent     how much of it the screens show (keep_sign.c)
 *   rescue_stock = off / on   on: also while all mods are off
 *   rescue_jump  = off / on   on: TRACK SEARCH back to the beginning is a jump in memory (keep_jump.c), and the same song loaded again is not copied again
 *   rescue_screen = off / on  on: after USB STOP the player's own screen keeps title and waveform of a deck that plays on, as it does for a pulled stick
 *   rescue_share = off / on   on: a whole, verified file on both decks has one copy; the last deck to let go frees it. Off by default
 *
 * Who does what is in keep_core.h. Nothing here runs on the audio thread, and nothing is written to the stick.
 */
#include <poll.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/meminfo.h"
#include "../../platform/peek.h"
#include "../../platform/stockui.h"
#include "../decks/xd_look.h"
#include "../../ask/warn.h"
#include "keep.h"
#include "keep_beat.h"
#include "keep_core.h"
#include "keep_find.h"
#include "keep_limit.h"
#include "keep_rescue.h"
#include "keep_sign.h"
#include "keep_stop.h"
#include "../../ask/busy.h"
#include "../../ask/open_library.h"
#include "../deckc/deckc.h"

/* In pieces of 64 KB, 16 to the MB. All songs together: KP_STORE, 128 MB */
#ifndef ONE_SONG
#define ONE_SONG  1280u                          /* 80 MB: a longer song is kept whole only with what nobody else wants */
#define LONG_SONG 512u                           /* 32 MB of it instead, which go along with the place it plays. WAV: two and a half minutes ahead */
#define SECOND    256u                           /* 16 MB that a second deck that plays has for certain */
#endif
#ifndef LEAVE_MB
#define LEAVE_MB  80                             /* free memory that stays */
#define LOW_MB    50                             /* less than this: what is here gets less, too */
#endif
#ifndef LEAST_MB
#define LEAST     128u                           /* 8 MB: what every deck that plays gets first, a minute of a FLAC around its place ... */
#define LEAST_MB  64                             /* ... and for that alone this much free memory is enough. The extra decks go down to 60 MB while they load */
#endif
#ifndef KEEP_SPARE
#define KEEP_SPARE 1                             /* a long song may have what nobody else wants */
#endif
#define PIN_BACK  22050                          /* a hot cue: from half a second before it, frames */
#define PIN_ON    441000                         /* to 10 s behind it, so that a loop fits in there. One that is a loop: to its end, too */
#define LOOK_MS   100
#define QUIET_MS  15                             /* the player has read nothing for so long */
#define QUIET_FULL 3                             /* and when each deck has 15 s decoded: two WAVs read every 35 ms, two of 24 bit and 96 kHz every 10, and a read of ours among theirs is nothing to them then */
#define PLENTY_AT 661500                         /* those 15 s, frames */
#define REC_KIND  3                              /* USB2: only the second UsbStorageManager calls prepareRecording (0x296214, 0x296794), and that one is USB2 (0x294390) */

static int g_hooked, g_gone_hooked, g_refused, g_thread, g_pipe[2] = { -1, -1 };
static int g_on, g_share;                        /* the settings, for all threads */
static int g_reading; static long g_read_at;     /* the player's own reads: how many now, when the last one ended */
static int g_rank[2];                            /* the plan's: 0 = this deck first */
static int g_quiet = QUIET_MS;                   /* the keeper's: how long the player has to have read nothing */
static kp_stock o_read;
static void *(*o_d0)(void *);
static int   (*o_unload)(uint32_t mgr, int deck);
static void  (*o_mute)(uint32_t player, int on, int kind);
static int   (*o_emloop)(int deck);
static int   (*o_detach)(int usb, int pulled);
static int   g_screen;                           /* rescue_screen: 1 = on */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define MB(pieces) (((unsigned)(pieces) + 8u) / 16u)

/* ---- in the player's threads ---- */
/* How long a stick keeps the player waiting, for the log: USB1, USB2, and each while it records. The player reads these anyway */
#define SLOW_MS   100
static struct { uint32_t n, ms, worst, slow; } g_took[2][2];
static int g_rec, g_rec_told;                    /* the player records, always to USB2; and somebody was told what that means for a song of that stick */
static int stock_read(void *s, void *buf, int n)
{
    long t0 = xrr_now_ms(); struct kp_song *k = kp_find((uint32_t)(uintptr_t)s); int kind = k ? GET(k->kind) : 0;
    __atomic_add_fetch(&g_reading, 1, __ATOMIC_SEQ_CST);
    int r = o_read(s, buf, n); long now = xrr_now_ms();
    SET(g_read_at, now);
    if (kind == 2 || kind == 3) {
        uint32_t ms = (uint32_t)(now - t0), *w = &g_took[kind - 2][GET(g_rec)].worst;
        __atomic_add_fetch(&g_took[kind - 2][GET(g_rec)].n, 1, __ATOMIC_RELAXED); __atomic_add_fetch(&g_took[kind - 2][GET(g_rec)].ms, ms, __ATOMIC_RELAXED);
        if (r > 0) kl_players(kind, ms, now);
        if (ms > SLOW_MS) __atomic_add_fetch(&g_took[kind - 2][GET(g_rec)].slow, 1, __ATOMIC_RELAXED);
        if (ms > __atomic_load_n(w, __ATOMIC_RELAXED)) __atomic_store_n(w, ms, __ATOMIC_RELAXED);      /* two decks at once: one of them may be lost, it is a line in the log */
    }
    __atomic_sub_fetch(&g_reading, 1, __ATOMIC_SEQ_CST);
    return r;
}
static int h_read(void *s, void *buf, int n) { kf_reads((uint32_t)(uintptr_t)s); return kp_read((uint32_t)(uintptr_t)s, buf, n, stock_read); }
static void *h_d0(void *s) { kf_closed((uint32_t)(uintptr_t)s); kp_closed((uint32_t)(uintptr_t)s); return o_d0(s); }

/* ---- what protects each deck now: the keeper's word, for the screens and for the log when a stick goes ---- */
enum { KB_NOTHING, KB_LOST, KB_FAILED, KB_RECORDS, KB_ROOM, KB_STICK, KB_BUSY, KB_DECK3, KB_FILM, KB_LATE, KB_STOPPED };
static const char *const KB_WORDS[] = { "", "its file is not known", "the copy failed", "USB2 records", "no memory free", "the stick does not answer", "a deck needs the stick", "Deck 3 loads", "a film plays from the stick", "the copy is late", "copying is paused for two minutes" };
static int g_bare[2], g_song[2];                 /* why nothing protects this deck's song (KB_), 0 = something does or there is none; it has a song */
static int g_last_kind[2]; static uint32_t g_last_id[2];      /* xrr_keep_sounds: what its load record said last */
static uint32_t g_own_id[2];                     /* kr_own: the song's number in its load record when its stick went */
static int g_part[2] = { -1, -1 };               /* a part of it is here: so many seconds from where it plays; -1 = not so */

/* What this deck does when its stick goes now: 1 = plays on to the end, 2 = as far as its song is here, 3 = as far as it is decoded, 4 = the same, and we
 * know nothing of its song: its load record stays, so that no screen shows an empty deck while it sounds, 0 = as on a stock player. USB STOP while no deck plays
 * from that stick: a song that is here as a whole stays on its deck, ready to play; any other goes the stock way and out of memory */
static int stays(int deck, int kind, int pulled)
{
    struct kp_song *k = kp_of(deck, kind);
    if (!k && !kp_of(deck, 0)) return kr_is_own(deck) || (GET(g_on) && pulled && kp_plays(deck) && kr_can(deck) && kf_from(deck, kind)) ? 4 : 0;      /* the manager asks both decks, whatever they play */
    if (!k || (!GET(g_on) && !GET(k->gone))) return 0;
    if (!pulled && !GET(k->gone)) { int n = 0; for (int d = 0; d < 2; d++) n += kp_plays(d) && kp_of(d, kind); if (!n && !kp_whole(k)) return 0; }
    int r = kp_ready(deck, kind);
    return r ? r : GET(k->gone) || (kp_plays(deck) && kr_can(deck)) ? 3 : 0;
}
/* USB STOP and a stick that was pulled both come here, once for each deck. Our answer is the one the player gives when its
 * emergency loop runs: the deck keeps its song and the rest of the stick's way out goes on at once */
XRR_MAY_LACK(xd_stick_goes);      /* ../decks: not in every test */
XRR_MAY_LACK(xrr_openlib_goes);
static int h_unload(uint32_t mgr, int deck)
{
    if (deck != 0 && deck != 1) return o_unload(mgr, deck);
    int kind = (int)U32(mgr, USM_KIND), asked = U8(mgr, USM_STEP + deck) == 1, how = U8(mgr, USM_STEP + deck) == 1 && !(U8(mgr, USM_FLAGS) & 2) ? stays(deck, kind, U32(mgr, USM_STATE) == USM_PULLED) : 0;
    const int pulled = U32(mgr, USM_STATE) == USM_PULLED;
    if (asked && deck == 0) {       /* decks 3 and 4, and Open Library: what is still being read lets go of its file */
        if (xd_stick_goes) xd_stick_goes(kind);
        if (xrr_openlib_goes) xrr_openlib_goes(kind);
        ku_goes(kind, pulled);
    }
    if (how == 4) { uint32_t state, id; int its; unsigned mark = kp_mark(); SET(g_own_id[deck], rrp_deck_rec(deck, &state, &its, &id) ? 0 : id); kr_own(deck, kind); kp_shut(deck, mark, kf_stream(deck)); }
    if (how && (how == 4 || kp_gone(deck, kind, how == 3))) {
        U8(mgr, USM_STEP + deck) = 2;
        xrr_log("KEEP deck %d %s, step %d%s: its stick (%s) goes, %s", deck + 1, kp_plays(deck) ? "plays on" : "keeps its song", how == 4 ? 3 : how, how == 4 ? " with what the player itself has" : "", kind == 2 ? "USB1" : "USB2", pulled ? "pulled" : "USB STOP");
        CALL(void (*)(uint32_t, int, int), UIP_EMRESULT)(U32(mgr, USM_PLAYER + sizeof(uint32_t) * (unsigned)deck), 1, 1);
        return 0;
    }
    struct kp_song *k = kp_of(deck, 0); int its = k ? GET(k->kind) : 0, held = k ? (int)GET(k->held) : 0, why = k ? GET(k->why) : 0;
    kp_leave(deck, kind); kl_new(kind);
    int beats = kr_length(!GET(g_on) ? 0 : (kp_is_gone(0) ? 0 : 1) | (kp_is_gone(1) ? 0 : 2));      /* it may loop now: as long as fits */
    if (asked) xrr_log("KEEP deck %d: %s goes (%s), the deck does as on a stock player, its loop %d beats: %s; %u MB of it here, %d ms decoded", deck + 1, kind == 2 ? "USB1" : "USB2", U32(mgr, USM_STATE) == USM_PULLED ? "pulled" : "USB STOP", beats,
        !GET(g_song[deck]) ? "it has no song" : !GET(g_on) ? "Song rescue is off" : (k && its != kind) || (!k && !kf_from(deck, kind)) ? "its song is not from this stick" : U8(mgr, USM_FLAGS) & 2 ? "the player goes to standby" : !k || GET(g_bare[deck]) == KB_LOST ? KB_WORDS[KB_LOST]
        : why ? kp_word(why) : !kp_plays(deck) ? "it does not play" : "not enough of it is in memory", MB(held), kp_ahead(deck) * 10 / 441);
    return o_unload(mgr, deck);
}
static void h_mute(uint32_t player, int on, int kind)        /* the press of USB STOP: a deck that plays on is not muted for it */
{
    int ch = U8(player, UIP_CHANNEL), how = 0;
    if (!(on & 0xff)) ku_released(); else if (ch == 1 || ch == 2) { how = stays(ch - 1, kind & 0xff, 0); if (GET(g_on)) ku_pressed(ch - 1, kind & 0xff, how); }
    if (how) return;
    o_mute(player, on, kind);
}
static int plays_on(int deck) { return kp_is_gone(deck) || kr_is_own(deck); }      /* or stands, with its song here */
static int h_emloop(int deck) { return (deck == 0 || deck == 1) && plays_on(deck) ? 1 : o_emloop(deck); }
/* USB STOP, too, then asks the question above before it empties a deck. A deck whose song is not here says no, and is emptied as ever */
static int plays_from(int deck, int kind) { return (kp_is_gone(deck) && kp_of(deck, kind)) || kr_is_own(deck) == kind; }
static int h_detach(int usb, int pulled)
{
    const int kind = usb == 1 ? 2 : 3;                       /* the other stick's songs are no reason */
    return o_detach(usb, (pulled & 0xff) || (GET(g_screen) && (plays_from(0, kind) || plays_from(1, kind))));
}

/* ---- the keeper: which songs, how much of each, and what goes back ---- */
static int mem_left(void) { int m = xd_mem_left_mb(); return m < 0 ? 0 : m; }        /* cannot tell: then nothing is kept */
/* A deck has a song when its load record says so (18), or when it plays all the same: 1 and 6 are empty, 7 loads, 19 found no file */
static int loaded(int d, uint32_t state) { return state == RRP_DECK_LOADED || (!rrp_deck_bare(state) && state != RRP_DECK_LOADING && state != RRP_DECK_NO_FILE && kp_plays(d)); }
#define LOST_MS 1500                             /* so long the player may take from "loaded" to a stream we know */
static struct { uint32_t was, id; long since, thin, said_at; int said; char how[150]; } g_look[2];      /* thin: since then too little is here for the deck to go on */
static int went_wrong(int why) { return why && why != KP_W_OFF && why != KP_W_LEFT && why != KP_W_NEXT; }      /* the others are what was asked for, or its stick has gone already */
/* What the copy waits for changes ten times a second when a deck, a loading Deck 3 and a film share a stick: one line for all of that in half a minute */
#define SAY_MS  30000
static int waiting(int why) { return why == KB_STICK || why == KB_BUSY || why == KB_DECK3 || why == KB_FILM || why == KB_LATE; }
static int just_said(int d, int why)
{
    long now = xrr_now_ms(); int said = g_look[d].said;
    if (said == why || (waiting(said) && waiting(why) && now - g_look[d].said_at < SAY_MS)) return 1;
    g_look[d].said_at = now; return 0;
}
static void bare(int d, int why, const char *how)      /* nothing protects this song, and once for each reason somebody hears of it */
{
    SET(g_bare[d], why);
    if (just_said(d, why) && (why != KB_LOST || !strcmp(how, g_look[d].how))) return;
    int first = !g_look[d].said; g_look[d].said = why; snprintf(g_look[d].how, sizeof g_look[d].how, "%s", how);
    xrr_log("KEEP deck %d: NOT PROTECTED, %s: %s", d + 1, KB_WORDS[why], how);
    const int rec = why == KB_RECORDS;
    if (first && !(rec && g_rec_told) && xrr_keep_talks() == KEEP_SAYS_CLEAR) {      /* while the player records: once in each recording, not with every song */
        struct xrr_warn w = { d ? "bare 2" : "bare 1", XRR_WARN_INFO, d + 1, "SONG NOT PROTECTED",
            rec ? "This stick is recording. Leave it in." : "Song rescue cannot copy it. Leave the stick in.", 8000 };
        xrr_warn_say(&w); if (rec) g_rec_told = 1;
    }
}
static void look(void)                           /* a new song on a deck */
{
    static struct kf_song f; long now = xrr_now_ms();
    for (int i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].used) && GET(kp_songs[i].stream) && GET(kp_songs[i].state) == KP_FAILED && GET(kp_songs[i].why) == KP_W_OFF) kp_forget(&kp_songs[i]);      /* switched on again */
    for (int d = 0; d < 2; d++) {
        uint32_t state, id; int kind; unsigned mark = kp_mark();
        int known = !rrp_deck_rec(d, &state, &kind, &id), there = known && loaded(d, state); SET(g_song[d], there);
        if (kr_is_own(d) && (!known || state == RRP_DECK_LOADING || state == RRP_DECK_NO_FILE || (state == RRP_DECK_LOADED && id != GET(g_own_id[d])))) kr_own(d, 0);
        if (kr_is_own(d)) { if (GET(g_bare[d])) xrr_warn_done(d ? "bare 2" : "bare 1"); SET(g_bare[d], 0); continue; }      /* its stick has gone: "leave it in" helps nobody any more */
        if (!there) { if (GET(g_bare[d]) || g_look[d].said) xrr_warn_done(d ? "bare 2" : "bare 1"); memset(&g_look[d], 0, sizeof g_look[d]); SET(g_bare[d], 0); continue; }
        if (!g_look[d].since || g_look[d].id != id) { memset(&g_look[d], 0, sizeof g_look[d]); g_look[d].id = id; g_look[d].since = now; SET(g_bare[d], 0); SET(g_part[d], -1); }
        if (!kf_deck(d, &f)) { g_look[d].was = 0; if (now - g_look[d].since >= LOST_MS) bare(d, KB_LOST, f.how); continue; }
        struct kp_song *k = kp_find(f.stream);
        if (!k && (k = kp_again(mark, f.stream, d, f.kind, f.size))) { SET(k->page, f.page); xrr_log("KEEP deck %d: the same song again, %u of %u MB of it are still here: compared with the stick", d + 1, MB(GET(k->held)), MB(GET(k->pieces))); }
        int own_waits = !k && kp_hold && kp_again_waits(d, f.kind, f.size);
        if (!k && !own_waits && GET(g_share) && (k = kp_share(mark, f.stream, d, f.kind, f.size))) { SET(k->page, f.page); xrr_log("KEEP deck %d: the other deck has the whole song, %u MB: comparing before its copy is shared", d + 1, MB(GET(k->pieces))); }
        if (!k && (k = kp_take(mark, f.stream, d, f.kind, f.size))) SET(k->page, f.page);
        if (k) SET(k->id, id);
        if (!k) { if (now - g_look[d].since >= LOST_MS) bare(d, KB_LOST, "no place for one more song"); continue; }      /* or the player let go of it just now: then it is another one the next time */
        if (g_look[d].was != f.stream) {
            if (went_wrong(GET(k->why))) bare(d, KB_FAILED, kp_word(GET(k->why)));
            else if (GET(k->state) != KP_FAILED) { xrr_log("KEEP deck %d: %u KB from %s: the copy begins", d + 1, (unsigned)(f.size / 1024), f.how); g_look[d].said = 0; SET(g_bare[d], 0); }
        }
        else for (int i = 0; i < KP_SONGS; i++)      /* the deck has another song for 100 ms now, and the player still holds the old one */
            if (GET(kp_songs[i].used) && &kp_songs[i] != k && GET(kp_songs[i].stream) && GET(kp_songs[i].deck) == d) kp_fail(&kp_songs[i], KP_W_NEXT);
        g_look[d].was = f.stream;
    }
}
/* A copy that does not come on although something is missing: that is said, too, with what it waits for. And as long as not even a little of what comes
 * next is here, the song is not protected */
#define STILL_MS 4000
#define LATE_MS  20000
static int g_waits;                              /* the reader's: what the stick was busy with when it looked last, KB_BUSY, KB_DECK3 or KB_FILM; 0 = it was not */
static void stands_still(struct kp_song *k, long now)
{
    int d = GET(k->deck) & 1, ready = kp_ready(d, 0), state = GET(k->state); long last = GET(k->got) > k->since ? GET(k->got) : k->since; char t[100];
    if (kp_of(d, 0) != k || GET(k->gone)) return;
    int part = ready == 2 && state == KP_COPY ? (kp_frame_of(d, GET(k->page), kp_end(k) * KP_PIECE, GET(k->size)) - kp_place(d)) / 44100 : -1; SET(g_part[d], part);
    if (state == KP_FAILED) { if (went_wrong(GET(k->why))) bare(d, KB_FAILED, kp_word(GET(k->why))); return; }
    if (ready) { g_look[d].thin = 0; SET(g_bare[d], 0); if (ready == 1) g_look[d].said = 0; } else if (!g_look[d].thin) g_look[d].thin = now;      /* as after a jump, for a moment */
    if (state != KP_COPY || now - last < STILL_MS || (GET(k->cap) && !kp_wants(k))) {
        if (!ready && GET(k->cap) && now - g_look[d].thin > LATE_MS) bare(d, KB_LATE, "for 20 s too little of it was in memory");
        return;
    }
    int why = !GET(k->cap) ? KB_ROOM : kl_stopped(GET(k->kind), now) ? KB_STOPPED : GET(g_rec) && GET(k->kind) == REC_KIND ? KB_RECORDS : GET(k->slow) || now < GET(k->again) ? KB_STICK : GET(g_waits) ? GET(g_waits) : KB_LATE;
    snprintf(t, sizeof t, "%u of %u MB here, nothing new for %ld ms, %d MB free", MB(GET(k->held)), MB(GET(k->pieces)), now - last, mem_left());
    /* ready == 1: all that comes is here, the deck plays to its end without the stick. Only what it has played is missing: nothing to say */
    if (!ready) bare(d, why, t); else if (ready == 2 && !just_said(d, why)) { g_look[d].said = why; xrr_log("KEEP deck %d: the copy waits, %s: %s", d + 1, KB_WORDS[why], t); }
}
static uint32_t less(uint32_t a, uint32_t b) { return a < b ? a : b; }
static void wake(void) { char c = 0; if (g_pipe[1] >= 0 && write(g_pipe[1], &c, 1) < 0) { } }      /* full: then it is awake */
static int g_ask, g_answer, g_ask_mb;            /* xrr_keep_room: number of the last question, and of the last one that was answered */
void xrr_keep_room(int mb)
{
    if (!GET(g_thread) || mb <= 0) return;
    int had = mem_left(), enough = had >= mb + LEAVE_MB; long t0 = xrr_now_ms(); uint32_t held = kp_held();
    if (had + (int)(held + 15) / 16 < mb - 2 + LEAVE_MB) return;       /* not even with all that is held: the load is refused, and the decks have lost nothing for it */
    SET(g_ask_mb, mb); int nr = __atomic_add_fetch(&g_ask, 1, __ATOMIC_SEQ_CST); wake();
    if (enough) return;                          /* it is there: nobody waits for anything */
    for (int i = 0; i < 1000 && GET(g_answer) - nr < 0; i++) usleep(2000);       /* some hundred ms. Too short a wait, and a song that fits would be refused */
    uint32_t now = kp_held();
    xrr_log("KEEP an extra deck wants %d MB, %d MB were free: %u MB given back in %ld ms, %u MB held, %d MB free now", mb, had, MB(held > now ? held - now : 0), xrr_now_ms() - t0, MB(now), mem_left());
}
static long g_ask_at;                             /* the keeper's: when an extra deck asked last */
static int for_extra(long now)                   /* MB: what the extra decks have not read yet of the songs they asked for */
{
    static struct xd_info x; static int nr, most, last; static long since; int mb = GET(g_ask_mb), left = 0;
    if (nr != GET(g_ask)) { nr = GET(g_ask); since = g_ask_at = now; if (mb > most) most = mb; }      /* two may load at once, and we know only the last one's size: the larger for both */
    if (!mb) return most = last = 0;
    for (int i = 0; i < xd_count(); i++) if (!xd_get(i, &x) && xd_loads(&x)) left += 1 + (int)((int64_t)most * (1000 - (int)x.loaded) / 1000);
    if (now - since < 2000) return mb + last;    /* its state may still be the one of the song before */
    last = left;
    if (!left) __atomic_compare_exchange_n(&g_ask_mb, &mb, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return left;
}
/* The hot cues of a song that is not here as a whole: a third of what it may have at most, A first. Reckoned once for each cue: a place that moved a
 * little with every look would be read again and again */
static void pins(struct kp_song *k, const struct rrp_status *st, uint32_t cap)
{
    static struct { uint32_t stream, w[KP_PINS], in[KP_PINS], out[KP_PINS]; } was[KP_SONGS];
    int i = (int)(k - kp_songs), d = GET(k->deck); uint32_t s = GET(k->stream), all = GET(k->pieces), left = st && cap < all ? cap / 3 : 0;
    if (was[i].stream != s) { memset(&was[i], 0, sizeof was[i]); was[i].stream = s; }
    for (int c = 0; c < KP_PINS; c++) {
        int there = left && st->hot[c].in_ms < 6u * 3600000u; int32_t song = kp_frames(d); uint32_t in = there ? st->hot[c].in_ms : 0, out = there && st->hot[c].loop && st->hot[c].out_ms < 6u * 3600000u ? st->hot[c].out_ms : 0, w = 0;
        if (there && was[i].w[c] && was[i].in[c] == in && was[i].out[c] == out) w = was[i].w[c];
        else if (there && song > 0) {
            int64_t from = (int64_t)in * 441 / 10, to = from + PIN_ON, end = (int64_t)out * 441 / 10 + PIN_BACK; if (end > to && end < from + 6 * PIN_ON) to = end;
            uint32_t page = GET(k->page), size = GET(k->size), a = kp_byte_of(d, page, from > PIN_BACK ? (int32_t)(from - PIN_BACK) : 0, size) / KP_PIECE, b = kp_byte_of(d, page, to < song ? (int32_t)to : song, size) / KP_PIECE;
            if ((int64_t)size * 44100 / song < 100000) { a -= a > 0; b++; }      /* packed: only about there */
            if (b >= all) b = all - 1;
            if (a <= b) w = a << 16 | b;
            was[i].in[c] = in; was[i].out[c] = out; was[i].w[c] = w;
        }
        uint32_t n = w ? (w & 0xffffu) - (w >> 16) + 1 : 0; if (n > left) w = n = 0;
        left -= n; SET(k->pin[c], w);
    }
}
/* An extra deck without a song gets nothing in advance: 60 MB waited for it, and with Decks 3 and 4 open the second of two FLACs was never here as a whole, so
 * USB STOP unloaded it. It asks when it loads, and has its room at once */
static void plan(void)
{
    struct { struct kp_song *k; int rank, plays; uint32_t cap, rest, most, all; } s[KP_SONGS], t; int n = 0; long now = xrr_now_ms();
    int mb = mem_left(), extra = for_extra(now), keep = LEAVE_MB + extra; int64_t held = kp_held(), room = mb >= keep || mb < LOW_MB || extra ? held + ((int64_t)mb - keep) * 16 : held;
    if (room > (int64_t)KP_STORE) room = KP_STORE;
    int64_t spare = held + ((int64_t)mb - LEAST_MB - (extra ? extra + 6 : 0)) * 16 - room;      /* and so much more it is when only LEAST_MB stay */
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i]; struct rrp_status st; int d = GET(k->deck);
        if (!GET(k->used)) continue;
        if (GET(k->shared)) { kp_allow(k, GET(k->pieces), 1); continue; }       /* one whole copy, one memory budget: the owner's, as kp_held counts */
        if (!GET(k->stream) || (GET(k->gone) && GET(k->back) <= 0) || GET(k->state) == KP_FAILED) { room -= GET(k->held); continue; }
        int plays = kp_plays(d); uint32_t all = GET(k->pieces), some = less(all, all <= ONE_SONG ? all : LONG_SONG);
        if (plays && !k->other) k->began = now;
        k->other = plays; k->played |= plays;
        s[n].k = k; s[n].plays = plays; s[n].rank = !plays ? k->played ? 3 : 4 : !rrp_deck_status(d, &st) && st.master ? 0 : 1;
        s[n].cap = less(some, plays ? SECOND : kp_needs(k)); s[n].most = plays ? some : k->played ? less(some, GET(k->held)) : s[n].cap; s[n].rest = plays ? less(some, kp_rest(k)) : 0; s[n].all = plays ? all : k->played ? less(all, GET(k->held)) : 0;
        room -= s[n].cap;
        for (int j = n++; j && (s[j].rank < s[j - 1].rank || (s[j].rank == s[j - 1].rank && s[j].k->began < s[j - 1].k->began)); j--) { t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; }
    }
    /* Not even the least for all: first what stands, then what a deck that plays has more than LEAST. With 4 long FLACs decks 3 and 4 have their songs as a
     * whole, and decks 1 and 2, which the room hears, had nothing: for LEAST the reserve gives a little. Not while an extra deck asks whether its song fits */
    for (int i = n; i-- && room < 0; ) { uint32_t cut = less(s[i].cap - (s[i].plays ? less(s[i].cap, LEAST) : 0), (uint32_t)-room); s[i].cap -= cut; room += cut; }
    if (room < 0 && spare > 0 && (!extra || now - g_ask_at >= 2000)) room = room + spare < 0 ? room + spare : 0;
    for (int i = n; i-- && room < 0; ) { uint32_t cut = less(s[i].cap, (uint32_t)-room); s[i].cap -= cut; room += cut; }      /* and then the last one first */
    /* What comes, of every deck that plays, before what has been played. And what is left then goes to a long song: first to one that has it already, so that
     * nothing is read twice when the decks change places */
    for (int past = 0; past < (KEEP_SPARE ? 5 : 2); past++) for (int i = 0; i < n; i++) {      /* and at the very end all of a song that only stands: it may be pulled seconds after PLAY */
        uint32_t to = past == 4 ? GET(s[i].k->pieces) : past == 3 ? s[i].all : past == 2 ? less(s[i].all, GET(s[i].k->held)) : past ? s[i].most : s[i].rest, more = to > s[i].cap && room > 0 ? less(to - s[i].cap, (uint32_t)room) : 0; s[i].cap += more; room -= more;
    }
    for (int i = 0; i < n; i++) SET(g_rank[GET(s[i].k->deck) & 1], i);
    for (int i = 0; i < n; i++) { static struct rrp_status st; int there = s[i].plays && s[i].cap >= LONG_SONG && s[i].cap < s[i].all && !rrp_deck_status(GET(s[i].k->deck), &st); pins(s[i].k, there ? &st : NULL, s[i].cap); }
    for (int grow = 0; grow < 2; grow++) for (int i = 0; i < n; i++) if ((s[i].cap >= GET(s[i].k->held)) == grow) kp_allow(s[i].k, s[i].cap, s[i].plays || (KEEP_SPARE && s[i].cap > kp_needs(s[i].k)));
}
static void tell(struct kp_song *k)              /* a line for each thing that is reached */
{
    int state = GET(k->state), what = state == KP_WHOLE ? 4 : state == KP_COPY && GET(k->held) && !kp_wants(k) ? GET(k->all) ? 2 : 1 : 0; unsigned size = MB(GET(k->pieces)), held = MB(kp_held());
    if (!what || (k->told & what)) return;
    k->told |= what;
    if (what == 4) xrr_log("KEEP deck %d: in memory, %u KB in %ld ms (reading %u ms, longest %u ms, waited %u ms); %u KB compared, the same; %u MB held, %d MB free", k->deck + 1, (unsigned)(GET(k->size) / 1024),
        xrr_now_ms() - k->since, (unsigned)GET(k->read_ms), (unsigned)GET(k->worst_ms), (unsigned)GET(k->wait_ms), (unsigned)(GET(k->same) / 1024), held, mem_left());
    else if (what == 2) xrr_log("KEEP deck %d: %u MB, no room to keep it whole; %u MB go along with it, %u MB held, %d MB free", k->deck + 1, size, MB(GET(k->held)), held, mem_left());
    else xrr_log("KEEP deck %d: stands, %u of %u MB in memory after %ld ms; the rest when there is room; %u MB held, %d MB free", k->deck + 1, MB(GET(k->held)), size, xrr_now_ms() - k->since, held, mem_left());
}
static void tell_reads(long now)                 /* once a minute, only what was read */
{
    static long then; if (!then) then = now;
    if (now - then < 60000) return;
    then = now;
    for (int u = 0; u < 2; u++) for (int rec = 0; rec < 2; rec++) {
        uint32_t n = __atomic_exchange_n(&g_took[u][rec].n, 0, __ATOMIC_RELAXED), ms = __atomic_exchange_n(&g_took[u][rec].ms, 0, __ATOMIC_RELAXED), worst = __atomic_exchange_n(&g_took[u][rec].worst, 0, __ATOMIC_RELAXED), slow = __atomic_exchange_n(&g_took[u][rec].slow, 0, __ATOMIC_RELAXED);
        if (n) xrr_log("KEEP_STICK USB%d%s: %u reads for the decks in a minute, %u.%u ms each, longest %u ms, %u over %d ms", u + 1, rec ? ", while it records" : "", (unsigned)n, (unsigned)(ms / n), (unsigned)(ms % n * 10 / n), (unsigned)worst, (unsigned)slow, SLOW_MS);
    }
}
static int reserve(int d, long now)              /* what the deck has decoded ahead, for keep_limit.c. One that has all of its song decoded, or no stick, needs none. -> 1 = it has plenty */
{
    struct xd_real r; struct kp_song *k = kp_of(d, 0); xd_real_deck(d, &r);
    kl_reserve(d, k && !GET(k->gone) ? GET(k->kind) : 0, r.playing && !r.at_end, kp_place(d), r.ahead, now);
    return !k || GET(k->gone) || r.at_end || (r.ahead >= PLENTY_AT && !r.needs);
}
/* The deck has let go of a song. Does it load the very same one again (TRACK SEARCH back, LOAD, the same song from the list)? Then its copy waits, as long
 * as the player says that this load is on its way. From the word "loaded" on, look() has it at once; the player itself takes 0.3 s to show a load */
#define HOLD_MS  400
#define HOLD_MAX 8000                            /* the longest load on the player took 4.1 s */
static int g_reuse;                              /* setting rescue_jump */
static int hold(struct kp_song *k)
{
    if (GET(k->share) || GET(k->borrowers)) return 0;       /* not this deck's own held song: the last user releases it */
    uint32_t state, id; int kind, d = GET(k->deck) & 1; long gone = xrr_now_ms() - GET(k->closed);
    if (!GET(g_reuse) || !GET(g_on) || !k->id || GET(k->gone) || gone > HOLD_MAX || GET(g_ask) != g_answer || rrp_deck_rec(d, &state, &kind, &id) || kp_of(d, 0)) return 0;
    if (gone < HOLD_MS && (state == RRP_DECK_LOADING || state == RRP_DECK_LOADED || rrp_deck_bare(state)) && (id == GET(k->id) || rrp_deck_bare(state))) return 1;
    return (state == RRP_DECK_LOADING || state == RRP_DECK_LOADED) && kind == GET(k->kind) && id == GET(k->id);
}
static void keeper_turn(long *looked)
{
    struct kp_back b; int on = GET(g_on); long now = xrr_now_ms();
    if (!on) for (int i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].used) && GET(kp_songs[i].stream) && GET(kp_songs[i].state) != KP_FAILED) kp_fail(&kp_songs[i], KP_W_OFF);
    while (kp_sweep(&b)) xrr_log("KEEP deck %d: %u MB back %ld ms after %s; %u MB held", b.deck + 1, MB(b.pieces), b.ms, b.why ? kp_word(b.why) : "its deck let go of it", MB(kp_held()));
    if (GET(g_gone_hooked)) kr_poll();
    ku_look(now);
    for (int d = 0; d < 2; d++) { uint32_t state, id; int kind; if (!rrp_deck_rec(d, &state, &kind, &id) && state == RRP_DECK_LOADED) { SET(g_last_kind[d], kind); SET(g_last_id[d], id); } }
    tell_reads(now);
    int ask = GET(g_ask);
    if (on && now - *looked < LOOK_MS && ask == g_answer) return;
    if (on) { *looked = now; look(); plan(); kl_memory(mem_left(), LOW_MB, now); int full = reserve(0, now) & reserve(1, now); SET(g_quiet, full ? QUIET_FULL : QUIET_MS); kl_look(now); }
    SET(g_answer, ask); if (!on) return;
    for (int i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].used) && GET(kp_songs[i].stream) && (!GET(kp_songs[i].gone) || GET(kp_songs[i].back) > 0)) { tell(&kp_songs[i]); stands_still(&kp_songs[i], now); }
}
static void *keeper(void *none)
{
    long looked = 0; char c[16]; (void)none;
    xrr_thread_tag("keep", "xrr_keep");
    /* not one of those that get only idle time: a song that is over has to go at once. A few ms of work, behind everything of the player's own */
    xrr_thread_set_affinity(2);
    syscall(SYS_setpriority, 0, 0, 5);
    for (;;) { struct pollfd p = { g_pipe[0], POLLIN, 0 }; if (poll(&p, 1, LOOK_MS) > 0 && read(g_pipe[0], c, sizeof c) < 0) { } keeper_turn(&looked); }
    return NULL;
}

/* ---- the reader: one piece after another ---- */
XRR_MAY_LACK(xrr_movie_reads);      /* a film fetches what it shows next (src/mods/movies) */
XRR_MAY_LACK(xrr_deckc_short);     /* it is too much at once with 4 decks (src/mods/deckc) */
static int stick_busy(int gone)                  /* somebody else needs the stick more than we do: KB_. gone: this is for a deck that plays from memory now, so not a copy for later */
{
    if (GET(g_reading) || xrr_now_ms() - GET(g_read_at) < GET(g_quiet)) return KB_BUSY;
    struct xd_real r;
    for (int d = 0; d < 2; d++) { struct kp_song *k = kp_of(d, 0); xd_real_deck(d, &r); if (r.needs && !(k && (GET(k->leave) || GET(k->gone)))) return KB_BUSY; }      /* one whose stick is gone needs none, and one whose stick is back waits for us */
    if (!gone && xrr_movie_reads && xrr_movie_reads()) return KB_FILM;      /* the decks, then the film, then a copy for later */
    if (!gone && xrr_deckc_short && xrr_deckc_short()) return KB_DECK3;
    static struct xd_info x;
    for (int i = 0; i < xd_count(); i++) if (!xd_get(i, &x) && xd_loads(&x)) return KB_DECK3;
    return 0;
}
static struct kp_song *next_song(void)           /* first what each deck needs so that its stick may go, the one that plays before the one that stands; then the rest */
{
    struct kp_song *best = NULL; int first = 99, rec = rrp_stock_records() > 0; long now = xrr_now_ms();
    if (rec != g_rec) { SET(g_rec, rec); g_rec_told = 0;
        xrr_log("KEEP the player %s", rec ? "records to USB2: a song of that stick is not copied now" : "does not record any more: a song of USB2 is copied again"); }
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i]; int w = now < GET(k->again) || (rec && GET(k->kind) == REC_KIND) || (kl_stopped(GET(k->kind), now) && !GET(k->gone)) ? 0 : kp_wants(k), turn = (w - 1) * 4 + GET(g_rank[GET(k->deck) & 1]);
        if (w && turn < first) { best = k; first = turn; }
    }
    return best;
}
/* A deck plays on from memory: is its stick in again? Its song is taken for the same one only after a look into it */
static void look_for_sticks(long now)
{
    static long then; if (now - then < 250) return;
    then = now;
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i];
        if (!GET(k->used) || !GET(k->stream) || !GET(k->gone) || GET(k->back) || GET(k->seen) || (GET(k->state) != KP_COPY && GET(k->state) != KP_WHOLE) || !kp_away(k) || now < GET(k->again) || (GET(g_rec) && GET(k->kind) == REC_KIND) || stick_busy(1)) continue;
        int r = kp_look_back(k);
        if (r) xrr_log("KEEP deck %d: %s", GET(k->deck) + 1, r > 0 && GET(k->state) == KP_WHOLE ? "its stick is in again, with the same file: the deck stays on its memory" : r > 0 ? "its stick is in again, with the same file: the rest is read from it" : "the stick that is in now has another file of that name: it is not used");
    }
}
static volatile int g_copying;                 /* reader_turn: a file operation is active or just finished */
static long g_copy_at;
static volatile int g_copy_busy;
static void copy_activity(void) { SET(g_copy_at, xrr_now_ms()); SET(g_copying, 1); }
static void reader_turn(void)
{
    long now = xrr_now_ms(); if (GET(g_on)) look_for_sticks(now);
    struct kp_song *k = GET(g_on) ? next_song() : NULL;
    if (!k) { usleep(LOOK_MS * 1000 / 2); return; }
    int busy = stick_busy(GET(k->gone)); SET(g_waits, busy);
    if (busy) { usleep(busy == KB_BUSY && GET(g_quiet) == QUIET_FULL ? 2000 : 5000); __atomic_add_fetch(&k->wait_ms, (uint32_t)(xrr_now_ms() - now), __ATOMIC_RELAXED); return; }
    SET(g_copy_busy, 1);
    copy_activity();
    int r = kp_piece(k), kind = GET(k->kind); if (r < 2) kl_ours(kind, (uint32_t)(xrr_now_ms() - now), xrr_now_ms());
    SET(g_copy_at, xrr_now_ms());
    SET(g_copy_busy, 0);
    if (r == 3 && GET(k->slow) == 20) xrr_log("KEEP deck %d: the stick does not answer; %u of %u MB stay in memory", GET(k->deck) + 1, MB(GET(k->held)), MB(GET(k->pieces)));
    usleep((useconds_t)(xrr_now_ms() - now + 2) * 1000);     /* as long as it took: half of the stick's time stays free */
}
static void *reader(void *none)
{
    (void)none;
    xrr_thread_tag("keep", "xrr_keep_read");
    xrr_thread_io_low();
    xrr_thread_background("KEEP");
    for (;;) reader_turn();
    return NULL;
}

/* ---- for the screens ---- */
int xrr_keep_state(int deck)
{
    struct kp_song *k = kp_of(deck, 0);
    if (g_gone_hooked && kr_is_own(deck)) return KEEP_ALONE;
    if (!k || !g_gone_hooked || (GET(k->state) == KP_FAILED && !GET(k->gone))) return KEEP_NOT;
    return GET(k->gone) ? KEEP_ALONE : kp_ready(deck, 0) == 1 ? KEEP_ALL : KEEP_COMING;
}
int xrr_keep_percent(int deck) { struct kp_song *k = kp_of(deck, 0); uint32_t all = k ? GET(k->pieces) : 0; return all ? (int)(GET(k->held) * 100u / all) : 0; }

const char *xrr_keep_bare(int deck)
{
    if ((unsigned)deck > 1 || !xrr_cfg_on("keep_songs", 0)) return NULL;
    if (g_refused) { uint32_t state, id; int kind; return rrp_deck_rec(deck, &state, &kind, &id) || state != RRP_DECK_LOADED ? NULL : "not on this player"; }
    int why = GET(g_on) && GET(g_song[deck]) ? GET(g_bare[deck]) : 0; return why ? KB_WORDS[why] : NULL;
}
int xrr_keep_says(char *t, unsigned n)
{
    const char *a = xrr_keep_bare(0), *b = xrr_keep_bare(1);
    if (a && b) snprintf(t, n, "NOT PROTECTED: deck 1 (%s), deck 2 (%s)", a, b); else if (a || b) snprintf(t, n, "NOT PROTECTED: deck %d, %s. Leave the stick in", a ? 1 : 2, a ? a : b);
    return a || b;
}
int xrr_keep_part(int deck) { return (unsigned)deck < 2 && GET(g_on) && GET(g_song[deck]) ? GET(g_part[deck]) : -1; }
int xrr_keep_left(int deck) { return kr_left(deck); }
int xrr_keep_loops(int deck) { return kr_beats(deck); }
int xrr_keep_plays(int deck) { return (unsigned)deck < 2 && !g_refused && kp_plays(deck); }
int xrr_keep_clock(int deck, int *at, int *total)
{
    if ((unsigned)deck > 1 || g_refused || !kp_which(deck)) return 0;
    const int here = kp_place(deck), all = kp_frames(deck); if (here < 0 || all <= 0) return 0;
    *at = (int)((int64_t)here * 10 / 441); *total = (int)((int64_t)all * 10 / 441); return 1;
}
#define SOUNDS_LEAST 4410                        /* less than 100 ms decoded: it is over */
int xrr_keep_sounds(int deck, int *kind, uint32_t *id)
{
    uint32_t state, now; int its;
    if ((unsigned)deck > 1 || g_refused || rrp_deck_rec(deck, &state, &its, &now) || !rrp_deck_bare(state)) return -1;
    /* Song rescue has its song, all or a part: it is on the deck, also where it stands, and where the DJ has gone past that part and nothing sounds */
    if (!(kp_is_gone(deck) && kp_which(deck)) && !(kp_plays(deck) && kp_ahead(deck) >= SOUNDS_LEAST)) return -1;
    *kind = GET(g_last_kind[deck]); *id = GET(g_last_id[deck]); if (!*kind || !*id) return -1;
    int end = kf_own_end(deck), at = kp_place(deck);
    return end > at ? (end - at) / 44100 : -2;
}

/* ---------------------------------- the module ------------------------------ */
static int stock(const uint32_t (*w)[2], unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        uint32_t v = 0;
        if (rrp_peek_word(w[i][0], &v) || v != w[i][1]) { xrr_log("KEEP_REFUSED 0x%x holds %08x, expected %08x", (unsigned)w[i][0], (unsigned)v, (unsigned)w[i][1]); return 0; }
    }
    return 1;
}
static int keep_init(void)
{
    static const uint32_t W[][2] = { KEEP_CODE, KEEP_GONE_CODE, KEEP_BEAT_CODE, KEEP_LOOP_CODE, { LIS_SLOT_D0, LIS_D0 }, { LIS_SLOT_READ, LIS_READ }, { USM_UNLOAD, USM_UNLOAD_W0 }, { USM_UNLOAD + 4, USM_UNLOAD_W1 },
        { PLSK_MUTE, PLSK_MUTE_W0 }, { PLSK_MUTE + 4, PLSK_MUTE_W1 }, { UI_EMLOOP, UI_EMLOOP_W0 }, { UI_EMLOOP + 4, UI_EMLOOP_W1 }, { DJ_EMLOOP, DJ_EMLOOP_W0 }, { DJ_EMLOOP + 4, DJ_EMLOOP_W1 },
        { DJ_BEATLOOP, DJ_BEATLOOP_W0 }, { DJ_BEATLOOP + 4, DJ_BEATLOOP_W1 }, { DJ_LOOPCUT, DJ_LOOPCUT_W0 }, { DJ_LOOPCUT + 4, DJ_LOOPCUT_W1 } };
    g_refused = !stock(W, sizeof W / sizeof *W);
    return g_refused ? -1 : 0;
}
static int hook_reading(void)
{
    static const xrr_patch P[] = { { LIS_SLOT_READ, LIS_READ, (void *)h_read, "LocalInputStream::read" }, { LIS_SLOT_D0, LIS_D0, (void *)h_d0, "~LocalInputStream" } };
    o_read = CALL(kp_stock, LIS_READ); o_d0 = CALL(void *(*)(void *), LIS_D0);      /* before the slots point here */
    return xrr_patch_all(P, 2);
}
/* The question of the library first and the way out of the stick last: with only the first ones in place nothing is any different */
static int hook_leaving(void)
{
    return xrr_inline_hook(UI_EMLOOP, UI_EMLOOP_W0, UI_EMLOOP_W1, (void *)h_emloop, (void **)&o_emloop) || xrr_inline_hook(PLSK_MUTE, PLSK_MUTE_W0, PLSK_MUTE_W1, (void *)h_mute, (void **)&o_mute)
        || xrr_inline_hook(USM_UNLOAD, USM_UNLOAD_W0, USM_UNLOAD_W1, (void *)h_unload, (void **)&o_unload);
}
/* The player's own screen. Not the known code: only this is left out, the songs play on all the same */
static void hook_screen(void)
{
    static int tried; uint32_t a = 0, b = 0;
    if (tried) return;
    tried = 1;
    if (rrp_peek_word(DB_DETACH, &a) || rrp_peek_word(DB_DETACH + 4, &b) || a != DB_DETACH_W0 || b != DB_DETACH_W1)
        xrr_log("KEEP the stock screen empties a deck after USB STOP: that code is not the known one");
    else xrr_log("KEEP the stock screen keeps a deck's song after USB STOP: %s",
        xrr_inline_hook(DB_DETACH, DB_DETACH_W0, DB_DETACH_W1, (void *)h_detach, (void **)&o_detach) ? "refused" : "on");
}
static int start_threads(void)
{
    pthread_t a, b;
    if (syscall(359, g_pipe, O_CLOEXEC | O_NONBLOCK)) return -1;      /* pipe2, the kernel call: the same on every libc */
    kp_wake = wake; kp_hears = kf_hears; kp_hold = hold;
    if (pthread_create(&a, NULL, keeper, NULL)) return -1;
    pthread_detach(a);
    if (pthread_create(&b, NULL, reader, NULL)) return -1;
    pthread_detach(b); return 0;
}
int xrr_keep_runs(void) { return GET(g_on) && GET(g_gone_hooked); }
/* Sleep's read-only query, on the poll thread. next_song()/kp_wants() means that a
 * partial copy is eligible, not that it is progressing: it can wait for a stick,
 * retry a failed read, or have no memory for ever. Only reader_turn(), just before
 * kp_piece() opens or reads the file, and the completed read publish activity.
 * Keep the just-read marker for 5 s: two 1 s sleep polls plus the reader's
 * short post-read delay and scheduling slack. The flag itself remains set for
 * the whole file operation, even a slow one. Waiting, retrying, failed, capped
 * and complete copies do not publish it.
 * No worker or playback thread is suspended. */
int xrr_keep_copying(void) { return GET(g_on) && (GET(g_copy_busy) || (GET(g_copying) && xrr_now_ms() - GET(g_copy_at) < 5000)); }
/* Also with all mods off, if rescue_stock says so: then Song rescue is a part of the stock player, with one small sign (keep_sign.c) */
static void keep_poll(void)
{
    int mods = xrr_mods_on(), on = (mods || xrr_cfg_on("rescue_stock", 0)) && xrr_cfg_on("keep_songs", 0) && !g_refused;
    if (on && !g_hooked) {
        if (kp_open_store()) { g_refused = 1; xrr_log("KEEP_REFUSED no room for the songs"); return; }
        if (hook_reading()) { g_refused = 1; xrr_log("KEEP_REFUSED no place between the deck and its file"); return; }
        g_hooked = 1; kr_begin();
        if (KEEP_LEAVING && hook_leaving()) { g_refused = 1; xrr_log("KEEP_REFUSED the way out of the stick is not the known one"); return; }
        SET(g_gone_hooked, KEEP_LEAVING);
    }
    if (on && !g_thread) {
        if (start_threads()) { g_refused = 1; xrr_log("KEEP_REFUSED no thread"); return; }
        g_thread = 1;
        xrr_log("KEEP ready: a deck's song is copied into memory, at most %u MB, %d MB stay free", MB(KP_STORE), LEAVE_MB);
    }
    if (on && !GET(g_on)) kl_new(0);
    SET(g_on, on); SET(g_reuse, xrr_cfg_on("rescue_jump", 0)); SET(g_share, xrr_cfg_on("rescue_share", 0));
    SET(g_screen, on && xrr_cfg_on("rescue_screen", 0)); if (GET(g_screen) && GET(g_gone_hooked)) hook_screen();
    ks_poll(); if (xrr_keep_keys) xrr_keep_keys(on && mods && GET(g_reuse));
}
static void keep_live(int on) { (void)on; keep_poll(); }
const xrr_module xrr_mod_keep = { .name = "keep_songs", .init = keep_init, .poll = keep_poll, .dynamic = 1, .live = keep_live, .stock = "rescue_stock" };
