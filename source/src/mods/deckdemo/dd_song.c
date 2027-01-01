/* dd_song.c -- ExtendRR, the deck demo: beats and waveform of the songs on decks 3 and 4, from rekordbox's files. See dd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As src/mods/deckc/dc_song.c, for two decks. Both files name the track they belong to; another name and nothing of them is
 * used. They are read in pieces of 64 KB, at the lowest place for the stick, and only while no deck of the player needs it.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../decks/decks.h"
#include "dd_int.h"
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "ui/layered_wave_source.h"            /* XZ Mods, build/xz */

pthread_mutex_t dd_about_m = PTHREAD_MUTEX_INITIALIZER;
struct dd_about dd_about[2];
static struct { struct dt_pick s; int wanted; } J[2];           /* under dd_about_m */
static int (*g_wait)(void); static int g_runs;                  /* the same */
static struct { struct bm_beat *b; uint32_t n; unsigned gen; } g_own[2];          /* the copies of the one who keeps time */

static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static int still(int x, unsigned gen) { pthread_mutex_lock(&dd_about_m); int y = gen == dd_about[x].gen; pthread_mutex_unlock(&dd_about_m); return y; }
static int held(void) { pthread_mutex_lock(&dd_about_m); int (*wait)(void) = g_wait; pthread_mutex_unlock(&dd_about_m); return wait && wait(); }
static uint8_t *slurp(const char *path, size_t most, size_t *n, int x, unsigned gen)
{
    struct rrp_fst st;
    if (rrp_file_stat(path, &st) || st.size < 12 || (uint64_t)st.size > most) return NULL;
    size_t size = (size_t)st.size, got = 0; uint8_t *b = malloc(size);
    int fd = b ? open(path, O_RDONLY) : -1;
    while (fd >= 0 && got < size) {
        if (!still(x, gen)) break;
        if (held()) { usleep(50000); continue; }
        ssize_t k = read(fd, b + got, size - got < 65536 ? size - got : 65536);
        if (k <= 0) break;
        got += (size_t)k;
    }
    if (fd >= 0) close(fd);
    if (got < size) { free(b); return NULL; }
    *n = size;
    return b;
}
static int names(const uint8_t *f, size_t n, const char *path)           /* it is the analysis of this song */
{
    char p[512]; size_t a = strlen(path), k;
    return !xz_anlz_track_path(f, n, p, sizeof p) && p[0] == '/' && (k = strlen(p)) <= a && !strcmp(path + a - k, p);
}
/* PQTZ: from byte 24 on, 8 bytes a beat: its place in the bar, BPM x 100, ms. Byte 18: what GRID ADJUST moved them by, as on decks 1 and 2 */
static struct bm_beat *beats_of(const uint8_t *f, size_t n, uint32_t *count)
{
    for (size_t at = be(f + 4, 4), k = 0; at >= 12 && at <= n && n - at >= 24 && k < 64; k++) {
        uint32_t head = be(f + at + 4, 4), all = be(f + at + 8, 4);
        if (head < 12 || all < head || all > n - at) return NULL;
        if (memcmp(f + at, "PQTZ", 4)) { at += all; continue; }
        uint32_t c = head >= 24 ? be(f + at + 20, 4) : 0;
        struct bm_beat *b = c >= 2 && c <= (all - head) / 8 ? malloc(c * sizeof *b) : NULL;
        for (uint32_t i = 0; b && i < c; i++) {
            const uint8_t *e = f + at + head + 8 * i;
            b[i] = (struct bm_beat){ (uint16_t)be(e, 2), (uint16_t)be(e + 2, 2), be(e + 4, 4) };
            if (i && b[i].ms <= b[i - 1].ms) { free(b); return NULL; }           /* time does not go back: damaged */
        }
        if (b && (c = bm_beats_move(b, c, (int16_t)be(f + at + 18, 2))) < 2) { free(b); return NULL; }
        if (b) *count = c;
        return b;
    }
    return NULL;
}
static int give(int x, unsigned gen, struct bm_beat *b, uint32_t nb, uint8_t *w, uint32_t nw, uint32_t norm)       /* 0 = the song is another one by now */
{
    struct cdjv_beat *m = b ? calloc(nb, sizeof *m) : NULL;
    for (uint32_t i = 0; m && i < nb; i++) { m[i].ms = b[i].ms; m[i].in_bar = b[i].bar <= 4 ? (uint8_t)b[i].bar : 0; }
    pthread_mutex_lock(&dd_about_m);
    struct dd_about *a = &dd_about[x]; int ok = gen == a->gen;
    if (ok && m) { a->beats = b; a->marks = m; a->nbeats = nb; b = NULL; m = NULL; }
    if (ok && w) { a->bands = w; a->nbands = nw; a->norm = norm; w = NULL; }
    pthread_mutex_unlock(&dd_about_m);
    free(b); free(m); free(w);
    return ok;
}
static void read_one(int x, const struct dt_pick *s, unsigned gen)
{
    char ext[sizeof s->anlz]; size_t n = 0, l = strlen(s->anlz), at; uint32_t nb = 0, nw = 0, norm = 0;
    uint8_t *f = l > 4 ? slurp(s->anlz, 2u << 20, &n, x, gen) : NULL, *w = NULL; struct bm_beat *b = NULL;
    int ours = f && !memcmp(f, "PMAI", 4) && names(f, n, s->path), wave = 0;
    if (ours) b = beats_of(f, n, &nb);
    free(f);
    if (b && !give(x, gen, b, nb, NULL, 0, 0)) return;
    if (ours) {
        memcpy(ext, s->anlz, l + 1); memcpy(ext + l - 3, "2EX", 4);              /* ANLZ0000.DAT: its .2EX has the coloured waveform */
        f = slurp(ext, 8u << 20, &n, x, gen);
        if (f && names(f, n, s->path) && !xz_anlz_section(f, n, "PWV7", 3, &at, &nw) && nw && (w = malloc((size_t)nw * 3))) {
            memcpy(w, f + at, (size_t)nw * 3); norm = xz_wave_normalization(w, nw, 0); wave = 1;
        }
        free(f);
        if (w && !give(x, gen, NULL, 0, w, nw, norm)) return;
    }
    xrr_log("DECKDEMO deck %d: %u beats, %u waveform columns%s", x + 3, (unsigned)nb, wave ? (unsigned)nw : 0u, ours ? "" : l > 4 ? "; its analysis could not be read, or is another song's" : "; the library names no analysis");
}
static void *reader(void *arg)
{
    static struct dt_pick s;             /* one reader at a time */
    (void)arg;
    xrr_thread_tag("deckdemo_rd", "xrr-dd-read"); xrr_thread_set_affinity(1ul << XD_CORE); xrr_thread_io_low();
    for (;;) {
        pthread_mutex_lock(&dd_about_m);
        int x = J[0].wanted ? 0 : J[1].wanted ? 1 : -1; unsigned gen = 0;
        if (x >= 0) { s = J[x].s; gen = dd_about[x].gen; J[x].wanted = 0; } else g_runs = 0;
        pthread_mutex_unlock(&dd_about_m);
        if (x < 0) return NULL;
        read_one(x, &s, gen);
        pthread_mutex_lock(&dd_about_m); if (gen == dd_about[x].gen) dd_about[x].soon = 0; pthread_mutex_unlock(&dd_about_m);
    }
}
static void forget(int x)                /* dd_about_m is held */
{
    struct dd_about *a = &dd_about[x]; unsigned gen = a->gen + 1;
    free(a->beats); free(a->marks); free(a->bands);
    memset(a, 0, sizeof *a); a->gen = gen;
}
void dd_song_drop(int x) { pthread_mutex_lock(&dd_about_m); forget(x); J[x].wanted = 0; pthread_mutex_unlock(&dd_about_m); }
int dd_song_reading(int x) { pthread_mutex_lock(&dd_about_m); int y = dd_about[x].soon; pthread_mutex_unlock(&dd_about_m); return y; }
void dd_song_read(int x, const struct dt_pick *s, int (*wait)(void))
{
    pthread_mutex_lock(&dd_about_m);
    forget(x); dd_about[x].soon = 1; J[x].s = *s; J[x].wanted = 1; g_wait = wait;
    int start = !g_runs;
    if (start) g_runs = 1;
    pthread_mutex_unlock(&dd_about_m);
    if (!start) return;
    pthread_t t; pthread_attr_t a;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    if (pthread_create(&t, &a, reader, NULL)) { pthread_mutex_lock(&dd_about_m); g_runs = J[0].wanted = J[1].wanted = 0; dd_about[0].soon = dd_about[1].soon = 0; pthread_mutex_unlock(&dd_about_m); xrr_log("DECKDEMO no thread to read beats and waveforms"); }
    pthread_attr_destroy(&a);
}
static int beat(void *c, uint32_t i, struct bm_beat *o) { const int x = (int)(intptr_t)c; if (i >= g_own[x].n) return -1; *o = g_own[x].b[i]; return 0; }
uint32_t dd_song_grid(int x, struct bm_grid *g)
{
    pthread_mutex_lock(&dd_about_m);
    const struct dd_about *a = &dd_about[x];
    if (a->gen != g_own[x].gen || a->nbeats != g_own[x].n) {
        free(g_own[x].b); g_own[x].n = 0; g_own[x].gen = a->gen;
        g_own[x].b = a->nbeats ? malloc(a->nbeats * sizeof *g_own[x].b) : NULL;
        if (g_own[x].b) { g_own[x].n = a->nbeats; memcpy(g_own[x].b, a->beats, a->nbeats * sizeof *g_own[x].b); }
        *g = (struct bm_grid){ .read = beat, .ctx = (void *)(intptr_t)x, .n = g_own[x].n };
    }
    pthread_mutex_unlock(&dd_about_m);
    return g_own[x].n;
}
