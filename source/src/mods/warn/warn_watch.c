/* warn_watch.c -- ExtendRR, warnings: six of our own. Each has a setting, and says something once for each time it happens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   warn_next    a deck that is heard (fader up, no loop) has 30 s or less of a song of a minute or more left, and there is no song on
 *                the other deck and none loads. Not while Radio, Automix, AUTO PLAY or deck C has the next one, not in practice.
 *                Gone when any of that changes. Once for each song.
 *   warn_room    it records, and there is room for less than 10 minutes on that stick; again below 2 minutes. 10 s each.
 *   warn_red     the master was at full scale in 12 of the last 40 looks (4 s). Until it was not for 3 s, 8 s at most. Then not
 *                again for 5 minutes.
 *   warn_stick   NOW LOADING stands over a deck for 10 s. Until it is gone. Once for each song.
 *   warn_fader   a deck has played for 2 s and the room hears nothing at all: its fader, the crossfader or TRIM is down. 4 s, once for each
 *                song, gone when anything is heard. Not in practice and not while Radio or Automix has the decks.
 *   warn_busy    a screen of ours had less than half the pictures it wants in 8 of the last 10 seconds. 6 s, not again for 10 minutes.
 *
 * Everything is read, nothing is patched, nothing runs in the sound thread. What cannot be read is not said.
 * Not built: "the deck you are about to load is on air" (which deck is only known with the LOAD press, and the player's own LOAD LOCK
 * does that) and "no beat grid" with SYNC (the player says it itself, 306).
 */
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../automix/auto_way.h"
#include "warn_int.h"
#include "../../ask/playerset.h"
#include "../../ask/busy.h"
#include "../cdjview/cdjview.h"
#include "../../ask/menu.h"
#include "../../ask/dc_line.h"

const char *const WW_KEY[WW_N] = { "warn_next", "warn_room", "warn_red", "warn_stick", "warn_busy", "warn_fader" };
#define ON_AIR 6                         /* of 256, as in CDJ View and the set list: a fader just off its stop is not heard */
#define WAV_KB_MIN 10336                 /* a minute of 44100 Hz, 16 bit, stereo */

