/* wave.c -- ExtendRR: 3-band scrolling waveform (d10).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Parts of this file are ported from XZ Mods (layered_wave_runtime.c,
 * xz_layered_overview()): Copyright (c) 2026 VJ.Tools, MIT License; the full
 * notice is in third_party/xz/LICENSE.
 *
 * Port of XZ Mods' layered scrolling waveform (mods/ui/layered_wave*.c, MIT,
 * third_party/xz/). The RR's player draws each column of the two scrolling
 * waveforms with ui_PlayMode_Wave_SetUpData (0x1f4dfc): r0 deck, r1 column,
 * r2 first / r3 end waveform entry (150 per second), s0 zoom. It writes the
 * upper half of the column (52 rows above the lane centre, row 65 + deck*136)
 * into the locked 536x268 RGB565 window whose pixel pointer is at
 * st_ui_playmode_wave_data+0x44; its caller then mirrors that half and draws
 * the beat / cue marks and the playhead. Same layout as the XDJ-XZ (d10
 * disassembly), so: draw the upper half of that column (stock only where we have nothing)
 * with rekordbox's own 3-band analysis (PWV7 from PIONEER/USBANLZ/.../
 * ANLZ0000.2EX): blue lows outside, amber mids, white highs at the core.
 *
 * Data: a worker thread (250 ms) follows each deck's loaded track
 * (PlayEngine 0x10d68b0 -> players -> Player+0xc8 ReaderOwner -> +4 ReaderImpl,
 * whose first bytes are the file path; read with a fault-safe copy), loads its
 * PWV7 and publishes it. The draw hook only compares that deck's ReaderImpl
 * pointer with the published one and reads our own copy of the data. Missing
 * analysis, another track, an entry out of range or no pixel pointer: the
 * stock column stays.
 *
 * d22: the first 3-band load after boot took about 14 s (d11, d14): XZ's
 * USBANLZ index (track path -> ANLZ folder, one PPTH read per analysis folder)
 * was built on that load, and again whenever a load came from the other stick.
 * Now there is one index per stick (patch 0004) and the worker builds it as
 * soon as the stick is in, between deck checks; the first load finds it ready.
 *
 * d27: the bottom overview (300 x 34 per deck) in 3-band too, ported from XZ Mods'
 * xz_layered_overview() (layered_wave_runtime.c, MIT): the RR has the XZ's fill,
 * ui_Counter_FillWaveBuff_New 0x224f30. Its unlock call (0x22516c) is pointed at
 * ov_unlock(): with the window still locked, every column is redrawn from the same
 * PWV7 data (samples x * count / 300 .. (x + 1) * count / 300), bottom-up as stock,
 * leaving the cue lines (full-height 0xF800) and their black borders alone, then
 * the stock unlock runs. The 300 columns are worked out once per track and deck
 * (UI thread) and copied on every fill. Another track, no data yet, a window that
 * is not 300 x 34 or the Waveform item on STOCK: the stock overview stays. The
 * older fill (ui_Counter_FillWaveBuff 0x2256c8, used when the deck has no colour
 * overview, *unconfirmed*) is left alone. OVERVIEW_STAT every 5 s while fills run.
 *
 * d28: no stock flash after a load (d27 run [6]: stock showed about 1 s, our data comes 0.3-0.5 s
 * after the deck has its new reader). When the deck's reader changes and our data for it is not in,
 * the overview is drawn empty (cue lines kept) for up to 2.5 s; it goes back to stock at once when
 * the worker finds no analysis for the track, and after 2.5 s in any case (a slow first load).
 *
 * Settings: wave = on (3-band) / observe (count only) / off (default);
 * wave_media = <dir> (bench only, replaces /media for the sticks).
 * The MODS menu switches 3-band <-> stock live once the hook is in.
 */
#include "../../core/xrr.h"
#include "../wave/wave.h"
#include "wave_quick.h"
#include "wave_look.h"
#include "wave_stick.h"
#include "../screen/screen.h"
#include "../browse/browse.h"
#include "../phrases/phrases.h"
#include "../phrases/keysec.h"
#include "../../ask/tips.h"
#include "../../ask/open_library.h"
XRR_MAY_LACK(xrr_tips_moment);
XRR_MAY_LACK(xrr_openlib_wave);
#include "ui/layered_wave.h"            /* XZ Mods, build/xz (third_party/xz) */
#include "ui/layered_wave_source.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/peek.h"
#include <dirent.h>
#include <strings.h>

#define WV_PIXELS  (WV_ST + 0x44)     /* ExMyWaveTempData: locked window pixels */
#define WIDTH      536
#define HEIGHT     268
#define EXTENT     52
#define CENTER(d)  (65u + (d) * 136u)

/* time() for third_party/xz (built with -Dtime=xrr_time32): raw 32-bit
 * clock_gettime(CLOCK_REALTIME), like xrr_now_ms. */
#include <time.h>
time_t xrr_time32(time_t *t)
{
    struct { int32_t sec, nsec; } ts = { 0, 0 };
    syscall(263, 0 /* CLOCK_REALTIME */, &ts);
    if (t) *t = ts.sec;
    return ts.sec;
}

typedef void (__attribute__((pcs("aapcs-vfp"))) *fn_column)(unsigned, unsigned, unsigned, unsigned, float);
static fn_column g_stock;
static volatile int g_mode;           /* 0 stock, 1 3-band, 2 observe */
static volatile int g_look = WL_BANDS; /* what ours looks like (wave_look.h) */
static volatile int g_follow;         /* 1 = as rekordbox has set it on the stick */
static int g_hooked;
/* CDJ View and VJ View draw their own waveform, also with the player's on STOCK: read on for as long as one asks */
#define ASKED_MS 3000
static volatile long g_asked;                 /* xrr_wave_hold() was called last (ms), 0 = never */
static int wanted(void) { long at = g_asked; return g_mode == 1 || (at && xrr_now_ms() - at < ASKED_MS); }

/* ---------------------------- fault-safe reads ---------------------------- */
/* write() into a pipe copies from our address space or fails with EFAULT:
 * a pointer the player freed a moment ago can never crash the worker. */
static int g_pipe[2] = { -1, -1 };
static pthread_mutex_t g_pmx = PTHREAD_MUTEX_INITIALIZER;
static int safe_read(uint32_t a, void *out, size_t n)
{
    if (a < 0x1000 || n > 4096) return -1;
    int r = -1;
    pthread_mutex_lock(&g_pmx);                    /* one pipe, two threads: ours and CDJ View's */
    if ((g_pipe[0] >= 0 || pipe(g_pipe) == 0) && write(g_pipe[1], (const void *)(uintptr_t)a, n) == (ssize_t)n) r = read(g_pipe[0], out, n) == (ssize_t)n ? 0 : -1;
    pthread_mutex_unlock(&g_pmx);
    return r;
}
static int word(uint32_t a, uint32_t *v) { return safe_read(a, v, 4); }

