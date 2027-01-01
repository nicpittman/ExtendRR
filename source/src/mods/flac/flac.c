/* flac.c -- ExtendRR: FLAC playback (d14, test).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The RR (fw 1.08) has readers for WAV, MP3, AAC/M4A/MP4 and AIFF only. The
 * reader is chosen in common::ReaderImpl::loadFile 0x3d248 purely by the end of
 * the path (endsWithIgnoreCase 0x40220: ".WAV" first).
 *
 * Route (RAM only, three inline hooks, all stock-checked):
 *  1. endsWithIgnoreCase: only for its call from loadFile's ".WAV" test
 *     (return address 0x3d290), a path ending in ".flac" counts as WAV, so the
 *     player builds a FileReadWav (0x6f0 bytes) for it.
 *  2. AbstractFileReader::fileOpen 0x2ec34 (opens the player's own stream at
 *     +4, then calls the reader's analyze): for a FileReadWav whose path ends
 *     in ".flac" we point the object at our vtable first -- a copy of
 *     FileReadWav's (same RTTI) with analyze, fileRead and the destructors
 *     replaced. Our analyze opens dr_flac on the player's stream (USB or
 *     link, page-buffered) and fills the WAV fields: +20 length (frames),
 *     +24 rate, +28 channels, +30 bits, +32 bytes/s, +48 bytes per sample.
 *     fileRead(pos, Float2 *out, n) decodes stereo float (-1..1) like WAV's.
 *  3. DBSA_file_type_check 0x21e884 (folder browsing): a name ending in
 *     ".flac" that stock doesn't know (-1) is listed as WAV (11).
 *  4. wav_analyze 0x1c5b7c (d15, folder browsing): the RR reads a listed
 *     file's length, format and tags with the parser of its type. On a
 *     .flac the WAV parser fails (no title, no length); then we fill the
 *     same track-info record from the FLAC's STREAMINFO and Vorbis comments.
 *
 * Rates: the player takes 44.1 / 48 kHz (isSupportedSampleRate). 88.2 / 96
 * kHz are filtered and halved, 176.4 / 192 kHz quartered (windowed-sinc FIR).
 * Mono plays on both sides; more than 2 channels: the first two.
 *
 * Every load (any format) is logged once (LOAD ...), so the test also shows
 * what happens with FLAC from the rekordbox database.
 *
 * Settings: flac = on | off (default off while testing).
 */
#include "../../core/xrr.h"

#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../../../third_party/dr_libs/dr_flac.h"          /* implementation: dr_flac_impl.c */
#include "../keep/keep.h"
#include "../../platform/decks.h"

/* ---- rbp 1.08 ---- */
#define FT_WAV    11

typedef int (*fn_ew)(const char *, const char *);
typedef int (*fn_fo)(void *reader, const void *track);
typedef int (*fn_ft)(void *, const uint16_t *);
typedef int (*fn_wa)(void *ctx, uint8_t *info);
static fn_ew g_ew; static fn_fo g_fo; static fn_ft g_ft; static fn_wa g_wa;
static volatile int g_on;                            /* new loads and folder lists; a loaded FLAC plays on through its own vtable */

/* ---- juce::InputStream of the reader (+4): read 16, getPosition 88, setPosition 92 ---- */
typedef int (*fn_sread)(void *s, void *buf, int n);
typedef int (*fn_sset)(void *s, int64_t pos);
typedef int64_t (*fn_slen)(void *s);
typedef void (*fn_dtor)(void *);
static void **stream_slot(void *rd) { return (void **)((char *)rd + WAV_STREAM_OFF); }
static void *stream_of(void *rd) { return *stream_slot(rd); }
static void s_delete(void *s) { ((fn_dtor)(uintptr_t)(*(uint32_t **)s)[STREAM_D0_SLOT])(s); }
static int s_read(void *s, void *b, int n) { return ((fn_sread)(uintptr_t)(*(uint32_t **)s)[4])(s, b, n); }
static int s_set(void *s, int64_t p) { return ((fn_sset)(uintptr_t)(*(uint32_t **)s)[23])(s, p); }
static int64_t s_len(void *s) { return ((fn_slen)(uintptr_t)(*(uint32_t **)s)[2])(s); }