static int silent_other(const struct ww_deck *o) { return o->known && !o->loaded && !o->loading; }
static void next_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *), void (*done)(const char *))
{
    int a = -1;
    for (int d = 0; d < 2; d++) {
        const struct ww_deck *k = &in->d[d];
        if (k->known && k->playing && k->level >= ON_AIR && !k->looping && k->total_ms >= 60000 && k->left_ms > 0 && k->left_ms <= 30000 && silent_other(&in->d[1 - d])) a = d;
    }
    if (a < 0 || in->helped) {
        if (w->next_said == 1) done("next");
        int same = 0;                    /* the song it was said of goes on: not a second time */
        for (int d = 0; d < 2; d++) same |= in->d[d].known && in->d[d].loaded && in->d[d].left_ms > 0 && in->d[d].left_ms <= 30000;
        w->next_since = 0; if (!same) w->next_said = 0; else if (w->next_said) w->next_said = 2;
        return;
    }
    if (!w->next_since) w->next_since = in->now ? in->now : 1;
    if (w->next_said || in->now - w->next_since < 1000) return;
    w->next_said = 1;
    say(&(struct xrr_warn){ "next", XRR_WARN_ATTENTION, a + 1, "30 SECONDS LEFT", "Deck %o is empty. Load a song.", 0 });
}
static void room_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *), void (*done)(const char *))
{
    if (!in->rec) { if (w->room_said) done("room"); w->room_said = 0; return; }
    if (in->free_kb < 0) return;
    long min = in->free_kb / WAV_KB_MIN; int step = min < 2 ? 2 : min < 10 ? 1 : 0;
    if (step <= w->room_said) return;
    w->room_said = step;
    char t[64];
    if (min < 1) snprintf(t, sizeof t, "Less than a minute of recording time left.");
    else snprintf(t, sizeof t, "About %ld minute%s of recording time left.", min, min == 1 ? "" : "s");
    say(&(struct xrr_warn){ "room", XRR_WARN_ATTENTION, 0, "LITTLE RECORDING TIME", t, 10000 });
}
static void red_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *), void (*done)(const char *))
{
    enum { N = sizeof w->red };
    int red = in->level >= 21;
    w->red_n += red - w->red[w->red_at]; w->red[w->red_at] = (uint8_t)red; w->red_at = (w->red_at + 1) % N;
    if (w->red_up) {
        int still = 0;
        for (int i = 1; i <= 30; i++) still |= w->red[(w->red_at + N - i) % N];
        if (!still) { done("red"); w->red_up = 0; }
        else if (in->now - w->red_last > 8000) w->red_up = 0;
        return;
    }
    if (w->red_n < 12 || (w->red_last && in->now - w->red_last < 300000)) return;
    w->red_last = in->now ? in->now : 1; w->red_up = 1;
    say(&(struct xrr_warn){ "red", XRR_WARN_ATTENTION, 0, "MASTER IN THE RED", "The master is at its limit. Turn the channels down a little.", 8000 });
}
static void stick_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *), void (*done)(const char *))
{
    static const char *const ID[2] = { "stick1", "stick2" };
    for (int d = 0; d < 2; d++) {
        if (in->d[d].text != 123) { if (w->stick_said[d]) done(ID[d]); w->stick_since[d] = 0; w->stick_said[d] = 0; continue; }
        if (!w->stick_since[d]) w->stick_since[d] = in->now ? in->now : 1;
        if (w->stick_said[d] || in->now - w->stick_since[d] < 10000) continue;
        w->stick_said[d] = 1;
        say(&(struct xrr_warn){ ID[d], XRR_WARN_ATTENTION, d + 1, "STILL LOADING", "The stick is slow. Wait, or load another song.", 0 });
    }
}
static void busy_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *))
{
    enum { N = sizeof w->busy };
    if (!in->view || in->step <= 0) { w->busy_at = 0; w->busy_n = w->busy_i = 0; memset(w->busy, 0, sizeof w->busy); return; }      /* only whole seconds of one view count */
    if (!w->busy_at) { w->busy_at = in->now ? in->now : 1; w->busy_frames = in->frames; return; }
    long ms = in->now - w->busy_at;
    if (ms < 1000) return;
    int slow = ms < 3000 && (long)(in->frames - w->busy_frames) * in->step * 2 < ms;       /* longer than 3 s: we were not looked after ourselves */
    w->busy_at = in->now ? in->now : 1; w->busy_frames = in->frames;
    w->busy_n += slow - w->busy[w->busy_i]; w->busy[w->busy_i] = (uint8_t)slow; w->busy_i = (w->busy_i + 1) % N;
    if (w->busy_n < 8 || (w->busy_last && in->now - w->busy_last < 600000)) return;
    w->busy_last = in->now ? in->now : 1;
    say(&(struct xrr_warn){ "busy", XRR_WARN_INFO, 0, "PLAYER BUSY", "The screen may be slow for now. Sound has priority.", 6000 });
}
/* One fader down is how a mix is prepared; it is only said when nothing else is heard */
static void fader_look(struct ww *w, const struct ww_in *in, int (*say)(const struct xrr_warn *), void (*done)(const char *))
{
    static const char *const ID[2] = { "fader1", "fader2" };
    const int heard = in->others || in->helped || (in->d[0].playing && in->d[0].level >= ON_AIR) || (in->d[1].playing && in->d[1].level >= ON_AIR);
    for (int d = 0; d < 2; d++) {
        const struct ww_deck *k = &in->d[d];
        if (heard && w->fader_said[d] == 1) { done(ID[d]); w->fader_said[d] = 2; }
        if (!k->known || !k->loaded) w->fader_said[d] = 0;
        if (heard || !k->playing) { w->fader_since[d] = 0; continue; }
        if (!w->fader_since[d]) w->fader_since[d] = in->now ? in->now : 1;
        if (w->fader_said[d] || in->now - w->fader_since[d] < 2000) continue;
        w->fader_said[d] = 1;
        say(&(struct xrr_warn){ ID[d], XRR_WARN_INFO, d + 1, "PLAYS, NOT HEARD", k->down ? "The fader of deck %d is down." : "Check the crossfader and TRIM of deck %d.", 4000 });
    }
}
void ww_look(struct ww *w, const struct ww_in *in, unsigned on, int (*say)(const struct xrr_warn *), void (*done)(const char *id))
{
#define WANTED(k) (on & 1u << (k))
    if (WANTED(WW_NEXT)) { if (in->decks) next_look(w, in, say, done); }
    else { if (w->next_said == 1) done("next"); w->next_said = 0; w->next_since = 0; }
    if (WANTED(WW_ROOM)) room_look(w, in, say, done);
    else { if (w->room_said) done("room"); w->room_said = 0; }
    if (WANTED(WW_RED)) red_look(w, in, say, done);
    else { if (w->red_up) done("red"); w->red_up = w->red_n = 0; memset(w->red, 0, sizeof w->red); }
    if (WANTED(WW_STICK)) stick_look(w, in, say, done);
    else { if (w->stick_said[0]) done("stick1"); if (w->stick_said[1]) done("stick2"); memset(w->stick_said, 0, sizeof w->stick_said); memset(w->stick_since, 0, sizeof w->stick_since); }
    if (WANTED(WW_FADER)) { if (in->decks) fader_look(w, in, say, done); }
    else for (int d = 0; d < 2; d++) { if (w->fader_said[d] == 1) done(d ? "fader2" : "fader1"); w->fader_said[d] = 0; w->fader_since[d] = 0; }
    if (WANTED(WW_BUSY)) busy_look(w, in, say);
    else { w->busy_at = 0; w->busy_n = w->busy_i = 0; memset(w->busy, 0, sizeof w->busy); }
}