/* ------------------------------ published data ---------------------------- */
struct prepared {
    uint32_t player, impl;
    uint32_t gen;                     /* set by publish, never 0, never used twice: the overview cache's key */
    char path[512];
    struct xz_wave_load load;
    struct xz_layered_data data;
    struct xrr_phrases *phr;          /* rekordbox's phrases, NULL = none */
    struct xrr_phrases *key;          /* the key sections made from them and the bands, NULL = none */
};
static struct prepared *volatile g_live[2];
static int g_held;                            /* xrr_wave_hold() calls not released yet */
#define RETIRE_SLOTS 8
static struct { struct prepared *p; long at; int deck; } g_retired[RETIRE_SLOTS];
/* Drawing threads inside live_get .. live_put, per deck. A reader counts itself in before it takes
 * the pointer, and publish swaps the pointer before sweep looks at the count (all seq_cst), so a
 * count of 0 after the swap means that nobody still holds the old copy. No lock on the draw path. */
static volatile int g_using[2];
static const struct prepared *live_get(unsigned deck) { __atomic_add_fetch(&g_using[deck], 1, __ATOMIC_SEQ_CST); return __atomic_load_n(&g_live[deck], __ATOMIC_SEQ_CST); }
static void live_put(unsigned deck) { __atomic_sub_fetch(&g_using[deck], 1, __ATOMIC_SEQ_CST); }

static void prepared_free(struct prepared *p) { if (p) { xz_wave_load_free(&p->load); free(p->phr); free(p->key); free(p); } }
static void sweep(long now)
{
    if (__atomic_load_n(&g_held, __ATOMIC_SEQ_CST)) return;    /* a hold taken from here on finds the new copy: publish() put it there first */
    for (int i = 0; i < RETIRE_SLOTS; i++)
        if (g_retired[i].p && now - g_retired[i].at > 1500 && !__atomic_load_n(&g_using[g_retired[i].deck], __ATOMIC_SEQ_CST)) { prepared_free(g_retired[i].p); g_retired[i].p = NULL; }
}
/* A replaced copy is freed 1.5 s later at the earliest, and only while nothing draws that deck: a
 * drawing thread that was held up for longer than that still has its data. Worker thread only. */
static void publish(int deck, struct prepared *next)
{
    static uint32_t gen;
    if (next) { if (!++gen) gen = 1; next->gen = gen; }
    struct prepared *old = __atomic_exchange_n(&g_live[deck], next, __ATOMIC_SEQ_CST);
    if (!old) return;
    for (;;) {
        long now = xrr_now_ms();
        sweep(now);
        for (int i = 0; i < RETIRE_SLOTS; i++)
            if (!g_retired[i].p) { g_retired[i].p = old; g_retired[i].at = now; g_retired[i].deck = deck; return; }
        usleep(100 * 1000);
    }
}

/* deck's Player and ReaderImpl; 0 = ok */
static int deck_reader(int deck, uint32_t *player, uint32_t *impl)
{
    uint32_t pe, b, e, ro;
    *impl = 0;
    if (word(PE_CELL, &pe) || !pe || word(pe + 12, &b) || word(pe + 16, &e) || e <= b || (e - b) / 4 <= (uint32_t)deck) return -1;
    return word(b + 4u * deck, player) || !*player || word(*player + 0xc8, &ro) || !ro || word(ro + 4, impl) || !*impl ? -1 : 0;
}
/* and its path; 0 = ok */
static int deck_source(int deck, uint32_t *player, uint32_t *impl, char *path, size_t cap)
{
    if (deck_reader(deck, player, impl)) return -1;
    size_t n = 0;                                              /* path: NUL-terminated at impl */
    while (n < cap - 1) {
        uint32_t a = *impl + n;
        size_t k = 4096 - (a & 4095);                          /* never cross a page in one read */
        if (k > 64) k = 64;
        if (k > cap - 1 - n) k = cap - 1 - n;
        if (safe_read(a, path + n, k)) return -1;
        if (memchr(path + n, 0, k)) break;
        n += k;
    }
    path[cap - 1] = 0;
    return path[0] == '/' ? 0 : -1;
}

static struct { char failed[512]; long retry_at; uint32_t impl; char waiting[512]; long wait_since; int wait_logged; char missed[512]; } g_track[2];
#define LIB_WAIT_MS 20000                                       /* d35: how long a load waits for its stick's library */
#define LIB_READ_MS 120000                                      /* and while a library is being read (the index search of such a stick takes longer) */
static int g_in_search;                                         /* deck_tick runs inside an index search (search_step) */
/* d28: for the overview while a load is pending (worker writes, UI thread reads) */
static volatile uint32_t g_player[2];         /* the deck's Player (lives as long as the player) */
static volatile uint32_t g_nodata_impl[2];    /* the reader whose track has no 3-band analysis */
static volatile uint32_t g_noname_impl[2];    /* the reader that says no path, so there is nothing to look for */
static volatile uint32_t g_stat_loads, g_stat_fail, g_stat_drawn, g_stat_stock;

/* d34 (d33 run 1: the index walk read ~1,700 analysis folders from the sticks while both decks
 * started): the track's analysis file comes straight from the stick's export (browse module,
 * export.pdb string 14). The DAT's PPTH must name this track (identity check), then PWV7 from the
 * ANLZ0000.2EX next to it. Two small reads instead of a folder walk. -1 = not known here: the
 * caller falls back to XZ's index search. */