/* ---- small math (no libm on the unit) ---- */
static double sin_r(double x)                       /* any x */
{
    const double PI = 3.141592653589793, TAU = 6.283185307179586;
    x -= TAU * (double)(int64_t)(x / TAU);
    if (x > PI) x -= TAU; else if (x < -PI) x += TAU;
    double x2 = x * x, t = x, s = x;
    for (int k = 1; k < 14; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
    return s;
}
static double cos_r(double x) { return sin_r(x + 1.5707963267948966); }

/* ---- per reader state ---- */
#define NST 8
#define SEEK_RETRY     4096u                        /* frames of silence after a failed seek before the next try ... */
#define SEEK_RETRY_MAX 65536u                       /* ... doubled per failure up to this (1.5 s at 44.1 kHz) */
#define FREE_STEP_US   500                          /* st_free waits for a running read in steps of this ... */
#define FREE_WARN_MS   2000                         /* log a slow unload once ... */
#define FREE_MAX_MS    5000                         /* then detach a verified stream and defer its deletion */
#define OUT_CHUNK      1024                         /* bounded staging buffer; no allocation on the playback path */
#define MAXTAP 192
#define MARKS  512                                  /* 50 minutes at 44.1 kHz; behind them a place is guessed */
#define MARK_AT 18                                  /* one for every 2^18 frames of the file */
typedef struct {
    void *stream;                                   /* captured once; callbacks never dereference the reader */
    drflac *f;
    int64_t spos, slen;                             /* stream position / length (bytes, from base) */
    int64_t base;                                   /* d29 step 2: bytes of an ID3v2 tag before fLaC */
    int D, ntap;                                    /* decimation, FIR length */
    float h[MAXTAP];
    float hist[MAXTAP][2];                          /* last ntap source frames (ring) */
    int hp;
    uint64_t src_next, out_next, out_len;
    uint32_t rate_in;
    int ch;
    float buf[1024 * 8];
    int bn, bi;                                     /* decoded chunk: frames, next */
    uint32_t gap;                                   /* frames until the next try after a failed seek (0 = the last seek worked) */
    uint64_t mute_from, mute_to;                    /* while gap: these positions play silence without a new seek */
    uint64_t cut;                                   /* output frames from here are past the file's real data (cut short): silence, no reads */
    int eof;                                        /* a stream read stopped at the file's end (not a read error) */
    int dirty;                                      /* a read or seek failed: restart dr_flac before the next seek */
    volatile int gone;                              /* stop further stream calls */
    volatile int detached, writing;                /* after retirement, do not touch the caller's output buffer */
    int lack;                                       /* the last read gave less than it should, and not at the file's end */
    struct { uint64_t to; int64_t lo, hi, at; int tries, run; } way;             /* a jump from memory that was put off half way (seek_near): tries 0 = none */
    struct { uint32_t frame, byte; } mark[MARKS];   /* where in the file the decoder was, about every 6 s of the song (note, seek_near) */
    float pcm[2 * OUT_CHUNK];
} fstate;
/* One slot per open FLAC. A read finds its state here without a lock: it counts itself in (busy),
 * checks that the slot is still its reader's, and counts itself out when it is done. st_free takes
 * rd away first and frees only once nobody is counted in. Both sides use seq_cst, so either the
 * read sees rd gone, or st_free sees the read. g_mx is only for the threads that load and unload. */
static struct { void *volatile rd; fstate *volatile s; volatile int busy; volatile unsigned generation; } g_slot[NST];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static volatile uint32_t g_first_fail;
static volatile uint32_t g_seek_fail, g_free_wait, g_free_slow, g_free_left, g_cuts;
static volatile uint32_t g_near, g_near_ms, g_near_tries, g_near_off;           /* jumps from memory: how many, the longest turn, the most looks for one, put off */
static volatile uint32_t g_loads, g_flac_ok, g_flac_fail, g_listed, g_reads, g_seeks, g_tagged, g_tag_fail;

static fstate *st_use(void *rd, int *slot)          /* counted in; NULL: not ours (nothing to undo) */
{
    for (int i = 0; i < NST; i++) {
        unsigned gen = __atomic_load_n(&g_slot[i].generation, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&g_slot[i].rd, __ATOMIC_SEQ_CST) != rd) continue;
        __atomic_add_fetch(&g_slot[i].busy, 1, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&g_slot[i].rd, __ATOMIC_SEQ_CST) == rd && __atomic_load_n(&g_slot[i].generation, __ATOMIC_SEQ_CST) == gen) { *slot = i; return __atomic_load_n(&g_slot[i].s, __ATOMIC_ACQUIRE); }
        __atomic_sub_fetch(&g_slot[i].busy, 1, __ATOMIC_SEQ_CST);
    }
    return NULL;
}
static void st_done(int slot) { __atomic_sub_fetch(&g_slot[slot].busy, 1, __ATOMIC_SEQ_CST); }
/* A closing slot is reserved until its owner frees it. A deferred stream destructor can
 * itself wait for a firmware thread, so run it off the loader and poll threads, and do
 * not hold g_mx across it. At most NST cleanup threads can exist (one per occupied slot). */
static void st_release(int i, fstate *s)
{
    if (s->f) drflac_close(s->f);
    if (s->detached) s_delete(s->stream);
    pthread_mutex_lock(&g_mx);
    free(s);
    __atomic_store_n(&g_slot[i].s, (fstate *)NULL, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_mx);
}
static void *st_deferred(void *arg)
{
    int i = (int)(uintptr_t)arg;
    pthread_mutex_lock(&g_mx);                     /* the unload publishes ownership before releasing this lock */
    fstate *s = __atomic_load_n(&g_slot[i].s, __ATOMIC_ACQUIRE);
    pthread_mutex_unlock(&g_mx);
    while (__atomic_load_n(&g_slot[i].busy, __ATOMIC_SEQ_CST)) usleep(FREE_STEP_US);
    st_release(i, s);
    xrr_log("FLAC_UNLOAD deferred stream released after the read returned");
    return NULL;
}

/* Only the verified, independently allocated PageBufferedInputStream may be detached.
 * The stock reader destructor skips its stream if reader +4 is NULL (rr108.h). Transfer
 * ownership before it runs; a cleanup thread owns the detached stream until all reads
 * finish. If the class or worker creation cannot be confirmed, wait rather than free
 * an active stream. No lock or allocation is added to the normal playback path. */
static int st_detach(int i, void *rd, fstate *s)
{
    if (stream_of(rd) != s->stream || *(uint32_t *)s->stream != PAGE_STREAM_VPTR ||
        (*(uint32_t **)s->stream)[STREAM_D0_SLOT] != PAGE_STREAM_D0) return 0;
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) return 0;
    pthread_t thread;
    int rc = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (!rc) rc = pthread_create(&thread, &attr, st_deferred, (void *)(uintptr_t)i);
    pthread_attr_destroy(&attr);
    if (rc) return 0;
    __atomic_store_n(&s->detached, 1, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&s->writing, __ATOMIC_SEQ_CST)) usleep(FREE_STEP_US);
    *stream_slot(rd) = NULL;
    return 1;
}

static int st_free(void *rd)
{
    int i, waited = 0, slow = 0, tried = 0;
    fstate *s = NULL;
    pthread_mutex_lock(&g_mx);
    for (i = 0; i < NST; i++) if (g_slot[i].rd == rd) {
        s = __atomic_load_n(&g_slot[i].s, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_slot[i].rd, (void *)NULL, __ATOMIC_SEQ_CST);
        __atomic_store_n(&s->gone, 1, __ATOMIC_SEQ_CST);
        break;
    }
    pthread_mutex_unlock(&g_mx);
    if (i == NST) return 0;
    long t0 = xrr_now_ms();
    while (__atomic_load_n(&g_slot[i].busy, __ATOMIC_SEQ_CST)) {
        long t = xrr_now_ms() - t0;
        if (!slow && t >= FREE_WARN_MS) { slow = 1; xrr_log("FLAC_UNLOAD waiting more than %d ms for an active stream call", FREE_WARN_MS); }
        if (!tried && t >= FREE_MAX_MS) {
            tried = 1;
            pthread_mutex_lock(&g_mx);
            if (st_detach(i, rd, s)) {
                g_free_wait++; g_free_slow++; g_free_left++;
                pthread_mutex_unlock(&g_mx);
                xrr_log("FLAC_UNLOAD stream detached after %d ms; deletion deferred until the read returns", FREE_MAX_MS);
                return 1;
            }
            pthread_mutex_unlock(&g_mx);
            xrr_log("FLAC_UNLOAD cannot detach stream safely; waiting for the active call");
        }
        usleep(FREE_STEP_US); waited = 1;
    }
    pthread_mutex_lock(&g_mx);
    if (waited) g_free_wait++;
    if (slow) g_free_slow++;
    pthread_mutex_unlock(&g_mx);
    st_release(i, s);                              /* stock still owns the stream */
    return 1;
}

