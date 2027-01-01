/* keep_rescue.c -- ExtendRR: a deck whose stick is gone, and what it plays when its song is not all here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The steps, each better than the stock player, the next one only when the one before is over:
 *   1  the whole song is here, or its end is decoded   it plays to its end, nothing to do
 *   2  a part of it is here          it plays through that, then 4
 *   3  nothing of it is here         it plays what the player itself has read, 17 s of sound and 3 MB of file, then 4. For that we need not even
 *                                    know its file (kr_own)
 *   4  the end of that               a loop of 64, 32 or 16 bars, when so much of it is here; else of 8 bars, or 4, 2, 1, or 2 beats, 1: the
 *                                    longest that fits for certain
 *   5  not even a beat               silence, as on a stock player, and the deck says why
 * The stock player loops 4 beats at once in 1 to 3, and stops in 4 and 5 (under 5 s decoded, 3 s from 120 BPM on).
 *
 * The loop is the one of the pads (BEAT LOOP), so LOOP 1/2X and 2X and RELOOP/EXIT work as always. It needs no file: its sound is decoded,
 * from now to its end, and stays when the deck jumps back. One that does not fit is refused by the engine without a word, and the deck plays
 * on into silence. So it has to fit for certain. It begins with a phrase, else with a bar, else with a beat, a few ms before it: there the
 * jump back is not heard. When the DJ leaves the loop, the next one that fits begins: there is nothing after it.
 *
 * The engine also refuses a loop for other reasons (a scan, a search, a hand at work), and says it to nobody: the stock emergency loop is asked for
 * once, shows its sign and may not run. So 300 ms after each asking we look whether it does (deck). If not, the next shorter one is asked for as late as
 * it fits, down to one beat: up to six times in the last 15 s. The log says that one was refused, and when one runs.
 *
 * A longer one is another thing: a loop that is saved in the song (DJ_SAVELOOP). It is set as soon as the stick is gone, the engine begins it by
 * itself when the deck comes there, and its way back needs the file, so all of it has to be here. A song that has such a loop of its own keeps it.
 * Whatever becomes of it, the short one is still there behind it.
 *
 * The stick is in again, and it is the same song (kp_look_back): what is missing is read from it, a loop of ours that nobody has touched is left as
 * soon as the song is decoded past its end, and the song goes on as if nothing had been.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../ask/warn.h"
#include "keep_beat.h"
#include "keep_core.h"
#include "keep_find.h"
#include "keep.h"
#include "keep_rescue.h"

/* Frames. A deck keeps 778,240 of decoded sound behind the place it plays and 762,000 to 778,240 ahead, as long as there is a file */
#define LOOP_MOST  735000                        /* the longest loop */
#define LOOP_SURE  (READY_AHEAD + 4410)          /* so much more than the loop has to be decoded for certain, else the deck stands still just before its end */
#define LOOP_SPARE (LOOP_SURE + 8820)            /* and so much is planned: the keeper may come 200 ms late */
#define LOOP_LEAD  353                           /* it begins 8 ms before the beat */
#define LOOP_NEAR  8820                          /* so near we wait for it; */
#define NEAR_SLOW  66                            /* or 1.5 times as long as the keeper was away, in frames for each ms, */
#define NEAR_MOST  44100                         /* but a second at the most: a slow one would miss the place for every length, down to none */
#define END_SURE   450                           /* ms: the end of the decoded sound does not move any more. The decoder goes on after 370 ms, if it can */
#define END_ABOUT  44100                         /* until then the end is reckoned, and may be so much earlier */
#define LOW_AHEAD  441000                        /* less than 10 s decoded, and no more than a second ago: whatever is said to come does not come. A deck always has 17 s, but for a moment after a jump */
#define FAR_LEAD   44100                         /* a long loop is set at least so long before it begins */
#ifndef FAR_BEHIND
#define FAR_BEHIND 0x134000u                     /* bytes: after a jump the player reads 1.2 MB on, then as much behind it, before anything else */
#endif
#define WAKE_MS    2000                          /* so long after a jump a sleeping decoder is woken at every look, whatever is there */
#define STUCK_MS   300                           /* a deck that plays moves with every 1.5 ms of sound */
#define COMES_MS   2000                          /* the stick is in again: the last piece from it is not older */
#define PAST_LOOP  88200                         /* so much is decoded behind the end of a loop of ours that is left */
#ifndef KR_NAP
#define KR_NAP()   usleep(1000)
#endif
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