static int g_brw_cfg;                                     /* d39: browse = on in ExtendRR.txt */
static long g_wave_t0;                                    /* d39: when the wave module started */
static unsigned g_direct, g_direct_miss, g_walk;          /* loads from the export; misses; misses with browse on (index search) */
static uint8_t *read_small(const char *path, size_t limit, size_t *n)
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW);                 /* the .2EX may be a link out of the stick too */
    if (fd < 0) return NULL;
    uint8_t *b = NULL;
    off_t sz = lseek(fd, 0, SEEK_END);                          /* no fstat: it binds past glibc 2.13 */
    if (sz > 0 && (size_t)sz <= limit && lseek(fd, 0, SEEK_SET) == 0 && (b = malloc((size_t)sz))) {
        size_t got = 0;
        while (got < (size_t)sz) { ssize_t r = read(fd, b + got, (size_t)sz - got); if (r <= 0) break; got += (size_t)r; }
        if (got != (size_t)sz) { free(b); b = NULL; } else *n = got;
    }
    close(fd);
    return b;
}
static int load_direct(const char *source, struct xz_wave_load *out, char dat[600], uint32_t *beats, uint32_t **grid)      /* dat: its .2EX afterwards; grid: for free() */
{
    char ppth[512];
    memset(out, 0, sizeof *out);
    int lr = xrr_browse_anlz(source, dat, 600);
    if (lr) return lr;                                           /* -2: no library of that stick (yet) */
    size_t n = 0, dl = strlen(dat);
    uint8_t *f = read_small(dat, 1u << 20, &n);
    if (!f) return -1;
    int ok = xz_anlz_track_path(f, n, ppth, sizeof ppth) == 0;
    *grid = phr_grid(f, n, beats);
    free(f);
    size_t pl = ok ? strlen(ppth) : 0, sl = strlen(source);
    if (!ok || !pl || ppth[0] != '/' || pl > sl || strcmp(source + sl - pl, ppth)) {
        xrr_log("WAVE_DIRECT %s: the export's analysis file names another track -- index search", dat);
        return -1;
    }
    if (dl < 4) return -1;
    memcpy(dat + dl - 3, "2EX", 4);                              /* ANLZ0000.DAT -> ANLZ0000.2EX */
    f = read_small(dat, 8u << 20, &n);
    if (!f) return -1;
    size_t at; uint32_t count = 0;
    if (xz_anlz_section(f, n, "PWV7", 3, &at, &count) || !count || !(out->bands = malloc((size_t)count * 3))) { free(f); return -1; }
    memcpy(out->bands, f + at, (size_t)count * 3);
    free(f);
    out->count = count; out->kind = XZ_LAYERED_THREE_BAND;
    out->normalization = xz_wave_normalization(out->bands, count, out->kind);
    return 0;
}

/* Which sections the screens get: sections = key | rekordbox | off. This thread looks at it four times a second */
enum { SEC_OFF, SEC_REKORDBOX, SEC_KEY };
static volatile int g_sections = SEC_KEY;
static void sections_look(void)
{
    char v[16];
    int want = !xrr_cfg("sections", v, sizeof v) ? SEC_KEY : !strcmp(v, "off") || !strcmp(v, "no") ? SEC_OFF : !strcmp(v, "rekordbox") ? SEC_REKORDBOX : SEC_KEY;
    if (want != g_sections) g_sections = want;
}
static const struct xrr_phrases *shown(const struct prepared *p) { int s = g_sections; return s == SEC_OFF ? NULL : s == SEC_KEY && p->key ? p->key : p->phr; }
/* one line for each song: counts and lengths, nothing that says which song it is */
static long pf_us(void);
static void sections_log(int deck, const struct prepared *p, const uint32_t *grid, uint32_t beats, const struct key_info *k, long us)
{
    char t[400]; size_t n = 0;
    if (!p->key) { xrr_log("SECTIONS deck=%d none: %s", deck + 1, "too short, or no beat grid"); return; }
    t[0] = 0;
    for (int i = 0; i < p->key->n && n + 24 < sizeof t; i++) {
        const struct xrr_phrase *q = &p->key->p[i]; uint32_t to = i + 1 < p->key->n ? q[1].beat : p->key->end;
        n += (size_t)snprintf(t + n, sizeof t - n, " %s %u", q->kind ? phr_name(q->kind) : "-", to > q->beat ? (to - q->beat + 2) / 4 : 0);
    }
    uint32_t ms = beats > 1 ? (grid[beats - 1] >> 3) - (grid[0] >> 3) : 0;
    xrr_log("SECTIONS deck=%d %d from %u edges, bars:%s | to the bass %u (%u %u %u), to the count %u, bass alone %u%s%s | %u.%u BPM, %ld us", deck + 1, p->key->n, k->edges, t, k->to_bass,
            k->by_bars[0], k->by_bars[1], k->by_bars[2], k->to_line, k->alone, k->no_bass ? ", no bass" : "", k->no_beat ? ", no beat" : "",
            ms ? (unsigned)((uint64_t)(beats - 1) * 600000 / ms / 10) : 0, ms ? (unsigned)((uint64_t)(beats - 1) * 600000 / ms % 10) : 0, us);
}

/* rekordbox's phrases, from the .EXT beside the .2EX just read; both name the same track. And the key sections made from them */
static void phrases_load(int deck, struct prepared *p, char *ext, uint32_t beats, const uint32_t *grid)
{
    const char *why = "";
    long t0 = xrr_now_ms();
    if (!xrr_cfg_on("phrases", 1)) return;
    memcpy(ext + strlen(ext) - 3, "EXT", 4);
    if (!(p->phr = phr_load(ext, p->path, beats, &why))) { xrr_log("PHRASES deck=%d none: %s", deck + 1, why); if (xrr_tips_moment) xrr_tips_moment(TM_NO_PHRASES); return; }
    int n[PHR_KINDS] = { 0 };
    for (int i = 0; i < p->phr->n; i++) n[p->phr->p[i].kind]++;
    xrr_log("PHRASES deck=%d %d from rekordbox: intro %d, up %d, down %d, verse %d, bridge %d, chorus %d, outro %d; %ld ms", deck + 1, p->phr->n,
            n[PHR_INTRO], n[PHR_UP], n[PHR_DOWN], n[PHR_VERSE], n[PHR_BRIDGE], n[PHR_CHORUS], n[PHR_OUTRO], xrr_now_ms() - t0);
    struct key_info k; long u0 = pf_us();
    memset(&k, 0, sizeof k);
    p->key = key_sections(p->phr, grid, beats, p->load.bands, p->load.count, &k);
    sections_log(deck, p, grid, beats, &k, pf_us() - u0);
}

/* A song that has no analysis: the waveform that Open Library makes of its sound (../open_library), as soon as all of it is there. 1 = it is on */
static int made_here(int i, uint32_t player, uint32_t impl, const char *path)
{
    struct xrr_ol_wave w; struct prepared *p;
    if (!xrr_openlib_wave || xrr_openlib_wave(i, impl, path, &w) != OL_THERE) return 0;
    if (!(p = calloc(1, sizeof *p))) { free(w.bands); return 0; }
    p->player = player; p->impl = impl; snprintf(p->path, sizeof p->path, "%s", path);
    p->load.bands = w.bands; p->load.count = w.count; p->load.kind = XZ_LAYERED_THREE_BAND;
    p->load.normalization = xz_wave_normalization(w.bands, w.count, p->load.kind);
    p->data = (struct xz_layered_data){ p->load.bands, p->load.count, p->load.normalization, p->load.kind, { 0, 0, 0 } };
    xrr_log("WAVE deck=%d 3-band from Open Library: %u entries, norm %u", i + 1, p->load.count, p->load.normalization);
    publish(i, p);
    return 1;
}