/* dr_flac callbacks on the player's stream */
static size_t cb_read(void *u, void *out, size_t n)
{
    fstate *s = u; size_t got = 0;
    while (got < n) {
        if (__atomic_load_n(&s->gone, __ATOMIC_SEQ_CST)) break;   /* the reader is being destroyed */
        int want = n - got > 65536 ? 65536 : (int)(n - got);
        int r = s_read(s->stream, (char *)out + got, want);
        if (r <= 0) break;
        got += (size_t)r;
    }
    s->spos += (int64_t)got;
    s->eof = got < n && s->slen > 0 && s->spos >= s->slen;   /* this read stopped at the file's end; a later failing read clears it (a stick error, not a cut) */
    s->lack = got < n && !s->eof;
    return got;
}
static drflac_bool32 cb_seek(void *u, int off, drflac_seek_origin o)
{
    fstate *s = u;
    if (__atomic_load_n(&s->gone, __ATOMIC_SEQ_CST)) return DRFLAC_FALSE;
    int64_t p = o == DRFLAC_SEEK_SET ? off : o == DRFLAC_SEEK_CUR ? s->spos + off : s->slen + off;
    if (p < 0 || (s->slen > 0 && p > s->slen)) return DRFLAC_FALSE;
    if (!s_set(s->stream, s->base + p)) return DRFLAC_FALSE;
    s->spos = p;
    return DRFLAC_TRUE;
}
static drflac_bool32 cb_tell(void *u, drflac_int64 *c) { *c = ((fstate *)u)->spos; return DRFLAC_TRUE; }

static void fir_design(fstate *s)
{
    if (s->D == 1) { s->ntap = 0; return; }
    int L = s->D == 2 ? 95 : 191;
    double fc = 0.46 / s->D, M = (L - 1) / 2.0, sum = 0;
    for (int k = 0; k < L; k++) {
        double t = k - M, x = 2 * fc * t;
        double sinc = t == 0 ? 2 * fc : sin_r(3.141592653589793 * x) / (3.141592653589793 * t);
        double w = 0.42 - 0.5 * cos_r(6.283185307179586 * k / (L - 1)) + 0.08 * cos_r(12.566370614359172 * k / (L - 1));
        s->h[k] = (float)(sinc * w); sum += sinc * w;
    }
    for (int k = 0; k < L; k++) s->h[k] = (float)(s->h[k] / sum);
    s->ntap = L;
}

static void note(fstate *s)                         /* a chunk was decoded that begins at src_next */
{
    uint64_t i = s->src_next >> MARK_AT;
    if (s->bn > 0 && i < MARKS && !s->mark[i].byte && s->spos > 0) { s->mark[i].frame = (uint32_t)s->src_next; s->mark[i].byte = (uint32_t)s->spos; }
}
/* next source frame (stereo). 0: no more data before the file's known end; the caller seeks afresh
 * rather than calling these zero frames the next positions in the track. */
static int src_frame(fstate *s, float *l, float *r)
{
    if (s->bi >= s->bn) {
        s->bn = s->f ? (int)drflac_read_pcm_frames_f32(s->f, 1024, s->buf) : 0;
        s->bi = 0;
        if (s->bn <= 0) {
            s->bn = 0;
            if (s->f && s->src_next >= s->f->totalPCMFrameCount) { *l = *r = 0.f; return 1; }  /* end of track: silence, not a read error */
            return 0;
        }
        note(s);
    }
    const float *p = s->buf + s->bi * s->ch;
    *l = p[0]; *r = s->ch > 1 ? p[1] : p[0];
    s->bi++; s->src_next++;
    return 1;
}
static void push(fstate *s, float l, float r) { s->hist[s->hp][0] = l; s->hist[s->hp][1] = r; s->hp = (s->hp + 1) % s->ntap; }

/* position the decoder so that the next output frame is pos. 0: dr_flac could not seek (read error,
 * damaged file); it then stands at its old frame or at 0, so nothing it decodes belongs to pos. */
static void seek_failed(fstate *s, uint64_t pos, uint64_t n)
{
    g_seek_fail++;
    s->gap = !s->gap ? SEEK_RETRY : s->gap < SEEK_RETRY_MAX ? s->gap * 2 : SEEK_RETRY_MAX;
    s->mute_from = pos; s->mute_to = pos + n + s->gap;
}

/* After a failed read or seek, dr_flac's frame count and the stream's byte position may disagree, and
 * dr_flac answers a seek to the frame it thinks it is on with "already there", without reading. Its seek
 * to frame 0 is the one that always starts again from the first frame and clears the frame state, so go
 * there first; when it already counts 0, step to frame 1 first, so that the seek to 0 is a real one.
 * Public calls only, no allocation. 0: the stick still does not answer. */
static int restart(drflac *f)
{
    if (f->currentPCMFrame == 0 && !drflac_seek_to_pcm_frame(f, 1)) return 0;
    return drflac_seek_to_pcm_frame(f, 0) && f->currentPCMFrame == 0;
}
static void cut_at(fstate *s, uint64_t pos)         /* the file's data ends before this output frame */
{
    if (pos < s->cut) { s->cut = pos; g_cuts++; }
    s->gap = 0;
}

/* A deck whose stick is gone plays from memory (src/mods/keep), and what is not there never comes. Silence in place of it would count as decoded sound,
 * and Song rescue would loop it. So such a read is told, as the player's own WAV reader does: the decoder stops, and asks for the same piece again when
 * Song rescue lets it. And a seek by halves (a FLAC without a table) looks far behind its place first: there seek_near comes first, else frame by frame. No lock in here */