static int g_stock;                              /* beats of the stock emergency loop; 0 = not what we know, then it is left alone */
static struct { uint32_t stream; long since, still; int beats, step, fits, low, woken, cut, back, no; int32_t end, start, at, was, in, out, put; int stuck; long then, jump, step_at; } g_r[2];      /* the keeper's. start: where the next loop of fits beats begins, -1 = nowhere. in, out: the loop of ours that runs. no: so many were refused since the last one that ran */
static struct { int beats, bad; int32_t in, out; int went; } g_far[2];                     /* the long loop that we have set, 0 = none */
static int g_far_known;                          /* the engine's saved loop is the one we know */
static int g_beats[2], g_left[2] = { -1, -1 }, g_whole[2];   /* for the screens */
static uint32_t g_own[2];                        /* kr_own: the engine's song as it was when its stick went, 0 = it is not so */
static int g_own_kind[2];
void kr_own(int d, int kind) { if (kind) SET(g_own_kind[d], kind); SET(g_own[d], kind ? kp_which(d) : 0); }
int  kr_is_own(int d) { uint32_t s = (unsigned)d < 2 ? GET(g_own[d]) : 0; return s && kp_which(d) == s ? GET(g_own_kind[d]) : 0; }

void kr_begin(void)
{
    uint16_t beats = 0, part = 0;
    static const uint32_t W[][2] = { KEEP_SAVED_CODE }; uint32_t v; unsigned i = 0;
    while (i < sizeof W / sizeof *W && !rrp_peek_word(W[i][0], &v) && v == W[i][1]) i++;
    if (!(g_far_known = i == sizeof W / sizeof *W)) xrr_log("KEEP no loop over 8 bars: 0x%x is not the known one", (unsigned)W[i][0]);
    if (!rrp_peek(EMLOOP_BEATS, &beats, 2) && !rrp_peek(EMLOOP_BEATS + 2u, &part, 2) && beats && beats <= 8 && part == 1) g_stock = beats;
}
static int64_t frames(int d, int beats) { return (int64_t)beats * kp_beat_frames(d); }      /* 0 = the song's tempo is not known */
static int best(int d, int64_t ahead)            /* the longest loop that fits for certain, in beats; 0 = none */
{
    for (int b = 32; b; b /= 2) { int64_t n = frames(d, b); if (n > 0 && n <= LOOP_MOST && n + LOOP_SPARE <= ahead) return b; }
    return 0;
}
int kr_can(int deck) { return best(deck, kp_ahead(deck)); }
/* The stock loop takes its length from one place, for both decks. So it is always one that fits every deck that was asked about just now */
int kr_length(int decks)
{
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; static long asked[2];
    if (!g_stock) return 0;
    pthread_mutex_lock(&mx);
    long now = xrr_now_ms(); int b = 32, n = 0;
    for (int d = 0; d < 2 && decks; d++) {
        if (decks >> d & 1) asked[d] = now; else if (!asked[d] || now - asked[d] > 500) continue;
        if (kp_plays(d)) { int one = best(d, kp_ahead(d)); n++; if (one < b) b = one; }
    }
    if (!n || b < g_stock) b = g_stock;
    __atomic_store_n((uint16_t *)(uintptr_t)EMLOOP_BEATS, (uint16_t)b, __ATOMIC_SEQ_CST);
    pthread_mutex_unlock(&mx);
    return b;
}
static const char *long_as(int beats) { return beats >= 256 ? "64 BARS" : beats >= 128 ? "32 BARS" : beats >= 64 ? "16 BARS" : beats >= 32 ? "8 BARS" : beats >= 16 ? "4 BARS" : beats >= 8 ? "2 BARS" : beats >= 4 ? "1 BAR" : beats >= 2 ? "2 BEATS" : beats == 1 ? "1 BEAT" : "LESS THAN A BEAT"; }
/* What is only good to know: while rescue_says is `clear`. What the DJ has to do something about always */
static void say(int d, int grade, const char *what, const char *more, int ms)
{
    if (grade == XRR_WARN_INFO && xrr_keep_talks() != KEEP_SAYS_CLEAR) return;
    struct xrr_warn w = { d ? "keep 2" : "keep 1", grade, d + 1, what, more, ms };
    xrr_warn_say(&w);
}
/* The longest loop between here and end, and where it begins: as late as possible */
static int32_t aim(int d, int32_t at, int32_t end, int *beats)
{
    for (int b = 32, kind; b; b /= 2) {
        int64_t n = frames(d, b), last = end - n - LOOP_SPARE; int32_t s;
        if (n <= 0 || n > LOOP_MOST || last < at) continue;
        *beats = b; s = kp_start(d, at + LOOP_LEAD, (int32_t)last, &kind);
        return s >= 0 ? s - LOOP_LEAD : (int32_t)last;
    }
    return -1;
}
/* ---- the long loop ---- */
static int far_set(int d)                        /* 1 = the one that is set is ours, 0 = there is none, -1 = it is the song's, or nobody knows */
{
    int32_t in, out; int r = g_far_known ? kp_saved(d, &in, &out) : -1;
    return r <= 0 ? r : g_far[d].beats && in == g_far[d].in && out == g_far[d].out ? 1 : -1;
}
static void far_off(int d)
{
    uint32_t dj;
    if (g_far[d].beats && far_set(d) == 1 && !rrp_peek_word(DJIF_CELL, &dj) && dj) CALL(int (*)(uint32_t, int), DJ_SAVECLEAR)(dj, d);
    memset(&g_far[d], 0, sizeof g_far[d]);
}
static int far_here(int d, struct kp_song *k, int32_t in, int32_t out)      /* all of it, and a little before it */
{
    uint32_t page = GET(k->page), size = GET(k->size), from = kp_byte_of(d, page, in, size);
    return kp_here(k, from > FAR_BEHIND ? from - FAR_BEHIND : 0, kp_byte_of(d, page, out, size));
}
static void far_on(int d, struct kp_song *k, int32_t at, int32_t end)           /* end: up to there it is here for certain */
{
    static uint32_t cue[CUE_SIZE / 4]; uint32_t dj, ms[2];
    if (g_far[d].beats && g_far[d].out + LOOP_SPARE <= end) return;             /* it fits, still */
    if (g_far[d].beats && at > g_far[d].in - FAR_LEAD) return;                  /* too late for another one: see deck() */
    if (far_set(d) < 0 || rrp_peek_word(DJIF_CELL, &dj) || !dj) return;
    far_off(d);
    for (int b = 256; b >= 64; b /= 2) {
        if (!kp_long(d, at + FAR_LEAD, end - LOOP_SPARE, b, ms)) continue;
        if (!far_here(d, k, (int32_t)((int64_t)ms[0] * 441 / 10), (int32_t)((int64_t)ms[1] * 441 / 10))) continue;
        memset(cue, 0, sizeof cue); cue[CUE_FROM / 4] = ms[0]; cue[CUE_TO / 4] = ms[1]; cue[CUE_BEATS / 4] = (uint32_t)b | 1u << 16; cue[CUE_SET / 4] = 0x0101u;
        CALL(int (*)(uint32_t, int), DJ_SAVECLEAR)(dj, d);      /* a loop that is there already would take the new place without a look at where the deck is */
        CALL(int (*)(uint32_t, int, const uint32_t *), DJ_SAVELOOP)(dj, d, cue);
        if (kp_saved(d, &g_far[d].in, &g_far[d].out) != 1) { memset(&g_far[d], 0, sizeof g_far[d]); return; }
        g_far[d].beats = b; g_far[d].went = GET(k->went);
        xrr_log("KEEP deck %d: %d beats from %u ms on are to loop when it comes there, up to %u ms; it is at %d ms, and here to %d ms", d + 1, b, (unsigned)ms[0], (unsigned)ms[1], (int)((int64_t)at * 10 / 441), (int)((int64_t)end * 10 / 441));
        return;
    }
}
static void leave_loop(int d, const char *why)
{
    uint32_t dj; if (rrp_peek_word(DJIF_CELL, &dj) || !dj) return;
    CALL(int (*)(uint32_t, int, int), DJ_LOOPEXIT)(dj, d, 0); far_off(d); g_r[d].beats = 0; g_r[d].since = 0;
    xrr_log("KEEP deck %d: its loop is left, %s", d + 1, why);
}
static void deck(int d, long now)                /* what it does and says, and when it has to loop */
{
    struct kp_song *k = kp_is_gone(d) ? kp_of(d, 0) : NULL; uint32_t s = k ? GET(k->stream) : kr_is_own(d) ? GET(g_own[d]) : 0;      /* k = NULL from here on: only what the player itself has */
    g_r[d].start = -1;
    if (!s || (k && !GET(k->gone))) {
        far_off(d);                              /* the engine would keep it for the next song */
        if (g_r[d].stream) {                     /* another song, or none */
            xrr_warn_done(d ? "keep 2" : "keep 1"); memset(&g_r[d], 0, sizeof g_r[d]); g_r[d].start = -1; SET(g_beats[d], 0); SET(g_left[d], -1); SET(g_whole[d], 0);
        }
        return;
    }
    if (g_r[d].stream != s) { far_off(d); memset(&g_r[d], 0, sizeof g_r[d]); g_r[d].stream = s; g_r[d].still = now; }
    if (kp_frames(d) <= 0) return;               /* the next song is on its way: the player has closed this one */
    int32_t here = kp_place(d);
    if (here < g_r[d].at - 4410 || here > g_r[d].at + 88200) g_r[d].jump = now;      /* a way back, a cue: the decoder may sleep where it was */
    if (here != g_r[d].put || !kp_plays(d)) { g_r[d].put = here; g_r[d].step_at = now; }
    int stuck = now - g_r[d].step_at > STUCK_MS;                   /* it plays, and does not move: nothing is decoded for it. Whatever we believe, that is silence */
    if (!stuck) g_r[d].stuck = 0;
    else if (k && !g_r[d].stuck++) xrr_log("KEEP deck %d: it plays and stands still at %d ms, its decoder %s: woken", d + 1, (int)((int64_t)here * 10 / 441), kp_sleeps(d) ? "sleeps" : "waits for a page");      /* once each time */
    if (k && kp_go_on(k, stuck ? 2 : g_r[d].jump && now - g_r[d].jump < WAKE_MS) && kp_decode(d)) k->woken++;
    if (k && k->woken && !g_r[d].woken) { g_r[d].woken = 1; xrr_log("KEEP deck %d: the player had given up reading its song; it goes on from memory", d + 1); }
    uint32_t dj; int32_t in = 0, out = 0, sure = kp_sure(d), at = kp_place(d), ahead = sure > at ? sure - at : 0, song = kp_frames(d), end; char t[32];
    int plays = kp_plays(d), dry = k && GET(k->dry), step;
    if (sure < at) sure = at;
    end = sure;
    if (sure != g_r[d].end || !plays) { g_r[d].end = sure; g_r[d].still = now; }
    int over = song > 0 && sure >= song - (k && GET(k->over) ? 22050 : 64), all = k && kp_end(k) >= GET(k->pieces) && GET(k->pieces);      /* its end is decoded, or it is here: nothing is missing */
    if (!plays || at < g_r[d].at - 4410 || at > g_r[d].at + 88200) { g_r[d].low = 0; g_r[d].was = 0; g_r[d].then = now; }      /* a jump: ahead is still that of the old place */
    else if (now - g_r[d].then >= 1000) { g_r[d].low = ahead < LOW_AHEAD && ahead <= g_r[d].was; g_r[d].was = ahead; g_r[d].then = now; }
    g_r[d].at = at;
    int back = k && GET(k->back) > 0 && (now - GET(k->got) < COMES_MS || !kp_wants(k));       /* its stick is in again and gives what we ask for */
    int more = !g_r[d].low && !dry && (k || now - g_r[d].still < END_SURE), known = 1, comes = more && (all || back);               /* there is more to decode; there is all of it, or will be */
    if (more || (!g_r[d].low && now - g_r[d].still < END_SURE)) {
        end = (k ? kp_frame_of(d, GET(k->page), kp_end(k) * KP_PIECE, GET(k->size)) : kf_own_end(d)) - END_ABOUT;
        if (!k && (known = end > sure || over) == 0) end = sure + LOOP_MOST + LOOP_SPARE;      /* as long as the decoder goes on there is more: not yet */
        if (end < sure) end = sure;
    }
    int runs = kp_loop(d, &in, &out) && out > at && plays, far = runs && g_far[d].beats && in == g_far[d].in && out == g_far[d].out, loops = runs && ((song > 0 && sure >= song - 1) || out + READY_AHEAD <= end);      /* its own loop, ours or the DJ's, goes on by itself */
    if (k && g_far[d].beats && !comes && g_far[d].went != GET(k->went)) {      /* its stick was in again and is out once more. The copy has gone along with the deck: is the place it would jump back to still here? */
        g_far[d].went = GET(k->went);
        if (all || far_here(d, k, g_far[d].in, g_far[d].out)) ; else if (far) { leave_loop(d, "its beginning is no longer here"); runs = far = loops = 0; } else far_off(d);
    }
    if (far) { g_r[d].beats = g_far[d].beats; g_r[d].since = now; g_r[d].in = in; g_r[d].out = out; }
    else if (runs && g_r[d].beats && !g_r[d].out) { g_r[d].in = in; g_r[d].out = out; }
    int stands = !loops && end == sure && (g_r[d].low || now - g_r[d].still >= END_SURE);      /* not by dry alone: after a way back the page thread asks for nothing yet, and the decoder is at it already */
    if (far) {                                   /* it does not come to the end of its loop: the short one is better */
        g_far[d].bad = stands ? g_far[d].bad + 1 : 0;
        if (g_far[d].bad >= 2) { leave_loop(d, "its end is not here"); runs = far = 0; }
    } else if (runs && stands && !rrp_peek_word(DJIF_CELL, &dj) && dj) {   /* that one would end in silence: half of it, till it fits */
        if (g_r[d].cut++ < 8) { xrr_log("KEEP deck %d: a loop of %d ms is longer than what is decoded: half of it", d + 1, (int)((int64_t)(out - in) * 10 / 441)); CALL(int (*)(uint32_t, int, int), DJ_LOOPCUT)(dj, d, 1); g_r[d].out = 0; }
    } else g_r[d].cut = 0;
    if (g_r[d].beats && runs && comes && in == g_r[d].in && out == g_r[d].out && sure >= out + PAST_LOOP) { leave_loop(d, all ? "the rest of the song is here" : "its stick is in again"); loops = 0; }
    if (!loops && now - g_r[d].since > 300) {
        if (g_r[d].beats && !g_r[d].out && plays && !g_r[d].no++) xrr_log("KEEP deck %d: the engine did not begin that loop. The next shorter one is asked for, until one runs", d + 1);
        g_r[d].beats = 0; g_r[d].out = 0;
    }
    if (loops && g_r[d].no) { xrr_log("KEEP deck %d: a loop runs now, %d were refused", d + 1, g_r[d].no); g_r[d].no = 0; }
    if (comes || over) { if (!far) far_off(d); } else if (k && more && plays && !runs) far_on(d, k, at, end);
    if (!loops && !over && !comes) g_r[d].start = aim(d, at, end, &g_r[d].fits);
    int32_t till = g_far[d].beats && at < g_far[d].in ? g_far[d].out : g_r[d].start;
    int left = till > at ? (till - at) / 44100 : 0;
    if (g_r[d].beats) step = 4; else if (over || comes) step = 1; else if (more) step = 2; else step = g_r[d].start >= 0 || loops ? 3 : 5;
    int port = (k ? GET(k->kind) : GET(g_own_kind[d])) - 1, seen = k && GET(k->seen) > 0; char out_[32], more_[63]; const char *usb = port == 1 ? "USB 1" : port == 2 ? "USB 2" : "THE STICK";
    if (step == 1) {
        if ((back || seen) && g_r[d].back != GET(k->went)) {          /* once for each time it had gone */
            g_r[d].back = GET(k->went); snprintf(out_, sizeof out_, "%s IS BACK", usb);
            say(d, XRR_WARN_INFO, out_, seen ? "The song stays in memory. LOAD it again to use the stick." : "The song plays from the stick again.", 8000);
        } else if ((g_r[d].step != 1 && !back) || (k && g_r[d].back && g_r[d].back != GET(k->went) && !back && !seen)) {
            if (g_r[d].step == 1) g_r[d].back = 0;                    /* it was in again, and is out once more */
            snprintf(out_, sizeof out_, "%s IS OUT", usb); say(d, XRR_WARN_INFO, out_, plays ? "The song is in memory and plays on to its end." : "The song is in memory and stays on the deck.", 10000);
        }
    }
    else {
        if (step == 5) snprintf(t, sizeof t, "THIS PART IS NOT IN MEMORY");
        else if (step < 4 && !loops && !known) snprintf(t, sizeof t, "PLAYS ON, THEN LOOPS");
        else if (step < 4 && !loops) snprintf(t, sizeof t, "%d:%02d LEFT, THEN LOOPS", left / 60, left % 60);
        else {                                   /* as long as it is now: 1/2X and 2X change it */
            int one = kp_beat_frames(d);
            snprintf(t, sizeof t, step == 4 ? "RESCUE: LOOPS %s" : "LOOPS %s", long_as(loops && one ? (out - in + one / 2) / one : g_r[d].beats));
        }
        snprintf(more_, sizeof more_, "%s is out, only a part is in memory. LOAD another song", port == 1 ? "USB 1" : port == 2 ? "USB 2" : "The stick"); say(d, XRR_WARN_ATTENTION, t, more_, 0);
    }
    if (step != g_r[d].step && step != 4) xrr_log("KEEP deck %d: step %d, %s, %d ms decoded", d + 1, step, step == 1 ? back ? "its stick is in again" : "to the end of the song" : step == 2 ? "a part is in memory, then it loops" : step == 3 ? "plays what is decoded, then it loops" : "no room for a loop: this part of the song is not in memory", (sure - at) * 10 / 441);
    g_r[d].step = step; SET(g_whole[d], step == 1); SET(g_beats[d], g_r[d].beats); SET(g_left[d], (step == 2 || step == 3) && !loops ? known ? left : -2 : -1);
    if (!plays) g_r[d].start = -1;
}
static void loop_now(int d)
{
    uint32_t dj; int b = g_r[d].fits; struct kp_song *k = kp_is_gone(d) ? kp_of(d, 0) : NULL; int32_t in, out, at = kp_place(d), ahead = kp_ahead(d);
    if ((k ? GET(k->stream) : kr_is_own(d) ? GET(g_own[d]) : 0) != g_r[d].stream || !g_r[d].stream || !kp_plays(d) || kp_loop(d, &in, &out) || rrp_peek_word(DJIF_CELL, &dj) || !dj) return;       /* another song has just been loaded, or the DJ was first */
    if (frames(d, b) <= 0 || ahead < frames(d, b) + LOOP_SURE) return;              /* the decoder has not come so far: it is asked again */
    const uint16_t n[2] = { (uint16_t)b, 1 };
    CALL(int (*)(uint32_t, int, const uint16_t *, int, int), DJ_BEATLOOP)(dj, d, n, 1, 0);
    g_r[d].beats = b; g_r[d].since = xrr_now_ms(); g_r[d].in = g_r[d].out = 0;
    if (!g_r[d].no) xrr_log("KEEP deck %d: step 4, loops %d beats from %d ms on, %d ms were left: the rest of the song is not in memory", d + 1, b, (int)((int64_t)at * 10 / 441), ahead * 10 / 441);
}
void kr_poll(void)
{
    static long left; long now = xrr_now_ms(), away_ms = left ? now - left : 0;
    for (int d = 0; d < 2; d++) deck(d, now);
    away_ms += xrr_now_ms() - now;
    int32_t near = away_ms * NEAR_SLOW > LOOP_NEAR ? away_ms * NEAR_SLOW > NEAR_MOST ? NEAR_MOST : (int32_t)away_ms * NEAR_SLOW : LOOP_NEAR;
    for (int n = 0; n < 2; n++) {                /* the nearer one first */
        int32_t away[2]; for (int d = 0; d < 2; d++) away[d] = g_r[d].start < 0 ? 0x7fffffff : g_r[d].start - kp_place(d);
        int d = away[1] < away[0];
        if (away[d] > near) break;
        for (int i = 0; i < 250 + near / 40 && kp_plays(d) && kp_place(d) < g_r[d].start; i++) KR_NAP();
        if (kp_place(d) >= g_r[d].start) loop_now(d);
        g_r[d].start = -1;
    }
    left = xrr_now_ms();
}
int  kr_left(int d) { return (unsigned)d < 2 ? GET(g_left[d]) : -1; }
int  kr_to_end(int d) { return (unsigned)d < 2 ? GET(g_whole[d]) : 0; }
int  kr_beats(int d) { return (unsigned)d < 2 ? GET(g_beats[d]) : 0; }