static void deck_tick(int i, long now)
{
    struct prepared *cur = g_live[i];
    if (!wanted()) { if (cur) publish(i, NULL); return; }
    uint32_t player, impl; char path[512];
    if (deck_source(i, &player, &impl, path, sizeof path)) {
        if (cur) publish(i, NULL);
        g_noname_impl[i] = impl;
        if (!g_track[i].impl) { g_track[i].impl = 1; xrr_log("WAVE deck=%d no track source yet (empty deck?)", i + 1); }
        return;
    }
    g_track[i].impl = 0;
    g_player[i] = player;
    if (cur && cur->impl == impl && !strcmp(cur->path, path)) return;
    if (!strcmp(g_track[i].failed, path) && made_here(i, player, impl, path)) return;
    if (now < g_track[i].retry_at && !strcmp(g_track[i].failed, path)) { g_nodata_impl[i] = impl; return; }
    if (strcmp(g_track[i].failed, path)) g_nodata_impl[i] = 0;   /* else a retry, and until that finds something there is none */
    if (cur) publish(i, NULL);                                  /* other track: stock until loaded */
    if (g_in_search && !strcmp(g_track[i].missed, path)) return; /* its library was asked already: after the search */
    struct prepared *p = calloc(1, sizeof *p);
    if (!p) return;
    p->player = player; p->impl = impl; snprintf(p->path, sizeof p->path, "%s", path);
    long t0 = xrr_now_ms();
    char file[600]; uint32_t beats = 0, *grid = NULL;
    int dr = load_direct(p->path, &p->load, file, &beats, &grid), direct = dr == 0;
    if (!direct) { free(grid); grid = NULL; }
    /* d35 (d34 run 1: a deck loaded 0.6 s before our library of that stick was read fell back to the
     * index search, 13.4 s): with browse on, wait up to LIB_WAIT_MS for that stick's library */
    /* d39: browse = on but its module not started yet (it starts after wave): wait for it too, up to
     * LIB_WAIT_MS like a pending library */
    int brw_soon = g_brw_cfg && now - g_wave_t0 < 5000;      /* d39 review: browse that never starts is not waited for */
    if (dr == -1 && brw_soon && !xrr_browse_running()) dr = -2;
    if (dr <= -2 && (xrr_browse_running() || brw_soon)) {
        long limit = dr == -3 ? LIB_READ_MS : LIB_WAIT_MS;
        if (strcmp(g_track[i].waiting, path)) { snprintf(g_track[i].waiting, sizeof g_track[i].waiting, "%s", path); g_track[i].wait_since = now; }
        if (now - g_track[i].wait_since < limit) {
            if (!g_track[i].wait_logged) { g_track[i].wait_logged = 1; xrr_log("WAVE deck=%d waiting for the library of that stick (up to %d s, %d s while one is being read)", i + 1, LIB_WAIT_MS / 1000, LIB_READ_MS / 1000); }
            prepared_free(p);
            return;
        }
    }
    if (dr == -1) snprintf(g_track[i].missed, sizeof g_track[i].missed, "%s", path);
    if (!direct && g_in_search) { prepared_free(p); return; }    /* one search at a time: this deck's comes after it */
    if (!direct && g_track[i].wait_logged && !strcmp(g_track[i].waiting, path)) xrr_log("WAVE deck=%d not in a library after %ld s -- index search", i + 1, (now - g_track[i].wait_since) / 1000);
    g_track[i].wait_logged = 0; g_track[i].waiting[0] = 0;
    if (direct) g_direct++; else { g_direct_miss++; if (xrr_browse_running()) g_walk++; }
    int miss = !direct && xz_wave_load_three_band(p->path, &p->load);
    if (!direct && g_live[i]) { prepared_free(p); return; }      /* search_step loaded this deck meanwhile */
    if (miss) {
        g_stat_fail++;
        int again = !strcmp(g_track[i].failed, path);          /* d15: log once per track, retry slower */
        if (!again) xrr_log("WAVE deck=%d no 3-band analysis for %s (ANLZ0000.2EX / PWV7 missing?) -- stock waveform", i + 1, path);
        snprintf(g_track[i].failed, sizeof g_track[i].failed, "%s", path);
        g_track[i].retry_at = now + (again ? 60000 : 10000);
        g_nodata_impl[i] = impl;                                /* d28: the overview goes back to stock at once */
        prepared_free(p);
        return;
    }
    p->data = (struct xz_layered_data){ p->load.bands, p->load.count, p->load.normalization, p->load.kind, { 0, 0, 0 } };
    if (direct) phrases_load(i, p, file, beats, grid);
    free(grid);
    uint32_t player2, impl2; char path2[512];                  /* still the same track? */
    if (deck_source(i, &player2, &impl2, path2, sizeof path2) || impl2 != impl || strcmp(path2, path)) { prepared_free(p); return; }
    g_stat_loads++;
    xrr_log("WAVE deck=%d 3-band loaded: %u entries, norm %u, %ld ms, %s (%s)", i + 1, p->load.count, p->load.normalization,
            xrr_now_ms() - t0, direct ? "from the export's analysis path" : "index search", path);
    publish(i, p);
}

/* index_ahead() reads every folder of the stick, for minutes. Never while a song plays, and never with all mods off (there our song list rests, too, and it
 * looked as if there was none: 25 December 2026, 7,275 folders in 134 s, and the player's sound output stopped in the middle of it) */
static int songs_play(void)
{
    if (!xrr_mods_on()) return 1;
    for (int i = 0; i < 2; i++) if (rrp_deck_may_play(i)) return 1;
    return 0;
}

/* An index search can take minutes (7,400 tracks: 215 s): meanwhile both decks still get what their libraries
 * know. XZ's code calls this for every analysis folder, on this thread. */
static void search_step(void)
{
    static long last;
    long now = xrr_now_ms();
    if (songs_play()) usleep(8000);                    /* a song that the export does not name needs its folder found: in small steps while one plays */
    if (now - last < 250) return;
    last = now;
    g_in_search = 1;
    for (int i = 0; i < 2; i++) deck_tick(i, now);
    g_in_search = 0;
}

/* ---------------------- d22: USBANLZ index ahead -------------------------- */
#define IDX_MAX 4
static struct { char root[512]; int ready; } g_idx[IDX_MAX];
static char g_media[256];

/* sticks with a USBANLZ folder: <media>/usbN/<partition> */
static int find_roots(char roots[IDX_MAX][512])
{
    int n = 0;
    DIR *top = opendir(g_media);
    if (!top) return 0;
    for (struct dirent *a; n < IDX_MAX && (a = readdir(top)); ) {
        if (strncmp(a->d_name, "usb", 3)) continue;
        char dir[600];
        if (snprintf(dir, sizeof dir, "%s/%s", g_media, a->d_name) >= (int)sizeof dir) continue;
        DIR *mid = opendir(dir);
        if (!mid) continue;
        for (struct dirent *b; n < IDX_MAX && (b = readdir(mid)); ) {
            if (b->d_name[0] == '.') continue;
            char probe[1200];
            if (snprintf(probe, sizeof probe, "%s/%s", dir, b->d_name) >= 512) continue;
            memcpy(roots[n], probe, strlen(probe) + 1);
            memcpy(probe + strlen(probe), "/PIONEER/USBANLZ", 17);
            if (access(probe, F_OK) == 0) n++;
        }
        closedir(mid);
    }
    closedir(top);
    return n;
}