XRR_MAY_LACK(xrr_keep_gone);
static int from_memory(const fstate *s) { return xrr_keep_gone && xrr_keep_gone(s->stream); }
static void tell(void *rd, fstate *s)
{
    if (!s->gap || __atomic_load_n(&s->gone, __ATOMIC_SEQ_CST) || !from_memory(s)) return;
    uint32_t to = *(uint32_t *)((char *)rd + READER_TELLS);
    if (!to || (*(uint32_t **)(uintptr_t)to)[2] != PCMR_TOLD) return;
    s->gap = 0; s->out_next = UINT64_MAX; s->dirty = 1;                          /* the next read seeks, wherever it is */
    ((void (*)(uint32_t, int, int))(uintptr_t)PCMR_TOLD)(to, PCMR_NOREAD, 0);
}

/* Song rescue holds a part of the song, and the file's beginning may not be in it. dr_flac needs that for a jump back without a table, and for every jump
 * after a read that failed: a long loop ended there (emulator, 26 December), and no hot cue worked. So the place is guessed from where the decoder has been, a
 * frame is decoded there, and its own number says how far off it is. Nothing is read that is not here: one read that fails, and the player's own thread
 * reads nothing more until Song rescue wakes it */
int rr_flac_at(drflac *f, uint64_t byte, const int *lack);            /* third_party/dr_libs/dr_flac_impl.c */
XRR_MAY_LACK(xrr_keep_near);
/* Not longer than NEAR_MS in one turn. The decoder's thread does this, not the sound's, but a cue that is pressed meanwhile waits for it, too. What is not
 * done by then is put off: the decoder is told, as with a read that failed, Song rescue lets it ask again within 0.1 s, and it goes on where it was, at most
 * LOOKS looks in all. If it asks for another place by then, that one is what counts */
#define NEAR_MS 250
#define GUESSES 3
#define LOOKS 32
#define NEAR_STEP 8192                               /* frames decoded between two looks at the clock */
static int off(long t0) { long ms = xrr_now_ms() - t0; if (ms > (long)g_near_ms) g_near_ms = (uint32_t)ms; return ms >= NEAR_MS; }
static int put_off(void) { g_near_off++; return -1; }
static int run_up(drflac *f, uint64_t to, long t0)   /* from the frame that was found to the place itself */
{
    while (f->currentPCMFrame < to) {
        const uint64_t n = to - f->currentPCMFrame < NEAR_STEP ? to - f->currentPCMFrame : NEAR_STEP;
        if (drflac_read_pcm_frames_f32(f, n, NULL) != n) return 0;
        if (off(t0) && f->currentPCMFrame < to) return put_off();
    }
    return f->currentPCMFrame == to;
}
static int seek_near(fstate *s, uint64_t to)         /* 1 = it stands there, 0 = it cannot, -1 = put off */
{
    drflac *f = s->f; const int64_t first = (int64_t)f->firstFLACFramePosInBytes; const uint64_t all = f->totalPCMFrameCount; const long t0 = xrr_now_ms();
    if (!xrr_keep_near || !all || to >= all || s->slen <= first) return 0;
    const double rate = (double)(s->slen - first) / (double)all;
    const int64_t some = 8192 + 2 * (int64_t)(f->maxBlockSizeInPCMFrames ? f->maxBlockSizeInPCMFrames : 4096) * f->channels * (f->bitsPerSample / 8 + 1);         /* what dr_flac reads ahead, and two blocks at their largest */
    const uint64_t soon = s->rate_in + (uint64_t)f->maxBlockSizeInPCMFrames;      /* so much is decoded on the way: a second. In silence that is 150 bytes of the file, so the looks go on until they are that near */
    int64_t lo = first - 1, hi = s->slen, at = first + (int64_t)((double)to * rate) - some; int tries = 0;
    if (s->way.tries && s->way.to == to) {
        if (s->way.run) { int r = f->currentPCMFrame <= to ? run_up(f, to, t0) : 0; if (r >= 0) s->way.tries = 0; return r; }
        lo = s->way.lo; hi = s->way.hi; at = s->way.at; tries = s->way.tries;
    } else {
        g_near++;
        for (int i = (int)(to >> MARK_AT) < MARKS ? (int)(to >> MARK_AT) : MARKS - 1; i >= 0; i--)
            if (s->mark[i].byte && s->mark[i].frame <= to) { at = (int64_t)s->mark[i].byte + (int64_t)((double)(to - s->mark[i].frame) * rate) - some; break; }
    }
    s->way.tries = 0; s->way.run = 0;
    while (tries < LOOKS) {
        if (at <= lo || at >= hi || tries > GUESSES) at = lo + (hi - lo) / 2;      /* loud and quiet parts: a guess may creep. By halves an hour takes 20 at most */
        if (to <= soon || hi - lo <= 64) at = lo;    /* its first second, or so near that it is the same frame */
        if (at < first) at = first;
        if ((at = xrr_keep_near(s->stream, s->base + at, (int)some) - s->base) < first) return 0;
        s->lack = 0; if (!rr_flac_at(f, (uint64_t)at, &s->lack)) return 0;
        if ((uint32_t)++tries > g_near_tries) g_near_tries = (uint32_t)tries;
        const uint64_t is = f->currentPCMFrame;
        if (is <= to && (to - is <= soon || at == lo)) {
            int r = run_up(f, to, t0); if (r < 0) { s->way.to = to; s->way.tries = tries; s->way.run = 1; }
            return r;
        }
        if (is <= to) { lo = at; at += (int64_t)((double)(to - is) * rate) - some; }
        else { if (at <= first || at >= hi) return 0; hi = at; at -= (int64_t)((double)(is - to) * rate) + some; }
        if (off(t0)) { s->way.to = to; s->way.lo = lo; s->way.hi = hi; s->way.at = at; s->way.tries = tries; return put_off(); }
    }
    return 0;
}
static int seek_out(fstate *s, uint64_t pos)
{
    uint64_t s0 = pos * (uint64_t)s->D, start = s->ntap && s0 >= (uint64_t)(s->ntap - 1) ? s0 - (uint64_t)(s->ntap - 1) : (s->ntap ? 0 : s0);
    s->bn = s->bi = 0;
    if (s->f) {
        const int alone = from_memory(s) != 0, near = alone ? seek_near(s, start) : 0;
        s->f->_noBinarySearchSeek = alone;
        if (near < 0) { s->dirty = 1; return 0; }
        s->way.tries = 0;
        if (near) s->dirty = 0;
        else {
            if (alone) s->dirty = 1;                 /* it stands anywhere now */
            if (s->dirty) { if (!restart(s->f)) return 0; s->dirty = 0; }
            if (!drflac_seek_to_pcm_frame(s->f, start)) { s->dirty = 1; return 0; }
        }
        s->eof = 0;                                  /* only the read below says whether the data is there */
        /* dr_flac's same-frame seek path can succeed without I/O, so the first read must succeed too. */
        s->bn = (int)drflac_read_pcm_frames_f32(s->f, 1024, s->buf);
        if (s->bn <= 0) { s->bn = 0; if (start < s->f->totalPCMFrameCount) { s->dirty = 1; return 0; } }
    }
    s->src_next = start; s->out_next = pos; note(s);
    if (s->ntap) {
        memset(s->hist, 0, sizeof s->hist); s->hp = 0;
        while (s->src_next < s0) { float l, r; if (!src_frame(s, &l, &r)) { s->dirty = 1; return 0; } push(s, l, r); }
    }
    return 1;
}
/* out_next = pos, or 0 = play silence for this read. A failed seek is tried again after gap frames,
 * at once when the player asks for a place outside the muted stretch (the DJ jumps). */
