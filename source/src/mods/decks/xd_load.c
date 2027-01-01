/* xd_load.c -- ExtendRR, extra decks: the two threads that get a song from the stick into the window. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One reader for all extra decks: they never ask the stick for two things at once. Both threads are ordinary ones, so
 * everything the player does for its sound comes first. A file changes hands by `phase`: only the thread it names may
 * touch it, so nothing is freed that is in use.
 */
#include "xd_need.h"

#define LEAVE_WHILE_LOADING_MB 60                /* if the player takes memory itself while we load, we stop */

/* ---- the window: a ring of frames, written by the decoder, read by two threads ---- */
int xd_win_has(const struct xd_deck *k, int32_t from, int32_t to)
{
    uint32_t len = k->len;
    if (from < 0) from = 0;
    if (len && to > (int32_t)len) to = (int32_t)len;
    if (to <= from) return 1;
    uint32_t shift = __atomic_load_n(&k->shift, __ATOMIC_ACQUIRE);               /* odd: it is being moved just now */
    int all = (uint32_t)from >= __atomic_load_n(&k->from, __ATOMIC_ACQUIRE) && (uint32_t)to <= __atomic_load_n(&k->to, __ATOMIC_ACQUIRE);
    return all && !(shift & 1) && shift == __atomic_load_n(&k->shift, __ATOMIC_ACQUIRE);
}
int xd_win_read(void *deck, int32_t from, xd_f2 *out, int n)
{
    struct xd_deck *k = deck;
    uint32_t shift = __atomic_load_n(&k->shift, __ATOMIC_ACQUIRE), a = __atomic_load_n(&k->from, __ATOMIC_ACQUIRE), b = __atomic_load_n(&k->to, __ATOMIC_ACQUIRE);
    for (int i = 0; i < n; ) {
        int64_t p = (int64_t)from + i;
        if (p < (int64_t)a || p >= (int64_t)b) { out[i++] = (xd_f2){ 0, 0 }; continue; }
        uint32_t at = (uint32_t)p & (XD_WIN - 1), m = (uint32_t)(n - i);
        if (m > b - (uint32_t)p) m = b - (uint32_t)p;
        if (m > XD_WIN - at) m = XD_WIN - at;
        memcpy(out + i, k->win + at, m * sizeof *out);
        i += (int)m;
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if ((shift & 1) || shift != k->shift || k->from > (from < 0 ? 0u : (uint32_t)from)) memset(out, 0, (size_t)n * sizeof *out);           /* it was written over meanwhile */
    return n;
}
static void win_to(struct xd_deck *k, uint32_t at)           /* empty, and goes on at this frame */
{
    __atomic_add_fetch(&k->shift, 1, __ATOMIC_SEQ_CST);
    k->to = 0; k->from = at; k->w.back_n = 0; __atomic_store_n(&k->to, xd_land_take(k, at), __ATOMIC_SEQ_CST);        /* what a jump has already */
    __atomic_add_fetch(&k->shift, 1, __ATOMIC_SEQ_CST);
}

/* ---- the decoder ---- */
/* The hand is on the record and turns it back: a second of the song before what is here, as long as less than two lie behind the place. It is written into the
 * ring below `from`, and only then does `from` go there; what lay at that place of the ring is the far end, 9 s ahead, and goes first. 1 = there may be more to do */
static int dec_back(struct xd_deck *k, uint32_t p)
{
    struct xd_hand *w = &k->w;
    if (!w->back_n) {
        if (!xd_hand_wants(k) || !k->from || p < k->from || p >= k->from + 2 * XD_RATE) return 0;
        w->back_n = k->from > XD_RATE ? XD_RATE : k->from; w->back_at = k->from - w->back_n; w->back_has = 0;
        if (k->to > w->back_at + XD_WIN) { __atomic_store_n(&k->to, w->back_at + XD_WIN, __ATOMIC_SEQ_CST); __atomic_thread_fence(__ATOMIC_SEQ_CST); }
    }
    uint32_t at = w->back_at + w->back_has, n = w->back_n - w->back_has, room = XD_WIN - (at & (XD_WIN - 1));
    if (n > 1152) n = 1152;
    if (n > room) n = room;
    int got = xd_dec_read44(&k->d, at, k->win + (at & (XD_WIN - 1)), (int)n);
    if (got <= 0) { w->back_n = 0; return 0; }
    if ((w->back_has += (uint32_t)got) >= w->back_n) { __atomic_store_n(&k->from, w->back_at, __ATOMIC_SEQ_CST); w->back_n = 0; }
    return 1;
}
static int dec_more(struct xd_deck *k)           /* 1 = there may be more to do at once */
{
    int32_t place = __atomic_load_n(&k->place, __ATOMIC_ACQUIRE);
    uint32_t p = place < 0 ? 0 : (uint32_t)place, start = p > XD_STAYS ? p - XD_STAYS : 0;    /* Master Tempo looks a little back, and a jump may take back what is made ahead (xd_hop.c) */
    xd_dec_scan(&k->d);
    if (k->d.whole && k->partial_flac) __atomic_store_n(&k->partial_flac, 0, __ATOMIC_RELEASE);
    if (k->d.whole && !k->len) k->len = xd_dec_len44(&k->d);
    if ((xd_hand_wants(k) ? p < k->from : xd_win_low(k, p)) || p > k->to + XD_RATE) win_to(k, start);       /* a jump out of what is here; a second ahead of it is soon here */
    if (dec_back(k, p)) return 1;
    uint32_t lim = (uint32_t)k->h.lim;
    if (k->to >= p + (XD_WIN - XD_BACK) || (lim >= p + XD_HOP_MORE && k->to >= lim)) return 0;
    uint32_t n = 1152, room = XD_WIN - (k->to & (XD_WIN - 1));
    if (n > room) n = room;
    if (k->to + n > k->from + XD_WIN) { __atomic_store_n(&k->from, k->to + n - XD_WIN, __ATOMIC_SEQ_CST); __atomic_thread_fence(__ATOMIC_SEQ_CST); }
    int got = xd_dec_read44(&k->d, k->to, k->win + (k->to & (XD_WIN - 1)), (int)n);
    k->hungry = got == XD_NOT_YET;
    if (got == XD_BROKEN) { k->why = XD_W_FORMAT; return 0; }
    if (got <= 0) { if (!got && k->to < k->len) k->len = k->to; return 0; }  /* fewer frames than its header says */
    __atomic_store_n(&k->to, k->to + (uint32_t)got, __ATOMIC_RELEASE);
    return 1;
}
void *xd_dec_thread(void *run)
{
    static uint32_t seen[XD_MAX], songs;         /* bytes of the file that were not enough to open it */
    xrr_thread_tag("xd_dec", "xrr_xd_dec");
    struct xd_self me = { 0, 0 };
    for (int more = 0, hurry = 0; ; ) {
        xd_power_mine(XD_C_DECODE, &me);
        if (__atomic_load_n(&xd_run, __ATOMIC_ACQUIRE) != (unsigned)(uintptr_t)run) break;
        if (!hurry) usleep(more ? 1000 : 5000);
        more = hurry = 0;
        for (int x = 0; x < XD_MAX; x++) {
            struct xd_deck *k = &xd_deck[x];
            int phase = __atomic_load_n(&k->phase, __ATOMIC_ACQUIRE);
            if (phase == XD_P_CLOSE) {
                __atomic_store_n(&k->song, 0, __ATOMIC_SEQ_CST);
                seen[x] = k->hungry = 0; k->format = NULL;
                if (__atomic_load_n(&k->t_song, __ATOMIC_SEQ_CST)) continue;
                pthread_mutex_lock(&xd_m);
                k->i.file_type = RRP_FILE_UNKNOWN;
                pthread_mutex_unlock(&xd_m);
                xd_dec_end(k); xd_dec_close(&k->d);
                win_to(k, 0);
                __atomic_store_n(&k->phase, XD_P_CLOSED, __ATOMIC_RELEASE);
            } else if (phase == XD_P_FILL && (k->song || !k->why)) {         /* with the stick gone it goes on as far as the file is here */
                if (k->song) {
                    int m = xd_land_fill(k, k->place) || dec_more(k); int32_t p = k->place;
                    more |= m; hurry |= m && (int64_t)k->to - (p < 0 ? 0 : p) < XD_RATE;         /* less than a second ahead of the place */
                    continue;
                }
                if (k->want) continue;           /* the reader will close this source before starting the next one */
                uint32_t here = k->f.got;
                if (seen[x] == here) continue;
                seen[x] = here;
                int why = xd_dec_open(&k->d, k->f.p, k->f.size, &k->f.got);
                k->hungry = why == XD_W_BUSY;
                if (why == XD_W_BUSY) continue;
                seen[x] = 0;
                if (why != XD_OK) { k->why = why; continue; }
                k->len = k->d.whole || k->d.kind == XD_FMT_FLAC ? xd_dec_len44(&k->d) : 0;
                __atomic_store_n(&k->partial_flac, k->d.kind == XD_FMT_FLAC && !k->d.whole, __ATOMIC_RELEASE);
                k->format = xd_dec_format(&k->d);
                win_to(k, 0);
                /* A new request may have arrived while the decoder was opening.
                 * Publish the type and song together with respect to snapshots. */
                pthread_mutex_lock(&xd_m);
                if (!k->want) {
                    k->i.file_type = k->d.kind == XD_FMT_FLAC ? RRP_FILE_FLAC : RRP_FILE_OTHER;
                    __atomic_store_n(&k->song, ++songs, __ATOMIC_RELEASE);
                }
                pthread_mutex_unlock(&xd_m);
                more = hurry = 1;
            }
        }
    }
    memset(seen, 0, sizeof seen);
    __atomic_sub_fetch(&xd_threads, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

/* ---- the reader ---- */
/* The decoder has let go of the song, and before it the thread that works ahead: all of its memory goes back to the system now, not with
 * the next song. The addresses of the window stay, and Master Tempo's worker finds silence there */
static void give_back(struct xd_deck *k, int more)           /* more: the next song needs the window at once */
{
    uint32_t file = k->f.room, win = k->f.size ? (uint32_t)(XD_WIN * sizeof *k->win) : 0; int x = (int)(k - xd_deck);
    xd_file_drop(&k->f);
    uint32_t lands = (uint32_t)xd_hop_give_back(k) + (more ? 0 : xd_hold_give_back(k));
    /* The next song can be much shorter. Keep the address, but discard
     * the previous song's pages even on a direct replacement. */
    if (k->win && win) madvise(k->win, win, MADV_DONTNEED);
    if (file) xrr_log("XD deck %d: %u.%u MB given back: the file %u.%u, the sound around the place %u.%u", x + 3, (file + win + lands) >> 20, ((file + win + lands) >> 10 & 1023) * 10 / 1024,
                      file >> 20, (file >> 10 & 1023) * 10 / 1024, (win + lands) >> 20, ((win + lands) >> 10 & 1023) * 10 / 1024);
}
/* Nothing of it can be played: too short a piece was here when the stick went or got too slow, or no decoder takes it */
static int is_lost(const struct xd_deck *k) { return k->why && (!k->song || !k->ready_ms); }
static void start_song(struct xd_deck *k)
{
    char path[sizeof k->path]; int want; uint32_t bpm;
    pthread_mutex_lock(&xd_m);
    want = k->want; if (want == 1) __atomic_store_n(&k->opens, 1, __ATOMIC_RELEASE);          /* before `want` goes: xrr_xd_in_use() has no lock */
    __atomic_store_n(&k->want, 0, __ATOMIC_RELEASE); memcpy(path, k->path, sizeof path); bpm = k->i.bpm_x100;
    if (want) k->why = XD_OK;                    /* a lost one goes on saying why */
    pthread_mutex_unlock(&xd_m);
    give_back(k, want == 1);
    if (want) {
        xd_file_close(&k->f);
        k->wait_ms = 0;
        /* The previous decoder has closed. Apply the Loading row to this
         * song, even when the extra-deck engine has stayed running. */
        k->d.feed = xrr_cfg_on("deckc_stream_flac", 0) ? &k->feed : NULL;
        __atomic_store_n(&k->feed.stop, 0, __ATOMIC_RELEASE);
    }
    k->len = 0; k->ready_ms = 0;
    int why = want != 1 ? XD_W_NO_SONG : k->left ? XD_W_STICK : xd_file_open(&k->f, path);
    if (want == 1) k->why = why;
    if (why == XD_OK) { const int left = xd_mem_left_mb(); xd_hold_room(k, bpm, left < 0 ? -1 : left > (int)(k->f.size >> 20) + (int)XD_LEAVE_MB ? left - (int)(k->f.size >> 20) - (int)XD_LEAVE_MB : 0); }          /* now, not at the moment it is needed */
    __atomic_store_n(&k->phase, why == XD_OK ? XD_P_FILL : XD_P_NONE, __ATOMIC_RELEASE);
    pthread_mutex_lock(&xd_m); __atomic_store_n(&k->opens, 0, __ATOMIC_RELEASE); pthread_mutex_unlock(&xd_m);
}
/* The player lets go of this stick (USB STOP) or it was pulled. A song that is here as a whole does not notice. One that is still being read keeps what is
 * here and plays that far; its file is closed within one read, or the player could not unmount the stick for 10 s. Any thread, no waiting */
void xd_stick_goes(int kind)
{
    pthread_mutex_lock(&xd_m);
    for (int x = 0; x < XD_MAX; x++) if (xd_deck[x].i.kind == kind) xd_deck[x].left = 1;
    pthread_mutex_unlock(&xd_m);
}
void *xd_read_thread(void *run)
{
    unsigned pieces = 0; long last = xrr_now_ms();
    xrr_thread_tag("xd_read", "xrr_xd_read");
    xrr_thread_io_low();
    struct xd_self me = { 0, 0 };
    while (__atomic_load_n(&xd_run, __ATOMIC_ACQUIRE) == (unsigned)(uintptr_t)run) {
        int did = 0;
        xd_power_mine(XD_C_READ, &me);
        long now = xrr_now_ms(); uint32_t round = (uint32_t)(now - last); last = now;
        for (int x = 0; x < XD_MAX; x++) {
            struct xd_deck *k = &xd_deck[x];
            int phase = __atomic_load_n(&k->phase, __ATOMIC_ACQUIRE);
            if (phase == XD_P_CLOSED || (phase == XD_P_NONE && k->want)) { start_song(k); did = 1; continue; }
            if (k->want) { if (phase == XD_P_FILL) { __atomic_store_n(&k->phase, XD_P_CLOSE, __ATOMIC_RELEASE); xd_dec_end(k); } continue; }
            if (phase == XD_P_FILL && is_lost(k)) { __atomic_store_n(&k->phase, XD_P_CLOSE, __ATOMIC_RELEASE); xd_dec_end(k); continue; }
            if (phase != XD_P_FILL || k->f.fd < 0) continue;
            if (k->left && !k->why) k->why = XD_W_STICK;
            if (k->why) { close(k->f.fd); k->f.fd = -1; xd_dec_end(k); continue; } /* nothing more is read of it: no file stays open on its stick */
            if (xd_decks_need()) { k->wait_ms += round; continue; }
            if (!(++pieces & 15)) { int left = xd_mem_left_mb(); if (left >= 0 && left < LEAVE_WHILE_LOADING_MB) { k->why = XD_W_MEMORY; xd_dec_end(k); continue; } }
            uint32_t before = k->f.read_ms;
            int rc = xd_file_piece(&k->f);
            if (rc < 0) { k->why = rc == -2 ? XD_W_SLOW : XD_W_STICK; xd_dec_end(k); }
            usleep((k->f.read_ms - before + 2) * 1000);      /* as long as it took: half of the stick's time stays free */
            did = 1;
        }
        if (!did) usleep(20000);
    }
    /* On shutdown the reader takes ownership only after the decoder and
     * the work-ahead thread have both stopped using the song. */
    while (__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE) > 1) usleep(5000);
    for (int x = 0; x < XD_MAX; x++) {
        struct xd_deck *k = &xd_deck[x];
        xd_dec_end(k);
        xd_dec_close(&k->d);
        k->song = k->t_song = k->hungry = 0;
        k->format = NULL;
        k->partial_flac = 0;
        pthread_mutex_lock(&xd_m);
        k->i.file_type = RRP_FILE_UNKNOWN;
        pthread_mutex_unlock(&xd_m);
        give_back(k, 0); xd_file_close(&k->f);
        k->phase = XD_P_NONE; k->want = 0; k->len = 0; k->why = XD_OK;
        xd_hop_forget(k, 0);
    }
    __atomic_sub_fetch(&xd_threads, 1, __ATOMIC_SEQ_CST);
    return NULL;
}