/* What the stick says of the colour (wave_stick.h). With two sticks that say different things the first one counts until it is taken out:
 * a second stick changes no picture in the middle of a set. */
static volatile int g_says;                                    /* WS_; stays when the stick is out: the songs of it are still there */
static char g_says_root[512];
static void follow(void)                                       /* WL_STICK is chosen: the look that goes with it. BLUE and RGB are the player's own waveform; nothing known: 3-BAND, as without this */
{
    int stock = g_says == WS_BLUE || g_says == WS_RGB;
    if (!stock) g_look = WL_BANDS;
    g_mode = !stock;
}
static void stick_new(const char *root)
{
    int says = wave_stick_colour(root);
    xrr_log("WAVE_STICK %s: waveform colour in rekordbox: %s", root, says == WS_BLUE ? "BLUE" : says == WS_RGB ? "RGB" : says == WS_BANDS ? "3Band" : "not set");
    if (!says || g_says_root[0]) return;
    snprintf(g_says_root, sizeof g_says_root, "%s", root);
    g_says = says;
    if (g_follow && xrr_mods_on()) follow();
}
static void stick_gone(const char *root) { if (!strcmp(g_says_root, root)) g_says_root[0] = 0; }

/* d30 step 12 (run 8: E-8307 at a re-insert, while this index read the stick for 17 s): a stick
 * is indexed only after it has been there INDEX_SETTLE_MS, so the player reads it first */
#define INDEX_SETTLE_MS 20000     /* step 13: after the loader's deferred log write (8 s) */
static struct { char root[512]; long since; } g_seen[IDX_MAX];
static int settled(const char *root, long now)
{
    int free_ = -1;
    for (int i = 0; i < IDX_MAX; i++) {
        if (g_seen[i].root[0] && !strcmp(g_seen[i].root, root)) return now - g_seen[i].since >= INDEX_SETTLE_MS;
        if (!g_seen[i].root[0] && free_ < 0) free_ = i;
    }
    if (free_ >= 0) { snprintf(g_seen[free_].root, sizeof g_seen[free_].root, "%s", root); g_seen[free_].since = now; stick_new(root); }
    return 0;
}

/* one index per pass at most, so a deck load never waits behind more than one */
static void index_ahead(int build)                              /* d34: build = 0 only forgets gone sticks */
{
    char roots[IDX_MAX][512];
    int n = find_roots(roots);
    long now = xrr_now_ms();
    for (int i = 0; i < IDX_MAX; i++) {                          /* forget sticks that went */
        if (!g_seen[i].root[0]) continue;
        int there = 0;
        for (int j = 0; j < n; j++) if (!strcmp(roots[j], g_seen[i].root)) there = 1;
        if (!there) { xz_wave_index_drop(g_seen[i].root); stick_gone(g_seen[i].root); g_seen[i].root[0] = 0; }   /* also an index that a load built */
    }
    for (int j = 0; j < n; j++) settled(roots[j], now);          /* note new sticks, also when nothing is built ahead */
    for (int k = 0; k < IDX_MAX; k++) {                          /* gone sticks first */
        if (!g_idx[k].root[0]) continue;
        int there = 0;
        for (int j = 0; j < n; j++) if (!strcmp(roots[j], g_idx[k].root)) there = 1;
        if (there) continue;
        xz_wave_index_drop(g_idx[k].root);
        xrr_log("WAVE_INDEX %s: stick gone, index dropped", g_idx[k].root);
        g_idx[k].root[0] = 0; g_idx[k].ready = 0;
    }
    for (int j = 0; build && j < n; j++) {
        int k, slot = -1;
        for (k = 0; k < IDX_MAX; k++) if (!strcmp(g_idx[k].root, roots[j])) break;
        if (k < IDX_MAX && g_idx[k].ready) continue;
        if (!settled(roots[j], now)) continue;
        if (k == IDX_MAX) { for (k = 0; k < IDX_MAX; k++) if (!g_idx[k].root[0]) { slot = k; break; } if (slot < 0) continue; k = slot; }
        memcpy(g_idx[k].root, roots[j], sizeof g_idx[k].root);
        size_t entries = 0; long t0 = xrr_now_ms();
        int built = xz_wave_index_prepare(roots[j], &entries);
        g_idx[k].ready = 1;
        xrr_log("WAVE_INDEX %s: %zu analysis folders, %ld ms (%s)", roots[j], entries, xrr_now_ms() - t0,
                built ? "built ahead of the first load" : "already built by a load");
        return;
    }
}

static void bands_look(void);
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("wave", "xrr-wave");                /* CPU log */
    {   int e = xrr_thread_io_low(); xrr_log("WAVE_IO reads at the lowest best-effort level (%s)", e ? "refused" : "set"); }
    xrr_thread_background("WAVE");                    /* d33: index and PWV7 reads only in cpu1's idle time */
    long last_idx = 0;
    for (;;) {
        long now = xrr_now_ms();
        sweep(now);
        sections_look(); bands_look();
        for (int i = 0; i < 2; i++) deck_tick(i, now);
        /* d34: with the export lookup (browse on) no folder walk ahead; XZ's search stays the
         * fallback for a track the export doesn't know (it builds that stick's index then) */
        if ((wanted() || g_follow) && now - last_idx >= 2000) { last_idx = now; index_ahead(wanted() && !xrr_browse_running() && !songs_play()); }
        usleep(250 * 1000);
    }
    return NULL;
}

/* ------------------------------ draw hook --------------------------------- */
static volatile uint32_t g_calls[2], g_bad;

/* The deck's current ReaderImpl, read directly (Player and ReaderOwner live as
 * long as the player; only the impl pointer changes). */
static uint32_t live_impl(const struct prepared *p)
{
    uint32_t ro = *(volatile uint32_t *)(uintptr_t)(p->player + 0xc8);
    return ro ? *(volatile uint32_t *)(uintptr_t)(ro + 4) : 0;
}