/* ------------------------------- reading ------------------------------- */
XRR_MAY_LACK(xrr_autoplay_get);
XRR_MAY_LACK(xrr_automix_on);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_cdjview_shows_any);
XRR_MAY_LACK(xrr_cdjview_lent);
XRR_MAY_LACK(xrr_cdjview_pace);

static int words_are(const uint32_t (*c)[2], int n)
{
    for (int i = 0; i < n; i++) { uint32_t v; if (rrp_peek_word(c[i][0], &v) || v != c[i][1]) return 0; }
    return 1;
}
/* The peak of the master since the player looked last, as its own light meter gets it (rr108.h "the master's level") */
static int master_level(void)
{
    static const uint32_t C[][2] = { MASTER_LEVEL_CODE };
    static int known;                    /* one thread; the player's code never changes while it runs */
    uint32_t m, vt, watcher, stat; int32_t lr[2];
    if (!known) { known = words_are(C, sizeof C / sizeof *C) ? 1 : -1; if (known < 0) xrr_log("WARN_RED the master's level cannot be read: not the player's known code"); }
    if (known < 0 || rrp_peek_word(UI_MANAGER_CELL, &m) || m < 0x1000 || rrp_peek_word(m, &vt) || vt != UI_MANAGER_VT ||
        rrp_peek_word(m + UIM_STAT_WATCHER, &watcher) || watcher < 0x1000 || rrp_peek_word(watcher + SW_STAT_MASTER, &stat) || stat < 0x1000 || (stat & 3) || rrp_peek(stat, lr, 8)) return -99;
    if (lr[0] < -25 || lr[0] > 21 || lr[1] < -25 || lr[1] > 21) return -99;
    return lr[0] > lr[1] ? lr[0] : lr[1];
}

/* The room on the stick that is recorded to: asked on a thread of its own every 30 s, because a slow stick may keep it waiting. The player has asked
 * the same at plug-in (UsbStorageManager::check_file_system), so the file system has counted its free blocks already */