static int seek_ready(fstate *s, uint64_t pos, uint64_t n)
{
    if (pos >= s->out_len || pos >= s->cut) return 0;   /* past the end, or past the data of a file cut short: silence, no reads */
    if (s->gap ? pos >= s->mute_from && pos + n <= s->mute_to : pos == s->out_next) return !s->gap;
    g_seeks++;
    s->eof = 0;
    if (seek_out(s, pos)) { s->gap = 0; return 1; }
    if (s->eof) cut_at(s, pos);                      /* the seek or its first read ran into the file's end */
    else seek_failed(s, pos, n);
    return 0;
}

/* ---- our vtable entries ---- */
static void f_d1(void *rd) { st_free(rd); ((fn_dtor)(uintptr_t)WAV_D1)(rd); }
static void f_d0(void *rd) { st_free(rd); ((fn_dtor)(uintptr_t)WAV_D0)(rd); }

static int f_analyze(void *rd, const void *vbr)
{
    (void)vbr;
    st_free(rd);
    if (!stream_of(rd)) return 0;
    fstate *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->stream = stream_of(rd);
    s->slen = s_len(s->stream);
    /* d29 step 2: dr_flac 0.13.4's own ID3 skip fails on a tagged file (T2_flac44.flac, bench), so
     * dr_flac sees the file from fLaC on: every read and seek is moved by the tag's size. */
    uint8_t id[10];
    s_set(s->stream, 0);
    if (s->slen > 52 && s_read(s->stream, (char *)id, 10) == 10 && !memcmp(id, "ID3", 3) && !((id[6] | id[7] | id[8] | id[9]) & 0x80)) {
        int64_t b = 10 + ((int64_t)id[6] << 21 | (int64_t)id[7] << 14 | (int64_t)id[8] << 7 | id[9]) + ((id[5] & 0x10) ? 10 : 0);
        if (b + 42 < s->slen) { s->base = b; s->slen -= b; }
    }
    s_set(s->stream, s->base);
    s->spos = 0;
    s->f = drflac_open(cb_read, cb_seek, cb_tell, s, NULL);
    if (!s->f) { free(s); return 0; }
    uint32_t r = s->f->sampleRate;
    s->D = r == 44100 || r == 48000 ? 1 : r == 88200 || r == 96000 ? 2 : r == 176400 || r == 192000 ? 4 : 0;
    s->ch = s->f->channels;
    if (!s->D || s->ch < 1 || s->ch > 8 || !s->f->totalPCMFrameCount) { drflac_close(s->f); free(s); return 0; }
    s->rate_in = r;
    fir_design(s);
    s->out_len = s->f->totalPCMFrameCount / (uint64_t)s->D;
    s->cut = s->out_len;
    if (!seek_out(s, 0)) { g_first_fail++; drflac_close(s->f); free(s); return 0; }   /* the stick did not give the first frames */
    pthread_mutex_lock(&g_mx);
    int slot = -1;
    for (int i = 0; i < NST && slot < 0; i++) if (!__atomic_load_n(&g_slot[i].s, __ATOMIC_ACQUIRE) && !__atomic_load_n(&g_slot[i].busy, __ATOMIC_SEQ_CST)) {
        __atomic_store_n(&g_slot[i].s, s, __ATOMIC_RELEASE);
        __atomic_add_fetch(&g_slot[i].generation, 1, __ATOMIC_SEQ_CST);
        __atomic_store_n(&g_slot[i].rd, rd, __ATOMIC_SEQ_CST); slot = i;
    }
    pthread_mutex_unlock(&g_mx);
    if (slot < 0) { drflac_close(s->f); free(s); return 0; }
    char *o = (char *)rd;
    uint32_t out_rate = r / (uint32_t)s->D;
    *(uint32_t *)(o + 20) = s->out_len > 0x7fffffffu ? 0x7fffffffu : (uint32_t)s->out_len;
    *(uint32_t *)(o + 24) = out_rate;
    *(uint16_t *)(o + 28) = 2;
    *(uint16_t *)(o + 30) = 16;
    *(uint32_t *)(o + 32) = out_rate * 4;
    float sc = 1.f / 32768.f; memcpy(o + 40, &sc, 4); memcpy(o + 44, &sc, 4);
    *(uint16_t *)(o + 48) = 2;
    *(uint32_t *)(o + 1764) = 0;
    return 1;
}

/* 0: a read failed before the file's end. Nothing was advanced, so the caller can seek to this block
 * again when the stick answers; until then these frames are silent. */
static int decode(fstate *s, float *out, unsigned long n)
{
    for (unsigned long i = 0; i < n; i++) {
        uint64_t j = s->out_next;
        if (j >= s->out_len || j >= s->cut) { out[2 * i] = out[2 * i + 1] = 0.f; s->out_next++; continue; }
        if (!s->ntap) {
            if (!src_frame(s, &out[2 * i], &out[2 * i + 1])) { memset(out, 0, n * 8); return 0; }
            s->out_next++; continue;
        }
        uint64_t need = j * (uint64_t)s->D;                 /* source frame at the FIR's newest tap */
        while (s->src_next <= need) { float l, r; if (!src_frame(s, &l, &r)) { memset(out, 0, n * 8); return 0; } push(s, l, r); }
        float al = 0.f, ar = 0.f; int k = s->hp;           /* hp = oldest */
        for (int t = 0; t < s->ntap; t++) { al += s->h[t] * s->hist[k][0]; ar += s->h[t] * s->hist[k][1]; if (++k == s->ntap) k = 0; }
        out[2 * i] = al; out[2 * i + 1] = ar;
        s->out_next++;
    }
    return 1;
}
/* Protect publication of a decoded block separately from the potentially blocking
 * stream call. The caller may release its output buffer once a timed-out reader has
 * been destroyed, so decode into per-reader staging and never copy after detachment. */