/* d34 (prof): every column is counted, one in 64 is timed; xrr_wave_prof() takes the sums. GUI thread writes */
static struct xrr_wave_prof g_pf;
static uint32_t g_pf_tick;
static int g_pf_on;
static long pf_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 1, &t); return (long)t.s * 1000000L + t.ns / 1000; }
void xrr_wave_prof_enable(int on) { __atomic_store_n(&g_pf_on, on, __ATOMIC_RELAXED); }
int xrr_wave_prof(struct xrr_wave_prof *o)
{
    for (int i = 0; i < 2; i++) {             /* each is taken and set back in one step: the drawing thread adds at the same time */
        o->n[i] = __atomic_exchange_n(&g_pf.n[i], 0, __ATOMIC_RELAXED);
        o->timed[i] = __atomic_exchange_n(&g_pf.timed[i], 0, __ATOMIC_RELAXED);
        o->us[i] = __atomic_exchange_n(&g_pf.us[i], 0, __ATOMIC_RELAXED);
    }
    return __atomic_load_n(&g_pf_on, __ATOMIC_RELAXED) ? 0 : -1;
}
__attribute__((pcs("aapcs-vfp"))) static int column_body(unsigned deck, unsigned x, unsigned first, unsigned end, float zoom);      /* 1 = ours, 0 = the player's */
__attribute__((pcs("aapcs-vfp"))) static void column(unsigned deck, unsigned x, unsigned first, unsigned end, float zoom)
{
    if (!__atomic_load_n(&g_pf_on, __ATOMIC_RELAXED)) { column_body(deck, x, first, end, zoom); return; }
    long t0 = ++g_pf_tick & 63u ? 0 : pf_us();
    int own = column_body(deck, x, first, end, zoom);
    __atomic_fetch_add(&g_pf.n[own], 1, __ATOMIC_RELAXED);
    if (t0) { __atomic_fetch_add(&g_pf.timed[own], 1, __ATOMIC_RELAXED); __atomic_fetch_add(&g_pf.us[own], (uint32_t)(pf_us() - t0), __ATOMIC_RELAXED); }
}
/* 3-BAND's three colours, the setting wave_colors: one set for all four decks and every screen, as whoever draws asks
 * xz_layered_band_colors().
 * 0 = as XZ Mods has them: blue, amber, white. All keep the bass darker than the mids and the highs lightest, so the shape can be read without the colours. */
static const struct { const char *word; unsigned rgb[3]; } BANDS[] = {
    { "standard", { 0, 0, 0 } },
    { "red",      { 0xc8283c, 0x46be5a, 0xaad2ff } },
    { "fire",     { 0xaa2814, 0xf08c1e, 0xfff0b4 } },
    { "ice",      { 0x146e96, 0x50c8dc, 0xffffff } },
    { "neon",     { 0xb41e96, 0x32d2dc, 0xffffff } } };
static volatile int g_bands;                                   /* which of them */
static void bands_look(void)
{
    char v[16]; int k = 0;
    if (xrr_cfg("wave_colors", v, sizeof v)) for (int i = 0; i < (int)(sizeof BANDS / sizeof *BANDS); i++) if (!strcasecmp(v, BANDS[i].word)) k = i;
    if (k == g_bands) return;
    xz_layered_band_configure(BANDS[k].rgb); g_bands = k;
    xrr_log("WAVE colours of 3-BAND: %s", BANDS[k].word);
}
/* the column from p: all 52 rows the stock one has, background and played part too. 0 = not one pixel is touched, and stock draws */
static int column_draw(const struct prepared *p, unsigned deck, unsigned x, unsigned first, unsigned end)
{
    if (!p || x >= WIDTH || live_impl(p) != p->impl || first >= p->data.count) return 0;
    uint16_t *px = *(uint16_t *volatile *)(uintptr_t)WV_PIXELS;
    uint32_t own = *(volatile uint32_t *)(uintptr_t)(WV_ST + deck * 32 + 4);
    if (!px || !own) return 0;
    uint32_t base = *(volatile uint32_t *)(uintptr_t)own;
    uint32_t recs = base ? *(volatile uint32_t *)(uintptr_t)(base + WV_FLAGS) : 0;
    if (!recs) return 0;
    uint8_t flags = *(volatile uint8_t *)(uintptr_t)(recs + first * 16 + 12);   /* as stock reads it */
    unsigned mono = *(volatile uint32_t *)(uintptr_t)(WV_MONO + deck * WV_MONO_STRIDE + 12) == 1;
    if (g_look != WL_BANDS) return wave_look_column(g_look, px, WIDTH, x, CENTER(deck), EXTENT, &p->data, first, end, flags, mono);
    struct xz_layered_data d = p->data; xz_layered_band_colors(d.colors);
    return xz_layered_column(px, WIDTH, WIDTH, HEIGHT, x, CENTER(deck), EXTENT, &d, first, end, flags, mono, NULL);
}
/* Ours first, and the player's only where ours has nothing: its column writes these 52 pixels and nothing else, and to read one
 * word it raises and drops its thread's priority, six system calls a column, 128,000 a second with two songs. Beats, cues, loops and
 * the lower half are drawn after it by others, from the pixels. */
__attribute__((pcs("aapcs-vfp"))) static int column_body(unsigned deck, unsigned x, unsigned first, unsigned end, float zoom)
{
    int own = 0;
    xrr_screen_column_seen();                 /* d31: which thread draws the PLAY screen */
    if (deck > 1) g_bad++;
    else {
        g_calls[deck]++;
        if (g_mode == 1) {
            own = column_draw(live_get(deck), deck, x, first, end);
            live_put(deck);
            if (own) g_stat_drawn++; else g_stat_stock++;
        }
    }
    if (!own) { wave_quick_here(); g_stock(deck, x, first, end, zoom); }
    return own;
}

/* ------------------------- d27: bottom overview ----------------------------- */
typedef int (*unlock_fn)(void *win);
static int g_ov_hooked;
static volatile uint32_t g_ov_fills, g_ov_drawn, g_ov_bad;
/* UI thread only: the 3-band picture of the published data, per deck */
static struct { uint32_t gen; int look; uint16_t px[OV_H * OV_W]; uint8_t ok[OV_W]; } g_ov[2];

static int cue_col(const uint16_t *px, unsigned pitch, int x)
{
    if (x < 0 || x >= OV_W) return 0;
    for (unsigned y = 0; y < OV_H; y++) if (px[y * pitch + (unsigned)x] != 0xf800) return 0;
    return 1;
}
static int ov_look(void) { return g_look != WL_BANDS ? g_look : -g_bands; }      /* what it was drawn as */
static void ov_build(int deck, const struct prepared *p)
{
    struct xz_layered_data look = p->data;
    xz_layered_band_colors(look.colors);
    int other = g_look != WL_BANDS ? g_look : 0; g_ov[deck].look = ov_look();
    for (unsigned x = 0; x < OV_W; x++) {
        struct xz_layered_col c;
        uint32_t first = (uint32_t)((uint64_t)x * p->data.count / OV_W), end = (uint32_t)((uint64_t)(x + 1) * p->data.count / OV_W);
        g_ov[deck].ok[x] = 0;
        if (!xz_layered_heights(&p->data, first, end, OV_H, &c)) continue;
        for (unsigned d = 0; d < OV_H; d++) {
            int layer = !other ? xz_layered_pixel(&look, &c, d) : d < c.h[0] ? wave_look_ink(other, c.h, d, OV_H) : -1;
            g_ov[deck].px[(OV_H - 1 - d) * OV_W + x] = layer < 0 ? 0 : (uint16_t)layer;
        }
        g_ov[deck].ok[x] = 1;
    }
    g_ov[deck].gen = p->gen;
}
/* d28: a load is pending on this deck -- its reader changed (or went) and our data for it is not
 * in yet. For OV_PEND_MS from the change, or until the worker finds no analysis for it, the overview
 * is drawn empty (cue lines kept) instead of stock, so stock's picture does not flash up for the
 * 0.3-0.5 s before ours (d27 run [6]). UI thread. */