struct dev_statfs64 { uint32_t type, bsize; uint64_t blocks, bfree, bavail, files, ffree; uint32_t fsid[2], namelen, frsize, flags, spare[4]; } __attribute__((packed, aligned(4)));
static volatile long g_free = -1; static volatile int g_asking; static char g_dir[160];
#ifndef WARN_STATFS
static long dir_free_kb(const char *dir)
{
    struct dev_statfs64 f;
    memset(&f, 0, sizeof f);
    if (syscall(266, dir, (long)84, &f) || !f.bsize) return -1;          /* statfs64 on ARM: 84 bytes, without padding at the end */
    uint64_t kb = f.bavail * f.bsize / 1024;
    return kb > 0x7fffffff ? 0x7fffffff : (long)kb;
}
#else
static long dir_free_kb(const char *dir) { return WARN_STATFS(dir); }
#endif
static void *ask(void *arg)
{
    (void)arg;
    xrr_thread_tag("warn", "xrr-warnroom");
    long t = xrr_now_ms(), kb = dir_free_kb(g_dir);
    g_free = kb;
    xrr_log("WARN_ROOM %ld MB free for the recording (asked for %ld ms)", kb < 0 ? -1 : kb / 1024, xrr_now_ms() - t);
    __atomic_store_n(&g_asking, 0, __ATOMIC_RELEASE);
    return NULL;
}
static int recording(char *dir, size_t cap)          /* 1 = it records, into dir ("" = its name cannot be read) */
{
    static const uint32_t C[][3] = { REC_CODE };
    static int known;
    uint32_t me, mo, w, vt, p, c; uint8_t on; size_t n = 0, cut = 0;
    if (!known) { known = 1; for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { uint32_t v[2]; if (rrp_peek(C[i][0], v, 8) || v[0] != C[i][1] || v[1] != C[i][2]) known = -1; } }
    dir[0] = 0;
    if (known < 0 || rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_WAVWRITER, &w) || !w
        || rrp_peek_word(w, &vt) || vt != WAVW_VPTR || rrp_peek(w + WAVW_ON, &on, 1) || !on) return 0;
    if (rrp_peek_word(w + WAVW_NAME, &p) || p < 0x1000 || (p & 3)) return 1;
    for (; n + 1 < cap && !rrp_peek_word(p, &c) && c; p += 4) { if (c < 32 || c > 126) { dir[0] = 0; return 1; } if (c == '/') cut = n; dir[n++] = (char)c; }
    dir[dir[0] == '/' ? cut : 0] = 0;
    return 1;
}
static void read_room(struct ww_in *in, long now)
{
    static long at; char dir[160];
    in->rec = recording(dir, sizeof dir);
    if (!in->rec) { at = 0; g_free = -1; return; }
    if (dir[0] && (!at || now - at >= 30000) && !__atomic_exchange_n(&g_asking, 1, __ATOMIC_ACQ_REL)) {
        pthread_t th; pthread_attr_t a;
        at = now ? now : 1; memcpy(g_dir, dir, sizeof g_dir);
        pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 64 * 1024);
        if (pthread_create(&th, &a, ask, NULL)) __atomic_store_n(&g_asking, 0, __ATOMIC_RELEASE);
        pthread_attr_destroy(&a);
    }
    in->free_kb = g_free;
}
static void read_deck(struct ww_deck *k, int d)
{
    struct rrp_transport t; struct rrp_status st; struct rrp_mix mix; uint32_t state, id, seen_; int kind;
    k->known = 0; k->left_ms = k->total_ms = 0; k->playing = k->level = 0; k->looping = 1;
    if (rrp_deck_rec(d, &state, &kind, &id)) return;
    k->loaded = state == RRP_DECK_LOADED; k->loading = state != RRP_DECK_LOADED && !rrp_deck_bare(state); k->known = 1;       /* a number we do not know: something is under way */
    if (!k->loaded) return;
    if (rrp_deck_transport(d, &t, &seen_) || rrp_deck_status(d, &st) || rrp_deck_mix(d, &mix)) return;
    k->playing = t.playing; k->level = mix.level; k->down = mix.fader < ON_AIR; k->looping = st.looping;
    k->total_ms = t.total_ms; k->left_ms = t.total_ms > t.elapsed_ms ? t.total_ms - t.elapsed_ms : 0;
}
void ww_read(struct ww_in *in, long now, const int text[2], unsigned on)
{
    static long decks_at, room_at;
    static int rec; static long kb = -1;
    memset(in, 0, sizeof *in);
    in->now = now; in->free_kb = -1; in->level = -99;
    if (on & (1u << WW_NEXT | 1u << WW_FADER) && now - decks_at >= 500) {
        decks_at = now; in->decks = 1;
        for (int d = 0; d < 2; d++) read_deck(&in->d[d], d);
        for (int d = 2; d < decks_now(); d++) { struct xdeck x; in->others |= xdeck_now(d, &x) && x.playing && x.level >= ON_AIR; }
        int hand = auto_on() && auto_change() == MXC_HAND;       /* Radio, and you start its songs: nobody helps then */
        in->helped = (!hand && (xrr_cfg_on("radio", 0) || (xrr_autoplay_get && xrr_autoplay_get() == 1) || (xrr_automix_on && xrr_automix_on() > 0))) || (xrr_practice_on && xrr_practice_on());
    }
    for (int d = 0; d < 2; d++) in->d[d].text = text[d];
    if (on & 1u << WW_ROOM) { if (now - room_at >= 1000) { room_at = now; read_room(in, now); rec = in->rec; kb = in->free_kb; } in->rec = rec; in->free_kb = kb; }
    if (on & 1u << WW_RED) in->level = master_level();
    if (on & 1u << WW_BUSY && xrr_cdjview_pace && xrr_cdjview_shows_any) {
        in->view = xrr_cdjview_shows_any() && !(xrr_cdjview_lent && xrr_cdjview_lent());
        in->frames = xrr_cdjview_pace(&in->step);
    }
}