static int publish_pcm(fstate *s, float *out, unsigned long offset, const float *pcm, unsigned long n)
{
    __atomic_add_fetch(&s->writing, 1, __ATOMIC_SEQ_CST);
    int live = !__atomic_load_n(&s->detached, __ATOMIC_SEQ_CST);
    if (live) {
        if (pcm) memcpy(out + 2 * offset, pcm, n * 8);
        else memset(out + 2 * offset, 0, n * 8);
    }
    __atomic_sub_fetch(&s->writing, 1, __ATOMIC_SEQ_CST);
    return live;
}

/* The playback path counts readers in and out without a mutex. */
static void f_fileread(void *rd, unsigned long pos, float *out, unsigned long n)
{
    int slot = -1;
    fstate *s = st_use(rd, &slot);
    g_reads++;
    if (!s) { memset(out, 0, n * 8); return; }
    if (!seek_ready(s, pos, n)) { if (publish_pcm(s, out, 0, NULL, n)) tell(rd, s); }
    else {
        s->eof = 0;
        for (unsigned long i = 0; i < n;) {
            unsigned long count = n - i > OUT_CHUNK ? OUT_CHUNK : n - i;
            if (__atomic_load_n(&s->gone, __ATOMIC_SEQ_CST)) { publish_pcm(s, out, 0, NULL, n); break; }
            if (!decode(s, s->pcm, count)) {
                s->dirty = 1;
                if (s->eof) cut_at(s, pos); else seek_failed(s, pos, n);
                if (publish_pcm(s, out, 0, NULL, n)) tell(rd, s);
                break;
            }
            if (__atomic_load_n(&s->gone, __ATOMIC_SEQ_CST)) { publish_pcm(s, out, 0, NULL, n); break; }
            if (!publish_pcm(s, out, i, s->pcm, count)) break;
            i += count;
        }
    }
    st_done(slot);
}

static uint32_t g_vt[10];                           /* [0] offset-to-top, [1] RTTI, [2..9] entries */

/* ---- hooks ---- */
static int ends_flac(const char *p)
{
    size_t L = strlen(p);
    return L >= 5 && !strcasecmp(p + L - 5, ".flac");
}
static int h_ew(const char *s, const char *suffix)
{
    int r = g_ew(s, suffix);
    if (!r && g_on && (uint32_t)(uintptr_t)__builtin_return_address(0) == EW_LR_WAV && ends_flac(s)) return 1;
    return r;
}

#define NSEEN 64
static char g_seen_ext[NSEEN][8]; static int g_nseen;
static int h_fo(void *rd, const void *track)
{
    const char *path = (const char *)track;
    /* fileOpen replaces the stream pointer. Drain an existing FLAC first if the
     * player reuses the same reader, and return its vtable to stock for format selection. */
    if (*(uint32_t *)rd == (uint32_t)(uintptr_t)&g_vt[2]) {
        if (st_free(rd) && stream_of(rd)) {
            void *old = stream_of(rd);
            *stream_slot(rd) = NULL;
            s_delete(old);
        }
        *(uint32_t *)rd = WAV_VPTR;
    }
    int fl = g_on && *(uint32_t *)rd == WAV_VPTR && ends_flac(path);
    if (fl) *(uint32_t *)rd = (uint32_t)(uintptr_t)&g_vt[2];
    long t0 = xrr_now_ms();
    uint32_t first0 = g_first_fail;
    int rc = g_fo(rd, track);
    g_loads++;
    if (fl) {
        int slot = -1;
        fstate *s = st_use(rd, &slot);
        if (rc == 0 && s) {
            g_flac_ok++;
            xrr_log("FLAC_LOAD ok %u Hz %u ch -> %u Hz, %llu frames, %ld ms: %.200s", s->rate_in, s->ch, s->rate_in / (unsigned)s->D,
                    (unsigned long long)s->out_len, xrr_now_ms() - t0, path);
        } else { g_flac_fail++; xrr_log("FLAC_LOAD failed rc=%d (%s): %.200s", rc, g_first_fail != first0 ? "the first read from the stick failed" : "not a FLAC we can play, or unsupported rate", path); }
        if (s) st_done(slot);
        return rc;
    }
    /* probe: one line per new extension and source, so the log shows what loads */
    const char *dot = strrchr(path, '.'); char ext[8] = "?";
    if (dot && strlen(dot) < 7) { strcpy(ext, dot); }
    int src = *(const int32_t *)((const char *)track + 800);
    int seen = 0;
    for (int i = 0; i < g_nseen; i++) if (!strcasecmp(g_seen_ext[i], ext) && g_seen_ext[i][7] == (char)src) seen = 1;
    if (!seen && g_nseen < NSEEN) { strcpy(g_seen_ext[g_nseen], ext); g_seen_ext[g_nseen][7] = (char)src; g_nseen++;
        xrr_log("LOAD %s source %d rc=%d reader vptr 0x%x: %.200s", ext, src, rc, *(uint32_t *)rd, path); }
    return rc;
}
static int ends16_flac(const uint16_t *n)
{
    int L = 0; while (L < 1024 && n[L]) L++;
    if (L < 5) return 0;
    const char *f = ".flac";
    for (int i = 0; i < 5; i++) { uint16_t c = n[L - 5 + i]; if (c >= 'A' && c <= 'Z') c += 32; if (c != (uint8_t)f[i]) return 0; }
    return 1;
}
static int h_ft(void *a, const uint16_t *name)
{
    int r = g_ft(a, name);
    if (r == -1 && g_on && name && ends16_flac(name)) { g_listed++; return FT_WAV; }
    return r;
}