#define OV_PEND_MS 2500
static uint32_t g_ov_seen[2];                 /* reader the overview last followed */
static long g_ov_pend[2];                     /* ms the reader changed, 0 = nothing pending */
static volatile uint32_t g_ov_blank;
static int ov_pending(int deck)
{
    uint32_t pl = g_player[deck];
    if (!pl) return 0;
    uint32_t ro = *(volatile uint32_t *)(uintptr_t)(pl + 0xc8);
    uint32_t impl = ro ? *(volatile uint32_t *)(uintptr_t)(ro + 4) : 0;
    long now = xrr_now_ms();
    if (impl != g_ov_seen[deck]) { g_ov_seen[deck] = impl; g_ov_pend[deck] = now; }
    if (!g_ov_pend[deck] || now - g_ov_pend[deck] >= OV_PEND_MS) { g_ov_pend[deck] = 0; return 0; }
    return !(impl && impl == g_nodata_impl[deck]);
}
/* in place of DS_GR_UnlockWindow at the end of ui_Counter_FillWaveBuff_New (window still locked) */
static int ov_unlock(void *win, const uint8_t *sp)
{
    g_ov_fills++;
    uint32_t deck = *(volatile uint32_t *)(uintptr_t)OV_DECKNUM;
    if (g_mode == 1 && deck < 2 && win && *(void *volatile *)(uintptr_t)(OV_WINDOWS + deck * 4) == win) {
        const uint32_t *w = (const uint32_t *)win;
        uint16_t *px = *(uint16_t *const *)(sp + OV_SP_PIXELS);
        uint32_t pitch = *(const uint32_t *)(sp + OV_SP_PITCH);
        const struct prepared *p = live_get(deck);
        if ((w[0] & 0xffff) != OV_W || (w[0] >> 16) != OV_H || !px || pitch < OV_W || pitch > 2048) g_ov_bad++;
        else if (p && live_impl(p) == p->impl && p->data.count >= OV_W) {
            if (g_ov[deck].gen != p->gen || g_ov[deck].look != ov_look()) ov_build((int)deck, p);
            for (int x = 0; x < OV_W; x++) {
                if (!g_ov[deck].ok[x] || cue_col(px, pitch, x) || cue_col(px, pitch, x - 1) || cue_col(px, pitch, x + 1)) continue;
                for (unsigned y = 0; y < OV_H; y++) px[y * pitch + (unsigned)x] = g_ov[deck].px[y * OV_W + (unsigned)x];
            }
            g_ov_drawn++;
            g_ov_seen[deck] = p->impl; g_ov_pend[deck] = 0;
        } else if (ov_pending((int)deck)) {                   /* d28: empty while the load is pending */
            for (int x = 0; x < OV_W; x++) {
                if (cue_col(px, pitch, x) || cue_col(px, pitch, x - 1) || cue_col(px, pitch, x + 1)) continue;
                for (unsigned y = 0; y < OV_H; y++) px[y * pitch + (unsigned)x] = 0;
            }
            g_ov_blank++;
        }
        live_put(deck);
    }
    return CALL(unlock_fn, DS_GR_UNLOCK)(win);
}
static void ov_install(void)
{
    uint32_t f[2] = { 0, 0 }, s[3] = { 0, 0, 0 };              /* fault-safe: nothing is assumed mapped */
    if (rrp_peek(OV_FILL, f, sizeof f) || rrp_peek(OV_UNLOCK_SITE, s, sizeof s) ||
        f[0] != OV_FILL_W0 || f[1] != OV_FILL_W1 || s[1] != OV_SITE_NEXT0 || s[2] != OV_SITE_NEXT1) {
        xrr_log("WAVE_OVERVIEW_REFUSED ui_Counter_FillWaveBuff_New not stock (%08x %08x, %08x %08x after the unlock) -- stock overview",
                f[0], f[1], s[1], s[2]);
        return;
    }
    if (xrr_call_hook(OV_UNLOCK_SITE, DS_GR_UNLOCK, (void *)ov_unlock) != 0) {
        xrr_log("WAVE_OVERVIEW_REFUSED unlock call not stock -- stock overview");
        return;
    }
    g_ov_hooked = 1;
    xrr_log("WAVE_OVERVIEW 3-band: ui_Counter_FillWaveBuff_New unlock call hooked");
}

/* --------------------------------- module --------------------------------- */
static long g_last_ms;
static uint32_t g_prev[2], g_prev_drawn, g_prev_stock;

static void wave_poll(void)
{
    if (g_hooked) wave_quick_poll();
    long now = xrr_now_ms();
    if (!g_hooked || now - g_last_ms < 5000) return;
    long dt = g_last_ms ? now - g_last_ms : 0;
    g_last_ms = now;
    if (!dt) return;
    uint32_t c0 = g_calls[0] - g_prev[0], c1 = g_calls[1] - g_prev[1];
    uint32_t dr = g_stat_drawn - g_prev_drawn, st = g_stat_stock - g_prev_stock;
    g_prev[0] = g_calls[0]; g_prev[1] = g_calls[1]; g_prev_drawn = g_stat_drawn; g_prev_stock = g_stat_stock;
    if (c0 || c1)
        xrr_log("WAVE_STAT mode=%s calls/s deck1=%ld deck2=%ld, 3-band columns/s %ld, stock columns/s %ld, loads %u, no-data %u, from the export %u, index search %u",
                g_mode == 1 ? "3-band" : g_mode == 2 ? "observe" : "stock", (long)c0 * 1000 / dt, (long)c1 * 1000 / dt,
                (long)dr * 1000 / dt, (long)st * 1000 / dt, g_stat_loads, g_stat_fail, g_direct, g_walk);
    if (g_bad) { xrr_log("WAVE %u calls with deck > 1", g_bad); g_bad = 0; }
    static uint32_t of, od, ob, obl;                           /* d27: overview, at most every 30 s */
    static long ov_ms;
    if (g_ov_hooked && now - ov_ms >= 30000) {
        uint32_t f = g_ov_fills - of, dr2 = g_ov_drawn - od, b2 = g_ov_bad - ob, bl = g_ov_blank - obl;
        if (f) xrr_log("OVERVIEW_STAT fills %u in %ld ms, 3-band %u, empty while a load was pending %u, window not 300 x 34 %u",
                       f, ov_ms ? now - ov_ms : 0, dr2, bl, b2);
        of = g_ov_fills; od = g_ov_drawn; ob = g_ov_bad; obl = g_ov_blank; ov_ms = now;
    }
}