/* ---- folder browsing: track info for a .flac (d15) ----
 * wav_analyze(ctx, info) (0x1c5b7c): ctx +0 abort flag, +4 vfs file, +8 vfs
 * context; info: +0 audio bytes, +4 file bytes, +8 length in 1/75 s (+1),
 * +12 0, +16 audio offset, +70 kbps (u16), +74 3 = length valid, +76 low
 * nibble 1 = analysed (bit 4 clear), +77 bits 0-2 format (5 = WAV), bits 3-5
 * channels, +78 low nibble rate code (44.1k 4, 48k 3, ...), +79 bits: field
 * is UTF-16 (title 2, album 4, artist 8, comment 16, genre 32); +80 title,
 * +336 album, +592 artist, +848 comment, +1360 genre. Returns 0 = OK. */
typedef int (*fn_vread)(void *buf, int size, int count, void *file, void *ctx);
typedef int (*fn_vseek)(void *file, long off, int whence, void *ctx);
typedef int (*fn_vlen)(void *file, uint32_t *len, void *ctx);
static int v_read_at(void *file, void *vctx, uint32_t off, void *buf, int n)
{
    if (((fn_vseek)(uintptr_t)VFS_FSEEK)(file, (long)off, 0, vctx) != 0) return -1;
    return ((fn_vread)(uintptr_t)VFS_FREAD)(buf, 1, n, file, vctx);
}
/* UTF-8 -> UTF-16LE, at most max units + NUL */
static void put_u16(uint8_t *dst, int max, const uint8_t *s, int n)
{
    int o = 0;
    for (int i = 0; i < n && o < max; ) {
        uint32_t c = s[i];
        int k = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
        if (k < 0 || i + k >= n + (k == 0)) { i++; continue; }
        c = k == 0 ? c : k == 1 ? c & 0x1f : k == 2 ? c & 0x0f : c & 0x07;
        for (int j = 1; j <= k; j++) c = (c << 6) | (s[i + j] & 0x3f);
        i += k + 1;
        if (c >= 0x10000) {
            if (o + 2 > max) break;
            c -= 0x10000; uint16_t hi = 0xd800 | (c >> 10), lo = 0xdc00 | (c & 0x3ff);
            dst[2 * o] = hi & 0xff; dst[2 * o + 1] = hi >> 8; o++;
            dst[2 * o] = lo & 0xff; dst[2 * o + 1] = lo >> 8; o++;
        } else { dst[2 * o] = c & 0xff; dst[2 * o + 1] = (uint8_t)(c >> 8); o++; }
    }
    dst[2 * o] = dst[2 * o + 1] = 0;
}
static int flac_info(void *ctx, uint8_t *info)
{
    void *file = *(void **)((char *)ctx + 4), *vctx = (char *)ctx + 8;
    uint32_t flen = 0;
    if (((fn_vlen)(uintptr_t)VFS_FLEN)(file, &flen, vctx) != 0 || flen < 42) return -1;
    /* d29 step 2: an ID3v2 tag in front of fLaC is skipped, as rekordbox and
     * dr_flac do: 10-byte header, syncsafe size, + 10 with the footer flag (0x10). */
    uint32_t base = 0;
    uint8_t h[42];
    if (v_read_at(file, vctx, 0, h, 10) == 10 && !memcmp(h, "ID3", 3) && !((h[6] | h[7] | h[8] | h[9]) & 0x80)) {
        base = 10 + ((uint32_t)h[6] << 21 | (uint32_t)h[7] << 14 | (uint32_t)h[8] << 7 | h[9]) + ((h[5] & 0x10) ? 10 : 0);
        if (base + 42 > flen) return -1;
    }
    if (v_read_at(file, vctx, base, h, 42) != 42 || memcmp(h, "fLaC", 4) || (h[4] & 0x7f) != 0) return -1;
    const uint8_t *si = h + 8;                                  /* STREAMINFO */
    uint32_t rate = ((uint32_t)si[10] << 12) | ((uint32_t)si[11] << 4) | (si[12] >> 4);
    int ch = ((si[12] >> 1) & 7) + 1;
    uint64_t total = ((uint64_t)(si[13] & 0x0f) << 32) | ((uint32_t)si[14] << 24) | ((uint32_t)si[15] << 16) | ((uint32_t)si[16] << 8) | si[17];
    if (!rate) return -1;
    uint32_t out_rate = rate == 88200 || rate == 176400 ? 44100 : rate == 96000 || rate == 192000 ? 48000 : rate;
    int code = out_rate == 44100 ? 4 : out_rate == 48000 ? 3 : out_rate == 32000 ? 5 : out_rate == 22050 ? 7 : out_rate == 16000 ? 8 : 15;
    /* walk the metadata blocks: audio offset, Vorbis comments */
    uint32_t off = base + 4, audio = 0; int last = 0, guard = 0;
    uint8_t *vc = NULL; uint32_t vclen = 0;
    while (!last && guard++ < 64 && off + 4 <= flen) {
        uint8_t bh[4];
        if (v_read_at(file, vctx, off, bh, 4) != 4) break;
        last = bh[0] >> 7; int type = bh[0] & 0x7f;
        uint32_t len = ((uint32_t)bh[1] << 16) | ((uint32_t)bh[2] << 8) | bh[3];
        if (type == 4 && !vc && len > 8 && len <= 256 * 1024) {
            vc = malloc(len);
            if (vc && v_read_at(file, vctx, off + 4, vc, (int)len) == (int)len) vclen = len; else { free(vc); vc = NULL; }
        }
        off += 4 + len;
        if (last) audio = off;
    }
    if (!audio || audio > flen) audio = off <= flen ? off : 0;
    memset(info + 80, 0, 1360 - 80 + 64);                       /* the text fields */
    info[79] &= (uint8_t)~0x3e;
    if (vc) {                                                    /* Vorbis comments: little-endian lengths */
        uint32_t p = 0, vl = vc[0] | vc[1] << 8 | vc[2] << 16 | (uint32_t)vc[3] << 24;
        p = 4 + vl;
        uint32_t n = p + 4 <= vclen ? (vc[p] | vc[p + 1] << 8 | vc[p + 2] << 16 | (uint32_t)vc[p + 3] << 24) : 0;
        p += 4;
        static const struct { const char *k; int at, max; uint8_t bit; } F[] = {
            { "TITLE", 80, 126, 2 }, { "ALBUM", 336, 126, 4 }, { "ARTIST", 592, 126, 8 },
            { "COMMENT", 848, 254, 16 }, { "DESCRIPTION", 848, 254, 16 }, { "GENRE", 1360, 30, 32 } };
        for (uint32_t i = 0; i < n && i < 1000 && p + 4 <= vclen; i++) {
            uint32_t L = vc[p] | vc[p + 1] << 8 | vc[p + 2] << 16 | (uint32_t)vc[p + 3] << 24;
            p += 4;
            if (L > vclen - p) break;
            const uint8_t *e = vc + p; const uint8_t *eq = memchr(e, '=', L);
            if (eq) {
                int kl = (int)(eq - e);
                for (unsigned f = 0; f < sizeof F / sizeof *F; f++)
                    if ((int)strlen(F[f].k) == kl && !strncasecmp((const char *)e, F[f].k, (size_t)kl) && !(info[79] & F[f].bit)) {
                        put_u16(info + F[f].at, F[f].max, eq + 1, (int)(L - kl - 1)); info[79] |= F[f].bit;
                    }
            }
            p += L;
        }
        free(vc);
    }
    double secs = (double)total / rate;
    *(uint32_t *)(info + 0) = flen - audio;
    *(uint32_t *)(info + 4) = flen;
    *(uint32_t *)(info + 8) = total ? (uint32_t)(secs * 75.0) + 1 : 0;
    *(uint32_t *)(info + 12) = 0;
    *(uint32_t *)(info + 16) = audio;
    *(uint16_t *)(info + 70) = secs > 0.5 ? (uint16_t)((double)flen * 8.0 / secs / 1000.0 + 0.5) : 0;
    info[74] = total ? 3 : 0;
    info[76] = (uint8_t)((info[76] & ~0x1f) | 1 | (total ? 0 : 0x10));
    info[77] = (uint8_t)((info[77] & ~0x3f) | 5 | ((ch > 2 ? 2 : ch) << 3));
    info[78] = (uint8_t)((info[78] & ~0x0f) | code);
    return 0;
}
static int h_wa(void *ctx, uint8_t *info)
{
    int r = g_wa(ctx, info);
    if (r == 0 || !g_on || !ctx || !info || *(uint32_t *)ctx) return r;  /* WAV ok, or aborted */
    if (flac_info(ctx, info) == 0) { g_tagged++; return 0; }
    g_tag_fail++;
    return r;
}

static long g_ms; static uint32_t g_pl, g_pr;
static void flac_poll(void)
{
    long now = xrr_now_ms();
    if (!g_on || now - g_ms < 30000) return;
    g_ms = now;
    if (g_loads != g_pl || g_reads != g_pr)
        xrr_log("FLAC_STAT loads %u (FLAC ok %u, failed %u), FLAC files listed in folders %u (info read %u, not FLAC %u), reads %u, seeks %u (failed %u), files cut short %u, unloads that waited for a read %u (over 2 s %u, stream detached %u)",
                g_loads, g_flac_ok, g_flac_fail, g_listed, g_tagged, g_tag_fail, g_reads, g_seeks, g_seek_fail, g_cuts, g_free_wait, g_free_slow, g_free_left);
    if (g_near && (g_loads != g_pl || g_reads != g_pr)) xrr_log("FLAC_STAT jumps while the stick was out %u, at most %u looks for one, longest turn %u ms, put off %u times", g_near, g_near_tries, g_near_ms, g_near_off);
    g_pl = g_loads; g_pr = g_reads;
}

XRR_MAY_LACK(rrp_unmark);        /* ../../platform/decks.h */
/* A FLAC that was tried before we were there is marked "cannot be played" until its stick goes out, and from the player's own list
 * it would never load: so all marks go once, and what really cannot be played gets its mark again when it is tried. */
static void unmark(void)
{
    int n = rrp_unmark ? rrp_unmark(0) : 0;
    if (n > 0) xrr_log("FLAC %d songs had not loaded before and were marked: marks off, the player tries them again", n);
    else if (n < 0) xrr_log("FLAC the player's marks are not where they should be -- a FLAC tried before may need its stick out and in");
}

static int flac_init(void)
{
    if (!xrr_cfg_on("flac", 0)) return 0;
    const uint32_t *wv = (const uint32_t *)(uintptr_t)(WAV_VPTR - 8);
    if (wv[1] != WAV_TYPEINFO || wv[2] != WAV_D1 || wv[3] != WAV_D0) {
        xrr_log("FLAC_REFUSED FileReadWav vtable not as expected -- no FLAC"); return -1;
    }
    for (int i = 0; i < 10; i++) g_vt[i] = wv[i];
    g_vt[2] = (uint32_t)(uintptr_t)f_d1; g_vt[3] = (uint32_t)(uintptr_t)f_d0;
    g_vt[4] = (uint32_t)(uintptr_t)f_analyze; g_vt[5] = (uint32_t)(uintptr_t)f_fileread;
    if (xrr_inline_hook(FO_ADDR, FO_W0, FO_W1, (void *)h_fo, (void **)&g_fo) != 0) return -1;
    g_on = 1;                                           /* loads can now become FLAC */
    if (xrr_inline_hook(EW_ADDR, EW_W0, EW_W1, (void *)h_ew, (void **)&g_ew) != 0) {
        g_on = 0; xrr_log("FLAC_REFUSED endsWithIgnoreCase not hooked -- no FLAC (load probe stays)"); return -1;
    }
    if (xrr_inline_hook(FT_ADDR, FT_W0, FT_W1, (void *)h_ft, (void **)&g_ft) != 0)
        xrr_log("FLAC folder listing not hooked -- FLAC only from the rekordbox database");
    else if (xrr_inline_hook(WA_ADDR, WA_W0, WA_W1, (void *)h_wa, (void **)&g_wa) != 0)
        xrr_log("FLAC folder track info not hooked -- folder FLACs play without title / length");
    xrr_log("FLAC on: .flac plays through the WAV path with our decoder (dr_flac %s)", drflac_version_string());
    unmark();
    return 0;
}

/* Off: a .flac is an unknown file again for every new load and folder list. Readers made before keep
 * our vtable until the player deletes them, so a loaded track plays to its end. */
static void flac_live(int on) { if (on && !g_on) unmark(); g_on = on; }

const xrr_module xrr_mod_flac = { "flac", 0, flac_init, flac_poll, 0, flac_live };