int xrr_wave_reading(int deck)
{
    uint32_t player, impl;
    if (deck < 0 || deck > 1 || !wanted() || deck_reader(deck, &player, &impl)) return 0;
    return impl != g_nodata_impl[deck] && impl != g_noname_impl[deck];
}
int xrr_wave_hold(int deck, struct xrr_wave_bands *out)
{
    if (deck < 0 || deck > 1) return -1;
    g_asked = xrr_now_ms();
    __atomic_add_fetch(&g_held, 1, __ATOMIC_SEQ_CST);
    const struct prepared *p = __atomic_load_n(&g_live[deck], __ATOMIC_SEQ_CST);
    if (!p || live_impl(p) != p->impl) { xrr_wave_release(); return -1; }       /* none, or the last track's */
    *out = (struct xrr_wave_bands){ p->data.bands, p->data.count, p->data.normalization, p->gen };
    return 0;
}
void xrr_wave_release(void) { __atomic_sub_fetch(&g_held, 1, __ATOMIC_SEQ_CST); }
const struct xrr_phrases *xrr_wave_phrases(int deck, uint32_t gen)
{
    const struct prepared *p = deck < 0 || deck > 1 ? NULL : __atomic_load_n(&g_live[deck], __ATOMIC_SEQ_CST);
    return p && p->gen == gen ? shown(p) : NULL;
}

enum copy_kind { COPY_RAW, COPY_SHOWN, COPY_KEY };
static int copy_of(int deck, struct xrr_phrase *out, int room, enum copy_kind kind)
{
    int n = 0;
    if (deck < 0 || deck > 1) return 0;
    const struct prepared *p = live_get((unsigned)deck);
    const struct xrr_phrases *q = NULL;
    if (p && live_impl(p) == p->impl) {
        q = kind == COPY_KEY ? p->key : kind == COPY_SHOWN && g_sections != SEC_REKORDBOX && p->key ? p->key : p->phr;
    }
    if (q) n = q->n < room ? q->n : room;
    if (n > 0) memcpy(out, q->p, (size_t)n * sizeof *out);
    live_put((unsigned)deck);
    return n > 0 ? n : 0;
}

int xrr_wave_phrases_copy(int deck, struct xrr_phrase *out, int room) { return copy_of(deck, out, room, COPY_RAW); }
int xrr_wave_sections_copy(int deck, struct xrr_phrase *out, int room) { return copy_of(deck, out, room, COPY_SHOWN); }
int xrr_wave_key_copy(int deck, struct xrr_phrase *out, int room) { return copy_of(deck, out, room, COPY_KEY); }

int xrr_wave_info(int *mode) { *mode = g_mode == 1; return g_hooked && g_mode != 2 ? 0 : -1; }
int xrr_wave_set(int on)
{
    if (!g_hooked || g_mode == 2) return -1;
    g_follow = on == WL_STICK;
    if (g_follow) follow();
    else { if (on) g_look = on < WL_N ? on : WL_BANDS; g_mode = on ? 1 : 0; }
    xrr_log("MENU_WAVE %s", on == WL_BANDS ? "3-band" : !on ? "stock" : xrr_wave_word(on));
    return 0;
}
static const char *const WORD[WL_PICKS] = { "STOCK", "3-BAND", "BASS", "LOUDNESS", "REKORDBOX" };
const char *xrr_wave_word(int look) { return look < 0 || look >= WL_PICKS ? "" : WORD[look]; }
int xrr_wave_pick(void) { int look = xrr_wave_look(); return look >= 0 && g_follow ? WL_STICK : look; }
const char *xrr_wave_stick(void) { return g_says == WS_BLUE ? "BLUE" : g_says == WS_RGB ? "RGB" : g_says == WS_BANDS ? "3-BAND" : ""; }
int wave_look_named(const char *word, int other) { for (int i = 0; i < WL_PICKS; i++) if (!strcasecmp(word, WORD[i])) return i; return other; }
int xrr_wave_look(void) { return !g_hooked || g_mode == 2 ? -1 : g_mode == 1 ? g_look : WL_STOCK; }

/* the thread that reads: wave = on starts it, or the first view. 0 = it runs */
int xrr_wave_reader(void)
{
    static int runs;
    pthread_t th; pthread_attr_t at;
    if (runs) return 0;
    g_brw_cfg = xrr_cfg_on("browse", 0); g_wave_t0 = xrr_now_ms();
    if (!xrr_cfg("wave_media", g_media, sizeof g_media)) snprintf(g_media, sizeof g_media, "/media");
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    xz_wave_index_step = search_step;
    int rc = pthread_create(&th, &at, worker, NULL);
    pthread_attr_destroy(&at);
    runs = !rc;
    return rc ? -1 : 0;
}

static int wave_init(void)
{
    char v[16];
    if (!xrr_cfg("wave", v, sizeof v)) return 0;
    int mode = !strcmp(v, "on") || !strcmp(v, "3band") || !strcmp(v, "yes") ? 1 : !strcmp(v, "observe") ? 2 : 0;
    if (!mode) return 0;
    if (xrr_inline_hook(WV_SETUP, WV_W0, WV_W1, (void *)column, (void **)&g_stock) != 0) return -1;
    g_mode = mode; g_hooked = 1; bands_look();
    char l[16]; int k = xrr_cfg("wave_look", l, sizeof l) ? wave_look_named(l, WL_BANDS) : WL_BANDS; g_look = k == WL_STOCK || k == WL_STICK ? WL_BANDS : k; g_follow = mode == 1 && k == WL_STICK;
    if (g_follow) xrr_log("WAVE look as rekordbox has set it on the stick; 3-BAND until a stick says so");
    if (g_look != WL_BANDS) xrr_log("WAVE look %s", xrr_wave_word(g_look));
    if (mode == 1 && xrr_wave_reader()) { g_mode = 0; xrr_log("WAVE worker failed -- stock waveform"); }
    xrr_log("WAVE %s: hook on ui_PlayMode_Wave_SetUpData", mode == 1 ? "3-band" : "observe");
    if (mode == 1 && xrr_cfg_on("wave_overview", 1)) ov_install();
    return 0;
}

static void wave_all(int on)                      /* the main switch */
{
    static int was;
    if (!on) was = xrr_wave_pick();
    if (was > 0) xrr_wave_set(on ? was : 0);
}

const xrr_module xrr_mod_wave = { "wave", 0, wave_init, wave_poll, 1, NULL, wave_all };
